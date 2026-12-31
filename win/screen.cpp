// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef UNICODE
#define UNICODE
#endif
#include <initguid.h>
#include "screen.h"
#include "../src/picture.h"

#include <commctrl.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cwctype>
#include <mutex>

namespace screen {

// Some programs report places far beyond any screen, and the difference of two of them can be too large for a LONG.
static long long wide(const RECT& r) { return (long long)r.right - r.left; }
static long long high(const RECT& r) { return (long long)r.bottom - r.top; }

static std::atomic<ULONGLONG> lastSign{0};
void alive() { lastSign = GetTickCount64(); }
ULONGLONG quietFor() {
    const ULONGLONG last = lastSign; // before the clock, or a sign in between would make the difference wrap round
    return GetTickCount64() - last;
}

static bool isFile(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring whole(const std::wstring& path) {
    std::wstring out(GetFullPathNameW(path.c_str(), 0, nullptr, nullptr), L'\0');
    out.resize(out.empty() ? 0 : GetFullPathNameW(path.c_str(), DWORD(out.size()), out.data(), nullptr));
    return out;
}
// Windows takes a name without an ending for the one with .exe.
static std::wstring programAt(const std::wstring& path) {
    const bool ending = path.find(L'.', path.find_last_of(L"\\/:") + 1) != std::wstring::npos;
    for (const bool plain : {ending, !ending}) if (const std::wstring p = plain ? path : path + L".exe"; isFile(p)) return whole(p);
    return L"";
}
std::wstring systemFolder() {
    wchar_t text[MAX_PATH] = L"";
    return std::wstring(text, std::min<UINT>(GetSystemDirectoryW(text, MAX_PATH), MAX_PATH));
}
std::wstring findProgram(const std::wstring& name, std::wstring& other) {
    other.clear();
    if (name.find_first_of(L"\\/:") != std::wstring::npos) return programAt(name);
    const std::wstring here = programAt(L".\\" + name);
    wchar_t windows[MAX_PATH] = L"";
    std::vector<std::wstring> places{systemFolder(), std::wstring(windows, std::min<UINT>(GetWindowsDirectoryW(windows, MAX_PATH), MAX_PATH))};
    std::wstring path(GetEnvironmentVariableW(L"PATH", nullptr, 0), L'\0');
    path.resize(path.empty() ? 0 : GetEnvironmentVariableW(L"PATH", path.data(), DWORD(path.size())));
    for (size_t at = 0; at < path.size();) {
        const size_t end = std::min(path.find(L';', at), path.size());
        std::wstring place = path.substr(at, end - at);
        std::erase(place, L'"');
        // Anything else, a dot for example, would be the current folder again.
        if ((place.size() > 2 && place[1] == L':' && (place[2] == L'\\' || place[2] == L'/')) || place.starts_with(L"\\\\")) places.push_back(place);
        at = end + 1;
    }
    for (const std::wstring& place : places) {
        const std::wstring found = place.empty() ? L"" : programAt(place + L"\\" + name);
        if (found.empty()) continue;
        if (here.empty()) return found;
        if (CompareStringOrdinal(here.c_str(), -1, found.c_str(), -1, TRUE) == CSTR_EQUAL) break;
        other = found;
        return L"";
    }
    return here;
}

void Program::stop() {
    if (!job_) return;
    TerminateJobObject(job_, 0);
    // Windows says yes before they have ended. The same program may be started again right after this, and many look for a first copy of themselves.
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION now{};
    for (int i = 0; i < 250 && QueryInformationJobObject(job_, JobObjectBasicAccountingInformation, &now, sizeof now, nullptr) && now.ActiveProcesses; i++) Sleep(20);
}
Program::~Program() {
    if (job_) { TerminateJobObject(job_, 0); CloseHandle(job_); }
    if (process_) CloseHandle(process_);
}

bool Program::start(const std::wstring& file, const std::wstring& commandLine, std::string& error) {
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limit, sizeof limit)) { error = "could not prepare a job for the program"; return false; }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::wstring line = commandLine;
    if (!CreateProcessW(file.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
        DWORD e = GetLastError();
        missing_ = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
        error = e == ERROR_ELEVATION_REQUIRED ? "the program asks for administrator rights" : "the program did not start (Windows error " + std::to_string(e) + ")";
        return false;
    }
    process_ = pi.hProcess;
    bool inside = AssignProcessToJobObject(job_, pi.hProcess);
    if (!inside) { TerminateProcess(pi.hProcess, 0); error = "could not put the program into a job"; }
    else ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    return inside;
}

bool Program::owns(HWND w) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE h = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
    if (!h) return false;
    BOOL in = FALSE;
    IsProcessInJob(h, job_, &in);
    CloseHandle(h);
    return in;
}

HWND Program::mainWindow() {
    struct Search { Program* self; HWND best; double area; } s{this, nullptr, 0};
    EnumWindows([](HWND w, LPARAM p) -> BOOL {
        auto& find = *reinterpret_cast<Search*>(p);
        RECT r;
        if (!IsWindowVisible(w) || IsIconic(w) || !GetWindowRect(w, &r) || !find.self->owns(w)) return TRUE;
        const double area = double(wide(r)) * double(high(r));
        if (area > find.area) { find.area = area; find.best = w; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&s));
    return s.best;
}

// Whoever does not let us look counts as higher.
static DWORD rights(HANDLE process) {
    HANDLE token;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return MAXDWORD;
    BYTE buffer[128];
    DWORD size = 0, level = MAXDWORD;
    if (GetTokenInformation(token, TokenIntegrityLevel, buffer, sizeof buffer, &size)) {
        PSID sid = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buffer)->Label.Sid;
        level = *GetSidSubAuthority(sid, DWORD(*GetSidSubAuthorityCount(sid) - 1));
    }
    CloseHandle(token);
    return level;
}

