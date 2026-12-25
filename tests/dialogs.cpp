// SPDX-License-Identifier: GPL-3.0-or-later
// Shows a dialog template (RT_DIALOG) without the program it belongs to. Only for the field run.
//   dialogs file number           shows it until somebody closes it
//   dialogs file number out.txt   also tries the arrow keys from every Tab stop, writes down where they lead, ends
// The file has one template per line, in base64. What a program changes at run time is not in it.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <commctrl.h>

#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

static const wchar_t* output = nullptr;

static std::vector<BYTE> decode(const std::string& s) {
    std::vector<BYTE> out;
    unsigned bits = 0;
    int have = 0;
    for (char c : s) {
        int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (v < 0) continue;
        bits = bits << 6 | unsigned(v);
        if ((have += 6) >= 8) out.push_back(BYTE(bits >> (have -= 8)));
    }
    return out;
}

static LONG_PTR styleOf(HWND w) { return GetWindowLongPtrW(w, GWL_STYLE); }

// Programs check one button of each group when they fill the dialog, and Windows gives that one the Tab stop.
static void checkRadios(HWND dialog) {
    HWND first = nullptr;
    bool any = false;
    auto done = [&] { if (first && !any) SendMessageW(first, BM_SETCHECK, BST_CHECKED, 0); first = nullptr; any = false; };
    for (HWND w = GetWindow(dialog, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) {
        if (styleOf(w) & WS_GROUP) done();
        if (!(SendMessageW(w, WM_GETDLGCODE, 0, 0) & DLGC_RADIOBUTTON) || !(styleOf(w) & WS_VISIBLE)) continue;
        if (!first) first = w;
        any |= SendMessageW(w, BM_GETCHECK, 0, 0) == BST_CHECKED;
    }
    done();
}

static void tryArrows(HWND dialog) {
    std::map<HWND, int> reached;                 // 1 with Tab, 2 with an arrow key
    std::vector<HWND> stops;
    for (HWND w = GetNextDlgTabItem(dialog, nullptr, FALSE); w && !reached.count(w); w = GetNextDlgTabItem(dialog, w, FALSE)) { reached[w] = 1; stops.push_back(w); }
    for (HWND stop : stops) for (WPARAM key : {VK_DOWN, VK_UP}) {
        SetFocus(stop);
        for (int i = 0; i < 200; i++) {
            HWND before = GetFocus();
            MSG m{before, WM_KEYDOWN, key, 1, 0, {}};
            if (!before || !IsDialogMessageW(dialog, &m)) break;
            HWND now = GetFocus();
            if (now == before || now == stop) break;
            // The focus goes to the box inside a combo box.
            while (now && GetParent(now) != dialog) now = GetParent(now);
            if (!now) break;
            reached.emplace(now, 2);
        }
    }
    std::ofstream f(output);
    for (HWND w = GetWindow(dialog, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) f << GetDlgCtrlID(w) << ' ' << std::hex << DWORD(styleOf(w)) << std::dec << ' ' << reached[w] << '\n';
}

static INT_PTR CALLBACK answer(HWND h, UINT m, WPARAM w, LPARAM) {
    if (m == WM_INITDIALOG) {
        if (!GetWindowTextLengthW(h)) SetWindowTextW(h, L"Dialog");
        checkRadios(h);
        if (output) PostMessageW(h, WM_APP, 0, 0);
        return TRUE;
    }
    if (m == WM_APP) { tryArrows(h); EndDialog(h, 0); return TRUE; }
    if (m == WM_CLOSE) { EndDialog(h, 0); return TRUE; }
    (void)w;
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    if (__argc < 3) return 2;
    if (__argc > 3) output = __wargv[3];
    std::ifstream file(__wargv[1]);
    std::string line;
    for (int i = _wtoi(__wargv[2]); i > 0; i--) if (!std::getline(file, line)) return 2;
    std::vector<BYTE> bytes = decode(line);
    if (bytes.size() < 30) return 2;
    bytes.resize(bytes.size() + 8);
    // A page of a larger window becomes a window of its own.
    DWORD* words = reinterpret_cast<DWORD*>(bytes.data());
    const bool longer = words[0] == 0xFFFF0001;
    DWORD& style = words[longer ? 3 : 0];
    style &= ~DWORD(WS_CHILD | WS_DISABLED | WS_MINIMIZE | DS_CONTROL);
    style |= WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | DS_CENTER | DS_NOFAILCREATE;
    words[longer ? 2 : 1] = 0;
    INITCOMMONCONTROLSEX all{sizeof all, 0xFFFF};
    InitCommonControlsEx(&all);
    LoadLibraryW(L"riched20.dll");
    LoadLibraryW(L"msftedit.dll");
    return DialogBoxIndirectParamW(app, reinterpret_cast<DLGTEMPLATE*>(bytes.data()), nullptr, answer, 0) == -1 ? 3 : 0;
}
