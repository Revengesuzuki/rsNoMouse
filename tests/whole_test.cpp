// SPDX-License-Identifier: GPL-3.0-or-later
// The whole way on Linux: both files in win and the verdicts, over the made-up Windows of fake/desk.h.
// Each window comes twice, with a fault or a doubt in it and without one. Nothing here says how Windows behaves.
#include "../src/accept.h"
#include "../src/judge.h"
#include "../win/session.h"
#include "check.h"
#include "fake/desk.h"

#include <memory>
#include <set>
#include <thread>

using namespace nomouse;

int GetWindowTextW(HWND w, wchar_t* text, int size) { std::wcsncpy(text, w->title.c_str(), size_t(size) - 1); return int(w->title.size()); }
int GetClassNameW(HWND w, wchar_t* text, int size) { std::wcsncpy(text, w->name.c_str(), size_t(size) - 1); return int(w->name.size()); }
int MultiByteToWideChar(UINT, DWORD, const char* from, int, wchar_t* to, int) { int n = 0; do if (to) to[n] = wchar_t(from[n]); while (from[n++]); return n; }
BOOL ShowWindowAsync(HWND w, int) { w->minimized = false; return 1; }
BOOL GetGUIThreadInfo(DWORD thread, GUITHREADINFO* g) {
    if (!thread) return 0;
    Thing* t = desk.focus;
    while (t && !t->window) t = t->parent;
    g->hwndFocus = t ? t->window : nullptr;
    return 1;
}

namespace {

constexpr CONTROLTYPEID button = UIA_ButtonControlTypeId, group = UIA_GroupControlTypeId;

// Tab goes through everything that takes the focus, in the order of the tree.
struct Page {
    HWND window = nullptr;
    Thing* keeps = nullptr;             // does not let Tab go
    int tabs = 0;
    std::set<std::wstring> plain;       // names of controls that do not show the focus
    std::function<void()> after;        // what the program does when the focus has moved
};
Page page;

void stops(Thing* t, std::vector<Thing*>& out) { for (Thing* k : t->kids) { if (k->focusable && k->enabled) out.push_back(k); stops(k, out); } }
void tab(bool back) {
    page.tabs++;
    std::vector<Thing*> all;
    stops(page.window->thing, all);
    if (all.empty() || (page.keeps && desk.focus == page.keeps)) return;
    const auto at = std::find(all.begin(), all.end(), desk.focus);
    const size_t n = all.size(), i = size_t(at - all.begin());
    desk.focus = at == all.end() ? all[back ? n - 1 : 0] : all[(i + (back ? n - 1 : 1)) % n];
    if (page.after) page.after();
}

Thing* put(CONTROLTYPEID type, std::wstring name, Thing* parent, LONG x, LONG y, LONG w = 60, LONG h = 20) {
    Thing* t = thing(type, std::move(name), parent);
    t->framework = L"Chrome";
    t->rect = {x, y, x + w, y + h};
    t->focusable = t->invoke = type == button;
    return t;
}
// A page with a button at each end. The faulty one has a button that cannot take the focus.
Thing* open(bool faulty) {
    page = {};
    page.window = start();
    // The control with the focus has a frame.
    desk.pixel = [](int x, int y) {
        if (!desk.focus || page.plain.count(desk.focus->name)) return DWORD(0);
        const RECT& f = desk.focus->rect;
        return DWORD(x >= f.left && x < f.right && y >= f.top && y < f.bottom && (x == f.left || y == f.top || x == f.right - 1 || y == f.bottom - 1) ? 0xFFFFFF : 0);
    };
    desk.onInput = [](const INPUT* in, UINT n) {
        const auto has = [&](WORD k) { return std::any_of(in, in + n, [&](const INPUT& i) { return i.ki.wVk == k && !(i.ki.dwFlags & KEYEVENTF_KEYUP); }); };
        if (has(VK_TAB) && !has(VK_CONTROL)) tab(has(VK_SHIFT));
    };
    Thing* top = page.window->thing;
    desk.focus = put(button, L"First", top, 10, 0);
    if (faulty) put(button, L"Forgotten", top, 300, 0)->focusable = false;
    return top;
}

void move(Thing* t, LONG x, LONG y) { t->rect.left += x; t->rect.right += x; t->rect.top += y; t->rect.bottom += y; for (Thing* k : t->kids) move(k, x, y); }
// The program throws a control away and makes the same one again, with everything in it. Whatever had the focus gets it back.
Thing* again(const Thing* old, Thing* parent) {
    Thing* t = &desk.things.emplace_back(*old);
    t->id = int(desk.things.size());
    t->parent = parent;
    if (desk.focus == old) desk.focus = t;
    for (Thing*& k : t->kids) k = again(k, t);
    return t;
}
void remake(Thing* parent, LONG x, LONG y) { for (Thing*& k : parent->kids) { k = again(k, parent); move(k, x, y); } }

struct Run { Recording r; Report rep; std::string said; };
Run walk(const Options& o = {}) {
    Run run;
    ended = false;
    run.r = recordProgram({"program.exe"}, o);
    while (!ended) std::this_thread::yield();
    run.rep = judge(run.r);
    run.rep.strict = true;
    for (const Finding& f : run.rep.findings) run.said += std::string(verdictName(f.verdict)) + " " + f.what + "\n";
    return run;
}
// What the report has to say, line by line, and the exit code.
bool says(const Run& run, int code, const std::string& lines) {
    if (run.rep.exitCode() == code && run.said == lines) return true;
    std::printf("    exit code %d and\n%s", run.rep.exitCode(), run.said.c_str());
    for (const Finding& f : run.rep.findings) std::printf("      %s\n", f.why.c_str());
    return false;
}
const char* forgotten(bool faulty) { return faulty ? "unreachable Button \"Forgotten\"\n" : ""; }

}

