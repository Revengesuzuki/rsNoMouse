// SPDX-License-Identifier: GPL-3.0-or-later
// win/screen.cpp on Linux. Everything below it is made up here: windows, menus, a screen, processes and
// UI Automation. So these tests say what the file makes of the answers, and nothing about Windows.
#include "../win/screen.h"
#include "check.h"

#include <commctrl.h>

#include <algorithm>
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

struct Process { bool inJob = true, opens = true, tells = true; DWORD level = 0x2000; };
struct Desk {
    ULONGLONG now = 1000, silence = 0;  // the longest time without a sign of life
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
    std::wstring line;
    std::vector<INPUT> keys;
    std::vector<ULONGLONG> sent;
    std::function<DWORD(int, int)> pixel = [](int x, int y) { return DWORD(x + y * 1000); };
    std::function<void()> onAnswer;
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
HWND control(HWND parent, CONTROLTYPEID type, std::wstring title, LONG_PTR style, Thing* under) {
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
bool clean() { return desk.handles == 0 && desk.strings == 0 && desk.elements == 0 && desk.drawing == 0; }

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

void Sleep(DWORD ms) { pass(ms); }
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
DWORD GetWindowThreadProcessId(HWND w, DWORD* process) { if (!w || !w->open) return 0; *process = w->process; return 1; }
int WideCharToMultiByte(UINT, DWORD, const wchar_t* from, int, char* to, int, const char*, BOOL*) { int n = 0; do to[n] = char(from[n]); while (from[n++]); return n; }

DWORD GetLastError() { return desk.error; }
HANDLE CreateJobObjectW(void*, const wchar_t*) { if (!desk.job) return nullptr; desk.handles++; return new Handle{Handle::Job, 0}; }
BOOL SetInformationJobObject(HANDLE, int, void* info, DWORD) { return static_cast<JOBOBJECT_EXTENDED_LIMIT_INFORMATION*>(info)->BasicLimitInformation.LimitFlags == JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; }
BOOL AssignProcessToJobObject(HANDLE, HANDLE) { return desk.joins; }
BOOL TerminateJobObject(HANDLE, UINT) { desk.killed = true; return 1; }
BOOL TerminateProcess(HANDLE, UINT) { desk.ended = true; return 1; }
BOOL IsProcessInJob(HANDLE h, HANDLE, BOOL* in) { *in = desk.processes[static_cast<Handle*>(h)->process].inJob; return 1; }
BOOL CreateProcessW(const wchar_t*, wchar_t* line, void*, void*, BOOL, DWORD flags, void*, const wchar_t*, STARTUPINFOW* si, PROCESS_INFORMATION* pi) {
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
void CoUninitialize() {}
UINT SendInput(UINT n, INPUT* in, int) { desk.keys.insert(desk.keys.end(), in, in + n); desk.sent.push_back(desk.now); return n; }
UINT MapVirtualKeyW(UINT code, UINT) { return code + 100; }

constexpr CONTROLTYPEID button = UIA_ButtonControlTypeId, edit = UIA_EditControlTypeId, pane = UIA_PaneControlTypeId, label = UIA_TextControlTypeId;

TEST("everything UI Automation says about a control arrives") {
    HWND main = start();
    Thing* t = thing(button, L"Save", main->thing);
    t->className = L"class"; t->automationId = L"id"; t->framework = L"Qt"; t->accessKey = L"Alt+S"; t->shortcut = L"Ctrl+S"; t->help = L"help";
    t->enabled = false; t->offscreen = t->focusable = t->invoke = t->expands = true;
    t->rect = {1, 2, 3, 4};
    Thing* box = thing(edit, L"Path", main->thing);
    box->value = box->readOnly = box->expands = true;
    box->tip = L"tip";
    Thing* both = thing(UIA_MenuItemControlTypeId, L"Both", t);
    both->help = L"help";
    both->tip = L"tip";
    both->readOnly = both->value = both->expands = true;
    Thing* same = thing(edit, L"Same", main->thing);
    same->help = same->tip = L"help";
    same->value = true;
    {
        const Reader r(main);
        CHECK(r.whole && r.nodes.size() == 5 && !r.tree.tooMany() && r.nodes[0].parent == -1 && r.nodes[0].window == main && !r.nodes[0].tabStop);
        const screen::Node& n = r[L"Save"];
        CHECK(n.parent == 0 && n.type == button && n.className == L"class" && n.automationId == L"id" && n.framework == L"Qt" && n.accessKey == L"Alt+S" && n.shortcut == L"Ctrl+S" && n.help == L"help");
        CHECK(!n.enabled && n.offscreen && n.focusable && n.clickable && n.popup && !n.readOnly && !n.added && !n.window && !n.tabStop && n.rect.left == 1 && n.rect.bottom == 4 && n.down == -1 && n.up == -1);
        CHECK(r[L"Path"].enabled && !r[L"Path"].offscreen && !r[L"Path"].focusable && !r[L"Path"].clickable && !r[L"Path"].popup && r[L"Path"].readOnly && r[L"Path"].help == L"tip");
        CHECK(r[L"Both"].help == L"help\ntip" && r[L"Both"].parent == r.find(L"Save") && r[L"Both"].popup && !r[L"Both"].readOnly && r[L"Same"].help == L"help" && !r[L"Same"].readOnly);
    }
    CHECK(clean());
    // Where one property has no answer, nothing of the one before it is taken for it.
    for (PROPERTYID none : std::initializer_list<PROPERTYID>{UIA_ClassNamePropertyId, UIA_AutomationIdPropertyId, UIA_FrameworkIdPropertyId, UIA_AccessKeyPropertyId, UIA_AcceleratorKeyPropertyId, UIA_HelpTextPropertyId, 30159, UIA_ValueIsReadOnlyPropertyId}) {
        t->silent = {none};
        const Reader r(main);
        const screen::Node& n = r[L"Save"];
        CHECK((n.className.empty() + n.automationId.empty() + n.framework.empty() + n.accessKey.empty() + n.shortcut.empty() + n.help.empty()) == int(none < 30159 && none != UIA_ValueIsReadOnlyPropertyId));
    }
    CHECK(clean());
    desk.automation = false;
    CHECK(Reader(main).error == "UI Automation is not available");
}

TEST("child windows that take their time are no hanging program") {
    // 40 helper windows that nobody can use, and each question about one takes most of a second.
    HWND main = start();
    for (int i = 0; i < 40; i++) control(main, pane, L"helper", 0, nullptr)->thing->framework = L"Chrome";
    desk.slow = 700;
    const Reader r(main);
    CHECK(desk.silence < 5000);
    // The limit of 15 seconds is there for them as well.
    CHECK(!r.whole && !r.tree.tooMany() && r.nodes.size() == 1 && desk.now < 20000);
}

TEST("a slow program gives a sign of life with every answer") {
    HWND main = start();
    Thing* deep = main->thing;
    for (int i = 0; i < 12; i++) deep = thing(pane, L"p" + std::to_wstring(i), deep);
    Reader r(main);
    // The control that has the focus is new, and so are the ten areas around it.
    for (int i = 0; i < 10; i++) deep = thing(pane, L"new", deep);
    desk.focus = thing(button, L"late", deep);
    desk.focus->text = L"text";
    desk.slow = 3500;
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.focused(r.nodes) == 13 && r[L"late"].parent == 12);
    CHECK(desk.silence < 8000);
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.focusedTextLength() == 4);
    CHECK(desk.silence < 12000);
    const auto silence = [&](auto&& f) { screen::alive(); desk.silence = 0; f(); return desk.silence; };
    desk.focus = main->thing;
    main->thing->held = L"abc";
    CHECK(silence([&] { CHECK(r.tree.focused(r.nodes) == 0); }) < 4000);
    CHECK(silence([&] { CHECK(r.tree.focusedTextLength() == 3); }) < 8000);
    main->thing->held.reset();
    CHECK(silence([&] { CHECK(r.tree.focusedTextLength() == 0); }) < 8000);
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.press(main, L"late") == -1);
    CHECK(desk.silence < 15000);
    // A toolbar that is asked for thirty commands, and a dialog with thirty controls.
    main = start();
    main->thing->className = L"#32770";
    HWND bar = control(main, UIA_ToolBarControlTypeId, L"bar", 0, main->thing);
    bar->thing->className = L"ToolbarWindow32";
    thing(button, L"one", bar->thing)->place = 1;
    std::vector<screen::Entry> menu(30);
    for (int i = 0; i < 30; i++) menu[size_t(i)].id = i + 1;
    for (int i = 0; i < 30; i++) control(main, button, L"b", 0, main->thing);
    Reader d(main);
    desk.slow = 400;
    CHECK(silence([&] { screen::matchToolbars(d.nodes, menu); }) < 1000);
    desk.slow = 100;
    CHECK(silence([&] { CHECK(Reader(main).whole); }) < 1000);
}

