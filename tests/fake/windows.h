// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for the header of Windows, only as much as the two files in win ask for.
// tests/session_test.cpp has the windows and the clock behind the first part, tests/screen_test.cpp behind both.
#pragma once
#include <cstdint>
#include <cwchar>

using BOOL = int;
using LONG = std::int32_t;
using WORD = std::uint16_t;
using DWORD = std::uint32_t;
using UINT = unsigned;
using ULONGLONG = unsigned long long;
using HANDLE = void*;
struct HWND__;
using HWND = HWND__*;
struct RECT { LONG left, top, right, bottom; };
struct GUITHREADINFO { DWORD cbSize, flags; HWND hwndCaret = nullptr, hwndFocus; };

enum : DWORD { GUI_INMENUMODE = 4, GUI_POPUPMENUMODE = 16, COINIT_MULTITHREADED = 0 };
enum : UINT { CP_UTF8 = 65001 };
enum { SW_RESTORE = 9 };
enum : WORD { VK_TAB = 9, VK_SHIFT = 16, VK_CONTROL = 17, VK_MENU = 18, VK_LEFT = 37, VK_UP = 38, VK_RIGHT = 39, VK_DOWN = 40, VK_F1 = 112, VK_OEM_COMMA = 188 };

void Sleep(DWORD ms);
ULONGLONG GetTickCount64();
HWND GetForegroundWindow();
BOOL IsWindow(HWND w);
BOOL IsWindowVisible(HWND w);
BOOL IsWindowEnabled(HWND w);
BOOL IsIconic(HWND w);
BOOL ShowWindowAsync(HWND w, int how);
BOOL GetWindowRect(HWND w, RECT* r);
int GetWindowTextW(HWND w, wchar_t* text, int size);
int GetClassNameW(HWND w, wchar_t* text, int size);
DWORD GetWindowThreadProcessId(HWND w, DWORD* process);
BOOL GetGUIThreadInfo(DWORD thread, GUITHREADINFO* info);
int WideCharToMultiByte(UINT page, DWORD flags, const wchar_t* from, int length, char* to, int size, const char* unknown, BOOL* used);
int MultiByteToWideChar(UINT page, DWORD flags, const char* from, int length, wchar_t* to, int size);
void CoUninitialize();
inline long CoInitializeEx(void*, DWORD) { return 0; }
inline BOOL SetConsoleOutputCP(UINT) { return 1; }
inline UINT GetConsoleOutputCP() { return 850; }
inline BOOL SetProcessDPIAware() { return 1; }
#define WINAPI
inline BOOL SetConsoleCtrlHandler(BOOL (*)(DWORD), BOOL) { return 1; }
constexpr DWORD LOAD_LIBRARY_SEARCH_SYSTEM32 = 0x800;
inline BOOL SetDefaultDllDirectories(DWORD) { return 1; }
inline int _wtoi(const wchar_t* s) { return int(std::wcstol(s, nullptr, 10)); }

// From here on only for win/screen.cpp.

using BYTE = unsigned char;
using BSTR = wchar_t*;
using HRESULT = std::int32_t;
using LONG_PTR = std::intptr_t;
using LPARAM = std::intptr_t;
using WPARAM = std::uintptr_t;
using DWORD_PTR = std::uintptr_t;
using PSID = void*;
using HGDIOBJ = void*;
struct HMENU__; using HMENU = HMENU__*;
struct HDC__; using HDC = HDC__*;
struct HBITMAP__; using HBITMAP = HBITMAP__*;
struct SAFEARRAY;
struct POINT { LONG x, y; };
struct MSG { UINT message; };
struct VARIANT { WORD vt; union { BSTR bstrVal; std::int16_t boolVal; LONG lVal; }; };
struct STARTUPINFOW { DWORD cb; };
struct PROCESS_INFORMATION { HANDLE hProcess, hThread; };
struct JOBOBJECT_EXTENDED_LIMIT_INFORMATION { struct { DWORD LimitFlags; } BasicLimitInformation; };
struct TOKEN_MANDATORY_LABEL { struct { PSID Sid; } Label; };
struct BITMAPINFO { struct { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; } bmiHeader; };
struct INPUT { DWORD type; struct { WORD wVk, wScan; DWORD dwFlags; } ki; };