bool elevatedAbove(HWND w) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return true;
    DWORD theirs = rights(h);
    CloseHandle(h);
    return theirs > rights(GetCurrentProcess());
}

bool bringToFront(HWND w) {
    for (int i = 0; i < 10; i++) {
        if (GetForegroundWindow() == w) return true;
        SetForegroundWindow(w);
        Sleep(100);
    }
    return GetForegroundWindow() == w;
}

HWND dialogOf(HWND w) {
    if (IsWindowEnabled(w)) return w;
    HWND dialog = GetLastActivePopup(w);
    return dialog && IsWindowVisible(dialog) && IsWindowEnabled(dialog) ? dialog : w;
}

std::string titleOf(HWND w) {
    wchar_t text[200] = L"";
    if (!SendMessageTimeoutW(w, WM_GETTEXT, 200, reinterpret_cast<LPARAM>(text), SMTO_ABORTIFHUNG, 300, nullptr)) return "";
    char out[800] = "";
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out, 800, nullptr, nullptr);
    return out;
}

bool leaveAndReturn(HWND w) {
    HWND own = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"rsNoMouse", WS_POPUP | WS_VISIBLE | WS_BORDER, 0, 0, 40, 20, nullptr, nullptr, nullptr, nullptr);
    auto pump = [] { MSG m; for (int i = 0; i < 30; i++) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } };
    bool left = own && SetForegroundWindow(own);
    pump();
    left = left && GetForegroundWindow() == own;
    const bool back = bringToFront(w);
    if (own) DestroyWindow(own);
    pump();
    return left && back;
}

