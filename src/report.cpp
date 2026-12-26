// SPDX-License-Identifier: GPL-3.0-or-later
#include "report.h"
#include "json.h"

#include <map>

namespace nomouse {
namespace {

std::string place(const Rect& r) {
    return std::to_string(r.x) + "," + std::to_string(r.y) + " size " + std::to_string(r.w) + "x" + std::to_string(r.h);
}
// Control characters from a program's own texts must not reach the terminal.
std::string clean(std::string s) {
    for (char& c : s) if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
    // U+0080 to U+009F. Some terminals take U+009B for the start of a command.
    for (size_t i = 0; i + 1 < s.size(); i++) if (s[i] == '\xC2' && static_cast<unsigned char>(s[i + 1]) < 0xA0) s.replace(i, 2, " ");
    return s;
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

std::string textReport(const Recording& r, const Report& rep) {
    std::string s = r.title.empty() ? clean(r.program) + "\n" : "window \"" + clean(r.title) + "\"\n";
    if (r.problem.empty()) s += "Tab: " + pass(rep.walk.forward) + ". Shift+Tab: " + pass(rep.walk.back) + ".\n";
    if (int added = addedCount(r)) s += std::to_string(added) + (added == 1 ? " element was" : " elements were") + " missing from UI Automation's list and came from the child windows.\n";
    for (const std::string& n : r.notes) s += clean(n) + "\n";
    if (r.sameWindow) s += "The opening keys brought up no new window, so this is the one from the start.\n";
    bool quiet = false;
    std::map<std::string, int> same;
    for (const Finding& f : rep.findings) if (f.verdict == Verdict::Unsure) same[f.why]++;
    std::map<std::string, int> shown;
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
            s += (quiet ? "" : "\n") + v + gap + clean(f.what);
            if (f.element >= 0) s += " at " + std::to_string(r.elements[f.element].rect.x) + "," + std::to_string(r.elements[f.element].rect.y);
            s += mark(f) + ": " + clean(f.was ? std::string(verdictName(*f.was)) + ", " + (f.reason.empty() ? "accepted without a reason" : f.reason) : f.why) + "\n";
            quiet = true;
            continue;
        }
        s += "\n" + v + gap + clean(f.what) + "\n";
        if (f.element >= 0) s += "    at " + place(r.elements[f.element].rect) + mark(f) + "\n";
        if (!f.where.empty()) s += "    in " + clean(f.where) + "\n";
        s += "    " + clean(f.why) + "\n";
    }
    for (const std::string& i : rep.idle) s += (quiet ? "" : "\n") + ("not needed   " + clean(i)) + ": on the list of accepted findings, but it did not come up\n", quiet = true;
    s += "\n";
    int faults = rep.count(Verdict::Unreachable) + rep.count(Verdict::Trap) + rep.count(Verdict::NoName);
    if (faults) s += std::to_string(rep.count(Verdict::Unreachable)) + " unreachable, " + std::to_string(rep.count(Verdict::Trap)) + " trap, " + std::to_string(rep.count(Verdict::NoName)) + " without a name";
    else s += rep.exitCode() == 2 ? "could not check everything" : rep.count(Verdict::Accepted) ? "no new fault" : "no fault found";
    if (int n = rep.count(Verdict::Accepted)) s += ", " + std::to_string(n) + " accepted";
    s += "; " + std::to_string(rep.count(Verdict::Unsure)) + " unsure. ";
    return s + std::to_string(rep.focused) + " of " + std::to_string(rep.controls) + " controls got focus.\n";
}

std::string jsonReport(const Recording& r, const Report& rep) {
    std::string s = "{\"program\":" + quoteJson(r.program) + ",\"window\":" + quoteJson(r.title) + ",\"exit\":" + std::to_string(rep.exitCode()) +
        ",\"controls\":" + std::to_string(rep.controls) + ",\"focused\":" + std::to_string(rep.focused) + ",\"added\":" + std::to_string(addedCount(r)) + ",\"unexplained\":" + std::to_string(rep.unexplained) + ",\"findings\":[";
    bool first = true;
    for (const Finding& f : rep.findings) {
        s += first ? "\n " : ",\n ";
        first = false;
        s += "{\"verdict\":" + quoteJson(verdictName(f.verdict)) + ",\"what\":" + quoteJson(f.what) + ",\"where\":" + quoteJson(f.where) + ",\"why\":" + quoteJson(f.why) + ",\"count\":" + std::to_string(f.count);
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
    for (const std::string& n : r.notes) s += (&n == &r.notes.front() ? "" : ",") + quoteJson(n);
    s += "],\"notNeeded\":[";
    for (const std::string& i : rep.idle) s += (&i == &rep.idle.front() ? "" : ",") + quoteJson(i);
    return s + "]}\n";
}

std::string githubReport(const Recording& r, const Report& rep) {
    auto escape = [](const std::string& t, bool property) {
        std::string o;
        for (char c : clean(t)) {
            if (c == '%') o += "%25";
            else if (property && c == ':') o += "%3A";
            else if (property && c == ',') o += "%2C";
            else o += c;
        }
        return o;
    };
    std::string s;
    const std::string window = r.title.empty() ? "" : " in window \"" + r.title + "\"";
    for (const Finding& f : rep.findings) {
        if (f.verdict == Verdict::OtherKey || f.verdict == Verdict::ArrowKeys || f.verdict == Verdict::Accepted) continue;
        const char* level = isFault(f.verdict) ? "error" : f.verdict == Verdict::NotChecked ? "warning" : "notice";
        s += std::string("::") + level + " title=" + escape("rsNoMouse: " + std::string(verdictName(f.verdict)), true) + "::" + escape(f.what + (f.element > 0 ? window : "") + ": " + f.why, false) + "\n";
    }
    for (const std::string& i : rep.idle) s += "::notice title=rsNoMouse%3A accepted finding not needed::" + escape(i + window + " is on the list, but it did not come up", false) + "\n";
    return s;
}

}
