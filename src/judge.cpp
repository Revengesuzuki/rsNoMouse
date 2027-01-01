// SPDX-License-Identifier: GPL-3.0-or-later
#include "judge.h"
#include "keys.h"
#include "order.h"

#include <algorithm>
#include <map>

namespace nomouse {
namespace {

bool web(const Element& e) { return e.framework == "Chrome" || e.framework == "Gecko"; }
bool worded(const std::string& s) { for (char c : s) if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return true; return false; }
bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

// Delphi names its classes TSomething, and the windows of Lazarus are just called "Window".
bool pascal(const std::string& c) { return c == "Window" || (c.size() > 1 && c[0] == 'T' && c[1] >= 'A' && c[1] <= 'Z'); }

// Same words, whatever the case, spacing or access key mark.
std::string plain(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '&' || c == '_') continue;
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Not more than 80 bytes, and no half letter at the end.
std::string cut(const std::string& s) {
    if (s.size() <= 80) return s;
    size_t n = 77;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) n--;
    return s.substr(0, n) + "...";
}

// Without the dots and the key behind it: "Open... (Ctrl+O)" and "Open" are the same words.
std::string bare(const std::string& s) {
    std::string out = plain(s);
    if (size_t at = out.find('('); at != std::string::npos && at > 0) out.erase(at);
    for (std::string_view dots : {"...", "\xE2\x80\xA6"}) if (size_t at = out.find(dots); at != std::string::npos) out.erase(at);
    while (!out.empty() && (out.back() == ' ' || out.back() == ':')) out.pop_back();
    return out;
}
bool shareWord(const std::string& a, const std::string& b) {
    if (a.find(b) != std::string::npos || b.find(a) != std::string::npos) return true;
    auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80; };
    for (size_t i = 0; i < a.size();) {
        size_t end = i;
        while (end < a.size() && letter(a[end])) end++;
        if (end - i >= 3) for (size_t at = b.find(a.substr(i, end - i)); at != std::string::npos; at = b.find(a.substr(i, end - i), at + 1))
            if ((at == 0 || !letter(b[at - 1])) && (at + end - i == b.size() || !letter(b[at + end - i]))) return true;
        i = end + 1;
    }
    return false;
}

// Qt gives a combo box the "access key" Down, which only opens it once it has the focus.
bool opensFrom(const std::string& k) { return !k.empty() && k != "Down" && k != "Up" && k != "Left" && k != "Right"; }

struct Judge {
    const Recording& r;
    Report out;
    const std::vector<Element>& all;
    std::vector<int> arrowsFrom;                 // the control that got focus and from which the arrow keys lead here

    std::vector<std::string> words, bares, entries;              // plain and bare names of the controls, bare ones of the menu entries

    // Names can be long and are compared again and again, so they are cleaned once.
    explicit Judge(const Recording& rec) : r(rec), all(rec.elements) {
        for (const Element& e : all) { words.push_back(plain(e.name)); bares.push_back(bare(e.name)); }
        for (const MenuEntry& m : r.menu) entries.push_back(bare(m.name));
    }

    template <class F> int above(int i, F&& f) const {
        for (int p = all[i].parent; p >= 0; p = all[p].parent) if (f(all[p])) return p;
        return -1;
    }
    int above(int i, std::initializer_list<Type> types) const {
        return above(i, [&](const Element& e) { return std::find(types.begin(), types.end(), e.type) != types.end(); });
    }
    bool gotFocus(int i) const {
        for (size_t j = 0; j < all.size(); j++) {
            if (!out.walk.reached[j] || !isInside(r, int(j), i)) continue;
            // Pages often sit inside the tab strip; only the strip and its tabs count for the strip.
            if (all[i].type == Type::Tab && int(j) != i && all[j].type != Type::TabItem) continue;
            return true;
        }
        return false;
    }
    void add(Verdict v, int i, std::string why, int count = 1) {
        Finding f{v, i, count, i >= 0 ? describe(all[i]) : r.title.empty() ? "Program " + r.program : "Window \"" + r.title + "\"", "", std::move(why)};
        if (i >= 0) for (int p = all[i].parent; p >= 0; p = all[p].parent) {
            if (p != 0 && blank(all[p].name)) continue;
            f.where = describe(all[p]) + (f.where.empty() ? "" : " > " + f.where);
        }
        out.findings.push_back(std::move(f));
    }

    // From everything that got the focus, on with the arrow keys as far as they go.
    void followArrows() {
        arrowsFrom.assign(all.size(), -1);
        std::vector<int> open;
        for (size_t i = 1; i < all.size(); i++) if (out.walk.reached[i]) { arrowsFrom[i] = int(i); open.push_back(int(i)); }
        while (!open.empty()) {
            int i = open.back();
            open.pop_back();
            for (int to : {all[size_t(i)].down, all[size_t(i)].up}) if (to > 0 && arrowsFrom[size_t(to)] < 0) { arrowsFrom[size_t(to)] = arrowsFrom[size_t(i)]; open.push_back(to); }
        }
    }

    // The number of the command this control sends to the window, 0 when it is not known.
    int command(int i) const {
        const Element& e = all[i];
        // WinForms, Delphi and Lazarus hand out numbers of their own to controls and menus alike.
        if (all[0].framework == "WinForm" || pascal(r.className)) return 0;
        if (e.command) return e.command;
        const std::string& id = e.automationId;                      // for a control right in the window, its number there
        if (e.parent != 0 || e.framework != "Win32" || id.empty() || id.size() > 6 || id.find_first_not_of("0123456789") != std::string::npos) return 0;
        return std::stoi(id);
    }
    struct InMenu { const MenuEntry* entry = nullptr; bool sure = false; };
    // Sure means that the entry sends the same command and that the names do not speak against it.
    InMenu menuFor(int i) const {
        const int id = command(i);
        const std::string& name = bares[size_t(i)];
        InMenu found;
        for (size_t k = 0; k < r.menu.size(); k++) {
            const MenuEntry& m = r.menu[k];
            const std::string& other = entries[k];
            if (id && m.id == id && (name.empty() || other.empty() || shareWord(name, other))) return {&m, true};
            if (!found.entry && !name.empty() && name == other) found.entry = &m;
        }
        return found;
    }
    static std::string menuText(const MenuEntry& m) {
        std::string keys = m.keys;
        if (!m.shortcut.empty()) keys += (keys.empty() ? "" : ", or ") + m.shortcut;
        return "\"" + m.path + "\"" + (keys.empty() ? "" : " (" + keys + ")");
    }
    // A key the control or its text declares. Empty without one.
    static std::string declared(const Element& e) {
        if (opensFrom(e.accessKey)) return e.accessKey;
        if (!e.shortcut.empty()) return e.shortcut;
        std::string k = shortcutIn(e.name);
        return k.empty() ? shortcutIn(e.help) : k;
    }

