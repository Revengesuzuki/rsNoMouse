// SPDX-License-Identifier: GPL-3.0-or-later
// What lies below win/screen.cpp, made up: windows, menus, a screen, processes and UI Automation.
// One test program holds it once, tests/screen_test.cpp or tests/whole_test.cpp.
#pragma once
#include "../../win/screen.h"

#include <commctrl.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <utility>

// What UI Automation knows about one control.
struct Thing {
    CONTROLTYPEID type = UIA_PaneControlTypeId;
    std::wstring name, className, automationId, framework = L"Win32", accessKey, shortcut, help, tip;
    RECT rect{};
    bool enabled = true, offscreen = false, focusable = false, control = true, invoke = false, expands = false, value = false, readOnly = false;
    bool restless = false;              // another id with every question
    bool claims = false;                // says that it has the focus
    std::optional<std::wstring> text, held; // of the text pattern and the value pattern
    std::set<PROPERTYID> silent;        // no answer to these
    bool refuses = false;               // does not let itself be pressed
    int place = 0;                      // child id of MSAA
    HWND window = nullptr;
    int id = 0, pressed = 0;
    Thing* parent = nullptr;
    std::vector<Thing*> kids;
};
struct HMENU__ {
    struct Line { std::wstring text; UINT id = 0; HMENU below = nullptr; UINT state = 0; };
    std::vector<Line> lines;
};
struct HWND__ {
    std::wstring title, name;
    LONG_PTR style = WS_VISIBLE, ex = 0;
    RECT rect{0, 0, 400, 300};
    LONG frame = 0;                     // the inside starts this far below the top
    HWND parent = nullptr;
    std::vector<HWND> kids;             // the top one first
    DWORD process = 10;
    int id = 0;
    bool minimized = false, open = true, deaf = false;
    HWND popup = nullptr;
    HMENU menu = nullptr;
    std::map<UINT, DWORD_PTR> answers;
    int asked = 0;                      // messages it got
    std::map<UINT, int> places;         // a toolbar: which button sends the command
    Thing* thing = nullptr;
};

