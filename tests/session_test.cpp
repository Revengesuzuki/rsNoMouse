// SPDX-License-Identifier: GPL-3.0-or-later
// win/session.cpp on Linux. Everything below it is made up here: the clock, the windows and the helpers of
// win/screen.h. So these tests say how the walk is led, and nothing about Windows.
#include "../win/screen.h"
#include "../win/session.h"
#include "../src/judge.h"
#include "check.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

using namespace nomouse;

struct HWND__ {
    std::string title;
    bool ours = true, open = true, enabled = true, minimized = false;
    std::vector<screen::Node> nodes;
    std::vector<int> order;             // Tab order
    int focus = 0;
    int keeps = -1;                     // this control does not let Tab go
    bool paints = false;                // and draws something else after every Tab
    bool silent = false;                // UI Automation says nothing about the focus
    bool sleeps = false;                // takes no key until it was left once
    bool grows = false;                 // the last control is on the list only after it had the focus
    bool always = false;                // and never stays there
    bool stubborn = false;              // does not come to the front
    bool hidden = false;                // still there, but not to be seen
    HWND popup = nullptr;               // the dialog that has locked it
    bool strange = false;               // the focus is on something that is on no list
    bool types = false;                 // and writes a letter after every Tab
    DWORD lag = 0;                      // the focus is nowhere for this long after a key
    size_t spot = 200;                  // so many pixels change
    ULONGLONG restless = 0;             // changes by itself until then
    int drawn = 0, length = 5;
    std::vector<int> plain;             // controls that do not show that they have the focus
    ULONGLONG fade = 0;                 // and the others show it only so long after it came
    ULONGLONG since = 0;
    bool caret = false;                 // a text cursor blinks in every control
    bool covered = false;               // another window lies over the controls
};

namespace {

// One desk for each test. A hook runs at its moment, on the thread of the walk.
struct Desk {
    ULONGLONG now = 1000, lastSign = 0, longest = 0; // the longest time without a sign of life
    HWND front = nullptr, read = nullptr;
    int reads = 0, texts = 0, tabs = 0, astray = 0; // keys that another window got
    int left = 0;                       // how often the window was left and entered
    enum { Whole, Slow, Many, Nothing } answers = Whole; // to the question for the list of controls
    bool automation = true;
    DWORD slow = 0;                     // how long the program takes to say where the focus is
    bool menu = false;                  // a menu is open
    bool foreign = false;               // and one of another program
    bool starts = true, exists = true;  // the program
    std::wstring file, line;                  // what the program was started with
    std::vector<std::vector<WORD>> sent;
    std::vector<screen::Entry> entries;
    std::function<void()> onRead, onText, onTab, onKey, onRights, onLook; // the last one after a look at the front window, once
    std::vector<std::pair<ULONGLONG, std::function<void()>>> later;
    std::deque<HWND__> windows;
    void in(DWORD ms, std::function<void()> f) { later.push_back({now + ms, std::move(f)}); }
};
Desk desk;

// The program hangs: a call does not come back until somebody ends the program.
std::mutex lock;
std::condition_variable changed;
bool hangs = false, stopped = false, ended = false, began = false;
bool clings = false;                    // ending the program does not help either
std::atomic<bool> silence{false};

HWND window(std::string title, std::vector<CONTROLTYPEID> types) {
    HWND w = &desk.windows.emplace_back();
    w->title = std::move(title);
    screen::Node top;
    top.type = UIA_WindowControlTypeId;
    top.rect = {0, 0, 400, 300};
    w->nodes.push_back(top);
    for (size_t i = 0; i < types.size(); i++) {
        screen::Node n;
        n.parent = 0;
        n.type = types[i];
        n.name = L"c" + std::to_wstring(i + 1);
        n.framework = L"Win32";
        n.focusable = true;
        n.tabStop = true;
        n.window = &desk.windows.emplace_back();
        const LONG x = LONG(i) / 9 * 110, y = LONG(i) % 9 * 30;
        n.rect = {x + 10, y, x + 100, y + 20};
        w->nodes.push_back(n);
        w->order.push_back(int(i) + 1);
    }
    return w;
}
constexpr CONTROLTYPEID button = UIA_ButtonControlTypeId, edit = UIA_EditControlTypeId, list = UIA_ListControlTypeId;

// A program with one window: a box and three buttons.
HWND start() {
    {
        std::unique_lock<std::mutex> hold(lock);
        if (began) changed.wait(hold, [] { return ended; }); // the thread of the walk before
        hangs = stopped = ended = began = clings = silence = false;
    }
    desk = {};
    return desk.front = window("Main", {edit, button, button, button});
}
std::vector<Chord> keys(const std::string& text) { std::string no; return *openingKeys(text, no); }

struct Run { Recording r; Report rep; };
Run walk(const Options& o = {}) {
    Run run;
    run.r = recordProgram({"program.exe"}, o);
    std::unique_lock<std::mutex> hold(lock);
    changed.wait(hold, [] { return ended; }); // a program that hangs leaves its thread behind for a moment
    run.rep = judge(run.r);
    return run;
}
bool noted(const Run& run, const std::string& part) { return std::any_of(run.r.notes.begin(), run.r.notes.end(), [&](const std::string& n) { return n.find(part) != std::string::npos; }); }
bool says(const Run& run, Verdict v, const std::string& part) { return std::any_of(run.rep.findings.begin(), run.rep.findings.end(), [&](const Finding& f) { return f.verdict == v && f.why.find(part) != std::string::npos; }); }

}

// The part of Windows that win/session.cpp calls by itself.

