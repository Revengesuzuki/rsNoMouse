// SPDX-License-Identifier: GPL-3.0-or-later
#include "report.h"
#include "json.h"

#include <algorithm>
#include <map>
#include <string_view>

namespace nomouse {
namespace {

std::string place(const Rect& r) {
    return std::to_string(r.x) + "," + std::to_string(r.y) + " size " + std::to_string(r.w) + "x" + std::to_string(r.h);
}
// Control characters from a program's own texts must not reach the terminal. GitHub reads % as the start of a code.
// Added right where it belongs, because one text can be as long as a whole file.
void add(std::string& s, std::string_view text, bool github = false) {
    makeRoom(s, text.size());
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) s += ' ';
        // U+0080 to U+009F. Some terminals take U+009B for the start of a command.
        else if (c == '\xC2' && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) < 0xA0) { s += ' '; i++; }
        else if (github && c == '%') s += "%25";
        // The machines of GitHub take ##[ anywhere in a line for a command.
        else if (c == '[' && s.ends_with("##")) s += " [";
        else s += c;
    }
}
// Nor does a line that is all text of somebody else begin with ::, for the same reason.
void addLine(std::string& s, std::string_view text) {
    const size_t from = s.size();
    add(s, text);
    const size_t at = s.find("::", from);
    if (at != std::string::npos && std::none_of(s.begin() + long(from), s.begin() + long(at), [](char c) { return c > ' ' && c < 0x7F; })) s.insert(at + 1, 1, ' ');
    s += "\n";
}
int addedCount(const Recording& r) {
    int n = 0;
    for (const Element& e : r.elements) n += e.added;
    return n;
}
std::string pass(const Pass& p) {
    std::string n = std::to_string(p.stops.size()) + (p.stops.size() == 1 ? " stop" : " stops");
    switch (p.end) {
        case End::Round: return n + ", came round";
        case End::Stuck: return n + (p.stops.size() == 1 ? ", stays there" : ", then stuck");
        case End::Running: return p.stops.empty() ? "not sent" : n + ", not finished";
        default: return n + ", stopped early";
    }
}

}

std::string printable(std::string_view text) {
    constexpr size_t most = 300;
    size_t n = std::min(text.size(), most);
    while (n < text.size() && n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) n--;     // not in the middle of a letter
    std::string s;
    add(s, text.substr(0, n));
    if (n < text.size()) s += "...";
    return s;
}

// Behind the faults or in their place: what was found and does not count.
static std::string uncounted(const Report& rep) {
    const int left = rep.strict ? 0 : rep.count(Verdict::Unreachable), n = rep.count(Verdict::NoSign);
    return (left ? ", " + std::to_string(left) + " unreachable not counted" : "") + (n ? ", " + std::to_string(n) + " without a focus sign" : "");
}

