// SPDX-License-Identifier: GPL-3.0-or-later
// Up to the first "From here on", most cases are wrong alarms that the first trial on real programs produced.
#include "../src/picture.h"
#include "../src/report.h"
#include "check.h"
#include "window.h"

#include <chrono>
#include <cstdio>

using namespace nomouse;

static const Finding* about(const Report& r, int element) {
    for (auto& f : r.findings) if (f.element == element) return &f;
    return nullptr;
}
static std::string why(const Report& r, int element) { auto f = about(r, element); return f ? f->why : ""; }
static bool is(const Report& r, int element, Verdict v) { auto f = about(r, element); return f && f->verdict == v; }

TEST("a window where Tab reaches everything") {
    FakeWindow w;
    w.stop(Type::Edit, "Name");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    Report r = w.run();
    CHECK(r.findings.empty());
    CHECK(r.exitCode() == 0);
    CHECK(r.controls == 3 && r.focused == 3);
}

TEST("a button without a Tab stop is unreachable") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int b = w.add(Type::Button, "Reset");
    w[b].tabStop = false;                          // Win32 still says it is focusable
    Report r = w.run();
    CHECK(is(r, b, Verdict::Unreachable));
    CHECK(r.findings.size() == 1);
}

TEST("a control that says it can take focus is only unsure") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int a = w.add(Type::Button, "New profile");
    w[a].tabStop = true;
    int b = w.add(Type::Button, "Import");
    Report r = w.run();
    CHECK(is(r, a, Verdict::Unsure));
    CHECK(is(r, b, Verdict::Unsure));
    CHECK(r.exitCode() == 0);
}

TEST("a declared access key or shortcut is another way") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int a = w.dead(Type::Button, "Print"), b = w.dead(Type::Button, "Play (Space)"), c = w.dead(Type::Button, "Next");
    w[a].accessKey = "Alt+P";
    w[c].help = "Next frame (Alt+\xE2\x86\x92)";
    int d = w.dead(Type::Button, "Save");
    w[d].shortcut = "Ctrl+S";
    int label = w.add(Type::Text, "Path:");
    w[label].accessKey = "Alt+A";
    int e = w.dead(Type::Edit, "Path:");
    Report r = w.run();
    for (int i : {a, b, c, d, e}) CHECK(is(r, i, Verdict::OtherKey));
    CHECK(r.exitCode() == 0);
}

TEST("parts of a control are not controls") {
    FakeWindow w;
    int split = w.stop(Type::Button, "Browse...");
    w.stop(Type::Button, "OK");
    int arrow = w.dead(Type::SplitButton, "More ways to browse", split);
    int slider = w.stop(Type::Slider, "Volume");
    int page = w.dead(Type::Button, "Page left", slider);
    int combo = w.stop(Type::ComboBox, "Unit");
    int open = w.dead(Type::Button, "Open", combo);
    int spin = w.stop(Type::Spinner, "Count");
    int more = w.dead(Type::Button, "More", spin);
    Report r = w.run();
    for (int i : {arrow, page, open, more}) CHECK(!about(r, i));
    CHECK(r.exitCode() == 0);
}

TEST("controls outside the window are skipped") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int b = w.dead(Type::Button, "Float");
    w[b].rect = {-526, -595, 16, 16};
    int c = w.dead(Type::Button, "Hidden");
    w[c].offscreen = true;
    int d = w.dead(Type::Button, "Disabled");
    w[d].enabled = false;
    int e = w.dead(Type::Button, "Flat");
    w[e].rect.h = 0;
    Report r = w.run();
    CHECK(r.findings.empty());
    CHECK(r.controls == 2);
}

TEST("window buttons drawn by the program") {
    FakeWindow w;
    w.stop(Type::Button, "Start");
    w.stop(Type::Button, "Help");
    int c = w.dead(Type::Button, "");
    w[c].automationId = "CloseButton";
    w[c].rect = {950, 2, 46, 30};
    int far = w.dead(Type::Button, "Close");      // same word, but down in the page
    w[far].rect = {400, 500, 80, 30};
    Report r = w.run();
    CHECK(is(r, c, Verdict::OtherKey));
    CHECK(is(r, far, Verdict::Unreachable));
}

TEST("an icon and its text count once") {
    FakeWindow w;
    w.stop(Type::Button, "Export");
    w.stop(Type::Button, "Help");
    int icon = w.dead(Type::Image, "Advanced view"), text = w.dead(Type::Button, "Advanced view");
    w[icon].clickable = true;
    w[icon].rect = {100, 600, 20, 20};
    w[text].rect = {124, 600, 120, 20};
    Report r = w.run();
    CHECK(r.findings.size() == 1);
    CHECK(is(r, text, Verdict::Unreachable));
    CHECK(about(r, text)->count == 2);
}

TEST("two buttons with one name in different places count twice") {
    FakeWindow w;
    w.stop(Type::Button, "Export");
    w.stop(Type::Button, "Help");
    int a = w.dead(Type::Button, "Remove"), b = w.dead(Type::Button, "Remove");
    w[a].rect = {100, 100, 80, 20};
    w[b].rect = {100, 400, 80, 20};
    Report r = w.run();
    CHECK(is(r, a, Verdict::Unreachable) && is(r, b, Verdict::Unreachable));
}

TEST("nested clickable pieces") {
    FakeWindow w;
    w.stop(Type::Button, "Export");
    w.stop(Type::Button, "Help");
    int area = w.dead(Type::Button, "Drop files here");
    w[area].rect = {100, 100, 700, 400};
    int nameless = w.dead(Type::Button, "", area), inner = w.dead(Type::Button, "Show more", area), icon = w.dead(Type::Image, "Show more", inner);
    w[icon].clickable = true;
    Report r = w.run();
    CHECK(is(r, area, Verdict::Unsure));
    CHECK(is(r, inner, Verdict::Unreachable));
    CHECK(!about(r, nameless) && !about(r, icon));
}

TEST("a clickable picture is not claimed to be a control") {
    FakeWindow w;
    w.stop(Type::Button, "Export");
    w.stop(Type::Button, "Help");
    int icon = w.dead(Type::Image, "Logo");
    w[icon].clickable = true;
    Report r = w.run();
    CHECK(is(r, icon, Verdict::Unsure));
}

TEST("the same command somewhere else") {
    FakeWindow w;
    w.stop(Type::Button, "Export");
    w.stop(Type::Button, "Help");
    int b = w.dead(Type::Button, "&Export");
    w[b].rect = {600, 600, 80, 20};
    CHECK(is(w.run(), b, Verdict::Unsure));
}

TEST("UI Automation is silent but Win32 knows the focus") {
    FakeWindow w;
    int a = w.stop(Type::Edit, "Filter"), b = w.stop(Type::Tab, "Pages"), c = w.stop(Type::List, "Log");
    w.silentUia = {b, c};
    Report r = w.run();
    CHECK(r.complete);
    CHECK(r.focused == 3);
    CHECK(!about(r, a) && !about(r, b) && !about(r, c));
}

TEST("the two focus sources disagree") {
    FakeWindow w;
    int a = w.stop(Type::Button, "One"), b = w.stop(Type::Button, "Two");
    int c = w.dead(Type::Button, "Three");
    w.win32Says[b] = a;
    CHECK(is(w.run(), c, Verdict::Unsure));
}

TEST("Win32 names the box, UI Automation the item inside") {
    FakeWindow w;
    int list = w.add(Type::List, "Files"), item = w.stop(Type::ListItem, "a.txt", list);
    w.stop(Type::Button, "OK");
    int c = w.dead(Type::Button, "Three");
    w.win32Says[item] = list;
    Report r = w.run();
    CHECK(is(r, c, Verdict::Unreachable));
    CHECK(!about(r, list));
}

TEST("focus on something that is not in the list") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    w.stop(Type::Button, "Two");
    int c = w.dead(Type::Button, "Three");
    w.strangeAt = 1;
    Report r = w.run();
    CHECK(!about(r, c) && r.exitCode() == 2);
    CHECK(r.findings[0].why.find("Tab left out 1 control: Button \"Three\"") != std::string::npos);
}

TEST("controls that show up late") {
    FakeWindow w;
    int a = w.stop(Type::Button, "One"), b = w.stop(Type::Button, "Two"), c = w.dead(Type::Button, "Three");
    w[b].late = true;
    Report r = w.run();
    CHECK(!about(r, a) && !about(r, b) && !about(r, c));
    CHECK(r.exitCode() == 2 && r.findings.back().why.find("Tab left out 1 control") != std::string::npos);
    CHECK(r.findings.back().also == std::vector<int>({c}));
    // What has a key of its own stays in the report.
    w[c].accessKey = "Alt+T";
    CHECK(is(w.run(), c, Verdict::OtherKey));
    w[c].accessKey = "";
    // Without a name it may be a part of something that is missing as well.
    w[b].name = "";
    CHECK(is(w.run(), b, Verdict::Unsure) && w.run().exitCode() == 2);
    w[b].late = false;
    CHECK(is(w.run(), b, Verdict::NoName));
    w[b].late = true;
    w[b].name = "Two";
    // Something without a size was left out because nobody can see it, so the list is not worse for it.
    w[b].rect = {0, 0, 0, 0};
    CHECK(is(w.run(), c, Verdict::Unreachable));
}

TEST("nameless control outside the window") {
    FakeWindow w;
    int a = w.stop(Type::Edit, "");
    w.stop(Type::Button, "OK");
    w[a].rect = {-600, -500, 100, 50};
    CHECK(is(w.run(), a, Verdict::Unsure));
    // A second one gets no line of its own.
    int b = w.stop(Type::Button, "");
    w[b].rect = {-600, -400, 100, 50};
    const Report r = w.run();
    CHECK(r.count(Verdict::Unsure) == 1 && r.count(Verdict::NoName) == 0 && about(r, a)->count == 2 && about(r, a)->also == std::vector<int>{b});
    CHECK(about(r, a)->why == "this and 1 more without a name got focus although their place is outside the window");
}

TEST("an interrupted walk never blames a control") {
    for (int kind = 0; kind < 3; kind++) {
        FakeWindow w;
        w.stop(Type::Button, "One");
        w.stop(Type::Button, "Two");
        int c = w.dead(Type::Button, "Three");
        if (kind == 0) w.menuAt = 1;
        if (kind == 1) w.awayAt = 1;
        if (kind == 2) w.order.clear();
        Report r = w.run();
        CHECK(!about(r, c));
        CHECK(r.exitCode() == 2);
        CHECK(!r.complete);
    }
}

TEST("menu items as Tab stops") {
    FakeWindow w;
    int bar = w.add(Type::MenuBar, ""), file = w.stop(Type::MenuItem, "File", bar);
    w.stop(Type::Button, "Run");
    int lost = w.dead(Type::Button, "Lost");
    // Its entries cannot be seen, and one of them may do what the button does.
    CHECK(is(w.run(), lost, Verdict::Unsure));
    CHECK(about(w.run(), lost)->why.find("(File)") != std::string::npos);
    w.r.menu = {{"File > Open", "Open", "Alt+F O", "", 0}};
    CHECK(is(w.run(), lost, Verdict::Unreachable));
    w.r.menu.clear();
    w.now = file;
    w.swallows = {file};
    Report r = w.run();
    CHECK(!about(r, lost) && r.count(Verdict::Trap) == 0);
    CHECK(r.exitCode() == 2);
}

TEST("a walk in both directions is needed") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    w.stop(Type::Button, "Two");
    int c = w.dead(Type::Button, "Three");
    w.menuAt = 4;                                  // the way back
    Report r = w.run();
    CHECK(!about(r, c));
    CHECK(r.exitCode() == 2);
}

TEST("a control that swallows Tab is a trap") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int box = w.stop(Type::Edit, "Notes");
    w.stop(Type::Button, "Last");
    w.swallows = {box};
    int behind = w.dead(Type::Button, "Behind");
    Report r = w.run();
    CHECK(is(r, box, Verdict::Trap));
    CHECK(!about(r, behind));                      // not seen, so not judged
    CHECK(r.count(Verdict::NotChecked) == 1);
    CHECK(r.exitCode() == 1);
}

TEST("an area that may draw its own controls is no trap") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int area = w.stop(Type::Pane, "");
    w.swallows.insert(area);
    Report r = w.run();
    CHECK(is(r, area, Verdict::Unsure));
    CHECK(r.exitCode() == 2);
}

static void allDrawn(FakeWindow& w, int x, int y, int cols, int rows) {
    w.r.picture = {x, y, cols, rows, std::vector<bool>(size_t(cols) * size_t(rows), true)};
}

TEST("Tab that goes from cell to cell") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int table = w.stop(Type::Table, "Files");
    w.now = table;
    w.swallows = {table};
    CHECK(is(w.run(), table, Verdict::Trap));
    // The picture says that something moves, and nobody walked to the last cell.
    for (Step& s : w.r.steps) { s.drawn = true; s.typed.reset(); }
    w.r.steps.back().drawn = false;
    Report r = judge(w.r);
    CHECK(r.exitCode() == 2 && r.count(Verdict::Trap) == 0);
}

TEST("a drawn area is walked until the focus comes out") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int area = w.stop(Type::Pane, "");
    w.stop(Type::Button, "Cancel");
    w.inside[area] = 5;
    Report r = w.run();
    CHECK(r.walk.forward.end == End::Round);
    CHECK(r.exitCode() == 0);
    w.inside[area] = 1000;                         // never comes out
    r = w.run();
    CHECK(is(r, area, Verdict::Unsure));
    CHECK(int(w.r.steps.size()) < 3 * maxInside);
    w[area].type = Type::Edit;
    w.types.insert(area);                          // an editor does not get thirty tabs
    CHECK(w.run().walk.typed <= 2);
}

TEST("what nobody accounts for is not called clean") {
    FakeWindow w;
    int ok = w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w[ok].rect = {0, 0, 400, 80};
    allDrawn(w, 0, 0, 50, 10);
    Report r = w.run();
    CHECK(r.unexplained == 0);
    CHECK(r.exitCode() == 0);
    allDrawn(w, 0, 0, 50, 40);
    r = w.run();
    CHECK(r.unexplained >= maxUnexplained);
    CHECK(r.exitCode() == 2);
    // A pane over it explains nothing, a list does.
    int over = w.add(Type::Pane, "");
    w[over].rect = {0, 0, 400, 400};
    CHECK(w.run().exitCode() == 2);
    w[over].type = Type::Text;
    CHECK(w.run().exitCode() == 0);
}

