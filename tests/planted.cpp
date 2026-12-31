// SPDX-License-Identifier: GPL-3.0-or-later
// A real window with known faults. "planted trap" adds a box that swallows Tab,
// "planted editor" a box that types it, "planted good" leaves the faults out.
// "planted page" adds an option page that was made as its own window and moved in later.
// UI Automation leaves such a page out of its list (seen on Windows Server 2025).
// "planted canvas" has an area that draws three boxes and moves between them with Tab,
// "planted painting" a large drawn area that never takes the focus.
// "planted held" has a box that handles Tab itself, but only while the key is down.
// "planted hang" stops answering after a second.
// "planted greeting" shows a small window first and closes it while its list is being read.
// "planted menu" has a menu that Alt+F opens.
// "planted commands" has buttons and toolbars without a Tab stop, some of them with a menu entry for the same command.
// "planted welcome" shows a dialog in front of the window until its button is pressed.
// "planted loading" stays empty for seven seconds.
// "planted visitor" gets another window in front of it after the second Tab, for a second.
// "planted asleep" ignores Tab until it has been left and entered again.
// "planted described" has a button without a Tab stop and one without a name, and both have a description as Qt makes them from tooltips.
// "planted locked" shows a dialog after the second Tab and does not take anything else until it is answered.
// "planted proxy" names itself when it is asked for the focus, as a Qt window with a focus proxy does. Its three buttons are drawn.
// "planted keeper" has an editor that types Tab until Ctrl+M is pressed.
// "planted minimizer" has one where Ctrl+M minimizes the window and brings up another one. If that gets an X, the title changes.
// "planted letters" has a menu with letters other than A to Z. Two of its entries have the same one, a capital and a small one.
// "planted clock" is "planted canvas" with the taskbar of a second screen over its lower edge, and that never stands still.
// "planted closing" closes its window after the second Tab.
// "planted palette" has a small window that belongs to it and one that does not. If somebody asks the second one for its keys, the title changes.
// "planted opener" has a second window that Ctrl+E opens, with a button that Tab leaves out.
// "planted couple" has two controls. The walk starts on the first, and the second never lets go.
// "planted signs" has controls of Windows that show the focus, and some that draw themselves. "Nothing", "Nothing too", "Nothing again" and "Close by" do not show it.
// "planted styled" is the same with the controls that Windows has had since XP.
// "planted blind" has three buttons, and none of them shows it.
// "planted orderly" has boxes row by row, boxes column by column, a block of buttons and a group. Tab goes through them as people read.
// "planted late" is the same with three controls that were added at the end: a box in a column, a button in a row, and a tick in the group.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <initguid.h>
#include <commctrl.h>
#include <oleacc.h>
#include <uiautomation.h>
#include <cwchar>
#include <initializer_list>