    void closedGroup(int g, const std::vector<int>& list) {
        const std::string n = std::to_string(list.size()) + (list.size() == 1 ? " control" : " controls");
        const std::string start = "no key we sent got into this group with " + n;
        if (int from = arrowsFrom[size_t(g)]; from > 0) return add(Verdict::ArrowKeys, g, "Tab does not stop here; in a dialog the arrow keys lead here from " + describe(all[size_t(from)]) + ". They were not tried", int(list.size()));
        std::string example;
        std::vector<int> rest;
        size_t named = 0;
        for (int i : list) {
            const InMenu m = menuFor(i);
            const std::string key = declared(all[i]);
            if (example.empty()) example = m.sure ? "the menu entry " + menuText(*m.entry) : !key.empty() ? key + " for " + describe(all[i]) : "";
            if (m.sure || !key.empty()) continue;
            if (m.entry) named++; else rest.push_back(i);
        }
        if (rest.empty() && !named) return add(Verdict::OtherKey, g, "Tab does not enter this group; everything in it has another key, for example " + example, int(list.size()));
        std::string doubt = "; the menu has entries with the same names";
        if (rest.size() == list.size() && r.menu.empty()) doubt = "; a menu may offer the same commands";
        else if (!rest.empty()) {
            std::vector<std::string> names;
            for (int i : rest) names.push_back(describe(all[size_t(i)]));
            doubt = ". No other key and no menu entry was found for " + few(names);
        }
        add(Verdict::Unsure, g, start + doubt, int(list.size()));
        out.findings.back().also = rest.empty() ? list : rest;
    }

    static bool holder(Type t) { return t == Type::List || t == Type::Tree || t == Type::DataGrid || t == Type::Tab; }

    // Is this a control a person would want to use? Parts and decoration are left out here.
    bool wanted(int i) const {
        const Element& e = all[i];
        switch (e.type) {
            case Type::Button: case Type::CheckBox: case Type::ComboBox: case Type::Edit: case Type::Hyperlink:
            case Type::List: case Type::RadioButton: case Type::Slider: case Type::Spinner: case Type::Tab:
            case Type::Tree: case Type::DataGrid: case Type::SplitButton: break;
            case Type::MenuItem:
                // What Windows calls the buttons of a toolbar that has only words on them.
                if (e.parent <= 0 || all[size_t(e.parent)].type != Type::ToolBar || all[size_t(e.parent)].framework != "Win32") return false;
                break;
            case Type::Custom: case Type::Image:
                // Qt gives every label an Invoke pattern.
                if (!e.clickable || e.framework == "Qt") return false;
                break;
            default: return false;
        }
        if (!e.enabled || e.offscreen || e.rect.w < 3 || e.rect.h < 3) return false;
        if (r.window.w > 0 && !r.window.touches(e.rect)) return false;
        if (e.className == "ItemsControl") return false;             // WPF layout, not a list box
        // WPF gives the focus to the entries of a list, so there is nothing to stop at in an empty one.
        if (e.framework == "WPF" && (e.type == Type::List || e.type == Type::DataGrid) && !out.walk.reached[size_t(i)] && (size_t(i) + 1 == all.size() || all[size_t(i) + 1].parent != i)) return false;
        if (e.className == "QToolBarExtension") return false;        // the arrow for what does not fit into a toolbar
        if (above(i, {Type::TitleBar, Type::ScrollBar, Type::Slider, Type::Spinner, Type::ComboBox, Type::Menu, Type::MenuBar, Type::MenuItem, Type::Header, Type::StatusBar}) >= 0
            && !(above(i, {Type::StatusBar}) >= 0 && e.focusable)) return false;
        const Element& p = all[std::max(e.parent, 0)];
        if (e.parent > 0 && (p.type == Type::SplitButton || (p.type == Type::Button && e.type == Type::SplitButton))) return false;
        return true;
    }

    static bool windowButton(const Element& e, const Rect& w) {
        static constexpr std::string_view ids[] = {"MinimizeButton", "MaximizeButton", "RestoreButton", "CloseButton",
            "PART_MinimizeButton", "PART_MaximizeButton", "PART_RestoreButton", "PART_CloseButton"};
        static constexpr std::string_view names[] = {"minimize", "maximize", "restore", "close"};
        bool corner = e.rect.y - w.y < 40 && e.rect.x > w.x + w.w / 2;
        if (!corner || (e.type != Type::Button && e.type != Type::Image)) return false;
        std::string n = plain(e.name);
        // Programs put a word in front of it, "CaptionCloseButton" for example.
        return std::any_of(std::begin(ids), std::begin(ids) + 4, [&](std::string_view id) { return e.automationId.ends_with(id); }) || std::find(std::begin(ids), std::end(ids), e.automationId) != std::end(ids) || std::find(std::begin(names), std::end(names), n) != std::end(names);
    }

    // What the control says about itself. Empty when it claims it can take focus.
    static std::string cannotFocus(const Element& e) {
        if (e.tabStop) return *e.tabStop ? "" : "it has no Tab stop style (WS_TABSTOP)";
        return e.focusable ? "" : "it reports that it cannot take keyboard focus";
    }

    std::string walkText() const {
        auto one = [&](const Pass& p) {
            return std::to_string(p.stops.size()) + (p.stops.size() == 1 ? " stop" : " stops");
        };
        return "Tab made a full round (" + one(out.walk.forward) + ") and so did Shift+Tab (" + one(out.walk.back) + ")";
    }

    int textInside(int i) const {
        for (size_t j = size_t(i) + 1; j < all.size(); j++) if (all[j].type == Type::Text && !blank(all[j].name) && isInside(r, int(j), i)) return int(j);
        return -1;
    }