Shot shoot(HWND w) {
    Shot s;
    RECT c;
    POINT at{0, 0};
    if (!GetClientRect(w, &c) || !ClientToScreen(w, &at) || c.right <= 0 || c.bottom <= 0) return s;
    HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = c.right;
    info.bmiHeader.biHeight = -c.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP map = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (map) {
        HGDIOBJ old = SelectObject(memory, map);
        if (BitBlt(memory, 0, 0, c.right, c.bottom, screen, at.x, at.y, SRCCOPY)) {
            GdiFlush();
            s = {int(at.x), int(at.y), int(c.right), int(c.bottom), {}};
            s.pixels.assign(static_cast<DWORD*>(bits), static_cast<DWORD*>(bits) + size_t(c.right) * size_t(c.bottom));
        }
        SelectObject(memory, old);
        DeleteObject(map);
    }
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    // The bottom of a tall window lies under the taskbar. That is not the program's, and its clock changes. Every further screen can have a bar of its own.
    if (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) return s;
    for (const wchar_t* name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"})
        for (HWND bar = FindWindowExW(nullptr, nullptr, name, nullptr); bar; bar = FindWindowExW(nullptr, bar, name, nullptr)) {
            RECT b;
            if (IsWindowVisible(bar) && GetWindowRect(bar, &b) && (GetWindowLongPtrW(bar, GWL_EXSTYLE) & WS_EX_TOPMOST))
                nomouse::cover(s.pixels, s.w, s.h, {int(b.left) - s.x, int(b.top) - s.y, int(b.right - b.left), int(b.bottom - b.top)});
        }
    return s;
}

bool inSight(HWND w, const RECT& r) {
    RECT c;
    POINT at{0, 0};
    if (!GetClientRect(w, &c) || !ClientToScreen(w, &at)) return false;
    if (r.left < at.x || r.top < at.y || r.right > at.x + c.right || r.bottom > at.y + c.bottom || r.right - r.left < 3 || r.bottom - r.top < 3) return false;
    const POINT spots[] = {{(r.left + r.right) / 2, (r.top + r.bottom) / 2}, {r.left + 1, r.top + 1}, {r.right - 2, r.top + 1}, {r.left + 1, r.bottom - 2}, {r.right - 2, r.bottom - 2}};
    for (const POINT& p : spots) {
        const HWND there = WindowFromPoint(p);
        if (!there || GetAncestor(there, GA_ROOT) != w) return false;
    }
    return true;
}
int differences(const Shot& a, const Shot& b) {
    if (a.w != b.w || a.h != b.h || a.pixels.empty()) return -1;
    int n = 0;
    for (size_t i = 0; i < a.pixels.size(); i++) {
        DWORD p = a.pixels[i], q = b.pixels[i];
        bool apart = false;
        for (int k = 0; k < 24; k += 8) apart |= std::abs(int(p >> k & 255) - int(q >> k & 255)) > 16;
        n += apart;
    }
    return n;
}

// The keys that are down at this moment, in the order in which they come up. Whoever ends rsNoMouse early must find none of them held.
static std::mutex hands;
static std::vector<WORD> held;
static bool ended = false;

static void turn(const std::vector<WORD>& keys, bool up) {
    std::vector<INPUT> in;
    for (WORD k : keys) {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = k;
        i.ki.wScan = WORD(MapVirtualKeyW(k, MAPVK_VK_TO_VSC));
        bool extended = k == VK_LEFT || k == VK_RIGHT || k == VK_UP || k == VK_DOWN;
        i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (extended ? KEYEVENTF_EXTENDEDKEY : 0);
        in.push_back(i);
    }
    if (!in.empty()) SendInput(UINT(in.size()), in.data(), sizeof(INPUT));
}

void press(const std::vector<WORD>& keys) {
    {
        const std::lock_guard<std::mutex> hold(hands);
        if (ended) return;
        turn(keys, false);
        held.assign(keys.rbegin(), keys.rend());
    }
    // Some programs ask whether the key is still down when they get to it. A finger takes this long too.
    Sleep(60);
    const std::lock_guard<std::mutex> hold(hands);
    if (ended) return;
    turn(held, true);
    held.clear();
}

void letGo() {
    const std::lock_guard<std::mutex> hold(hands);
    ended = true;
    turn(held, true);
    held.clear();
}

// towupper knows only A to Z here, and menus have other letters too.
static wchar_t capital(wchar_t c) { return wchar_t(reinterpret_cast<DWORD_PTR>(CharUpperW(reinterpret_cast<wchar_t*>(DWORD_PTR(c))))); }

static void readMenu(HMENU menu, const std::wstring& path, const std::wstring& keys, int depth, std::vector<Entry>& out) {
    struct Line { std::wstring name, shortcut; wchar_t letter; UINT state; };
    std::vector<Line> lines;
    std::map<wchar_t, int> uses;
    const int count = std::min(GetMenuItemCount(menu), 500);
    for (int i = 0; i < count; i++) {
        wchar_t text[512] = L"";
        GetMenuStringW(menu, UINT(i), text, 512, MF_BYPOSITION);
        Line l{L"", L"", 0, GetMenuState(menu, UINT(i), MF_BYPOSITION)};
        for (const wchar_t* c = text; *c; c++) {
            if (*c == L'\t') { l.shortcut = c + 1; break; }
            if (*c == L'&' && c[1]) { c++; if (*c != L'&' && !l.letter) l.letter = capital(*c); }
            l.name += *c;
        }
        if (l.letter) uses[l.letter]++;
        lines.push_back(std::move(l));
    }
    for (int i = 0; i < count && out.size() < 3000; i++) {
        const Line& l = lines[size_t(i)];
        HMENU below = GetSubMenu(menu, i);
        // The bitmaps that a maximized child window puts into the bar have no text either.
        if ((!below && (l.state & MF_SEPARATOR)) || (l.name.empty() && depth == 0)) continue;
        Entry e;
        e.name = l.name;
        e.path = path + (path.empty() ? L"" : L" > ") + (l.name.empty() ? L"entry " + std::to_wstring(i + 1) : l.name);
        // Two entries with one letter take turns, so the letter alone does not choose.
        if (l.letter && uses[l.letter] == 1 && (depth == 0 || !keys.empty())) e.keys = depth == 0 ? std::wstring(L"Alt+") + l.letter : keys + L" " + l.letter;
        if (below) { if (depth < 6) readMenu(below, e.path, e.keys, depth + 1, out); continue; }
        e.shortcut = l.shortcut;
        const UINT id = GetMenuItemID(menu, i);
        e.id = id < 0x10000 ? int(id) : 0;
        out.push_back(std::move(e));
    }
}

std::vector<Entry> menuOf(HWND w) {
    std::vector<Entry> out;
    if (HMENU bar = (GetWindowLongPtrW(w, GWL_STYLE) & WS_CHILD) ? nullptr : GetMenu(w)) readMenu(bar, L"", L"", 0, out);
    return out;
}

void matchToolbars(std::vector<Node>& nodes, const std::vector<Entry>& menu) {
    for (size_t bar = 0; bar < nodes.size(); bar++) {
        if (nodes[bar].className != L"ToolbarWindow32" || !nodes[bar].window) continue;
        std::map<int, Node*> places;
        for (size_t i = bar + 1; i < nodes.size(); i++) if (nodes[i].parent == int(bar) && nodes[i].place > 0) places.emplace(nodes[i].place, &nodes[i]);
        if (places.empty()) continue;
        for (const Entry& e : menu) {
            if (!e.id) continue;
            alive();
            DWORD_PTR at = 0;
            if (!SendMessageTimeoutW(nodes[bar].window, TB_COMMANDTOINDEX, WPARAM(e.id), 0, SMTO_ABORTIFHUNG, 500, &at)) break;
            if (auto it = places.find(int(at) + 1); int(at) >= 0 && it != places.end()) it->second->command = e.id;
        }
    }
}

// UIA_FullDescriptionPropertyId, which older SDKs do not know. Qt puts the tooltip here and leaves the help text empty.
static constexpr PROPERTYID fullDescription = 30159;

// The older of the two clients. The newer one calls a box with several lines a document,
// and all our rules were measured with this one.
bool Tree::open(std::string& error) {
    HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation, reinterpret_cast<void**>(ui_.put()));
    if (FAILED(hr) || FAILED(ui_->CreateCacheRequest(wants_.put())) || FAILED(ui_->get_ControlViewWalker(walker_.put()))) { error = "UI Automation is not available"; return false; }
    for (PROPERTYID p : {UIA_RuntimeIdPropertyId, UIA_ControlTypePropertyId, UIA_NamePropertyId, UIA_ClassNamePropertyId, UIA_AutomationIdPropertyId, UIA_FrameworkIdPropertyId,
                         UIA_AccessKeyPropertyId, UIA_AcceleratorKeyPropertyId, UIA_HelpTextPropertyId, UIA_BoundingRectanglePropertyId, UIA_IsEnabledPropertyId,
                         UIA_IsOffscreenPropertyId, UIA_IsKeyboardFocusablePropertyId, UIA_NativeWindowHandlePropertyId, UIA_IsControlElementPropertyId, UIA_IsInvokePatternAvailablePropertyId,
                         UIA_IsValuePatternAvailablePropertyId, UIA_ValueIsReadOnlyPropertyId, UIA_IsExpandCollapsePatternAvailablePropertyId})
        wants_->AddProperty(p);
    wants_->AddProperty(fullDescription);
    return true;
}