std::string textReport(const Recording& r, const Report& rep) {
    std::string s;
    if (r.title.empty()) addLine(s, r.program);
    else { s += "window \""; add(s, r.title); s += "\"\n"; }
    if (r.problem.empty()) s += "Tab: " + pass(rep.walk.forward) + ". Shift+Tab: " + pass(rep.walk.back) + ".\n";
    if (int added = addedCount(r)) s += std::to_string(added) + (added == 1 ? " element was" : " elements were") + " missing from UI Automation's list and came from the child windows.\n";
    for (const std::string& n : r.notes) addLine(s, n);
    if (r.sameWindow) s += "The opening keys brought up no new window, so this is the one from the start.\n";
    bool quiet = false;
    std::map<std::string_view, int> same;
    for (const Finding& f : rep.findings) if (f.verdict == Verdict::Unsure) same[f.why]++;
    std::map<std::string_view, int> shown;
    auto mark = [](const Finding& f) { return f.mark ? ", number " + std::to_string(f.mark) + " in the picture" : ""; };
    for (const Finding& f : rep.findings) {
        std::string v(verdictName(f.verdict));
        std::string gap(v.size() < 13 ? 13 - v.size() : 1, ' ');
        // Faults get room. The rest is one line each, or it would bury them.
        if (!isFault(f.verdict)) {
            // A window with fifty doubts of one kind gets three lines and a count.
            if (f.verdict == Verdict::Unsure && same[f.why] > 5) {
                int n = ++shown[f.why];
                if (n == 4) s += "unsure       " + std::to_string(same[f.why] - 3) + " more with the same reason, --json has them all\n";
                if (n > 3) continue;
            }
            s += (quiet ? "" : "\n") + v + gap;
            add(s, f.what);
            if (f.element >= 0) s += " at " + std::to_string(r.elements[f.element].rect.x) + "," + std::to_string(r.elements[f.element].rect.y);
            s += mark(f) + ": ";
            if (!f.was) add(s, f.why);
            else {
                s += std::string(verdictName(*f.was)) + ", ";
                if (f.reason.empty()) s += "accepted without a reason";
                else add(s, f.reason);
            }
            s += "\n";
            quiet = true;
            continue;
        }
        s += "\n" + v + gap;
        add(s, f.what);
        s += "\n";
        if (f.element >= 0) s += "    at " + place(r.elements[f.element].rect) + mark(f) + "\n";
        if (!f.where.empty()) { s += "    in "; add(s, f.where); s += "\n"; }
        s += "    ";
        add(s, f.why);
        s += "\n";
    }
    for (const std::string& i : rep.idle) {
        s += quiet ? "not needed   " : "\nnot needed   ";
        add(s, i);
        s += ": on the list of accepted findings, but it did not come up\n";
        quiet = true;
    }
    s += "\n";
    if (rep.count(Verdict::Unreachable) && !rep.strict) s += "The program may have a key of its own for what is unreachable here, and that cannot be seen from outside. So it does not count without --strict.\n\n";
    if (rep.faults()) s += (rep.strict ? std::to_string(rep.count(Verdict::Unreachable)) + " unreachable, " : "") + std::to_string(rep.count(Verdict::Trap)) + " trap, " + std::to_string(rep.count(Verdict::NoName)) + " without a name";
    else s += rep.exitCode() == 2 ? "could not check everything" : rep.count(Verdict::Accepted) ? "no new fault" : "no fault found";
    s += uncounted(rep);
    if (int n = rep.count(Verdict::Accepted)) s += ", " + std::to_string(n) + " accepted";
    s += "; " + std::to_string(rep.count(Verdict::Unsure)) + " unsure. ";
    s += std::to_string(rep.focused) + " of " + std::to_string(rep.controls) + " controls got focus.\n";
    return s;
}

std::string orderList(const Recording& r, const Report& rep) {
    std::string s = "The order of Tab:";
    if (rep.order.empty()) {
        const bool round = rep.walk.forward.end == End::Round && rep.walk.back.end == End::Round;
        return s + (!round ? " there was no full round in both directions.\n" : rep.complete ? " Shift+Tab did not go the same way back.\n" : " the window was not checked, see above.\n");
    }
    s += "\n";
    for (size_t k = 0; k < rep.order.size(); k++) {
        const std::string n = std::to_string(k + 1);
        s += std::string(n.size() < 5 ? 5 - n.size() : 1, ' ') + n + "  ";
        addLine(s, describe(r.elements[size_t(rep.order[k])]));
    }
    return s;
}