void Sleep(DWORD ms) {
    const ULONGLONG until = desk.now + ms;
    for (;;) {
        auto next = std::min_element(desk.later.begin(), desk.later.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (next == desk.later.end() || next->first > until) break;
        desk.now = std::max(desk.now, next->first);
        const auto f = std::move(next->second);
        desk.later.erase(next);
        f();
    }
    desk.now = until;
}
ULONGLONG GetTickCount64() { return desk.now; }
HWND GetForegroundWindow() {
    HWND now = desk.front;
    if (const auto look = std::exchange(desk.onLook, nullptr)) look();
    return now;
}
BOOL IsWindow(HWND w) { return w && w->open; }
BOOL IsWindowVisible(HWND w) { return IsWindow(w) && !w->hidden; }
BOOL IsWindowEnabled(HWND w) { return IsWindow(w) && w->enabled; }
BOOL IsIconic(HWND w) { return IsWindow(w) && w->minimized; }
BOOL ShowWindowAsync(HWND w, int) { w->minimized = false; return 1; }
BOOL GetWindowRect(HWND w, RECT* r) { if (!IsWindow(w)) return 0; *r = {0, 0, 400, 300}; return 1; }
int GetWindowTextW(HWND w, wchar_t* text, int size) { return IsWindow(w) ? MultiByteToWideChar(CP_UTF8, 0, w->title.c_str(), -1, text, size) - 1 : 0; }
int GetClassNameW(HWND, wchar_t* text, int size) { return MultiByteToWideChar(CP_UTF8, 0, "Made up", -1, text, size) - 1; }
DWORD GetWindowThreadProcessId(HWND w, DWORD*) { return IsWindow(w); }
BOOL GetGUIThreadInfo(DWORD thread, GUITHREADINFO* g) {
    if (g->cbSize != sizeof *g) return 0;
    // Without a thread Windows answers for the window in front, whoever that belongs to.
    if (!thread && desk.front && !desk.front->ours && desk.foreign) { g->flags = GUI_INMENUMODE; g->hwndFocus = nullptr; return 1; }
    if (!thread || !desk.read) return 0;
    const int f = desk.read->focus;
    if (desk.menu) g->flags = GUI_INMENUMODE;
    g->hwndCaret = desk.read->caret ? desk.read : nullptr;
    g->hwndFocus = f > 0 ? desk.read->nodes[size_t(f)].window : nullptr;
    return 1;
}
int WideCharToMultiByte(UINT, DWORD, const wchar_t* from, int, char* to, int, const char*, BOOL*) {
    int n = 0;
    do if (to && from[n]) to[n] = char(from[n]); while (from[n++]);
    return n;
}
int MultiByteToWideChar(UINT, DWORD, const char* from, int, wchar_t* to, int) {
    int n = 0;
    do if (to) to[n] = wchar_t(from[n]); while (from[n++]);
    return n;
}
int CompareStringOrdinal(const wchar_t*, int, const wchar_t*, int, BOOL) { return 0; }     // only main.cpp asks for it, and that is not in here
void CoUninitialize() { std::lock_guard<std::mutex> hold(lock); ended = true; changed.notify_all(); }

namespace screen {

void alive() {
    if (desk.lastSign) desk.longest = std::max(desk.longest, desk.now - desk.lastSign);
    desk.lastSign = desk.now;
}
ULONGLONG quietFor() { return silence ? 20000 : 0; }

Program::~Program() = default;
std::wstring systemFolder() { return L"S:\\sys tem"; }
std::wstring findProgram(const std::wstring& name, std::wstring& other) {
    if (name == L"two.exe") other = L"C:\\elsewhere\\two.exe";
    return name == L"two.exe" || name == L"none.exe" ? L"" : L"X:\\" + name;
}
bool Program::start(const std::wstring& file, const std::wstring& line, std::string& error) {
    desk.file = file;
    desk.line = line;
    missing_ = !desk.exists;
    if (!desk.starts) error = "the program did not start";
    return began = desk.starts;
}
void Program::stop() { std::lock_guard<std::mutex> hold(lock); stopped = true; changed.notify_all(); }
bool Program::owns(HWND w) { return IsWindow(w) && w->ours; }
HWND Program::mainWindow() {
    for (HWND__& w : desk.windows) if (w.open && w.ours && !w.nodes.empty()) return &w;
    return nullptr;
}

bool elevatedAbove(HWND w) { if (desk.onRights) desk.onRights(); return !IsWindow(w); }
bool bringToFront(HWND w) {
    for (int i = 0; i < 10 && desk.front != w; i++) { if (IsWindow(w) && !w->stubborn) desk.front = w; Sleep(100); }
    return desk.front == w;
}
HWND dialogOf(HWND w) { return w->popup ? w->popup : w; }
std::string titleOf(HWND w) { return IsWindow(w) ? w->title : ""; }
bool leaveAndReturn(HWND w) { desk.left++; w->sleeps = false; Sleep(600); return true; }

Shot shoot(HWND w) {
    Sleep(20);
    if (!IsWindow(w)) return {};
    const int across = 110 * (int(w->nodes.size()) / 9 + 1);
    Shot s{3, 5, across, 280, std::vector<DWORD>(size_t(across) * 280, 0)};
    // Each control has something in it, and the one with the focus has more.
    for (size_t i = 1; i < w->nodes.size(); i++) {
        const RECT& r = w->nodes[i].rect;
        const size_t at = size_t(r.bottom - 5 - 8) * size_t(across) + size_t(r.left - 3 + 12);
        const bool shows = int(i) == w->focus && std::find(w->plain.begin(), w->plain.end(), w->focus) == w->plain.end() && desk.now >= w->since + w->fade;
        if (at + 8 + size_t(across) * 3 < s.pixels.size()) for (size_t k : {size_t(0), size_t(across) + 2, size_t(across) * 2 + 1}) { s.pixels[at + k] = 0xFFFFFF; if (shows) s.pixels[at + k + 4] = 0xFFFFFF; }
    }
    const DWORD seen = desk.now < w->restless ? DWORD(desk.now / 20 * 40 % 256) : DWORD(w->drawn * 64 % 256);
    std::fill(s.pixels.begin(), s.pixels.begin() + std::ptrdiff_t(w->spot), seen);
    s.pixels.back() = 0xFF123456;       // Windows leaves something in the byte that is no color
    return s;
}
bool inSight(HWND w, const RECT&) { return !w->covered; }
int differences(const Shot& a, const Shot& b) {
    if (a.w != b.w || a.pixels.empty()) return -1;
    int n = 0;
    for (size_t i = 0; i < a.pixels.size(); i++) n += std::abs(int(a.pixels[i]) - int(b.pixels[i])) > 16;
    return n;
}

void letGo() {}
void press(const std::vector<WORD>& k) {
    Sleep(60);
    desk.sent.push_back(k);
    if (k.back() != VK_TAB) { if (desk.onKey) desk.onKey(); return; }
    desk.tabs++;
    HWND w = desk.front;
    if (w != desk.read) desk.astray++;
    else if (w->focus == w->keeps) { w->drawn += w->paints; w->length += w->types; }
    else if (k.front() != VK_CONTROL && !w->sleeps && !w->order.empty()) {
        const int n = int(w->order.size()), step = k.size() > 1 ? n - 1 : 1;
        const auto at = std::find(w->order.begin(), w->order.end(), w->focus);
        w->focus = at == w->order.end() ? (step == 1 ? w->order.front() : w->order.back()) : w->order[size_t((int(at - w->order.begin()) + step) % n)];
    }
    if (w->lag) {
        w->silent = true;
        const int next = std::exchange(w->focus, 0);
        desk.in(w->lag, [=] { w->silent = false; w->focus = next; });
    }
    if (desk.onTab) desk.onTab();
}

std::vector<Entry> menuOf(HWND) { return desk.entries; }
void matchToolbars(std::vector<Node>& nodes, const std::vector<Entry>& menu) { for (Node& n : nodes) if (n.place > 0 && !menu.empty()) n.command = menu[0].id; }

bool Tree::open(std::string& error) { if (!desk.automation) error = "UI Automation is not available"; return desk.automation; }
bool Tree::read(HWND w, std::vector<Node>& out) {
    desk.reads++;
    alive();
    if (desk.onRead) desk.onRead();
    out.clear();
    many_ = desk.answers == Desk::Many;
    if (!IsWindow(w) || desk.answers == Desk::Nothing) return false;
    desk.read = w;
    out = w->nodes;
    if (w->grows) out.pop_back();
    return desk.answers == Desk::Whole;
}
int Tree::focused(std::vector<Node>& known) {
    Sleep(desk.slow);
    std::unique_lock<std::mutex> hold(lock);
    if (hangs) {
        silence = true;
        changed.wait(hold, [] { return stopped && !clings; });
        throw std::runtime_error("the program is gone");
    }
    HWND w = desk.read;
    if (w->focus >= int(known.size())) { known.push_back(w->nodes.back()); w->grows = w->always; }
    if (w->strange) return -2;
    return w->silent ? -1 : w->focus;
}
std::optional<int> Tree::focusedTextLength() { desk.texts++; if (desk.onText) desk.onText(); return desk.read->length; }
std::optional<RECT> Tree::focusedRect() { return desk.read->focus > 0 ? std::optional<RECT>(desk.read->nodes[size_t(desk.read->focus)].rect) : std::nullopt; }
int Tree::press(HWND w, const std::wstring& name) {
    const auto n = std::count_if(w->nodes.begin(), w->nodes.end(), [&](const Node& x) { return x.name == name; });
    if (n == 1 && desk.onKey) desk.onKey();
    return n > 1 ? -1 : int(n);
}

}

TEST("a walk through a window that behaves") {
    HWND w = start();
    const Run run = walk();
    CHECK(run.r.problem.empty() && run.r.title == "Main" && run.r.elements.size() == 5 && run.r.program == "program.exe");
    CHECK(run.rep.exitCode() == 0 && run.rep.controls == 4 && run.rep.focused == 4);
    CHECK(run.r.steps.size() == 10 && desk.tabs == 10 && desk.astray == 0 && run.r.notes.empty());
    CHECK(w->focus == 4 && desk.longest < 5000);
    CHECK(run.r.steps[0].ms > 100 && run.r.steps[0].ms < 1000 && run.r.shot.pixels.back() == 0x123456);
    // Whoever comes to the front after the last key is late.
    start();
    HWND other = window("Other", {});
    other->ours = false;
    desk.slow = 50;
    desk.onTab = [=] { if (desk.tabs == 10) desk.in(180, [=] { desk.front = other; }); };
    const Run late = walk();
    CHECK(desk.front == other && late.r.notes.empty() && late.r.steps.size() == 10 && late.rep.exitCode() == 0);
}

TEST("many keys are a sign of life, each of them") {
    start();
    Options o;
    o.open = keys("a b c d e f g h i j k l m n o p q r s t u v w x y z 1 2 3 4 5 6 7 8 9 0");
    CHECK(walk(o).rep.exitCode() == 0 && desk.longest < 5000);
    start()->keeps = 1;
    std::string many;
    for (int i = 0; i < 150; i++) many += "a ";
    o = {};
    o.leave = keys(many);
    o.leaveText = "many keys";
    const Run run = walk(o);
    CHECK(says(run, Verdict::Trap, "Ctrl+Tab and many keys all leave the focus here"));
    CHECK(desk.longest < 5000);
}

TEST("another window is measured after it was read") {
    // The second window moves for a while. Its list keeps Tab and draws something else each time, so it is no trap.
    HWND first = start(), second = window("Second", {button, list});
    second->keeps = 2;
    second->paints = true;
    desk.onTab = [=] {
        if (desk.tabs != 2) return;
        first->open = false;
        desk.front = second;
        second->restless = desk.now + 5000;
    };
    const Run run = walk();
    CHECK(run.r.title == "Second" && noted(run, "Another window (\"Second\") came to the front"));
    CHECK(says(run, Verdict::Unsure, "Its picture changes with Tab") && run.rep.count(Verdict::Trap) == 0);
    // Only one of the two moves by itself, the first or the second.
    for (bool moves : {false, true}) {
        first = start(), second = window("Second", {button, button});
        second->keeps = 2;
        second->drawn = 3;
        (moves ? second : first)->restless = 1000000000;
        desk.onTab = [=] { if (desk.tabs == 2) { first->open = false; desk.front = second; } };
        const Recording r = walk().r;
        CHECK(r.title == "Second" && std::any_of(r.steps.begin(), r.steps.end(), [](const Step& s) { return s.drawn.has_value(); }) == !moves);
        CHECK(moves || r.shot.pixels[0] == 192);
    }
}

TEST("a window that closes before its rights are read") {
    HWND first = start(), second = window("Second", {button, button});
    desk.onRights = [=] { if (first->open) { first->open = false; desk.front = second; } };
    const Run run = walk();
    CHECK(run.r.problem.empty() && run.r.title == "Second" && run.rep.exitCode() == 0);
}

TEST("a control that does not show the focus") {
    HWND w = start();
    w->plain = {3};
    const Run run = walk();
    CHECK(run.rep.findings.size() == 1 && run.rep.findings[0].verdict == Verdict::NoSign && run.rep.findings[0].element == 3 && run.rep.exitCode() == 1);
    // It is measured four times: Tab comes and goes, and so does Shift+Tab.
    int zero = 0;
    for (const Step& s : run.r.steps) zero += (s.came && !*s.came) + (s.went && !*s.went);
    CHECK(zero == 4 && !run.r.steps[0].came && !run.r.steps[0].went && desk.astray == 0 && desk.longest < 5000);
    // The others showed it at the first look, so nobody looks again.
    for (const Step& s : run.r.steps) CHECK(s.key != Key::ShiftTab || ((!s.came || !*s.came) && (!s.went || !*s.went)));
    // The first key says nothing, even if a control has the focus from the start.
    w = start();
    w->focus = 1;
    const Recording early = walk().r;
    CHECK(early.steps[0].uia == 2 && !early.steps[0].came && !early.steps[0].went && early.steps[1].came && early.steps[1].went);
    // One control inside the other: that step says nothing, and the ones before and after it are enough.
    w = start();
    w->plain = {3};
    w->nodes[2].rect.bottom = w->nodes[3].rect.bottom + 2;
    w->nodes[2].rect.left -= 2;
    const Run inside = walk();
    CHECK(!inside.r.steps[2].came && !inside.r.steps[2].went && inside.r.steps[3].went == 0 && inside.rep.count(Verdict::NoSign) == 1);
    // Another window has other controls under the same numbers.
    w = start();
    HWND second = window("Second", {button, button, button});
    second->plain = {2};
    desk.onTab = [=] { if (desk.tabs == 5) { w->open = false; desk.front = second; } };
    const Run other = walk();
    CHECK(other.r.title == "Second" && other.rep.findings.size() == 1 && other.rep.findings[0].verdict == Verdict::NoSign && other.rep.findings[0].element == 2);
    // A text cursor is a sign, and what cannot be seen says nothing.
    for (int kind : {0, 1, 2}) {
        w = start();
        w->plain = {1, 2, 3, 4};
        w->caret = kind == 0;
        w->covered = kind == 1;
        if (kind == 2) w->restless = 1000000000;                     // nor does a window that moves
        CHECK(walk().rep.findings.empty());
    }
}

TEST("a focus that shows only after a moment") {
    HWND w = start();
    w->fade = 1000;
    desk.onTab = [=] { w->since = desk.now; };
    CHECK(walk().rep.findings.empty());
    w = start();
    w->fade = 1000;
    w->plain = {3};
    desk.onTab = [=] { w->since = desk.now; };
    const Run run = walk();
    CHECK(run.rep.findings.size() == 1 && run.rep.count(Verdict::NoSign) == 1);
}

TEST("no control shows the focus") {
    // The pictures may be at fault, so that is a doubt and one line.
    HWND w = start();
    w->plain = {1, 2, 3, 4};
    const Run run = walk();
    CHECK(run.rep.findings.size() == 1 && says(run, Verdict::Unsure, "the pictures may be at fault") && run.rep.findings[0].count == 3 && run.rep.exitCode() == 0);
}

TEST("another window comes up during a look") {
    HWND w = start();
    w->plain = {3};
    HWND other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) { desk.in(700, [=] { desk.front = other; }); desk.in(1500, [=] { desk.front = w; }); } };
    const Run run = walk();
    CHECK(run.r.notes.size() == 1 && noted(run, "(\"Other\")") && run.rep.findings.size() == 1 && run.rep.count(Verdict::NoSign) == 1 && desk.astray == 0);
}