std::vector<int> Tree::id(IUIAutomationElement* e) {
    std::vector<int> out;
    SAFEARRAY* a = nullptr;
    if (FAILED(e->GetRuntimeId(&a)) || !a) return out;
    LONG low = 0, high = -1;
    SafeArrayGetLBound(a, 1, &low);
    SafeArrayGetUBound(a, 1, &high);
    for (LONG i = low; i <= high; i++) { int v = 0; SafeArrayGetElement(a, &i, &v); out.push_back(v); }
    SafeArrayDestroy(a);
    return out;
}

static std::wstring take(HRESULT hr, BSTR b) {
    std::wstring s;
    if (SUCCEEDED(hr) && b) s.assign(b, SysStringLen(b));
    if (b) SysFreeString(b);
    return s;
}

Node Tree::describe(IUIAutomationElement* e, int parent) {
    Node n;
    n.parent = parent;
    BSTR b = nullptr;
    HRESULT hr;
    hr = e->get_CachedName(&b); n.name = take(hr, b); b = nullptr;
    hr = e->get_CachedClassName(&b); n.className = take(hr, b); b = nullptr;
    hr = e->get_CachedAutomationId(&b); n.automationId = take(hr, b); b = nullptr;
    hr = e->get_CachedFrameworkId(&b); n.framework = take(hr, b); b = nullptr;
    hr = e->get_CachedAccessKey(&b); n.accessKey = take(hr, b); b = nullptr;
    hr = e->get_CachedAcceleratorKey(&b); n.shortcut = take(hr, b); b = nullptr;
    hr = e->get_CachedHelpText(&b); n.help = take(hr, b);
    VARIANT more;
    VariantInit(&more);
    if (SUCCEEDED(e->GetCachedPropertyValue(fullDescription, &more)) && more.vt == VT_BSTR && more.bstrVal) {
        const std::wstring text(more.bstrVal, SysStringLen(more.bstrVal));
        if (n.help.empty()) n.help = text;
        else if (!text.empty() && text != n.help) n.help += L"\n" + text;
    }
    VariantClear(&more);
    e->get_CachedControlType(&n.type);
    e->get_CachedBoundingRectangle(&n.rect);
    BOOL f = TRUE;
    if (SUCCEEDED(e->get_CachedIsEnabled(&f))) n.enabled = f;
    if (SUCCEEDED(e->get_CachedIsOffscreen(&f))) n.offscreen = f;
    if (SUCCEEDED(e->get_CachedIsKeyboardFocusable(&f))) n.focusable = f;
    auto says = [&](PROPERTYID p) {
        VARIANT v;
        VariantInit(&v);
        bool yes = SUCCEEDED(e->GetCachedPropertyValue(p, &v)) && v.vt == VT_BOOL && v.boolVal != VARIANT_FALSE;
        VariantClear(&v);
        return yes;
    };
    n.clickable = says(UIA_IsInvokePatternAvailablePropertyId);
    n.popup = (n.type == UIA_ButtonControlTypeId || n.type == UIA_SplitButtonControlTypeId || n.type == UIA_MenuItemControlTypeId) && says(UIA_IsExpandCollapsePatternAvailablePropertyId);
    n.readOnly = n.type == UIA_EditControlTypeId && says(UIA_IsValuePatternAvailablePropertyId) && says(UIA_ValueIsReadOnlyPropertyId);
    UIA_HWND h = nullptr;
    if (SUCCEEDED(e->get_CachedNativeWindowHandle(&h)) && h) {
        n.window = static_cast<HWND>(h);
        const LONG_PTR style = GetWindowLongPtrW(n.window, GWL_STYLE);
        if (parent >= 0) n.tabStop = (style & WS_TABSTOP) != 0;
        // A picture that tells its window about clicks is often used as a button.
        if (n.type == UIA_ImageControlTypeId && n.className == L"Static" && (style & SS_NOTIFY)) n.clickable = true;
    }
    return n;
}