TEST("a window that is a web page itself is no dialog in one") {
    FakeWindow w;
    w[w.stop(Type::Button, "OK")].rect = {0, 0, 400, 80};
    w.stop(Type::Button, "Cancel");
    for (auto& e : w.r.elements) e.framework = "Chrome";
    allDrawn(w, 0, 0, 50, 40);
    Report r = w.run();
    CHECK(r.unexplained >= maxUnexplained && r.count(Verdict::NotChecked) == 1);
    CHECK(r.exitCode() == 2);
}

TEST("a round without one control is not clean") {
    FakeWindow w;
    w.stop(Type::Pane, "One");
    w.stop(Type::Pane, "Two");
    w.add(Type::Button, "B", w.add(Type::ToolBar, "Bar"));
    Report r = w.run();
    CHECK(r.exitCode() == 2);
}

TEST("parts of Windows' own file dialog") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int b = w.dead(Type::Button, "Search");
    w[b].framework = "DirectUI";
    CHECK(is(w.run(), b, Verdict::Unsure));
    // The program can change neither its name nor what Tab does there.
    int bar = w.stop(Type::Edit, "");
    CHECK(is(w.run(), bar, Verdict::NoName));
    w[bar].framework = "DirectUI";
    Report r = w.run();
    CHECK(is(r, bar, Verdict::Unsure) && r.exitCode() == 0);
    w[bar].name = "Search";
    w.swallows = {bar};
    r = w.run();
    CHECK(is(r, bar, Verdict::Unsure) && r.count(Verdict::Trap) == 0);
    w[bar].framework = "Win32";
    CHECK(is(w.run(), bar, Verdict::Trap));
}

TEST("a walk that ran out of time says how far it came") {
    FakeWindow w;
    for (int i = 0; i < 9; i++) w.stop(Type::Button, "B" + std::to_string(i));
    w.run();
    w.r.steps.resize(4);
    for (Step& s : w.r.steps) s.ms = 2300;
    w.r.cut = "the walk took longer than 90 seconds";
    Report r = judge(w.r);
    CHECK(r.exitCode() == 2);
    CHECK(r.findings[0].why == "the walk took longer than 90 seconds. 4 keys went out until then, each took 2.3 seconds to settle");
}

TEST("Tab does nothing") {
    FakeWindow w;
    w.dead(Type::Button, "OK");
    w.now = 0;
    Report r = w.run();
    CHECK(r.count(Verdict::NotChecked) == 1);
    CHECK(r.findings[0].why.find("stays on the window itself") != std::string::npos);
    w.now = -1;
    CHECK(w.run().findings[0].why == "the focus could not be read");
    FakeWindow bare;
    Report b = bare.run();
    CHECK(b.findings.size() == 1);
    CHECK(b.findings[0].why == "the program shows no controls to UI Automation");
    for (Step& s : bare.r.steps) s.drawn = true;
    CHECK(judge(bare.r).findings[0].why.find("seems to handle Tab itself") != std::string::npos);
    for (Step& s : bare.r.steps) s.drawn = false;
    CHECK(judge(bare.r).findings[0].why.find("Nothing on the screen changed") != std::string::npos);
    CHECK(b.exitCode() == 2);
}

TEST("an editor that types a tab is not called a trap") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int box = w.stop(Type::Edit, "Notes");
    w.stop(Type::Button, "Last");
    w.swallows = {box};
    w.types = {box};
    Report r = w.run();
    CHECK(is(r, box, Verdict::Unsure));
    CHECK(r.count(Verdict::Trap) == 0);
    CHECK(r.exitCode() == 2);
}

TEST("Ctrl+Tab gets out of an editor") {
    {
        Key k = Key::CtrlTab;
        FakeWindow w;
        w.stop(Type::Button, "One");
        int box = w.stop(Type::Edit, "Notes");
        w.stop(Type::Button, "Last");
        w.leaves[box] = k;
        w.types = {box};
        int lost = w.dead(Type::Button, "Lost");
        Report r = w.run();
        CHECK(r.complete);
        CHECK(r.focused == 3);
        CHECK(!r.walk.leftWith.empty() && r.walk.leftWith[0].second == k);
        CHECK(is(r, lost, Verdict::Unreachable));
        CHECK(!about(r, box));
    }
}

TEST("a control that keeps Tab after everything else had the focus") {
    // Two controls. The walk starts on the first, and the second never lets go.
    FakeWindow w;
    int first = w.stop(Type::Button, "Browse"), path = w.stop(Type::Edit, "Path");
    w.now = first;
    w.swallows = {path};
    Report r = w.run();
    CHECK(is(r, path, Verdict::Unsure) && why(r, path).find("had the focus earlier") != std::string::npos);
    CHECK(r.findings.size() == 1 && r.exitCode() == 2);
    // One that Tab does not stop at anyway is not waiting for it.
    w[first].tabStop = false;
    w.now = first;
    r = w.run();
    CHECK(r.findings.empty() && r.exitCode() == 0);
    w[first].tabStop.reset();
    // A third one that never had the focus makes it a trap.
    w.add(Type::Button, "Last");
    w.now = first;
    CHECK(is(w.run(), path, Verdict::Trap));
}

TEST("Shift+Tab does not come round") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int notes = w.stop(Type::Edit, "Notes");
    w.stop(Type::Button, "Two");
    int left = w.dead(Type::Button, "Forgotten");
    CHECK(is(w.run(), left, Verdict::Unreachable));
    // Only half of the evidence is there now.
    w.leaves[notes] = Key::Tab;
    Report r = w.run();
    CHECK(is(r, left, Verdict::Unsure) && why(r, left) == "Tab made a full round without stopping here, but Shift+Tab did not get past Edit \"Notes\"");
    CHECK(r.exitCode() == 0);
    // In a window with one stop both stay there, and that is a full round.
    FakeWindow one;
    one.stop(Type::Edit, "Name");
    left = one.dead(Type::Button, "Forgotten");
    CHECK(is(one.run(), left, Verdict::Unreachable));
}

TEST("only Shift+Tab leads out, and to everything else") {
    FakeWindow w;
    int notes = w.stop(Type::Edit, "Notes");
    int ok = w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.leaves[notes] = Key::ShiftTab;
    Report r = w.run();
    CHECK(r.focused == 3 && is(r, notes, Verdict::Unsure) && !about(r, ok));
    CHECK(why(r, notes) == "Tab and Ctrl+Tab do not leave it, Shift+Tab does");
    CHECK(r.exitCode() == 2);
}

TEST("a window with one stop is not a trap") {
    FakeWindow w;
    int list = w.stop(Type::List, "Files");
    int path = w.add(Type::ComboBox, "");
    w[path].tabStop = false;
    Report r = w.run();
    CHECK(r.count(Verdict::Trap) == 0);
    CHECK(!about(r, list));
    CHECK(is(r, path, Verdict::Unsure));
    CHECK(r.exitCode() == 0);
}

TEST("stuck on the first control while others wait") {
    FakeWindow w;
    int a = w.stop(Type::Edit, "Code");
    int b = w.stop(Type::Button, "Run");
    w.now = a;
    w.swallows = {a};
    Report r = w.run();
    CHECK(is(r, a, Verdict::Trap));
    CHECK(!about(r, b));
}

TEST("a toolbar is one line") {
    FakeWindow w;
    w.stop(Type::Edit, "Text");
    int bar = w.add(Type::ToolBar, "Main");
    w.stop(Type::Button, "New", bar);
    for (auto n : {"Open", "Save", "Cut"}) w.dead(Type::Button, n, bar);
    int other = w.dead(Type::ToolBar, "Extra");
    for (auto n : {"Bold", "Italic"}) w.dead(Type::Button, n, other);
    Report r = w.run();
    CHECK(r.findings.size() == 2);
    CHECK(is(r, bar, Verdict::ArrowKeys) && about(r, bar)->count == 3);
    CHECK(is(r, other, Verdict::Unsure) && about(r, other)->count == 2);
    CHECK(about(r, other)->also == std::vector<int>({other + 1, other + 2}));
    CHECK(r.exitCode() == 0);
    // When the list was incomplete one line stands for all of them, and it still knows them.
    w[1].late = true;
    r = w.run();
    CHECK(r.findings.back().verdict == Verdict::NotChecked && r.findings.back().also == std::vector<int>({other + 1, other + 2}));
}

TEST("tab strips") {
    FakeWindow w;
    int strip = w.add(Type::Tab, "Pages"), page = w.add(Type::TabItem, "General", strip);
    w[page].rect = {20, 40, 80, 24};
    int cross = w.dead(Type::Button, "Close", page);
    w[cross].rect = {84, 44, 14, 14};
    int in = w.stop(Type::CheckBox, "Sound", page), lost = w.dead(Type::CheckBox, "Pictures", page);
    w.stop(Type::Button, "OK");
    Report r = w.run();
    CHECK(!about(r, in));
    CHECK(is(r, lost, Verdict::Unreachable));       // content of the page, although it hangs under the tab
    CHECK(is(r, strip, Verdict::Unsure));           // a stop inside the page says nothing about the strip
    CHECK(is(r, page, Verdict::ArrowKeys) || is(r, page, Verdict::Unsure));
    CHECK(!about(r, cross));
}

TEST("radio buttons") {
    FakeWindow w;
    int g = w.add(Type::Group, "Color");
    w.stop(Type::RadioButton, "Red", g);
    int green = w.add(Type::RadioButton, "Green", g);
    w[green].tabStop = false;
    int h = w.add(Type::Group, "Size");
    int s = w.add(Type::RadioButton, "Small", h), l = w.add(Type::RadioButton, "Large", h);
    w[s].tabStop = w[l].tabStop = false;
    w.stop(Type::Button, "OK");
    Report r = w.run();
    CHECK(!about(r, green));
    CHECK(is(r, s, Verdict::Unreachable));
    CHECK(!about(r, l));
}

TEST("buttons inside list items") {
    FakeWindow w;
    int list = w.stop(Type::List, "Mails");
    w.stop(Type::Button, "Write");
    for (int i = 0; i < 3; i++) w.dead(Type::Button, "Delete", w.add(Type::ListItem, "Mail", list));
    Report r = w.run();
    CHECK(r.findings.size() == 1);
    CHECK(is(r, list, Verdict::ArrowKeys) && about(r, list)->count == 3);
}

TEST("names") {
    FakeWindow w;
    int a = w.stop(Type::Button, " "), b = w.stop(Type::Button, ""), c = w.stop(Type::List, ""), d = w.stop(Type::Pane, "");
    w[b].help = "Record";
    int never = w.dead(Type::Button, "");
    Report r = w.run();
    CHECK(is(r, a, Verdict::NoName));
    CHECK(is(r, b, Verdict::Unsure));
    CHECK(is(r, c, Verdict::Unsure));
    CHECK(!about(r, d));
    CHECK(is(r, never, Verdict::Unsure));           // no focus, no name: maybe just a piece
}

TEST("a nameless link around a text") {
    FakeWindow w;
    int link = w.stop(Type::Hyperlink, "");
    w.dead(Type::Text, "Preferences", link);
    w.stop(Type::Button, "OK");
    CHECK(is(w.run(), link, Verdict::Unsure));
}

TEST("a file list with editable cells is one stop") {
    FakeWindow w;
    int list = w.add(Type::List, "Files"), item = w.stop(Type::ListItem, "a.txt", list);
    for (int i = 0; i < 3; i++) w.add(Type::Edit, "Size", w.add(Type::ListItem, "b.txt", list));
    Report r = w.run();
    CHECK(!about(r, item));
    CHECK(r.exitCode() == 0);
}

TEST("a loop that forgets the first controls") {
    FakeWindow w;
    int a = w.stop(Type::Button, "One"), b = w.stop(Type::Button, "Two"), c = w.stop(Type::Button, "Three");
    w.jump[c] = b;
    Report r = w.run();
    CHECK(r.count(Verdict::Trap) == 0);
    CHECK(!about(r, a) && !about(r, b));           // Shift+Tab does get back
}

TEST("a loop in both directions") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int b = w.stop(Type::Button, "Two"), c = w.stop(Type::Button, "Three");
    w.jump[c] = b;
    w.jumpBack[b] = c;
    Report r = w.run();
    CHECK(is(r, b, Verdict::Unsure) && about(r, b)->count == 1);
    CHECK(r.count(Verdict::Trap) == 0);
}

TEST("toolkit habits") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int layout = w.dead(Type::List, "Items"), label = w.dead(Type::Custom, "Digits:"), dock = w.dead(Type::Button, "Float"), list = w.dead(Type::List, "Files");
    w[layout].className = "ItemsControl";          // WPF
    w[label].framework = "Qt";
    w[label].clickable = true;
    w[dock].className = "QDockWidgetTitleButton";
    Report r = w.run();
    CHECK(!about(r, layout) && !about(r, label));
    CHECK(is(r, dock, Verdict::Unsure));
    CHECK(is(r, list, Verdict::Unsure));
}

TEST("nothing to look at") {
    FakeWindow w;
    CHECK(w.run().exitCode() == 2);
    Recording none;
    CHECK(judge(none).exitCode() == 2);
    none.problem = "the program runs as administrator";
    Report r = judge(none);
    CHECK(r.exitCode() == 2);
    CHECK(r.findings.size() == 1 && r.findings[0].why == none.problem);
}

TEST("in a dialog the arrow keys reach what Tab leaves out") {
    FakeWindow w;
    int ok = w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int a = w.add(Type::Button, "Reset"), b = w.add(Type::Button, "Browse");
    w[a].tabStop = w[b].tabStop = false;
    w[ok].down = a;
    w[a].up = ok;
    Report r = w.run();
    CHECK(is(r, a, Verdict::ArrowKeys));
    CHECK(is(r, b, Verdict::Unreachable));
    // The arrows only help from a control that got the focus itself.
    int shut = w.add(Type::Button, "Never");
    w[shut].tabStop = false;
    w[ok].down = -1;
    w[shut].down = a;
    CHECK(is(w.run(), a, Verdict::Unreachable));
    // They go on from one to the next.
    w[ok].up = shut;
    r = w.run();
    CHECK(is(r, shut, Verdict::ArrowKeys));
    CHECK(is(r, a, Verdict::ArrowKeys));
    CHECK(about(r, a)->why.find("from Button \"OK\"") != std::string::npos);
}

TEST("Enter and Esc press two buttons of a dialog") {
    FakeWindow w;
    w.stop(Type::Edit, "Name");
    w.stop(Type::Edit, "Folder");
    int a = w.add(Type::Button, "Close");
    w[a].tabStop = false;
    w[a].shortcut = "Esc";
    Report r = w.run();
    CHECK(is(r, a, Verdict::OtherKey));
    CHECK(about(r, a)->why.find("in a Windows dialog Esc presses it") != std::string::npos);
}