namespace {

// Another thread may look at the clock while the walk goes on.
struct Clock {
    std::atomic<ULONGLONG> ms{1000};
    Clock& operator=(const Clock& c) { ms = c.ms.load(); return *this; }
    Clock& operator+=(DWORD more) { ms += more; return *this; }
    operator ULONGLONG() const { return ms; }
};
struct Process { bool inJob = true, opens = true, tells = true; DWORD level = 0x2000; };
struct Desk {
    Clock now;
    ULONGLONG silence = 0;              // the longest time without a sign of life
    DWORD slow = 0;                     // the program takes this long for an answer
    HWND front = nullptr;
    std::function<int(HWND)> asks;      // for the front: 0 refused, 1 granted, 2 Windows says yes and does nothing
    Thing* focus = nullptr;
    bool automation = true;
    int handles = 0, strings = 0, elements = 0, drawing = 0; // that nobody has given back
    std::deque<HWND__> windows;
    std::deque<Thing> things;
    std::deque<HMENU__> menus;
    std::vector<HWND> top;              // the top one first
    std::map<DWORD, Process> processes{{1, {false, true, true, 0x2000}}, {10, {}}};
    DWORD error = 0;                    // why a program does not start
    bool job = true, joins = true, killed = false, ended = false, resumed = false;
    DWORD dying = 0;                    // so many looks the processes of the job take to end, once somebody ends them
    std::wstring line, file;
    std::set<std::wstring> files{L"C:\\here\\program.exe"}, folders;     // whole paths, small letters
    std::wstring path;
    std::vector<INPUT> keys;
    std::vector<ULONGLONG> sent;
    std::function<DWORD(int, int)> pixel = [](int x, int y) { return DWORD(x + y * 1000); };
    std::function<void()> onAnswer, onSleep;
    std::function<void(const INPUT*, UINT)> onInput; // the program gets the keys
};
Desk desk;

void pass(DWORD ms) { desk.now += ms; desk.silence = std::max(desk.silence, screen::quietFor()); }
void answer() { pass(desk.slow); if (desk.onAnswer) desk.onAnswer(); }

Thing* thing(CONTROLTYPEID type, std::wstring name, Thing* parent) {
    Thing* t = &desk.things.emplace_back();
    t->type = type;
    t->name = std::move(name);
    t->id = int(desk.things.size());
    t->parent = parent;
    const LONG y = LONG(desk.things.size() % 20) * 20;
    t->rect = {10, y, 100, y + 15};
    if (parent) parent->kids.push_back(t);
    return t;
}
HWND__ ground;                          // the desktop, the parent of every window without one
HWND window(std::wstring name, HWND parent, LONG_PTR style = 0) {
    HWND w = &desk.windows.emplace_back();
    w->name = std::move(name);
    w->style |= style | (parent ? LONG_PTR(WS_CHILD) : 0);
    w->parent = parent;
    w->process = parent ? parent->process : 10;
    (parent ? parent->kids : desk.top).push_back(w);
    return w;
}
// A child window that UI Automation shows as a control. Without a parent there it knows it only when it is asked.
[[maybe_unused]] HWND control(HWND parent, CONTROLTYPEID type, std::wstring title, LONG_PTR style, Thing* under) {
    HWND w = window(L"Button", parent, style);
    w->title = title;
    w->thing = thing(type, std::move(title), under);
    w->thing->window = w;
    w->rect = w->thing->rect;
    return w;
}
HWND start() {
    desk = {};
    HWND w = window(L"Main", nullptr);
    w->title = L"Main";
    w->thing = thing(UIA_WindowControlTypeId, L"Main", nullptr);
    w->thing->window = w;
    w->thing->rect = w->rect;
    screen::alive();
    return desk.front = w;
}
struct Reader {
    screen::Tree tree;
    std::vector<screen::Node> nodes;
    bool whole = false;
    std::string error;
    explicit Reader(HWND w) { if (tree.open(error)) whole = tree.read(w, nodes); }
    int find(const std::wstring& name) const { for (size_t i = 0; i < nodes.size(); i++) if (nodes[i].name == name) return int(i); return -1; }
    const screen::Node& operator[](const std::wstring& name) const { static const screen::Node none; const int i = find(name); return i < 0 ? none : nodes[size_t(i)]; }
};
[[maybe_unused]] bool clean() { return desk.handles == 0 && desk.strings == 0 && desk.elements == 0 && desk.drawing == 0; }

constexpr HRESULT ok = 0, failed = -1;
HRESULT text(BSTR* out, const std::wstring& s) { *out = s.empty() ? nullptr : SysAllocStringLen(s.data(), UINT(s.size())); return ok; }

template <class I> struct Counted : I {
    unsigned refs = 1;
    Counted() { desk.elements++; }
    virtual ~Counted() { desk.elements--; }
    unsigned Release() override { const unsigned left = --refs; if (!left) delete this; return left; }
};
struct Wants final : Counted<IUIAutomationCacheRequest> {
    std::vector<PROPERTYID> list;
    HRESULT AddProperty(PROPERTYID p) override { list.push_back(p); return ok; }
};
struct Condition final : Counted<IUIAutomationCondition> { PROPERTYID property = 0; std::wstring name; };

struct Element;
struct Array final : Counted<IUIAutomationElementArray> {
    std::vector<Thing*> list;
    std::vector<PROPERTYID> cached;
    HRESULT get_Length(int* n) override { *n = int(list.size()); return ok; }
    HRESULT GetElement(int i, IUIAutomationElement** e) override;
};
struct Presser final : Counted<IUIAutomationInvokePattern> { Thing* t; explicit Presser(Thing* x) : t(x) {} HRESULT Invoke() override { answer(); t->pressed++; return t->refuses ? failed : ok; } };
struct Range final : Counted<IUIAutomationTextRange> { Thing* t; explicit Range(Thing* x) : t(x) {} HRESULT GetText(int most, BSTR* s) override { answer(); return ::text(s, t->text->substr(0, size_t(most))); } };
struct Text final : Counted<IUIAutomationTextPattern> { Thing* t; explicit Text(Thing* x) : t(x) {} HRESULT get_DocumentRange(IUIAutomationTextRange** out) override { answer(); *out = new Range(t); return ok; } };
struct Value final : Counted<IUIAutomationValuePattern> { Thing* t; explicit Value(Thing* x) : t(x) {} HRESULT get_CurrentValue(BSTR* s) override { answer(); return ::text(s, *t->held); } };

struct Element final : Counted<IUIAutomationElement> {
    Thing* t;
    std::vector<PROPERTYID> cached;     // the rest fails, as it does on Windows
    Element(Thing* x, std::vector<PROPERTYID> c) : t(x), cached(std::move(c)) {}
    bool has(PROPERTYID p) const { return std::count(cached.begin(), cached.end(), p) != 0 && !t->silent.count(p); }
    template <class T, class V> HRESULT give(PROPERTYID p, T* out, V v) const { if (!has(p)) return failed; *out = T(v); return ok; }
    HRESULT give(PROPERTYID p, BSTR* out, const std::wstring& s) const { return has(p) ? ::text(out, s) : failed; }
    HRESULT GetRuntimeId(SAFEARRAY** id) override;
    HRESULT get_CachedName(BSTR* s) override { return give(UIA_NamePropertyId, s, t->name); }
    HRESULT get_CachedClassName(BSTR* s) override { return give(UIA_ClassNamePropertyId, s, t->className); }
    HRESULT get_CachedAutomationId(BSTR* s) override { return give(UIA_AutomationIdPropertyId, s, t->automationId); }
    HRESULT get_CachedFrameworkId(BSTR* s) override { return give(UIA_FrameworkIdPropertyId, s, t->framework); }
    HRESULT get_CachedAccessKey(BSTR* s) override { return give(UIA_AccessKeyPropertyId, s, t->accessKey); }
    HRESULT get_CachedAcceleratorKey(BSTR* s) override { return give(UIA_AcceleratorKeyPropertyId, s, t->shortcut); }
    HRESULT get_CachedHelpText(BSTR* s) override { return give(UIA_HelpTextPropertyId, s, t->help); }
    HRESULT get_CachedControlType(CONTROLTYPEID* x) override { return give(UIA_ControlTypePropertyId, x, t->type); }
    HRESULT get_CurrentBoundingRectangle(RECT* r) override { return give(UIA_BoundingRectanglePropertyId, r, t->rect); }
    HRESULT get_CachedBoundingRectangle(RECT* r) override { return give(UIA_BoundingRectanglePropertyId, r, t->rect); }
    HRESULT get_CachedIsEnabled(BOOL* b) override { return give(UIA_IsEnabledPropertyId, b, t->enabled); }
    HRESULT get_CachedIsOffscreen(BOOL* b) override { return give(UIA_IsOffscreenPropertyId, b, t->offscreen); }
    HRESULT get_CachedIsKeyboardFocusable(BOOL* b) override { return give(UIA_IsKeyboardFocusablePropertyId, b, t->focusable); }
    HRESULT get_CachedIsControlElement(BOOL* b) override { return give(UIA_IsControlElementPropertyId, b, t->control); }
    HRESULT get_CachedNativeWindowHandle(UIA_HWND* w) override { return give(UIA_NativeWindowHandlePropertyId, w, t->window); }
    HRESULT GetCachedPropertyValue(PROPERTYID p, VARIANT* v) override {
        if (!has(p)) return failed;
        if (p == 30159) { if (!t->tip.empty()) { v->vt = VT_BSTR; ::text(&v->bstrVal, t->tip); } return ok; }
        v->vt = VT_BOOL;
        const bool yes = p == UIA_IsInvokePatternAvailablePropertyId ? t->invoke : p == UIA_IsExpandCollapsePatternAvailablePropertyId ? t->expands :
            p == UIA_IsValuePatternAvailablePropertyId ? t->value : p == UIA_ValueIsReadOnlyPropertyId && t->readOnly;
        v->boolVal = yes ? VARIANT_TRUE : VARIANT_FALSE;
        return ok;
    }
    HRESULT GetCurrentPropertyValue(PROPERTYID p, VARIANT* v) override { answer(); if (p != UIA_LegacyIAccessibleChildIdPropertyId) return failed; v->vt = VT_I4; v->lVal = t->place; return ok; }
    HRESULT get_CurrentClassName(BSTR* s) override { answer(); return ::text(s, t->className); }
    HRESULT get_CurrentControlType(CONTROLTYPEID* x) override { answer(); *x = t->type; return ok; }
    HRESULT get_CurrentIsEnabled(BOOL* b) override { answer(); *b = t->enabled; return ok; }
    HRESULT get_CurrentIsOffscreen(BOOL* b) override { answer(); *b = t->offscreen; return ok; }
    HRESULT get_CurrentNativeWindowHandle(UIA_HWND* w) override { answer(); *w = t->window; return ok; }
    HRESULT GetCurrentPatternAs(PATTERNID p, REFIID, void** out) override {
        answer();
        if (p == UIA_InvokePatternId && t->invoke) *out = static_cast<IUIAutomationInvokePattern*>(new Presser(t));
        if (p == UIA_TextPatternId && t->text) *out = static_cast<IUIAutomationTextPattern*>(new Text(t));
        if (p == UIA_ValuePatternId && t->held) *out = static_cast<IUIAutomationValuePattern*>(new Value(t));
        return ok;                      // without the pattern Windows says yes and hands out nothing
    }
    void below(const Thing* from, const Condition& c, std::vector<Thing*>& out) const {
        for (Thing* k : from->kids) { if (c.property == UIA_HasKeyboardFocusPropertyId ? k->claims : k->name == c.name) out.push_back(k); below(k, c, out); }
    }
    HRESULT FindAll(TreeScope, IUIAutomationCondition* c, IUIAutomationElementArray** out) override { return FindAllBuildCache(TreeScope_Descendants, c, nullptr, out); }
    HRESULT FindAllBuildCache(TreeScope, IUIAutomationCondition* c, IUIAutomationCacheRequest* wants, IUIAutomationElementArray** out) override {
        answer();
        auto* a = new Array;
        if (wants) a->cached = static_cast<Wants*>(wants)->list;
        below(t, *static_cast<Condition*>(c), a->list);
        *out = a;
        return ok;
    }
};
HRESULT Array::GetElement(int i, IUIAutomationElement** e) { *e = new Element(list[size_t(i)], cached); return ok; }
HRESULT hand(Thing* t, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) {
    answer();
    *out = t ? new Element(t, wants ? static_cast<Wants*>(wants)->list : std::vector<PROPERTYID>{}) : nullptr;
    return ok;
}
Thing* of(IUIAutomationElement* e) { return static_cast<Element*>(e)->t; }
struct Walker final : Counted<IUIAutomationTreeWalker> {
    HRESULT GetFirstChildElementBuildCache(IUIAutomationElement* e, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) override { return hand(of(e)->kids.empty() ? nullptr : of(e)->kids[0], wants, out); }
    HRESULT GetNextSiblingElementBuildCache(IUIAutomationElement* e, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) override {
        const auto& all = of(e)->parent->kids;
        const auto next = std::find(all.begin(), all.end(), of(e)) + 1;
        return hand(next == all.end() ? nullptr : *next, wants, out);
    }
    HRESULT GetParentElement(IUIAutomationElement* e, IUIAutomationElement** out) override { return hand(of(e)->parent, nullptr, out); }
};
struct Automation final : Counted<IUIAutomation> {
    HRESULT CreateCacheRequest(IUIAutomationCacheRequest** out) override { *out = new Wants; return ok; }
    HRESULT get_ControlViewWalker(IUIAutomationTreeWalker** out) override { *out = new Walker; return ok; }
    HRESULT ElementFromHandle(UIA_HWND w, IUIAutomationElement** out) override { return ElementFromHandleBuildCache(w, nullptr, out); }
    HRESULT ElementFromHandleBuildCache(UIA_HWND w, IUIAutomationCacheRequest* wants, IUIAutomationElement** out) override {
        Thing* t = static_cast<HWND>(w)->thing;
        if (!static_cast<HWND>(w)->open || !t) { answer(); return failed; }
        return hand(t, wants, out);
    }
    HRESULT GetFocusedElementBuildCache(IUIAutomationCacheRequest* wants, IUIAutomationElement** out) override { return hand(desk.focus, wants, out); }
    HRESULT CreatePropertyCondition(PROPERTYID p, VARIANT v, IUIAutomationCondition** out) override {
        if (p == UIA_NamePropertyId ? v.vt != VT_BSTR : v.vt != VT_BOOL || v.boolVal != VARIANT_TRUE) return failed;
        auto* c = new Condition;
        c->property = p;
        if (p == UIA_NamePropertyId) c->name.assign(v.bstrVal, SysStringLen(v.bstrVal));
        *out = c;
        return ok;
    }
    HRESULT CompareElements(IUIAutomationElement* a, IUIAutomationElement* b, BOOL* same) override { *same = of(a) == of(b); return ok; }
};

HWND under(HWND w, POINT p) {
    if (!(w->style & WS_VISIBLE) || (w->style & WS_DISABLED) || p.x < w->rect.left || p.x >= w->rect.right || p.y < w->rect.top || p.y >= w->rect.bottom) return nullptr;
    for (HWND k : w->kids) if (HWND found = under(k, p)) return found;
    return w;
}
struct Handle { enum { Job, Program, Thread, Token } kind; DWORD process; };

}