void Tree::walk(IUIAutomationElement* e, int parent, int depth, std::vector<Node>& out, bool onlyNew) {
    many_ = out.size() >= 5000 || depth > 60;
    if (many_ || GetTickCount64() > deadline_) { cut_ = true; return; }
    alive();
    auto key = id(e);
    if (onlyNew && index_.count(key)) return;
    Node n = describe(e, parent);
    n.added = onlyNew;
    if (parent >= 0 && out[size_t(parent)].className == L"ToolbarWindow32") {
        VARIANT v;
        VariantInit(&v);
        if (SUCCEEDED(e->GetCurrentPropertyValue(UIA_LegacyIAccessibleChildIdPropertyId, &v)) && v.vt == VT_I4) n.place = v.lVal;
        VariantClear(&v);
    }
    // The keyboard gets into a list as a whole, so its first items will do. Some have thousands.
    const bool items = n.type == UIA_ListControlTypeId || n.type == UIA_TreeControlTypeId || n.type == UIA_TableControlTypeId || n.type == UIA_DataGridControlTypeId;
    int me = int(out.size());
    if (!key.empty()) index_.emplace(std::move(key), me);
    out.push_back(std::move(n));

    Com<IUIAutomationElement> child;
    walker_->GetFirstChildElementBuildCache(e, wants_.p, child.put());
    for (int i = 0; child; i++) {
        if (items && i == 300) break;
        if (i == 1000) { cut_ = many_ = true; break; }
        walk(child.p, me, depth + 1, out, onlyNew);
        if (cut_) break;
        Com<IUIAutomationElement> next;
        walker_->GetNextSiblingElementBuildCache(child.p, wants_.p, next.put());
        child = std::move(next);
    }
}

// True when something else in the same window lies over the middle of this one.
static bool covered(HWND w, HWND top) {
    RECT r;
    if (!GetWindowRect(w, &r)) return false;
    HWND seen = WindowFromPoint({LONG(r.left + wide(r) / 2), LONG(r.top + high(r) / 2)});
    if (!seen || GetAncestor(seen, GA_ROOT) != top) return false;
    return seen != w && !IsChild(w, seen) && !IsChild(seen, w);
}

void Tree::addChildWindows(HWND top, std::vector<Node>& out) {
    std::vector<HWND> children;                                      // a window comes before its own children
    EnumChildWindows(top, [](HWND w, LPARAM p) -> BOOL { reinterpret_cast<std::vector<HWND>*>(p)->push_back(w); return TRUE; }, reinterpret_cast<LPARAM>(&children));
    std::map<HWND, int> known;
    for (size_t i = 0; i < out.size(); i++) if (out[i].window) known.emplace(out[i].window, int(i));
    for (HWND w : children) {
        if (known.count(w) || !IsWindowVisible(w)) continue;
        if (GetTickCount64() > deadline_) { cut_ = true; return; }
        alive();
        int parent = 0;
        for (HWND p = GetAncestor(w, GA_PARENT); p && p != top; p = GetAncestor(p, GA_PARENT))
            if (auto it = known.find(p); it != known.end()) { parent = it->second; break; }
        // Anything else with child windows is a control, and those are its parts.
        CONTROLTYPEID t = out[size_t(parent)].type;
        if (t != UIA_WindowControlTypeId && t != UIA_PaneControlTypeId && t != UIA_GroupControlTypeId && t != UIA_TabControlTypeId && t != UIA_TabItemControlTypeId && t != UIA_CustomControlTypeId) continue;
        Com<IUIAutomationElement> e;
        if (FAILED(ui_->ElementFromHandleBuildCache(w, wants_.p, e.put())) || !e) continue;
        if (auto it = index_.find(id(e.p)); it != index_.end()) { known.emplace(w, it->second); continue; }
        BOOL control = TRUE;
        e->get_CachedIsControlElement(&control);
        BSTR b = nullptr;
        HRESULT hr = e->get_CachedFrameworkId(&b);
        std::wstring framework = take(hr, b);
        // Browsers and the like keep helper windows here that nobody can use.
        if (!control || (framework != L"Win32" && framework != L"WinForm")) { known.emplace(w, parent); continue; }
        size_t from = out.size();
        walk(e.p, parent, 1, out, true);
        if (cut_) return;
        for (size_t i = from; i < out.size(); i++) if (out[i].window) {
            known.emplace(out[i].window, int(i));
            if (covered(out[i].window, top)) out[i].offscreen = true;
        }
    }
}