TEST("two menu entries take turns, whatever the size of the letter") {
    HWND main = start();
    HMENU bar = main->menu = &desk.menus.emplace_back(), file = &desk.menus.emplace_back();
    bar->lines = {{L"&Datei", 0, file}, {L"&Hilfe", 7}, {L"", 8}};
    file->lines = {{L"&Öffnen\tStrg+O", 1}, {L"Verschl&üsseln", 2}, {L"Auflö&sen", 3}, {L"L&öschen", 4}, {L"&\u041E\u0442", 5}, {L"\u041F\u0435\u0440&\u043E", 6}};
    const auto menu = screen::menuOf(main);
    CHECK(menu.size() == 7 && menu[0].path == L"Datei > Öffnen" && menu[0].name == L"Öffnen" && menu[0].shortcut == L"Strg+O" && menu[6].keys == L"Alt+H" && menu[6].id == 7);
    CHECK(menu[0].keys.empty() && menu[3].keys.empty() && menu[4].keys.empty() && menu[5].keys.empty());
    CHECK(menu[1].keys == L"Alt+D Ü" && menu[2].keys == L"Alt+D S");
}

TEST("every taskbar is painted over") {
    HWND main = start();
    main->rect = {1000, 100, 1100, 200};
    main->frame = 20;
    screen::Shot s = screen::shoot(main);
    CHECK(s.pixels.back() == 200099);
    for (const wchar_t* name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Shell_SecondaryTrayWnd"}) window(name, nullptr)->ex = WS_EX_TOPMOST;
    HWND first = desk.top[1], second = desk.top[2], third = desk.top[3];
    first->rect = {0, 180, 1000, 230};
    second->rect = {2000, 180, 3000, 230};
    third->rect = {1000, 190, 2000, 230};
    s = screen::shoot(main);
    CHECK(s.x == 1000 && s.y == 120 && s.w == 100 && s.h == 80 && s.pixels.size() == 8000 && s.pixels[0] == 121000 && s.pixels[69 * 100 + 5] == 190005);
    CHECK(s.pixels[70 * 100] == 0xF0F0F0 && s.pixels.back() == 0xF0F0F0);
    // A bar that is hidden or lies under the window covers nothing, and neither does any bar cover a window that stays on top.
    third->style = 0;
    CHECK(screen::shoot(main).pixels.back() == 200099);
    third->style = WS_VISIBLE;
    third->ex = 0;
    CHECK(screen::shoot(main).pixels.back() == 200099);
    first->rect = third->rect;
    s = screen::shoot(main);
    CHECK(s.pixels.back() == 0xF0F0F0 && s.pixels[69 * 100 + 5] == 190005);
    first->rect = {1010, 190, 1020, 195};
    s = screen::shoot(main);
    CHECK(s.pixels[74 * 100 + 19] == 0xF0F0F0 && s.pixels[74 * 100 + 20] == 195020 && s.pixels[75 * 100 + 19] == 196019 && s.pixels[70 * 100 + 9] == 191009);
    main->ex = WS_EX_TOPMOST;
    CHECK(screen::shoot(main).pixels[74 * 100 + 19] != 0xF0F0F0);
    CHECK(clean());
}

TEST("a picture that cannot be taken, and what differs between two") {
    HWND main = start();
    main->rect = {0, 0, 10, 10};
    const screen::Shot a = screen::shoot(main);
    CHECK(screen::differences(a, a) == 0);
    screen::Shot b = a;
    b.pixels[3] ^= 16;
    CHECK(screen::differences(a, b) == 0);
    b.pixels[3] = a.pixels[3] + 17;
    b.pixels[4] = a.pixels[4] + (17 << 8);
    b.pixels[5] = a.pixels[5] + (17 << 16);
    b.pixels[6] = a.pixels[6] + (17 << 16) + 17;
    b.pixels[7] = a.pixels[7] + (200u << 24);
    CHECK(screen::differences(a, b) == 4 && screen::differences(b, a) == 4);
    main->rect = {0, 0, 5, 20};
    CHECK(screen::differences(a, screen::shoot(main)) == -1);
    main->rect = {0, 0, 10, 5};
    CHECK(screen::differences(a, screen::shoot(main)) == -1);
    window(L"Shell_TrayWnd", nullptr)->ex = WS_EX_TOPMOST;
    for (RECT none : {RECT{0, 0, 0, 10}, RECT{0, 0, 10, 0}}) { main->rect = none; const screen::Shot s = screen::shoot(main); CHECK(s.pixels.empty() && s.w == 0 && s.h == 0); }
    main->rect = {0, 0, 10, 10};
    desk.pixel = nullptr;
    const screen::Shot none = screen::shoot(main);
    CHECK(none.pixels.empty() && none.w == 0 && screen::differences(none, none) == -1);
    main->open = false;
    CHECK(screen::shoot(main).pixels.empty() && clean());
}

TEST("child windows that UI Automation leaves out") {
    HWND main = start();
    HWND area = control(main, pane, L"area", 0, main->thing);
    HWND lost = control(area, button, L"lost", WS_TABSTOP, nullptr);
    lost->thing->invoke = true;
    Thing* inner = thing(label, L"inner", lost->thing);
    HWND frame = window(L"frame", area); // nobody has an answer for this one
    HWND deeper = control(frame, edit, L"deeper", 0, nullptr);
    deeper->thing->framework = L"WinForm";
    HWND seen = control(main, button, L"seen", 0, main->thing);
    seen->thing->window = nullptr;      // on the list, but without its window
    control(seen, button, L"part of seen", 0, nullptr);
    HWND combo = control(main, UIA_ComboBoxControlTypeId, L"combo", 0, main->thing);
    control(combo, edit, L"part of combo", 0, nullptr);
    HWND web = control(main, pane, L"web", 0, nullptr);
    web->thing->framework = L"Chrome";
    control(web, button, L"in web", 0, nullptr);
    control(main, button, L"no control", 0, nullptr)->thing->control = false;
    control(main, button, L"hidden", 0, nullptr)->style = WS_CHILD;
    HWND below = control(main, button, L"below", 0, nullptr);
    HWND above = control(main, button, L"above", 0, nullptr);
    std::swap(main->kids[main->kids.size() - 1], main->kids[main->kids.size() - 2]);
    above->rect = below->rect = {200, 200, 300, 220};
    for (CONTROLTYPEID t : {UIA_WindowControlTypeId, UIA_GroupControlTypeId, UIA_TabControlTypeId, UIA_TabItemControlTypeId, UIA_CustomControlTypeId})
        control(control(main, t, L"holder", 0, main->thing), button, L"held " + std::to_wstring(t), 0, nullptr);
    // The window right around it counts, and what is on the list already stays where it is.
    HWND nearer = control(area, pane, L"nearer", 0, area->thing);
    HWND inNearer = control(nearer, button, L"in nearer", 0, nullptr);
    inNearer->thing->kids.push_back(seen->thing);
    for (HWND w : {area, lost, deeper}) w->rect = {10, 100, 90, 120};
    const Reader r(main);
    CHECK(r.whole);
    const screen::Node &l = r[L"lost"], &d = r[L"deeper"];
    CHECK(l.added && l.parent == r.find(L"area") && l.window == lost && l.tabStop == true && l.clickable && !l.offscreen && !r[L"area"].added);
    CHECK(r[L"inner"].added && r[L"inner"].parent == r.find(L"lost") && r[L"inner"].type == inner->type);
    CHECK(d.added && d.parent == r.find(L"area") && d.framework == L"WinForm" && d.tabStop == false);
    CHECK(r.find(L"part of seen") < 0 && r.find(L"part of combo") < 0 && r.find(L"web") < 0 && r.find(L"no control") < 0 && r.find(L"hidden") < 0);
    CHECK(r[L"in nearer"].parent == r.find(L"nearer"));
    CHECK(r[L"in web"].added && r[L"in web"].parent == 0);
    CHECK(r[L"below"].offscreen && !r[L"above"].offscreen && r[L"below"].added);
    CHECK(std::count_if(r.nodes.begin(), r.nodes.end(), [&](const screen::Node& n) { return n.name.starts_with(L"held ") && r.nodes[size_t(n.parent)].name == L"holder"; }) == 5);
    CHECK(std::count_if(r.nodes.begin(), r.nodes.end(), [](const screen::Node& n) { return n.name == L"seen"; }) == 1);
}

TEST("what lies over a control") {
    HWND main = start();
    HWND one = control(main, button, L"one", 0, nullptr);
    one->rect = {100, 100, 200, 140};
    HWND part = window(L"part", one);
    part->rect = {140, 110, 160, 130};
    CHECK(!Reader(main)[L"one"].offscreen);
    // Another window of the desk is in front there. That is no fault of the control.
    HWND other = window(L"Other", nullptr);
    other->rect = {140, 110, 160, 130};
    std::swap(desk.top[0], desk.top[1]);
    CHECK(!Reader(main)[L"one"].offscreen);
    std::swap(desk.top[0], desk.top[1]);
    HWND cover = window(L"cover", main);
    std::swap(main->kids[0], main->kids[1]);
    cover->rect = {150, 120, 151, 121}; // the middle, to the pixel
    CHECK(Reader(main)[L"one"].offscreen);
    cover->rect = {151, 120, 160, 121};
    CHECK(!Reader(main)[L"one"].offscreen);
    cover->rect = {150, 121, 151, 130};
    CHECK(!Reader(main)[L"one"].offscreen);
}

TEST("lists, toolbars and pictures") {
    HWND main = start();
    for (CONTROLTYPEID t : {UIA_ListControlTypeId, UIA_TreeControlTypeId, UIA_TableControlTypeId, UIA_DataGridControlTypeId}) {
        Thing* long_ = thing(t, L"long", main->thing);
        for (int i = 0; i < 301; i++) thing(UIA_ListItemControlTypeId, L"item", long_);
    }
    HWND bar = control(main, UIA_ToolBarControlTypeId, L"bar", 0, main->thing);
    bar->thing->className = L"ToolbarWindow32";
    for (int i = 1; i < 5; i++) thing(button, L"b" + std::to_wstring(i), bar->thing)->place = i;
    thing(button, L"deeper", bar->thing->kids[0])->place = 2;
    HWND bare = control(main, UIA_ToolBarControlTypeId, L"bare", 0, main->thing);
    bare->thing->className = L"ToolbarWindow32";
    HWND second = control(main, UIA_ToolBarControlTypeId, L"second", 0, main->thing);
    second->thing->className = L"ToolbarWindow32";
    thing(button, L"s1", second->thing)->place = 1;
    thing(button, L"s5", second->thing)->place = 5;
    Thing* drawn = thing(UIA_ToolBarControlTypeId, L"no window", main->thing);
    drawn->className = L"ToolbarWindow32";
    thing(button, L"n1", drawn)->place = 1;
    HWND picture = control(main, UIA_ImageControlTypeId, L"picture", SS_NOTIFY, main->thing), plain = control(main, UIA_ImageControlTypeId, L"plain", 0, main->thing);
    HWND text = control(main, label, L"text", SS_NOTIFY, main->thing), own = control(main, UIA_ImageControlTypeId, L"own", SS_NOTIFY, main->thing);
    picture->thing->className = plain->thing->className = text->thing->className = L"Static";
    CHECK(!own->thing->invoke);
    Reader r(main);
    CHECK(r.whole && std::count_if(r.nodes.begin(), r.nodes.end(), [](const screen::Node& n) { return n.name == L"item"; }) == 1200);
    CHECK(r[L"picture"].clickable && !r[L"plain"].clickable && !r[L"text"].clickable && !r[L"own"].clickable);
    CHECK(r[L"b1"].place == 1 && r[L"b4"].place == 4 && r[L"deeper"].place == 0 && r[L"s1"].place == 1);
    // The first bar answers for two commands, the second is silent.
    bar->places = {{40, 0}, {41, 2}, {43, 4}};
    second->places = {{41, 0}};
    std::vector<screen::Entry> menu(5);
    menu[0].id = 0; menu[1].id = 40; menu[2].id = 41; menu[3].id = 42; menu[4].id = 43;
    second->deaf = true;
    bar->places[0] = 3;
    for (HWND w : {bar, second, bare}) w->asked = 0;
    screen::matchToolbars(r.nodes, menu);
    CHECK(r[L"b1"].command == 40 && r[L"b2"].command == 0 && r[L"b3"].command == 41 && r[L"b4"].command == 0 && r[L"s1"].command == 0 && r[L"s5"].command == 0);
    CHECK(bar->asked == 4 && second->asked == 1 && bare->asked == 0);
    second->deaf = false;
    screen::matchToolbars(r.nodes, menu);
    CHECK(r[L"s1"].command == 41);
}

TEST("a window with too much in it") {
    HWND main = start();
    for (int i = 0; i < 1000; i++) thing(label, L"t", main->thing);
    Reader r(main);
    CHECK(r.whole && r.nodes.size() == 1001);
    thing(label, L"t", main->thing);
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany() && r.nodes.size() == 1001);
    Thing* gone = main->thing->kids[500];
    main->thing->kids.resize(3);        // the same reader once more
    CHECK(r.tree.read(main, r.nodes) && !r.tree.tooMany() && r.nodes.size() == 4);
    desk.focus = main->thing->kids[1];
    CHECK(r.tree.focused(r.nodes) == 2);
    desk.focus = gone;                  // from the first reading, with a place that the list no longer has
    gone->rect.right++;
    CHECK(r.tree.focused(r.nodes) == 4 && r.nodes.size() == 5);
    main = start();
    Thing* deep = main->thing;
    for (int i = 0; i < 60; i++) deep = thing(pane, L"p", deep);
    CHECK(Reader(main).whole);
    thing(pane, L"p", deep);
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany());
    main = start();
    for (int i = 0; i < 7; i++) { Thing* t = thing(pane, L"p", main->thing); for (int k = 0; k < 714; k++) thing(label, L"t", t); }
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany() && r.nodes.size() == 5000);
    // Too slow is something else than too much.
    main = start();
    for (int i = 0; i < 100; i++) thing(label, L"t", main->thing);
    desk.slow = 500;
    r = Reader(main);
    CHECK(!r.whole && !r.tree.tooMany() && desk.now > 15000 && desk.now < 18000 && !r.nodes.empty() && desk.silence < 2000);
    main->thing = nullptr;
    CHECK(!r.tree.read(main, r.nodes) && r.nodes.empty());
}