struct SAFEARRAY { std::vector<int> values; };
HRESULT Element::GetRuntimeId(SAFEARRAY** id) {
    static int fresh = 100000;
    if (t->id == 0) return failed;
    desk.strings++;
    *id = new SAFEARRAY{{42, t->restless ? fresh++ : t->id}};
    return ok;
}
HRESULT SafeArrayGetLBound(SAFEARRAY*, UINT, LONG* n) { *n = 0; return ok; }
HRESULT SafeArrayGetUBound(SAFEARRAY* a, UINT, LONG* n) { *n = LONG(a->values.size()) - 1; return ok; }
HRESULT SafeArrayGetElement(SAFEARRAY* a, LONG* i, void* out) { *static_cast<int*>(out) = a->values.at(size_t(*i)); return ok; }
HRESULT SafeArrayDestroy(SAFEARRAY* a) { desk.strings--; delete a; return ok; }

// The length stands in front of the text, as on Windows.
BSTR SysAllocStringLen(const wchar_t* s, UINT n) {
    desk.strings++;
    auto* p = static_cast<wchar_t*>(std::malloc((n + 2) * sizeof(wchar_t)));
    p[0] = wchar_t(n);
    std::copy(s, s + n, p + 1);
    p[n + 1] = 0;
    return p + 1;
}
UINT SysStringLen(BSTR s) { return s ? UINT(s[-1]) : 0; }
void SysFreeString(BSTR s) { if (s) { desk.strings--; std::free(s - 1); } }
void VariantInit(VARIANT* v) { *v = {}; }
HRESULT VariantClear(VARIANT* v) { if (v->vt == VT_BSTR) SysFreeString(v->bstrVal); *v = {}; return ok; }
HRESULT CoCreateInstance(int, void*, DWORD, int, void** out) { if (!desk.automation) return failed; *out = static_cast<IUIAutomation*>(new Automation); return ok; }

