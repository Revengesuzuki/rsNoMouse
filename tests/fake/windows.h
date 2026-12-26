// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for the header of Windows, only as much as win/session.cpp and win/screen.h ask for.
// tests/session_test.cpp has the windows and the clock behind it.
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
struct GUITHREADINFO { DWORD cbSize, flags; HWND hwndFocus; };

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
inline BOOL SetProcessDPIAware() { return 1; }