TEST("where the focus is") {
    HWND main = start(), box = control(main, edit, L"box", 0, main->thing);
    Thing* one = thing(button, L"one", main->thing);
    Thing* many = thing(UIA_ListControlTypeId, L"many", main->thing);
    Thing* item = thing(UIA_ListItemControlTypeId, L"item", many);
    Reader r(main);
    const size_t n = r.nodes.size();
    CHECK(r.tree.focused(r.nodes) == -1);
    desk.focus = main->thing;
    CHECK(r.tree.focused(r.nodes) == 0);
    desk.focus = one;
    CHECK(r.tree.focused(r.nodes) == r.find(L"one"));
    desk.focus = item;
    CHECK(r.tree.focused(r.nodes) == r.find(L"item"));
    // An entry that was not on the list stands for the list.
    desk.focus = thing(button, L"in entry", thing(UIA_ListItemControlTypeId, L"new entry", many));
    CHECK(r.tree.focused(r.nodes) == r.find(L"many") && r.nodes.size() == n);
    for (CONTROLTYPEID t : {UIA_TreeControlTypeId, UIA_TreeItemControlTypeId, UIA_DataGridControlTypeId, UIA_TableControlTypeId, UIA_ComboBoxControlTypeId, UIA_EditControlTypeId}) {
        Thing* owner = thing(t, L"owner", main->thing);
        Reader again(main);
        desk.focus = thing(label, L"part " + std::to_wstring(t), owner);
        CHECK(again.tree.focused(again.nodes) == again.find(L"owner"));
        owner->name = L"done";
    }
    // Another element with the same window.
    desk.focus = thing(pane, L"other face", nullptr);
    desk.focus->window = box;
    CHECK(r.tree.focused(r.nodes) == r.find(L"box"));
    // Anything else is added, once.
    Thing* late = desk.focus = thing(button, L"late", thing(pane, L"new area", main->thing));
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1 && r.nodes.back().name == L"late" && r.nodes.back().parent == 0);
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1);
    late->rect.right += 50;
    late->name.clear();
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1);
    desk.focus = thing(pane, L"other face", nullptr);
    desk.focus->window = main;
    CHECK(r.tree.focused(r.nodes) == 0);
    // Outside of the window.
    desk.focus = thing(button, L"elsewhere", thing(UIA_WindowControlTypeId, L"Other", nullptr));
    CHECK(r.tree.focused(r.nodes) == -2 && r.nodes.size() == n + 1);
}

