// SPDX-License-Identifier: GPL-3.0-or-later
// Window, tree and key helpers. Nothing in here knows about walks or verdicts.
#pragma once
#include <windows.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <uiautomation.h>

namespace screen {

template <class T> struct Com {
    T* p = nullptr;
    Com() = default;
    explicit Com(T* raw) : p(raw) {}
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    Com(Com&& o) noexcept : p(o.p) { o.p = nullptr; }
    Com& operator=(Com&& o) noexcept { std::swap(p, o.p); return *this; }
    ~Com() { if (p) p->Release(); }
    T** put() { if (p) { p->Release(); p = nullptr; } return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

// The file behind the name of a program. A name without a folder is looked for where Windows keeps its programs and in PATH.
// If one in the current folder has it as well, nobody knows which is meant, and "other" is the one from elsewhere.
std::wstring findProgram(const std::wstring& name, std::wstring& other);     // empty when there is none, or when it is not clear
std::wstring systemFolder();

// A program we started, with its children. A job object makes sure they all end with us.
class Program {
public:
    Program() = default;
    ~Program();
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
    bool start(const std::wstring& file, const std::wstring& commandLine, std::string& error);     // the whole path of the file, Windows is not to look for it
    bool missing() const { return missing_; }    // it did not start because there is no such file
    bool owns(HWND w);
    HWND mainWindow();
    void stop();                     // and waits until they are gone, five seconds at most. May be called from another thread
private:
    HANDLE job_ = nullptr, process_ = nullptr;
    bool missing_ = false;
};

// Calls into a program that hangs never come back. Whoever waits for us can ask how long we have been quiet.
void alive();
ULONGLONG quietFor();

// The inside of a window as it is on the screen.
struct Shot {
    int x = 0, y = 0, w = 0, h = 0;
    std::vector<DWORD> pixels;
};
Shot shoot(HWND w);                  // without the taskbar where it lies over the window
int differences(const Shot& a, const Shot& b);   // pixels that differ clearly, -1 when the sizes do

bool inSight(HWND w, const RECT& r); // lies in the window, and no other window covers its middle or a corner

bool elevatedAbove(HWND w);          // runs with higher rights than we do, so it ignores our keys
bool bringToFront(HWND w);
HWND dialogOf(HWND w);               // the dialog that has locked this window, or the window itself
std::string titleOf(HWND w);
// Gives the front to a small window of our own for a moment, as if somebody had switched to another program and back.
bool leaveAndReturn(HWND w);
void press(const std::vector<WORD>& keys);
void letGo();                        // no key stays down, and none is pressed after this. For the end, from any thread

// The entries of the menu bar with everything below them. Windows keeps this list, so nothing is opened
// and the program is not asked. What it fills in only when a menu opens is missing.
struct Entry {
    std::wstring path, name, keys, shortcut;
    int id = 0;
};

struct Node {
    int parent = -1;
    CONTROLTYPEID type = 0;
    std::wstring name, className, automationId, framework, accessKey, shortcut, help;
    RECT rect{};
    bool enabled = true, offscreen = false, focusable = false, clickable = false;
    bool added = false;              // UI Automation left it out, the list of child windows had it
    std::optional<bool> tabStop;
    int down = -1, up = -1;          // where these arrow keys lead in a dialog
    bool readOnly = false;
    int place = 0;                   // buttons of a Win32 toolbar: which one it is, from 1
    int command = 0;                 // and the menu entry that sends the same command, by its number
    bool popup = false;              // can be opened, like a button with a menu
    HWND window = nullptr;
};

std::vector<Entry> menuOf(HWND w);
// Asks every toolbar for the commands of the menu.
void matchToolbars(std::vector<Node>& nodes, const std::vector<Entry>& menu);

class Tree {
public:
    bool open(std::string& error);
    // Reads everything under the window, then adds child windows that UI Automation left out.
    // Returns false when it had to stop early, because of the time or because there is too much.
    bool read(HWND w, std::vector<Node>& out);
    bool tooMany() const { return many_; }
    // Index of the focused element. One that the last read had missed is added to the list,
    // except items of lists and the like, which stand for their owner.
    // -1: UI Automation says nothing. -2: focus is outside the window.
    int focused(std::vector<Node>& list);
    std::optional<int> focusedTextLength();
    std::optional<RECT> focusedRect();           // where the focused element is now, not where it was when the list was read
    // Presses the button with this name. 1 done, 0 there is none, -1 there are several or it did not work.
    int press(HWND w, const std::wstring& name);
private:
    Com<IUIAutomationElement> focus();
    int madeAnew(IUIAutomationElement* e, const std::vector<int>& old, int place, const std::vector<Node>& list);
    std::vector<int> id(IUIAutomationElement* e);
    Node describe(IUIAutomationElement* e, int parent);
    void walk(IUIAutomationElement* e, int parent, int depth, std::vector<Node>& out, bool onlyNew = false);
    void addChildWindows(HWND top, std::vector<Node>& out);
    void addDialogKeys(HWND top, std::vector<Node>& out);
    Com<IUIAutomation> ui_;
    Com<IUIAutomationCacheRequest> wants_;
    Com<IUIAutomationTreeWalker> walker_;
    std::map<std::vector<int>, int> index_;
    HWND top_ = nullptr;             // the window that was read last
    int read_ = 0;                   // so many elements it had then, the rest of the list came later
    ULONGLONG deadline_ = 0;
    bool cut_ = false, many_ = false;
    bool restless_ = false;          // the program gives out a new id with every question
};

}