TEST("a page that stands still") {
    for (bool faulty : {false, true}) { put(button, L"Last", open(faulty), 10, 270); CHECK(says(walk(), faulty, forgotten(faulty))); }
}

TEST("a toolbar that is drawn anew, once") {
    for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* bar = put(UIA_ToolBarControlTypeId, L"Tools", top, 10, 30, 300, 60);
        for (const wchar_t* n : {L"Cut", L"Copy", L"Paste"}) put(button, n, bar, 10 + LONG(bar->kids.size()) * 70, 40);
        put(button, L"Last", top, 10, 270);
        page.after = [=] { if (page.tabs == 2) remake(bar, 0, 12); };
        CHECK(says(walk(), faulty, forgotten(faulty)));
    }
}

TEST("a toolbar that is drawn anew after every key") {
    // With the bar itself and without it.
    for (bool whole : {false, true}) for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* frame = put(group, L"Frame", top, 0, 25, 400, 80);
        Thing* bar = put(UIA_ToolBarControlTypeId, L"Tools", frame, 10, 30, 300, 60);
        for (const wchar_t* n : {L"Cut", L"Copy", L"Paste"}) put(button, n, bar, 10 + LONG(bar->kids.size()) * 70, 40);
        put(button, L"Last", top, 10, 270);
        page.after = [=] { remake(whole ? frame : bar, 0, page.tabs % 2 ? 12 : -12); };
        CHECK(says(walk(), faulty, forgotten(faulty)));
    }
}

TEST("a list that makes its rows anew when it scrolls") {
    // Every row has a button of its own, or the same one as all others.
    for (bool same : {false, true}) for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* list = put(UIA_ListControlTypeId, L"Files", top, 10, 30, 300, 120);
        for (int i = 0; i < 8; i++) {
            const std::wstring n = std::to_wstring(i + 1);
            Thing* row = put(UIA_ListItemControlTypeId, L"Row " + n, list, 10, 30 + i * 30, 300, 30);
            put(button, same ? L"Delete" : L"Open " + n, row, 200, 35 + i * 30);
        }
        put(button, L"Last", top, 10, 270);
        // The row with the focus has to stand between 30 and 150.
        page.after = [=] {
            if (desk.focus->parent->parent != list) return;
            const RECT at = desk.focus->parent->rect;
            if (const LONG by = at.top < 30 ? 30 - at.top : at.bottom > 150 ? 150 - at.bottom : 0) remake(list, 0, by);
        };
        CHECK(says(walk(), faulty, forgotten(faulty)));
    }
}