constexpr BOOL FALSE = 0, TRUE = 1;
constexpr DWORD KEYEVENTF_EXTENDEDKEY = 1, KEYEVENTF_KEYUP = 2;
enum : WORD { VT_EMPTY = 0, VT_I4 = 3, VT_BSTR = 8, VT_BOOL = 11 };
enum : std::int16_t { VARIANT_TRUE = -1, VARIANT_FALSE = 0 };
enum : DWORD {
    ERROR_FILE_NOT_FOUND = 2, ERROR_PATH_NOT_FOUND = 3, ERROR_ELEVATION_REQUIRED = 740, MAXDWORD = 0xFFFFFFFF, JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x2000, CREATE_SUSPENDED = 4,
    PROCESS_QUERY_LIMITED_INFORMATION = 0x1000, TOKEN_QUERY = 8, SRCCOPY = 0xCC0020, INPUT_KEYBOARD = 1, CLSCTX_INPROC_SERVER = 1
};
enum : UINT {
    WM_GETTEXT = 13, WM_GETTEXTLENGTH = 14, WM_GETDLGCODE = 135, DM_GETDEFID = 1024, SMTO_ABORTIFHUNG = 2, PM_REMOVE = 1, MF_BYPOSITION = 0x400, MF_SEPARATOR = 0x800, MAPVK_VK_TO_VSC = 0,
    DIB_RGB_COLORS = 0, GA_PARENT = 1, GA_ROOT = 2, GW_HWNDNEXT = 2, GW_CHILD = 5
};
enum { TokenIntegrityLevel = 25, JobObjectExtendedLimitInformation = 9, GWL_STYLE = -16, GWL_EXSTYLE = -20, IDCANCEL = 2, DC_HASDEFID = 0x534B };
enum : DWORD {
    WS_POPUP = 0x80000000, WS_CHILD = 0x40000000, WS_VISIBLE = 0x10000000, WS_DISABLED = 0x8000000, WS_BORDER = 0x800000, WS_GROUP = 0x20000, WS_TABSTOP = 0x10000, SS_NOTIFY = 0x100,
    WS_EX_TOPMOST = 8, WS_EX_TOOLWINDOW = 0x80
};
enum : DWORD { DLGC_WANTARROWS = 1, DLGC_WANTALLKEYS = 4, DLGC_STATIC = 0x100, DLGC_BUTTON = 0x2000 };
constexpr bool SUCCEEDED(HRESULT hr) { return hr >= 0; }
constexpr bool FAILED(HRESULT hr) { return hr < 0; }
constexpr WORD LOWORD(DWORD_PTR v) { return WORD(v & 0xFFFF); }
constexpr WORD HIWORD(DWORD_PTR v) { return WORD(v >> 16 & 0xFFFF); }

DWORD GetLastError();
HANDLE CreateJobObjectW(void*, const wchar_t*);
BOOL SetInformationJobObject(HANDLE job, int what, void* info, DWORD size);
BOOL AssignProcessToJobObject(HANDLE job, HANDLE process);
BOOL TerminateJobObject(HANDLE job, UINT code);
struct JOBOBJECT_BASIC_ACCOUNTING_INFORMATION { DWORD ActiveProcesses; };
constexpr int JobObjectBasicAccountingInformation = 1;
BOOL QueryInformationJobObject(HANDLE job, int what, void* info, DWORD size, DWORD* got);
BOOL IsProcessInJob(HANDLE process, HANDLE job, BOOL* in);
constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xFFFFFFFF, FILE_ATTRIBUTE_DIRECTORY = 16;
constexpr UINT MAX_PATH = 260;
constexpr int CSTR_EQUAL = 2;
DWORD GetFileAttributesW(const wchar_t* path);
DWORD GetFullPathNameW(const wchar_t* path, DWORD size, wchar_t* out, wchar_t** part);
UINT GetSystemDirectoryW(wchar_t* out, UINT size);
UINT GetWindowsDirectoryW(wchar_t* out, UINT size);
DWORD GetEnvironmentVariableW(const wchar_t* name, wchar_t* out, DWORD size);
int CompareStringOrdinal(const wchar_t* a, int, const wchar_t* b, int, BOOL ignoreCase);
BOOL CreateProcessW(const wchar_t* file, wchar_t* line, void*, void*, BOOL, DWORD flags, void*, const wchar_t*, STARTUPINFOW* si, PROCESS_INFORMATION* pi);
BOOL TerminateProcess(HANDLE process, UINT code);
DWORD ResumeThread(HANDLE thread);
BOOL CloseHandle(HANDLE h);
HANDLE OpenProcess(DWORD rights, BOOL, DWORD process);
HANDLE GetCurrentProcess();
BOOL OpenProcessToken(HANDLE process, DWORD rights, HANDLE* token);
BOOL GetTokenInformation(HANDLE token, int what, void* out, DWORD size, DWORD* needed);
BYTE* GetSidSubAuthorityCount(PSID sid);
DWORD* GetSidSubAuthority(PSID sid, DWORD i);