    // Tooltips can be long, and Qt writes them in HTML.
    static std::string brief(const std::string& s) {
        std::string t;
        bool tag = false;
        for (size_t k = 0; k < s.size(); k++) {
            char c = s[k];
            const char next = k + 1 < s.size() ? s[k + 1] : ' ';
            if (c == '<' && (next == '/' || next == '!' || (next >= 'a' && next <= 'z'))) tag = true;
            else if (c == '>' && tag) { tag = false; c = ' '; }
            if (tag) continue;
            if (c == '\n' || c == '\r' || c == '\t') c = ' ';
            if (c != ' ' || (!t.empty() && t.back() != ' ')) t += c;
        }
        while (!t.empty() && t.back() == ' ') t.pop_back();
        return tag || blank(t) ? cut(s) : cut(t);
    }
    static std::string few(const std::vector<std::string>& names) {
        std::string s;
        for (size_t k = 0; k < names.size() && k < 5; k++) s += (k ? ", " : "") + names[k];
        return names.size() > 5 ? s + " and " + std::to_string(names.size() - 5) + " more" : s;
    }
    // One line for all controls with the same doubt.
    void together(std::vector<int> list, const std::string& one, const std::string& many) {
        if (list.empty()) return;
        add(Verdict::Unsure, list.front(), list.size() == 1 ? one : "this and " + std::to_string(list.size() - 1) + " more " + many, int(list.size()));
        list.erase(list.begin());
        out.findings.back().also = std::move(list);
    }

    void names() {
        std::vector<int> away, hinted;
        std::vector<std::string> hints;
        auto hint = [&](int i) { hinted.push_back(i); hints.push_back("\"" + brief(all[size_t(i)].help) + "\""); };
        for (size_t i = 1; i < all.size(); i++) {
            const Element& e = all[i];
            if (!out.walk.reached[i] || !blank(e.name)) continue;
            bool control = false;
            switch (e.type) {
                case Type::Button: case Type::CheckBox: case Type::ComboBox: case Type::Edit: case Type::Hyperlink:
                case Type::RadioButton: case Type::Slider: case Type::Spinner: case Type::SplitButton: control = true; break;
                default: break;
            }
            // Hidden panels keep their old place. A name matters less than how the focus got there.
            if (r.window.w > 0 && !r.window.touches(e.rect)) away.push_back(int(i));
            // What stands in a combo box is its value and no name.
            else if (e.type == Type::ComboBox && !blank(e.help)) hint(int(i));
            else if (int t = textInside(int(i)); control && t > 0) add(Verdict::Unsure, int(i), "it got focus and has no name of its own, but the text \"" + all[t].name + "\" is inside it");
            else if (!control) {
                if (holder(e.type) || e.type == Type::Custom) add(Verdict::Unsure, int(i), "it got focus and has no name, but a screen reader may read what is inside");
            } else if (int p = e.parent; p > 0 && e.type == Type::Edit && (all[p].type == Type::Edit || all[p].type == Type::ComboBox || all[p].type == Type::Spinner) && !blank(all[p].name))
                add(Verdict::Unsure, int(i), "it got focus and has no name, but it is the inner part of " + describe(all[p]));
            else if (e.late) add(Verdict::Unsure, int(i), "it got focus and has no name, but it was missing from the list, so what it belongs to is not known");
            else if (!blank(e.help)) hint(int(i));
            else if (e.framework == "DirectUI") add(Verdict::Unsure, int(i), "it got focus and has no name, but this part is Windows' own, not the program's");
            else add(Verdict::NoName, int(i), "it got focus, and its name is empty");
        }
        together(away, "it got focus although its place is outside the window, and it has no name", "without a name got focus although their place is outside the window");
        together(hinted, "it got focus and has no name, only the help text " + (hints.empty() ? "" : hints[0]), "got focus and have no name, only a help text: " + few(hints) + ". A screen reader can read that, but it is no name");
    }

    // Is anything drawn where this control is?
    bool painted(const Rect& a) const {
        const Picture& p = r.picture;
        const int left = std::max(a.x - p.x, 0) / Picture::cell, top = std::max(a.y - p.y, 0) / Picture::cell;
        for (int y = top; y < p.rows && p.y + y * Picture::cell < a.bottom(); y++)
            for (int x = left; x < p.cols && p.x + x * Picture::cell < a.right(); x++) if (p.busy[size_t(y) * size_t(p.cols) + size_t(x)]) return true;
        return false;
    }
    // Controls that had the focus while nothing in the window showed it, neither when it came nor when it went.
    // Lists, tab strips and boxes for text are left out. An empty list of Windows itself shows nothing either.
    void signs() {
        struct Seen { bool came = false, went = false, forth = false, back = false, shown = false; };
        std::vector<Seen> seen(all.size());
        bool any = false;                                            // the pictures of this window can show a focus
        int here = focusOf(r, r.start);
        for (const Step& s : r.steps) {
            const int to = focusOf(r, s);
            auto look = [&](int i, const std::optional<int>& changed, bool Seen::* way) {
                if (i <= 0 || !changed) return;
                Seen& c = seen[size_t(i)];
                c.*way = true;
                (s.key == Key::ShiftTab ? c.back : c.forth) = true;
                if (*changed) c.shown = any = true;
            };
            look(to, s.came, &Seen::came);
            look(here, s.went, &Seen::went);
            here = to;
        }
        std::vector<int> silent, hidden;
        for (size_t i = 1; i < all.size(); i++) {
            const Seen& c = seen[i];
            const Type t = all[i].type;
            if (c.shown || !c.came || !c.went || !c.forth || !c.back) continue;
            if (t != Type::Button && t != Type::CheckBox && t != Type::RadioButton && t != Type::Hyperlink && t != Type::SplitButton && t != Type::Slider && t != Type::ComboBox) continue;
            (painted(all[i].rect) ? silent : hidden).push_back(int(i));
        }
        together(hidden, "it got focus, but nothing is drawn in its place", "got focus, but nothing is drawn in their place");
        // Some windows cannot be photographed, and then nothing ever changes.
        if (!any) together(silent, "it got focus and nothing in the window showed it. No other control showed it either, so the pictures may be at fault", "got focus and nothing in the window showed it. No other control showed it either, so the pictures may be at fault");
        else for (int i : silent) add(Verdict::NoSign, i, "it got focus with Tab and with Shift+Tab, and nothing in the window changed when it came and when it went");
    }