TEST("very many controls that do not show the focus") {
    start();
    HWND w = desk.front = window("Main", std::vector<CONTROLTYPEID>(100, button));
    desk.windows.front().open = false;
    for (int i = 2; i <= 100; i++) w->plain.push_back(i);
    const ULONGLONG begin = desk.now;
    const Run run = walk();
    CHECK(run.r.cut.empty() && run.rep.complete && noted(run, "Only the first of them were looked at") && run.r.notes.size() == 1);
    CHECK(run.rep.count(Verdict::NoSign) > 15 && run.rep.count(Verdict::NoSign) < 40 && desk.now - begin < 160000 && desk.longest < 5000);
}

TEST("only Win32 knows the focus") {
    HWND w = start();
    w->silent = true;
    CHECK(walk().rep.exitCode() == 0);
    w = start();
    w->silent = true;
    w->nodes[4].type = list;
    w->keeps = 4;
    CHECK(says(walk(), Verdict::Trap, "all leave the focus here"));
}

TEST("another program in front gets no key") {
    HWND main = start(), other = window("Other", {});
    other->ours = false;
    // While the text is read. It stays, so the walk comes back and starts again.
    desk.onText = [=] { if (desk.texts == 3) desk.front = other; };
    Run run = walk();
    CHECK(desk.astray == 0 && run.rep.exitCode() == 0 && noted(run, "Another window (\"Other\") came to the front"));
    // Twice is too often.
    main = start(), other = window("Other", {});
    other->ours = false;
    desk.onText = [=] { if (desk.texts == 3 || desk.texts == 9) desk.front = other; };
    run = walk();
    CHECK(desk.astray == 0 && run.rep.exitCode() == 2 && says(run, Verdict::NotChecked, "another window came to the front"));
    // Right after a key, and gone before anybody has to push it away.
    main = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) { desk.front = other; desk.in(900, [=] { desk.front = main; }); } };
    run = walk();
    CHECK(desk.astray == 0 && run.rep.exitCode() == 0 && run.r.notes.size() == 1);
    // Gone again before the walk looks for the next key. The key may have gone there all the same.
    main = start(), other = window("Other", {});
    other->ours = false;
    desk.slow = 50;
    desk.onTab = [=] { if (desk.tabs == 2) { desk.in(120, [=] { desk.front = other; }); desk.in(140, [=] { desk.front = main; }); } };
    run = walk();
    CHECK(run.rep.exitCode() == 0 && run.r.notes.empty());
    // Back again after a single look. The report must not call your own window another one.
    main = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) { desk.front = other; desk.onLook = [=] { desk.front = main; }; } };
    run = walk();
    CHECK(run.rep.exitCode() == 0 && run.r.notes == std::vector<std::string>{"Another window came to the front, so the walk started again."});
    // The first of two keys brings it up. The second one is for nobody then.
    main = start(), other = window("Other", {});
    other->ours = false;
    main->keeps = 1;
    desk.onKey = [=] { desk.front = other; };
    Options o;
    o.leave = keys("ctrl+m a");
    o.leaveText = "ctrl+m a";
    run = walk(o);
    CHECK(std::count(desk.sent.begin(), desk.sent.end(), std::vector<WORD>{VK_CONTROL, 'M'}) > 0 && std::count(desk.sent.begin(), desk.sent.end(), std::vector<WORD>{'A'}) == 0);
}

