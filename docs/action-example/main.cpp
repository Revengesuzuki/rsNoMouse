// A window with two buttons. With the argument "faults" there is a third one that Tab leaves out,
// and with "plain" a third one that gets the focus and does not show it.
#include <windows.h>

#include <cwchar>

static LRESULT CALLBACK answer(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_DRAWITEM) {
        // Looks the same whether it has the focus or not. itemState & ODS_FOCUS would say it, and DrawFocusRect would show it.
        const DRAWITEMSTRUCT& i = *reinterpret_cast<const DRAWITEMSTRUCT*>(b);
        RECT r = i.rcItem;
        FillRect(i.hDC, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
        SetBkMode(i.hDC, TRANSPARENT);
        SetTextColor(i.hDC, GetSysColor(COLOR_HIGHLIGHTTEXT));
        DrawTextW(i.hDC, L"Export", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, a, b);
}

int WINAPI wWinMain(HINSTANCE self, HINSTANCE, PWSTR arguments, int show) {
    WNDCLASSW c{};
    c.lpfnWndProc = answer;
    c.hInstance = self;
    c.lpszClassName = L"Example";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&c);
    HWND w = CreateWindowExW(0, c.lpszClassName, L"Example", WS_OVERLAPPEDWINDOW, 100, 100, 420, 160, nullptr, nullptr, self, nullptr);
    if (!w) return 1;
    auto button = [&](const wchar_t* text, int x, DWORD stop) {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | stop, x, 40, 100, 30, w, nullptr, self, nullptr);
    };
    HWND first = button(L"Open", 20, WS_TABSTOP | WS_GROUP);
    button(L"Close", 140, WS_TABSTOP);
    // In a group of its own, and so are the two before it. Otherwise the arrow keys would lead there, and that is no fault.
    if (std::wcsstr(arguments, L"faults")) button(L"Forgotten", 260, WS_GROUP);
    if (std::wcsstr(arguments, L"plain")) button(L"Export", 260, WS_TABSTOP | WS_GROUP | BS_OWNERDRAW);
    ShowWindow(w, show);
    SetFocus(first);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(w, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