    // Stops that Tab leaves out on its way and gets to later. On web pages places change while Tab goes round, and nothing was measured there.
    void jumps() {
        out.order = tabRound(r, out.walk);
        if (out.walk.strange || out.walk.late || out.walk.conflict || out.walk.unseen) return;
        std::vector<int> round;
        for (int i : out.order) if (!web(all[size_t(i)])) round.push_back(i);
        if (round.size() != out.order.size()) return;
        const std::vector<Jump> found = findJumps(r, round);
        std::vector<int> passed;
        for (const Jump& j : found) passed.insert(passed.end(), j.passed.begin(), j.passed.end());
        if (found.size() > 5) {
            std::vector<std::string> names;
            for (int i : passed) names.push_back(describe(all[size_t(i)]));
            add(Verdict::OutOfOrder, passed.front(), "Tab leaves out this and " + std::to_string(passed.size() - 1) + " more on its way and gets to them later: " + few(names), int(passed.size()));
            out.findings.back().also.assign(passed.begin() + 1, passed.end());
            return;
        }
        for (const Jump& j : found) {
            const std::string more = j.passed.size() == 1 ? "" : ". " + std::to_string(j.passed.size() - 1) + (j.passed.size() == 2 ? " more comes" : " more come") + " right after it";
            if (j.group < 0) add(Verdict::OutOfOrder, j.passed[0], "Tab passes it on the way from " + describe(all[size_t(j.from)]) + " to " + describe(all[size_t(j.to)]) + " and gets here later");
            else if (j.guest) add(Verdict::OutOfOrder, j.passed[0], "Tab comes here from the middle of " + describe(all[size_t(j.group)]) + " and then goes back into that group" + more, int(j.passed.size()));
            else add(Verdict::OutOfOrder, j.passed[0], "it stands in " + describe(all[size_t(j.group)]) + ", but Tab leaves that group first and comes back later" + more, int(j.passed.size()));
            out.findings.back().also.assign(j.passed.begin() + 1, j.passed.end());
        }
    }

    // True when Tab could not leave one control. Fills in the trap verdict.
    bool stuck() {
        const Walk& w = out.walk;
        if (w.forward.end != End::Stuck) return false;
        int at = w.forward.stuckOn;
        bool others = false, earlier = false;                        // earlier: only the walk's first control, or Shift+Tab, got there
        for (int s : w.forward.stops) others |= s != at;
        for (size_t i = 1; i < all.size() && !others; i++)
            if (wanted(int(i)) && !isInside(r, int(i), at) && !isInside(r, at, int(i)) && above(int(i), {Type::ToolBar, Type::ListItem, Type::TreeItem, Type::DataItem}) < 0 &&
                (all[i].tabStop ? *all[i].tabStop : all[i].focusable)) (w.reached[i] ? earlier : others) = true;
        if (!others && !earlier) return false;                       // the only stop in the window
        // From cell to cell and never out of the table.
        const int table = above(at, {Type::Table, Type::DataGrid, Type::List, Type::Tree});
        if (table > 0 && w.back.end == End::Stuck && w.back.stuckOn != at && isInside(r, w.back.stuckOn, table)) {
            add(Verdict::Unsure, table, "Tab and Shift+Tab go from cell to cell and end at the last and the first one, and Ctrl+Tab does not leave it either");
            return true;
        }
        if (w.back.end != End::Stuck || w.back.stuckOn != at) {
            add(Verdict::Unsure, at, "Tab and Ctrl+Tab do not leave it, Shift+Tab does");
            return true;
        }
        const std::string tried = "Tab, Shift+Tab" + std::string(r.leave.empty() ? " and Ctrl+Tab" : ", Ctrl+Tab and " + r.leave) + " all leave the focus here";
        // One window can draw many controls and move between them without telling anyone.
        const char* seen = w.drawn > w.still ? ", and its picture changes with Tab, so the focus seems to move inside" : ", so the focus may move inside unseen";
        switch (all[at].type) {
            case Type::Pane: case Type::Window: case Type::Group: case Type::Custom: case Type::Document: case Type::Unknown:
                add(Verdict::Unsure, at, tried + ". It is no known kind of control" + seen);
                return true;
            case Type::Table: case Type::DataGrid: case Type::List: case Type::Tree:
                if (w.drawn <= w.still) break;
                add(Verdict::Unsure, at, tried + ". Its picture changes with Tab, so Tab may go from one cell to the next and get out after the last one");
                return true;
            default: break;
        }
        if (all[at].framework == "DirectUI") add(Verdict::Unsure, at, tried + ". This part is Windows' own, not the program's");
        else if (w.silent > 0 && w.typed == 0 && !others) add(Verdict::Unsure, at, tried + ", and Tab did not type anything either. Every other Tab stop had the focus earlier, so no control is known to wait behind it");
        else if (w.silent > 0 && w.typed == 0) add(Verdict::Trap, at, tried + ", and Tab did not type anything either");
        else if (w.typed > 0) add(Verdict::Unsure, at, tried + ". It is an editor that uses Tab; check that people are told how to leave");
        else add(Verdict::Unsure, at, tried + ". Whether Tab typed something could not be read");
        return true;
    }

    // What the user can do about a control that keeps Tab.
    std::string leaveHint() const {
        if (!r.leave.empty()) return "";
        const std::string& c = all[size_t(out.walk.forward.stuckOn)].className;
        if (c.find("cm-content") != std::string::npos || c.find("inputarea") != std::string::npos) return ". Editors of this kind let Tab go after Ctrl+M, unless the program uses that key itself: try --leave ctrl+m";
        return ". If a key leads out of it, name it with --leave";
    }

    // Nothing to walk. All that is left is what Tab did to the picture.
    std::string pictureText() const {
        const Walk& w = out.walk;
        int keys = w.drawn + w.still;
        if (keys == 0) return "";
        if (w.drawn > w.still) return ". Its picture changed after " + std::to_string(w.drawn) + " of " + std::to_string(keys) + (keys == 1 ? " Tab" : " Tabs") + ", so it seems to handle Tab itself";
        if (w.drawn == 0) return ". Nothing on the screen changed after Tab either";
        return "";
    }

    std::string cutText() const {
        if (r.cut.empty()) return "the recording ends before the walk does";
        int sum = 0;
        for (const Step& s : r.steps) sum += s.ms;
        size_t n = r.steps.size();
        std::string t = r.cut + ". " + std::to_string(n) + (n == 1 ? " key" : " keys") + " went out until then";
        if (n) { int tenths = int(sum / int(n) / 100); t += ", each took " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " seconds to settle"; }
        return t;
    }

    // Containers say nothing about what is drawn in them.
    bool explains(int i) const {
        const Element& e = all[i];
        if (e.offscreen) return false;
        switch (e.type) {
            case Type::Window: case Type::Pane: case Type::Group: case Type::Tab: case Type::Unknown: return false;
            case Type::Custom: case Type::Document: case Type::TabItem:
                for (size_t j = size_t(i) + 1; j < all.size(); j++) if (all[j].parent == i) return false;
                return e.type != Type::Custom || !blank(e.name);
            default: return true;
        }
    }