// Dialogs know more keys than Tab. The arrow keys go round inside a group, Tab stop or not,
// Enter presses the default button and Esc the one with the id of "Cancel".
// None of them is sent here. The styles of the controls say where they would lead.
void Tree::addDialogKeys(HWND top, std::vector<Node>& out) {
    std::map<HWND, int> known;
    std::set<HWND> parents;
    for (size_t i = 1; i < out.size(); i++) if (out[i].window) {
        known.emplace(out[i].window, int(i));
        // A dialog in front of the window is on the list as well. Its neighbours on the desktop are other programs.
        if (!out[i].tabStop.value_or(true) && GetAncestor(out[i].window, GA_ROOT) != out[i].window) parents.insert(GetAncestor(out[i].window, GA_PARENT));
    }
    auto ask = [](HWND w, UINT m) {
        alive();
        DWORD_PTR answer = 0;
        return SendMessageTimeoutW(w, m, 0, 0, SMTO_ABORTIFHUNG, 500, &answer) ? answer : 0;
    };
    // WinForms, Delphi and Lazarus go through everything with the same parent and know no groups.
    const std::wstring& name = out[0].className;
    const bool groups = out[0].framework != L"WinForm" && name != L"Window" && !(name.size() > 1 && name[0] == L'T' && iswupper(name[1]));
    // How Windows does it was found out with tests/dialogs.cpp, which presses the keys.
    struct Item { int at; bool live, starts, label, walks; };
    for (HWND parent : parents) {
        std::vector<Item> all;
        for (HWND w = GetWindow(parent, GW_CHILD); w && all.size() < 500; w = GetWindow(w, GW_HWNDNEXT)) {
            LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
            bool live = (style & WS_VISIBLE) && !(style & WS_DISABLED);
            DWORD_PTR code = live ? ask(w, WM_GETDLGCODE) : 0;
            auto it = known.find(w);
            // An edit box or a list keeps the arrow keys for itself.
            all.push_back({it == known.end() ? -1 : it->second, live, groups && (style & WS_GROUP), (code & DLGC_STATIC) != 0, (code & (DLGC_WANTARROWS | DLGC_WANTALLKEYS)) == 0});
        }
        const size_t n = all.size();
        auto after = [&](size_t i) { return (i + 1) % n; };
        auto before = [&](size_t i) { return (i + n - 1) % n; };
        // The last control of a group is followed by its first one. The end of the list counts as no border.
        auto down = [&](size_t i) {
            if (!all[after(i)].starts) return after(i);
            for (size_t k = 0; k < n && !all[i].starts; k++) i = before(i);
            return i;
        };
        auto up = [&](size_t i) {
            if (!all[i].starts) return before(i);
            for (size_t k = 0; k < n && !all[after(i)].starts; k++) i = after(i);
            return i;
        };
        auto lead = [&](size_t from, auto&& next) {
            size_t i = next(from);
            // Hidden and disabled controls are passed over, a label in the way stops the key.
            for (size_t k = 0; k < n && i != from && (!all[i].live || (all[i].label && !groups)); k++) i = next(i);
            return i == from || !all[i].live || all[i].label ? -1 : all[i].at;
        };
        for (size_t i = 0; i < n; i++) if (all[i].live && all[i].walks && all[i].at >= 0) {
            out[size_t(all[i].at)].down = lead(i, down);
            out[size_t(all[i].at)].up = lead(i, up);
        }
    }
    if (name != L"#32770") return;
    const DWORD_PTR usual = ask(top, DM_GETDEFID);
    for (auto& [w, i] : known) {
        Node& n = out[size_t(i)];
        if (n.tabStop.value_or(true) || !n.shortcut.empty() || GetAncestor(w, GA_PARENT) != top || !(ask(w, WM_GETDLGCODE) & DLGC_BUTTON)) continue;
        const int id = GetDlgCtrlID(w);
        if (HIWORD(usual) == DC_HASDEFID && id == LOWORD(usual)) n.shortcut = L"Enter";
        else if (id == IDCANCEL) n.shortcut = L"Esc";
    }
}

bool Tree::read(HWND w, std::vector<Node>& out) {
    out.clear();
    index_.clear();
    cut_ = many_ = false;
    read_ = 0;
    restless_ = false;
    top_ = w;
    deadline_ = GetTickCount64() + 15000;
    Com<IUIAutomationElement> root;
    if (FAILED(ui_->ElementFromHandleBuildCache(w, wants_.p, root.put())) || !root) return false;
    walk(root.p, -1, 0, out);
    if (!cut_ && !out.empty()) addChildWindows(w, out);
    if (!cut_ && !out.empty()) addDialogKeys(w, out);
    read_ = int(out.size());
    return !cut_;
}

// Qt before 5.12 writes the key behind the name, and that key is "Enter" for the button that has the focus.
static std::wstring withoutKey(const Node& n) {
    for (const std::wstring& key : {n.accessKey, std::wstring(L"Enter")})
        if (!key.empty() && n.name.size() > key.size() + 1 && n.name.ends_with(L" " + key)) return n.name.substr(0, n.name.size() - key.size() - 1);
    return n.name;
}

static bool alike(const Node& a, const Node& b) { return a.type == b.type && a.className == b.className && a.automationId == b.automationId && withoutKey(a) == withoutKey(b); }

