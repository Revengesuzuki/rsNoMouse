// SPDX-License-Identifier: GPL-3.0-or-later
// A library with a borrowed name, see calling.ps1. Whoever loads it, it leaves a note next to itself and does nothing else.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>

#include <string>

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    wchar_t name[MAX_PATH] = L"";
    GetModuleFileNameW(self, name, MAX_PATH);
    const HANDLE note = CreateFileW((std::wstring(name) + L".ran").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (note != INVALID_HANDLE_VALUE) CloseHandle(note);
    return TRUE;
}
