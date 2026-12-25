// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef UNICODE
#define UNICODE
#endif
#include "screen.h"
#include "session.h"

#include "../src/walk.h"

#include <chrono>
#include <future>
#include <memory>
#include <thread>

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
void prepareConsole() {
    SetConsoleOutputCP(CP_UTF8);
    SetProcessDPIAware();            // or the rectangles of the program would be scaled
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

// The walk can only ask for these three.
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
    Walker(Recording& r, screen::Program& p) : r_(r), program_(p) {}

    std::string go(const std::vector<Chord>& open, int waitMs) {
        std::string error;
        if (!tree_.open(error)) return error;
        if (std::string e = findWindow(waitMs); !e.empty()) return e;
        const HWND first = window_;
        for (const Chord& c : open) {
            if (!program_.owns(GetForegroundWindow())) return "the program lost the front before the opening keys were sent";
            std::vector<WORD> v;
            for (const std::string& k : c.keys) v.push_back(code(k));
            screen::press(v);
            Sleep(700);
        }
        if (!open.empty()) {
            Sleep(500);
            window_ = GetForegroundWindow();
            if (!program_.owns(window_)) return "another program came to the front after the opening keys";
            r_.sameWindow = window_ == first;
        }
        if (screen::elevatedAbove(window_)) return "the program runs with higher rights, Windows does not pass our keys to it";
        std::string trouble = readTree();
        if (!IsWindow(window_)) {
            // A greeting or a loading window makes room for the real one. Look for that, once.
            if (!open.empty()) return gone;
            if (std::string e = findWindow(1000); !e.empty()) return std::string(gone) + ", and after that " + e;
            trouble = readTree();
            if (!IsWindow(window_)) return gone;
        }
        if (!trouble.empty()) return trouble;

        bool again = false;
        const ULONGLONG end = GetTickCount64() + 90000;
        // A window that changes by itself tells us nothing when it changes after a key.
        screen::Shot before = screen::shoot(window_);
        Sleep(700);
        const int moving = screen::differences(before, screen::shoot(window_));
        const bool quiet = moving >= 0 && moving < enough;
        fillPicture(before);
        r_.start = look(Key::None);
        if (r_.sameWindow && r_.start.menu) return "";       // the keys opened a menu and picked nothing
        for (;;) {
            Key k = follow(r_).next;
            screen::alive();
            if (k == Key::None) return "";
            if (GetTickCount64() > end) { r_.cut = "the walk took longer than 90 seconds"; return ""; }
            // The only place where a walk key is sent, right after making sure who gets it.
            if (GetForegroundWindow() != window_) { Step s; s.key = k; s.away = true; r_.steps.push_back(s); continue; }
            auto length = tree_.focusedTextLength();
            if (quiet) before = screen::shoot(window_);
            const ULONGLONG sent = GetTickCount64();
            int from = r_.steps.empty() ? r_.start.uia : r_.steps.back().uia;
            screen::press(codes(k));
            Step s = settle(k);
            s.ms = int(GetTickCount64() - sent);
            if (!s.away && s.uia == from && length) if (auto after = tree_.focusedTextLength()) s.typed = *after - *length;
            if (!s.away && s.uia == from && quiet) if (int d = screen::differences(before, screen::shoot(window_)); d >= 0) s.drawn = d >= enough;
            r_.steps.push_back(s);
            // Some pages are filled in only when they are used. Read again and start over, once.
            if (!again && r_.elements.back().late) {
                again = true;
                r_.steps.clear();
                if (std::string e = readTree(); !e.empty()) return e;
                fillPicture(screen::shoot(window_));
                r_.start = look(Key::None);
            }
        }
    }

private:
    static constexpr const char* gone = "the window closed before its controls were read";
    static constexpr int enough = 40;            // pixels, more than a blinking text cursor

    void fillPicture(const screen::Shot& s) {
        r_.shot = {s.x, s.y, s.w, s.h, {s.pixels.begin(), s.pixels.end()}};
        for (auto& p : r_.shot.pixels) p &= 0xFFFFFF;
        Picture& p = r_.picture;
        constexpr int c = Picture::cell;
        p = {s.x, s.y, s.w / c, s.h / c, {}};
        for (int row = 0; row < p.rows; row++) for (int col = 0; col < p.cols; col++) {
            int low[3] = {255, 255, 255}, high[3] = {0, 0, 0};
            for (int y = 0; y < c; y++) for (int x = 0; x < c; x++) {
                DWORD v = s.pixels[size_t(row * c + y) * size_t(s.w) + size_t(col * c + x)];
                for (int k = 0; k < 3; k++) { int b = int(v >> (8 * k) & 255); low[k] = std::min(low[k], b); high[k] = std::max(high[k], b); }
            }
            p.busy.push_back(high[0] - low[0] > 24 || high[1] - low[1] > 24 || high[2] - low[2] > 24);
        }
    }

    std::string findWindow(int waitMs) {
        ULONGLONG until = GetTickCount64() + ULONGLONG(waitMs);
        // Splash screens come and go, so the whole time is used.
        while (GetTickCount64() < until) { screen::alive(); Sleep(100); }
        for (int i = 0; i < 50 && !(window_ = program_.mainWindow()); i++) Sleep(200);
        if (!window_) return "the program did not show a window";
        HWND front = GetForegroundWindow();
        if (program_.owns(front)) { window_ = front; return ""; }
        if (!screen::bringToFront(window_)) return "the window did not come to the front";
        return "";
    }

    std::string readTree() {
        std::vector<screen::Node> first;
        const char* slow = "reading the list of controls took longer than 15 seconds";
        if (!tree_.read(window_, first) && !first.empty()) return slow;
        // Chromium builds its tree only after somebody asked for it.
        Sleep(2500);
        bool whole = tree_.read(window_, nodes_);
        if (nodes_.empty()) return "the window could not be read";
        if (!whole) return slow;
        wchar_t text[512] = L"";
        GetWindowTextW(window_, text, 512);
        r_.title = toUtf8(text);
        GetClassNameW(window_, text, 512);
        r_.className = toUtf8(text);
        RECT w;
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
        // Only toolkits that use Win32 dialogs look at the style.
        if (e.framework == "Win32" || e.framework == "WinForm") e.tabStop = n.tabStop;
        return e;
    }

    static Rect box(const RECT& r) { return {int(r.left), int(r.top), int(r.right - r.left), int(r.bottom - r.top)}; }

    Step look(Key k) {
        Step s;
        s.key = k;
        size_t known = nodes_.size();
        int f = tree_.focused(nodes_);
        if (nodes_.size() > known) { r_.elements.push_back(element(nodes_.back())); r_.elements.back().late = true; }
        s.uia = f >= 0 ? f : -1;
        s.strange = f == -2;
        GUITHREADINFO g{};
        g.cbSize = sizeof g;
        if (GetGUIThreadInfo(GetWindowThreadProcessId(window_, nullptr), &g)) {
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
    screen::Tree tree_;
    std::vector<screen::Node> nodes_;
    HWND window_ = nullptr;
};

}

Recording recordProgram(const std::vector<std::string>& command, const std::vector<Chord>& open, int waitMs) {
    // The work runs in a thread of its own, so a program that hangs cannot take us along.
    struct Work { Recording r; screen::Program program; };
    auto work = std::make_shared<Work>();
    Recording& r = work->r;
    std::wstring line;
    for (const std::string& a : command) line += (line.empty() ? L"" : L" ") + quoted(toWide(a));
    size_t slash = command[0].find_last_of("/\\");
    r.program = slash == std::string::npos ? command[0] : command[0].substr(slash + 1);
    const std::string name = r.program;
    if (!work->program.start(line, r.problem)) return r;
    screen::alive();
    std::promise<void> done;
    auto finished = done.get_future();
    std::thread([work, open, waitMs](std::promise<void> end) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try {
            Walker w(work->r, work->program);
            work->r.problem = w.go(open, waitMs);
            end.set_value();
        } catch (...) { end.set_exception(std::current_exception()); }
        CoUninitialize();
    }, std::move(done)).detach();
    while (finished.wait_for(std::chrono::milliseconds(200)) != std::future_status::ready) {
        if (screen::quietFor() < 20000) continue;
        work->program.stop();
        Recording hung;
        hung.program = name;
        hung.problem = "the program stopped answering Windows for 20 seconds";
        return hung;
    }
    finished.get();
    return r;
}

}