// Did the program throw one of these away and make it again, as when a toolbar is drawn anew? -1 if not, or if it could be several.
// The old one has to be gone, and everything around the new one has to look the same, neighbours included, up to something that stayed.
// For one in the same place it is enough that what they stand in looks the same.
int Tree::madeAnew(IUIAutomationElement* e, const std::vector<int>& old, int place, const std::vector<Node>& list) {
    // The new one and what is around it. A place is -1 for something that the list does not know by its id.
    struct Level { std::vector<Node> now; std::vector<int> places; size_t at = 0; };
    std::vector<Level> levels;
    std::vector<int> mine = id(e);
    Com<IUIAutomationElement> parent;
    walker_->GetParentElement(e, parent.put());
    int stayed = -1;
    for (int up = 0; parent && stayed < 0 && up < 60; up++) {
        Level l;
        bool found = false;
        Com<IUIAutomationElement> child;
        walker_->GetFirstChildElementBuildCache(parent.p, wants_.p, child.put());
        for (int i = 0; child && i < 1000; i++) {
            alive();
            const std::vector<int> key = id(child.p);
            if (key == mine) { l.at = l.now.size(); found = true; }
            const auto it = index_.find(key);
            l.places.push_back(it == index_.end() ? -1 : it->second);
            l.now.push_back(describe(child.p, 0));
            Com<IUIAutomationElement> next;
            walker_->GetNextSiblingElementBuildCache(child.p, wants_.p, next.put());
            child = std::move(next);
        }
        if (!found) return place;
        levels.push_back(std::move(l));
        mine = id(parent.p);
        if (const auto it = index_.find(mine); it != index_.end()) stayed = it->second;
        Com<IUIAutomationElement> next;
        walker_->GetParentElement(parent.p, next.put());
        parent = std::move(next);
    }
    auto same = [&](int i, bool neighbours) {
        if (stayed < 0 || i >= read_) return false;                  // nobody knows what was around those that came after the reading
        for (const Level& l : levels) {
            const int above = list[size_t(i)].parent;
            std::vector<int> before;
            for (int k = above + 1; k < read_; k++) if (list[size_t(k)].parent == above) before.push_back(k);
            if (above < 0 || (neighbours && std::find(l.places.begin(), l.places.end(), i) != l.places.end())) return false;
            // A list may have scrolled by some rows, so only the part that both have is compared.
            const size_t was = size_t(std::find(before.begin(), before.end(), i) - before.begin()), left = std::min(l.at, was);
            for (size_t n = l.at - left, k = was - left; n < l.now.size() && k < before.size(); n++, k++)
                if ((neighbours || n == l.at) && !alike(l.now[n], list[size_t(before[k])])) return false;
            i = above;
        }
        return i == stayed;
    };
    std::vector<int> fit;
    for (int i : old) if (same(i, true)) fit.push_back(i);
    if (fit.size() == 1) return fit[0];
    return place >= read_ || (place >= 0 && same(place, false)) ? place : -1;
}

Com<IUIAutomationElement> Tree::focus() {
    alive();
    Com<IUIAutomationElement> e;
    if (FAILED(ui_->GetFocusedElementBuildCache(wants_.p, e.put())) || !e) return {};
    UIA_HWND own = nullptr;
    e->get_CachedNativeWindowHandle(&own);
    if (!own || static_cast<HWND>(own) != top_) return e;
    // A Qt window with a focus proxy names itself, whatever control has the focus. The control still says so when it is asked.
    alive();
    Com<IUIAutomationElement> root;
    if (FAILED(ui_->ElementFromHandle(top_, root.put())) || !root) return e;
    VARIANT yes;
    yes.vt = VT_BOOL;
    yes.boolVal = VARIANT_TRUE;
    alive();
    Com<IUIAutomationCondition> holds;
    ui_->CreatePropertyCondition(UIA_HasKeyboardFocusPropertyId, yes, holds.put());
    Com<IUIAutomationElementArray> list;
    if (!holds || FAILED(root->FindAllBuildCache(TreeScope_Descendants, holds.p, wants_.p, list.put())) || !list) return e;
    // Everything that stands in for the control says so as well, and the control itself comes last.
    int count = 0;
    list->get_Length(&count);
    Com<IUIAutomationElement> inside;
    if (count > 0) list->GetElement(count - 1, inside.put());
    return inside ? std::move(inside) : std::move(e);
}

int Tree::focused(std::vector<Node>& list) {
    Com<IUIAutomationElement> focus = this->focus();
    if (!focus) return -1;
    auto key = id(focus.p);
    if (auto it = index_.find(key); it != index_.end()) return it->second;
    UIA_HWND own = nullptr;
    if (SUCCEEDED(focus->get_CachedNativeWindowHandle(&own)) && own)
        for (size_t i = 0; i < list.size(); i++) if (list[i].window == static_cast<HWND>(own)) return int(i);
    // Some toolkits give an element a new id every time somebody asks. Then its looks have to do.
    if (Node n = describe(focus.p, 0); true) {
        int place = -1;
        std::vector<int> looks;
        const std::wstring name = withoutKey(n);
        for (size_t i = 1; i < list.size(); i++) {
            const Node& o = list[i];
            if (o.type != n.type || withoutKey(o) != name || o.className != n.className || o.automationId != n.automationId) continue;
            if (EqualRect(&o.rect, &n.rect)) place = int(i);
            if (wide(o.rect) == wide(n.rect) && high(o.rect) == high(n.rect)) looks.push_back(int(i));
        }
        if (place >= 0 && (key.empty() || restless_)) return place;
        // Where ids stay, a new id can be another control, for example in the next palette that opened. So the same question is asked again.
        bool stays = false;
        if (!looks.empty() && !key.empty()) {
            auto again = this->focus();
            stays = !again || id(again.p) == key;
            restless_ |= !stays;
        }
        if (stays) {
            if (const int old = madeAnew(focus.p, looks, place, list); old >= 0) {
                index_.emplace(std::move(key), old);
                return old;
            }
        } else if (place >= 0) return place;
        // The same thing after the page has scrolled.
        else if (looks.size() == 1 && !n.name.empty()) return looks[0];
    }
    Com<IUIAutomationElement> e;
    walker_->GetParentElement(focus.p, e.put());
    for (int up = 0; e && up < 60; up++) {
        alive();
        auto it = index_.find(id(e.p));
        if (it != index_.end()) {
            CONTROLTYPEID t = list[size_t(it->second)].type;
            if (t == UIA_ListControlTypeId || t == UIA_TreeControlTypeId || t == UIA_TreeItemControlTypeId || t == UIA_DataGridControlTypeId || t == UIA_TableControlTypeId ||
                t == UIA_ComboBoxControlTypeId || t == UIA_EditControlTypeId) return it->second;
            list.push_back(describe(focus.p, it->second));
            if (!key.empty()) index_.emplace(std::move(key), int(list.size()) - 1);
            return int(list.size()) - 1;
        }
        Com<IUIAutomationElement> parent;
        walker_->GetParentElement(e.p, parent.put());
        e = std::move(parent);
    }
    return -2;
}