TEST("elements with a new id every time") {
    HWND main = start();
    std::vector<Thing*> all;
    for (int i = 0; i < 3; i++) all.push_back(thing(button, i < 2 ? L"Delete" : L"Copy", main->thing));
    for (Thing* t : all) t->restless = true;
    Reader r(main);
    for (int i = 0; i < 3; i++) { desk.focus = all[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 1); }
    // The page scrolls. "Copy" is still the only one of its kind, "Delete" is not.
    for (Thing* t : all) { t->rect.top -= 7; t->rect.bottom -= 7; t->rect.left += 3; t->rect.right += 3; }
    desk.focus = all[2];
    CHECK(r.tree.focused(r.nodes) == 3);
    desk.focus = all[0];
    CHECK(r.tree.focused(r.nodes) == 4 && r.nodes.size() == 5);
    // Another size, kind, class or id is another control.
    const auto fresh = [&](auto&& change) {
        HWND w = start();
        Thing* t = thing(button, L"Copy", w->thing);
        t->restless = true;
        t->className = t->automationId = L"x";
        Reader now(w);
        t->rect = {50, 50, 50 + t->rect.right - t->rect.left, 50 + t->rect.bottom - t->rect.top};
        change(*t);
        desk.focus = t;
        return now.tree.focused(now.nodes);
    };
    CHECK(fresh([](Thing&) {}) == 1 && fresh([](Thing& t) { t.rect.right++; }) == 2 && fresh([](Thing& t) { t.rect.bottom++; }) == 2 && fresh([](Thing& t) { t.type = pane; }) == 2);
    CHECK(fresh([](Thing& t) { t.className = L"y"; }) == 2 && fresh([](Thing& t) { t.automationId = L"y"; }) == 2 && fresh([](Thing& t) { t.name = L"Cut"; }) == 2);
    // Without a name only the place tells.
    main = start();
    Thing* t = thing(button, L"", main->thing);
    t->restless = true;
    Reader now(main);
    desk.focus = t;
    CHECK(now.tree.focused(now.nodes) == 1);
    t->rect.top--; t->rect.bottom--;
    CHECK(now.tree.focused(now.nodes) == 2);
    // The key behind the name changes with the focus.
    main = start();
    t = thing(button, L"Save Alt+S", main->thing);
    t->accessKey = L"Alt+S";
    t->restless = true;
    Reader old(main);
    t->name = L"Save Enter";
    t->accessKey.clear();
    desk.focus = t;
    CHECK(old.tree.focused(old.nodes) == 1);
    t->name = L"Rave Enter";
    CHECK(old.tree.focused(old.nodes) == 2);
    for (const wchar_t* name : {L"S", L"S Alt+S"}) {
        main = start();
        t = thing(button, name, main->thing);
        t->accessKey = L"Alt+S";
        t->restless = true;
        Reader now2(main);
        t->name = L"S Enter";
        desk.focus = t;
        CHECK(now2.tree.focused(now2.nodes) == 1);
    }
}