TEST("a label with a key leads to the button behind it") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int label = w.add(Type::Text, "Color:");
    w[label].accessKey = "Alt+C";
    int a = w.add(Type::Button, "Choose"), b = w.add(Type::ComboBox, "Font");
    w[a].tabStop = w[b].tabStop = false;
    w[b].accessKey = "Down";                       // Qt says this about every combo box
    Report r = w.run();
    CHECK(is(r, a, Verdict::OtherKey));
    CHECK(is(r, b, Verdict::Unreachable));
}

TEST("the inner part of a box with a name") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int box = w.add(Type::ComboBox, "Comment:"), bare = w.add(Type::ComboBox, "");
    int a = w.stop(Type::Edit, "", box), b = w.stop(Type::Edit, "", bare), c = w.stop(Type::Button, "", box);
    Report r = w.run();
    CHECK(is(r, a, Verdict::Unsure));
    CHECK(is(r, b, Verdict::NoName));
    CHECK(is(r, c, Verdict::NoName));
}

TEST("opening keys that end in a menu") {
    FakeWindow w;
    int m = w.stop(Type::Menu, "File");
    w.stop(Type::MenuItem, "Open", m);
    w.dead(Type::Button, "OK");
    CHECK(w.run().findings[0].why == "the keyboard stayed inside a menu");
    w.r.sameWindow = true;
    CHECK(w.run().findings[0].why.find("the opening keys opened a menu") == 0);
}

TEST("when Tab stops at no control, none of them is to blame") {
    FakeWindow w;
    w.stop(Type::Text, "Welcome");
    int a = w.add(Type::Button, "Go");
    w[a].tabStop = false;
    Report r = w.run();
    CHECK(!about(r, a) && r.findings.size() == 1);
    CHECK(r.exitCode() == 2 && r.findings[0].why.find("the only control did not get the focus") != std::string::npos);
}

TEST("boxes that Tab leaves out") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int combo = w.add(Type::ComboBox, "Cluster:"), shown = w.add(Type::Edit, "Total");
    w[w.add(Type::Button, "Open", combo)].focusable = false;       // the arrow of the combo box
    w[combo].tabStop = w[shown].tabStop = false;
    w[shown].readOnly = true;
    Report r = w.run();
    CHECK(is(r, combo, Verdict::Unreachable));
    CHECK(is(r, shown, Verdict::Unsure));
    // Once it has the focus, a screen reader has to say something.
    int seen = w.stop(Type::Edit, "");
    w[seen].readOnly = true;
    CHECK(is(w.run(), seen, Verdict::NoName));
    w[seen].name = "Path";
    int help = w.dead(Type::Button, "?");
    CHECK(is(w.run(), help, Verdict::Unsure));
}

TEST("the menu has the same command") {
    using P = std::pair<Verdict, std::string>;
    auto look = [](const char* name, const char* id, const char* framework = "Win32", const char* window = "Main") {
        FakeWindow w;
        w.r.className = window;
        w.r.menu = {{"File > Open...", "Open...", "Alt+F O", "Ctrl+O", 101}, {"Edit > Reset", "Reset", "Alt+E R", "", 102}, {"View > entry 1", "", "", "", 103}};
        w.stop(Type::Button, "OK");
        w.stop(Type::Button, "Cancel");
        int b = w.add(Type::Button, name);
        w[b].tabStop = false;
        w[b].automationId = id;
        w[b].framework = framework;
        Report r = w.run();
        return r.findings.empty() ? P{Verdict::Trap, ""} : P{r.findings[0].verdict, r.findings[0].why};
    };
    CHECK(look("Open a file", "101") == P(Verdict::OtherKey, "Tab does not stop here; the menu entry \"File > Open...\" (Alt+F O, or Ctrl+O) sends the same command"));
    CHECK(look("", "102").first == Verdict::OtherKey);
    CHECK(look("Anything", "103").first == Verdict::OtherKey);
    // One number can mean two things when the names have nothing in common.
    CHECK(look("Delete", "102").first == Verdict::Unreachable);
    CHECK(look("Reset", "7").first == Verdict::Unsure);
    CHECK(look("Reset (all)", "7").first == Verdict::Unsure);
    CHECK(look("Reset", "102", "WinForm").first == Verdict::Unsure);
    CHECK(look("Reset", "102", "Win32", "TMainForm").first == Verdict::Unsure);
    CHECK(look("Delete", "7").first == Verdict::Unreachable);
}

TEST("a toolbar that Tab does not enter") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int bar = w.dead(Type::ToolBar, "Standard");
    int open = w.dead(Type::Button, "Open", bar);
    w.dead(Type::Button, "Save (Ctrl+S)", bar);
    w[bar].framework = "Win32";
    w[open].command = 101;
    Report r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].verdict == Verdict::Unsure && r.findings[0].why.find("No other key and no menu entry was found for Button \"Open\"") != std::string::npos);
    CHECK(r.findings[0].also == std::vector<int>({open}));
    w.r.menu = {{"File > Open...", "Open...", "Alt+F O", "", 101}};
    r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].verdict == Verdict::OtherKey && r.findings[0].count == 2);
    CHECK(r.findings[0].why == "Tab does not enter this group; everything in it has another key, for example the menu entry \"File > Open...\" (Alt+F O)");
    // The same word alone is no proof.
    w.r.menu[0].id = 5;
    r = w.run();
    CHECK(r.findings[0].verdict == Verdict::Unsure && r.findings[0].why.find("same names") != std::string::npos);
    CHECK(r.findings[0].also.size() == 2);
    w[bar].tabStop = false;
    w[1].down = bar;
    r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].verdict == Verdict::ArrowKeys);
}

TEST("a toolbar with nothing but words on it") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int bar = w.dead(Type::ToolBar, "");
    w.dead(Type::MenuItem, "Paste", bar);
    CHECK(w.run().findings.empty());
    w[bar].framework = "Win32";
    Report r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].element == bar && r.findings[0].verdict == Verdict::Unsure);
}

TEST("a menu entry that only UI Automation knows") {
    FakeWindow w;
    int menu = w.dead(Type::MenuBar, "Menu");
    w.dead(Type::MenuItem, "Reset...", menu);
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::Button, "Reset");
    Report r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].verdict == Verdict::Unsure);
}

TEST("a dialog inside a web page") {
    FakeWindow w;
    int page = w.dead(Type::Document, "App");
    w.add(Type::Button, "Behind", page);
    int box = w.dead(Type::Window, "Welcome", page);
    w.stop(Type::Button, "Next", box);
    w.stop(Type::Button, "Skip", box);
    w.dead(Type::Hyperlink, "More", box);
    for (auto& e : w.r.elements) e.framework = "Chrome";
    Report r = w.run();
    CHECK(r.findings.size() == 2 && r.findings[0].verdict == Verdict::Unreachable && r.findings[0].what == "Hyperlink \"More\"");
    CHECK(r.findings[1].verdict == Verdict::NotChecked && r.findings[1].why.find("here there are \"Next\", \"Skip\"") != std::string::npos && r.findings[1].why.find("Window \"Welcome\", keeps the focus. What is behind it was not checked, among it 1 control") != std::string::npos);
    CHECK(r.controls == 3 && r.focused == 2);
    // The focus gets out, so it is no such dialog.
    w.order.push_back(2);
    CHECK(w.run().count(Verdict::NotChecked) == 0);
    w.order.pop_back();
    // A child window of an ordinary program.
    for (auto& e : w.r.elements) e.framework = "Win32";
    r = w.run();
    CHECK(r.count(Verdict::NotChecked) == 0 && r.count(Verdict::Unsure) == 1);
}

TEST("a dividing line is nothing to look for") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    for (int i : {1, 2}) w[i].rect = {0, 0, 80, 40};
    Picture& p = w.r.picture;
    p = {0, 0, 50, 100, std::vector<bool>(5000)};
    for (int y = 0; y < 100; y++) p.busy[size_t(y) * 50 + 22] = true;
    for (int x = 0; x < 50; x++) p.busy[size_t(x)] = true;
    CHECK(w.run().unexplained == 80);
    for (int y = 0; y < 100; y++) p.busy[size_t(y) * 50 + 23] = true;
    CHECK(w.run().unexplained > 80);
}

TEST("an editor with a key of its own to leave it") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int box = w.stop(Type::Edit, "Code");
    w.stop(Type::Button, "Last");
    int lost = w.dead(Type::Button, "Lost");
    w.swallows = w.types = w.opens = {box};
    // Without the key the rest is not checked, and the report says how to go on.
    Report r = w.run();
    CHECK(r.exitCode() == 2 && is(r, box, Verdict::Unsure) && !about(r, lost));
    CHECK(r.findings.back().verdict == Verdict::NotChecked && r.findings.back().why.find("name it with --leave") != std::string::npos);
    w[box].className = "cm-content cm-lineWrapping";
    r = w.run();
    CHECK(r.findings.back().why.find("try --leave ctrl+m") != std::string::npos);
    w.r.leave = "ctrl+m";
    r = w.run();
    CHECK(r.complete && r.focused == 3 && is(r, lost, Verdict::Unreachable) && is(r, box, Verdict::OtherKey));
    // The wrong key.
    w.opens.clear();
    r = w.run();
    CHECK(!r.complete && is(r, box, Verdict::Unsure) && !about(r, lost));
    CHECK(r.findings.back().why.find("--leave") == std::string::npos);
    CHECK(int(w.r.steps.size()) < 20);
}

TEST("number pads") {
    FakeWindow w;
    w.stop(Type::Edit, "Sum");
    w.stop(Type::Button, "Copy");
    int pad = w.add(Type::Group, "Keys"), first = -1;
    for (const char* k : {"7", "8", "9", "4", "5", "6", "1", "2", "3", "0", "cos"}) { int b = w.dead(Type::Button, k, pad); if (first < 0) first = b; }
    int other = w.dead(Type::Button, "Reset");
    Report r = w.run();
    CHECK(r.count(Verdict::Unreachable) == 1 && is(r, other, Verdict::Unreachable));
    CHECK(r.count(Verdict::Unsure) == 1 && is(r, first, Verdict::Unsure) && about(r, first)->count == 11);
    CHECK(about(r, first)->also.size() == 10 && about(r, first)->why.find("this and 10 more next to the digits 0 to 9 are left out") == 0);
    // One of them is one, not "this and 0 more".
    FakeWindow typed;
    typed.stop(Type::Edit, "Sum");
    typed.stop(Type::Button, "Copy");
    for (const char* k : {"7", "8", "9", "4", "5", "6", "1", "2", "3", "0"}) typed.stop(Type::Button, k);
    int root = typed.dead(Type::Button, "root");
    Report single = typed.run();
    CHECK(is(single, root, Verdict::Unsure) && about(single, root)->also.empty() && about(single, root)->why.find("Tab leaves out this button") == 0);
    // Nine digits are not a keypad, they may be pages.
    w[first].name = "Next";
    CHECK(w.run().count(Verdict::Unreachable) == 12);
}

TEST("ids that change with every run") {
    Element e;
    e.type = Type::Edit;
    e.automationId = "QApplication.window-4e43b725-b440-46ab-9d27-0123456789ab.Editor";
    e.className = "Editor";
    CHECK(describe(e) == "Edit without a name, class Editor");
    e.className = "Avalonia-7c649a48-9b97-4566-a5e8-4d411624d39a";
    CHECK(describe(e) == "Edit without a name");
    e.automationId = "page-12345678-tab";
    CHECK(describe(e) == "Edit without a name, id page-12345678-tab");
}

TEST("a button with a menu in it") {
    FakeWindow w;
    int menu = w.stop(Type::Button, "Profiles");
    w.stop(Type::Button, "Test");
    int start = w.dead(Type::Button, "Start"), box = w.dead(Type::CheckBox, "Mirror");
    CHECK(is(w.run(), start, Verdict::Unreachable));
    // Qt does not tell that there is a menu. An icon alone is no reason to think so.
    w[menu].framework = "Qt";
    w[menu].className = "QToolButton";
    Report r = w.run();
    CHECK(is(r, start, Verdict::Unsure) && about(r, start)->why.find("Button \"Profiles\", which may open a menu") != std::string::npos);
    CHECK(is(r, box, Verdict::Unreachable));
    w[menu].name = "\xF0\x9F\x94\xA8";
    CHECK(is(w.run(), start, Verdict::Unreachable));
    // Other toolkits do.
    w[menu].framework = "Win32";
    w[menu].popup = true;
    r = w.run();
    CHECK(is(r, start, Verdict::Unsure) && about(r, start)->why.find("which opens a menu") != std::string::npos);
    w[menu].popup = false;
    w[menu].type = Type::SplitButton;
    CHECK(is(w.run(), start, Verdict::Unsure));
    // A menu that Tab does not reach either is no way out, and on a web page the button says more often that it opens a part of the page.
    w.order.erase(w.order.begin());
    w.stop(Type::Button, "Next");
    CHECK(is(w.run(), start, Verdict::Unreachable));
    w.order.push_back(menu);
    w[menu].framework = "Chrome";
    CHECK(is(w.run(), start, Verdict::Unreachable));
}

TEST("stops that are only known as the window") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    // Five parts in a row that no element stands for.
    std::vector<int> parts;
    for (int i = 0; i < 5; i++) { int p = w.stop(Type::Custom, ""); parts.push_back(p); }
    w.stop(Type::Button, "Two");
    int lost = w.dead(Type::Button, "Lost");
    w.run();
    auto hide = [&](Step& s) { if (std::find(parts.begin(), parts.end(), s.uia) != parts.end()) { s.uia = 0; s.win32 = 0; } };
    for (Step& s : w.r.steps) hide(s);
    Report r = judge(w.r);
    CHECK(r.complete && r.focused == 2 && r.walk.unseen == 5);
    CHECK(is(r, lost, Verdict::Unsure) && about(r, lost)->why.find("only knows as the window itself") != std::string::npos);

    // It never comes back to a control.
    FakeWindow end;
    int one = end.stop(Type::Button, "One");
    end.stop(Type::Button, "Two");
    end.now = one;
    end.r.start = end.see(Key::None);
    Step first = end.see(Key::Tab);
    first.uia = one + 1;
    end.r.steps = {first};
    for (int i = 0; i < maxUnseen; i++) { Step s; s.key = Key::Tab; s.uia = s.win32 = 0; end.r.steps.push_back(s); }
    r = judge(end.r);
    CHECK(r.exitCode() == 2 && r.walk.forward.end == End::NoFocus);
    CHECK(r.findings[0].why == "after 1 control the focus went to something that Windows only knows as the window itself, and 20 more keys did not lead out of it");
    // Walks saved by 0.4.1 and before end after three.
    end.r.steps.resize(4);
    r = judge(end.r);
    CHECK(r.exitCode() == 2 && r.findings[0].why.find("and 3 more keys") != std::string::npos);
}

