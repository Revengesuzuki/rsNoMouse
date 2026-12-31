// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef UNICODE
#define UNICODE
#endif
#include "screen.h"
#include "session.h"

#include "../src/picture.h"
#include "../src/walk.h"

#include <algorithm>
#include <chrono>
#include <future>
#include <memory>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>

namespace nomouse {

std::string toUtf8(const wchar_t* s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
    std::string out(size_t(n > 0 ? n - 1 : 0), '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, s, -1, out.data(), n, nullptr, nullptr);
    return out;
}
std::wstring toWide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring out(size_t(n > 0 ? n - 1 : 0), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    return out;
}
bool sameName(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
std::string programPath(const std::string& name) {
    std::wstring other;
    return toUtf8(screen::findProgram(toWide(name), other).c_str());
}
static UINT pageBefore = 0;
// Ctrl+C, a closed console or a job that is called off: Windows ends us right after this, and the job object ends the program.
static BOOL WINAPI calledOff(DWORD) {
    screen::letGo();
    leaveConsole(pageBefore);
    return FALSE;
}
unsigned prepareConsole() {
    // Libraries come from Windows only. Otherwise one with a borrowed name next to rsNoMouse would do, in the folder for downloads for example.
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetProcessDPIAware();            // or the rectangles of the program would be scaled
    pageBefore = GetConsoleOutputCP();
    SetConsoleCtrlHandler(calledOff, TRUE);
    SetConsoleOutputCP(CP_UTF8);
    return pageBefore;
}
void leaveConsole(unsigned before) {
    screen::letGo();                 // the walk may still be at it in its own thread, after a program that hangs
    if (before) SetConsoleOutputCP(before);
}

namespace {

// Quotes one argument the way CommandLineToArgvW reads it back.
std::wstring quoted(const std::wstring& a) {
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
    std::wstring out = L"\"";
    size_t slashes = 0;
    for (wchar_t c : a) {
        if (c == L'\\') { slashes++; continue; }
        out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        out += c;
    }
    return out.append(slashes * 2, L'\\') + L"\"";
}

std::string lowerEnding(const std::wstring& file) {
    std::string out = file.size() < 4 ? "" : toUtf8(file.substr(file.size() - 4).c_str());
    for (char& c : out) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return out;
}

// A batch file is for cmd.exe. Windows would start that by itself, but "./go.bat" did not work that way.
// cmd.exe reads the whole line again. Nothing goes in that it could take for another command.
std::wstring batchLine(const std::wstring& cmd, const std::wstring& file, const std::vector<std::string>& command) {
    std::wstring line = quoted(cmd) + L" /d /s /c \"\"" + file + L"\"";
    for (size_t i = 0; i < command.size(); i++) {
        const std::wstring a = i ? toWide(command[i]) : file;
        if (a.find_first_of(i ? L"\"%&|<>^\r\n" : L"%") != std::wstring::npos)
            throw std::runtime_error("a batch file does not get \"" + toUtf8(a.c_str()) + "\", because Windows could run a part of it as a command");
        if (i) line += L" " + quoted(a);
    }
    return line + L"\"";
}

// The file to start and the line that goes with it.
std::pair<std::wstring, std::wstring> commandLine(const std::vector<std::string>& command) {
    std::wstring other, file = screen::findProgram(toWide(command[0]), other), line;
    if (!other.empty()) throw std::runtime_error("there is a program named " + command[0] + " in this folder and another one, " + toUtf8(other.c_str()) + ". Say which one with its folder, .\\" + command[0] + " is the one here");
    if (file.empty()) throw std::runtime_error("cannot find the program " + command[0]);
    if (const std::string ending = lowerEnding(file); ending == ".bat" || ending == ".cmd") {
        const std::wstring cmd = screen::systemFolder() + L"\\cmd.exe";
        line = batchLine(cmd, file, command);
        file = cmd;
    } else for (const std::string& a : command) line += (line.empty() ? L"" : L" ") + quoted(toWide(a));
    return {file, line};
}

WORD code(const std::string& k) {
    if (k == "ctrl") return VK_CONTROL;
    if (k == "alt") return VK_MENU;
    if (k == "shift") return VK_SHIFT;
    if (k == "left") return VK_LEFT;
    if (k == "right") return VK_RIGHT;
    if (k == "up") return VK_UP;
    if (k == "down") return VK_DOWN;
    if (k == ",") return VK_OEM_COMMA;
    if (k.size() > 1) return WORD(VK_F1 + std::stoi(k.substr(1)) - 1);
    return WORD(k[0] >= 'a' ? k[0] - 32 : k[0]);
}

// The walk can only ask for these three, and for the keys the user named.
std::vector<WORD> codes(Key k) {
    switch (k) {
        case Key::Tab: return {VK_TAB};
        case Key::ShiftTab: return {VK_SHIFT, VK_TAB};
        case Key::CtrlTab: return {VK_CONTROL, VK_TAB};
        default: return {};
    }
}

Type typeOf(CONTROLTYPEID id) {
    static constexpr Type order[] = {
        Type::Button, Type::Unknown, Type::CheckBox, Type::ComboBox, Type::Edit, Type::Hyperlink, Type::Image, Type::ListItem, Type::List, Type::Menu, Type::MenuBar,
        Type::MenuItem, Type::ProgressBar, Type::RadioButton, Type::ScrollBar, Type::Slider, Type::Spinner, Type::StatusBar, Type::Tab, Type::TabItem, Type::Text, Type::ToolBar,
        Type::ToolTip, Type::Tree, Type::TreeItem, Type::Custom, Type::Group, Type::Thumb, Type::DataGrid, Type::DataItem, Type::Document, Type::SplitButton, Type::Window,
        Type::Pane, Type::Header, Type::HeaderItem, Type::Table, Type::TitleBar, Type::Separator};
    int i = id - UIA_ButtonControlTypeId;
    return i >= 0 && i < int(std::size(order)) ? order[i] : Type::Unknown;
}

class Walker {
public:
    Walker(Recording& r, screen::Program& p, const Options& o) : r_(r), program_(p), o_(o) {}

    std::string go() {
        const std::vector<Chord>& open = o_.open;
        const int waitMs = o_.waitMs;
        std::string error;
        if (!tree_.open(error)) return error;
        if (std::string e = findWindow(waitMs); !e.empty()) return e;
        for (const std::string& name : o_.dismiss) if (std::string e = dismiss(name); !e.empty()) return e;
        const HWND first = window_;
        for (const Chord& c : open) {
            if (!program_.owns(GetForegroundWindow())) return "the program lost the front before the opening keys were sent";
            send(c);
            Sleep(700);
        }
        if (!open.empty()) {
            Sleep(500);
            window_ = GetForegroundWindow();
            if (!program_.owns(window_)) return "another program came to the front after the opening keys";
            r_.sameWindow = window_ == first;
        }
        // A window that has just closed belongs to nobody. That is looked at below.
        if (screen::elevatedAbove(window_) && IsWindow(window_)) return "the program runs with higher rights, Windows does not pass our keys to it";
        std::string trouble = readTree();
        if (!IsWindow(window_)) {
            // A greeting or a loading window makes room for the real one. Look for that, once.
            if (!open.empty()) return gone;
            if (std::string e = findWindow(1000); !e.empty()) return std::string(gone) + ", and after that " + e;
            trouble = readTree();
            if (!IsWindow(window_)) return gone;
        }
        if (!trouble.empty()) return trouble;

        r_.leave = o_.leaveText;
        bool again = false, recalled = false, woken = false;
        ULONGLONG end = GetTickCount64() + 90000;
        screen::Shot before = screen::shoot(window_);
        quiet_ = holdsStill(before);
        fillPicture(before);
        r_.start = look(Key::None);
        if (r_.sameWindow && r_.start.menu) return "";       // the keys opened a menu and picked nothing
        for (;;) {
            Key k = follow(r_).next;
            screen::alive();
            const HWND front = GetForegroundWindow();
            if (!recalled && ((k != Key::None && front != window_) || (!r_.steps.empty() && r_.steps.back().away))) {
                recalled = true;
                const HWND earlier = window_;
                if (recall(front)) {
                    if (std::string e = restart(window_ != earlier); !e.empty()) return e;
                    continue;
                }
            }
            if (k == Key::None) {
                if (!IsWindow(window_)) r_.notes.push_back("The window closed during the walk.");
                // Some programs take keys only after they have been left and entered once.
                const bool dead = asleep();
                if (woken && !dead) r_.notes.push_back("Tab did nothing until the window had been left and entered again. Somebody who starts it without a mouse has to do the same.");
                if (woken || !dead) return "";
                woken = true;
                if (!screen::leaveAndReturn(window_)) return "";
                if (std::string e = restart(); !e.empty()) return e;
                continue;
            }
            if (GetTickCount64() > end) { r_.cut = "the walk took longer than 90 seconds"; return ""; }
            // Reading the text and the picture can take a while, so the front window is looked at before and after it.
            std::optional<int> length;
            if (GetForegroundWindow() == window_) {
                length = tree_.focusedTextLength();
                if (quiet_) before = screen::shoot(window_);
            }
            // The only place where a walk key is sent, right after making sure who gets it.
            if (GetForegroundWindow() != window_) { Step s; s.key = k; s.away = true; r_.steps.push_back(s); continue; }
            const ULONGLONG sent = GetTickCount64();
            const Step last = r_.steps.empty() ? r_.start : r_.steps.back();
            // Windows shows its frames only after the first key, so that one says nothing about a single control.
            std::optional<Rect> from;
            if (quiet_ && !r_.steps.empty() && (k == Key::Tab || k == Key::ShiftTab) && focusOf(r_, last) > 0) from = spot(last);
            if (GetForegroundWindow() != window_) continue;
            // The first of several keys may already bring up another window.
            if (k == Key::Leave) for (const Chord& c : o_.leave) { if (GetForegroundWindow() != window_) break; send(c); Sleep(100); }
            else screen::press(codes(k));
            Step s = settle(k);
            s.ms = int(GetTickCount64() - sent);
            // Where UI Automation says nothing, Win32 knows whether the focus went on.
            const bool stayed = !s.away && s.uia == last.uia && focusOf(r_, s) == focusOf(r_, last);
            if (stayed && length) if (auto after = tree_.focusedTextLength()) s.typed = *after - *length;
            if (stayed && quiet_) if (int d = screen::differences(before, screen::shoot(window_)); d >= 0) s.drawn = d >= enough;
            if (from && !s.away && !s.menu && !s.strange && focusOf(r_, s) > 0 && focusOf(r_, s) != focusOf(r_, last)) end += compare(s, last, before, *from);
            r_.steps.push_back(s);
            // Some pages are filled in only when they are used. Read again and start over, once.
            if (!again && r_.elements.back().late) {
                again = true;
                if (std::string e = restart(); !e.empty()) return e;
            }
        }
    }

private:
    static constexpr const char* gone = "the window closed before its controls were read";
    static constexpr int enough = 40;            // pixels, more than a blinking text cursor

    // A window that changes by itself tells us nothing when it changes after a key.
    bool holdsStill(const screen::Shot& first) const {
        Sleep(700);
        const int moving = screen::differences(first, screen::shoot(window_));
        return moving >= 0 && moving < enough;
    }

    // Where the control with the focus is now. Empty when it cannot be seen.
    std::optional<Rect> spot(const Step& s) {
        RECT r{};
        if (s.uia > 0) {
            const auto now = tree_.focusedRect();
            if (!now) return {};
            r = *now;
        } else if (!GetWindowRect(nodes_[size_t(s.win32)].window, &r)) return {};
        if (!screen::inSight(window_, r)) return {};
        return box(r);
    }

    // Does anything show that the focus went from one control to the other? Returns the time that the extra looks took.
    ULONGLONG compare(Step& s, const Step& last, const screen::Shot& before, const Rect& from) {
        const int here = focusOf(r_, s), there = focusOf(r_, last);
        // The text cursor blinks and is a sign.
        GUITHREADINFO g{};
        g.cbSize = sizeof g;
        if (const DWORD thread = GetWindowThreadProcessId(window_, nullptr); thread && GetGUIThreadInfo(thread, &g) && g.hwndCaret) shown_.insert(here);
        // On the way back only those that showed nothing on the way there.
        const bool back = s.key == Key::ShiftTab;
        const bool one = !shown_.count(here) && (!back || plain_.count(here)), other = !shown_.count(there) && (!back || plain_.count(there));
        if (!one && !other) return 0;
        const auto to = spot(s);
        if (!to || to->holds(from) || from.holds(*to)) return 0;
        const Rect a{from.x - before.x, from.y - before.y, from.w, from.h}, b{to->x - before.x, to->y - before.y, to->w, to->h};
        const ULONGLONG begin = GetTickCount64();
        int came = 0, went = 0;
        // A frame may fade in, and a cursor that the program draws by itself blinks. So nothing is believed only after a while.
        for (DWORD wait : {0, 200, 400, 600}) {
            if (wait && spent_[back] + (GetTickCount64() - begin) > 30000) {
                if (!hurried_) r_.notes.push_back("Many controls here do not show that they have the focus. Only the first of them were looked at.");
                hurried_ = true;
                return GetTickCount64() - begin;
            }
            screen::alive();
            if (wait) Sleep(wait);
            const screen::Shot now = screen::shoot(window_);
            if (GetForegroundWindow() != window_ || now.w != before.w || now.h != before.h || now.pixels.empty()) return GetTickCount64() - begin;
            came = std::max(came, signs(before.pixels, now.pixels, now.w, b, a));
            went = std::max(went, signs(before.pixels, now.pixels, now.w, a, b));
            if ((came || !one) && (went || !other)) break;
        }
        if (one) s.came = came;
        if (other) s.went = went;
        if (one) (came ? shown_ : plain_).insert(here);
        if (other) (went ? shown_ : plain_).insert(there);
        const ULONGLONG took = GetTickCount64() - begin;
        spent_[back] += took;
        return took;
    }

    static void send(const Chord& c) {
        screen::alive(); // each key takes a while, and many of them are no hanging program
        std::vector<WORD> v;
        for (const std::string& k : c.keys) v.push_back(code(k));
        screen::press(v);
    }

    std::string restart(bool other = false) {
        r_.steps.clear();
        shown_.clear();
        plain_.clear();
        std::string e = readTree();
        if (!IsWindow(window_)) return gone;
        if (!e.empty()) return e;
        const screen::Shot now = screen::shoot(window_);
        if (other) quiet_ = holdsStill(now); // after the reading, a new window needs a moment to settle
        fillPicture(now);
        r_.start = look(Key::None);
        return "";
    }

    // Presses a button the user named. It may take a while to come up, and on the second start of a program it may never do.
    std::string dismiss(const std::string& name) {
        for (int i = 0; i < 20; i++) {
            screen::alive();
            HWND front = GetForegroundWindow();
            if (program_.owns(front)) window_ = front;
            int done = tree_.press(window_, toWide(name));
            if (done < 0) return "the button \"" + name + "\" could not be pressed, or there is more than one";
            if (done) {
                r_.notes.push_back("Pressed \"" + name + "\" before the walk.");
                Sleep(1500);
                front = GetForegroundWindow();
                window_ = program_.owns(front) ? front : program_.mainWindow();
                return window_ && screen::bringToFront(window_) ? "" : "no window was left after \"" + name + "\" was pressed";
            }
            Sleep(500);
        }
        r_.notes.push_back("There was no button \"" + name + "\" to press.");
        return "";
    }

    // The focus never left the window itself.
    bool asleep() const {
        if (r_.steps.empty() || follow(r_).forward.end != End::NoFocus) return false;
        for (const Step& s : r_.steps) if (s.uia > 0 || s.win32 > 0 || s.strange || s.menu || s.away) return false;
        return true;
    }

    // Another window came to the front. Notices go away by themselves, the rest is told to wait. Once.
    bool recall(HWND other) {
        if (IsIconic(window_)) {
            // The keys the user named may mean something else here. Then the walk goes on without them.
            ShowWindowAsync(window_, SW_RESTORE);
            Sleep(500);
            if (IsIconic(window_) || !screen::bringToFront(window_)) return false;
            const bool ours = !r_.steps.empty() && (r_.steps.back().key == Key::Leave || (r_.steps.size() > 1 && r_.steps[r_.steps.size() - 2].key == Key::Leave));
            r_.notes.push_back(ours ? r_.leave + " minimized the window, so the walk started again without it." : "The window was minimized, so it was restored and the walk started again.");
            if (ours) r_.leave.clear();
            return true;
        }
        const std::string who = other == window_ ? "" : screen::titleOf(other); // it may be gone already
        for (int i = 0; i < 30 && GetForegroundWindow() != window_; i++) { screen::alive(); Sleep(100); }
        if (!IsWindow(window_) || !IsWindowVisible(window_)) {
            HWND now = GetForegroundWindow();
            if (!program_.owns(now)) return false;
            window_ = now;
        }
        // A dialog that locks the window wants an answer first, for somebody with a keyboard as well.
        if (HWND now = GetForegroundWindow(); now != window_ && !IsWindowEnabled(window_) && program_.owns(now)) {
            window_ = now;
            const std::string name = screen::titleOf(now);
            r_.notes.push_back("The dialog" + (name.empty() ? std::string() : " \"" + name + "\"") + " came up and locked the window, so the walk went through the dialog.");
            return true;
        }
        if (!screen::bringToFront(window_)) return false;
        r_.notes.push_back("Another window" + (who.empty() ? std::string() : " (\"" + who + "\")") + " came to the front, so the walk started again.");
        return true;
    }

    // Anything a person could use, apart from the frame and the menu?
    bool hasControls() const {
        for (const screen::Node& n : nodes_) {
            bool control = false;
            for (CONTROLTYPEID t : {UIA_ButtonControlTypeId, UIA_CheckBoxControlTypeId, UIA_ComboBoxControlTypeId, UIA_EditControlTypeId, UIA_HyperlinkControlTypeId, UIA_ListControlTypeId, UIA_RadioButtonControlTypeId,
                                    UIA_SliderControlTypeId, UIA_SpinnerControlTypeId, UIA_TabControlTypeId, UIA_TreeControlTypeId, UIA_DataGridControlTypeId, UIA_SplitButtonControlTypeId}) control |= n.type == t;
            if (!control || n.offscreen) continue;
            bool frame = false;
            for (int p = n.parent; p >= 0; p = nodes_[size_t(p)].parent) frame |= nodes_[size_t(p)].type == UIA_TitleBarControlTypeId || nodes_[size_t(p)].type == UIA_MenuBarControlTypeId;
            if (!frame) return true;
        }
        return false;
    }

    void fillPicture(const screen::Shot& s) {
        r_.shot = {s.x, s.y, s.w, s.h, {s.pixels.begin(), s.pixels.end()}};
        for (auto& p : r_.shot.pixels) p &= 0xFFFFFF;
        r_.picture = busyCells(r_.shot);
    }

    std::string findWindow(int waitMs) {
        ULONGLONG until = GetTickCount64() + ULONGLONG(waitMs);
        // Splash screens come and go, so the whole time is used.
        while (GetTickCount64() < until) { screen::alive(); Sleep(100); }
        for (int i = 0; i < 50 && !(window_ = program_.mainWindow()); i++) Sleep(200);
        if (!window_) return "the program did not show a window";
        HWND front = GetForegroundWindow();
        if (program_.owns(front)) { window_ = front; return ""; }
        window_ = screen::dialogOf(window_);
        if (!screen::bringToFront(window_)) return "the window did not come to the front";
        return "";
    }

    std::string readTree() {
        std::vector<screen::Node> first;
        auto slow = [&] { return tree_.tooMany() ? "the window shows too many elements to read them all" : "reading the list of controls took longer than 15 seconds"; };
        if (!tree_.read(window_, first) && !first.empty()) return slow();
        // Chromium builds its tree only after somebody asked for it.
        Sleep(2500);
        bool whole = tree_.read(window_, nodes_);
        // A page that is still loading has nothing to show yet.
        for (int i = 0; i < 5 && whole && !nodes_.empty() && !hasControls() && IsWindow(window_); i++) { screen::alive(); Sleep(2500); whole = tree_.read(window_, nodes_); }
        if (nodes_.empty()) return "the window could not be read";
        if (!whole) return slow();
        wchar_t text[512] = L"";
        GetWindowTextW(window_, text, 512);
        r_.title = toUtf8(text);
        GetClassNameW(window_, text, 512);
        r_.className = toUtf8(text);
        RECT w{};
        GetWindowRect(window_, &w);
        r_.window = box(w);
        const auto menu = screen::menuOf(window_);
        screen::matchToolbars(nodes_, menu);
        r_.elements.clear();
        for (const screen::Node& n : nodes_) r_.elements.push_back(element(n));
        r_.menu.clear();
        for (const screen::Entry& e : menu) r_.menu.push_back({toUtf8(e.path.c_str()), toUtf8(e.name.c_str()), toUtf8(e.keys.c_str()), toUtf8(e.shortcut.c_str()), e.id});
        return "";
    }

    static Element element(const screen::Node& n) {
        Element e;
        e.parent = n.parent;
        e.type = typeOf(n.type);
        e.name = toUtf8(n.name.c_str());
        e.className = toUtf8(n.className.c_str());
        e.automationId = toUtf8(n.automationId.c_str());
        e.framework = toUtf8(n.framework.c_str());
        e.accessKey = toUtf8(n.accessKey.c_str());
        e.shortcut = toUtf8(n.shortcut.c_str());
        e.help = toUtf8(n.help.c_str());
        e.rect = box(n.rect);
        e.enabled = n.enabled;
        e.offscreen = n.offscreen;
        e.focusable = n.focusable;
        e.clickable = n.clickable;
        e.added = n.added;
        e.down = n.down;
        e.up = n.up;
        e.readOnly = n.readOnly;
        e.command = n.command;
        e.popup = n.popup;
        // Only toolkits that use Win32 dialogs look at the style.
        if (e.framework == "Win32" || e.framework == "WinForm") e.tabStop = n.tabStop;
        return e;
    }

    // Some programs report places far beyond any screen. A saved walk takes numbers up to a million.
    static Rect box(const RECT& r) {
        auto held = [](long long v) { return int(std::clamp(v, -1000000LL, 1000000LL)); };
        return {held(r.left), held(r.top), held((long long)r.right - r.left), held((long long)r.bottom - r.top)};
    }

    Step look(Key k) {
        screen::alive(); // one key takes several looks, and a slow program still answers
        Step s;
        s.key = k;
        size_t known = nodes_.size();
        int f = tree_.focused(nodes_);
        if (nodes_.size() > known) { r_.elements.push_back(element(nodes_.back())); r_.elements.back().late = true; }
        s.uia = f >= 0 ? f : -1;
        s.strange = f == -2;
        GUITHREADINFO g{};
        g.cbSize = sizeof g;
        // For a window that has just closed there is no thread, and Windows would answer for the one in front.
        if (const DWORD thread = GetWindowThreadProcessId(window_, nullptr); thread && GetGUIThreadInfo(thread, &g)) {
            s.menu = (g.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE)) != 0;
            for (size_t i = 0; g.hwndFocus && i < nodes_.size(); i++) if (nodes_[i].window == g.hwndFocus) { s.win32 = int(i); break; }
        }
        return s;
    }

    // Focus moves a moment after the key. Wait until two looks agree.
    Step settle(Key k) {
        Sleep(60);
        Step s;
        for (int i = 0; i < 8; i++) {
            if (GetForegroundWindow() != window_) { s = {}; s.key = k; s.away = true; return s; }
            Step now = look(k);
            if (i > 0 && now.uia == s.uia && now.win32 == s.win32 && (now.uia >= 0 || now.win32 > 0 || i > 4)) return now;
            s = now;
            Sleep(40);
        }
        return s;
    }

    Recording& r_;
    screen::Program& program_;
    const Options& o_;
    screen::Tree tree_;
    std::vector<screen::Node> nodes_;
    HWND window_ = nullptr;
    std::set<int> shown_, plain_;    // controls that have shown the focus already, and those that had it and did not
    ULONGLONG spent_[2] = {};        // on looks at them, with Tab and with Shift+Tab
    bool hurried_ = false;           // there was no time for all of them
    bool quiet_ = false; // the window does not change by itself
};

}

void checkCommand(const std::vector<std::string>& command) { commandLine(command); }

Recording recordProgram(const std::vector<std::string>& command, const Options& options) {
    // The work runs in a thread of its own, so a program that hangs cannot take us along.
    struct Work { Recording r; screen::Program program; };
    auto work = std::make_shared<Work>();
    Recording& r = work->r;
    const size_t slash = command[0].find_last_of("/\\");
    r.program = slash == std::string::npos ? command[0] : command[0].substr(slash + 1);
    const std::string name = r.program;
    // The walk of an earlier window may still wait for its program. It must not come back and press keys while another window is in front.
    static bool stuck = false;
    if (stuck) { r.problem = "not walked, because the program of an earlier window hangs and could not be left"; return r; }
    auto [file, line] = commandLine(command);
    if (!work->program.start(file, line, r.problem)) {
        if (work->program.missing()) throw std::runtime_error("cannot find the program " + command[0]);
        return r;
    }
    screen::alive();
    std::promise<void> done;
    auto finished = done.get_future();
    std::thread([work, options](std::promise<void> end) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try {
            { Walker w(work->r, work->program, options); work->r.problem = w.go(); }
            end.set_value();
        } catch (...) { end.set_exception(std::current_exception()); }
        CoUninitialize();
    }, std::move(done)).detach();
    while (finished.wait_for(std::chrono::milliseconds(200)) != std::future_status::ready) {
        if (screen::quietFor() < 20000) continue;
        work->program.stop();
        stuck = finished.wait_for(std::chrono::seconds(10)) != std::future_status::ready;
        Recording hung;
        hung.program = name;
        hung.problem = "the program stopped answering Windows for 20 seconds";
        return hung;
    }
    work->program.stop();            // the thread may hold on to it a moment longer, and the next window needs a new start
    finished.get();
    return r;
}

}