void Sleep(DWORD ms) { pass(ms); if (desk.onSleep) desk.onSleep(); }
ULONGLONG GetTickCount64() { return desk.now; }
HWND GetForegroundWindow() { return desk.front; }
BOOL SetForegroundWindow(HWND w) {
    const int yes = !w->open ? 0 : desk.asks ? desk.asks(w) : 1;
    if (yes == 1) desk.front = w;
    return yes != 0;
}
BOOL IsWindow(HWND w) { return w && w->open; }
BOOL IsWindowVisible(HWND w) { for (; w; w = w->parent) if (!w->open || !(w->style & WS_VISIBLE)) return 0; return 1; }
BOOL IsWindowEnabled(HWND w) { return !(w->style & WS_DISABLED); }
BOOL IsIconic(HWND w) { return w->minimized; }
BOOL GetWindowRect(HWND w, RECT* r) { if (!w->open) return 0; *r = w->rect; return 1; }
DWORD GetWindowThreadProcessId(HWND w, DWORD* process) { if (!w || !w->open) return 0; if (process) *process = w->process; return 1; }
int WideCharToMultiByte(UINT, DWORD, const wchar_t* from, int, char* to, int, const char*, BOOL*) { int n = 0; do if (to) to[n] = char(from[n]); while (from[n++]); return n; }