TEST("a list that draws itself") {
    FakeWindow w;
    int list = w.stop(Type::Pane, "");
    int open = w.stop(Type::Button, "Open");
    w.stop(Type::Button, "Cancel");
    w[list].rect = {0, 0, 400, 360};
    w[open].rect = {0, 360, 400, 40};
    allDrawn(w, 0, 0, 50, 50);
    Report r = w.run();
    CHECK(r.exitCode() == 0 && is(r, list, Verdict::Unsure) && r.unexplained == 0);
    // Without a second control next to it this may be a program that draws everything.
    w[open].type = Type::Pane;
    CHECK(w.run().exitCode() == 2);
    w[open].type = Type::Button;
    // A control in it that Tab leaves out shows that it is not one control.
    w.dead(Type::Button, "Lost", list);
    CHECK(w.run().count(Verdict::NotChecked) == 1);
    // And one that never gets the focus explains nothing.
    w.r.elements.pop_back();
    w.order.erase(w.order.begin());
    CHECK(w.run().exitCode() == 2);
}

TEST("ids of Delphi and Lazarus") {
    Element e;
    e.type = Type::Pane;
    e.framework = "Win32";
    e.automationId = "66194";
    e.className = "TVirtualStringTree";
    CHECK(describe(e) == "Pane without a name, class TVirtualStringTree");
    e.className = "Window";
    CHECK(describe(e) == "Pane without a name, class Window");
    e.className = "Button";
    CHECK(describe(e) == "Pane without a name, id 66194");
}

TEST("a table that Tab does not get out of") {
    FakeWindow w;
    int table = w.add(Type::DataGrid, "Hosts");
    int a = w.stop(Type::DataItem, "A", table);
    w.stop(Type::DataItem, "B", table);
    int c = w.stop(Type::DataItem, "C", table);
    w.add(Type::Button, "Save");
    w.now = a;
    w.jump[c] = c;
    w.jumpBack[a] = a;
    Report r = w.run();
    CHECK(r.exitCode() == 2 && is(r, table, Verdict::Unsure) && !about(r, c));
    CHECK(about(r, table)->why.find("from cell to cell") != std::string::npos);
}

TEST("many controls with one doubt") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int first = w.stop(Type::Button, "");
    w[first].help = "Open";
    Report r = w.run();
    CHECK(is(r, first, Verdict::Unsure) && about(r, first)->why == "it got focus and has no name, only the help text \"Open\"");
    CHECK(about(r, first)->also.empty());
    int save = w.stop(Type::Button, "");
    w[save].help = "<html><body><p>Save</p> if a < b\nand c</body></html>";
    // The value of a combo box is no name either.
    int box = w.stop(Type::ComboBox, "");
    w[box].help = std::string(100, 'x');
    w.dead(Type::Text, "English", box);
    r = w.run();
    CHECK(r.count(Verdict::Unsure) == 1 && about(r, first)->count == 3 && about(r, first)->also == std::vector<int>({save, box}));
    CHECK(about(r, first)->why.find("2 more got focus and have no name, only a help text: \"Open\", \"Save if a < b and c\", \"" + std::string(77, 'x') + "...\"") != std::string::npos);
}

TEST("buttons of docked panels") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int first = -1;
    for (int i = 0; i < 3; i++) for (const char* name : {"Close", "Float"}) { int b = w.dead(Type::Button, name, w.add(Type::Pane, "Panel")); w[b].className = "QDockWidgetTitleButton"; if (first < 0) first = b; }
    int tabs = w.add(Type::Tab, "Panels"), lost = w.dead(Type::Button, "Lost");
    w[tabs].className = "QMainWindowTabBar";
    Report r = w.run();
    CHECK(r.findings.size() == 2 && is(r, lost, Verdict::Unreachable));
    CHECK(is(r, first, Verdict::Unsure) && about(r, first)->count == 7 && about(r, first)->also.back() == tabs);
}

TEST("a dialog next to the window") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int other = w.add(Type::Window, "Nothing found");
    int bar = w.add(Type::TitleBar, "", other), yes = w.add(Type::Button, "Yes", other);
    w.dead(Type::Button, "No", other);
    Report r = w.run();
    CHECK(r.exitCode() == 0 && r.findings.size() == 1 && r.controls == 2);
    CHECK(is(r, other, Verdict::Unsure) && about(r, other)->why.find("2 controls are in it") != std::string::npos);
    // A docked panel is no dialog, and neither is a window that Tab gets into.
    w[bar].type = Type::Pane;
    r = w.run();
    CHECK(!about(r, other) && is(r, yes, Verdict::Unsure) && r.count(Verdict::Unreachable) == 1);
    w[bar].type = Type::TitleBar;
    w.order.push_back(yes);
    CHECK(!about(w.run(), other));
}

TEST("nothing to stop at") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int list = w.add(Type::List, "Files");
    w[list].framework = "WPF";
    CHECK(w.run().findings.empty());
    w.add(Type::ListItem, "a.txt", list);
    CHECK(is(w.run(), list, Verdict::Unsure));
    w.r.elements.pop_back();
    w[list].framework = "Win32";
    CHECK(is(w.run(), list, Verdict::Unsure));
    // The arrow of a toolbar that is too narrow.
    w[list].type = Type::CheckBox;
    w[list].framework = "Qt";
    w[list].className = "QToolBarExtension";
    CHECK(w.run().findings.empty());
    // Close and its neighbours, whatever the program puts in front of the name.
    w[list].type = Type::Button;
    w[list].className = "Button";
    w[list].name = "";
    w[list].automationId = "CaptionCloseButton";
    w[list].rect = {960, 0, 40, 30};
    CHECK(is(w.run(), list, Verdict::OtherKey));
    w[list].rect = {960, 300, 40, 30};
    CHECK(is(w.run(), list, Verdict::Unsure));
}

TEST("one control is not called controls") {
    FakeWindow w;
    int box = w.stop(Type::Edit, "Notes");
    w.dead(Type::Button, "OK");
    w[box + 1].focusable = true;
    w.swallows.insert(box);
    std::string t = textReport(w.r, w.run());
    CHECK(t.find("; 1 control was not checked") != std::string::npos);

    FakeWindow area;
    area.stop(Type::Edit, "Notes");
    area.stop(Type::Button, "OK");
    int tile = area.dead(Type::Button, "Tile");
    int label = area.dead(Type::Text, "More", tile);
    area[label].clickable = true;
    t = textReport(area.r, area.run());
    CHECK(t.find("around 1 other control, and") != std::string::npos);
}

// From here on: what no test noticed when one sign in src/judge.cpp was changed at a time.

static Verdict verdict(const Report& r, int element) { auto f = about(r, element); return f ? f->verdict : Verdict::Accepted; } // the judge never says "accepted"
static bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
static FakeWindow twoStops() {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    return w;
}

TEST("long names are cut between two letters") {
    Element e;
    e.type = Type::Edit;
    e.name = std::string(80, 'x');
    CHECK(describe(e) == "Edit \"" + e.name + "\"");
    e.name += 'x';
    CHECK(describe(e) == "Edit \"" + std::string(77, 'x') + "...\"");
    e.name = std::string(76, 'x') + "\xC5\x9F" + std::string(20, 'x');
    CHECK(describe(e) == "Edit \"" + std::string(76, 'x') + "...\"");
    e.name = std::string(100, '\x80'); // no letter at all
    CHECK(describe(e) == "Edit \"...\"");
}

TEST("which ids and classes stand in for a name") {
    auto look = [](const char* id, const char* name, const char* framework = "Win32") {
        Element e;
        e.type = Type::Edit;
        e.automationId = id;
        e.className = name;
        e.framework = framework;
        return describe(e).substr(std::string("Edit without a name").size());
    };
    // T and a capital letter: Delphi, where the number is a handle.
    for (const char* c : {"TA", "TZ", "TEdit"}) CHECK(look("12", c) == std::string(", class ") + c);
    for (const char* c : {"T", "T1", "Table", "XA"}) CHECK(look("12", c) == ", id 12");
    CHECK(look("12345", "Box") == ", id 12345" && look("123456", "Box") == ", class Box" && look("-5", "Box") == ", class Box");
    CHECK(look("12", "Box", "WinForm") == ", class Box");
    // Eight hex digits, a dash, four characters and a dash are made up anew every time.
    for (const char* id : {"0f0f0f0f-1234-5", "A9F0A9F0-1234-5", "1234567a-1234-"}) CHECK(look(id, "Box") == ", class Box");
    for (const char* id : {"4e43b72-b440-x", "4e43b7251-b440-x", "12345678-ab"}) CHECK(look(id, "Box") == std::string(", id ") + id);
    CHECK(look("", "btn large", "Chrome") == ", class btn" && look("", "btn large") == ", class btn large");
}

TEST("where a finding is") {
    FakeWindow w = twoStops();
    int group = w.add(Type::Group, "Colors"), pane = w.add(Type::Pane, "", group), b = w.dead(Type::Button, "Reset", pane);
    Report r = w.run();
    CHECK(about(r, b)->where == "Window \"Settings\" > Group \"Colors\"" && about(r, b)->count == 1);
    CHECK(why(r, b) == "Tab made a full round (2 stops) and so did Shift+Tab (2 stops) without stopping here, and it reports that it cannot take keyboard focus");
    w[0].name = ""; // the window itself is named even without a title
    CHECK(about(w.run(), b)->where == "Window without a name > Group \"Colors\"");
    // One stop is not called stops.
    FakeWindow one;
    one.stop(Type::Edit, "Name");
    int lost = one.dead(Type::Button, "Go");
    CHECK(has(why(one.run(), lost), "round (1 stop) and so did Shift+Tab (1 stop) without"));
}

TEST("findings of one kind keep their order") {
    FakeWindow w = twoStops();
    int a = w.dead(Type::Button, "Reset"), b = w.dead(Type::Button, "Import"), c = w.dead(Type::Button, "Print");
    Report r = w.run();
    CHECK(r.findings.size() == 3 && r.findings[0].element == a && r.findings[1].element == b && r.findings[2].element == c);
}

TEST("the same name in another spelling") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int stop = w.stop(Type::Button, "Zebra Abc");
    int b = w.dead(Type::Button, " zebra  &abc ");
    CHECK(has(why(w.run(), b), "another control with the same name"));
    w[stop].name = "Zebra Abd";
    CHECK(is(w.run(), b, Verdict::Unreachable));
}

TEST("one word in common with a menu entry") {
    auto sure = [](const char* name, const char* entry) {
        FakeWindow w = twoStops();
        w.r.menu = {{"File > X", entry, "", "", 102}};
        int b = w.dead(Type::Button, name);
        w[b].automationId = "102";
        w[b].framework = "Win32";
        return is(w.run(), b, Verdict::OtherKey);
    };
    CHECK(sure("Open files", "Open file") && sure("Reset", "Resets"));
    CHECK(sure("Save as", "Save all") && sure("cut it", "all cut") && sure("a cut", "one cut two") && sure("x cut y", "cuts cut"));
    CHECK(sure("abz 1", "2 abz") && sure("9x0 a", "b 9x0"));
    CHECK(sure("f\xC3\xBCr x", "y f\xC3\xBCr") && sure("\xC3\x80" "b x", "y \xC3\x80" "b"));
    // Two letters are too few, and a part of a word is no word.
    CHECK(!sure("to do", "go to") && !sure("port a", "export b") && !sure("exp one", "export two"));
    CHECK(!sure("x to", "go to") && !sure("port a", "xport b") && !sure("x port y", "go ports ab"));
    CHECK(sure("exp one", "export exp")); // the second time it is one
}

TEST("names of menu entries in brackets") {
    auto known = [](const char* name, const char* entry) {
        FakeWindow w = twoStops();
        w.r.menu = {{"File > X", entry, "", "", 0}};
        int b = w.dead(Type::Button, name);
        return has(why(w.run(), b), "the menu entry \"File > X\" has the same name");
    };
    CHECK(known("(none)", "(none)") && known("X(old)", "X") && !known("(none)", "(other)"));
}

TEST("which numbers are commands") {
    auto look = [](const char* id, int command, const char* window = "Win32") {
        FakeWindow w = twoStops();
        w.r.menu = {{"Edit > Reset", "Reset", "", "", command}};
        int b = w.dead(Type::Button, "Reset");
        w[b].automationId = id;
        w[b].framework = "Win32";
        w[0].framework = window;
        return verdict(w.run(), b);
    };
    CHECK(look("123456", 123456) == Verdict::OtherKey);
    CHECK(look("0000102", 102) == Verdict::Unsure && look("102a", 102) == Verdict::Unsure && look("x", 1) == Verdict::Unsure);
    CHECK(look("102", 102, "WinForm") == Verdict::Unsure && look("102", 1, "WinForm") == Verdict::Unsure);
}

TEST("arrow keys from a later control to the first one") {
    FakeWindow w;
    int first = w.dead(Type::Button, "Reset");
    w.stop(Type::Button, "OK");
    int last = w.stop(Type::Button, "Cancel");
    w[last].down = first;
    CHECK(has(why(w.run(), first), "from Button \"Cancel\""));
}

TEST("the words about a group") {
    FakeWindow w = twoStops();
    int bar = w.dead(Type::ToolBar, "Extra");
    int bold = w.dead(Type::Button, "Bold", bar);
    CHECK(why(w.run(), bar) == "no key we sent got into this group with 1 control; a menu may offer the same commands");
    w.dead(Type::Button, "Italic", bar);
    CHECK(why(w.run(), bar) == "no key we sent got into this group with 2 controls; a menu may offer the same commands");
    w[bold].name = "Bold (Ctrl+B)";
    w[bold + 1].name = "Italic (Ctrl+I)";
    CHECK(why(w.run(), bar) == "Tab does not enter this group; everything in it has another key, for example Ctrl+B for Button \"Bold (Ctrl+B)\"");
    w.stop(Type::Button, "Font", bar);
    CHECK(why(w.run(), bar) == "Tab enters this group; the arrow keys were not tried for 2 controls inside");
    w[bold].enabled = false;
    CHECK(why(w.run(), bar) == "Tab enters this group; the arrow keys were not tried for 1 control inside");
}