TEST("two controls that look the same, where ids stay") {
    // As in a saved walk of a web page: two palettes, one after the other, and both have a button "Orange" of the same size.
    HWND main = start();
    Reader r(main);
    const auto palette = [&](int x) {
        for (const wchar_t* name : {L"Red", L"Orange"}) { Thing* t = thing(button, name, main->thing); t->rect = {x, 180, x + 22, 203}; x += 27; }
        return std::vector<Thing*>(main->thing->kids.end() - 2, main->thing->kids.end());
    };
    const auto first = palette(313);
    for (int i = 0; i < 2; i++) { desk.focus = first[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 1); }
    main->thing->kids.clear();
    const auto second = palette(343);
    for (int i = 0; i < 2; i++) { desk.focus = second[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 3); }
    // A control on the list is no other one either.
    main = start();
    thing(button, L"Close", main->thing);
    Reader listed(main);
    desk.focus = thing(button, L"Close", main->thing);
    desk.focus->rect.left += 100;
    desk.focus->rect.right += 100;
    CHECK(listed.tree.focused(listed.nodes) == 2 && listed.tree.focused(listed.nodes) == 2 && listed.nodes.size() == 3);
    // Made anew at the same place, it is the same one.
    desk.focus = thing(button, L"Close", main->thing);
    desk.focus->rect = main->thing->kids[0]->rect;
    CHECK(listed.tree.focused(listed.nodes) == 1 && listed.nodes.size() == 3);
    // Without any id the looks have to do. If nobody answers the second time, nothing speaks for the old one.
    for (bool mute : {false, true}) {
        main = start();
        Thing* t = thing(button, L"Close", main->thing);
        Reader now(main);
        t->rect.left += 100;
        t->rect.right += 100;
        t->id = mute ? 5000 : 0;
        desk.focus = t;
        if (mute) desk.onAnswer = [] { desk.focus = nullptr; };
        CHECK(now.tree.focused(now.nodes) == (mute ? 2 : 1));
        desk.onAnswer = {};
    }
}

TEST("a window that names itself although a control has the focus") {
    HWND main = start();
    Thing* outer = thing(pane, L"outer", main->thing);
    Thing* inner = thing(edit, L"inner", outer);
    Reader r(main);
    desk.focus = main->thing;
    CHECK(r.tree.focused(r.nodes) == 0);
    outer->claims = inner->claims = true;
    inner->held = L"four";
    CHECK(r.tree.focused(r.nodes) == 2 && r.tree.focusedTextLength() == 4);
    desk.focus = outer;
    CHECK(r.tree.focused(r.nodes) == 1);
    // A control with a window of its own is believed.
    HWND own = control(main, button, L"own", 0, main->thing);
    desk.focus = own->thing;
    CHECK(r.tree.focused(r.nodes) == 3);
    CHECK(desk.strings == 0);
}

