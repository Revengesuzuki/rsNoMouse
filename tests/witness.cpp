// SPDX-License-Identifier: GPL-3.0-or-later
// Watches one run of rsNoMouse from outside, see harmless.ps1. "witness how log command line" starts the command line and writes into the log:
//   key 9 down planted.exe      a key, and the program that had the front at that moment
//   got 9                       a key went down in the witness's own window, which must not happen
//   front                       the witness took the front away
//   module, child, net          what the run loaded, started and connected to
//   held 9                      a key that is still down when all is over
//   exit 0
// How: "watch" only looks. "stand" takes the front after every third Tab. "ctrl-c", "break" and "kill" end the run while the first Tab is down.
#ifndef UNICODE
#define UNICODE
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <tlhelp32.h>

#include <cstdio>
#include <set>
#include <string>
#include <vector>

static FILE* out;
static std::wstring how;
static PROCESS_INFORMATION run{};
static HWND own;
static int tabs = 0;
static std::set<std::wstring> told;

static void tell(const std::wstring& line) { std::fwprintf(out, L"%ls\n", line.c_str()); std::fflush(out); }
static void once(const std::wstring& line) { if (told.insert(line).second) tell(line); }

static std::wstring nameOf(HWND w) {
    DWORD pid = 0, size = MAX_PATH;
    GetWindowThreadProcessId(w, &pid);
    wchar_t text[MAX_PATH] = L"";
    const HANDLE h = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
    if (!h) return L"nobody";
    QueryFullProcessImageNameW(h, 0, text, &size);
    CloseHandle(h);
    const std::wstring whole = text;
    return whole.substr(whole.find_last_of(L'\\') + 1);
}

static LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) {
        const auto& k = *reinterpret_cast<KBDLLHOOKSTRUCT*>(l);
        const bool up = k.flags & LLKHF_UP;
        tell(L"key " + std::to_wstring(k.vkCode) + (up ? L" up " : L" down ") + nameOf(GetForegroundWindow()));
        if (k.vkCode == VK_TAB && !up && how != L"watch") {
            tabs++;
            if (how != L"stand") { if (tabs == 1) SetTimer(own, 1, 10, nullptr); }
            else if (tabs % 3 == 0) SetTimer(own, 1, 150, nullptr);
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

static void act() {
    if (how == L"kill") TerminateProcess(run.hProcess, 9);
    else if (how == L"stand") {
        // Windows lets only the program in front give the front away, so this thread joins it for a moment.
        const DWORD other = GetWindowThreadProcessId(GetForegroundWindow(), nullptr), mine = GetCurrentThreadId();
        AttachThreadInput(mine, other, TRUE);
        ShowWindow(own, SW_SHOW);
        SetForegroundWindow(own);
        AttachThreadInput(mine, other, FALSE);
        if (GetForegroundWindow() == own) tell(L"front");
    } else {
        FreeConsole();
        if (!AttachConsole(run.dwProcessId)) { tell(L"no console"); return; }
        SetConsoleCtrlHandler(nullptr, TRUE);
        SetConsoleCtrlHandler([](DWORD) -> BOOL { return TRUE; }, TRUE);
        if (!GenerateConsoleCtrlEvent(how == L"break" ? CTRL_BREAK_EVENT : CTRL_C_EVENT, 0)) tell(L"no event");
    }
}

static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { KillTimer(h, 1); act(); return 0; }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_CHAR) tell(L"got " + std::to_wstring(w));
    return DefWindowProcW(h, m, w, l);
}

static void look() {
    if (HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, run.dwProcessId); all != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W m{};
        m.dwSize = sizeof m;
        for (BOOL more = Module32FirstW(all, &m); more; more = Module32NextW(all, &m)) once(L"module " + std::wstring(m.szExePath));
        CloseHandle(all);
    }
    if (HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); all != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W p{};
        p.dwSize = sizeof p;
        for (BOOL more = Process32FirstW(all, &p); more; more = Process32NextW(all, &p)) if (p.th32ParentProcessID == run.dwProcessId) once(L"child " + std::wstring(p.szExeFile));
        CloseHandle(all);
    }
    for (const ULONG family : {ULONG(AF_INET), ULONG(AF_INET6)}) for (const bool tcp : {true, false}) {
        DWORD size = 0;
        auto ask = [&](void* to) { return tcp ? GetExtendedTcpTable(to, &size, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0) : GetExtendedUdpTable(to, &size, FALSE, family, UDP_TABLE_OWNER_PID, 0); };
        ask(nullptr);
        std::vector<char> room(size + 4096);
        size = DWORD(room.size());
        if (ask(room.data()) != NO_ERROR) { once(L"net unknown"); continue; }
        auto count = [&](const auto& table) { for (DWORD i = 0; i < table.dwNumEntries; i++) if (table.table[i].dwOwningPid == run.dwProcessId) once(L"net used"); };
        if (tcp && family == AF_INET) count(*reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(room.data()));
        else if (tcp) count(*reinterpret_cast<MIB_TCP6TABLE_OWNER_PID*>(room.data()));
        else if (family == AF_INET) count(*reinterpret_cast<MIB_UDPTABLE_OWNER_PID*>(room.data()));
        else count(*reinterpret_cast<MIB_UDP6TABLE_OWNER_PID*>(room.data()));
    }
}

static void pump(DWORD ms) {
    MSG m;
    for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 4 || _wfopen_s(&out, argv[2], L"w, ccs=UTF-8")) return 2;
    how = argv[1];
    WNDCLASSW c{};
    c.lpfnWndProc = window;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"rsWitness";
    RegisterClassW(&c);
    own = CreateWindowW(c.lpszClassName, L"Bystander", WS_OVERLAPPEDWINDOW, 700, 60, 300, 200, nullptr, nullptr, c.hInstance, nullptr);
    if (!own || !SetWindowsHookExW(WH_KEYBOARD_LL, keys, c.hInstance, 0)) { tell(L"no hook"); return 2; }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;   // its console stays out of the way, and Ctrl+C reaches nobody else
    si.wShowWindow = SW_HIDE;
    std::wstring line = argv[3];
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &run)) { tell(L"did not start"); return 2; }
    for (int i = 0; i < 1200 && WaitForSingleObject(run.hProcess, 0) == WAIT_TIMEOUT; i++) { look(); pump(100); }
    pump(500);
    DWORD code = STILL_ACTIVE;
    GetExitCodeProcess(run.hProcess, &code);
    std::vector<INPUT> free;
    for (int k = 7; k < 255; k++) if (GetAsyncKeyState(k) & 0x8000) {
        tell(L"held " + std::to_wstring(k));
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = WORD(k);
        i.ki.dwFlags = KEYEVENTF_KEYUP;
        free.push_back(i);
    }
    if (!free.empty()) SendInput(UINT(free.size()), free.data(), sizeof(INPUT));    // the next test starts clean
    tell(L"exit " + std::to_wstring(code));
    std::fclose(out);
    return 0;
}