TEST("five names and a number") {
    FakeWindow w = twoStops();
    int bar = w.dead(Type::ToolBar, "Extra");
    w.dead(Type::Button, "Save (Ctrl+S)", bar);
    for (const char* n : {"A1", "A2", "A3", "A4", "A5"}) w.dead(Type::Button, n, bar);
    const std::string five = "Button \"A1\", Button \"A2\", Button \"A3\", Button \"A4\", Button \"A5\"";
    CHECK(why(w.run(), bar).ends_with("was found for " + five));
    w.dead(Type::Button, "A6", bar);
    CHECK(why(w.run(), bar).ends_with("was found for " + five + " and 1 more"));
    w.dead(Type::Button, "A7", bar);
    CHECK(why(w.run(), bar).ends_with("was found for " + five + " and 2 more"));
}

TEST("what counts as a control") {
    FakeWindow w = twoStops();
    int small = w.dead(Type::Button, "Small"), flat = w.dead(Type::Button, "Flat"), thin = w.dead(Type::Button, "Thin");
    w[small].rect = {300, 300, 3, 3};
    w[flat].rect = {400, 300, 3, 2};
    w[thin].rect = {500, 300, 2, 3};
    Report r = w.run();
    CHECK(about(r, small) && !about(r, flat) && !about(r, thin) && r.controls == 3);

    FakeWindow many = twoStops();
    int tree = many.dead(Type::Tree, "Folders"), grid = many.dead(Type::DataGrid, "Hosts");
    int slider = many.stop(Type::Slider, "Volume"), more = many.add(Type::Button, "More", slider);
    int bar = many.dead(Type::StatusBar, ""), zoom = many.add(Type::Button, "Zoom", bar), text = many.dead(Type::Button, "Line 1", bar);
    int pane = many.dead(Type::Pane, ""), item = many.dead(Type::MenuItem, "Paste", pane);
    many[pane].framework = "Win32";
    r = many.run();
    for (int i : {tree, grid}) CHECK(has(why(r, i), "lists and tab strips often have another way in"));
    CHECK(!about(r, more) && is(r, zoom, Verdict::Unsure) && !about(r, text) && !about(r, item));

    // The first thing in a window can be a toolbar as well.
    FakeWindow first;
    int tools = first.dead(Type::ToolBar, "");
    first.dead(Type::MenuItem, "Paste", tools);
    first[tools].framework = "Win32";
    first.stop(Type::Button, "OK");
    first.stop(Type::Button, "Cancel");
    CHECK(is(first.run(), tools, Verdict::Unsure));
}

TEST("an empty table of WPF and a button next to it") {
    FakeWindow w = twoStops();
    int grid = w.dead(Type::DataGrid, "Hosts"), b = w.dead(Type::Button, "Reset");
    w[grid].framework = w[b].framework = "WPF";
    Report r = w.run();
    CHECK(!about(r, grid) && is(r, b, Verdict::Unreachable));
}

TEST("a window without a place") {
    FakeWindow w = twoStops();
    int nameless = w.stop(Type::Button, ""), b = w.dead(Type::Button, "Reset");
    w.r.window = {};
    Report r = w.run();
    CHECK(is(r, nameless, Verdict::NoName) && about(r, nameless)->count == 1 && is(r, b, Verdict::Unreachable));
}

TEST("the corner with the window buttons") {
    auto look = [](Type t, const char* name, int x, int y) {
        FakeWindow w = twoStops();
        w.r.window = {100, 50, 1000, 800};
        for (int i : {1, 2}) w[i].rect = {200, 500, 50, 20};
        int b = w.dead(t, name);
        w[b].clickable = true;
        w[b].rect = {x, y, 20, 20};
        return verdict(w.run(), b);
    };
    CHECK(look(Type::Button, "Close", 601, 89) == Verdict::OtherKey && look(Type::Image, "Close", 1000, 50) == Verdict::OtherKey);
    CHECK(look(Type::Button, "Close", 600, 89) == Verdict::Unreachable && look(Type::Button, "Close", 601, 90) == Verdict::Unreachable);
    CHECK(look(Type::Hyperlink, "Close", 1000, 50) == Verdict::Unreachable && look(Type::Button, "Pin", 1000, 50) == Verdict::Unreachable);
}

TEST("help texts on one line") {
    auto look = [](const char* help) {
        FakeWindow w = twoStops();
        int b = w.stop(Type::Button, "");
        w[b].help = help;
        return why(w.run(), b).substr(std::string("it got focus and has no name, only the help text ").size());
    };
    CHECK(look("Open\r\nnow\tplease") == "\"Open now please\"");
    CHECK(look("<a href='x'>Open</a> it") == "\"Open it\"");
    // Nothing is left, or a tag never ends: then it is the text as it came.
    CHECK(look("<p></p>") == "\"<p></p>\"" && look("x\ny <b") == "\"x\ny <b\"");
}

TEST("where a name may come from") {
    FakeWindow w;
    int combo = w.add(Type::ComboBox, "Unit"), inCombo = w.stop(Type::Edit, "", combo);
    int spin = w.add(Type::Spinner, "Count"), inSpin = w.stop(Type::Edit, "", spin);
    int edit = w.add(Type::Edit, "Path"), inEdit = w.stop(Type::Edit, "", edit);
    int group = w.add(Type::Group, "Colors"), inGroup = w.stop(Type::Edit, "", group);
    int plain = w.stop(Type::ComboBox, "");
    int link = w.stop(Type::Button, "");
    w[link].help = "Opens the settings";
    w.dead(Type::Image, "", link);
    w.dead(Type::Text, "Settings", link);
    Report r = w.run();
    for (int i : {inCombo, inSpin, inEdit}) CHECK(has(why(r, i), "it is the inner part of"));
    CHECK(is(r, inGroup, Verdict::NoName) && is(r, plain, Verdict::NoName));
    CHECK(has(why(r, link), "the text \"Settings\" is inside it"));
}

TEST("what is said about a control that keeps Tab") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int box = w.stop(Type::Edit, "Notes"), last = w.stop(Type::Button, "Last"), behind = w.dead(Type::Button, "Behind");
    // Shift+Tab gets out.
    w.jump[box] = box;
    Report r = w.run();
    CHECK(why(r, box) == "Tab and Ctrl+Tab do not leave it, Shift+Tab does" && !r.complete && !about(r, behind));
    // It stops elsewhere, and no table is around the two.
    w.now = box;
    w.jumpBack[box] = last;
    w.jumpBack[last] = last;
    CHECK(has(why(w.run(), box), "Shift+Tab does"));
    // Whether Tab typed something decides.
    w.jump.clear();
    w.jumpBack.clear();
    w.now = -1;
    w.swallows = {box};
    r = w.run();
    CHECK(r.count(Verdict::NotChecked) == 1 && r.findings.back().element == -1);
    for (Step& s : w.r.steps) s.typed.reset();
    CHECK(has(why(judge(w.r), box), "Whether Tab typed something could not be read"));
    Step& first = w.r.steps[2]; // the first Tab that did not leave it
    first.typed = 0;
    CHECK(is(judge(w.r), box, Verdict::Trap));
    first.typed = 1;
    CHECK(has(why(judge(w.r), box), "It is an editor that uses Tab"));
    // An area without a kind of its own.
    w[box].type = Type::Pane;
    CHECK(why(w.run(), box) == "Tab, Shift+Tab and Ctrl+Tab all leave the focus here. It is no known kind of control, so the focus may move inside unseen");
}

TEST("a cell and a list that keep Tab") {
    FakeWindow w;
    int table = w.add(Type::DataGrid, "Hosts"), cell = w.stop(Type::Edit, "Address", table);
    w.stop(Type::Button, "Save");
    w.now = cell;
    w.swallows = {cell};
    Report r = w.run();
    CHECK(is(r, cell, Verdict::Trap) && !about(r, table));

    FakeWindow l;
    int ok = l.stop(Type::Button, "OK"), list = l.stop(Type::List, "Files");
    l.now = list;
    l.swallows = {list};
    l.run();
    for (Step& s : l.r.steps) { s.drawn = true; s.typed.reset(); }
    r = judge(l.r);
    CHECK(has(why(r, list), "Tab may go from one cell to the next") && !r.complete && !about(r, ok));
}

TEST("what Tab did to a picture without controls") {
    FakeWindow w;
    CHECK(w.run().findings.size() == 1 && !judge(w.r).complete);
    auto look = [&](std::vector<int> drawn) {
        for (size_t i = 0; i < w.r.steps.size(); i++) { w.r.steps[i].drawn.reset(); if (i < drawn.size()) w.r.steps[i].drawn = drawn[i] == 1; }
        return judge(w.r).findings[0].why;
    };
    CHECK(has(look({1}), "after 1 of 1 Tab, so") && has(look({1, 1, 0}), "after 2 of 3 Tabs, so"));
    CHECK(look({1, 0}) == "the program shows no controls to UI Automation");
    // The focus was on nothing either, but that is no news here.
    w.add(Type::Text, "Welcome");
    Report r = w.run();
    CHECK(r.walk.forward.end == End::NoFocus && r.findings.size() == 1 && r.findings[0].why == "the program shows no controls to UI Automation");
}

TEST("how far a walk came") {
    FakeWindow w = twoStops();
    w.run();
    w.r.cut = "it took too long";
    auto look = [&](size_t keys, int ms) {
        w.r.steps.resize(keys);
        for (Step& s : w.r.steps) s.ms = ms;
        return judge(w.r).findings[0].why;
    };
    CHECK(look(2, 10000) == "it took too long. 2 keys went out until then, each took 10.0 seconds to settle");
    CHECK(look(1, 99) == "it took too long. 1 key went out until then, each took 0.0 seconds to settle");
    CHECK(look(0, 0) == "it took too long. 0 keys went out until then");
}

TEST("where the focus was lost") {
    auto look = [](int uia, int win32, bool seen, int keys = 3, const char* cut = "") {
        FakeWindow w;
        w.dead(Type::Button, "OK");
        w.r.cut = cut;
        Step s;
        s.key = Key::Tab;
        s.uia = 1;
        if (seen) w.r.steps.push_back(s);
        s.uia = uia;
        s.win32 = win32;
        for (int i = 0; i < keys; i++) w.r.steps.push_back(s);
        return judge(w.r).findings[0].why;
    };
    const std::string stays = "Tab does not bring the focus to any control, it stays on the window itself", blind = "the focus could not be read";
    CHECK(look(0, -1, false) == stays && look(-1, 0, false) == stays && look(-1, -1, false) == blind);
    CHECK(has(look(0, -1, true), "after 1 control the focus went to something") && has(look(-1, 0, true), "after 1 control the focus went to something") && look(-1, -1, true) == blind);
    // Two keys are too few to say so, and a reason from the walk itself comes first.
    CHECK(look(0, 0, true, 2) == "the recording ends before the walk does");
    CHECK(has(look(0, 0, true, 3, "it took too long"), "it took too long. 4 keys"));
}

TEST("Tab is kept and then another window comes") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    int box = w.stop(Type::Edit, "Notes");
    w.stop(Type::Button, "Last");
    w.swallows = {box};
    w.awayAt = 6; // on the way back
    Report r = w.run();
    CHECK(r.walk.forward.end == End::Stuck && !r.complete && !about(r, box));
    CHECK(r.findings[0].why == "another window came to the front, so the walk stopped" && r.findings[0].element == -1);
}

// Two stops out of the way and a picture of so many cells.
static FakeWindow drawn(int cols, int rows) {
    FakeWindow w = twoStops();
    for (int i : {1, 2}) w[i].rect = {900, 700, 50, 20};
    allDrawn(w, 0, 0, cols, rows);
    return w;
}

TEST("how much of a window is known") {
    // Ten squares are enough to say something, nine are not.
    CHECK(drawn(5, 50).run().unexplained == 100 && drawn(5, 45).run().unexplained == -1);
    auto cells = [](int cols, std::vector<int> busy) {
        FakeWindow w = drawn(cols, 50);
        w.r.picture.busy.assign(size_t(cols) * 50, false);
        for (int y = 0; y < 50; y += 5) for (int c : busy) w.r.picture.busy[size_t(y) * size_t(cols) + size_t(c)] = true;
        return w.run().unexplained;
    };
    CHECK(cells(5, {2}) == -1 && cells(5, {2, 3}) == 100 && cells(6, {5}) == -1); // one cell in a square is a speck
    CHECK(cells(10, {4, 5}) == -1); // two specks in two squares
    auto line = [](int cols, int at) {
        FakeWindow w = drawn(cols, 50);
        for (size_t i = 0; i < w.r.picture.busy.size(); i++) w.r.picture.busy[i] = int(i % size_t(cols)) == at;
        return w.run().unexplained;
    };
    // At the edge there may be more to it than a line.
    CHECK(line(7, 5) == -1 && line(6, 5) == 100);
}

TEST("55 percent is the limit") {
    FakeWindow w = drawn(20, 25); // four squares by five
    int known = w.add(Type::Text, "Page"), rest = w.add(Type::Text, "Side");
    w[known].rect = {0, 0, 160, 80};
    w[rest].rect = {0, 80, 40, 40};
    Report r = w.run();
    CHECK(r.unexplained == 55 && r.exitCode() == 2);
    CHECK(has(r.findings[0].why, "55% of what the window shows"));
    w[rest].rect.w = 80;
    r = w.run();
    CHECK(r.unexplained == 50 && r.exitCode() == 0);
    // An area that draws itself only helps when it brings the rest below the limit.
    int area = w.stop(Type::Pane, "");
    w[known].rect = {0, 0, 160, 40};
    w[rest].rect = {0, 40, 40, 40};
    w[area].rect = {0, 80, 160, 40};
    r = w.run();
    CHECK(r.unexplained == 75 && r.exitCode() == 2 && !about(r, area));
    w[known].rect.h = 80;
    w[rest].rect.y = 80;
    w[area].rect.y = 120;
    r = w.run();
    CHECK(r.unexplained == 35 && r.exitCode() == 0 && about(r, area));
}

TEST("what explains a picture") {
    auto look = [](Type t, const char* name, int children, bool offscreen = false) {
        FakeWindow w = drawn(20, 25);
        int over = w.add(t, name);
        w[over].rect = {0, 0, 160, 200};
        w[over].offscreen = offscreen;
        // The first one may belong to something else.
        if (children == 2) w.add(Type::Pane, "", w.add(Type::Pane, ""));
        if (children) w.add(Type::Pane, "", over);
        return w.run().unexplained;
    };
    CHECK(look(Type::Text, "Page", 0) == 0 && look(Type::Text, "Page", 0, true) == 100);
    for (Type t : {Type::Custom, Type::Document, Type::TabItem}) CHECK(look(t, "Page", 0) == 0 && look(t, "Page", 1) == 100 && look(t, "Page", 2) == 100);
    CHECK(look(Type::Custom, "", 0) == 100 && look(Type::Document, "", 0) == 0);
}