TEST("the length of a text") {
    HWND main = start(), box = control(main, edit, L"box", 0, main->thing);
    Reader r(main);
    CHECK(!r.tree.focusedTextLength());
    desk.focus = thing(button, L"none", main->thing);
    CHECK(!r.tree.focusedTextLength());
    desk.focus = box->thing;
    box->answers[WM_GETTEXTLENGTH] = 9;
    CHECK(r.tree.focusedTextLength() == 9);
    box->thing->held = L"";
    CHECK(r.tree.focusedTextLength() == 0);
    box->thing->held = L"seven!!";
    CHECK(r.tree.focusedTextLength() == 7);
    box->thing->text = L"12345";
    CHECK(r.tree.focusedTextLength() == 5);
    box->thing->text = std::wstring(1000001, L'x');
    CHECK(r.tree.focusedTextLength() == 1000000);
    box->thing->text.reset();
    box->thing->held.reset();
    box->deaf = true;
    CHECK(!r.tree.focusedTextLength());
}

// A dialog out of buttons. A small letter in front of the name: g starts a group, l is a label, h hidden, d disabled, e keeps the arrow keys, t has a Tab stop.
struct Dialog {
    HWND main;
    Reader r;
    static HWND build(const std::vector<std::wstring>& list, const std::wstring& name, const std::wstring& framework) {
        HWND w = start();
        w->thing->className = name;
        w->thing->framework = framework;
        for (const std::wstring& s : list) {
            const size_t at = s.find_first_of(L"ABCDEF");
            const auto has = [&](wchar_t c) { return s.find(c) < at; };
            HWND k = control(w, button, s.substr(at), has(L'g') * WS_GROUP | has(L'd') * WS_DISABLED | has(L't') * WS_TABSTOP, w->thing);
            if (has(L'h')) k->style &= ~LONG_PTR(WS_VISIBLE);
            k->answers[WM_GETDLGCODE] = has(L'l') ? DLGC_STATIC : has(L'e') ? DLGC_WANTARROWS : has(L'a') ? DLGC_WANTALLKEYS : DLGC_BUTTON;
            k->id = int(w->kids.size()) + 100;
        }
        return w;
    }
    explicit Dialog(const std::vector<std::wstring>& list, const std::wstring& name = L"#32770", const std::wstring& framework = L"Win32") : main(build(list, name, framework)), r(main) {}
    // Where the arrow keys lead, "A>B<C": down from A comes B, up from A comes C.
    std::wstring keys() const {
        std::wstring out;
        for (size_t i = 1; i < r.nodes.size(); i++) {
            const screen::Node& n = r.nodes[i];
            out += n.name + (n.down < 0 ? L"-" : r.nodes[size_t(n.down)].name) + (n.up < 0 ? L"-" : r.nodes[size_t(n.up)].name) + L" ";
        }
        return out;
    }
};

TEST("the arrow keys of a dialog") {
    CHECK(Dialog({L"gtA", L"B", L"C", L"gtD", L"E"}).keys() == L"ABC BCA CAB DEE EDD ");
    // The end of the list is no border, so a group without a start goes on at the first control.
    CHECK(Dialog({L"tA", L"B", L"gtC", L"D"}).keys() == L"ABD BCA CDB DAC ");
    CHECK(Dialog({L"gtA", L"hB", L"dC", L"D"}).keys() == L"ADD B-- C-- DAA ");
    CHECK(Dialog({L"gtA", L"lB", L"C"}).keys() == L"A-C BCA CA- ");
    CHECK(Dialog({L"gtA", L"eB", L"C"}).keys() == L"ABC B-- CAB ");
    CHECK(Dialog({L"gtA", L"aB", L"C"}).keys() == L"ABC B-- CAB ");
    CHECK(Dialog({L"A"}).keys() == L"A-- ");
    // Where every control has a Tab stop nobody is asked.
    CHECK(Dialog({L"tA", L"tB"}).keys() == L"A-- B-- ");
    for (const auto& [name, framework, one] : std::vector<std::tuple<std::wstring, std::wstring, bool>>{{L"Any", L"WinForm", true}, {L"Window", L"Win32", true}, {L"TForm", L"Win32", true}, {L"Tform", L"Win32", false}, {L"T", L"Win32", false}, {L"XForm", L"Win32", false}}) {
        const Dialog d({L"gtA", L"B", L"gC", L"lD", L"E"}, name, framework);
        CHECK((d.keys() == L"ABE BCA CEB DEC EAC ") == one);
    }
}

TEST("a dialog in front of the window has other programs next to it") {
    HWND main = start(), other = window(L"Other", nullptr), dialog = window(L"Dialog", nullptr);
    other->process = 20;
    dialog->thing = thing(UIA_WindowControlTypeId, L"Dialog", main->thing); // UI Automation lists it under the window
    dialog->thing->window = dialog;
    HWND a = control(dialog, button, L"A", WS_TABSTOP, dialog->thing), b = control(dialog, button, L"B", 0, dialog->thing);
    a->answers[WM_GETDLGCODE] = b->answers[WM_GETDLGCODE] = DLGC_BUTTON;
    const Reader r(main);
    CHECK(other->asked == 0 && main->asked == 0);
    CHECK(r[L"Dialog"].down == -1 && r[L"A"].down == r.find(L"B") && r[L"B"].up == r.find(L"A"));
}

TEST("Enter and Esc in a dialog") {
    const auto keys = [](const std::wstring& name, DWORD_PTR usual, auto&& change) {
        HWND main = start();
        main->thing->className = name;
        main->answers[DM_GETDEFID] = usual;
        for (int i = 1; i < 4; i++) {
            HWND k = control(main, button, L"b" + std::to_wstring(i), 0, main->thing);
            k->id = i;
            k->answers[WM_GETDLGCODE] = DLGC_BUTTON;
        }
        change(main);
        const Reader r(main);
        return r[L"b1"].shortcut + L"," + r[L"b2"].shortcut + L"," + r[L"b3"].shortcut;
    };
    const auto nothing = [](HWND) {};
    const DWORD_PTR has = DWORD_PTR(DC_HASDEFID) << 16;
    CHECK(keys(L"#32770", has | 1, nothing) == L"Enter,Esc," && keys(L"#32770", has | 2, nothing) == L",Enter," && keys(L"#32770", 1, nothing) == L",Esc," && keys(L"Main", has | 1, nothing) == L",,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[0]->style |= WS_TABSTOP; }) == L",Esc,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[0]->thing->shortcut = L"F5"; }) == L"F5,Esc,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[1]->answers[WM_GETDLGCODE] = DLGC_STATIC; }) == L"Enter,,");
    CHECK(keys(L"#32770", has | 3, [](HWND w) { w->kids[2]->deaf = true; }) == L",Esc,");
    // A button inside another window of the dialog is not meant.
    CHECK(keys(L"#32770", has | 1, [](HWND w) {
        HWND area = control(w, pane, L"area", 0, w->thing), b = w->kids[0];
        w->kids.erase(w->kids.begin());
        area->kids.push_back(b);
        b->parent = area;
    }) == L",Esc,");
}

