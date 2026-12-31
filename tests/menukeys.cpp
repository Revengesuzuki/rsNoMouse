// SPDX-License-Identifier: GPL-3.0-or-later
// Prints the keys that open the settings and up to two more dialogs of a program, one per line.
//   menukeys wait program.exe [arguments]
// It opens every menu with its access key and reads it. Nothing in a menu is chosen here.
#ifndef UNICODE
#define UNICODE
#endif
#include "../win/screen.h"

#include <cstdio>
#include <cwctype>
#include <regex>

using screen::Node;

static wchar_t letter(const std::wstring& accessKey) {
    for (auto c = accessKey.rbegin(); c != accessKey.rend(); ++c) {
        if (*c >= 128) return 0; // --open does not send it, and what stands in front of it is "Alt"
        if (std::iswalnum(*c)) return wchar_t(std::towlower(*c));
    }
    return 0;
}
static std::string ascii(const std::wstring& s) {
    std::string out;
    for (wchar_t c : s) out += c >= 32 && c < 127 ? char(c) : '?';
    return out;
}

struct Popups { screen::Program* program; HWND main; std::vector<HWND> list; };

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    std::wstring line;
    for (int i = 2; i < argc; i++) line += (i > 2 ? L" \"" : L"\"") + std::wstring(argv[i]) + L"\"";
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    screen::Program program;
    screen::Tree tree;
    std::string error;
    std::wstring elsewhere;
    if (!program.start(screen::findProgram(argv[2], elsewhere), line, error) || !tree.open(error)) { std::printf("# %s\n", error.c_str()); return 1; }
    Sleep(DWORD(_wtoi(argv[1])));
    HWND main = program.mainWindow();
    if (!main || !screen::bringToFront(main)) { std::puts("# no window in front"); return 1; }
    std::vector<Node> nodes;
    tree.read(main, nodes);
    Sleep(1000);
    if (!tree.read(main, nodes)) { std::puts("# tree not read"); return 1; }

    struct Entry { std::string keys, name; int kind; };
    std::vector<Entry> found;
    const std::wregex settings(L"option|preference|setting|config", std::regex::icase), search(L"find|search|replace|filter|go ?to", std::regex::icase),
        common(L"open|save|import|export|print|page setup|folder|director|file|font|color|colour|exit|quit|browse|update|about|donat|web|online|help|load", std::regex::icase);
    int menus = 0;
    for (const Node& n : nodes) {
        if (n.type != UIA_MenuItemControlTypeId || n.parent < 0 || (nodes[size_t(n.parent)].type != UIA_MenuBarControlTypeId && nodes[size_t(n.parent)].type != UIA_MenuControlTypeId) || n.name == L"System") continue;
        wchar_t top = letter(n.accessKey);
        if (!top) continue;
        menus++;
        if (!screen::bringToFront(main)) break;
        screen::press({VK_MENU, WORD(std::towupper(top))});
        Sleep(400);
        Popups p{&program, main, {}};
        EnumWindows([](HWND w, LPARAM l) -> BOOL {
            auto& q = *reinterpret_cast<Popups*>(l);
            if (w != q.main && IsWindowVisible(w) && q.program->owns(w)) q.list.push_back(w);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&p));
        screen::Tree other;
        other.open(error);
        for (HWND w : p.list) {
            std::vector<Node> items;
            other.read(w, items);
            std::map<wchar_t, int> uses;
            for (const Node& i : items) if (i.type == UIA_MenuItemControlTypeId) uses[letter(i.accessKey)]++;
            for (const Node& i : items) {
                if (i.type != UIA_MenuItemControlTypeId || !i.enabled) continue;
                bool dots = i.name.find(L"...") != std::wstring::npos || i.name.find(L'\u2026') != std::wstring::npos;
                int kind = std::regex_search(i.name, settings) ? 0 : !dots || std::regex_search(i.name, common) ? -1 : std::regex_search(i.name, search) ? 1 : 2;
                wchar_t key = letter(i.accessKey);
                if (kind < 0 || !key || uses[key] != 1) continue;
                found.push_back({std::string("alt+") + char(top) + " " + char(key), ascii(i.name), kind});
            }
        }
        screen::press({VK_MENU});            // closes the menu again
        Sleep(200);
    }
    std::printf("# %d menus\n", menus);
    for (int kind = 0; kind < 3; kind++)
        for (const Entry& e : found) if (e.kind == kind) { std::printf("%s\t%s\n", e.keys.c_str(), e.name.c_str()); break; }
    CoUninitialize();
    std::fflush(stdout);
    return 0;
}