    // Of the 40 pixel squares with something drawn in them, the share in percent that no element touches.
    // -1 without a picture. Some controls count as known although they draw themselves.
    int unexplained(const std::vector<int>& drawn = {}) const {
        constexpr int side = 5;
        const Picture& p = r.picture;
        int busy = 0, left = 0;
        std::vector<Rect> known;
        for (size_t i = 1; i < all.size(); i++) if (explains(int(i)) || std::find(drawn.begin(), drawn.end(), int(i)) != drawn.end()) known.push_back(all[i].rect);
        for (int y = 0; y < p.rows; y += side) for (int x = 0; x < p.cols; x += side) {
            int cells = 0;
            for (int j = y; j < std::min(y + side, p.rows); j++) for (int i = x; i < std::min(x + side, p.cols); i++) cells += p.busy[size_t(j) * size_t(p.cols) + size_t(i)];
            if (cells < 2) continue;
            // A thin line from top to bottom divides the window, no text is that narrow.
            int across = 0;
            for (int i = x; i < std::min(x + side, p.cols); i++) {
                bool any = false;
                for (int j = y; j < std::min(y + side, p.rows); j++) any |= p.busy[size_t(j) * size_t(p.cols) + size_t(i)];
                across += any;
            }
            if (across == 1 && x + 1 < p.cols) continue;
            busy++;
            Rect s{p.x + x * Picture::cell, p.y + y * Picture::cell, side * Picture::cell, side * Picture::cell};
            left += std::none_of(known.begin(), known.end(), [&](const Rect& k) { return k.touches(s); });
        }
        return busy < 10 ? -1 : left * 100 / busy;
    }

    // Areas that draw themselves and are a Tab stop like any other control: a list, a map, a page of text.
    // With no two controls next to them the area may be the whole program.
    std::vector<int> drawnStops() const {
        std::vector<int> found;
        for (size_t i = 1; i < all.size(); i++) {
            const Type t = all[i].type;
            if (!out.walk.reached[i] || explains(int(i)) || (t != Type::Pane && t != Type::Group && t != Type::Custom)) continue;
            int beside = 0;
            bool holds = false;
            for (size_t j = 1; j < all.size() && !holds; j++) {
                if (j == i) continue;
                const bool in = isInside(r, int(j), int(i));
                holds = in && (out.walk.reached[j] || wanted(int(j)));
                beside += !in && wanted(int(j)) && gotFocus(int(j));
            }
            if (!holds && beside >= 2) found.push_back(int(i));
        }
        return found;
    }

    // The dialog of a web page that held every stop, -1 without one. The walked window itself is none. Child windows of a Win32 program are something else.
    int dialog() const {
        const Walk& w = out.walk;
        if (w.forward.stops.empty()) return -1;
        return above(w.forward.stops[0], [&](const Element& e) {
            if (e.type != Type::Window || !web(e)) return false;
            const int d = int(&e - all.data());
            if (d == 0) return false;
            for (const Pass* p : {&w.forward, &w.back}) for (int s : p->stops) if (!isInside(r, s, d)) return false;
            return true;
        });
    }

    std::string dismissHint(int open) const {
        std::string names;
        int n = 0;
        for (size_t i = size_t(open); i < all.size(); i++) if (all[i].type == Type::Button && all[i].clickable && all[i].enabled && !blank(all[i].name) && isInside(r, int(i), open) && n++ < 4) names += (names.empty() ? "" : ", ") + ("\"" + all[i].name + "\"");
        return ". --dismiss presses a button before the walk" + (names.empty() ? "" : ", here there are " + names);
    }

    std::string noFocus() const {
        const Step& s = r.steps.back();
        if (s.strange) return "the focus is on something outside the list";
        const size_t seen = out.walk.forward.stops.size();
        if (seen && (s.uia == 0 || s.win32 == 0)) return "after " + std::to_string(seen) + (seen == 1 ? " control" : " controls") + " the focus went to something that Windows only knows as the window itself, and " + std::to_string(out.walk.lost) + " more keys did not lead out of it";
        if (s.uia == 0 || (s.uia < 0 && s.win32 == 0)) return "Tab does not bring the focus to any control, it stays on the window itself";
        return "the focus could not be read";
    }