TEST("the menu bar") {
    HWND main = start();
    CHECK(screen::menuOf(main).empty());
    const auto menu = [] { return &desk.menus.emplace_back(); };
    HMENU bar = main->menu = menu(), file = menu(), recent = menu(), deep = menu(), quiet = menu();
    bar->lines = {{L"&File", 0, file}, {L"E&xit", 5}, {L"Tools", 0, quiet}, {L"", 0, deep}};
    file->lines = {{L"&Open...\tCtrl+O", 10}, {L"", 0, nullptr, MF_SEPARATOR}, {L"R&ecent", 0, recent}, {L"Copy && &paste", 11}, {L"", 12}, {L"&Same", 13}, {L"&same", 14}, {L"End&", 0x10000}, {L"&A&B", 0xFFFF}};
    recent->lines = {{L"&1 a.txt", 20}, {L"b.txt", 21}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}};
    quiet->lines = {{L"&Options", 30}};
    deep->lines = {{L"never", 40}};
    const auto m = screen::menuOf(main);
    std::wstring all;
    for (const screen::Entry& e : m) all += e.path + L"|" + e.name + L"|" + e.keys + L"|" + e.shortcut + L"|" + std::to_wstring(e.id) + L"\n";
    CHECK(all == L"File > Open...|Open...|Alt+F O|Ctrl+O|10\nFile > Recent > 1 a.txt|1 a.txt|Alt+F E 1||20\nFile > Recent > b.txt|b.txt|||21\n"
                 L"File > Recent > entry 3||||0\nFile > Recent > entry 4||||0\nFile > Recent > entry 5||||0\nFile > Recent > entry 6||||0\nFile > Recent > entry 7||||0\nFile > Recent > entry 8||||0\n"
                 L"File > Copy & paste|Copy & paste|Alt+F P||11\nFile > entry 5||||12\nFile > Same|Same|||13\nFile > same|same|||14\nFile > End&|End&|||0\nFile > AB|AB|Alt+F A||65535\n"
                 L"Exit|Exit|Alt+X||5\nTools > Options|Options|||30\n");
    main->style |= WS_CHILD;            // then the place of the menu holds a number
    CHECK(screen::menuOf(main).empty());
    // Seven levels, 500 entries in one menu, 3000 at all.
    main = start();
    HMENU at = main->menu = menu();
    for (int i = 0; i < 8; i++) { HMENU next = menu(); at->lines = {{L"x", UINT(i + 1)}, {L"m", 0, next}}; at = next; }
    CHECK(screen::menuOf(main).size() == 7);
    main->menu = menu();
    for (int i = 0; i < 8; i++) { HMENU next = menu(); next->lines.assign(501, {L"x", 1}); main->menu->lines.push_back({L"m", 0, next}); }
    CHECK(screen::menuOf(main).size() == 3000);
    main->menu->lines.resize(1);
    CHECK(screen::menuOf(main).size() == 500);
}

TEST("the button to press by its name") {
    HWND main = start();
    Reader r(main);
    const auto add = [&](CONTROLTYPEID t, Thing* parent) { Thing* b = thing(t, L"Skip", parent); b->invoke = true; return b; };
    CHECK(r.tree.press(main, L"Skip") == 0);
    Thing* text = add(label, main->thing);
    Thing* off = add(button, main->thing);
    off->enabled = false;
    Thing* hidden = add(button, main->thing);
    hidden->offscreen = true;
    Thing* frame = add(button, thing(UIA_TitleBarControlTypeId, L"bar", main->thing));
    Thing* corner = add(button, main->thing);
    corner->className = L"WinCaptionButton";
    CHECK(r.tree.press(main, L"Skip") == 0);
    Thing* one = add(UIA_HyperlinkControlTypeId, thing(pane, L"p", main->thing));
    CHECK(r.tree.press(main, L"Skip") == 1 && one->pressed == 1 && r.tree.press(main, L"skip") == 0);
    Thing* two = add(UIA_SplitButtonControlTypeId, main->thing);
    CHECK(r.tree.press(main, L"Skip") == -1 && one->pressed == 1 && two->pressed == 0);
    // The one in a dialog inside the window comes first.
    Thing* dialog = thing(UIA_WindowControlTypeId, L"Welcome", main->thing);
    Thing* three = add(button, thing(pane, L"p", dialog));
    CHECK(r.tree.press(main, L"Skip") == 1 && three->pressed == 1 && one->pressed == 1);
    three->refuses = true;
    CHECK(r.tree.press(main, L"Skip") == -1 && three->pressed == 2);
    three->invoke = false;
    CHECK(r.tree.press(main, L"Skip") == -1);
    add(button, dialog);
    CHECK(r.tree.press(main, L"Skip") == -1);
    CHECK(text->pressed + off->pressed + hidden->pressed + frame->pressed + corner->pressed == 0);
    main->open = false;
    CHECK(r.tree.press(main, L"Skip") == 0 && desk.strings == 0);
}

TEST("keys go down in order and come up the other way round") {
    start();
    screen::press({VK_CONTROL, VK_SHIFT, VK_LEFT});
    std::vector<std::pair<int, int>> seen;
    for (const INPUT& i : desk.keys) { CHECK(i.type == INPUT_KEYBOARD && i.ki.wScan == i.ki.wVk + 100); seen.push_back({i.ki.wVk, i.ki.dwFlags}); }
    const std::vector<std::pair<int, int>> wanted{{VK_CONTROL, 0}, {VK_SHIFT, 0}, {VK_LEFT, 1}, {VK_LEFT, 3}, {VK_SHIFT, 2}, {VK_CONTROL, 2}};
    CHECK(seen == wanted);
    CHECK(desk.sent.size() == 2 && desk.sent[1] - desk.sent[0] == 60);
    for (WORD k : {VK_RIGHT, VK_UP, VK_DOWN}) { desk.keys.clear(); screen::press({k}); CHECK(desk.keys.size() == 2 && desk.keys[0].ki.dwFlags == 1 && desk.keys[1].ki.dwFlags == 3); }
}