DWORD GetLastError() { return desk.error; }
HANDLE CreateJobObjectW(void*, const wchar_t*) { if (!desk.job) return nullptr; desk.handles++; return new Handle{Handle::Job, 0}; }
BOOL SetInformationJobObject(HANDLE, int, void* info, DWORD) { return static_cast<JOBOBJECT_EXTENDED_LIMIT_INFORMATION*>(info)->BasicLimitInformation.LimitFlags == JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; }
BOOL AssignProcessToJobObject(HANDLE, HANDLE) { return desk.joins; }
BOOL TerminateJobObject(HANDLE, UINT) { desk.killed = true; return 1; }
BOOL QueryInformationJobObject(HANDLE, int what, void* info, DWORD, DWORD*) { if (what != JobObjectBasicAccountingInformation) return 0; static_cast<JOBOBJECT_BASIC_ACCOUNTING_INFORMATION*>(info)->ActiveProcesses = desk.killed && !desk.dying ? 0 : 2; if (desk.killed && desk.dying) desk.dying--; return 1; }
BOOL TerminateProcess(HANDLE, UINT) { desk.ended = true; return 1; }
BOOL IsProcessInJob(HANDLE h, HANDLE, BOOL* in) { *in = desk.processes[static_cast<Handle*>(h)->process].inJob; return 1; }
std::wstring small(std::wstring s) { for (wchar_t& c : s) c = c == L'/' ? L'\\' : c >= L'A' && c <= L'Z' && &c != &s[0] ? wchar_t(c + 32) : c; return s; }
// The current folder is C:\here.
std::wstring wholePath(const std::wstring& p) { return p.size() > 1 && p[1] == L':' ? p : L"C:\\here\\" + (p.starts_with(L".\\") || p.starts_with(L"./") ? p.substr(2) : p); }
template <class N> N give(const std::wstring& s, wchar_t* out, N size) { if (size <= s.size()) return N(s.size() + 1); std::copy(s.c_str(), s.c_str() + s.size() + 1, out); return N(s.size()); }
DWORD GetFileAttributesW(const wchar_t* path) { const std::wstring p = small(wholePath(path)); return desk.files.count(p) ? 0x20 : desk.folders.count(p) ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES; }
DWORD GetFullPathNameW(const wchar_t* path, DWORD size, wchar_t* out, wchar_t**) { return give<DWORD>(wholePath(path), out, size); }
UINT GetSystemDirectoryW(wchar_t* out, UINT size) { return give<UINT>(L"C:\\Windows\\system32", out, size); }
UINT GetWindowsDirectoryW(wchar_t* out, UINT size) { return give<UINT>(L"C:\\Windows", out, size); }
DWORD GetEnvironmentVariableW(const wchar_t* name, wchar_t* out, DWORD size) { return std::wstring(name) != L"PATH" || desk.path.empty() ? 0 : give<DWORD>(desk.path, out, size); }
int CompareStringOrdinal(const wchar_t* a, int, const wchar_t* b, int, BOOL) { return small(a) == small(b) ? CSTR_EQUAL : 1; }
BOOL CreateProcessW(const wchar_t* file, wchar_t* line, void*, void*, BOOL, DWORD flags, void*, const wchar_t*, STARTUPINFOW* si, PROCESS_INFORMATION* pi) {
    desk.file = file ? file : L"";
    desk.line = line;
    if (desk.error || flags != CREATE_SUSPENDED || si->cb != sizeof *si) return 0;
    desk.handles += 2;
    *pi = {new Handle{Handle::Program, 10}, new Handle{Handle::Thread, 10}};
    return 1;
}
DWORD ResumeThread(HANDLE h) { desk.resumed = static_cast<Handle*>(h)->kind == Handle::Thread; return 1; }
BOOL CloseHandle(HANDLE h) { desk.handles--; delete static_cast<Handle*>(h); return 1; }
HANDLE OpenProcess(DWORD, BOOL, DWORD process) { if (!process || !desk.processes[process].opens) return nullptr; desk.handles++; return new Handle{Handle::Program, process}; }
HANDLE GetCurrentProcess() { static Handle us{Handle::Program, 1}; return &us; }
BOOL OpenProcessToken(HANDLE h, DWORD, HANDLE* token) {
    const DWORD process = static_cast<Handle*>(h)->process;
    if (!desk.processes[process].tells) return 0;
    desk.handles++;
    *token = new Handle{Handle::Token, process};
    return 1;
}
BOOL GetTokenInformation(HANDLE h, int what, void* out, DWORD, DWORD*) { if (what != TokenIntegrityLevel) return 0; static_cast<TOKEN_MANDATORY_LABEL*>(out)->Label.Sid = &desk.processes[static_cast<Handle*>(h)->process]; return 1; }
BYTE* GetSidSubAuthorityCount(PSID) { static BYTE one = 1; return &one; }
DWORD* GetSidSubAuthority(PSID sid, DWORD i) { static DWORD none = 0; return i ? &none : &static_cast<Process*>(sid)->level; }