    void run() {
        out.walk = follow(r);
        const Walk& w = out.walk;
        auto stop = [&](const std::string& why) { add(Verdict::NotChecked, -1, why); };
        if (!r.problem.empty()) return stop(r.problem);
        if (all.empty()) return stop("no window was read");

        // Some toolkits make the menu bar a Tab stop. That is fine unless Tab never leaves it.
        bool menuOnly = !w.forward.stops.empty();
        for (int i : w.forward.stops) menuOnly &= all[i].type == Type::MenuItem || all[i].type == Type::Menu || all[i].type == Type::MenuBar;
        bool inMenu = menuOnly && (w.forward.end == End::Round || w.forward.end == End::Stuck);
        if (r.sameWindow && (inMenu || r.start.menu)) return stop("the opening keys opened a menu and picked nothing in it, so no window came up. Add the letter of a menu entry");
        if (inMenu) return stop("the keyboard stayed inside a menu");

        auto ended = [](const Pass& p) { return p.end == End::Round || p.end == End::Stuck; };
        const Pass& last = ended(w.forward) ? w.back : w.forward;
        switch (last.end) {
            case End::Running: stop(r.cut.empty() && w.lost >= 3 ? noFocus() : cutText()); break;     // saved by a version that gave up earlier
            case End::NoFocus: stop(noFocus()); break;
            case End::Menu: stop("a menu was open and kept the keyboard"); break;
            case End::Away: stop("another window came to the front, so the walk stopped"); break;
            case End::Limit: stop("the walk did not end within " + std::to_string(maxSteps) + " keys"); break;
            default: out.complete = true;
        }
        names();
        signs();
        std::vector<int> freed;
        for (auto& [i, key] : w.leftWith) if (key == Key::Leave && std::find(freed.begin(), freed.end(), i) == freed.end()) {
            freed.push_back(i);
            add(Verdict::OtherKey, i, "Tab stays here, " + r.leave + " leads out");
        }
        out.unexplained = unexplained();
        bool blocked = out.complete && stuck();
        if (blocked) out.complete = false;

        std::vector<int> missed;
        for (size_t i = 1; i < all.size(); i++) {
            if (!wanted(int(i))) continue;
            out.controls++;
            if (gotFocus(int(i))) out.focused++; else missed.push_back(int(i));
        }
        ownedWindows(missed);
        // What lies behind an open dialog is locked away on purpose.
        const int open = out.complete ? dialog() : -1;
        const size_t before = missed.size();
        if (open > 0) std::erase_if(missed, [&](int i) { return !isInside(r, i, open); });
        const size_t behind = before - missed.size();
        out.controls -= int(behind);
        if (behind || (open > 0 && out.unexplained >= maxUnexplained))
            stop("a dialog in the window, " + describe(all[size_t(open)]) + ", keeps the focus. What is behind it was not checked" + (behind ? ", among it " + std::to_string(behind) + (behind == 1 ? " control" : " controls") : "") + dismissHint(open));
        if (out.controls == 0) {
            out.complete = false;
            // Without controls it says little that the focus was not on one.
            if (last.end == End::NoFocus) std::erase_if(out.findings, [](const Finding& f) { return f.verdict == Verdict::NotChecked; });
            if (!out.count(Verdict::NotChecked)) stop("the program shows no controls to UI Automation" + pictureText());
            return;
        }
        if (out.complete && out.focused == 0) stop((w.forward.end == End::Stuck ? "Tab stays on " + describe(all[size_t(w.forward.stuckOn)]) + ", and" : std::string("Tab went round, but")) + (out.controls == 1 ? std::string(" the only control did not get the focus") : " not one of the " + std::to_string(out.controls) + " controls got the focus") + (w.forward.end == End::Stuck ? leaveHint() : ""));
        if (out.complete && open < 0 && out.unexplained >= maxUnexplained) {
            const std::vector<int> drawn = drawnStops();
            if (const int rest = unexplained(drawn); rest < maxUnexplained) {
                out.unexplained = rest;
                for (int i : drawn) add(Verdict::Unsure, i, "Tab stops here, but Windows does not know what is drawn inside. Check that the arrow keys reach everything in it");
            }
        }
        // What the program draws by itself may hold controls that nobody told us about.
        if (open < 0 && out.unexplained >= maxUnexplained) stop(std::to_string(out.unexplained) + "% of what the window shows belongs to no control Windows knows of. If there are controls in it, they were not checked" + (blocked ? "" : pictureText()));
        if (!out.complete) {
            if (blocked && !missed.empty()) add(Verdict::NotChecked, -1, "the walk could not get past that control; " + std::to_string(missed.size()) + (missed.size() == 1 ? " control was" : " controls were") + " not checked" + (w.forward.stuckOn >= 0 ? leaveHint() : ""), int(missed.size()));
            return;
        }
        // A loop that leaves out earlier stops may be a trap or just a one-way first stop.
        const Pass& f = w.forward;
        if (f.end == End::Round && f.loopFrom > 0) {
            int shut = 0;
            for (size_t k = 0; k < f.loopFrom; k++)
                shut += wanted(f.stops[k]) && std::find(w.back.stops.begin(), w.back.stops.end(), f.stops[k]) == w.back.stops.end();
            if (shut) add(Verdict::Unsure, f.stops[f.loopFrom], "from here Tab goes round in a loop that never returns to " + std::to_string(shut) + (shut == 1 ? " earlier control" : " earlier controls"), shut);
        }
        jumps();
        const size_t from = out.findings.size();
        judgeMissed(missed);
        if (!w.late && !w.strange && out.focused) return;
        // The walk says nothing about the controls it left out, so one line has to do for all of them.
        int left = 0;
        std::vector<std::string> names;
        std::vector<int> each;
        for (size_t k = from; k < out.findings.size();) {
            const Finding& doubt = out.findings[k];
            if (doubt.verdict != Verdict::Unsure) { k++; continue; }
            left += doubt.count;
            names.push_back(doubt.what);
            // A toolbar stands for the buttons in it.
            if (doubt.also.empty() || !isInside(r, doubt.also[0], doubt.element)) each.push_back(doubt.element);
            each.insert(each.end(), doubt.also.begin(), doubt.also.end());
            out.findings.erase(out.findings.begin() + long(k));
        }
        if (!w.late && !w.strange) return;
        stop("some controls got focus that were missing from the list, so more may be missing" + (left ? ". Tab left out " + std::to_string(left) + (left == 1 ? " control: " : " controls: ") + few(names) : std::string()));
        out.findings.back().also = std::move(each);
        out.complete = false;
    }

    // The buttons of a calculator are pressed with the keys that are printed on them.
    void numberPads(std::vector<int>& list) {
        std::map<int, unsigned> digits;
        for (size_t i = 1; i < all.size(); i++) if (all[i].type == Type::Button && all[i].name.size() == 1 && all[i].name[0] >= '0' && all[i].name[0] <= '9') digits[all[i].parent] |= 1u << (all[i].name[0] - '0');
        for (auto& [parent, seen] : digits) if (seen == 0x3FF) {
            std::vector<int> pad;
            std::erase_if(list, [&, p = parent](int i) { const bool in = all[size_t(i)].parent == p && all[size_t(i)].type == Type::Button; if (in) pad.push_back(i); return in; });
            together(pad, "Tab leaves out this button next to the digits 0 to 9; keys like these can usually be typed", "next to the digits 0 to 9 are left out by Tab; keys like these can usually be typed");
        }
    }

    // Close and Float in the title of a docked panel, and the tabs of panels that lie on top of each other.
    static bool docking(const Element& e) { return e.className.find("DockWidgetTitle") != std::string::npos || e.className == "QMainWindowTabBar"; }
    void docks(std::vector<int>& list) {
        std::vector<int> found;
        std::erase_if(list, [&](int i) { const bool in = docking(all[size_t(i)]); if (in) found.push_back(i); return in; });
        together(found, "Tab did not stop here; Qt adds this to a docked panel by itself, and the menu usually has an entry for the panel", "are left out by Tab. Qt adds them to docked panels by itself, and the menu usually has an entry for each panel");
    }

    // The entries of a menu that the program draws by itself, as far as they can be seen without opening it.
    std::string drawnMenu() const {
        std::string names;
        int n = 0;
        if (!r.menu.empty()) return names;
        for (size_t i = 1; i < all.size(); i++) {
            const Element& e = all[i];
            if (e.type != Type::MenuItem || e.offscreen || blank(e.name) || above(int(i), {Type::TitleBar}) >= 0) continue;
            const Type t = all[size_t(std::max(e.parent, 0))].type;
            if (t != Type::MenuBar && (t != Type::Menu || web(e))) continue;
            if (n++ < 3) names += (names.empty() ? "" : ", ") + e.name;
        }
        return n > 3 ? names + " and " + std::to_string(n - 3) + " more" : names;
    }