TEST("a program that hangs") {
    start();
    desk.onTab = [] { if (desk.tabs == 2) { std::lock_guard<std::mutex> hold(lock); hangs = true; } };
    const Run run = walk();
    CHECK(run.r.problem == "the program stopped answering Windows for 20 seconds" && run.r.program == "program.exe" && run.r.elements.empty());
    CHECK(stopped);
}

TEST("a program that answers slowly does not hang") {
    // Three and a half seconds for each question about the focus. Where nobody knows it, one key takes six of them.
    HWND w = start();
    w->silent = true;
    w->order.clear();
    desk.slow = 3500;
    const Run run = walk();
    CHECK(desk.longest < 20000 && run.r.problem.empty() && run.rep.exitCode() == 2);
}

TEST("a walk that takes too long") {
    start();
    desk.slow = 300;
    HWND w = desk.front = window("Main", std::vector<CONTROLTYPEID>(150, button));
    desk.windows.front().open = false;
    const ULONGLONG begin = desk.now;
    const Run run = walk();
    CHECK(run.r.title == "Main" && w->focus > 0);
    // Some six seconds of it go into finding and reading the window, and a key takes 0.8.
    CHECK(desk.now - begin > 95500 && desk.now - begin < 102000);
    CHECK(run.r.cut == "the walk took longer than 90 seconds" && run.rep.exitCode() == 2);
    CHECK(says(run, Verdict::NotChecked, "90 seconds") && run.rep.count(Verdict::Unreachable) == 0 && desk.longest < 5000);
}