TEST("areas that draw themselves") {
    auto look = [](Type t, const char* name) {
        FakeWindow w;
        w.stop(Type::Button, "OK");
        int area = w.stop(t, name);
        w.stop(Type::Button, "Cancel");
        for (int i : {1, 3}) w[i].rect = {900, 700, 50, 20};
        w[area].rect = {0, 0, 160, 200};
        allDrawn(w, 0, 0, 20, 25);
        Report r = w.run();
        return r.exitCode() == 0 && r.unexplained == 0;
    };
    CHECK(look(Type::Pane, "Map") && look(Type::Group, "Map") && look(Type::Custom, " "));
    CHECK(!look(Type::Tab, "Map"));
    // Something else that is known does not need to be checked by hand.
    FakeWindow w = drawn(20, 50);
    int area = w.stop(Type::Pane, "Map"), known = w.stop(Type::Custom, "Digits");
    w[area].rect = {0, 0, 160, 300};
    w[known].rect = {0, 320, 160, 80};
    Report r = w.run();
    CHECK(about(r, area) && !about(r, known));
}

TEST("an interrupted walk still says what the window draws") {
    FakeWindow w = drawn(20, 25);
    w.awayAt = 1;
    Report r = w.run();
    CHECK(r.count(Verdict::NotChecked) == 2 && has(r.findings[1].why, "100% of what the window shows"));
}

TEST("behind a dialog of a web page") {
    FakeWindow w;
    int box = w.dead(Type::Window, "Welcome");
    for (const char* n : {"A", "B", "C", "D", "E"}) w.stop(Type::Button, n, box);
    int link = w.stop(Type::Hyperlink, "More", box);
    w[link].clickable = true;
    int far = w.add(Type::Button, "Far"), gone = w.add(Type::Button, "Gone");
    for (size_t i = 1; i < w.r.elements.size(); i++) w.r.elements[i].framework = "Chrome";
    const std::string start = "a dialog in the window, Window \"Welcome\", keeps the focus. What is behind it was not checked", end = ". --dismiss presses a button before the walk, here there are \"A\", \"B\", \"C\", \"D\"";
    Report r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].why == start + ", among it 2 controls" + end);
    w[gone].enabled = false;
    CHECK(w.run().findings[0].why == start + ", among it 1 control" + end);
    // Nothing is behind it, but the picture shows more than anybody knows.
    w[far].enabled = false;
    CHECK(w.run().findings.empty());
    for (size_t i = 1; i < w.r.elements.size(); i++) w.r.elements[i].rect = {900, 700, 50, 20};
    int known = w.add(Type::Text, "Page", box), rest = w.add(Type::Text, "Side", box);
    w[known].rect = {0, 0, 160, 80};
    w[rest].rect = {0, 80, 40, 40};
    allDrawn(w, 0, 0, 20, 25);
    CHECK(w.run().unexplained == 55 && w.run().findings[0].why == start + end);
    // One stop outside, and it is no dialog that locks the page.
    w.r.picture = {};
    w[far].enabled = w[gone].enabled = true;
    w.order.push_back(far);
    w.now = -1;
    r = w.run();
    CHECK(is(r, gone, Verdict::Unsure) && r.count(Verdict::NotChecked) == 0);
}

TEST("no control got the focus") {
    FakeWindow w;
    w.stop(Type::Text, "Welcome");
    w.dead(Type::Button, "Go");
    CHECK(w.run().findings[0].why == "Tab stays on Text \"Welcome\", and the only control did not get the focus. If a key leads out of it, name it with --leave");
    w.stop(Type::Text, "Bye");
    w.dead(Type::Button, "Stop");
    CHECK(w.run().findings[0].why == "Tab went round, but not one of the 2 controls got the focus");
}

TEST("a loop that shuts out two controls") {
    FakeWindow w;
    w.stop(Type::Button, "One");
    w.stop(Type::Button, "Two");
    int c = w.stop(Type::Button, "Three"), d = w.stop(Type::Button, "Four");
    w.jump[d] = c;
    w.jumpBack[c] = d;
    Report r = w.run();
    CHECK(why(r, c) == "from here Tab goes round in a loop that never returns to 2 earlier controls" && about(r, c)->count == 2);
    w.order.erase(w.order.begin());
    w.now = -1;
    CHECK(why(w.run(), c) == "from here Tab goes round in a loop that never returns to 1 earlier control");
}

TEST("a list that was not complete") {
    FakeWindow w = twoStops();
    w[1].late = true;
    CHECK(!w.run().complete);
}

TEST("digits that are no number pad") {
    // Letters and signs next to them do no harm, and the first digit may come first of all.
    FakeWindow w;
    for (const char* k : {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "+", "C"}) w.dead(Type::Button, k);
    w.stop(Type::Edit, "Sum");
    w.stop(Type::Edit, "Name");
    Report r = w.run();
    CHECK(r.findings.size() == 1 && r.findings[0].element == 1 && r.findings[0].count == 12);
    // Pages from "0-9" to "90-99".
    FakeWindow pages = twoStops();
    for (int i = 0; i < 10; i++) pages.dead(Type::Button, (i ? std::to_string(i) : std::string()) + "0-" + (i ? std::to_string(i) : std::string()) + "9");
    CHECK(pages.run().count(Verdict::Unreachable) == 10);
}

TEST("a menu that the program draws") {
    FakeWindow w = twoStops();
    int bar = w.dead(Type::MenuBar, ""), start = w.dead(Type::Button, "Start");
    auto names = [&] {
        const std::string t = why(w.run(), start);
        const size_t from = t.find("a menu (");
        return from == std::string::npos ? "" : t.substr(from + 7, t.find(" whose") - from - 7);
    };
    int title = w.dead(Type::TitleBar, ""), system = w.dead(Type::MenuItem, "System", w.dead(Type::MenuBar, "", title));
    int hidden = w.dead(Type::MenuItem, "Hidden", bar);
    w[hidden].offscreen = true;
    w.dead(Type::MenuItem, "", bar);
    w.dead(Type::MenuItem, "Loose", w.dead(Type::Pane, ""));
    int alone = w.dead(Type::MenuItem, "Alone");
    CHECK(names() == "" && system > 0 && alone > 0);
    for (const char* n : {"File", "Edit", "View"}) w.dead(Type::MenuItem, n, bar);
    CHECK(names() == "(File, Edit, View)");
    w.dead(Type::MenuItem, "Tools", bar);
    CHECK(names() == "(File, Edit, View and 1 more)");
    w.dead(Type::MenuItem, "Help", bar);
    CHECK(names() == "(File, Edit, View and 2 more)");
    // A menu without a bar counts too, except on a web page.
    w[bar].type = Type::Menu;
    CHECK(names() == "(File, Edit, View and 2 more)");
    for (Element& e : w.r.elements) e.framework = "Chrome";
    CHECK(names() == "");
}

TEST("a loose menu entry when the first thing is a menu bar") {
    FakeWindow w;
    w.dead(Type::MenuBar, "");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::MenuItem, "Loose");
    int b = w.dead(Type::Button, "Start");
    CHECK(is(w.run(), b, Verdict::Unreachable));
}

TEST("which buttons open a menu") {
    auto look = [](Type t, const char* name, bool popup, const char* framework, Type lost = Type::Button) {
        FakeWindow w = twoStops();
        int m = w.stop(t, name, w.add(Type::Pane, ""));
        w[m].popup = popup;
        w[m].framework = framework;
        w[m].className = "QToolButton";
        const int b = w.dead(lost, "Start");
        return verdict(w.run(), b);
    };
    for (const char* n : {"a", "z", "A", "Z"}) CHECK(look(Type::Button, n, false, "Qt") == Verdict::Unsure);
    CHECK(look(Type::Button, "1", false, "Qt") == Verdict::Unreachable);
    CHECK(look(Type::MenuItem, "More", true, "Win32") == Verdict::Unsure && look(Type::ComboBox, "More", true, "Win32") == Verdict::Unreachable);
    for (Type t : {Type::SplitButton, Type::Hyperlink}) CHECK(look(Type::Button, "More", true, "Win32", t) == Verdict::Unsure);
}

TEST("which windows stand in front") {
    auto look = [](Type t, int parent, const char* framework) {
        FakeWindow w;
        int pane = w.add(Type::Pane, "");
        int other = w.add(t, "Question", parent ? pane : 0);
        w.add(Type::TitleBar, "", other);
        w.dead(Type::Button, "Yes", other);
        w[other].framework = framework;
        w.stop(Type::Button, "OK");
        w.stop(Type::Button, "Cancel");
        return why(w.run(), other);
    };
    CHECK(look(Type::Window, 0, "Win32") == "it is a window of its own in front of this one and was not walked. 1 control is in it");
    CHECK(look(Type::Window, 1, "Win32") == "" && look(Type::Pane, 0, "Win32") == "" && look(Type::Window, 0, "Chrome") == "");
    // It may be the first thing in the list.
    FakeWindow w;
    int other = w.add(Type::Window, "Question");
    w.add(Type::TitleBar, "", other);
    w.dead(Type::Button, "Yes", other);
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    CHECK(is(w.run(), other, Verdict::Unsure));
}

TEST("a cross on the first tab") {
    FakeWindow w;
    int page = w.add(Type::TabItem, "General"), cross = w.dead(Type::Button, "x", page);
    w[page].rect = {20, 40, 80, 24};
    w[cross].rect = {84, 44, 14, 14};
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    Report r = w.run();
    CHECK(about(r, page) && !about(r, cross));
}

TEST("two radio groups right in one dialog") {
    // They have the same parent, and only the arrow keys tell them apart.
    FakeWindow w = twoStops();
    int red = w.stop(Type::RadioButton, "Red"), green = w.dead(Type::RadioButton, "Green");
    int small = w.dead(Type::RadioButton, "Small"), medium = w.dead(Type::RadioButton, "Medium"), large = w.dead(Type::RadioButton, "Large");
    auto ring = [&](std::initializer_list<int> all) { for (const int* i = all.begin(); i != all.end(); i++) { const int next = i + 1 == all.end() ? *all.begin() : i[1]; w[*i].down = next; w[next].up = *i; } };
    ring({red, green});
    ring({small, medium, large});
    Report r = w.run();
    CHECK(r.controls == 7 && r.focused == 4);
    CHECK(r.findings.size() == 1 && is(r, small, Verdict::Unreachable) && r.findings[0].count == 3);
    // With no stop in either of them there are two lines.
    w.now = -1;
    w.order.erase(std::find(w.order.begin(), w.order.end(), red));
    w[red].tabStop = false;
    r = w.run();
    CHECK(r.controls == 7 && r.focused == 2 && r.findings.size() == 2 && is(r, red, Verdict::Unreachable) && is(r, small, Verdict::Unreachable));
    w.order.push_back(red);
    w[red].tabStop.reset();
    // An edit box at one end of the group takes one of the two arrows away.
    w[red].up = -1;
    CHECK(is(w.run(), small, Verdict::Unreachable));
    // If the stop has no arrow keys on record, nothing speaks against one group.
    w[red].down = w[red].up = -1;
    r = w.run();
    CHECK(r.findings.empty() && r.focused == 7);
}

TEST("radio buttons that the arrow keys reach count as reached") {
    FakeWindow w = twoStops();
    int g = w.add(Type::Group, "Color");
    w.stop(Type::RadioButton, "Red", g);
    w.dead(Type::RadioButton, "Green", g);
    w.dead(Type::RadioButton, "Blue", g);
    Report r = w.run();
    CHECK(r.controls == 5 && r.focused == 5);
}

TEST("pieces of something that can be clicked") {
    FakeWindow w;
    int tile = w.dead(Type::Custom, "Tile"); // the first thing, no button
    w[tile].clickable = true;
    int icon = w.dead(Type::Image, "Star", tile);
    w[icon].clickable = true;
    w.stop(Type::Button, "OK");
    int plain = w.stop(Type::Button, "Cancel");
    w[plain].clickable = false; // a button that does not say so
    int inner = w.dead(Type::Button, "", plain);
    // A group around it is no owner.
    int group = w.add(Type::Group, "Colors");
    w.stop(Type::Edit, "Red", group);
    int nameless = w.dead(Type::Button, "", group);
    // The one around it is locked, so nobody has judged it.
    int locked = w.dead(Type::Button, "Import");
    w[locked].enabled = false;
    int part = w.dead(Type::Button, "Import", locked);
    w[part].rect = {600, 600, 80, 20};
    Report r = w.run();
    CHECK(!about(r, icon) && about(r, tile)->count == 2);
    CHECK(!about(r, inner) && is(r, nameless, Verdict::Unsure) && is(r, part, Verdict::Unreachable));
}

TEST("how close two of one name may be") {
    auto together = [](int x, int y, Type t = Type::Button) {
        FakeWindow w = twoStops();
        int a = w.dead(t, "Remove"), b = w.dead(t, "Remove");
        w[a].rect = {300, 300, 80, 20};
        w[b].rect = {x, y, 40, 10};
        w[a].clickable = w[b].clickable = true;
        Report r = w.run();
        return !about(r, b) && about(r, a)->count == 2;
    };
    CHECK(together(395, 300) && !together(396, 300) && together(245, 300) && !together(244, 300));
    CHECK(together(300, 335) && !together(300, 336) && together(300, 275) && !together(300, 274));
    CHECK(together(395, 300, Type::Image)); // two pictures: the first one stands for both
}

TEST("a label in front that has parts of its own") {
    FakeWindow w;
    int label = w.add(Type::Text, "Color:"); // the first thing in the window
    w[label].accessKey = "Alt+C";
    w.dead(Type::Image, "", label);
    int b = w.dead(Type::Button, "Choose");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    CHECK(has(why(w.run(), b), "the label in front declares Alt+C"));
}

TEST("a menu entry with the same name, first or later") {
    for (bool first : {true, false}) {
        FakeWindow w;
        if (first) w.dead(Type::MenuItem, "Reset...");
        w.stop(Type::Button, "OK");
        w.stop(Type::Button, "Cancel");
        if (!first) w.dead(Type::MenuItem, "Reset...");
        int b = w.dead(Type::Button, "Reset");
        CHECK(why(w.run(), b) == "Tab did not stop here, but a menu entry has the same name");
    }
}

