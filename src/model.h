// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nomouse {

enum class Type {
    Button, CheckBox, ComboBox, Edit, Hyperlink, Image, ListItem, List, Menu, MenuBar, MenuItem,
    ProgressBar, RadioButton, ScrollBar, Slider, Spinner, StatusBar, Tab, TabItem, Text, ToolBar,
    ToolTip, Tree, TreeItem, Custom, Group, Thumb, DataGrid, DataItem, Document, SplitButton,
    Window, Pane, Header, HeaderItem, Table, TitleBar, Separator, Unknown
};
std::string_view typeName(Type t);
Type typeFromName(std::string_view name);

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    int right() const { return x + w; }
    int bottom() const { return y + h; }
    bool touches(const Rect& o) const { return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom(); }
    bool holds(const Rect& o) const { return x <= o.x && y <= o.y && right() >= o.right() && bottom() >= o.bottom(); }
};

struct Element {
    int parent = -1;
    Type type = Type::Unknown;
    std::string name, className, automationId, framework;
    std::string accessKey, shortcut, help;
    Rect rect;
    bool enabled = true, offscreen = false;
    bool focusable = false;          // what the control says about itself, not what we saw
    bool clickable = false;          // has the Invoke pattern
    bool late = false;               // missing from the list until it got focus
    bool added = false;              // UI Automation left it out, the list of child windows had it
    std::optional<bool> tabStop;     // WS_TABSTOP, only for controls with their own window
    int down = -1, up = -1;          // where these arrow keys lead from here in a dialog
    bool readOnly = false;           // an edit box that only shows text
    int command = 0;                 // a toolbar button sends the menu command with this number
    bool popup = false;              // a button that opens something, a menu most of the time
};

// The only keys the walk can send. Enter, Space and Esc have no value here on purpose,
// and neither has F6: some file managers move files with it.
// Leave stands for the keys the user named with --leave, for a control that keeps Tab.
enum class Key { None, Tab, ShiftTab, CtrlTab, Leave };
std::string_view keyName(Key k);
Key keyFromName(std::string_view name);

struct Step {
    Key key = Key::None;
    int uia = -1;                    // element with focus according to UI Automation
    int win32 = -1;                  // element that owns the Win32 focus window
    bool menu = false;               // a menu has the keyboard
    bool away = false;               // another window came to the front
    bool strange = false;            // focus is on something missing from the element list
    std::optional<int> typed;        // change in the length of the focused text
    std::optional<bool> drawn;       // focus stayed where it was: did the picture of the window change?
    int ms = 0;                      // from the key to a settled answer
    // Pixels that changed with the focus and that the other control does not explain. Empty when nobody could tell.
    std::optional<int> came = {};    // for the control that got the focus
    std::optional<int> went = {};    // for the one that lost it
};

// Which cells of the window have something drawn in them, row by row.
struct Picture {
    static constexpr int cell = 8;   // pixels
    int x = 0, y = 0, cols = 0, rows = 0;
    std::vector<bool> busy;
};

// The inside of the window as it was on the screen, 0xRRGGBB per pixel.
struct Image {
    int x = 0, y = 0, w = 0, h = 0;
    std::vector<std::uint32_t> pixels;
};

// An entry of the menu bar, read without opening anything.
struct MenuEntry {
    std::string path;                // File > Open...
    std::string name;                // Open...
    std::string keys;                // Alt+F O, empty when an entry on the way has no letter
    std::string shortcut;            // Ctrl+O
    int id = 0;                      // the command it sends
};

struct Recording {
    std::string program, title, className;
    Rect window;
    std::vector<Element> elements;   // parents come before their children, 0 is the window
    Step start;                      // focus before the first key
    std::vector<Step> steps;
    std::vector<MenuEntry> menu;
    Picture picture;                 // empty when it could not be taken
    Image shot;                      // for the picture with the findings, never saved with the walk
    bool sameWindow = false;         // the opening keys brought up no new window
    std::string leave;               // the keys behind Key::Leave, empty when there are none
    std::vector<std::string> notes;  // what had to be done before the walk could go on
    std::string cut;                 // why the recorder ended the walk early
    std::string problem;             // set when the recorder could not work at all
};

Recording readRecording(std::string_view json);   // throws std::runtime_error
std::string writeRecording(const Recording& r);

}