std::string jsonReport(const Recording& r, const Report& rep) {
    std::string s = "{\"program\":";
    addJson(s, r.program);
    s += ",\"window\":" + quoteJson(r.title) + ",\"exit\":" + std::to_string(rep.exitCode()) +
        ",\"controls\":" + std::to_string(rep.controls) + ",\"focused\":" + std::to_string(rep.focused) + ",\"added\":" + std::to_string(addedCount(r)) + ",\"unexplained\":" + std::to_string(rep.unexplained) + ",\"findings\":[";
    bool first = true;
    for (const Finding& f : rep.findings) {
        s += first ? "\n " : ",\n ";
        first = false;
        s += "{\"verdict\":" + quoteJson(verdictName(f.verdict)) + ",\"what\":" + quoteJson(f.what) + ",\"where\":" + quoteJson(f.where) + ",\"why\":";
        addJson(s, f.why);
        s += ",\"count\":" + std::to_string(f.count);
        if (f.element >= 0) {
            const Rect& b = r.elements[f.element].rect;
            s += ",\"rect\":[" + std::to_string(b.x) + "," + std::to_string(b.y) + "," + std::to_string(b.w) + "," + std::to_string(b.h) + "]";
        }
        if (f.was) s += ",\"was\":" + quoteJson(verdictName(*f.was)) + ",\"reason\":" + quoteJson(f.reason);
        if (f.mark) s += ",\"mark\":" + std::to_string(f.mark);
        for (size_t k = 0; k < f.also.size(); k++) s += (k ? "," : ",\"also\":[") + quoteJson(describe(r.elements[size_t(f.also[k])]));
        if (!f.also.empty()) s += "]";
        s += "}";
    }
    s += "],\"notes\":[";
    for (const std::string& n : r.notes) { if (&n != &r.notes.front()) s += ','; addJson(s, n); }
    s += "],\"order\":[";
    for (size_t k = 0; k < rep.order.size(); k++) {
        const Element& e = r.elements[size_t(rep.order[k])];
        s += (k ? ",{\"what\":" : "{\"what\":") + quoteJson(describe(e)) + ",\"rect\":[" + std::to_string(e.rect.x) + "," + std::to_string(e.rect.y) + "," + std::to_string(e.rect.w) + "," + std::to_string(e.rect.h) + "]}";
    }
    s += "],\"notNeeded\":[";
    for (const std::string& i : rep.idle) { if (&i != &rep.idle.front()) s += ','; addJson(s, i); }
    s += "]}\n";
    return s;
}

std::string githubReport(const Recording& r, const Report& rep) {
    std::string s;
    const std::string window = r.title.empty() ? "" : " in window \"" + r.title + "\"";
    for (const Finding& f : rep.findings) {
        if (f.verdict == Verdict::OtherKey || f.verdict == Verdict::ArrowKeys || f.verdict == Verdict::Accepted) continue;
        const char* level = rep.counts(f.verdict) ? "error" : f.verdict == Verdict::NoSign || f.verdict == Verdict::NotChecked ? "warning" : "notice";
        s += std::string("::") + level + " title=rsNoMouse%3A " + std::string(verdictName(f.verdict)) + "::";
        add(s, f.what, true);
        if (f.element > 0) add(s, window, true);
        s += ": ";
        add(s, f.why, true);
        s += "\n";
    }
    for (const std::string& i : rep.idle) {
        s += "::notice title=rsNoMouse%3A accepted finding not needed::";
        add(s, i, true);
        add(s, window, true);
        s += " is on the list, but it did not come up\n";
    }
    return s;
}

std::string planSummary(const std::vector<std::string>& names, const std::vector<Report>& reps, const std::vector<std::string>& missing) {
    std::string s = std::to_string(reps.size()) + (reps.size() == 1 ? " window" : " windows") + "\n";
    size_t wide = 0;
    for (const std::string& n : names) wide = std::max(wide, n.size());
    for (size_t i = 0; i < reps.size(); i++) {
        const int faults = reps[i].faults();
        s += "    " + names[i] + std::string(wide - names[i].size() + 2, ' ');
        if (faults) s += std::to_string(faults) + (faults == 1 ? " fault" : " faults");
        s += reps[i].exitCode() == 0 ? reps[i].count(Verdict::Accepted) ? "no new fault" : "no fault found" : !reps[i].complete || reps[i].count(Verdict::NotChecked) ? faults ? ", not checked to the end" : "not checked" : "";
        if (!reps[i].strict) s += uncounted(reps[i]);
        s += "\n";
    }
    if (!missing.empty()) s += "\nIn the menu, but not in this plan. Three dots mostly mean a window:\n";
    for (size_t i = 0; i < missing.size() && i < 20; i++) { s += "    "; addLine(s, missing[i]); }
    if (missing.size() > 20) s += "    and " + std::to_string(missing.size() - 20) + " more\n";
    return s;
}

}
