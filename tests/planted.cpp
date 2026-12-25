// SPDX-License-Identifier: GPL-3.0-or-later
// A real window with known faults. "planted trap" adds a box that swallows Tab,
// "planted editor" a box that types it, "planted good" leaves the faults out.
// "planted page" adds an option page that was made as its own window and moved in later.
// UI Automation leaves such a page out of its list (seen on Windows Server 2025).
// "planted hang" stops answering after a second.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <cwchar>

static WNDPROC edit;
static LRESULT CALLBACK swallow(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    if (m == WM_CHAR && w == VK_TAB) return 0;
    return CallWindowProcW(edit, h, m, w, l);
}
static LRESULT CALLBACK typing(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    return CallWindowProcW(edit, h, m, w, l);
}
static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) Sleep(INFINITE);
    if (m == WM_DESTROY && !(GetWindowLongPtrW(h, GWL_STYLE) & WS_CHILD)) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR args, int) {
    WNDCLASSW c{};
    c.lpfnWndProc = window;
    c.hInstance = app;
    c.lpszClassName = L"rsPlanted";
    c.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&c);
    HWND top = CreateWindowW(L"rsPlanted", L"Planted faults", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 520, 420, nullptr, nullptr, app, nullptr);
    auto add = [&](const wchar_t* kind, const wchar_t* text, DWORD style, int x, int y, int w = 140, int h = 26) {
        return CreateWindowW(kind, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, top, nullptr, app, nullptr);
    };
    bool good = wcsstr(args, L"good");
    HWND first = add(L"BUTTON", L"Reachable", WS_TABSTOP, 10, 10);
    add(L"BUTTON", L"&Printed key", 0, 10, 80);
    add(L"BUTTON", L"Switched off", WS_TABSTOP | WS_DISABLED, 10, 115);
    add(L"BUTTON", L"Red", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, 200, 10);
    add(L"BUTTON", L"Green", BS_AUTORADIOBUTTON, 200, 40);
    add(L"BUTTON", L"Tick", WS_TABSTOP | WS_GROUP | BS_AUTOCHECKBOX, 200, 110);
    if (!good && !wcsstr(args, L"page")) {
        add(L"BUTTON", L"Forgotten", 0, 10, 45);
        add(L"BUTTON", L"Forgotten tick", BS_AUTOCHECKBOX, 200, 140);
        add(L"BUTTON", L"", WS_TABSTOP, 10, 185);
    }
    bool trap = wcsstr(args, L"trap"), editor = wcsstr(args, L"editor");
    if (trap || editor) {
        add(L"STATIC", L"Notes:", 0, 10, 220);
        HWND box = add(L"EDIT", L"text", WS_TABSTOP | WS_BORDER | ES_MULTILINE, 10, 246, 300, 50);
        edit = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(box, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(trap ? swallow : typing)));
    }
    if (wcsstr(args, L"page")) {
        HWND host = add(L"rsPlanted", L"", 0, 350, 10, 150, 200);
        SetWindowLongPtrW(host, GWL_EXSTYLE, WS_EX_CONTROLPARENT);
        HWND page = CreateWindowExW(WS_EX_CONTROLPARENT, L"rsPlanted", L"General", WS_POPUP | WS_CAPTION, 0, 0, 150, 200, top, nullptr, app, nullptr);
        CreateWindowW(L"BUTTON", L"Page tick", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 5, 5, 130, 26, page, nullptr, app, nullptr);
        CreateWindowW(L"BUTTON", L"Forgotten on page", WS_CHILD | WS_VISIBLE, 5, 40, 130, 26, page, nullptr, app, nullptr);
        SetWindowLongPtrW(page, GWL_STYLE, WS_CHILD);
        SetParent(page, host);
        SetWindowPos(page, HWND_TOP, 0, 0, 150, 200, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    add(L"BUTTON", L"Last", WS_TABSTOP, 10, 310);
    SetFocus(first);
    if (wcsstr(args, L"hang")) SetTimer(top, 1, 1000, nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(top, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