BOOL EnumWindows(BOOL (*each)(HWND, LPARAM), LPARAM p) { for (HWND w : desk.top) if (w->open && !each(w, p)) return 0; return 1; }
BOOL EnumChildWindows(HWND top, BOOL (*each)(HWND, LPARAM), LPARAM p) { for (HWND w : top->kids) if (!each(w, p) || !EnumChildWindows(w, each, p)) return 0; return 1; }
HWND GetLastActivePopup(HWND w) { return w->popup ? w->popup : w; }
HWND GetAncestor(HWND w, UINT which) { if (which == GA_PARENT) return w == &ground ? nullptr : w->parent ? w->parent : &ground; while (w->parent) w = w->parent; return w; }
HWND GetWindow(HWND w, UINT which) {
    const std::vector<HWND>& list = which == GW_CHILD ? (w == &ground ? desk.top : w->kids) : w->parent ? w->parent->kids : desk.top;
    const auto at = which == GW_CHILD ? list.begin() : std::find(list.begin(), list.end(), w) + 1;
    return at == list.end() ? nullptr : *at;
}
HWND WindowFromPoint(POINT p) { for (HWND w : desk.top) if (HWND found = under(w, p)) return found; return nullptr; }
HWND FindWindowExW(HWND, HWND after, const wchar_t* name, const wchar_t*) {
    auto from = after ? std::find(desk.top.begin(), desk.top.end(), after) + 1 : desk.top.begin();
    from = std::find_if(from, desk.top.end(), [&](HWND w) { return w->name == name; });
    return from == desk.top.end() ? nullptr : *from;
}
BOOL IsChild(HWND parent, HWND w) { while (w->parent) if ((w = w->parent) == parent) return 1; return 0; }
int GetDlgCtrlID(HWND w) { return w->id; }
LONG_PTR GetWindowLongPtrW(HWND w, int which) { return which == GWL_STYLE ? w->style : w->ex; }
LONG_PTR SendMessageTimeoutW(HWND w, UINT message, WPARAM wp, LPARAM lp, UINT, UINT, DWORD_PTR* out) {
    answer();
    if (!w) return 0;
    w->asked++;
    if (w->deaf || !w->open) return 0;
    if (message == WM_GETTEXT) { std::wcsncpy(reinterpret_cast<wchar_t*>(lp), w->title.c_str(), wp - 1); return 1; }
    *out = message == TB_COMMANDTOINDEX ? DWORD_PTR(w->places.count(UINT(wp)) ? w->places[UINT(wp)] : -1) : w->answers[message];
    return 1;
}
HWND CreateWindowExW(DWORD ex, const wchar_t* name, const wchar_t*, DWORD style, int x, int y, int w, int h, HWND, HMENU, void*, void*) {
    HWND own = window(name, nullptr, style);
    own->ex = ex;
    own->process = 1;
    own->rect = {x, y, x + w, y + h};
    return own;
}
BOOL DestroyWindow(HWND w) { w->open = false; if (desk.front == w) desk.front = nullptr; return 1; }
BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT) { return 0; }
LONG_PTR DispatchMessageW(const MSG*) { return 0; }
BOOL GetClientRect(HWND w, RECT* r) { if (!w->open) return 0; *r = {0, 0, w->rect.right - w->rect.left, w->rect.bottom - w->rect.top - w->frame}; return 1; }
BOOL ClientToScreen(HWND w, POINT* p) { p->x += w->rect.left; p->y += w->rect.top + w->frame; return 1; }
BOOL EqualRect(const RECT* a, const RECT* b) { return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom; }
// Latin, Greek and Russian letters are enough here. The C library knows no others than the first without a locale.
wchar_t* CharUpperW(wchar_t* c) {
    auto u = reinterpret_cast<std::uintptr_t>(c);
    if ((u >= 'a' && u <= 'z') || (u >= 0xE0 && u <= 0xFE && u != 0xF7) || (u >= 0x3B1 && u <= 0x3C9 && u != 0x3C2) || (u >= 0x430 && u <= 0x44F)) u -= 32;
    return reinterpret_cast<wchar_t*>(u);
}