TEST("the window closes during the walk") {
    // Nothing of the program is left.
    HWND w = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 3) { w->open = false; desk.front = other; } };
    Run run = walk();
    CHECK(desk.tabs == 3 && run.rep.exitCode() == 2 && noted(run, "The window closed during the walk"));
    // After it was brought back once.
    w = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) desk.front = other; if (desk.tabs == 5) { w->open = false; desk.front = nullptr; } };
    run = walk();
    CHECK(desk.tabs == 5 && run.rep.exitCode() == 2 && noted(run, "The window closed during the walk"));
    // While it is read for the second time.
    w = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) desk.front = other; };
    desk.onRead = [=] { if (desk.reads == 3) desk.in(100, [=] { w->open = false; desk.front = other; }); };
    run = walk();
    CHECK(run.r.problem == "the window closed before its controls were read" && desk.tabs == 2);
    // While Windows is asked for the focus. The menu that is open then belongs to another program.
    w = start(), other = window("Other", {});
    other->ours = false;
    desk.foreign = true;
    desk.slow = 200;
    for (screen::Node& n : w->nodes) n.window = nullptr; // Win32 knows no control by itself, as with most newer toolkits
    desk.onTab = [=] { if (desk.tabs == 3) desk.in(400, [=] { w->open = false; desk.front = other; }); };
    run = walk();
    CHECK(desk.tabs == 3 && !run.r.steps.back().menu && run.r.steps.back().away && noted(run, "The window closed during the walk"));
}

TEST("a greeting that makes room for the window") {
    HWND first = start(), second = window("Second", {button, button});
    desk.onRead = [=] { if (first->open) { first->open = false; desk.front = second; } };
    Run run = walk();
    CHECK(run.r.problem.empty() && run.r.title == "Second" && run.rep.exitCode() == 0);
    // Without a second window there is nothing to walk, and that takes no 20 seconds without a sign.
    first = start();
    desk.onRead = [=] { first->open = false; desk.front = nullptr; };
    run = walk();
    CHECK(run.r.problem == "the window closed before its controls were read, and after that the program did not show a window" && desk.longest < 20000 && desk.tabs == 0);
}

TEST("a window that is made small") {
    HWND w = start();
    desk.onTab = [=] { if (desk.tabs == 2) { w->minimized = true; desk.front = nullptr; } };
    Run run = walk();
    CHECK(run.rep.exitCode() == 0 && noted(run, "The window was minimized, so it was restored"));
    // The keys of the user did it. Then the walk goes on without them.
    w = start();
    w->keeps = 1;
    desk.onKey = [=] { w->minimized = true; desk.front = nullptr; };
    Options o;
    o.leave = keys("ctrl+m");
    o.leaveText = "ctrl+m";
    run = walk(o);
    CHECK(noted(run, "ctrl+m minimized the window") && run.r.leave.empty() && says(run, Verdict::Trap, "Tab, Shift+Tab and Ctrl+Tab all"));
    // It takes a moment, and the next key is due already.
    for (int texts : {1, 2}) {
        w = start();
        w->keeps = 1;
        auto after = std::make_shared<int>(0);
        desk.onKey = [=] { *after = 1; };
        desk.onText = [=] { if (*after && (*after)++ == 2 * texts) { w->minimized = true; desk.front = nullptr; } };
        run = walk(o);
        CHECK(noted(run, "ctrl+m minimized the window") == (texts == 1) && noted(run, "The window was minimized") == (texts == 2));
    }
    // It does not come back.
    w = start();
    desk.onTab = [=] { if (desk.tabs == 2) { w->minimized = w->stubborn = true; desk.front = nullptr; } };
    run = walk();
    CHECK(run.r.notes.empty() && run.r.steps.size() == 2 && run.r.steps.back().away && run.rep.exitCode() == 2);
}

TEST("a dialog that locks the window") {
    HWND main = start(), dialog = window("Save changes?", {button, button});
    desk.onTab = [=] { if (desk.tabs == 2) { main->enabled = false; desk.front = dialog; } };
    const Run run = walk();
    CHECK(run.r.title == "Save changes?" && run.rep.exitCode() == 0 && noted(run, "The dialog \"Save changes?\" came up and locked the window"));
    // It is there from the start, and another program is in front.
    HWND first = start(), welcome = window("Welcome", {button, button}), other = window("Other", {});
    first->popup = welcome;
    other->ours = false;
    desk.front = other;
    CHECK(walk().r.title == "Welcome");
    // The window hides and shows another one instead.
    first = start(), welcome = window("Welcome", {button, button});
    desk.onTab = [=] { if (desk.tabs == 2) { first->hidden = true; desk.front = welcome; } };
    CHECK(walk().r.title == "Welcome");
}