// From here on: what no test noticed when a part of a condition or a statement in src/judge.cpp was taken out.

static int faults(const Report& r) { return r.count(Verdict::Unreachable) + r.count(Verdict::Trap) + r.count(Verdict::NoName); }

TEST("each letter counts, and each sign between them") {
    // A tool button of Qt with no word on it says nothing about a menu.
    for (const char* name : {"{}", "[]", "_", "More"}) {
        FakeWindow w = twoStops();
        const int t = w.stop(Type::Button, name), d = w.dead(Type::Button, "Reset");
        w[t].framework = "Qt";
        w[t].className = "QToolButton";
        CHECK(is(w.run(), d, has(name, "More") ? Verdict::Unsure : Verdict::Unreachable));
    }
    // The marks for a key are no part of a name.
    FakeWindow w = twoStops();
    w.stop(Type::Button, "_Reset");
    const int reset = w.dead(Type::Button, "Reset");
    CHECK(has(why(w.run(), reset), "at another control with the same name"));
    // Two letters are no word to go by, but one name may be the beginning of the other.
    const auto command = [](const char* name, const char* entry) {
        FakeWindow m = twoStops();
        const int d = m.dead(Type::Button, name);
        m[d].command = 71;
        m.r.menu = {{std::string("Edit > ") + entry, entry, "", "", 71}};
        return verdict(m.run(), d);
    };
    CHECK(command("Go on", "Go") == Verdict::OtherKey && command("Go", "Go on") == Verdict::OtherKey && command("Go on", "Do so") == Verdict::Unreachable);
    CHECK(command("save{now", "My save") == Verdict::OtherKey && command("save:now", "My save") == Verdict::OtherKey);
    // A colon at the end is no part of a name either.
    FakeWindow f = twoStops();
    const int find = f.dead(Type::Button, "Find:");
    f.r.menu = {{"Edit > Find", "Find", "", "", 5}};
    CHECK(has(why(f.run(), find), "the menu entry \"Edit > Find\" has the same name"));
    // The number of a control further down belongs to whatever is around it.
    FakeWindow n = twoStops();
    const int g = n.add(Type::Group, "Tools"), in = n.dead(Type::Button, "Reset now", g);
    n[in].framework = "Win32";
    n[in].automationId = "71";
    n.r.menu = {{"Edit > Reset", "Reset", "", "", 71}};
    CHECK(is(n.run(), in, Verdict::Unreachable));
    // Keys that only open a box are none.
    for (const char* key : {"Up", "Down", "Left", "Right", "Alt+U"}) {
        FakeWindow k = twoStops();
        const int box = k.dead(Type::ComboBox, "Unit");
        k[box].accessKey = key;
        CHECK(is(k.run(), box, has(key, "Alt") ? Verdict::OtherKey : Verdict::Unreachable));
    }
    // Eight letters and a minus are no number that is made up anew.
    Element e;
    for (const char* id : {"settings-page-ok", "SETTINGS-PAGE-OK", "12345678-table", "12345678_abcd-x", "::::::::-1234-x"}) {
        e.automationId = id;
        CHECK(describe(e) == std::string("Unknown without a name, id ") + id);
    }
}

TEST("tabs, split buttons and rows that are no controls") {
    FakeWindow w = twoStops();
    const int strip = w.add(Type::Tab, "Pages");
    w.stop(Type::TabItem, "General", strip);
    Report r = w.run();
    CHECK(r.findings.empty() && r.controls == 3 && r.focused == 3);
    FakeWindow n = twoStops();
    const int nameless = n.stop(Type::Tab, "");
    CHECK(is(n.run(), nameless, Verdict::Unsure));
    // A button in a split button is a part of it, a split button in a group is a control.
    FakeWindow s = twoStops();
    const int split = s.stop(Type::SplitButton, "Send"), part = s.dead(Type::Button, "More", split);
    CHECK(!about(s.run(), part));
    const int group = s.add(Type::Group, "Tools"), alone = s.dead(Type::SplitButton, "Paste", group);
    CHECK(about(s.run(), alone));
    // Something drawn that cannot be clicked is none.
    FakeWindow c = twoStops();
    const int still = c.dead(Type::Custom, "Badge"), live = c.dead(Type::Custom, "Card");
    c[live].clickable = true;
    r = c.run();
    CHECK(!about(r, still) && r.controls == 3 && has(why(r, live), "it reacts to a click"));
    // An empty list of WPF that has the focus is one after all.
    FakeWindow l = twoStops();
    const int list = l.stop(Type::List, "Files");
    l[list].framework = "WPF";
    l.add(Type::Text, "end");
    CHECK(l.run().controls == 3);
}

TEST("where the text of a nameless control comes from") {
    for (Type t : {Type::Image, Type::Text}) for (const char* name : {"icon", ""}) {
        FakeWindow w = twoStops();
        const int b = w.stop(Type::Button, "");
        w.add(t, name, b);
        CHECK(is(w.run(), b, t == Type::Text && *name ? Verdict::Unsure : Verdict::NoName));
    }
    FakeWindow w = twoStops();
    const int list = w.stop(Type::List, ""), own = w.stop(Type::Custom, "");
    w.add(Type::Text, "Row", list);
    w[own].clickable = true;
    Report r = w.run();
    CHECK(has(why(r, list), "may read what is inside") && has(why(r, own), "may read what is inside"));
    // Only what stands between the signs of HTML goes, and only if it is HTML.
    const auto shown = [](const char* help) {
        FakeWindow h = twoStops();
        const int b = h.stop(Type::Button, "");
        h[b].help = help;
        return why(h.run(), b);
    };
    CHECK(has(shown("<!-- note -->Open <b>it</b>"), "\"Open it\"") && has(shown("File > Open"), "\"File > Open\"") && has(shown("a <{b}> c"), "\"a <{b}> c\""));
}

TEST("what else is around a control that keeps Tab") {
    // The button in the box is no other control.
    FakeWindow w;
    const int box = w.stop(Type::Edit, "Notes");
    w.swallows = {box};
    w.now = box;
    w.add(Type::Button, "Clear", box);
    CHECK(w.run().count(Verdict::Trap) == 0);
    // Every control has had the focus. There is nothing left to count.
    FakeWindow a;
    const int first = a.stop(Type::Button, "One");
    a.stop(Type::Button, "Two");
    const int keeps = a.stop(Type::Edit, "Notes");
    a.now = first;
    a.swallows = {keeps};
    Report r = a.run();
    CHECK(is(r, keeps, Verdict::Trap) && r.findings.size() == 1);
    // A table that draws something else each time is a doubt and nothing more.
    FakeWindow t = twoStops();
    const int table = t.stop(Type::Table, "Cells");
    t.inside[table] = 1000;
    r = t.run();
    CHECK(is(r, table, Verdict::Unsure) && faults(r) == 0);
    // From the last cell, Shift+Tab goes to a box outside, and that keeps it as well.
    FakeWindow c = twoStops();
    const int grid = c.add(Type::DataGrid, "Cells"), cell = c.stop(Type::DataItem, "A1", grid), out = c.stop(Type::Edit, "Notes");
    c.leaves[cell] = Key::ShiftTab;
    c.jumpBack[cell] = out;
    c.swallows = {out};
    CHECK(has(why(c.run(), cell), "Shift+Tab does") && !about(c.run(), grid));
    // Two editors that let Tab go after the same key.
    for (const char* name : {"monaco inputarea", "cm-content x", "other"}) {
        FakeWindow m = twoStops();
        const int e = m.stop(Type::Edit, "Code");
        m.swallows = {e};
        m[e].className = name;
        m.dead(Type::Button, "Run");
        bool hint = false;
        for (const Finding& f : m.run().findings) hint |= has(f.why, "try --leave ctrl+m");
        CHECK(hint == !has(name, "other"));
    }
    // The keys of the user were used on the way there and on the way back.
    FakeWindow k = twoStops();
    const int e = k.stop(Type::Edit, "Code");
    k.swallows = {e};
    k.opens = {e};
    k.r.leave = "ctrl+m";
    CHECK(k.run().count(Verdict::OtherKey) == 1);
}

TEST("walks that end in some other way") {
    CHECK(judge(Recording{}).exitCode() == 2 && has(judge(Recording{}).findings.at(0).why, "no window was read"));
    // More controls than keys.
    FakeWindow many;
    for (int i = 0; i < 700; i++) many.stop(Type::Button, "B" + std::to_string(i));
    Report r = many.run();
    CHECK(r.exitCode() == 2 && !r.complete && r.findings.size() == 1 && has(r.findings[0].why, "did not end within 600 keys"));
    // The focus is on something that nobody knows, three times.
    Recording lost = twoStops().r;
    for (int i = 0; i < 3; i++) { Step s; s.key = Key::Tab; s.strange = true; lost.steps.push_back(s); }
    r = judge(lost);
    CHECK(has(r.findings.at(0).why, "the focus is on something outside the list"));
    // A menu bar that Tab never leaves, and one entry before another window came.
    FakeWindow bar;
    bar.stop(Type::MenuBar, "Menu");
    CHECK(has(bar.run().findings.at(0).why, "the keyboard stayed inside a menu"));
    FakeWindow away;
    away.stop(Type::MenuItem, "File");
    away.stop(Type::Button, "OK");
    away.awayAt = 1;
    CHECK(has(away.run().findings.at(0).why, "another window came to the front"));
    // The opening keys changed nothing. That is only a fault of the keys if a menu is open.
    FakeWindow same = twoStops();
    same.r.sameWindow = true;
    CHECK(same.run().exitCode() == 0);
    Recording open = same.r;
    open.start.menu = true;
    CHECK(has(judge(open).findings.at(0).why, "picked nothing in it"));
    // One reason is enough for an unfinished walk, and for a window without controls.
    FakeWindow none = twoStops();
    none.now = -1;
    none.awayAt = 0;
    CHECK(none.run().count(Verdict::NotChecked) == 1);
    FakeWindow empty;
    empty.add(Type::Pane, "");
    allDrawn(empty, 0, 0, 100, 100);
    CHECK(empty.run().count(Verdict::NotChecked) == 1);
}

TEST("a dialog of a web page and what is in it") {
    FakeWindow w;
    const int page = w.add(Type::Document, "Page"), d = w.add(Type::Window, "Cookies", page);
    for (int i : {page, d}) w[i].framework = "Chrome";
    w.stop(Type::Button, "Accept", d);
    w.stop(Type::Button, "", d);
    w[w.add(Type::Button, "Off", d)].enabled = false;
    w[w.add(Type::Button, "Dull", d)].clickable = false;
    w[w.add(Type::Hyperlink, "Read", d)].clickable = true;
    w.dead(Type::Button, "Behind", page);
    w.order.push_back(7);
    Report r = w.run();
    std::string said;
    for (const Finding& f : r.findings) if (f.verdict == Verdict::NotChecked) said += f.why + "\n";
    CHECK(said.ends_with("--dismiss presses a button before the walk, here there are \"Accept\"\n"));
    CHECK(has(said, "among it 1 control."));
    // Most of the window is drawn by itself. That is still one line.
    allDrawn(w, 0, 0, 100, 100);
    CHECK(w.run().count(Verdict::NotChecked) == 1);
    // A group that has every stop in it is no dialog.
    FakeWindow g;
    const int group = g.add(Type::Group, "Form");
    g[group].framework = "Chrome";
    g.stop(Type::Button, "One", group);
    g.stop(Type::Button, "Two", group);
    const int behind = g.dead(Type::Button, "Behind");
    CHECK(is(g.run(), behind, Verdict::Unreachable));
}

TEST("what has to be around an area that draws itself") {
    // 0 nothing in it, 1 a text, 2 a row that had the focus, 3 nothing in it, but one of the two others was left out.
    for (int kind = 0; kind < 4; kind++) {
        FakeWindow w;
        const int a = w.stop(Type::Button, "One"), b = kind == 3 ? w.dead(Type::Button, "Two") : w.stop(Type::Button, "Two"), map = w.stop(Type::Pane, "Map");
        w[a].rect = {0, 0, 40, 40};
        w[b].rect = {40, 0, 40, 40};
        w[map].rect = {0, 40, 800, 760};
        if (kind == 1) w[w.add(Type::Text, "Legend", map)].rect = {0, 40, 40, 40};
        if (kind == 2) w[w.stop(Type::ListItem, "Row", map)].rect = {0, 40, 40, 40};
        allDrawn(w, 0, 0, 100, 100);
        const Report r = w.run();
        CHECK(is(r, map, Verdict::Unsure) == (kind < 2) && r.count(Verdict::NotChecked) == (kind >= 2));
    }
}

TEST("groups of buttons, once more") {
    const auto closed = [](auto&& change) {
        FakeWindow w = twoStops();
        const int bar = w.add(Type::ToolBar, "Tools"), a = w.dead(Type::Button, "Cut", bar), b = w.dead(Type::Button, "Copy", bar);
        change(w, a, b);
        return std::pair{w.run(), bar};
    };
    auto [keys, bar] = closed([](FakeWindow& w, int a, int b) { w[a].accessKey = "Alt+C"; w[b].accessKey = "Alt+O"; });
    CHECK(is(keys, bar, Verdict::OtherKey) && has(why(keys, bar), "for example Alt+C for Button \"Cut\""));
    CHECK(has(why(closed([](FakeWindow& w, int a, int b) { w[a].shortcut = "Ctrl+X"; w[b].shortcut = "Ctrl+C"; }).first, bar), "for example Ctrl+X for Button \"Cut\""));
    const auto entry = [](const char* path, const char* name, int id) { return MenuEntry{path, name, "", "", id}; };
    CHECK(has(why(closed([&](FakeWindow& w, int, int) { w.r.menu = {entry("File > Open", "Open", 1)}; }).first, bar), "No other key and no menu entry was found for Button \"Cut\", Button \"Copy\""));
    CHECK(has(why(closed([&](FakeWindow& w, int a, int) { w[a].name = ""; w.r.menu = {entry("File > entry 1", "", 1), entry("Edit > Copy", "Copy", 2)}; }).first, bar), "was found for Button without a name"));
    // The first entry with the name is the one that is named.
    FakeWindow m = twoStops();
    const int d = m.dead(Type::Button, "Find");
    m.r.menu = {entry("Edit > Find", "Find", 1), entry("View > Find", "Find", 2)};
    CHECK(has(why(m.run(), d), "\"Edit > Find\""));
    // After a control that was missing from the list, the buttons of the bar are named and not the bar.
    FakeWindow l = twoStops();
    l[2].late = true;
    const int t = l.add(Type::ToolBar, "Tools"), a = l.dead(Type::Button, "Cut", t), b = l.dead(Type::Button, "Copy", t);
    CHECK(l.run().findings.back().also == std::vector<int>({a, b}));
    // Two that only share a line are both named.
    FakeWindow q = twoStops();
    q[2].late = true;
    const int close = q.dead(Type::Button, "Close"), flo = q.dead(Type::Button, "Float");
    q[close].className = q[flo].className = "QDockWidgetTitleButton";
    CHECK(q.run().findings.back().also == std::vector<int>({close, flo}));
    // A toolbar in a list stands for itself.
    FakeWindow in = twoStops();
    const int list = in.stop(Type::List, "Files"), tools = in.add(Type::ToolBar, "Tools", list);
    in.dead(Type::Button, "Cut", tools);
    Report r = in.run();
    CHECK(about(r, tools) && !about(r, list));
    // Only radio buttons lead to radio buttons.
    FakeWindow o;
    const int g = o.add(Type::Group, "Size");
    o.stop(Type::Button, "OK", g);
    o.stop(Type::Button, "Cancel", g);
    const int radio = o.dead(Type::RadioButton, "Small", g);
    CHECK(is(o.run(), radio, Verdict::Unreachable));
}

