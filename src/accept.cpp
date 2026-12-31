// SPDX-License-Identifier: GPL-3.0-or-later
#include "accept.h"
#include "json.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace nomouse {
namespace {

// Names have stars in them too, the times button of a calculator for example. Two of them stand for one.
std::string literal(const std::string& text) {
    std::string out;
    for (char c : text) out += c == '*' ? "**" : std::string(1, c);
    return out;
}

bool matches(std::string_view pattern, std::string_view text) {
    size_t p = 0, t = 0, star = std::string_view::npos, from = 0;
    while (t < text.size()) {
        const bool twice = pattern.substr(p, 2) == "**";
        if (!twice && p < pattern.size() && pattern[p] == '*') { star = p++; from = t; }
        else if (p < pattern.size() && pattern[p] == text[t]) { p += twice ? 2 : 1; t++; }
        else if (star != std::string_view::npos) { p = star + 1; t = ++from; }
        else return false;
    }
    return p == pattern.size() || pattern.substr(p) == "*";
}

// "where" starts with the window. A name may hold " > " too, so every one of them may be the end.
bool sameWindow(std::string_view where, std::string_view window) {
    for (size_t at = where.find(" > "); at != std::string_view::npos; at = where.find(" > ", at + 1)) if (matches(where.substr(0, at), window)) return true;
    return matches(where, window);
}

}

std::vector<Accepted> readAccepted(std::string_view json) {
    auto wrong = [](const std::string& why) { return std::runtime_error("accepted findings: " + why); };
    Json j = parseJson(json);
    const Json* format = j.find("format");
    const auto entries = j.fields.find("accepted");
    if (!format || format->number != 1 || entries == j.fields.end() || entries->second.kind != Json::Array) throw wrong("the file needs \"format\": 1 and a list named \"accepted\"");
    std::vector<Accepted> out;
    for (Json& e : entries->second.items) {
        const std::string at = "entry " + std::to_string(out.size() + 1);
        Accepted a;
        std::string verdict;
        for (auto& [key, value] : e.fields) {
            std::string* to = key == "verdict" ? &verdict : key == "what" ? &a.what : key == "where" ? &a.where : key == "reason" ? &a.reason : nullptr;
            if (to && value.kind == Json::String) *to = std::move(value.text);
            else if (key == "count" && value.kind == Json::Number && value.number >= 1 && value.number <= 10000) a.count = int(value.number);
            else throw wrong(at + ": \"" + key + "\" is unknown or has the wrong kind of value");
        }
        for (Verdict v : {Verdict::Unreachable, Verdict::Trap, Verdict::NoName, Verdict::NoSign}) if (verdict == verdictName(v)) { a.verdict = v; verdict.clear(); }
        if (!verdict.empty() || !e.find("verdict")) throw wrong(at + ": \"verdict\" must be unreachable, trap, no name or no focus sign");
        // One entry can fit thousands of findings, and each of them gets the reason. It is refused and not cut, somebody wrote it.
        if (a.reason.size() > 10000) throw wrong(at + ": \"reason\" is longer than 10000 bytes");
        if (a.what.empty() || a.where.empty()) throw wrong(at + ": \"what\" and \"where\" are needed, * stands for any text");
        out.push_back(std::move(a));
    }
    return out;
}

std::string writeAccepted(const std::vector<Accepted>& list) {
    std::string s = "{\"format\": 1, \"accepted\": [";
    for (size_t i = 0; i < list.size(); i++) {
        const Accepted& a = list[i];
        s += std::string(i ? "," : "") + "\n  {\"verdict\": " + quoteJson(verdictName(a.verdict)) + ",\n   \"what\": ";
        addJson(s, a.what);
        s += ",\n   \"where\": ";
        addJson(s, a.where);
        if (a.count != 1) s += ",\n   \"count\": " + std::to_string(a.count);
        s += ",\n   \"reason\": ";
        addJson(s, a.reason);
        s += "}";
    }
    s += "\n]}\n";
    return s;
}

bool fits(std::string_view pattern, std::string_view text) { return matches(pattern, text); }

// Marks the entries that covered something, and says for each idle one which it is.
static void accept(const Recording& r, Report& rep, const std::vector<Accepted>& list, std::vector<bool>& used, std::vector<size_t>& idle) {
    std::vector<int> left;
    std::vector<size_t> order;
    for (const Accepted& a : list) { order.push_back(left.size()); left.push_back(a.count); }
    // The entries that say the most come first, so that a wide one does not take what they are there for.
    auto letters = [&](size_t i) {
        size_t n = 0;
        for (const std::string* s : {&list[i].what, &list[i].where}) for (size_t k = 0; k < s->size(); k++) {
            if ((*s)[k] != '*') n++;
            else if (s->compare(k, 2, "**") == 0) { n++; k++; }
        }
        return n;
    };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return letters(a) > letters(b); });
    for (size_t i : order) for (Finding& f : rep.findings) {
        const Accepted& a = list[i];
        if (!left[i] || a.verdict != f.verdict || !matches(a.what, f.what) || !matches(a.where, f.where)) continue;
        left[i]--;
        used[i] = true;
        f.was = f.verdict;
        f.verdict = Verdict::Accepted;
        f.reason = a.reason;
    }
    sortFindings(rep.findings);
    if (!rep.complete || r.elements.empty()) return;
    const std::string window = describe(r.elements[0]);
    for (size_t i = 0; i < list.size(); i++) if (left[i] == list[i].count && sameWindow(list[i].where, window)) {
        rep.idle.push_back(std::string(verdictName(list[i].verdict)) + " " + list[i].what);
        idle.push_back(i);
    }
}

void accept(const Recording& r, Report& rep, const std::vector<Accepted>& list) {
    std::vector<bool> used(list.size());
    std::vector<size_t> idle;
    accept(r, rep, list, used, idle);
}

void acceptAll(const std::vector<Recording>& all, std::vector<Report>& reps, const std::vector<Accepted>& list) {
    std::vector<bool> used(list.size());
    std::vector<std::vector<size_t>> idle(reps.size());
    for (size_t i = 0; i < reps.size(); i++) accept(all[i], reps[i], list, used, idle[i]);
    // A walk that was not finished may be the one that needs the entry. One that read nothing could have been any window.
    for (size_t i = 0; i < reps.size(); i++) if (!reps[i].complete) {
        const std::string window = all[i].elements.empty() ? "" : describe(all[i].elements[0]);
        for (size_t k = 0; k < list.size(); k++) if (window.empty() || sameWindow(list[k].where, window)) used[k] = true;
    }
    for (size_t i = 0; i < reps.size(); i++) {
        std::vector<std::string> kept;
        for (size_t k = 0; k < idle[i].size(); k++) if (!used[idle[i][k]]) {
            kept.push_back(std::move(reps[i].idle[k]));
            used[idle[i][k]] = true;     // said once
        }
        reps[i].idle = std::move(kept);
    }
}

int addAccepted(const Report& rep, std::vector<Accepted>& list) {
    int added = 0;
    for (const Finding& f : rep.findings) {
        if (!isFault(f.verdict)) continue;
        added++;
        const std::string what = literal(f.what), where = literal(f.where);
        auto same = std::find_if(list.begin(), list.end(), [&](const Accepted& a) { return a.verdict == f.verdict && a.what == what && a.where == where; });
        if (same != list.end()) same->count++;
        else list.push_back({f.verdict, what, where, "", 1});
    }
    return added;
}

}