TEST("a window that sleeps until it was left once") {
    HWND w = start();
    w->sleeps = true;
    Run run = walk();
    CHECK(run.rep.exitCode() == 0 && noted(run, "Tab did nothing until the window had been left"));
    // Leaving it does not help here. That is tried once.
    w = start();
    w->order.clear();
    run = walk();
    CHECK(run.rep.exitCode() == 2 && run.r.notes.empty() && desk.tabs == 6 && desk.left == 1 && run.r.steps[0].uia == 0);
    // The focus gets lost on the way. That is no sleep, and the window stays where it is.
    w = start();
    desk.onTab = [=] { if (desk.tabs == 2) { w->order.clear(); w->focus = 0; } };
    run = walk();
    CHECK(run.rep.exitCode() == 2 && desk.left == 0 && run.r.steps[0].uia == 1 && says(run, Verdict::NotChecked, "only knows as the window itself"));
    // The same if only one of the two ever says where it is.
    for (bool silent : {false, true}) {
        w = start();
        w->silent = silent;
        if (!silent) for (auto& n : w->nodes) n.window = nullptr;
        desk.onTab = [=] { if (desk.tabs == 2) { w->order.clear(); w->focus = 0; } };
        run = walk();
        CHECK(desk.left == 0 && (silent ? run.r.steps[0].win32 : run.r.steps[0].uia) == 1 && (silent ? run.r.steps[0].uia : run.r.steps[0].win32) < 1);
    }
}

TEST("a control that comes up late") {
    HWND w = start();
    w->grows = true;
    const Run run = walk();
    CHECK(desk.reads == 4 && run.r.elements.size() == 5 && !run.r.elements.back().late && run.rep.exitCode() == 0);
}

TEST("the keys that open a window, and the button to press first") {
    HWND main = start(), dialog = window("Find", {edit, button});
    Options o;
    o.open = keys("ctrl+f");
    desk.onKey = [=] { desk.front = dialog; };
    Run run = walk(o);
    CHECK(run.r.title == "Find" && !run.r.sameWindow && run.rep.exitCode() == 0);
    // A menu instead of a window: no key is sent into it.
    main = start();
    desk.onKey = [] { desk.menu = true; };
    run = walk(o);
    CHECK(run.r.sameWindow && desk.tabs == 0 && says(run, Verdict::NotChecked, "the opening keys opened a menu"));
    // Another program comes up.
    main = start();
    HWND other = window("Other", {});
    other->ours = false;
    desk.onKey = [=] { desk.front = other; };
    run = walk(o);
    CHECK(run.r.problem == "another program came to the front after the opening keys" && desk.tabs == 0);
    o.open = keys("ctrl+f a");
    main = start(), other = window("Other", {});
    other->ours = false;
    desk.onKey = [=] { desk.front = other; };
    run = walk(o);
    CHECK(run.r.problem == "the program lost the front before the opening keys were sent");

    main = start();
    HWND second = window("Second", {button, button});
    o = {};
    o.dismiss = {"c2"};
    desk.onKey = [=] { main->open = false; desk.front = second; };
    run = walk(o);
    CHECK(run.r.title == "Second" && run.rep.exitCode() == 0 && noted(run, "Pressed \"c2\" before the walk"));
    start();
    o.dismiss = {"Skip"};
    run = walk(o);
    CHECK(run.r.title == "Main" && run.rep.exitCode() == 0 && noted(run, "There was no button \"Skip\" to press") && desk.longest < 5000);
    // The window with the button comes up late, and the one behind it stays open.
    main = start();
    second = window("Second", {button, button});
    second->nodes[1].name = L"Skip";
    HWND third = window("Third", {button, button});
    desk.in(5000, [=] { desk.front = second; });
    desk.onKey = [=] { desk.front = third; };
    run = walk(o);
    CHECK(run.r.title == "Third" && noted(run, "Pressed \"Skip\"") && run.r.notes.size() == 1);
    main = start();
    main->nodes[2].name = main->nodes[3].name = L"Skip";
    CHECK(walk(o).r.problem == "the button \"Skip\" could not be pressed, or there is more than one" && desk.tabs == 0);
    // The keys close the window, and nothing else is there.
    o = {};
    o.open = keys("ctrl+w");
    main = start();
    desk.onRead = [=] { main->open = false; };
    CHECK(walk(o).r.problem == "the window closed before its controls were read" && desk.reads == 2);
}

TEST("a list of controls that cannot be read") {
    const std::string slow = "reading the list of controls took longer than 15 seconds", many = "the window shows too many elements to read them all";
    start();
    desk.automation = false;
    CHECK(walk().r.problem == "UI Automation is not available" && desk.reads == 0);
    // At the first reading, at the second one, and when the walk starts again.
    for (int at : {1, 2, 3}) for (const auto& pair : {std::pair{Desk::Slow, slow}, std::pair{Desk::Many, many}, std::pair{Desk::Nothing, std::string("the window could not be read")}}) {
        HWND main = start(), other = window("Other", {});
        other->ours = false;
        const auto answer = pair.first;
        desk.onRead = [=] { if (desk.reads >= at) desk.answers = answer; };
        desk.onTab = [=] { if (desk.tabs == 2) desk.front = other; };
        const Run run = walk();
        CHECK(run.r.problem == pair.second && desk.tabs == (at == 3 ? 2 : 0) && run.rep.exitCode() == 2 && main->open);
        CHECK(desk.reads == at + (answer == Desk::Nothing && at != 2));
    }
    // One window after the other closes.
    HWND first = start(), second = window("Second", {button, button});
    desk.onRead = [=] { if (first->open) { first->open = false; desk.front = second; } else if (desk.reads == 3) second->open = false; };
    CHECK(walk().r.problem == "the window closed before its controls were read");
    // A long wait is no hanging program.
    start();
    Options o;
    o.waitMs = 25000;
    CHECK(walk(o).rep.exitCode() == 0 && desk.longest < 5000 && desk.now > 26000);
}

TEST("the command line and the keys as Windows gets them") {
    start();
    recordProgram({"C:\\My Tools\\my program.exe", "plain", "", "two words", "a\"b", "end\\", "end here\\", "x\\\" y", "a\tb"}, {});
    CHECK(desk.line == L"\"C:\\My Tools\\my program.exe\" plain \"\" \"two words\" \"a\\\"b\" end\\ \"end here\\\\\" \"x\\\\\\\" y\" \"a\tb\"");
    start();
    CHECK(recordProgram({"C:\\My Tools\\a.exe"}, {}).program == "a.exe");
    start();
    CHECK(recordProgram({"bin/a.exe"}, {}).program == "a.exe");
    start();
    Options o;
    o.open = keys("ctrl+a alt+z shift+left right up down ctrl+, f1 alt+shift+f12 0 9");
    walk(o);
    desk.sent.resize(std::min(desk.sent.size(), size_t(12)));
    CHECK(desk.sent == std::vector<std::vector<WORD>>({{VK_CONTROL, 'A'}, {VK_MENU, 'Z'}, {VK_SHIFT, VK_LEFT}, {VK_RIGHT}, {VK_UP}, {VK_DOWN}, {VK_CONTROL, VK_OEM_COMMA}, {VK_F1}, {VK_MENU, VK_SHIFT, WORD(VK_F1 + 11)}, {'0'}, {'9'}, {VK_TAB}}));
}