BOOL EnumWindows(BOOL (*each)(HWND, LPARAM), LPARAM p);
BOOL EnumChildWindows(HWND top, BOOL (*each)(HWND, LPARAM), LPARAM p);
BOOL SetForegroundWindow(HWND w);
HWND GetLastActivePopup(HWND w);
HWND GetAncestor(HWND w, UINT which);
HWND GetWindow(HWND w, UINT which);
HWND WindowFromPoint(POINT p);
HWND FindWindowExW(HWND parent, HWND after, const wchar_t* name, const wchar_t* title);
BOOL IsChild(HWND parent, HWND w);
int GetDlgCtrlID(HWND w);
LONG_PTR GetWindowLongPtrW(HWND w, int which);
LONG_PTR SendMessageTimeoutW(HWND w, UINT message, WPARAM wp, LPARAM lp, UINT flags, UINT ms, DWORD_PTR* answer);
HWND CreateWindowExW(DWORD ex, const wchar_t* name, const wchar_t* title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, void*, void*);
BOOL DestroyWindow(HWND w);
BOOL PeekMessageW(MSG* m, HWND w, UINT first, UINT last, UINT how);
LONG_PTR DispatchMessageW(const MSG* m);
BOOL GetClientRect(HWND w, RECT* r);
BOOL ClientToScreen(HWND w, POINT* p);
BOOL EqualRect(const RECT* a, const RECT* b);
wchar_t* CharUpperW(wchar_t* c);

HMENU GetMenu(HWND w);
HMENU GetSubMenu(HMENU m, int i);
int GetMenuItemCount(HMENU m);
int GetMenuStringW(HMENU m, UINT i, wchar_t* text, int size, UINT how);
UINT GetMenuState(HMENU m, UINT i, UINT how);
UINT GetMenuItemID(HMENU m, int i);

HDC GetDC(HWND w);
int ReleaseDC(HWND w, HDC dc);
HDC CreateCompatibleDC(HDC dc);
BOOL DeleteDC(HDC dc);
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO* info, UINT use, void** bits, HANDLE, DWORD);
HGDIOBJ SelectObject(HDC dc, HGDIOBJ o);
BOOL DeleteObject(HGDIOBJ o);
BOOL BitBlt(HDC to, int x, int y, int w, int h, HDC from, int fx, int fy, DWORD how);
BOOL GdiFlush();
UINT SendInput(UINT n, INPUT* in, int size);
UINT MapVirtualKeyW(UINT code, UINT how);

HRESULT CoCreateInstance(int cls, void*, DWORD where, int iid, void** out);
BSTR SysAllocStringLen(const wchar_t* s, UINT n);
UINT SysStringLen(BSTR s);
void SysFreeString(BSTR s);
void VariantInit(VARIANT* v);
HRESULT VariantClear(VARIANT* v);
HRESULT SafeArrayGetLBound(SAFEARRAY* a, UINT d, LONG* n);
HRESULT SafeArrayGetUBound(SAFEARRAY* a, UINT d, LONG* n);
HRESULT SafeArrayGetElement(SAFEARRAY* a, LONG* i, void* out);
HRESULT SafeArrayDestroy(SAFEARRAY* a);