TEST("digits, menus and what looks like them") {
    // Ten labels are no number pad, and a box next to ten buttons is no key of it.
    for (Type t : {Type::Text, Type::Button}) {
        FakeWindow w = twoStops();
        const int pad = w.add(Type::Pane, "Pad");
        for (char c = '0'; c <= '9'; c++) w[w.dead(t, std::string(1, c), pad)].rect.x = 200 + 30 * (c - '0');
        const int plus = w.dead(Type::Button, "+", pad), box = w.dead(Type::CheckBox, "Degrees", pad);
        const Report r = w.run();
        CHECK(is(r, box, Verdict::Unreachable) && is(r, plus, Verdict::Unreachable) == (t == Type::Text));
    }
    // A text in a menu bar is no entry.
    FakeWindow w = twoStops();
    const int bar = w.add(Type::MenuBar, "Menu");
    w.add(Type::Text, "Version 2", bar);
    const int reset = w.dead(Type::Button, "Reset");
    CHECK(is(w.run(), reset, Verdict::Unreachable));
    // Only a button of Qt that is a tool button may have a menu without saying so. In a web page not even one that says so.
    struct { Type type; const char *framework, *className; bool popup, menu; } cases[] = {
        {Type::Button, "Qt", "QToolButton", false, true}, {Type::Button, "Qt", "QPushButton", false, false}, {Type::Button, "Win32", "MyToolButton", false, false},
        {Type::CheckBox, "Qt", "QToolButton", false, false}, {Type::Button, "Win32", "", true, true}, {Type::Button, "Gecko", "", true, false}, {Type::Button, "Chrome", "", true, false}};
    for (const auto& c : cases) {
        FakeWindow m = twoStops();
        const int b = m.stop(c.type, "More"), d = m.dead(Type::Button, "Reset");
        m[b].framework = c.framework;
        m[b].className = c.className;
        m[b].popup = c.popup;
        CHECK(is(m.run(), d, c.menu ? Verdict::Unsure : Verdict::Unreachable));
    }
    // An entry that is switched off does nothing for the button.
    for (bool on : {true, false}) {
        FakeWindow m = twoStops();
        const int e = m.add(Type::MenuItem, "Reset"), d = m.dead(Type::Button, "Reset");
        m[e].enabled = on;
        CHECK(is(m.run(), d, on ? Verdict::Unsure : Verdict::Unreachable));
    }
    // The title bar that follows belongs to another window.
    FakeWindow dock = twoStops();
    const int panel = dock.add(Type::Window, "Layers"), in = dock.dead(Type::Button, "Add", panel);
    dock.add(Type::TitleBar, "");
    CHECK(is(dock.run(), in, Verdict::Unreachable) && !about(dock.run(), panel));
}

TEST("things that can be clicked in one another") {
    // Drawn things in a button and a button with the same name belong to it.
    FakeWindow w = twoStops();
    const int b = w.stop(Type::Button, "Send"), c = w.dead(Type::Custom, "arrow", b);
    w[c].clickable = true;
    CHECK(!about(w.run(), c));
    const int d = w.dead(Type::Button, "Share"), e = w.dead(Type::Button, "Share", d);
    w[e].rect = {600, 600, 50, 20};
    Report r = w.run();
    CHECK(about(r, d) && about(r, d)->count == 2 && !about(r, e));
    // An area counts as one around other controls only if they have a name and can be clicked.
    for (int kind = 0; kind < 3; kind++) {
        FakeWindow a = twoStops();
        const int card = a.dead(Type::Button, "Card"), in = a.dead(kind == 1 ? Type::Text : Type::Group, kind == 2 ? "" : "Title", card);
        a[in].clickable = kind != 1;
        CHECK(is(a.run(), card, kind ? Verdict::Unreachable : Verdict::Unsure));
    }
    FakeWindow k = twoStops();
    const int esc = k.dead(Type::Button, "Close"), ok = k.dead(Type::Button, "Go");
    k[esc].shortcut = "Esc";
    k[ok].shortcut = "Enter";
    CHECK(has(why(k.run(), esc), "in a Windows dialog Esc presses it") && has(why(k.run(), ok), "in a Windows dialog Enter presses it"));
}

TEST("a control that does not show the focus") {
    for (Type t : {Type::Button, Type::CheckBox, Type::RadioButton, Type::Hyperlink, Type::SplitButton, Type::Slider, Type::ComboBox}) {
        FakeWindow w;
        w.stop(Type::Edit, "Name");
        int b = w.stop(t, "Reset");
        w.stop(Type::Button, "OK");
        w.paint();
        CHECK(w.run().findings.empty());
        w.plain = {b};
        Report r = w.run();
        CHECK(r.findings.size() == 1 && is(r, b, Verdict::NoSign) && r.exitCode() == 0 && r.faults() == 0 && r.complete);
        CHECK(why(r, b) == "it got focus with Tab and with Shift+Tab, and nothing in the window changed when it came and when it went");
        CHECK(textReport(w.r, r).find("\nno focus sign " + describe(w[b]) + "\n    at ") != std::string::npos);
        CHECK(textReport(w.r, r).find("\nno fault found, 1 without a focus sign; 0 unsure") != std::string::npos);
        CHECK(planSummary({"main"}, {r}, {}) == "1 window\n    main  no fault found, 1 without a focus sign\n");
        CHECK(jsonReport(w.r, r).find("\"verdict\":\"no focus sign\",\"what\":\"" + std::string(typeName(t)) + " ") != std::string::npos);
        CHECK(jsonReport(w.r, r).find("\"exit\":0,") != std::string::npos);
        CHECK(githubReport(w.r, r).find("::warning title=rsNoMouse%3A no focus sign::") == 0);
        // Whoever has looked at the reports can let it fail a build.
        r.strict = true;
        CHECK(r.exitCode() == 1 && r.faults() == 1);
        CHECK(textReport(w.r, r).find("\n0 unreachable, 0 trap, 0 without a name, 1 without a focus sign; 0 unsure") != std::string::npos);
        CHECK(jsonReport(w.r, r).find("\"exit\":1,") != std::string::npos);
        CHECK(githubReport(w.r, r).find("::error title=rsNoMouse%3A no focus sign::") == 0);
        CHECK(planSummary({"main"}, {r}, {}) == "1 window\n    main  1 fault\n");
        CHECK(!drawFindings(w.r, r).pixels.empty() && r.findings[0].mark == 1);
    }
    // An empty list of Windows shows nothing, and a tab strip or a box is no button.
    for (Type t : {Type::List, Type::Tree, Type::DataGrid, Type::Tab, Type::TabItem, Type::Edit, Type::Document, Type::Custom, Type::Pane, Type::Spinner}) {
        FakeWindow w;
        w.stop(Type::Button, "Name");
        w.plain = {w.stop(t, "Reset")};
        w.stop(Type::Button, "OK");
        w.paint();
        CHECK(!w.run().count(Verdict::NoSign) && w.r.steps[2].went == 0);
    }
}

TEST("half of the evidence for a missing focus sign") {
    // One change on one of the four ways is enough, and so is one way that nobody could see.
    FakeWindow w;
    w.stop(Type::Edit, "Name");
    int b = w.stop(Type::Button, "Reset");
    w.stop(Type::Button, "OK");
    w.paint();
    w.plain = {b};
    w.run();
    std::vector<std::optional<int>*> ways;
    for (size_t i = 1; i < w.r.steps.size(); i++) {
        if (w.r.steps[i].came == 0) ways.push_back(&w.r.steps[i].came);
        if (w.r.steps[i].went == 0) ways.push_back(&w.r.steps[i].went);
    }
    CHECK(ways.size() == 4 && judge(w.r).count(Verdict::NoSign) == 1);
    for (auto* way : ways) for (int changed : {1, 1000000}) { *way = changed; CHECK(judge(w.r).findings.empty()); *way = 0; }
    // Without the way there, without the way back, only coming, only going.
    for (int skip : {3, 12, 5, 10}) {
        for (int k = 0; k < 4; k++) if (skip >> k & 1) ways[size_t(k)]->reset();
        CHECK(judge(w.r).count(Verdict::NoSign) == 0);
        for (auto* way : ways) *way = 0;
    }
    // One of the two ways each is what it needs at least.
    ways[1]->reset();
    ways[2]->reset();
    CHECK(judge(w.r).count(Verdict::NoSign) == 1);
}

TEST("no picture shows any focus") {
    FakeWindow w;
    int a = w.stop(Type::Button, "One"), b = w.stop(Type::Button, "Two"), c = w.stop(Type::Button, "Three");
    w.paint();
    w.plain = {a, b, c};
    Report r = w.run();
    CHECK(r.findings.size() == 1 && is(r, a, Verdict::Unsure) && r.findings[0].count == 3 && r.findings[0].also.size() == 2 && r.exitCode() == 0);
    CHECK(why(r, a).find("this and 2 more got focus and nothing in the window showed it. No other control showed it either") == 0);
    // One that shows it proves the pictures.
    w.plain = {a, b};
    r = w.run();
    CHECK(r.count(Verdict::NoSign) == 2 && r.count(Verdict::Unsure) == 0);
    // Nothing is drawn where the first one is. The cells next to it do not count.
    const Rect at = w[a].rect;
    for (size_t i = 0; i < w.r.picture.busy.size(); i++) w.r.picture.busy[i] = w.r.picture.busy[i] && !at.touches({int(i) % 125 * 8, int(i) / 125 * 8, 8, 8});
    r = w.run();
    CHECK(r.count(Verdict::NoSign) == 1 && why(r, a) == "it got focus, but nothing is drawn in its place" && r.exitCode() == 0);
    // Only the last cell under the control, then the first one behind it, in every direction.
    const std::vector<bool> none(12500);
    auto cell = [&](int x, int y) { w.r.picture.busy = none; w.r.picture.busy[size_t(y / 8 * 125 + x / 8)] = true; return why(w.run(), a) != "it got focus, but nothing is drawn in its place"; };
    w[b].type = Type::Pane;
    CHECK(cell(at.x, at.y) && cell(at.right() - 1, at.bottom() - 1));
    CHECK(!cell(at.x / 8 * 8 - 1, at.y) && !cell(at.x, at.y / 8 * 8 - 1) && !cell((at.right() + 7) / 8 * 8, at.y) && !cell(at.x, (at.bottom() + 7) / 8 * 8));
    // A control that hangs out of the picture on the left and at the top.
    w[a].rect = {-50, -30, 60, 40};
    CHECK(cell(0, 0) && cell(8, 8) && !cell(16, 0) && !cell(0, 16));
    w[a].rect = at;
    w[b].type = Type::Button;
    // A saved walk without a picture.
    w.r.picture = {};
    r = w.run();
    CHECK(r.count(Verdict::NoSign) == 0 && r.findings.size() == 1 && r.findings[0].count == 2);
}

// Nobody can see from outside whether the program has a key of its own for it, and most wrong alarms were of that kind.
TEST("a control that Tab leaves out counts only with strict") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    const int b = w.dead(Type::Button, "Reset");
    Report r = w.run();
    auto has = [](const std::string& text, const char* part) { return text.find(part) != std::string::npos; };
    CHECK(is(r, b, Verdict::Unreachable) && r.faults() == 0 && r.exitCode() == 0 && r.complete);
    CHECK(has(textReport(w.r, r), "\nunreachable  Button \"Reset\"\n    at ") && has(textReport(w.r, r), "The program may have a key of its own"));
    CHECK(has(textReport(w.r, r), "\nno fault found, 1 unreachable not counted; 0 unsure. 2 of 3"));
    CHECK(has(githubReport(w.r, r), "::notice title=rsNoMouse%3A unreachable::") && has(jsonReport(w.r, r), "\"exit\":0,"));
    CHECK(planSummary({"main"}, {r}, {}) == "1 window\n    main  no fault found, 1 unreachable not counted\n");
    r.strict = true;
    CHECK(r.faults() == 1 && r.exitCode() == 1);
    CHECK(!has(textReport(w.r, r), "a key of its own") && has(textReport(w.r, r), "\n1 unreachable, 0 trap, 0 without a name; 0 unsure."));
    CHECK(has(githubReport(w.r, r), "::error title=rsNoMouse%3A unreachable::"));
    // Next to something that does count.
    w.stop(Type::Button, "");
    r = w.run();
    CHECK(r.faults() == 1 && r.exitCode() == 1 && has(textReport(w.r, r), "\n0 trap, 1 without a name, 1 unreachable not counted; 0 unsure."));
    CHECK(planSummary({"main"}, {r}, {}) == "1 window\n    main  1 fault, 1 unreachable not counted\n");
}

// The names were cleaned anew for every pair of controls.
TEST("many controls with long names are judged at once") {
    FakeWindow w;
    for (int i = 0; i < 3; i++) w.stop(Type::Button, "Stop " + std::to_string(i));
    for (int i = 0; i < 1500; i++) {
        const int b = w.dead(Type::Button, std::string(3900, 'x') + std::to_string(i));
        w[b].rect = {5 + i % 50 * 19, 300 + i / 50 * 16, 15, 12};
    }
    w.run();
    const auto begin = std::chrono::steady_clock::now();
    const Report r = judge(w.r);
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    CHECK(r.count(Verdict::Unreachable) == 1500);
    if (took >= 20000) std::printf("    %d ms\n", int(took));
    CHECK(took < 20000);
}