TEST("only the file that was found is started") {
    const auto said = [](std::vector<std::string> command) { start(); try { recordProgram(command, {}); } catch (const std::exception& e) { return std::string(e.what()); } return std::string(); };
    CHECK(said({"a.exe", "b&c"}) == "" && desk.file == L"X:\\a.exe" && desk.line == L"a.exe b&c");
    CHECK(said({"none.exe"}) == "cannot find the program none.exe" && desk.line.empty());
    CHECK(said({"two.exe"}) == "there is a program named two.exe in this folder and another one, C:\\elsewhere\\two.exe. Say which one with its folder, .\\two.exe is the one here" && desk.line.empty());
    for (const char* name : {"go.bat", "go.CMD"}) {
        CHECK(said({name, "a", "b c", ""}) == "" && desk.file == L"S:\\sys tem\\cmd.exe");
        CHECK(desk.line == L"\"S:\\sys tem\\cmd.exe\" /d /s /c \"\"X:\\" + toWide(name) + L"\" a \"b c\" \"\"\"");
    }
    for (const char* odd : {"a\"b", "%PATH%", "a&b", "a|b", "a<b", "a>b", "a^b", "a\rb", "a\nb"})
        CHECK(said({"go.bat", "x", odd}) == std::string("a batch file does not get \"") + odd + "\", because Windows could run a part of it as a command" && desk.line.empty());
    CHECK(said({"a%b.bat"}).starts_with("a batch file does not get ") && said({"a&b.bat"}) == "");
}

TEST("everything Windows says about a control arrives") {
    HWND w = start();
    screen::Node& n = w->nodes[2];
    n.className = L"class"; n.automationId = L"id"; n.accessKey = L"Alt+A"; n.shortcut = L"Ctrl+A"; n.help = L"help";
    n.enabled = false; n.offscreen = true; n.clickable = true; n.added = true; n.down = 3; n.up = 4; n.readOnly = true; n.command = 7; n.popup = true;
    n.rect = {-2000000, 5, 2000000, 1500000};
    w->nodes[3].framework = L"WinForm";
    w->nodes[3].focusable = false;
    w->nodes[3].clickable = true;
    w->nodes[3].parent = 2;
    w->nodes[4].framework = L"Qt";
    w->nodes[4].type = 50040;
    w->nodes[1].type = 49999;
    w->nodes[3].place = 1;
    desk.entries = {{L"File > Open", L"Open", L"Alt+F O", L"Ctrl+O", 8}};
    const Recording r = walk().r;
    const Element &a = r.elements[2], &b = r.elements[3], &c = r.elements[4];
    CHECK(a.className == "class" && a.automationId == "id" && a.framework == "Win32" && a.accessKey == "Alt+A" && a.shortcut == "Ctrl+A" && a.help == "help" && a.name == "c2");
    CHECK(!a.enabled && a.offscreen && a.focusable && a.clickable && a.added && a.down == 3 && a.up == 4 && a.readOnly && a.command == 7 && a.popup && a.tabStop == true && a.type == Type::Button);
    CHECK(b.enabled && !b.offscreen && !b.focusable && b.clickable && !b.added && b.down == -1 && b.up == -1 && !b.readOnly && b.command == 8 && !c.command && !b.popup && b.tabStop == true && b.parent == 2);
    CHECK(!c.tabStop && c.type == Type::Unknown && r.elements[1].type == Type::Unknown && r.elements[0].type == Type::Window);
    CHECK(a.rect.x == -1000000 && a.rect.y == 5 && a.rect.w == 1000000 && a.rect.h == 1000000 && b.rect.x == 10 && b.rect.w == 90 && b.rect.h == 20);
    CHECK(r.title == "Main" && r.className == "Made up" && r.window.w == 400 && r.window.h == 300);
    CHECK(r.menu.size() == 1 && r.menu[0].path == "File > Open" && r.menu[0].name == "Open" && r.menu[0].keys == "Alt+F O" && r.menu[0].shortcut == "Ctrl+O" && r.menu[0].id == 8);
    CHECK(r.shot.x == 3 && r.shot.y == 5 && r.shot.w == 110 && r.shot.h == 280 && r.picture.x == 3 && r.picture.y == 5 && r.picture.cols == 13 && r.picture.rows == 35);
}

TEST("what a key did to the text and to the picture") {
    for (size_t spot : {39, 40}) for (bool types : {false, true}) {
        HWND w = start();
        w->keeps = 1;
        w->paints = true;
        w->types = types;
        w->spot = spot;
        const Recording r = walk().r;
        // The key that brought the focus there says nothing about either.
        CHECK(std::all_of(r.steps.begin() + 1, r.steps.end(), [&](const Step& s) { return s.drawn == (spot == 40); }));
        CHECK(r.steps.size() > 3 && !r.steps[0].typed && !r.steps[0].drawn && r.steps[1].typed == int(types) && r.steps[1].drawn == (spot == 40) && r.steps[1].ms > 100);
    }
    // A window that moves by itself is not asked for its picture.
    HWND w = start();
    w->keeps = 1;
    w->restless = 1000000000;
    const Recording r = walk().r;
    CHECK(r.steps[1].typed == 0 && !r.steps[1].drawn);
}

TEST("the focus takes a moment to arrive") {
    for (DWORD lag : {30, 90, 170, 210}) {
        HWND w = start();
        w->lag = lag;
        const Run run = walk();
        CHECK(run.rep.exitCode() == 0 && run.r.steps.size() == 10 && std::all_of(run.r.steps.begin(), run.r.steps.end(), [](const Step& s) { return s.uia > 0 && !s.typed; }));
    }
}