    // A button that Tab reaches and that opens a menu, -1 without one. Nothing says what is in the menu.
    int menuButton() const {
        for (size_t i = 1; i < all.size(); i++) {
            const Element& e = all[i];
            if (!out.walk.reached[i] || !e.enabled || web(e)) continue;
            if (e.type == Type::SplitButton || (e.popup && (e.type == Type::Button || e.type == Type::MenuItem))) return int(i);
            // Qt keeps to itself that a button has a menu. It is the tool buttons with a word on them that usually do.
            if (e.type == Type::Button && e.framework == "Qt" && e.className.find("ToolButton") != std::string::npos && worded(e.name)) return int(i);
        }
        return -1;
    }

    // UI Automation lists a dialog under the window it belongs to. Tab does not go from one to the other.
    void ownedWindows(std::vector<int>& missed) {
        for (size_t w = 1; w < all.size(); w++) {
            if (all[w].type != Type::Window || all[w].parent != 0 || web(all[w]) || gotFocus(int(w))) continue;
            // Docked panels of Qt call themselves windows too, but they have no title bar of Windows.
            if (std::none_of(all.begin() + long(w), all.end(), [&](const Element& e) { return e.type == Type::TitleBar && e.parent == int(w); })) continue;
            const int inside = int(std::erase_if(missed, [&](int i) { return isInside(r, i, int(w)); }));
            out.controls -= inside;
            if (inside) add(Verdict::Unsure, int(w), "it is a window of its own in front of this one and was not walked. " + std::to_string(inside) + (inside == 1 ? " control is" : " controls are") + " in it", inside);
        }
    }

    void judgeMissed(const std::vector<int>& missed) {
        const Walk& w = out.walk;
        followArrows();
        std::map<int, std::vector<int>> groups;                      // toolbar, item list or tab strip
        std::map<int, std::vector<int>> radios;
        std::vector<int> single;
        for (int i : missed) {
            const Element& e = all[i];
            if (e.type == Type::RadioButton) { radios[e.parent].push_back(i); continue; }
            int g = above(i, {Type::ToolBar});
            if (g < 0) g = above(i, {Type::ListItem, Type::TreeItem, Type::DataItem, Type::Table});
            if (g > 0 && all[g].type != Type::ToolBar) { int h = above(g, {Type::List, Type::Tree, Type::DataGrid, Type::Table}); if (h > 0) g = h; }
            if (g < 0) { int t = above(i, {Type::TabItem}); if (t > 0 && all[t].rect.holds(e.rect)) g = t; }
            if (g > 0) groups[g].push_back(i); else single.push_back(i);
        }
        for (auto& [g, list] : groups) {
            std::string n = std::to_string(list.size()) + (list.size() == 1 ? " control" : " controls");
            if (gotFocus(g)) add(Verdict::ArrowKeys, g, "Tab enters this group; the arrow keys were not tried for " + n + " inside", int(list.size()));
            else closedGroup(g, list);
        }
        std::map<int, int> folded;
        for (auto& [p, list] : radios) {
            bool any = false, arrows = true;
            for (size_t j = 0; j < all.size(); j++) if (all[j].parent == p && all[j].type == Type::RadioButton && w.reached[j]) { any = true; arrows &= all[j].down > 0 || all[j].up > 0; }
            // In a radio group Tab stops at one button and the arrows do the rest. A dialog can hold several groups,
            // and if it is known where the arrows lead, they tell which buttons belong to the one with the stop.
            if (any && arrows) out.focused += int(std::erase_if(list, [&](int i) { return arrowsFrom[size_t(i)] > 0; }));
            else if (any) { out.focused += int(list.size()); continue; }
            // One line for each group that is left, the arrows would do the rest there too.
            const bool known = std::any_of(list.begin(), list.end(), [&](int i) { return all[size_t(i)].down > 0 || all[size_t(i)].up > 0; });
            while (!list.empty()) {
                std::vector<int> open{list.front()}, group;
                if (!any && !known) group = list;
                while (!open.empty()) {
                    const int i = open.back();
                    open.pop_back();
                    if (i <= 0 || std::find(group.begin(), group.end(), i) != group.end()) continue;
                    group.push_back(i);
                    open.insert(open.end(), {all[size_t(i)].down, all[size_t(i)].up});
                }
                const int first = list.front();
                single.push_back(first);
                folded[first] = int(std::erase_if(list, [&](int i) { return std::find(group.begin(), group.end(), i) != group.end(); })) - 1;
            }
        }
        std::sort(single.begin(), single.end());
        numberPads(single);
        docks(single);

        std::vector<int> kept;
        for (int i : single) {
            // Icons and nameless pieces belong to the clickable thing around them.
            int owner = above(i, [&](const Element& e) { return e.clickable || e.type == Type::Button; });
            bool seen = owner > 0 && (gotFocus(owner) || std::binary_search(missed.begin(), missed.end(), owner));
            if (seen && (all[i].type == Type::Image || all[i].type == Type::Custom || blank(all[i].name) || words[size_t(i)] == words[size_t(owner)])) { folded[owner]++; continue; }
            int twin = -1;
            if (!blank(all[i].name)) for (int k : kept) {
                const Rect &a = all[k].rect, &b = all[i].rect;
                Rect wide{a.x - 16, a.y - 16, a.w + 32, a.h + 32};
                if (wide.touches(b) && words[size_t(k)] == words[size_t(i)]) { twin = k; break; }
            }
            if (twin >= 0) {
                // Keep the one with a real role, an icon next to it says less.
                if (all[twin].type == Type::Image && all[i].type != Type::Image) { std::replace(kept.begin(), kept.end(), twin, i); folded[i] = folded[twin] + 1; }
                else folded[twin]++;
                continue;
            }
            kept.push_back(i);
        }
        for (int i : kept) one(i, 1 + folded[i]);
    }

