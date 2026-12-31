// SPDX-License-Identifier: GPL-3.0-or-later
#include "plan.h"
#include "accept.h"
#include "json.h"
#include "keys.h"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace nomouse {
namespace {

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}

// The name becomes a part of the name of a file, on Windows and elsewhere.
bool goodName(const std::string& s) {
    if (s.empty() || s.size() > 40 || s.front() == ' ' || s.back() == ' ') return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_'; });
}

// "Shift+Ctrl+F" and "ctrl+shift+f" are the same keys.
std::string sameKeys(const std::string& text) {
    std::string refused, out;
    const auto chords = openingKeys(text, refused);
    if (!chords) return lower(text);             // from a menu, and nothing that a plan can send
    for (Chord c : *chords) {
        std::sort(c.keys.begin(), c.keys.end() - 1);
        for (const std::string& k : c.keys) out += k + "+";
        out += " ";
    }
    return out;
}

// The same controls in the same order. What came up only during the walk does not count.
bool sameControls(const Recording& a, const Recording& b) {
    auto next = [](const Recording& r, size_t i) { while (i < r.elements.size() && r.elements[i].late) i++; return i; };
    size_t i = next(a, 0), k = next(b, 0);
    for (; i < a.elements.size() && k < b.elements.size(); i = next(a, i + 1), k = next(b, k + 1)) {
        const Element &x = a.elements[i], &y = b.elements[k];
        if (x.type != y.type || x.name != y.name || x.className != y.className || x.offscreen != y.offscreen || x.enabled != y.enabled) return false;
    }
    return i >= a.elements.size() && k >= b.elements.size();
}

}

std::vector<PlanWindow> readPlan(std::string_view json) {
    auto wrong = [](const std::string& why) { return std::runtime_error("windows: " + why); };
    Json j = parseJson(json);
    const Json* format = j.find("format");
    const auto windows = j.fields.find("windows");
    if (!format || format->number != 1 || windows == j.fields.end() || windows->second.kind != Json::Array || j.fields.size() != 2) throw wrong("the file needs \"format\": 1 and a list named \"windows\", and nothing else");
    if (windows->second.items.empty() || windows->second.items.size() > mostWindows) throw wrong("the list needs 1 to " + std::to_string(mostWindows) + " windows");
    std::vector<PlanWindow> out;
    std::set<std::string> names;
    for (Json& e : windows->second.items) {
        const std::string at = "window " + std::to_string(out.size() + 1);
        PlanWindow w;
        for (auto& [key, value] : e.fields) {
            // Windows would end a text at a zero byte, and something else would be pressed or started than the file says.
            auto fine = [](const Json& v) { return v.kind == Json::String && v.text.size() <= 4000 && v.text.find('\0') == std::string::npos; };
            const bool text = fine(value) && !value.text.empty();
            std::string* to = key == "name" ? &w.name : key == "open" ? &w.open : key == "leave" ? &w.leave : key == "title" ? &w.title : nullptr;
            std::vector<std::string>* list = key == "dismiss" ? &w.dismiss : key == "arguments" ? &w.arguments : nullptr;
            if (to && text) *to = std::move(value.text);
            else if (list && value.kind == Json::Array && value.items.size() <= 100 && std::all_of(value.items.begin(), value.items.end(), [&](const Json& v) { return fine(v) && (!v.text.empty() || key == "arguments"); }))
                for (Json& v : value.items) list->push_back(std::move(v.text));
            else if (key == "wait" && value.kind == Json::Number && value.number >= 0 && value.number <= 999999) w.wait = int(value.number);
            else throw wrong(at + ": \"" + key + "\" is unknown or has the wrong kind of value");
        }
        if (!goodName(w.name)) throw wrong(at + ": \"name\" is needed, up to 40 letters from A to Z, digits, blanks, - and _");
        if (!names.insert(lower(w.name)).second) throw wrong(at + ": there is another one named \"" + w.name + "\"");
        out.push_back(std::move(w));
    }
    return out;
}

std::string fileFor(const std::string& path, const std::string& name) {
    if (name.empty()) return path;
    const size_t folder = path.find_last_of("/\\"), from = folder == std::string::npos ? 0 : folder + 1, dot = path.rfind('.');
    const size_t end = dot == std::string::npos || dot <= from ? path.size() : dot;
    return path.substr(0, end) + "-" + name + path.substr(end);
}

void checkPlace(const std::vector<PlanWindow>& plan, const std::vector<Recording>& all, size_t which, Report& rep) {
    const PlanWindow& w = plan[which];
    const Recording& r = all[which];
    if (!r.problem.empty()) return;              // that is in the report already
    std::string why;
    if (!w.title.empty() && !fits(w.title, r.title)) why = "the title is not \"" + w.title + "\", so this is another window than the one that was meant";
    else if (!w.open.empty() && r.sameWindow && !r.start.menu) {      // about keys that opened a menu the report says more
        // Keys that open a page in the window itself are fine. Keys that did nothing would have this window checked twice, and the one that was meant never.
        auto same = [&](size_t i) { return plan[i].arguments == w.arguments && all[i].problem.empty() && all[i].title == r.title && sameControls(all[i], r); };
        for (size_t i = 0; i < plan.size() && why.empty(); i++)
            if (plan[i].open.empty() && same(i)) why = "the keys " + w.open + " changed nothing, this is \"" + plan[i].name + "\" once more";
        // Without the window from the start in the plan, two keys that do nothing still show the same.
        for (size_t i = 0; i < which && why.empty(); i++)
            if (all[i].sameWindow && !all[i].start.menu && same(i)) why = "the keys " + w.open + " brought up the same as \"" + plan[i].name + "\", this is that window once more";
    }
    if (why.empty()) return;
    Finding f;
    f.verdict = Verdict::NotChecked;
    f.what = r.elements.empty() ? "Window" : describe(r.elements[0]);
    f.why = why;
    f.element = r.elements.empty() ? -1 : 0;
    rep.findings = {f};
    rep.idle.clear();
    rep.order.clear();
    rep.complete = false;
}

std::vector<std::string> notInPlan(const std::vector<PlanWindow>& plan, const std::vector<Recording>& all) {
    std::set<std::string> known, seen;
    for (const PlanWindow& w : plan) known.insert(sameKeys(w.open));
    std::vector<std::string> out;
    for (const Recording& r : all) for (const MenuEntry& m : r.menu) {
        if (!m.name.ends_with("...") && !m.name.ends_with("\u2026")) continue;
        if ((!m.keys.empty() && known.contains(sameKeys(m.keys))) || (!m.shortcut.empty() && known.contains(sameKeys(m.shortcut)))) continue;
        std::string s = m.path;
        if (!m.keys.empty() || !m.shortcut.empty()) s += " (" + (m.keys.empty() ? m.shortcut : m.keys) + ")";
        if (seen.insert(s).second) out.push_back(std::move(s));
    }
    return out;
}

int exitCode(const std::vector<Report>& reps) {
    int worst = 0;
    for (const Report& r : reps) { const int c = r.exitCode(); if (c == 1 || worst == 0) worst = c; }
    return worst;
}

}