HMENU GetMenu(HWND w) { return w->menu; }
HMENU GetSubMenu(HMENU m, int i) { return m->lines[size_t(i)].below; }
int GetMenuItemCount(HMENU m) { return int(m->lines.size()); }
int GetMenuStringW(HMENU m, UINT i, wchar_t* to, int size, UINT) { std::wcsncpy(to, m->lines[i].text.c_str(), size_t(size) - 1); return 1; }
UINT GetMenuState(HMENU m, UINT i, UINT) { const auto& l = m->lines[i]; return l.below ? UINT(l.below->lines.size() << 8) : l.state; } // the number of entries stands there
UINT GetMenuItemID(HMENU m, int i) { const auto& l = m->lines[size_t(i)]; return l.below ? UINT(-1) : l.id; }

struct HBITMAP__ { int w, h; std::vector<DWORD> bits; };
struct HDC__ { bool screen; HBITMAP map; };
HDC GetDC(HWND) { desk.drawing++; return new HDC__{true, nullptr}; }
int ReleaseDC(HWND, HDC dc) { desk.drawing--; delete dc; return 1; }
HDC CreateCompatibleDC(HDC) { desk.drawing++; return new HDC__{false, nullptr}; }
BOOL DeleteDC(HDC dc) { desk.drawing--; delete dc; return 1; }
HBITMAP CreateDIBSection(HDC, const BITMAPINFO* info, UINT, void** bits, HANDLE, DWORD) {
    const auto& h = info->bmiHeader;
    if (h.biSize != sizeof h || h.biBitCount != 32 || h.biPlanes != 1 || h.biHeight >= 0) return nullptr; // a positive height would be upside down
    desk.drawing++;
    auto* map = new HBITMAP__{h.biWidth, -h.biHeight, std::vector<DWORD>(size_t(h.biWidth) * size_t(-h.biHeight))};
    *bits = map->bits.data();
    return map;
}
HGDIOBJ SelectObject(HDC dc, HGDIOBJ o) { return std::exchange(dc->map, static_cast<HBITMAP>(o)); }
BOOL DeleteObject(HGDIOBJ o) { desk.drawing--; delete static_cast<HBITMAP>(o); return 1; }
BOOL BitBlt(HDC to, int, int, int w, int h, HDC from, int fx, int fy, DWORD) {
    if (!from->screen || !desk.pixel) return 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) to->map->bits[size_t(y * w + x)] = desk.pixel(fx + x, fy + y);
    return 1;
}
BOOL GdiFlush() { return 1; }
std::atomic<bool> ended{false};         // the thread of a walk
void CoUninitialize() { ended = true; }
UINT SendInput(UINT n, INPUT* in, int) { desk.keys.insert(desk.keys.end(), in, in + n); desk.sent.push_back(desk.now); if (desk.onInput) desk.onInput(in, n); return n; }
UINT MapVirtualKeyW(UINT code, UINT) { return code + 100; }