    void one(int i, int count) {
        const Element& e = all[i];
        const Walk& w = out.walk;
        auto say = [&](Verdict v, std::string why) { add(v, i, std::move(why), count); };

        if (opensFrom(e.accessKey)) return say(Verdict::OtherKey, "Tab does not stop here; it declares the access key " + e.accessKey);
        if (e.shortcut == "Enter" || e.shortcut == "Esc") return say(Verdict::OtherKey, "Tab does not stop here; in a Windows dialog " + e.shortcut + " presses it");
        if (!e.shortcut.empty()) return say(Verdict::OtherKey, "Tab does not stop here; it declares the shortcut " + e.shortcut);
        for (const std::string* s : {&e.name, &e.help}) if (std::string k = shortcutIn(*s); !k.empty()) return say(Verdict::OtherKey, "Tab does not stop here; its text mentions " + k);
        if (windowButton(e, r.window)) return say(Verdict::OtherKey, "Tab does not stop here; Windows offers Alt+Space and Alt+F4 for this");
        if (words[size_t(i)] == "?") return say(Verdict::Unsure, "Tab did not stop here; F1 usually opens the help, or the question mark is the key itself");
        // "&Name:" moves the focus to the control behind it.
        for (int k = i - 1; k > 0; k--) if (all[k].parent == e.parent) {
            if (all[k].type == Type::Text && opensFrom(all[k].accessKey)) return say(Verdict::OtherKey, "Tab does not stop here; the label in front declares " + all[k].accessKey);
            break;
        }
        const InMenu menu = menuFor(i);
        if (menu.sure) return say(Verdict::OtherKey, "Tab does not stop here; the menu entry " + menuText(*menu.entry) + " sends the same command");
        if (int from = arrowsFrom[size_t(i)]; from > 0) return say(Verdict::ArrowKeys, "Tab does not stop here; in a dialog the arrow keys lead here from " + describe(all[size_t(from)]) + ". They were not tried");

        if (w.conflict) return say(Verdict::Unsure, "Tab did not stop here, but UI Automation and Win32 disagreed about the focus during the walk");
        if (w.strange || w.late) return say(Verdict::Unsure, "Tab did not stop here, but the focus also went to controls that were missing from the list");
        if (out.focused == 0) return say(Verdict::Unsure, "Tab did not stop here, but not at any other control either");
        std::string self = cannotFocus(e);
        if (self.empty()) return say(Verdict::Unsure, "Tab did not stop here, yet the control says it can take focus");
        if (e.framework == "DirectUI") return say(Verdict::Unsure, "Tab did not stop here, but this part is Windows' own, not the program's");
        if (e.type == Type::Image || e.type == Type::Custom) return say(Verdict::Unsure, "it reacts to a click and Tab did not stop here, but it does not claim to be a control");
        if (holder(e.type)) return say(Verdict::Unsure, "Tab did not stop here; lists and tab strips often have another way in");
        if (e.readOnly) return say(Verdict::Unsure, "Tab did not stop here, but it is a box that only shows text");
        if (blank(e.name)) return say(Verdict::Unsure, "Tab did not stop here; without a name it may be part of something else");
        int inside = 0;
        // A combo box holds its own box and arrow.
        for (size_t j = 1; j < all.size() && e.type != Type::ComboBox; j++) inside += int(j) != i && isInside(r, int(j), i) && all[j].clickable && !blank(all[j].name) && all[j].type != Type::Image;
        if (inside) return say(Verdict::Unsure, "it is a clickable area around " + std::to_string(inside) + (inside == 1 ? " other control" : " other controls") + ", and Tab did not stop at the area itself");
        if (menu.entry) return say(Verdict::Unsure, "Tab did not stop here, but the menu entry " + menuText(*menu.entry) + " has the same name");
        for (size_t j = 1; j < all.size(); j++)
            if (all[j].type == Type::MenuItem && all[j].enabled && bares[j] == bares[size_t(i)]) return say(Verdict::Unsure, "Tab did not stop here, but a menu entry has the same name");
        for (size_t j = 1; j < all.size(); j++)
            if (int(j) != i && w.reached[j] && words[j] == words[size_t(i)]) return say(Verdict::Unsure, "Tab did not stop here, but it did at another control with the same name");
        if (const std::string names = drawnMenu(); !names.empty()) return say(Verdict::Unsure, "Tab did not stop here, but the window has a menu (" + names + ") whose entries could not be read, and one of them may do the same");
        // Boxes to tick and to fill in are seldom repeated in a menu, commands often are.
        if (const int by = e.type == Type::Button || e.type == Type::SplitButton || e.type == Type::Hyperlink ? menuButton() : -1; by > 0)
            return say(Verdict::Unsure, "Tab did not stop here, but it does at " + describe(all[size_t(by)]) + (all[size_t(by)].framework == "Qt" ? ", which may open a menu" : ", which opens a menu") + " with the same command. Its entries could not be read");
        if (w.back.end != End::Round && w.back.stuckOn != w.forward.stuckOn) return say(Verdict::Unsure, "Tab made a full round without stopping here, but Shift+Tab did not get past " + describe(all[size_t(w.back.stuckOn)]));
        if (w.unseen) return say(Verdict::Unsure, "Tab did not stop here, but it also went to something that Windows only knows as the window itself, and that may be this");
        say(Verdict::Unreachable, walkText() + " without stopping here, and " + self);
    }
};

}

// "window-4e43b725-b440-46ab-..." is made up anew in every run.
static bool random(const std::string& s) {
    for (size_t i = 0, run = 0; i < s.size(); i++) {
        const char c = s[i];
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) { run++; continue; }
        if (c == '-' && run == 8 && i + 5 < s.size() && s[i + 5] == '-') return true;
        run = 0;
    }
    return false;
}

std::string describe(const Element& e) {
    std::string s(typeName(e.type));
    if (!blank(e.name)) {
        return s + " \"" + cut(e.name) + "\"";
    }
    // Some toolkits make the window handle or an address the id of a control without a name, and that is another number in every run.
    const bool digits = e.automationId.find_first_not_of("-0123456789") == std::string::npos;
    const bool handle = digits && (e.framework == "WinForm" || pascal(e.className) || e.automationId.size() > 5 || e.automationId[0] == '-');
    if (!e.automationId.empty() && !handle && !random(e.automationId)) return s + " without a name, id " + e.automationId;
    // Web pages give a whole list of classes, and the later ones only say how it looks.
    if (!e.className.empty() && !random(e.className)) return s + " without a name, class " + (web(e) ? e.className.substr(0, e.className.find(' ')) : e.className);
    return s + " without a name";
}

std::string_view verdictName(Verdict v) {
    static constexpr std::string_view n[] = {"unreachable", "trap", "no name", "no focus sign", "unsure", "out of order", "other key", "arrow keys", "accepted", "not checked"};
    return n[size_t(v)];
}

int Report::count(Verdict v) const {
    int n = 0;
    for (const Finding& f : findings) n += f.verdict == v;
    return n;
}
int Report::faults() const {
    int n = 0;
    for (const Finding& f : findings) n += counts(f.verdict);
    return n;
}
int Report::exitCode() const {
    if (faults()) return 1;
    return complete && count(Verdict::NotChecked) == 0 ? 0 : 2;
}

Report judge(const Recording& r) {
    Judge j(r);
    j.run();
    sortFindings(j.out.findings);
    return std::move(j.out);
}
void sortFindings(std::vector<Finding>& list) {
    std::stable_sort(list.begin(), list.end(), [](const Finding& a, const Finding& b) { return a.verdict < b.verdict; });
}

}