static WNDPROC edit;
static LRESULT CALLBACK swallow(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    if (m == WM_CHAR && w == VK_TAB) return 0;
    return CallWindowProcW(edit, h, m, w, l);
}
static LRESULT CALLBACK held(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    if (m == WM_CHAR && w == VK_TAB) return 0;
    if (m == WM_KEYDOWN && w == VK_TAB) {
        Sleep(20);
        if (GetAsyncKeyState(VK_TAB) & 0x8000) SetFocus(GetNextDlgTabItem(GetParent(h), h, GetKeyState(VK_SHIFT) < 0));
        return 0;
    }
    return CallWindowProcW(edit, h, m, w, l);
}
static LRESULT CALLBACK typing(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    return CallWindowProcW(edit, h, m, w, l);
}
static bool freed = false, minimizer = false;
static HWND mainWindow, firstControl;
static LRESULT CALLBACK keeper(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return freed ? DLGC_WANTARROWS | DLGC_WANTCHARS : DLGC_WANTALLKEYS;
    if (m == WM_KEYDOWN && w == 'M' && GetKeyState(VK_CONTROL) < 0) {
        if (!minimizer) { freed = !freed; return 0; }
        CloseWindow(mainWindow);
        SetForegroundWindow(CreateWindowW(L"rsNotice", L"Behind", WS_POPUP | WS_CAPTION | WS_VISIBLE, 160, 160, 260, 140, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr));
        return 0;
    }
    if (m == WM_CHAR && w == VK_RETURN) return 0;
    return CallWindowProcW(edit, h, m, w, l);
}
static bool locked = false;
static HWND stranger;
static LRESULT CALLBACK notice(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE && h == stranger) SetWindowTextW(mainWindow, L"A stranger was asked");
    if (m == WM_KEYDOWN && w == 'X') SetWindowTextW(mainWindow, L"A key went astray");
    if (m == WM_COMMAND || m == WM_TIMER) {
        EnableWindow(mainWindow, TRUE);
        DestroyWindow(h);
        SetFocus(firstControl);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK ticking(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { InvalidateRect(h, nullptr, FALSE); return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC d = BeginPaint(h, &p);
        RECT r;
        GetClientRect(h, &r);
        const int shade = int(GetTickCount64() / 100 % 32) * 56 % 256;
        SetBkColor(d, RGB(shade, shade, shade));
        ExtTextOutW(d, 0, 0, ETO_OPAQUE, &r, nullptr, 0, nullptr);
        EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static int tabs = 0;
static bool asleep = false;
static int lit = 0;
static LRESULT CALLBACK canvas(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    if (m == WM_KEYDOWN && w == VK_TAB) { lit = (lit + 1) % 3; InvalidateRect(h, nullptr, TRUE); return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC d = BeginPaint(h, &p);
        for (int i = 0; i < 24; i++) {
            RECT r{10 + i % 4 * 70, 10 + i / 4 * 40, 70 + i % 4 * 70, 40 + i / 4 * 40};
            FillRect(d, &r, static_cast<HBRUSH>(GetStockObject(i == lit ? BLACK_BRUSH : WHITE_BRUSH)));
            DrawTextW(d, L"drawn", -1, &r, DT_CENTER);
        }
        EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
// Just enough of UI Automation for a window with three buttons in it. Part 0 is the window.
static bool proxied = false;
// Looked up by name, because MinGW has no library for them.
template <class F> static F core(const char* name) { return reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryW(L"uiautomationcore.dll"), name))); }
static RECT place(int part) { return {20, part * 90 - 60, 420, part * 90}; }
class Drawn : public IRawElementProviderSimple, public IRawElementProviderFragment, public IRawElementProviderFragmentRoot {
public:
    Drawn(HWND window, int part) : window_(window), part_(part) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (id == __uuidof(IUnknown) || id == __uuidof(IRawElementProviderSimple)) *out = static_cast<IRawElementProviderSimple*>(this);
        else if (id == __uuidof(IRawElementProviderFragment)) *out = static_cast<IRawElementProviderFragment*>(this);
        else if (id == __uuidof(IRawElementProviderFragmentRoot) && part_ == 0) *out = static_cast<IRawElementProviderFragmentRoot*>(this);
        else { *out = nullptr; return E_NOINTERFACE; }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ULONG(InterlockedIncrement(&count_)); }
    ULONG STDMETHODCALLTYPE Release() override { const LONG n = InterlockedDecrement(&count_); if (!n) delete this; return ULONG(n); }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override { *out = ProviderOptions_ServerSideProvider; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown** out) override { *out = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT* out) override {
        VariantInit(out);
        auto yes = [&](bool v) { out->vt = VT_BOOL; out->boolVal = v ? VARIANT_TRUE : VARIANT_FALSE; };
        if (id == UIA_HasKeyboardFocusPropertyId) yes(part_ == 0 ? GetForegroundWindow() == window_ : lit + 1 == part_);
        else if (id == UIA_IsKeyboardFocusablePropertyId || id == UIA_IsEnabledPropertyId) yes(true);
        else if (part_ && id == UIA_ControlTypePropertyId) { out->vt = VT_I4; out->lVal = UIA_ButtonControlTypeId; }
        else if (part_ && id == UIA_NamePropertyId) { out->vt = VT_BSTR; out->bstrVal = SysAllocString(part_ == 1 ? L"One" : part_ == 2 ? L"Two" : L"Three"); }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override { *out = nullptr; return part_ ? S_OK : core<decltype(&UiaHostProviderFromHwnd)>("UiaHostProviderFromHwnd")(window_, out); }

    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection way, IRawElementProviderFragment** out) override {
        int to = -1;
        if (part_ == 0) to = way == NavigateDirection_FirstChild ? 1 : way == NavigateDirection_LastChild ? 3 : -1;
        else if (way == NavigateDirection_Parent) to = 0;
        else if (way == NavigateDirection_NextSibling && part_ < 3) to = part_ + 1;
        else if (way == NavigateDirection_PreviousSibling && part_ > 1) to = part_ - 1;
        *out = to < 0 ? nullptr : new Drawn(window_, to);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** out) override {
        *out = nullptr;
        if (!part_) return S_OK;
        const int id[] = {UiaAppendRuntimeId, part_};
        *out = SafeArrayCreateVector(VT_I4, 0, 2);
        for (LONG i = 0; i < 2; i++) SafeArrayPutElement(*out, &i, const_cast<int*>(&id[i]));
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* out) override {
        RECT r = place(part_);
        if (!part_) GetClientRect(window_, &r);
        POINT at{r.left, r.top};
        ClientToScreen(window_, &at);
        *out = {double(at.x), double(at.y), double(r.right - r.left), double(r.bottom - r.top)};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out) override { *out = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFocus() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out) override { *out = new Drawn(window_, 0); return S_OK; }

    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double, double, IRawElementProviderFragment** out) override { *out = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** out) override { *out = new Drawn(window_, 0); return S_OK; }
private:
    virtual ~Drawn() = default;
    HWND window_;
    int part_;
    LONG count_ = 1;
};
static bool drawnWindow(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT& answer) {
    answer = 0;
    if (m == WM_GETOBJECT && static_cast<LONG>(l) == static_cast<LONG>(UiaRootObjectId)) {
        Drawn* root = new Drawn(h, 0);
        answer = core<decltype(&UiaReturnRawElementProvider)>("UiaReturnRawElementProvider")(h, w, l, root);
        root->Release();
        return true;
    }
    if (m == WM_KEYDOWN && w == VK_TAB) { lit = (lit + (GetKeyState(VK_SHIFT) < 0 ? 2 : 1)) % 3; InvalidateRect(h, nullptr, TRUE); return true; }
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC d = BeginPaint(h, &p);
        for (int i = 1; i <= 3; i++) {
            RECT r = place(i);
            FillRect(d, &r, static_cast<HBRUSH>(GetStockObject(i == lit + 1 ? BLACK_BRUSH : WHITE_BRUSH)));
            DrawTextW(d, L"a button that is only drawn", -1, &r, DT_CENTER);
        }
        EndPaint(h, &p);
        return true;
    }
    return false;
}
// Buttons that draw themselves. The first letter says how they show the focus.
static WNDPROC button;
static bool late = false;
static LRESULT CALLBACK sign(HWND h, UINT m, WPARAM w, LPARAM l) {
    const wchar_t kind = wchar_t(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_SETFOCUS && kind == L'S') SetTimer(h, 9, 500, nullptr);
    if (m == WM_TIMER && w == 9) { KillTimer(h, 9); late = GetFocus() == h; InvalidateRect(h, nullptr, FALSE); return 0; }
    if (m == WM_KILLFOCUS && kind == L'S') { late = false; InvalidateRect(h, nullptr, FALSE); }
    if ((m == WM_SETFOCUS || m == WM_KILLFOCUS) && kind == L'O') {
        RECT r;
        GetWindowRect(h, &r);
        MapWindowPoints(nullptr, GetParent(h), reinterpret_cast<POINT*>(&r), 2);
        InflateRect(&r, 3, 3);
        if (m == WM_KILLFOCUS) InvalidateRect(GetParent(h), &r, TRUE);
        else { HDC d = GetDC(GetParent(h)); FrameRect(d, &r, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))); ReleaseDC(GetParent(h), d); }
    }
    return CallWindowProcW(button, h, m, w, l);
}
static void drawButton(const DRAWITEMSTRUCT& i) {
    const wchar_t kind = wchar_t(GetWindowLongPtrW(i.hwndItem, GWLP_USERDATA));
    const bool on = (i.itemState & ODS_FOCUS) != 0;
    RECT r = i.rcItem;
    HBRUSH back = CreateSolidBrush(kind == L'C' && on ? RGB(0, 90, 200) : kind == L'W' && on ? RGB(200, 210, 221) : RGB(200, 210, 220));
    FillRect(i.hDC, &r, back);
    DeleteObject(back);
    wchar_t text[40];
    GetWindowTextW(i.hwndItem, text, 40);
    SetBkMode(i.hDC, TRANSPARENT);
    DrawTextW(i.hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    InflateRect(&r, -3, -3);
    if ((kind == L'F' && on) || (kind == L'S' && late)) DrawFocusRect(i.hDC, &r);
}
static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (LRESULT answer; proxied && drawnWindow(h, m, w, l, answer)) return answer;
    if (m == WM_DRAWITEM) { drawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(l)); return TRUE; }
    if (m == WM_TIMER) Sleep(INFINITE);
    if (m == WM_ACTIVATE && asleep && tabs > 0 && LOWORD(w) != WA_INACTIVE) { asleep = false; SetFocus(firstControl); return 0; }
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
    c.lpfnWndProc = notice;
    c.lpszClassName = L"rsNotice";
    RegisterClassW(&c);
    c.lpfnWndProc = canvas;
    c.lpszClassName = L"rsCanvas";
    RegisterClassW(&c);
    if (wcsstr(args, L"greeting")) {
        HWND hello = CreateWindowW(L"STATIC", L"Loading", WS_POPUP | WS_VISIBLE | WS_CAPTION, 200, 200, 300, 120, nullptr, nullptr, app, nullptr);
        MSG m;
        for (ULONGLONG end = GetTickCount64() + 3000; GetTickCount64() < end; Sleep(10)) while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        DestroyWindow(hello);
    }
    proxied = wcsstr(args, L"proxy");
    HWND top = CreateWindowW(L"rsPlanted", L"Planted faults", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 520, 420, nullptr, nullptr, app, nullptr);
    if (wcsstr(args, L"loading")) {
        MSG m;
        for (ULONGLONG end = GetTickCount64() + 7000; GetTickCount64() < end; Sleep(10)) while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    if (proxied) {
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
        return 0;
    }
    auto add = [&](const wchar_t* kind, const wchar_t* text, DWORD style, int x, int y, int w = 140, int h = 26) {
        return CreateWindowW(kind, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, top, nullptr, app, nullptr);
    };
    const bool styled = wcsstr(args, L"styled"), signs = styled || wcsstr(args, L"signs");
    if (signs || wcsstr(args, L"blind")) {
        SetWindowPos(top, nullptr, 40, 20, 800, 640, SWP_NOZORDER);
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        auto own = [&](const wchar_t* text, wchar_t kind, int x, int y) {
            HWND b = add(L"BUTTON", text, WS_TABSTOP | WS_GROUP | BS_OWNERDRAW, x, y, 150, 30);
            SetWindowLongPtrW(b, GWLP_USERDATA, kind);
            button = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(b, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(sign)));
            return b;
        };
        HWND start = nullptr;
        if (!signs) {
            start = own(L"One", L'N', 20, 20);
            own(L"Two", L'N', 20, 80);
            own(L"Three", L'N', 20, 140);
        } else {
            INITCOMMONCONTROLSEX all{sizeof all, ICC_WIN95_CLASSES | ICC_DATE_CLASSES | ICC_LINK_CLASS | ICC_STANDARD_CLASSES};
            if (styled) {
                // The controls as nearly every program has them today. Windows' own shell carries the text that asks for them.
                wchar_t shell[MAX_PATH];
                GetSystemDirectoryW(shell, MAX_PATH - 20);
                wcscat(shell, L"\\shell32.dll");
                ACTCTXW a{};
                a.cbSize = sizeof a;
                a.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID;
                a.lpSource = shell;
                a.lpResourceName = MAKEINTRESOURCEW(124);
                ULONG_PTR cookie = 0;
                const HANDLE context = CreateActCtxW(&a);
                if (context == INVALID_HANDLE_VALUE || !ActivateActCtx(context, &cookie)) return 1;
                const HMODULE library = LoadLibraryW(L"comctl32.dll");
                reinterpret_cast<decltype(&InitCommonControlsEx)>(reinterpret_cast<void*>(GetProcAddress(library, "InitCommonControlsEx")))(&all);
            } else InitCommonControlsEx(&all);
            start = add(L"BUTTON", L"Push", WS_TABSTOP | WS_GROUP, 20, 20);
            add(L"BUTTON", L"Tick", WS_TABSTOP | WS_GROUP | BS_AUTOCHECKBOX, 20, 60);
            add(L"BUTTON", L"Radio", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, 20, 100);
            add(L"BUTTON", L"Flat", WS_TABSTOP | WS_GROUP | BS_FLAT, 20, 140);
            add(L"BUTTON", L"Like a button", WS_TABSTOP | WS_GROUP | BS_AUTOCHECKBOX | BS_PUSHLIKE, 20, 180);
            if (styled) add(L"BUTTON", L"Command", WS_TABSTOP | WS_GROUP | 0x0EL, 20, 220, 200, 50);
            if (styled) add(L"BUTTON", L"Split", WS_TABSTOP | WS_GROUP | 0x0CL, 20, 290);
            add(L"EDIT", L"text", WS_TABSTOP | WS_BORDER | WS_GROUP, 20, 340);
            HWND list = add(L"LISTBOX", L"", WS_TABSTOP | WS_BORDER | WS_GROUP, 20, 380, 140, 60);
            HWND combo = add(L"COMBOBOX", L"", WS_TABSTOP | WS_GROUP | CBS_DROPDOWNLIST, 20, 460, 140, 200);
            for (const wchar_t* t : {L"one", L"two"}) { SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t)); SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t)); }
            SendMessageW(combo, CB_SETCURSEL, 0, 0);
            add(WC_LINK, L"<a>Link</a>", WS_TABSTOP | WS_GROUP, 260, 20);
            add(TRACKBAR_CLASSW, L"", WS_TABSTOP | WS_GROUP, 260, 60, 160, 30);
            HWND tab = add(WC_TABCONTROLW, L"", WS_TABSTOP | WS_GROUP, 260, 110, 200, 60);
            HWND rows = add(WC_LISTVIEWW, L"", WS_TABSTOP | WS_GROUP | WS_BORDER | LVS_LIST, 260, 190, 200, 60);
            HWND tree = add(WC_TREEVIEWW, L"", WS_TABSTOP | WS_GROUP | WS_BORDER, 260, 270, 200, 60);
            for (int i = 0; i < 2; i++) {
                wchar_t t[] = L"item 1";
                t[5] = wchar_t(L'1' + i);
                TCITEMW a{}; a.mask = TCIF_TEXT; a.pszText = t; SendMessageW(tab, TCM_INSERTITEMW, WPARAM(i), reinterpret_cast<LPARAM>(&a));
                LVITEMW b{}; b.mask = LVIF_TEXT; b.iItem = i; b.pszText = t; SendMessageW(rows, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&b));
                TVINSERTSTRUCTW v{}; v.hInsertAfter = TVI_LAST; v.item.mask = TVIF_TEXT; v.item.pszText = t; SendMessageW(tree, TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&v));
            }
            add(DATETIMEPICK_CLASSW, L"", WS_TABSTOP | WS_GROUP, 260, 350, 160, 26);
            add(WC_LISTVIEWW, L"", WS_TABSTOP | WS_GROUP | WS_BORDER | LVS_LIST, 260, 400, 200, 40);
            add(L"LISTBOX", L"", WS_TABSTOP | WS_GROUP | WS_BORDER, 260, 460, 200, 40);
            own(L"Frame", L'F', 520, 20);
            own(L"Nothing", L'N', 520, 80);
            own(L"Color", L'C', 520, 140);
            own(L"Nothing too", L'N', 520, 200);
            own(L"Outside", L'O', 520, 260);
            own(L"Slow", L'S', 520, 320);
            own(L"Weak", L'W', 520, 380);
            own(L"Nothing again", L'N', 520, 440);
            own(L"Close by", L'N', 520, 474);
        }
        for (HWND h = GetWindow(top, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SetFocus(start);
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(top, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        return 0;
    }
    const bool afterwards = wcsstr(args, L"late");
    if (afterwards || wcsstr(args, L"orderly")) {
        SetWindowPos(top, nullptr, 40, 20, 800, 640, SWP_NOZORDER);
        auto stop = [&](const wchar_t* kind, const wchar_t* text, DWORD style, int x, int y, int w = 140) { return add(kind, text, WS_TABSTOP | WS_GROUP | style, x, y, w); };
        auto box = [&](const wchar_t* label, int x, int y) {
            add(L"STATIC", label, WS_GROUP, x, y, 90, 22);
            return stop(L"EDIT", L"", WS_BORDER, x + 95, y);
        };
        const HWND start = box(L"First name", 20, 20);
        box(L"Last name", 280, 20);
        box(L"Street", 20, 55);
        box(L"House", 280, 55);
        box(L"Town", 20, 90);
        box(L"Country", 280, 90);
        box(L"Phone", 20, 140);
        if (!afterwards) box(L"Mobile", 20, 175);
        box(L"Mail", 20, 210);
        box(L"Bank", 280, 140);
        box(L"Account", 280, 175);
        box(L"Name on it", 280, 210);
        add(L"BUTTON", L"Colors", WS_GROUP | BS_GROUPBOX, 20, 260, 300, 150);
        stop(L"BUTTON", L"Red", BS_AUTOCHECKBOX, 40, 285);
        if (!afterwards) stop(L"BUTTON", L"Green", BS_AUTOCHECKBOX, 40, 320);
        stop(L"BUTTON", L"Blue", BS_AUTOCHECKBOX, 40, 355);
        for (int i = 0; i < 9; i++) { const wchar_t name[] = {L'K', L'e', L'y', L' ', wchar_t(L'A' + i), 0}; stop(L"BUTTON", name, 0, 360 + i % 3 * 80, 270 + i / 3 * 40, 70); }
        stop(L"BUTTON", L"OK", 0, 360, 480, 90);
        if (!afterwards) stop(L"BUTTON", L"Preview", 0, 460, 480, 90);
        stop(L"BUTTON", L"Cancel", 0, 560, 480, 90);
        stop(L"BUTTON", L"Help", 0, 20, 480, 90);
        if (afterwards) {
            box(L"Mobile", 20, 175);
            stop(L"BUTTON", L"Green", BS_AUTOCHECKBOX, 40, 320);
            stop(L"BUTTON", L"Preview", 0, 460, 480, 90);
        }
        SetFocus(start);
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(top, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        return 0;
    }
    const bool commands = wcsstr(args, L"commands");
    if (commands) {
        HMENU bar = CreateMenu(), menu = CreatePopupMenu(), more = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 71, L"&Reset\tCtrl+R");
        AppendMenuW(menu, MF_STRING, 72, L"&Same words...");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(more, MF_STRING, 73, L"&Cut");
        AppendMenuW(more, MF_STRING, 74, L"C&opy");
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(more), L"&More");
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), L"&Edit");
        SetMenu(top, bar);
        SetWindowLongPtrW(add(L"BUTTON", L"Reset all", WS_GROUP, 10, 45), GWLP_ID, 71);
        SetWindowLongPtrW(add(L"BUTTON", L"Same words", WS_GROUP, 10, 150), GWLP_ID, 90);
        auto tools = [&](int y, int first, const wchar_t* a, int second, const wchar_t* b) {
            HWND t = add(TOOLBARCLASSNAMEW, L"", WS_GROUP | CCS_NOPARENTALIGN | CCS_NORESIZE | CCS_NODIVIDER | TBSTYLE_LIST | TBSTYLE_FLAT, 200, y, 280, 30);
            TBBUTTON buttons[2]{};
            for (int i = 0; i < 2; i++) {
                buttons[i].iBitmap = i ? STD_COPY : STD_CUT;    // without pictures UI Automation calls them menu items
                buttons[i].idCommand = i ? second : first;
                buttons[i].fsState = TBSTATE_ENABLED;
                buttons[i].fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
                buttons[i].iString = reinterpret_cast<INT_PTR>(i ? b : a);
            }
            SendMessageW(t, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
            TBADDBITMAP pictures{HINST_COMMCTRL, IDB_STD_SMALL_COLOR};
            SendMessageW(t, TB_ADDBITMAP, 0, reinterpret_cast<LPARAM>(&pictures));
            SendMessageW(t, TB_ADDBUTTONSW, 2, reinterpret_cast<LPARAM>(buttons));
        };
        HWND picture = add(L"STATIC", L"", WS_GROUP | SS_ICON | SS_NOTIFY, 350, 100, 32, 32);
        SendMessageW(picture, STM_SETICON, reinterpret_cast<WPARAM>(LoadIconW(nullptr, IDI_INFORMATION)), 0);
        tools(180, 73, L"Cut", 74, L"Copy");
        tools(220, 73, L"Cut", 75, L"Paste");
    }
    if (wcsstr(args, L"menu")) {
        HMENU bar = CreateMenu(), file = CreatePopupMenu();
        AppendMenuW(file, MF_STRING, 1, L"&Settings...");
        AppendMenuW(file, MF_STRING, 2, L"&Other...");
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");
        SetMenu(top, bar);
    }
    const bool letters = wcsstr(args, L"letters");
    if (letters) {
        HMENU bar = CreateMenu(), file = CreatePopupMenu();
        AppendMenuW(file, MF_STRING, 81, L"&\u00D6ffnen");
        AppendMenuW(file, MF_STRING, 82, L"L&\u00F6schen");
        AppendMenuW(file, MF_STRING, 83, L"&\u00DCber");
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");
        SetMenu(top, bar);
        SetWindowLongPtrW(add(L"BUTTON", L"\u00D6ffnen", WS_GROUP, 10, 45), GWLP_ID, 81);
        SetWindowLongPtrW(add(L"BUTTON", L"L\u00F6schen", WS_GROUP, 10, 150), GWLP_ID, 82);
        SetWindowLongPtrW(add(L"BUTTON", L"\u00DCber", WS_GROUP, 10, 185), GWLP_ID, 83);
    }
    bool good = wcsstr(args, L"good") || wcsstr(args, L"greeting") || wcsstr(args, L"menu") || commands;
    const bool keep = wcsstr(args, L"keeper") || wcsstr(args, L"minimizer"), welcome = wcsstr(args, L"welcome"), visitor = wcsstr(args, L"visitor");
    asleep = wcsstr(args, L"asleep");
    locked = wcsstr(args, L"locked");
    minimizer = wcsstr(args, L"minimizer");
    const bool described = wcsstr(args, L"described");
    const bool ticks = wcsstr(args, L"clock"), closing = wcsstr(args, L"closing"), palette = wcsstr(args, L"palette"), couple = wcsstr(args, L"couple");
    const bool opener = wcsstr(args, L"opener");
    good |= opener || couple || letters || closing || palette || described || locked || keep || welcome || visitor || asleep || wcsstr(args, L"loading");
    HWND first = add(L"BUTTON", L"Reachable", WS_TABSTOP | (commands ? WS_GROUP : 0), 10, 10);
    add(L"BUTTON", L"&Printed key", 0, 10, 80);
    add(L"BUTTON", L"Switched off", WS_TABSTOP | WS_DISABLED, 10, 115);
    add(L"BUTTON", L"Red", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, 200, 10);
    add(L"BUTTON", L"Green", BS_AUTORADIOBUTTON, 200, 40);
    add(L"BUTTON", L"Tick", WS_TABSTOP | WS_GROUP | BS_AUTOCHECKBOX, 200, 110);
    bool taking = ticks || wcsstr(args, L"canvas"), painting = wcsstr(args, L"painting");
    if (taking || painting) add(L"rsCanvas", L"", taking ? WS_TABSTOP : 0, 200, 170, 290, 200);
    if (!good && !wcsstr(args, L"held") && !taking && !painting && !wcsstr(args, L"page")) {
        // In one group the arrow keys lead from one to the next, so each of these has its own.
        add(L"BUTTON", L"Forgotten", WS_GROUP, 10, 45);
        add(L"BUTTON", L"Forgotten tick", WS_GROUP | BS_AUTOCHECKBOX, 200, 140);
        add(L"BUTTON", L"", WS_GROUP | WS_TABSTOP, 10, 185);
        add(L"BUTTON", L"Arrows only", 0, 350, 10, 130);
        add(L"BUTTON", L"Small", WS_GROUP | BS_AUTORADIOBUTTON, 350, 45);
        add(L"BUTTON", L"Large", BS_AUTORADIOBUTTON, 350, 75);
    }
    if (described) {
        IAccPropServices* about = nullptr;
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) || FAILED(CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER, IID_IAccPropServices, reinterpret_cast<void**>(&about)))) return 1;
        about->SetHwndPropStr(add(L"BUTTON", L"Print", WS_GROUP, 10, 45), DWORD(OBJID_CLIENT), CHILDID_SELF, FullDescription_Property_GUID, L"Print the list (Ctrl+P)");
        about->SetHwndPropStr(add(L"BUTTON", L"", WS_GROUP | WS_TABSTOP, 10, 185), DWORD(OBJID_CLIENT), CHILDID_SELF, FullDescription_Property_GUID, L"Clear the list");
    }
    bool trap = wcsstr(args, L"trap") || couple, editor = wcsstr(args, L"editor"), hold = wcsstr(args, L"held");
    if (trap || editor || hold || keep) {
        const HWND label = add(L"STATIC", L"Notes:", 0, 10, 220);
        HWND box = add(L"EDIT", L"text", WS_TABSTOP | WS_BORDER | ES_MULTILINE, 10, 246, 300, 50);
        edit = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(box, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(trap ? swallow : hold ? held : keep ? keeper : typing)));
        for (HWND h = GetWindow(top, GW_CHILD), next = nullptr; couple && h; h = next) {
            next = GetWindow(h, GW_HWNDNEXT);
            if (h != first && h != box && h != label) DestroyWindow(h);
        }
    }
    if (wcsstr(args, L"page")) {
        HWND host = add(L"rsPlanted", L"", 0, 350, 10, 150, 200);
        SetWindowLongPtrW(host, GWL_EXSTYLE, WS_EX_CONTROLPARENT);
        HWND page = CreateWindowExW(WS_EX_CONTROLPARENT, L"rsPlanted", L"General", WS_POPUP | WS_CAPTION, 0, 0, 150, 200, top, nullptr, app, nullptr);
        CreateWindowW(L"BUTTON", L"Page tick", WS_CHILD | WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_AUTOCHECKBOX, 5, 5, 130, 26, page, nullptr, app, nullptr);
        CreateWindowW(L"BUTTON", L"Forgotten on page", WS_CHILD | WS_VISIBLE | WS_GROUP, 5, 40, 130, 26, page, nullptr, app, nullptr);
        SetWindowLongPtrW(page, GWL_STYLE, WS_CHILD);
        SetParent(page, host);
        SetWindowPos(page, HWND_TOP, 0, 0, 150, 200, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    if (!couple) add(L"BUTTON", L"Last", WS_TABSTOP | WS_GROUP, 10, 310);
    mainWindow = top;
    firstControl = first;
    if (!asleep) SetFocus(first);
    auto show = [&](const wchar_t* title) { return CreateWindowW(L"rsNotice", title, WS_POPUP | WS_CAPTION | WS_VISIBLE, 160, 160, 260, 140, top, nullptr, app, nullptr); };
    HWND other = nullptr;
    if (welcome) {
        other = show(L"Welcome");
        SetFocus(CreateWindowW(L"BUTTON", L"Got it", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 20, 40, 100, 26, other, nullptr, app, nullptr));
        EnableWindow(top, FALSE);
    }
    // Windows shown like this leave the front to the one that is walked.
    auto quietly = [&](HWND h) { ShowWindow(h, SW_SHOWNOACTIVATE); return h; };
    if (ticks) {
        c.lpfnWndProc = ticking;
        c.lpszClassName = L"Shell_SecondaryTrayWnd";
        RegisterClassW(&c);
        RECT inside;
        GetClientRect(top, &inside);
        POINT at{10, inside.bottom - 30};
        ClientToScreen(top, &at);
        SetTimer(quietly(CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, at.x, at.y, 180, 26, nullptr, nullptr, app, nullptr)), 1, 100, nullptr);
    }
    if (palette) {
        auto beside = [&](const wchar_t* title, int y, HWND owner) { return quietly(CreateWindowW(L"rsNotice", title, WS_POPUP | WS_CAPTION, 620, y, 200, 120, owner, nullptr, app, nullptr)); };
        beside(L"Palette", 60, top);
        stranger = beside(L"Stranger", 240, nullptr);
    }
    if (opener) {
        HMENU bar = CreateMenu(), file = CreatePopupMenu();
        AppendMenuW(file, MF_STRING, 91, L"&Settings...\tCtrl+E");
        AppendMenuW(file, MF_STRING, 92, L"E&xport...");
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");
        SetMenu(top, bar);
    }
    if (wcsstr(args, L"hang")) SetTimer(top, 1, 1000, nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (opener && !other && m.message == WM_KEYDOWN && m.wParam == 'E' && GetKeyState(VK_CONTROL) < 0) {
            other = show(L"Settings");
            auto inside = [&](const wchar_t* text, DWORD style, int y) { return CreateWindowW(L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_GROUP | style, 20, y, 160, 24, other, nullptr, app, nullptr); };
            const HWND apply = inside(L"Apply", WS_TABSTOP, 6);
            inside(L"Close", WS_TABSTOP, 34);
            inside(L"Forgotten setting", 0, 62);
            SetFocus(apply);
            continue;
        }
        if (opener && other && IsDialogMessageW(other, &m)) continue;
        const bool second = m.message == WM_KEYDOWN && m.wParam == VK_TAB && ++tabs == 2;
        if (asleep || !IsDialogMessageW(top, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (second && locked) {
            other = show(L"Question");
            SetFocus(CreateWindowW(L"BUTTON", L"Answer", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 20, 40, 100, 26, other, nullptr, app, nullptr));
            EnableWindow(top, FALSE);
        }
        if (second && closing) DestroyWindow(top);
        if (second && visitor) SetTimer(show(L"News"), 1, 1000, nullptr);
    }
    return 0;
}