TEST("a page that is still loading") {
    HWND w = start();
    const std::vector<screen::Node> full = w->nodes;
    // Nothing yet but the buttons of the frame, a hidden one and a text. Something to use comes after eight seconds.
    w->nodes[1].type = UIA_TitleBarControlTypeId;
    w->nodes[2].parent = 1;
    w->nodes[3].offscreen = true;
    w->nodes[4].type = 50020;
    desk.in(12000, [=] { w->nodes = full; });
    Run run = walk();
    CHECK(run.rep.exitCode() == 0 && run.rep.controls == 4 && desk.reads == 5 && desk.longest < 5000);
    // It never comes, and the walk begins without it.
    w = start();
    for (size_t i = 1; i < w->nodes.size(); i++) w->nodes[i].type = 50020;
    run = walk();
    CHECK(desk.reads == 7 && run.r.problem.empty() && desk.tabs > 0);
}

TEST("an error on the way comes out at the end") {
    start();
    desk.onText = [] { throw std::runtime_error("no memory"); };
    std::string what;
    try { recordProgram({"program.exe"}, {}); } catch (const std::exception& e) { what = e.what(); }
    CHECK(what == "no memory");
}

TEST("programs that do not start, and windows that do not come") {
    Options o;
    start();
    desk.starts = desk.exists = false;
    ended = true; // no walk begins
    std::string what;
    try { recordProgram({"no such.exe"}, o); } catch (const std::exception& e) { what = e.what(); }
    CHECK(what == "cannot find the program no such.exe" && desk.reads == 0);
    desk.exists = true;
    CHECK(walk().r.problem == "the program did not start");

    HWND w = start(), other = window("Other", {});
    other->ours = false;
    w->stubborn = true;
    desk.front = other;
    CHECK(walk().r.problem == "the window did not come to the front" && desk.tabs == 0);
    // The same in the middle of the walk.
    w = start(), other = window("Other", {});
    other->ours = false;
    desk.onTab = [=] { if (desk.tabs == 2) { w->stubborn = true; desk.front = other; } };
    Run run = walk();
    CHECK(run.r.notes.empty() && desk.tabs == 2 && run.r.steps.size() == 2 && says(run, Verdict::NotChecked, "another window came to the front"));
    // The program has two windows, and the smaller one is in front.
    w = start();
    desk.front = window("Second", {button, button});
    run = walk();
    CHECK(run.r.title == "Second" && run.rep.exitCode() == 0 && w->focus == 0);
}

TEST("starting again leaves nothing behind") {
    HWND w = start();
    desk.entries = {{L"File > Open", L"Open", L"Alt+F O", L"Ctrl+O", 8}};
    desk.onTab = [=] { if (desk.tabs == 2) { w->minimized = true; desk.front = nullptr; } };
    Run run = walk();
    CHECK(run.r.menu.size() == 1 && run.r.elements.size() == 5 && run.r.steps.size() == 10 && run.r.start.uia == 2);
    // A control that is never on the list: read again once, then the walk goes on with what there is.
    w = start();
    w->grows = w->always = true;
    run = walk();
    CHECK(desk.reads == 4 && run.r.elements.size() == 5 && run.r.elements.back().late && !run.r.elements[3].late && run.rep.exitCode() == 2);
}

TEST("a focus that nobody knows is not a window that sleeps") {
    HWND w = start();
    w->strange = true;
    const Run run = walk();
    CHECK(run.r.start.strange && run.r.start.uia == -1 && run.r.notes.empty() && run.rep.exitCode() == 2);
    CHECK(run.r.steps.size() == 10 && run.r.steps[0].win32 == 1 && run.r.steps[0].strange);
    // Not even Win32 knows it.
    w = start();
    w->strange = true;
    for (auto& n : w->nodes) n.window = nullptr;
    const Recording r = walk().r;
    CHECK(r.steps.size() == 3 && r.steps[0].win32 == -1 && r.steps[0].strange && desk.left == 0);
}

TEST("another window of the program that locks nothing is no dialog") {
    HWND main = start(), notes = window("Notes", {button});
    desk.onTab = [=] { if (desk.tabs == 2) desk.front = notes; };
    const Run run = walk();
    CHECK(run.r.title == "Main" && noted(run, "Another window (\"Notes\") came to the front") && run.rep.exitCode() == 0 && desk.front == main);
}

TEST("the focus goes through two other controls first") {
    HWND w = start();
    desk.onTab = [=] {
        if (desk.tabs != 1) return;
        const int last = w->focus;
        w->focus = 4;
        desk.in(80, [=] { w->focus = 3; });
        desk.in(120, [=] { w->focus = last; });
    };
    const Run run = walk();
    CHECK(run.r.steps[0].uia == 1 && run.rep.exitCode() == 0);
}

TEST("the program is gone before the next one starts") {
    start();
    CHECK(walk().r.problem.empty() && stopped);
    start();
    desk.onText = [] { throw std::runtime_error("no memory"); };
    try { recordProgram({"program.exe"}, {}); } catch (const std::exception&) {}
    CHECK(stopped);
}

TEST("a command is refused before anything starts") {
    const auto said = [](std::vector<std::string> command) { start(); try { checkCommand(command); } catch (const std::exception& e) { return std::string(e.what()); } return std::string(); };
    CHECK(said({"a.exe", "b&c"}) == "" && said({"go.bat", "a"}) == "");
    CHECK(said({"go.bat", "a", "b&c"}).starts_with("a batch file does not get \"b&c\"") && said({"none.exe"}) == "cannot find the program none.exe");
    CHECK(!began && desk.line.empty());
}

// The last one, because nothing is walked in this process any more after it.
TEST("a program that cannot be left lets no other window be walked") {
    start();
    desk.onTab = [] { if (desk.tabs == 2) { std::lock_guard<std::mutex> hold(lock); hangs = clings = true; } };
    CHECK(recordProgram({"bin/program.exe"}, {}).problem == "the program stopped answering Windows for 20 seconds" && stopped);
    // The first walk still waits, so the made-up desk is left alone.
    const size_t keysBefore = desk.sent.size();
    desk.line.clear();
    const Recording next = recordProgram({"bin/program.exe"}, {});
    CHECK(next.problem == "not walked, because the program of an earlier window hangs and could not be left" && next.program == "program.exe");
    CHECK(desk.line.empty() && desk.sent.size() == keysBefore && judge(next).exitCode() == 2);
    // It comes back in the end. The window after it is still not walked.
    { std::unique_lock<std::mutex> hold(lock); clings = false; changed.notify_all(); changed.wait(hold, [] { return ended; }); }
    CHECK(recordProgram({"program.exe"}, {}).problem == next.problem && desk.line.empty() && desk.sent.size() == keysBefore);
}
