// SPDX-License-Identifier: GPL-3.0-or-later
// Most cases here are wrong alarms that the first trial on real programs produced.
#include "../src/report.h"
#include "check.h"
#include "window.h"

using namespace nomouse;

static const Finding* about(const Report& r, int element) {
    for (auto& f : r.findings) if (f.element == element) return &f;
    return nullptr;
}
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
    CHECK(r.exitCode() == 1);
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