TEST("a list that has only the rows one can see") {
    // Nobody can say what else is in it, so there must be no fault, and the walk has to end.
    for (CONTROLTYPEID kind : {CONTROLTYPEID(UIA_ListControlTypeId), group}) for (bool same : {false, true}) for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* list = put(kind, L"Files", top, 10, 30, 300, 120);
        const auto fill = [=](int first) {
            const std::wstring had = desk.focus && desk.focus->parent && desk.focus->parent->parent == list ? desk.focus->parent->name : L"";
            list->kids.clear();
            for (int i = 0; i < 4; i++) {
                const std::wstring n = std::to_wstring(first + i + 1);
                Thing* row = put(UIA_ListItemControlTypeId, L"Row " + n, list, 10, 30 + i * 30, 300, 30);
                Thing* open = put(button, same ? L"Delete" : L"Open " + n, row, 200, 35 + i * 30);
                if (row->name == had) desk.focus = open;
            }
        };
        fill(0);
        put(button, L"Last", top, 10, 270);
        auto first = std::make_shared<int>(0);
        page.after = [=] {
            // One more row on either side as soon as the focus is at the edge.
            if (desk.focus->parent->parent != list) return;
            const bool low = desk.focus->parent == list->kids[3], high = desk.focus->parent == list->kids[0];
            if (low && *first < 4) fill(++*first); else if (high && *first > 0) fill(--*first);
        };
        const Run run = walk();
        CHECK(run.rep.exitCode() == 2 && run.rep.count(Verdict::Unreachable) + run.rep.count(Verdict::Trap) + run.rep.count(Verdict::NoName) == 0);
    }
}

TEST("a button that moves") {
    // The same one, or thrown away and made again somewhere else. The buttons next to it stay.
    for (bool anew : {false, true}) for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* box = put(group, L"Box", top, 10, 30, 380, 100);
        for (const wchar_t* n : {L"Left", L"Moving", L"Right"}) put(button, n, box, 10 + LONG(box->kids.size()) * 100, 40);
        put(button, L"Last", top, 10, 270);
        page.after = [=] {
            Thing*& it = box->kids[1];
            if (anew) it = again(it, box);
            move(it, 0, page.tabs % 3 ? 30 : -60);
        };
        CHECK(says(walk(), faulty, forgotten(faulty)));
    }
}

TEST("two palettes with the same button, one after the other") {
    // Each belongs to a button and opens when that has the focus. The first may be open from the start.
    for (bool early : {false, true}) for (bool faulty : {false, true}) {
        Thing* top = open(faulty);
        Thing* bar = put(group, L"Bar", top, 0, 30, 400, 30);
        put(button, L"Marker", bar, 10, 30);
        put(button, L"Color", bar, 100, 30);
        put(button, L"Last", top, 10, 270);
        const auto palette = [=](int which) {
            std::erase_if(bar->kids, [](Thing* t) { return t->type == group; });
            if (which < 0) return;
            Thing* p = thing(group, L"", nullptr);
            p->framework = L"Chrome";
            p->parent = bar;
            p->rect = {which ? 100 : 10, 60, which ? 300 : 210, 90};
            LONG x = p->rect.left;
            for (const wchar_t* n : which ? std::vector<const wchar_t*>{L"Red", L"Orange", L"Violet"} : std::vector<const wchar_t*>{L"Yellow", L"Orange", L"Green"}) { put(button, n, p, x, 65, 22, 22); x += 27; }
            bar->kids.insert(bar->kids.begin() + 1 + which, p);
        };
        if (early) palette(0);
        page.after = [=] {
            if (desk.focus->name == L"Marker") palette(0);
            else if (desk.focus->name == L"Color") palette(1);
            else if (desk.focus->parent == page.window->thing) palette(-1);
        };
        const Run run = walk();
        CHECK(run.rep.exitCode() == 2 && run.rep.count(Verdict::Unreachable) == 0 && run.said.find("Orange") == std::string::npos);
        CHECK(run.rep.walk.forward.stops.size() == 10);
    }
}

// From here on one pair for every verdict: a window that has to get it and one that must not.

TEST("a box that swallows Tab") {
    for (bool faulty : {false, true}) {
        Thing* top = open(false);
        Thing* box = put(UIA_EditControlTypeId, L"Notes", top, 10, 60);
        box->focusable = true;
        box->text = L"text";
        put(button, L"Last", top, 10, 270);
        if (faulty) page.keeps = box;
        CHECK(says(walk(), faulty, faulty ? "trap Edit \"Notes\"\nnot checked Window \"Main\"\n" : ""));
    }
}

TEST("a button without a name") {
    for (bool faulty : {false, true}) {
        put(button, faulty ? L"" : L"Clear", open(false), 10, 60);
        CHECK(says(walk(), faulty, faulty ? "no name Button without a name\n" : ""));
    }
}

TEST("a button that has only a tooltip") {
    for (bool faulty : {false, true}) {
        put(button, faulty ? L"" : L"Clear", open(false), 10, 60)->help = L"Clears the list";
        CHECK(says(walk(), 0, faulty ? "unsure Button without a name\n" : ""));
    }
}