TEST("the program, its windows and its rights") {
    HWND main = start();
    {
        screen::Program p;
        std::string error;
        CHECK(p.start(L"a.exe \"b c\"", error) && error.empty() && desk.line == L"a.exe \"b c\"" && desk.resumed && !p.missing());
        HWND big = window(L"Big", nullptr), other = window(L"Other", nullptr), far = window(L"Far", nullptr);
        big->rect = {0, 0, 401, 300};
        far->rect = {3000, 2000, 3300, 2300};
        other->rect = {0, 0, 100000, 100000}; // more than fits into 32 bits
        other->process = 20;
        desk.processes[20].inJob = false;
        CHECK(p.owns(main) && !p.owns(other) && !p.owns(nullptr) && p.mainWindow() == big);
        desk.processes[20].opens = false;
        CHECK(!p.owns(other));
        desk.processes[20] = {};
        CHECK(p.mainWindow() == other);
        other->style = 0;
        CHECK(p.mainWindow() == big);
        big->minimized = true;
        CHECK(p.mainWindow() == main);
        main->rect = {5, 5, 5, 50};
        CHECK(p.mainWindow() == far);
        far->open = false;
        CHECK(p.mainWindow() == nullptr && !desk.killed);
        p.stop();
        CHECK(desk.killed);
        desk.killed = false;
    }
    CHECK(desk.killed && clean());
    const auto tried = [](DWORD error, bool job, bool joins) {
        start();
        desk.error = error;
        desk.job = job;
        desk.joins = joins;
        std::string why;
        { screen::Program p; CHECK(!p.start(L"x", why)); why += p.missing() ? ", missing" : ""; p.stop(); }
        CHECK(clean() && !desk.resumed);
        return why;
    };
    CHECK(tried(2, true, true) == "the program did not start (Windows error 2), missing" && tried(3, true, true) == "the program did not start (Windows error 3), missing");
    CHECK(tried(5, true, true) == "the program did not start (Windows error 5)" && tried(740, true, true) == "the program asks for administrator rights");
    CHECK(tried(0, false, true) == "could not prepare a job for the program" && tried(0, true, false) == "could not put the program into a job" && desk.ended);

    main = start();
    CHECK(!screen::elevatedAbove(main));
    desk.processes[10].level = 0x3000;
    CHECK(screen::elevatedAbove(main));
    desk.processes[1].level = 0x3000;
    CHECK(!screen::elevatedAbove(main));
    desk.processes[10].tells = false;
    CHECK(screen::elevatedAbove(main));
    desk.processes[10].opens = false;
    CHECK(screen::elevatedAbove(main) && clean());
    main->open = false;
    CHECK(screen::elevatedAbove(main));
}

TEST("windows in front and behind") {
    HWND main = start(), dialog = window(L"Dialog", nullptr);
    CHECK(screen::bringToFront(main) && desk.now == 1000);
    CHECK(screen::bringToFront(dialog) && desk.front == dialog && desk.now == 1100);
    desk.asks = [](HWND) { return 0; };
    CHECK(!screen::bringToFront(main) && desk.now == 2100 && desk.front == dialog);
    CHECK(!screen::leaveAndReturn(main));
    // Our own small window takes the front for a moment. It has to get there, and yours has to come back.
    desk.front = main;
    for (int yes : {1, 2, 0}) for (int back : {1, 0}) {
        desk.asks = [&](HWND w) { return w == main ? back : yes; };
        const ULONGLONG begin = desk.now;
        const bool done = screen::leaveAndReturn(main);
        HWND own = desk.top.back();
        CHECK(done == (yes == 1 && back == 1) && !own->open && own->process == 1 && own->style == LONG_PTR(WS_POPUP | WS_VISIBLE | WS_BORDER) && desk.now - begin >= 600);
        desk.front = main;
    }

    CHECK(screen::dialogOf(main) == main);
    main->popup = dialog;
    CHECK(screen::dialogOf(main) == main);
    main->style |= WS_DISABLED;
    CHECK(screen::dialogOf(main) == dialog);
    dialog->style |= WS_DISABLED;
    CHECK(screen::dialogOf(main) == main);
    dialog->style = 0;
    CHECK(screen::dialogOf(main) == main);
    main->popup = nullptr;
    CHECK(screen::dialogOf(main) == main);

    CHECK(screen::titleOf(main) == "Main");
    main->title.assign(300, L'x');
    CHECK(screen::titleOf(main).size() == 199);
    main->deaf = true;
    CHECK(screen::titleOf(main).empty());
}

#include "menukeys.cpp"

TEST("the helper of the field run presses only letters that a menu has") {
    HWND main = start(), open = window(L"#32768", nullptr);
    open->rect = {0, 0, 50, 50};
    Thing* bar = thing(UIA_MenuBarControlTypeId, L"Menu", main->thing);
    thing(UIA_MenuItemControlTypeId, L"Öffnen", bar)->accessKey = L"Alt+Ö"; // no key for it, and none made of "Alt"
    thing(UIA_MenuItemControlTypeId, L"Datei", bar)->accessKey = L"Alt+D";
    open->thing = thing(UIA_MenuControlTypeId, L"Datei", nullptr);
    thing(UIA_MenuItemControlTypeId, L"Options...", open->thing)->accessKey = L"O";
    std::wstring words[] = {L"menukeys", L"0", L"program.exe"};
    wchar_t* list[] = {words[0].data(), words[1].data(), words[2].data()};
    CHECK(wmain(3, list) == 0 && desk.line == L"\"program.exe\"" && clean());
    std::vector<WORD> down;
    for (const INPUT& i : desk.keys) if (!(i.ki.dwFlags & KEYEVENTF_KEYUP)) down.push_back(i.ki.wVk);
    CHECK((down == std::vector<WORD>{VK_MENU, 'D', VK_MENU}));
}