int Tree::press(HWND w, const std::wstring& name) {
    Com<IUIAutomationElement> root;
    if (FAILED(ui_->ElementFromHandle(w, root.put())) || !root) return 0;
    VARIANT v;
    v.vt = VT_BSTR;
    v.bstrVal = SysAllocStringLen(name.data(), UINT(name.size()));
    Com<IUIAutomationCondition> named;
    ui_->CreatePropertyCondition(UIA_NamePropertyId, v, named.put());
    SysFreeString(v.bstrVal);
    Com<IUIAutomationElementArray> list;
    if (!named || FAILED(root->FindAll(TreeScope_Descendants, named.p, list.put())) || !list) return 0;
    int count = 0;
    list->get_Length(&count);
    std::vector<Com<IUIAutomationElement>> plain, inDialog;
    for (int i = 0; i < count; i++) {
        alive();
        Com<IUIAutomationElement> e;
        CONTROLTYPEID type = 0;
        BOOL enabled = FALSE, hidden = TRUE;
        if (FAILED(list->GetElement(i, e.put())) || !e) continue;
        e->get_CurrentControlType(&type);
        e->get_CurrentIsEnabled(&enabled);
        e->get_CurrentIsOffscreen(&hidden);
        if ((type != UIA_ButtonControlTypeId && type != UIA_HyperlinkControlTypeId && type != UIA_SplitButtonControlTypeId) || !enabled || hidden) continue;
        alive();
        BSTR b = nullptr;
        HRESULT hr = e->get_CurrentClassName(&b);
        bool frame = take(hr, b) == L"WinCaptionButton", dialog = false;  // the buttons of the window itself
        Com<IUIAutomationElement> up;
        walker_->GetParentElement(e.p, up.put());
        for (int k = 0; up && k < 60; k++) {
            alive();
            BOOL top = FALSE;
            ui_->CompareElements(up.p, root.p, &top);
            if (top) break;
            CONTROLTYPEID t = 0;
            up->get_CurrentControlType(&t);
            frame |= t == UIA_TitleBarControlTypeId;
            dialog |= t == UIA_WindowControlTypeId;
            Com<IUIAutomationElement> next;
            walker_->GetParentElement(up.p, next.put());
            up = std::move(next);
        }
        if (!frame) (dialog ? inDialog : plain).push_back(std::move(e));
    }
    auto& found = inDialog.empty() ? plain : inDialog;
    if (found.empty()) return 0;
    if (found.size() > 1) return -1;
    Com<IUIAutomationInvokePattern> button;
    if (FAILED(found[0]->GetCurrentPatternAs(UIA_InvokePatternId, IID_IUIAutomationInvokePattern, reinterpret_cast<void**>(button.put()))) || !button) return -1;
    return SUCCEEDED(button->Invoke()) ? 1 : -1;
}

std::optional<RECT> Tree::focusedRect() {
    Com<IUIAutomationElement> e = focus();
    alive();
    RECT r{};
    if (!e || FAILED(e->get_CurrentBoundingRectangle(&r)) || r.right <= r.left || r.bottom <= r.top) return {};
    return r;
}

std::optional<int> Tree::focusedTextLength() {
    Com<IUIAutomationElement> e = focus();
    if (!e) return std::nullopt;
    alive();
    Com<IUIAutomationTextPattern> text;
    if (SUCCEEDED(e->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern, reinterpret_cast<void**>(text.put()))) && text) {
        Com<IUIAutomationTextRange> all;
        BSTR b = nullptr;
        if (SUCCEEDED(text->get_DocumentRange(all.put())) && all) { HRESULT hr = all->GetText(1000000, &b); if (SUCCEEDED(hr)) return int(take(hr, b).size()); }
    }
    alive();
    Com<IUIAutomationValuePattern> value;
    if (SUCCEEDED(e->GetCurrentPatternAs(UIA_ValuePatternId, IID_IUIAutomationValuePattern, reinterpret_cast<void**>(value.put()))) && value) {
        BSTR b = nullptr;
        HRESULT hr = value->get_CurrentValue(&b);
        if (SUCCEEDED(hr)) return int(take(hr, b).size());
    }
    alive();
    UIA_HWND h = nullptr;
    e->get_CurrentNativeWindowHandle(&h);
    DWORD_PTR n = 0;
    if (h && SendMessageTimeoutW(static_cast<HWND>(h), WM_GETTEXTLENGTH, 0, 0, SMTO_ABORTIFHUNG, 500, &n)) return int(n);
    return std::nullopt;
}

}