TEST("a button that has a key instead") {
    for (bool faulty : {false, true}) {
        Thing* t = put(button, L"Send", open(false), 10, 60);
        t->accessKey = L"Alt+S";
        t->focusable = !faulty;
        put(button, L"Last", page.window->thing, 10, 270);
        CHECK(says(walk(), 0, faulty ? "other key Button \"Send\"\n" : ""));
    }
}

TEST("a button in a dialog that the arrow keys lead to") {
    for (bool faulty : {false, true}) {
        open(false);
        HWND main = page.window;
        main->thing->kids.clear();
        const auto own = [&](const wchar_t* name, LONG_PTR style, LONG y) {
            HWND w = control(main, button, name, WS_VISIBLE | style, main->thing);
            w->rect = w->thing->rect = {10, y, 90, y + 20};
            w->thing->focusable = (style & WS_TABSTOP) != 0;
            w->thing->invoke = true;
            w->answers[WM_GETDLGCODE] = DLGC_BUTTON;
            return w->thing;
        };
        desk.focus = own(L"One", WS_GROUP | WS_TABSTOP, 10);
        own(L"Two", faulty ? LONG_PTR(0) : LONG_PTR(WS_TABSTOP), 40);
        own(L"Three", WS_GROUP | WS_TABSTOP, 70);
        CHECK(says(walk(), 0, faulty ? "arrow keys Button \"Two\"\n" : ""));
    }
}

TEST("a fault on the list of accepted ones") {
    const std::vector<Accepted> list = readAccepted(R"({"format": 1, "accepted": [{"verdict": "unreachable", "what": "Button \"Forgotten\"", "where": "Window \"Main\"", "reason": "F5 does it"}]})");
    for (int faults : {0, 1, 2}) {
        Thing* top = open(faults > 0);
        put(button, L"Last", top, 10, 270);
        if (faults > 1) put(button, L"New", top, 300, 60)->focusable = false;
        Run run = walk();
        accept(run.r, run.rep, list);
        CHECK(run.rep.exitCode() == (faults > 1) && run.rep.count(Verdict::Accepted) == (faults > 0) && run.rep.count(Verdict::Unreachable) == (faults > 1) && run.rep.idle.size() == size_t(faults == 0));
    }
}

TEST("a window that closes during the walk") {
    for (bool faulty : {false, true}) {
        put(button, L"Last", open(false), 10, 270);
        page.after = [=] { if (faulty && page.tabs == 2) { page.window->open = false; desk.front = nullptr; } };
        const Run run = walk();
        CHECK(says(run, faulty ? 2 : 0, faulty ? "not checked Window \"Main\"\n" : ""));
        CHECK(run.r.notes == (faulty ? std::vector<std::string>{"The window closed during the walk."} : std::vector<std::string>{}));
    }
}

TEST("a program with higher rights") {
    for (bool faulty : {false, true}) {
        put(button, L"Last", open(false), 10, 270);
        if (faulty) desk.processes[10].level = 0x3000;
        const Run run = walk();
        CHECK(says(run, faulty ? 2 : 0, faulty ? "not checked Program program.exe\n" : "") && desk.keys.empty() == faulty);
        CHECK(!faulty || run.r.problem.find("higher rights") != std::string::npos);
    }
}

TEST("a button that does not show the focus") {
    for (bool faulty : {false, true}) {
        Thing* top = open(false);
        put(button, L"Reset", top, 10, 60);
        put(button, L"Last", top, 10, 270);
        // Something is drawn on every button.
        desk.pixel = [frame = desk.pixel](int x, int y) {
            for (Thing* k : page.window->thing->kids) if (y == k->rect.top + 10 && x > k->rect.left + 10 && x < k->rect.left + 30 && x % 3) return DWORD(0xFFFFFF);
            return frame(x, y);
        };
        if (faulty) page.plain = {L"Reset"};
        CHECK(says(walk(), faulty, faulty ? "no focus sign Button \"Reset\"\n" : ""));
    }
}

TEST("a button that Tab passes by") {
    for (bool faulty : {false, true}) {
        Thing* top = open(false);
        put(button, L"Street", top, 10, 60);
        if (!faulty) put(button, L"Zip", top, 10, 120);
        put(button, L"Town", top, 10, 180);
        put(button, L"Last", top, 200, 270);
        if (faulty) put(button, L"Zip", top, 10, 120);
        // On a web page the order says nothing.
        for (Thing* k : top->kids) k->framework = L"WPF";
        CHECK(says(walk(), 0, faulty ? "out of order Button \"Zip\"\n" : ""));
    }
}
