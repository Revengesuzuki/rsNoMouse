// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for a program with a borrowed name, see search.cmake. It leaves a note next to itself that says it ran, and does nothing else.
// With an argument it leaves no note.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>

#include <string>

int wmain(int argc, wchar_t**) {
    if (argc > 1) return SetConsoleOutputCP(CP_UTF8) ? 0 : 1;     // the other use: a program that leaves the console changed
    wchar_t self[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const HANDLE note = CreateFileW((std::wstring(self) + L".ran").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (note != INVALID_HANDLE_VALUE) CloseHandle(note);
    return 0;
}
