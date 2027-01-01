// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/accept.h"
#include "../src/json.h"
#include "../src/keys.h"
#include "../src/picture.h"
#include "../src/report.h"
#include "../src/walk.h"
#include "check.h"
#include "window.h"

#include <chrono>
#include <random>
#include <stdexcept>
#include <tuple>

using namespace nomouse;

template <class F> static bool throws(F&& f) { try { f(); } catch (const std::runtime_error&) { return true; } return false; }

TEST("shortcuts written in names") {
    struct { const char *text, *key; } yes[] = {
        {"Save (Ctrl+S)", "Ctrl+S"}, {"Play/pause (Space)", "Space"}, {"Set start (i)", "i"}, {"Undo [Ctrl+Z]", "Ctrl+Z"},
        {"Refresh (F5)", "F5"}, {"Previous (Alt+\xE2\x86\x90)", "Alt+\xE2\x86\x90"}, {"Save\tCtrl+Shift+S", "Ctrl+Shift+S"},
        {"Save - Ctrl+S", "Ctrl+S"}, {"Copy (Ctrl+C, Ctrl+Insert)", "Ctrl+C, Ctrl+Insert"}, {"Zoom (Ctrl++)", "Ctrl++"}, {"Ctrl+F", "Ctrl+F"},
        // Tooltips have more than one line.
        {"Bold\nCtrl+B", "Ctrl+B"}, {"Bold\r\nCtrl+B\r\nMakes the text bold", "Ctrl+B"}, {"Play\n(Space)", "Space"}, {"Find\nwith Ctrl+F\nor the menu", "Ctrl+F"},
        {"Run (F9)", "F9"}, {"Grid (F10)", "F10"}, {"Debug (F24)", "F24"}, {"Help (F1)", "F1"}, {"Save () (Ctrl+S)", "Ctrl+S"},
        // Brackets in brackets. The inner ones hold the key, unless it is a bracket itself.
        {"Bold (the marked text (Ctrl+B))", "Ctrl+B"}, {"Play [or pause [Space]]", "Space"}, {"Out ((((deep (F7)", "F7"}, {"Open (Ctrl+()", "Ctrl+("},
        // Other words for the modifiers, and letters of two, three and four bytes.
        {"Files (Win+E)", "Win+E"}, {"Save (Strg+S)", "Strg+S"}, {"Find (Cmd+K)", "Cmd+K"}, {"Copy (Control+C)", "Control+C"}, {"All (Shift+A)", "Shift+A"},
        {"Euro (Ctrl+\xC3\xA9)", "Ctrl+\xC3\xA9"}, {"Euro (Ctrl+\xE0\xB8\x81)", "Ctrl+\xE0\xB8\x81"}, {"Clef (Ctrl+\xF0\x9D\x84\x9E)", "Ctrl+\xF0\x9D\x84\x9E"},
        {"Nko (Ctrl+\xDF\x8A)", "Ctrl+\xDF\x8A"}, {"Wide (Ctrl+\xEF\xBC\xA1)", "Ctrl+\xEF\xBC\xA1"}};
    for (auto& t : yes) { if (shortcutIn(t.text) != t.key) std::printf("    %s -> %s\n", t.text, shortcutIn(t.text).c_str()); CHECK(shortcutIn(t.text) == t.key); }
    for (auto t : {"", "File(s)", "DROP FILE(S)", "Reset (all)", "C++", "Search (beta)", "Size (10 MB)", "Go up", "Tab", "Enter", "Page F5", "a + b", "(", "Total (12)", "Left", "1 + 1", "Copy (Ctrl+)", "Bold\n", "Press\nEnter", "a\n+ b", "(Space)", "Paint (Fab)", "Go (F25)", "Go (F100)", "Go (F4294967297)", "Go (F/)", "Copy (Ctrl+\xC3\xA9\xC3\xA9)", "Hold Ctrl+Shift"})
        { if (!shortcutIn(t).empty()) std::printf("    %s -> %s\n", t, shortcutIn(t).c_str()); CHECK(shortcutIn(t).empty()); }
}

TEST("keys that may open a window") {
    std::string no;
    auto k = openingKeys("alt+t o  Ctrl+Shift+F5 ctrl+,", no);
    CHECK(k && k->size() == 4 && no.empty());
    CHECK((*k)[0].keys == std::vector<std::string>({"alt", "t"}));
    CHECK(openingKeys("a z 0 9 left right up down f1 f4 f24 ctrl+f4 shift+f10 ctrl+shift+left", no) && no.empty());
    CHECK(openingKeys("", no)->empty() && openingKeys("  ", no)->empty());
    for (auto t : {"enter", "space", "ctrl+enter", "alt+space", "esc", "alt+f4", "ctrl+alt+f4", "delete", "win+r", "tab", "ctrl+", "+", "return", "f25", "ctrl+ctrl",
                   "alt+f04", "f04", "f00", "ctrl", "a+b", "ctrl+-", "alt+shift+f4"})
        { no.clear(); if (openingKeys(t, no)) std::printf("    %s was allowed\n", t); CHECK(!openingKeys(t, no)); CHECK(!no.empty()); }
}

TEST("the walk has no word for Enter or Space") {
    for (auto t : {"Enter", "Space", "Esc", "F6", "Alt+F4", "tab"}) CHECK(throws([&] { keyFromName(t); }));
    CHECK(throws([] { readRecording(R"({"format":1,"elements":[{"type":"Window"}],"steps":[{"key":"Enter"}]})"); }));
    // A recording whose keys are out of order was not made by the walk.
    Recording r = readRecording(R"({"format":1,"elements":[{"type":"Window"},{"parent":0,"type":"Button"}],"steps":[{"key":"Ctrl+Tab","uia":1}]})");
    CHECK(throws([&] { judge(r); }));
}

TEST("the walk, key by key") {
    // What is pressed next, for a window with this many buttons and these answers so far. -1 is no control, 0 the window itself.
    Recording r;
    auto look = [&](int buttons, std::vector<std::pair<Key, int>> steps) {
        r = {};
        r.elements.push_back({});
        for (int i = 0; i < buttons; i++) { Element e; e.parent = 0; e.type = Type::Button; r.elements.push_back(e); }
        for (auto [key, uia] : steps) { Step s; s.key = key; s.uia = uia; r.steps.push_back(s); }
        return follow(r);
    };
    const Key tab = Key::Tab, back = Key::ShiftTab, ctrl = Key::CtrlTab, done = Key::None;
    // Three keys without an answer are enough, once a control had the focus it takes twenty.
    CHECK(look(2, {{tab, -1}, {tab, 0}}).next == tab && look(2, {{tab, -1}, {tab, 0}, {tab, -1}}).next == done);
    CHECK(look(2, {{tab, 1}, {tab, -1}, {tab, 0}, {tab, -1}}).next == tab);
    std::vector<std::pair<Key, int>> lost(20, {tab, -1});
    lost.insert(lost.begin(), {tab, 1});
    CHECK(look(2, lost).next == done && r.steps.size() == 21 && follow(r).forward.end == End::NoFocus);
    lost.pop_back();
    CHECK(look(2, lost).next == tab);
    // Stuck: Tab twice, then Ctrl+Tab. On the way back Shift+Tab alone has to do, but only on the same control.
    CHECK(look(2, {{tab, 1}, {tab, 1}}).next == tab && look(2, {{tab, 1}, {tab, 1}, {tab, 1}}).next == ctrl);
    CHECK(look(2, {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, 1}}).next == back);
    CHECK(look(2, {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, 1}, {back, 1}}).next == back);
    Walk w = look(2, {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, 1}, {back, 1}, {back, 1}});
    CHECK(w.next == done && w.back.end == End::Stuck && w.back.stuckOn == 1);
    CHECK(look(2, {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, 1}, {back, 2}, {back, 2}, {back, 2}}).next == ctrl);
    CHECK(look(2, {{tab, 1}, {tab, 2}, {tab, 1}, {back, 1}, {back, 1}}).next == ctrl);
    // The focus went away with Ctrl+Tab: on with Tab.
    CHECK(look(2, {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, -1}}).next == tab);
    // Stops on the window itself count for one round of Tab, and only if somebody names the window.
    CHECK(look(2, {{tab, 1}, {tab, 0}, {tab, -1}, {tab, 2}, {tab, 1}, {back, 0}, {back, 2}}).unseen == 1);
    r.steps[2].win32 = 0;
    CHECK(follow(r).unseen == 2);
    r.steps[2].strange = true;
    CHECK(follow(r).unseen == 1 && follow(r).strange);
    // A window without anything in it is its own control.
    CHECK(look(0, {{tab, 0}, {tab, 0}, {ctrl, 0}}).forward.end == End::Stuck);
    // 600 keys, then no more.
    std::vector<std::pair<Key, int>> many;
    for (int i = 1; i <= maxSteps; i++) many.push_back({tab, i});
    CHECK(look(700, many).forward.end == End::Running);
    many.push_back({tab, maxSteps + 1});
    w = look(700, many);
    CHECK(w.next == done && w.forward.end == End::Limit && w.back.stops.empty());
    // A late control without a size is no sign of an incomplete list.
    look(2, {{tab, 1}});
    for (auto [width, height] : {std::pair(0, 20), std::pair(20, 0), std::pair(20, 20)}) {
        r.elements[1].late = true;
        r.elements[1].rect = {5, 5, width, height};
        CHECK(follow(r).late == (width && height));
    }
    r.elements[1].rect = {5, 5, 1, 1};
    CHECK(follow(r).late);
    // Who has the focus, and what lies inside what.
    look(1, {});
    CHECK(isInside(r, 1, 0) && isInside(r, 0, 0) && !isInside(r, 0, 1) && !isInside(r, -1, -1) && focusOf(r, r.start) == -1);
    look(0, {});
    CHECK(focusOf(r, r.start) == 0 && follow(r).reached == std::vector<bool>({true}));
    // Focus before the first key counts, even if Tab never comes back to it.
    look(3, {{tab, 1}, {tab, 2}, {tab, 1}});
    r.start.uia = 3;
    CHECK(follow(r).reached == std::vector<bool>({false, true, true, true}));
    r.steps[1].menu = true;
    CHECK(follow(r).forward.end == End::Menu && follow(r).next == done);
    // Every control brings the count of lost keys back to nothing, and the count of keys that did nothing.
    lost.insert(lost.end(), {{tab, 2}, {tab, -1}, {tab, -1}});
    CHECK(look(2, lost).next == tab);
    w = look(3, {{tab, 1}, {tab, 1}, {tab, 2}, {tab, 2}, {tab, 3}, {tab, 3}, {tab, 1}});
    CHECK(w.forward.end == End::Round && w.leftWith.empty() && w.next == back);
    // The keys of the user free one control and are needed again for the next one.
    const Key leave = Key::Leave;
    const std::vector<std::pair<Key, int>> stuck = {{tab, 1}, {tab, 1}, {tab, 1}, {ctrl, 1}, {leave, 1}, {tab, 2}, {tab, 2}, {tab, 2}, {ctrl, 2}};
    auto press = [&](Key key, int uia) { Step s; s.key = key; s.uia = uia; r.steps.push_back(s); };
    look(2, {});
    r.leave = "Ctrl+M";
    for (auto [key, uia] : stuck) press(key, uia);
    const std::vector<std::pair<int, Key>> freed = {{1, leave}};
    CHECK(follow(r).next == leave && follow(r).leftWith == freed);
    // An area that draws itself gets thirty Tabs, before and after those keys.
    look(2, {});
    r.leave = "Ctrl+M";
    auto draws = [&] { for (Step& s : r.steps) { s.drawn = true; s.typed = 0; } return follow(r); };
    for (int i = 0; i < 30; i++) press(tab, 1);
    CHECK(draws().next == tab);
    press(tab, 1);
    CHECK(draws().next == ctrl);
    press(ctrl, 1);
    press(leave, 1);
    for (int i = 0; i < 28; i++) press(tab, 1);
    CHECK(draws().next == tab);
    press(tab, 1);
    CHECK(draws().next == back && draws().forward.end == End::Stuck);
}

TEST("JSON") {
    Json j = parseJson(R"( {"a":[1,-2,true,null,"x\n\u00e9\ud83d\ude00"],"b":{}} )");
    CHECK(j.find("a")->items.size() == 5);
    CHECK(j.find("a")->items[1].number == -2);
    CHECK(j.find("a")->items[4].text == "x\n\xC3\xA9\xF0\x9F\x98\x80");
    CHECK(parseJson("\"\\r\\b\\f\\/\\u00AF\\u00af\\u007f\\u0080\\u07ff\\u0800\\ue000\\ud800\\udc00\\udbff\\udfff\"").text ==
          "\r\b\f/\xC2\xAF\xC2\xAF\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEE\x80\x80\xF0\x90\x80\x80\xF4\x8F\xBF\xBF");
    CHECK(parseJson("99999999999999999").number == 99999999999999999 && parseJson("[0]").items[0].number == 0);
    CHECK(parseJson(std::string(63, '[') + "0" + std::string(63, ']')).items.size() == 1 && throws([] { parseJson(std::string(64, '[') + "0" + std::string(64, ']')); }));
    // Half a letter is lost, what stands behind it is not.
    CHECK(parseJson("\"\\ud800\\u0041\"").text == "\xEF\xBF\xBD" "A" && parseJson("\"\\ud800\\ud83d\\ude00\"").text == "\xEF\xBF\xBD\xF0\x9F\x98\x80");
    CHECK(parseJson("\"\\ude00x\"").text == "\xEF\xBF\xBDx" && parseJson("\"\\ud800\"").text == "\xEF\xBF\xBD");
    // The first and the last of each kind.
    CHECK(parseJson("\"\\uffff\\ud7ff\\udc00\\ud800\\udbff\\udfff\"").text == "\xEF\xBF\xBF\xED\x9F\xBF\xEF\xBF\xBD\xEF\xBF\xBD\xF4\x8F\xBF\xBF" && parseJson("\"\\udfff\"").text == "\xEF\xBF\xBD");
    CHECK(throws([] { parseJson("\"\x1F\""); }) && parseJson("\" \"").text == " " && quoteJson("\x1F ") == "\"\\u001f \"");
    // "--json -" prints to the terminal, and these are commands for some of them.
    CHECK(quoteJson("a\xC2\x9B" "b\xC2\xA0\xC2") == "\"a\\u009bb\xC2\xA0\xC2\"" && parseJson(quoteJson("a\xC2\x9B" "b")).text == "a\xC2\x9B" "b");
    for (auto t : {"", "{", "[1,]", "{\"a\"}", "tru", "\"\\x\"", "\"a", "1 2", "--1", "[", "\"\\u12\"", "99999999999999999999", "1.5", "\"\\u00g0\"", "\"\\u00G0\"", "\"\\u00:0\"", "\"\\u00`0\"", "\"\\u00@0\"", "\"\\u00/0\"", "\"\\", "\"\t\""}) CHECK(throws([&] { parseJson(t); }));
    CHECK(throws([] { parseJson(std::string(100000, '[')); }));
    std::string odd = "a\"b\\c\n\t\x01 \xC3\xA9";
    CHECK(parseJson(quoteJson(odd)).text == odd);
}

TEST("bad recordings are refused") {
    for (auto t : {"{}", R"({"format":2})", R"({"format":1,"elements":[{"parent":0}]})", R"({"format":1,"elements":[{},{}]})", R"({"format":1,"elements":[{},{"parent":5}]})",
                   R"({"format":1,"elements":[{}],"start":{"uia":1}})", R"({"format":1,"window":[1,2]})", R"({"format":1,"window":[1,2,3,99999999999]})"})
        CHECK(throws([&] { readRecording(t); }));
}

TEST("a value of the wrong kind is no missing value") {
    // Taken for missing, "tabStop": "yes" would mean that the control has no Tab stop, and it would be reported.
    auto with = [](const std::string& element, const std::string& rest) { return R"({"format":1,"elements":[{"type":"Window"},{"parent":0,)" + element + "}]" + rest + "}"; };
    CHECK(readRecording(with(R"("type":"Button","name":"OK","tabStop":true)", R"(,"notes":["a"],"steps":[])")).elements.size() == 2);
    for (auto t : {R"("tabStop":"yes")", R"("focusable":1)", R"("enabled":null)", R"("name":5)", R"("command":"7")", R"("rect":"0,0,1,1")", R"("rect":[0,0,"1",1])", R"("type":"Buton")", R"("type":3)"})
        { if (!throws([&] { readRecording(with(t, "")); })) std::printf("    %s was read\n", t); CHECK(throws([&] { readRecording(with(t, "")); })); }
    for (auto t : {R"(,"steps":{})", R"(,"steps":[5])", R"(,"notes":"a")", R"(,"notes":[1])", R"(,"menu":"File")", R"(,"start":[])", R"(,"sameWindow":"no")", R"(,"problem":false)", R"(,"picture":[])"})
        { if (!throws([&] { readRecording(with(R"("type":"Button")", t)); })) std::printf("    %s was read\n", t); CHECK(throws([&] { readRecording(with(R"("type":"Button")", t)); })); }
    CHECK(throws([] { readRecording(R"({"format":1,"elements":"none"})"); }));
    CHECK(throws([] { readRecording(R"({"format":1,"elements":[7]})"); }));
}

TEST("a file with more values than any walk or list is refused before it fills the memory") {
    // The list itself is a value too. What stands in it makes no difference, and neither do fields.
    auto refused = [](const std::string& one, int times, const char* why) {
        std::string json = "[";
        for (int k = 0; k < times; k++) json += (k ? "," : "") + one;
        try { parseJson(json + "]"); } catch (const std::exception& e) { return std::string(e.what()).find(why) != std::string::npos; }
        return false;
    };
    const char* many = "JSON: more than 1000000 values, no walk or list has that many at byte ";
    CHECK(!refused("0", 999999, "") && refused("0", 1000000, many));
    CHECK(!refused("{\"a\":0,\"b\":[]}", 333333, "") && refused("{\"a\":0,\"b\":[]}", 333334, many));
    // It stops at the first one too many, whatever comes after it.
    CHECK(refused("0", 1500000, "at byte 1999999"));
}

TEST("the size of a file has a limit, and the largest walk fits") {
    auto why = [](const std::string& s) { try { parseJson(s); } catch (const std::exception& e) { return std::string(e.what()); } return std::string(); };
    // files.cmake reads a file right at the limit.
    CHECK(why(std::string(maxJson, ' ') + "0") == "JSON: more than 64 MB, no walk or list is that large at byte 67108864");
    // Everything the walk has a limit for, at that limit: 6000 elements with every value, 600 steps, a picture larger than any screen
    // and 3000 menu entries, seven menus deep, each 511 letters of three bytes. Names have no limit of their own.
    std::string entry, path;
    for (int i = 0; i < 511; i++) entry += "\xE6\x96\x87";
    for (int i = 0; i < 7; i++) path += (i ? " > " : "") + entry;
    Recording r;
    r.program = r.title = r.className = entry;
    r.picture = {0, 0, 4000, 1000, std::vector<bool>(4000000, true)};
    for (int i = 0; i < 6000; i++) {
        Element e;
        e.parent = i ? 0 : -1;
        e.type = Type::Hyperlink;
        e.name = e.className = e.automationId = e.framework = e.accessKey = e.shortcut = e.help = std::string(500, 'a');
        e.rect = {-1000000, -1000000, 1000000, 1000000};
        e.enabled = false;
        e.offscreen = e.focusable = e.clickable = e.late = e.added = e.readOnly = e.popup = true;
        e.tabStop = true;
        e.down = e.up = 5999;
        e.command = 65535;
        r.elements.push_back(e);
    }
    for (int i = 0; i < 3000; i++) r.menu.push_back({path, entry, "Alt+A B C D E F G", entry, 65535});
    for (int i = 0; i < 600; i++) { Step s{Key::ShiftTab, 5999, 5999, true, true, true, -1000000, true, 1000000}; r.steps.push_back(s); }
    const std::string saved = writeRecording(r);
    CHECK(saved.size() == 65758541 && saved.size() <= maxJson);
    Recording again = readRecording(saved);
    CHECK(again.menu.size() == 3000 && again.menu[2999].path == path.substr(0, 3999));   // see the next test
    again.menu = r.menu;
    CHECK(writeRecording(again) == saved);
}

TEST("a long name or id is cut, because the report repeats it for every finding") {
    const std::string long4 = std::string(4000, 'a'), more = long4 + "b";
    Recording r;
    r.title = more;
    Element e;
    e.name = e.className = e.automationId = e.framework = e.accessKey = e.shortcut = e.help = more;
    r.elements = {e};
    r.menu = {{more, more, more, more, 1}};
    r.notes = {more};
    const Recording cut = readRecording(writeRecording(r));
    const Element& c = cut.elements[0];
    for (const std::string* s : {&cut.title, &c.name, &c.className, &c.automationId, &c.framework, &c.accessKey, &c.shortcut, &cut.menu[0].path, &cut.menu[0].name, &cut.menu[0].keys, &cut.menu[0].shortcut}) CHECK(*s == long4);
    // A tooltip has its key at the end.
    CHECK(c.help == more && cut.notes[0] == more);
    // Never in the middle of a letter.
    for (auto& [at, letter, left] : {std::tuple{3999, "\xC3\xA4", 3999}, {3998, "\xC3\xA4", 4000}, {3997, "\xF0\x9F\x98\x80", 3997}, {3996, "\xF0\x9F\x98\x80", 4000}}) {
        r.title = std::string(size_t(at), 'a') + letter + "bbbb";
        CHECK(readRecording(writeRecording(r)).title == r.title.substr(0, size_t(left)));
    }
}

TEST("a recording larger than any walk is refused") {
    // The walk reads 5000 elements at most, 60 deep, and a few more come up while it runs.
    auto file = [](int count, int chain) {
        std::string t = R"({"format":1,"elements":[{"type":"Window"})";
        for (int i = 1; i < count; i++) t += ",{\"parent\":" + std::to_string(i % chain ? i - 1 : 0) + ",\"type\":\"Button\"}";
        return t + "]}";
    };
    CHECK(readRecording(file(5600, 1)).elements.size() == 5600);
    CHECK(readRecording(file(300, 120)).elements.size() == 300);
    CHECK(throws([&] { readRecording(file(6001, 1)); }));
    CHECK(throws([&] { readRecording(file(5000, 5000)); }));
}

TEST("the limits of a saved walk") {
    auto fine = [](const std::string& t) { return !throws([&] { readRecording(R"({"format":1,"elements":[{},{"parent":0}],)" + t + "}"); }); };
    CHECK(fine(R"("window":[-1000000,-1000000,1000000,1000000])") && !fine(R"("window":[0,-1000001,1,1])") && !fine(R"("window":[0,0,1000001,1])"));
    CHECK(fine(R"("start":{"ms":1000000})") && !fine(R"("start":{"ms":1000001})") && !fine(R"("start":{"ms":-1000001})"));
    CHECK(fine(R"("start":{"uia":1,"win32":1})") && !fine(R"("start":{"uia":2})") && !fine(R"("start":{"win32":2})"));
    for (std::string way : {"down", "up"}) for (int to : {1, 2})
        CHECK(throws([&] { readRecording(R"({"format":1,"elements":[{},{"parent":0,")" + way + "\":" + std::to_string(to) + "}]}"); }) == (to == 2));
    auto cells = [&](int w, int h, const std::string& busy) { return fine(R"("picture":{"at":[0,0,)" + std::to_string(w) + "," + std::to_string(h) + R"(],"busy":")" + busy + "\"}"); };
    CHECK(cells(3, 2, "0f") && cells(4, 2, "a9") && cells(0, 5, "") && cells(5, 0, "") && cells(4000, 1, std::string(1000, '0')) && cells(1, 4000, std::string(1000, '0')));
    CHECK(!cells(3, 2, "0") && !cells(3, 2, "000") && !cells(-4, -4, "0000") && !cells(-1, 4, "") && !cells(4, -1, "") && !cells(4001, 1, std::string(1001, '0')) && !cells(1, 4001, std::string(1001, '0')));
    for (auto t : {"g", "A", "`", ":", "/"}) CHECK(!cells(2, 2, t));
    auto chain = [&](int n, int deep) {
        std::string t = R"({"format":1,"elements":[{})";
        for (int i = 1; i < n; i++) t += ",{\"parent\":" + std::to_string(i <= deep ? i - 1 : 0) + "}";
        return !throws([&] { readRecording(t + "]}"); });
    };
    CHECK(chain(6000, 1) && !chain(6001, 1) && chain(200, 150) && !chain(200, 151));
}

TEST("a recording survives writing and reading") {
    FakeWindow w("T\xC3\xBCr \"1\"");
    int a = w.stop(Type::Button, "OK\n");
    w[a].tabStop = true;
    w[a].help = "h";
    w[a].framework = "Win32";
    w[a].added = true;
    w[a].command = 7;
    w.stop(Type::Edit, "x");
    w.r.picture = {-8, 4, 3, 3, {1, 0, 0, 1, 1, 0, 0, 0, 1}};
    w.r.menu = {{"File > Open...", "Open...", "Alt+F O", "Ctrl+O", 57601}, {"View > entry 3", "", "", "", 0}};
    w.r.leave = "ctrl+m";
    w.r.notes = {"One \"note\"", "two"};
    w.r.cut = "slow";
    w.r.sameWindow = true;
    w.run();
    CHECK(w.r.picture.busy == std::vector<bool>({1, 0, 0, 1, 1, 0, 0, 0, 1}));
    CHECK(w.r.picture.x == -8 && w.r.cut == "slow" && w.r.sameWindow);
    CHECK(w.r.menu.size() == 2 && w.r.menu[0].id == 57601 && w.r.menu[0].keys == "Alt+F O" && w.r.menu[1].path == "View > entry 3");
    CHECK(w[a].command == 7 && w.r.leave == "ctrl+m" && w.r.notes.size() == 2 && w.r.notes[0] == "One \"note\"");
    // A text of many megabytes that a Tab replaced. The file must stay readable.
    w.r.steps[0].typed = -30000000;
    w.r.steps[0].ms = 2000000;
    w.r.steps[0].menu = w.r.steps[0].away = w.r.steps[0].strange = true;
    w.r.steps[0].drawn = false;
    w.r.steps[1].drawn = true;
    Recording again = readRecording(writeRecording(w.r));
    CHECK(again.steps[0].menu && again.steps[0].away && again.steps[0].strange && again.steps[0].drawn == false && again.steps[0].typed == -1000000 && again.steps[0].ms == 1000000);
    CHECK(!again.steps[1].menu && !again.steps[1].away && !again.steps[1].strange && again.steps[1].drawn == true);
    CHECK(again.elements[size_t(a)].added && again.elements[size_t(a)].tabStop == true && !again.elements[2].added && !again.elements[2].tabStop);
    std::string once = writeRecording(w.r);
    CHECK(writeRecording(readRecording(once)) == once);
    // A walk that failed has little more than these two.
    Recording none;
    none.program = "x.exe";
    none.problem = "no window";
    const Recording back = readRecording(writeRecording(none));
    CHECK(back.program == "x.exe" && back.problem == "no window");
    // What has its usual value is not written, and what is missing gets it.
    none.elements.push_back({});
    CHECK(writeRecording(none) == "{\"format\":1,\"program\":\"x.exe\",\"problem\":\"no window\",\"window\":[0,0,0,0],\"elements\":[\n {\"type\":\"Unknown\",\"rect\":[0,0,0,0]}],\"start\":{},\"steps\":[]}\n");
    const Recording bare = readRecording(R"({"format":1,"elements":[{}],"menu":[{"path":"File"}],"start":{}})");
    CHECK(bare.menu[0].id == 0 && bare.start.ms == 0 && !bare.start.typed && !bare.start.drawn && !bare.elements[0].tabStop);
}

TEST("reports") {
    FakeWindow w("Setup");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int b = w.dead(Type::Button, "50% \x1B[31m, a:b");
    w[b].tabStop = false;
    Report r = w.run();
    r.strict = true;
    std::string t = textReport(w.r, r), g = githubReport(w.r, r);
    CHECK(t.find('\x1B') == std::string::npos && g.find('\x1B') == std::string::npos);
    // The same command with one character less to it, and a letter that only looks like it in bytes.
    w[b].name = "a\xC2\x9B" "31m \xC2\xA9";
    for (const std::string& s : {textReport(w.r, w.run()), githubReport(w.r, w.run())}) CHECK(s.find("\xC2\x9B") == std::string::npos && s.find("\xC2\xA9") != std::string::npos);
    w[b].name = "50% \x1B[31m, a:b";
    CHECK(t.find("1 unreachable, 0 trap, 0 without a name") != std::string::npos);
    CHECK(t.find("WS_TABSTOP") != std::string::npos);
    CHECK(t.find("child windows") == std::string::npos);
    w[b].added = true;
    CHECK(textReport(w.r, r).find("1 element was missing") != std::string::npos);
    CHECK(g.find("::error title=rsNoMouse%3A unreachable::Button \"50%25") == 0 && g.find(" in window \"Setup\": ") != std::string::npos);
    CHECK(parseJson(jsonReport(w.r, r)).find("exit")->number == 1);

    FakeWindow ok;
    ok.stop(Type::Button, "OK");
    std::string clean = textReport(ok.r, ok.run());
    CHECK(clean.find("no fault found") != std::string::npos);
    CHECK(clean.find("passed") == std::string::npos);

    // Without a window there is none to name, and a finding about the window names it once.
    Recording none;
    none.program = "app.exe";
    none.problem = "it did not start";
    CHECK(githubReport(none, judge(none)) == "::warning title=rsNoMouse%3A not checked::Program app.exe: it did not start\n");
    none.title = "Setup";
    CHECK(githubReport(none, judge(none)) == "::warning title=rsNoMouse%3A not checked::Window \"Setup\": it did not start\n");
}

TEST("the words of a report") {
    // What a key does for the control needs nobody's attention on GitHub.
    FakeWindow w("A: b");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w[w.dead(Type::Button, "Bold")].accessKey = "Alt+B";
    int bar = w.stop(Type::ToolBar, "Tools");
    w.dead(Type::Button, "Cut", bar);
    w.dead(Type::Button, "y\xC2\xA0x\xC2\x85");
    Report r = w.run();
    CHECK(r.count(Verdict::OtherKey) == 1 && r.count(Verdict::ArrowKeys) == 1 && r.count(Verdict::Unreachable) == 1);
    std::string g = githubReport(w.r, r);
    CHECK(std::count(g.begin(), g.end(), '\n') == 1 && g.find("Button \"y\xC2\xA0x \" in window \"A: b\": ") != std::string::npos);
    r = w.run();
    accept(w.r, r, {{Verdict::Trap, "Edit \"a\"", "*", "", 1}, {Verdict::NoName, "Edit \"b\"", "*", "", 1}});
    w.r.notes = {"one", "two"};
    Json j = parseJson(jsonReport(w.r, r));
    CHECK(j.find("notes")->items.size() == 2 && j.find("notNeeded")->items.size() == 2 && j.find("notNeeded")->items[1].text == "no name Edit \"b\"");
    CHECK(textReport(w.r, r).find("not needed   trap Edit \"a\": on the list of accepted findings, but it did not come up\nnot needed   no name Edit \"b\"") != std::string::npos);
    CHECK(githubReport(w.r, r).find("::notice title=rsNoMouse%3A accepted finding not needed::trap Edit \"a\" in window \"A: b\" is on the list") != std::string::npos);

    FakeWindow one, two;
    one.swallows.insert(one.stop(Type::Edit, "Notes"));
    CHECK(textReport(one.r, one.run()).find("Tab: 1 stop, stays there. Shift+Tab: 1 stop, stays there.") != std::string::npos);
    two.stop(Type::Button, "OK");
    two.swallows.insert(two.stop(Type::Edit, "Notes"));
    CHECK(textReport(two.r, two.run()).find("Tab: 2 stops, then stuck. ") != std::string::npos);

    // Five of a kind get a line each, six are three and a count.
    for (int n : {5, 6}) {
        FakeWindow many;
        many.stop(Type::Button, "OK");
        many.stop(Type::Button, "Cancel");
        for (int i = 0; i < n; i++) many.add(Type::Button, "B" + std::to_string(i));
        const std::string t = textReport(many.r, many.run());
        CHECK((t.find("Button \"B4\" at ") != std::string::npos) == (n == 5) && (t.find("3 more with the same reason") != std::string::npos) == (n == 6));
    }
}

TEST("accepted findings") {
    FakeWindow w("Setup > new*");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::Button, "Reset");
    int far = w.dead(Type::Button, "Reset");
    w[far].rect = {600, 600, 80, 24};
    Report r = w.run();
    CHECK(r.count(Verdict::Unreachable) == 2);

    std::vector<Accepted> list;
    CHECK(addAccepted(r, list) == 2);
    CHECK(list.size() == 1 && list[0].count == 2 && list[0].where == "Window \"Setup > new**\"");
    list = readAccepted(writeAccepted(list));
    CHECK(list.size() == 1 && list[0].count == 2);
    Report all = r;
    accept(w.r, all, list);
    CHECK(all.exitCode() == 0 && all.count(Verdict::Accepted) == 2 && all.idle.empty());
    CHECK(textReport(w.r, all).find("no fault found") == std::string::npos);
    CHECK(textReport(w.r, all).find("no new fault, 2 accepted") != std::string::npos);
    CHECK(githubReport(w.r, all).empty());
    CHECK(addAccepted(all, list) == 0);

    // One is fine, a second one like it is news.
    list[0].count = 1;
    list[0].reason = "Ctrl+R";
    Report one = r;
    one.strict = true;
    accept(w.r, one, list);
    CHECK(one.exitCode() == 1 && one.count(Verdict::Accepted) == 1 && one.count(Verdict::Unreachable) == 1);
    Json j = parseJson(jsonReport(w.r, one));
    CHECK(j.find("findings")->items[1].find("was")->text == "unreachable" && j.find("findings")->items[1].find("reason")->text == "Ctrl+R");

    // Text that changes, another verdict, another window, an entry nobody needs any more.
    auto tries = [&](Accepted a) { Report c = r; accept(w.r, c, {a}); return std::pair(c.count(Verdict::Accepted), c.idle.size()); };
    CHECK(tries({Verdict::Unreachable, "Button *", "Window \"Set*\"", "", 9}) == std::pair(2, size_t(0)));
    CHECK(tries({Verdict::NoName, "Button \"Reset\"", "Window \"Set*\"", "", 9}) == std::pair(0, size_t(1)));
    CHECK(tries({Verdict::Unreachable, "Button \"Reset\"", "Window \"Options\"", "", 9}) == std::pair(0, size_t(0)));
    CHECK(tries({Verdict::Unreachable, "Button \"Gone\"", "Window \"Setup > new*\" > Group \"A\"", "", 1}) == std::pair(0, size_t(1)));
    // An entry for anything does not take what a closer one is there for.
    w[far].name = "Zoom";
    Report two = w.run();
    accept(w.r, two, {{Verdict::Unreachable, "*", "*", "whatever", 1}, {Verdict::Unreachable, "Button \"Reset\"", "*", "Ctrl+R", 1}});
    CHECK(two.exitCode() == 0 && two.idle.empty() && two.findings[0].what == "Button \"Reset\"" && two.findings[0].reason == "Ctrl+R");
    w[far].name = "Reset";
    // After an unfinished walk a missing fault says nothing.
    w.awayAt = 1;
    Report half = w.run();
    accept(w.r, half, {{Verdict::Unreachable, "Button \"Gone\"", "*", "", 1}});
    CHECK(half.idle.empty() && half.exitCode() == 2);

    for (auto t : {"{}", R"({"format":1})", R"({"format":2,"accepted":[]})", R"({"format":1,"accepted":[{}]})", R"({"format":1,"accepted":[{"verdict":"unsure","what":"a","where":"b"}]})",
                   R"({"format":1,"accepted":[{"verdict":"trap","what":"a"}]})", R"({"format":1,"accepted":[{"verdict":"trap","what":"a","where":"b","times":2}]})",
                   R"({"format":1,"accepted":[{"verdict":"trap","what":"a","where":"b","count":0}]})"}) CHECK(throws([&] { readAccepted(t); }));
    CHECK(readAccepted(R"({"format":1,"accepted":[]})").empty());
    CHECK(readAccepted("\xEF\xBB\xBF{\"format\":1,\"accepted\":[]}").empty());
}

TEST("a star in a name is no wildcard") {
    // The times button of a calculator. Its entry must not cover the next button that somebody forgets.
    auto look = [](const char* name) {
        FakeWindow w("*notes.txt");
        w.stop(Type::Button, "OK");
        w.stop(Type::Button, "Cancel");
        w.dead(Type::Button, name);
        Report rep = w.run();
        rep.strict = true;
        return std::pair(rep, w.r);
    };
    std::vector<Accepted> list;
    CHECK(addAccepted(look("*").first, list) == 1);
    list = readAccepted(writeAccepted(list));
    CHECK(list.size() == 1 && list[0].what == "Button \"**\"" && list[0].where == "Window \"**notes.txt\"");
    auto [same, r] = look("*");
    CHECK(addAccepted(same, list) == 1 && list.size() == 1 && list[0].count == 2);
    accept(r, same, list);
    CHECK(same.exitCode() == 0);
    auto [other, s] = look("Reset");
    accept(s, other, list);
    CHECK(other.exitCode() == 1 && other.idle.size() == 1);
    // Two stars and a wildcard, and a star says more than a wildcard.
    auto fits = [&](const char* what, const char* name) { auto [rep, rec] = look(name); accept(rec, rep, {{Verdict::Unreachable, what, "*", "", 1}}); return rep.exitCode() == 0; };
    CHECK(fits("Button \"****\"", "**") && !fits("Button \"****\"", "*") && !fits("Button \"****\"", "***"));
    CHECK(fits("Button \"***\"", "* 2") && !fits("Button \"***\"", "2 *") && fits("Button \"* ** *\"", "2 * 2") && !fits("Button \"* ** *\"", "2 x 2"));
    CHECK(fits("Button*", "x") && fits("*", "x") && fits("Button \"x\"*", "x") && !fits("Button \"x\"**", "x"));
    auto [near, t] = look("*");
    accept(t, near, {{Verdict::Unreachable, "Button \"*\"", "*", "wide", 1}, {Verdict::Unreachable, "Button \"**\"", "*", "close", 1}});
    CHECK(near.findings.size() == 1 && near.findings[0].reason == "close");
}

TEST("which entry of a list is which") {
    FakeWindow w("Setup");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int left = w.add(Type::Group, "Left"), right = w.add(Type::Group, "Right");
    w.dead(Type::Button, "Reset", left);
    w[w.dead(Type::Button, "Reset", right)].rect = {600, 600, 80, 24};
    w.dead(Type::Button, "Zoom", left);
    Report r = w.run();
    std::vector<Accepted> list;
    CHECK(addAccepted(r, list) == 3 && list.size() == 3);
    for (const Accepted& a : list) CHECK(a.count == 1 && a.reason.empty());
    accept(w.r, r, readAccepted(writeAccepted(list)));
    CHECK(r.exitCode() == 0 && r.count(Verdict::Accepted) == 3);
    // Of two entries that say the same, the first one in the file counts.
    r = w.run();
    accept(w.r, r, {{Verdict::Unreachable, "Button \"Zoom\"", "*", "one", 1}, {Verdict::Unreachable, "Button \"Zoom\"", "*", "two", 1}});
    CHECK(r.findings.back().reason == "one" && r.idle.size() == 1);

    auto entry = [](const std::string& more) { return R"({"format":1,"accepted":[{"verdict":"trap","what":"a","where":"b"},{"verdict":"trap","what":"a","where":"b",)" + more + "}]}"; };
    CHECK(readAccepted(entry(R"("count":1)"))[1].count == 1 && readAccepted(entry(R"("count":10000)"))[1].count == 10000);
    for (auto t : {R"("count":10001)", R"("count":"2")", R"("reason":5)", R"("reason":null)", R"("verdict":"no")"}) {
        std::string said;
        try { readAccepted(entry(t)); } catch (const std::runtime_error& e) { said = e.what(); }
        CHECK(said.find("entry 2: ") != std::string::npos);
    }
}

TEST("a list of accepted findings holds in the next run") {
    // WinForms gives a control without a name its window handle as an id.
    Element tab;
    tab.type = Type::Tab;
    tab.className = "Tabs";
    tab.automationId = "-1171126280";
    CHECK(describe(tab) == "Tab without a name, class Tabs");
    tab.automationId = "1007";
    CHECK(describe(tab) == "Tab without a name, id 1007");
    auto look = [](const char* handle) {
        FakeWindow w;
        w.stop(Type::Button, "OK");
        int b = w.stop(Type::Button, "");
        w[b].framework = "WinForm";
        w[b].className = "WindowsForms10.BUTTON";
        w[b].automationId = handle;
        return std::pair(w.run(), w.r);
    };
    std::vector<Accepted> list;
    addAccepted(look("394712").first, list);
    auto [next, r] = look("1180034");
    accept(r, next, list);
    CHECK(next.exitCode() == 0 && next.count(Verdict::Accepted) == 1);
}

TEST("which words an entry fits") {
    auto fits = [](const std::string& pattern, const std::string& text) {
        Report rep;
        Finding f{};
        f.verdict = Verdict::Trap;
        f.what = text;
        f.where = "Window";
        rep.findings.push_back(f);
        accept({}, rep, readAccepted(R"({"format":1,"accepted":[{"verdict":"trap","what":)" + quoteJson(pattern) + R"(,"where":"*"}]})"));
        return rep.findings[0].verdict == Verdict::Accepted;
    };
    CHECK(fits("*abc", "ababc") && fits("a*b*c", "axbxbc") && fits("*ab*ba", "abba") && fits("***", "*x") && fits("*", "x"));
    // A second try starts with the first letter behind the star, and never before the star itself.
    CHECK(!fits("*abc", "abxc") && !fits("*ab*ba", "aba") && !fits("a*", "ba") && !fits("**", "x"));

    // The entry with more letters goes first, also when the other one is longer only by its star.
    Report two;
    for (auto what : {"ab", "cb"}) { Finding f{}; f.verdict = Verdict::NoName; f.what = what; f.where = "Window"; two.findings.push_back(f); }
    accept({}, two, readAccepted(R"({"format":1,"accepted":[{"verdict":"no name","what":"*b","where":"*"},{"verdict":"no name","what":"ab","where":"*"}]})"));
    CHECK(two.count(Verdict::Accepted) == 2);
}

TEST("the picture") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int a = w.dead(Type::Button, "Reset"), out = w.dead(Type::Button, "Corner"), doubt = w.add(Type::Button, "Doubt");
    w[a].rect = {100, 100, 80, 24};
    w[out].rect = {970, 780, 80, 60};
    w[doubt].rect = {300, 100, 80, 24};
    Report r = w.run();
    Image plain = drawFindings(w.r, r);
    CHECK(plain.w == 1000 && plain.h == 800);
    CHECK(r.findings.size() == 3 && r.findings[0].mark == 1 && r.findings[1].mark == 2 && r.findings[2].mark == 3);
    auto at = [](const Image& i, int x, int y) { return i.pixels[size_t(y - i.y) * size_t(i.w) + size_t(x - i.x)]; };
    CHECK(at(plain, 98, 110) == 0xC8102E && at(plain, 140, 112) == 0xFFFFFF);
    CHECK(at(plain, 999, 790) == 0xC8102E);
    CHECK(at(plain, 302, 98) == 0xB35900);
    CHECK(textReport(w.r, r).find("size 80x24, number 1 in the picture") != std::string::npos);
    CHECK(jsonReport(w.r, r).find("\"mark\":3") != std::string::npos);

    // With a real picture the place on the screen counts, and what lies outside gets no number.
    w.r.shot = {50, 60, 200, 100, std::vector<std::uint32_t>(200 * 100, 0x102030)};
    for (auto& f : r.findings) f.mark = 0;
    Image real = drawFindings(w.r, r);
    CHECK(real.w == 200 && at(real, 98, 110) == 0xC8102E && at(real, 140, 112) == 0x102030);
    CHECK(r.findings[0].mark == 1 && r.findings[1].mark == 0 && r.findings[2].mark == 0);

    // Controls that share a line share its number.
    FakeWindow twins;
    twins.stop(Type::Button, "OK");
    int one = twins.stop(Type::Button, ""), two = twins.stop(Type::Button, "");
    twins[one].help = twins[two].help = "Search";
    Report shared = twins.run();
    Image both = drawFindings(twins.r, shared);
    CHECK(shared.findings.size() == 1 && shared.findings[0].mark == 1);
    CHECK(at(both, twins[one].rect.x - 3, twins[one].rect.y) == 0xB35900 && at(both, twins[two].rect.x - 3, twins[two].rect.y) == 0xB35900);
    CHECK(jsonReport(twins.r, shared).find("\"also\":[\"Button without a name\"]") != std::string::npos);

    // The buttons of a toolbar are listed, but the frame around the toolbar is enough.
    FakeWindow tools;
    tools.stop(Type::Button, "OK");
    tools.stop(Type::Button, "Cancel");
    int bar = tools.dead(Type::ToolBar, "Extra"), bold = tools.dead(Type::Button, "Bold", bar);
    tools[bar].rect = {400, 300, 200, 40};
    tools[bold].rect = {440, 310, 24, 20};
    Report closed = tools.run();
    Image framed = drawFindings(tools.r, closed);
    CHECK(jsonReport(tools.r, closed).find("\"also\":[\"Button \\\"Bold\\\"\"]") != std::string::npos);
    CHECK(at(framed, 398, 298) == 0xB35900 && at(framed, 438, 308) == 0xFFFFFF);

    w.r.shot = {};
    w.r.window = {0, 0, 1000000, 1000000};
    CHECK(drawFindings(w.r, r).pixels.empty());
    w.r.window = {};
    CHECK(drawFindings(w.r, r).pixels.empty());

    // Borders and dividers are straight lines, letters are not.
    Image page{8, 16, 24, 16, std::vector<std::uint32_t>(24 * 16, 0xFFFFFF)};
    auto dot = [&](int x, int y) { page.pixels[size_t(y) * 24 + size_t(x)] = 0; };
    for (int x = 0; x < 24; x++) dot(x, 3);
    for (int y = 0; y < 16; y++) dot(20, y);
    for (int k = 0; k < 6; k++) dot(9 + k, 9 + k);
    Picture seen = busyCells(page);
    CHECK(seen.x == 8 && seen.cols == 3 && seen.rows == 2);
    CHECK(seen.busy == std::vector<bool>({0, 0, 1, 0, 1, 0}));

    // Another decoder has read these bytes: four rows of three pixels, the last row in another colour.
    Image small{0, 0, 3, 4, std::vector<std::uint32_t>(12, 0xF0F0F0)};
    for (size_t i = 9; i < 12; i++) small.pixels[i] = 0x0A141E;
    std::string hex;
    for (char c : writePng(small)) { char b[3]; std::snprintf(b, sizeof b, "%02x", static_cast<unsigned char>(c)); hex += b; }
    CHECK(hex == "89504e470d0a1a0a0000000d4948445200000003000000040802000000c44f12500000001549444154780163f800034c0c3080c49252d18320002e1709bb26de57d30000000049454e44ae426082");
}

// Reads a PNG the way anybody else would, as far as ours go: one block with the fixed codes, no filter or the one above.
static std::vector<std::uint32_t> decoded(const std::string& png, int w, int h) {
    auto byte = [&](size_t i) { return unsigned(static_cast<unsigned char>(png.at(i))); };
    const size_t from = png.find("IDAT") + 6;
    size_t bit = 0;
    auto take = [&](int n) { unsigned v = 0; for (int i = 0; i < n; i++, bit++) v |= (byte(from + bit / 8) >> (bit % 8) & 1) << i; return v; };
    auto code = [&](int n) { unsigned v = 0; for (int i = 0; i < n; i++) v = v << 1 | take(1); return v; };
    if (take(3) != 3) throw std::runtime_error("not one block with the fixed codes");
    std::string raw;
    for (;;) {
        unsigned v = code(7), s;
        if (v < 24) s = 256 + v;
        else if (v = v << 1 | take(1); v < 192) s = v - 48;
        else if (v < 200) s = v - 192 + 280;
        else s = (v << 1 | take(1)) - 400 + 144;
        if (s == 256) break;
        if (s < 256) { raw += char(s); continue; }
        auto more = [&](unsigned c, unsigned group) { const int extra = c < 2 * group ? 0 : int(c / group) - 1; return ((c - unsigned(extra) * group) << extra) + take(extra); };
        const size_t length = s == 285 ? 258 : more(s - 257, 4) + 3, back = more(code(5), 2) + 1;
        if (s > 285 || (s == 284 && length == 258)) throw std::runtime_error("no such length");
        if (back > 32768 || back > raw.size()) throw std::runtime_error("points too far back");
        for (size_t i = 0; i < length; i++) raw += raw[raw.size() - back];
    }
    const size_t row = size_t(w) * 3 + 1;
    if (raw.size() != row * size_t(h)) throw std::runtime_error("wrong size");
    // The check sum starts at the next whole byte.
    std::uint64_t low = 1, high = 0;
    for (char c : raw) { low += static_cast<unsigned char>(c); high = (high + low) % 65521; }
    const size_t sum = from + (bit + 7) / 8;
    if ((byte(sum) << 24 | byte(sum + 1) << 16 | byte(sum + 2) << 8 | byte(sum + 3)) != (unsigned(high) << 16 | unsigned(low % 65521))) throw std::runtime_error("wrong check sum");
    std::vector<std::uint32_t> out;
    for (size_t y = 0; y < size_t(h); y++) for (size_t x = 0; x < size_t(w); x++) {
        std::uint32_t c = 0;
        for (size_t k = 1; k <= 3; k++) c = c << 8 | static_cast<unsigned char>(raw[y * row + x * 3 + k]);
        if (raw[y * row] == 2) { const std::uint32_t a = out[out.size() - size_t(w)]; c = (((c & 0xFF00FF) + (a & 0xFF00FF)) & 0xFF00FF) | (((c & 0xFF00) + (a & 0xFF00)) & 0xFF00); }
        out.push_back(c);
    }
    return out;
}

TEST("another program can read the picture") {
    std::mt19937 rnd(11);
    for (int i = 0; i < 60; i++) {
        Image p{0, 0, 1 + int(rnd() % 160), 1 + int(rnd() % 120), {}};
        const unsigned colours = i % 3 == 0 ? 0xFFFFFF : 1 + rnd() % 4, run = 1 + rnd() % 400;
        std::uint32_t c = 0;
        for (int k = 0; k < p.w * p.h; k++) { if (rnd() % run == 0) c = rnd() % colours * 0x3F1F7; p.pixels.push_back(c & 0xFFFFFF); }
        CHECK(decoded(writePng(p), p.w, p.h) == p.pixels);
    }
    // The same noise again, as far back as the format can point, and one byte further.
    for (int row : {10922, 10923}) {
        Image p{0, 0, row, 3, {}};
        for (int k = 0; k < row; k++) p.pixels.push_back(rnd() & 0xFFFFFF);
        for (int k = 0; k < row * 2; k++) p.pixels.push_back((p.pixels[size_t(k)] * 2 & 0xFEFEFE));
        CHECK(decoded(writePng(p), p.w, p.h) == p.pixels);
    }
    // In a single row nothing is subtracted, so the distance can be chosen to the byte: 32768 is the last one allowed.
    for (int back : {32767, 32768, 32769}) {
        std::string bytes;
        for (int k = 0; k < 60000; k++) bytes += k < back ? char(rnd() & 255) : bytes[size_t(k - back)];
        Image p{0, 0, 20000, 1, {}};
        for (size_t k = 0; k < bytes.size(); k += 3) p.pixels.push_back(std::uint32_t(static_cast<unsigned char>(bytes[k])) << 16 | std::uint32_t(static_cast<unsigned char>(bytes[k + 1])) << 8 | static_cast<unsigned char>(bytes[k + 2]));
        CHECK(decoded(writePng(p), p.w, p.h) == p.pixels);
    }
    // Black up to the last pixel, so the only repeat has every length from 1 to past 258, the longest one there is.
    for (int width = 1; width < 100; width++) for (std::uint32_t end : {0x000001, 0x000100, 0x010000}) {
        Image p{0, 0, width, 1, std::vector<std::uint32_t>(size_t(width), 0)};
        p.pixels.back() = end;
        CHECK(decoded(writePng(p), p.w, p.h) == p.pixels);
    }
    // An empty window of 2.4 million bytes.
    CHECK(writePng({0, 0, 1000, 800, std::vector<std::uint32_t>(800000, 0xF0F0F0)}).size() < 30000);
}

// What drawFindings should make of one control, worked out for every pixel by itself.
struct Marked { Rect control; Verdict verdict; Rect label; std::string number; };
static void paint(Image& im, const std::vector<Marked>& all) {
    static const char* const digits[7] = {
        ".###. ..#.. .###. ##### ...#. ##### ..##. ##### .###. .###.",
        "#...# .##.. #...# ...#. ..##. #.... .#... ....# #...# #...#",
        "#..## ..#.. ....# ..#.. .#.#. ####. #.... ...#. #...# #...#",
        "#.#.# ..#.. ...#. ...#. #..#. ....# ####. ..#.. .###. .####",
        "##..# ..#.. ..#.. ....# ##### ....# #...# .#... #...# ....#",
        "#...# ..#.. .#... #...# ...#. #...# #...# .#... #...# ...#.",
        ".###. .###. ##### .###. ...#. .###. .###. .#... .###. .##.."};
    auto colour = [](Verdict v) { return v == Verdict::Accepted ? 0x5F6670u : v == Verdict::Unsure ? 0xB35900u : 0xC8102Eu; };
    for (int row = 0; row < im.h; row++) for (int col = 0; col < im.w; col++) {
        const int x = im.x + col, y = im.y + row;
        std::uint32_t& out = im.pixels[size_t(row) * size_t(im.w) + size_t(col)];
        for (const Marked& m : all) {
            const int left = std::max(m.control.x - 3, im.x), top = std::max(m.control.y - 3, im.y), right = std::min(m.control.right() + 3, im.x + im.w) - 1, bottom = std::min(m.control.bottom() + 3, im.y + im.h) - 1;
            const int line = m.verdict == Verdict::Unsure || m.verdict == Verdict::Accepted ? 2 : 3, gap = m.verdict == Verdict::Accepted ? 2 : m.verdict == Verdict::Unsure ? 6 : 0;
            const int updown = std::min(y - top, bottom - y), deep = std::min({x - left, right - x, updown});
            if (deep < 0 || deep > line) continue;
            const bool on = deep < line && (!gap || (updown < line ? x - left : y - top) / gap % 2 == 0);
            out = on ? colour(m.verdict) : 0xFFFFFF; // one white pixel inside the line
        }
        for (const Marked& m : all) {
            const int dx = x - m.label.x, dy = y - m.label.y;
            if (dx < 0 || dy < 0 || dx >= m.label.w || dy >= m.label.h) continue;
            out = colour(m.verdict);
            const int at = (dx - 4) / 12, inside = (dx - 4) % 12 / 2; // two pixels for each dot, one dot between digits
            if (dx >= 4 && dy >= 3 && dy < 17 && at < int(m.number.size()) && inside < 5 && digits[(dy - 3) / 2][(m.number[size_t(at)] - '0') * 6 + inside] == '#') out = 0xFFFFFF;
        }
    }
}
static Finding finding(Verdict v, int element) { Finding f{}; f.verdict = v; f.element = element; return f; }

TEST("the picture to the pixel") {
    const Image dark{50, 60, 320, 260, std::vector<std::uint32_t>(320 * 260, 0x102030)};
    // Twelve controls, so that every digit comes up. The last column and the last row are cut off by the window.
    Recording r;
    r.window = {50, 60, 320, 260};
    r.shot = dark;
    r.elements.push_back({}); // the window, and no reason to put a number elsewhere
    r.elements[0].rect = r.window;
    Report rep;
    std::vector<Marked> all;
    for (int i = 0; i < 12; i++) {
        Element e;
        e.parent = 0;
        e.type = Type::Button;
        e.rect = {70 + i % 4 * 90, 100 + i / 4 * 100, 50, 25 + i};
        const Verdict v = i < 5 ? Verdict::Unreachable : i < 9 ? Verdict::Unsure : Verdict::Accepted;
        r.elements.push_back(e);
        rep.findings.push_back(finding(v, i + 1));
        const std::string number = std::to_string(i + 1);
        all.push_back({e.rect, v, {e.rect.x - 3, e.rect.y - 23, int(number.size()) * 12 + 6, 20}, number});
    }
    Image want = dark;
    paint(want, all);
    CHECK(drawFindings(r, rep).pixels == want.pixels);

    // One control with a text in the way, then with two, and so on. The number goes round it.
    r.elements.resize(1);
    const Rect control{200, 180, 60, 30};
    const Rect places[] = {{197, 157, 18, 20}, {245, 157, 18, 20}, {197, 213, 18, 20}, {245, 213, 18, 20}, {263, 177, 18, 20}, {179, 177, 18, 20}};
    for (size_t blocked = 0; blocked <= std::size(places); blocked++) {
        Element e;
        e.parent = 0;
        e.type = Type::Button;
        e.rect = control;
        r.elements.push_back(e);
        Report one;
        one.findings.push_back(finding(Verdict::Unreachable, int(r.elements.size()) - 1));
        want = dark;
        // With a text in all six places the first one has to do.
        paint(want, {{control, Verdict::Unreachable, places[blocked % std::size(places)], "1"}});
        CHECK(drawFindings(r, one).pixels == want.pixels);
        if (blocked == std::size(places)) break;
        r.elements.back().type = Type::Text;
        r.elements.back().rect = {places[blocked].x + 9, places[blocked].y + 9, 2, 2};
    }

    // A window too small for any number, and the finding is about the window itself.
    r.elements.resize(1);
    r.shot = {50, 60, 16, 16, std::vector<std::uint32_t>(256, 0x102030)};
    r.elements[0].rect = {50, 60, 16, 16};
    Report whole;
    whole.findings.push_back(finding(Verdict::Unsure, 0));
    want = r.shot;
    paint(want, {{r.elements[0].rect, Verdict::Unsure, {50, 60, 18, 20}, "1"}});
    CHECK(drawFindings(r, whole).pixels == want.pixels && whole.findings[0].mark == 1);
}

TEST("a saved walk is drawn as boxes") {
    Recording r;
    r.window = {50, 60, 100, 80};
    r.picture = {58, 68, 3, 2, {true, false, true, true, true, false}};
    for (Rect box : {Rect{50, 60, 100, 80}, Rect{100, 100, 20, 10}, Rect{110, 105, 30, 20}, Rect{60, 110, 30, 20}}) { r.elements.push_back({}); r.elements.back().rect = box; }
    r.elements[3].offscreen = true;
    Report none;
    const Image im = drawFindings(r, none);
    CHECK(im.x == 50 && im.y == 60 && im.w == 100 && im.h == 80);
    for (int y = 60; y < 140; y++) for (int x = 50; x < 150; x++) {
        auto edge = [&](const Rect& b) { return x >= b.x && x < b.right() && y >= b.y && y < b.bottom() && (x == b.x || x == b.right() - 1 || y == b.y || y == b.bottom() - 1); };
        const int col = x < 58 ? -1 : (x - 58) / 8, row = y < 68 ? -1 : (y - 68) / 8;
        const bool busy = col >= 0 && row >= 0 && col < 3 && row < 2 && r.picture.busy[size_t(row * 3 + col)];
        const std::uint32_t want = edge(r.elements[1].rect) || edge(r.elements[2].rect) ? 0xA0A8B4 : busy ? 0xE4E8EE : 0xFFFFFF;
        if (im.pixels[size_t(y - 60) * 100 + size_t(x - 50)] != want) { CHECK(!"the pixel as expected"); return; }
    }
}

TEST("where the numbers go") {
    auto at = [](const Image& i, int x, int y) { return i.pixels[size_t(y - i.y) * size_t(i.w) + size_t(x - i.x)]; };
    const std::uint32_t red = 0xC8102E;
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int a = w.dead(Type::Button, "Reset"), text = w.add(Type::Text, "Options:");
    w[a].rect = {300, 300, 80, 24};
    // Above the frame on the left. With a text there, on the right. A container is no obstacle, and neither is something hidden.
    auto number = [&](Rect r) { w[text].rect = r; Report rep = w.run(); return drawFindings(w.r, rep); };
    Image free = number({700, 700, 5, 5});
    CHECK(at(free, 298, 278) == red && at(free, 314, 278) == red && at(free, 315, 278) == 0xFFFFFF && at(free, 365, 278) == 0xFFFFFF && at(free, 298, 276) == 0xFFFFFF);
    Image right = number({290, 270, 40, 20});
    CHECK(at(right, 298, 278) != red && at(right, 366, 278) == red && at(right, 382, 278) == red);
    Image under = number({290, 270, 200, 20});
    CHECK(at(under, 298, 278) != red && at(under, 366, 278) != red && at(under, 298, 328) == red);
    for (Type t : {Type::Pane, Type::Group, Type::Window, Type::Custom, Type::Document, Type::Tab}) { w[text].type = t; CHECK(at(number({290, 270, 200, 20}), 298, 278) == red); }
    w[text].type = Type::Text;
    w[text].offscreen = true;
    Image hidden = number({290, 270, 200, 20});
    CHECK(at(hidden, 298, 278) == red && at(hidden, 290, 270) == 0xFFFFFF && at(right, 290, 270) == 0xA0A8B4);
    w[text].offscreen = false;
    // Two faults in one place: the second number does not cover the first.
    int b = w.dead(Type::Button, "Zoom");
    w[b].rect = w[a].rect;
    CHECK(at(number({700, 700, 5, 5}), 298, 278) == red && at(number({700, 700, 5, 5}), 366, 278) == red);
    // A fault as large as the window has its number inside.
    w[b].rect = {700, 100, 10, 10};
    w[a].rect = {0, 0, 1000, 800};
    CHECK(at(number({700, 700, 5, 5}), 10, 10) == red);

    // What has another key needs no number, and what has no size has no place for one.
    w[a].rect = {300, 300, 80, 24};
    w[a].accessKey = "Alt+R";
    Report other = w.run();
    CHECK(other.count(Verdict::OtherKey) == 1 && at(drawFindings(w.r, other), 299, 312) != red);
    for (const Finding& f : other.findings) CHECK((f.mark != 0) == (f.verdict == Verdict::Unreachable));
    w[a].accessKey = "";
    w[b].name = "";
    w.order.push_back(b);
    for (auto [width, height] : {std::pair(0, 10), std::pair(10, 0), std::pair(1, 10), std::pair(10, 1), std::pair(10, 10)}) {
        w[b].rect = {700, 100, width, height};
        Report flat = w.run();
        drawFindings(w.r, flat);
        CHECK(flat.count(Verdict::NoName) == 1);
        for (const Finding& f : flat.findings) if (f.verdict == Verdict::NoName) CHECK((f.mark != 0) == (width && height));
    }
    w.order.pop_back();
    w[b].name = "Zoom";

    // Dashes for a doubt, dots for what is accepted, a full line for a fault.
    w[a].rect = {300, 300, 80, 24};
    w[a].focusable = true;
    Image doubt = number({700, 700, 5, 5});
    for (int x = 297; x < 383; x++) CHECK((at(doubt, x, 325) == 0xB35900) == ((x - 297) / 6 % 2 == 0));
    CHECK(at(doubt, 299, 312) == 0xFFFFFF && at(doubt, 298, 304) == at(doubt, 297, 304));
    w[a].focusable = false;
    Report rep = w.run();
    accept(w.r, rep, {{Verdict::Unreachable, "Button \"Reset\"", "*", "", 1}});
    Image known = drawFindings(w.r, rep);
    for (int x = 297; x < 383; x++) CHECK((at(known, x, 325) == 0x5F6670) == ((x - 297) / 2 % 2 == 0));
    CHECK(at(free, 299, 312) == red && at(free, 300, 312) == 0xFFFFFF && at(free, 383, 312) == 0xFFFFFF && at(free, 340, 326) == red);

    // Windows without a size, or with one that no screen has.
    const struct { int width, height; bool drawn; } sizes[] = {{0, 5, false}, {5, 0, false}, {-5, -5, false}, {-5, 5, false}, {5, -5, false}, {20001, 1, false}, {1, 20001, false}, {20000, 1, true}, {1, 20000, true}, {10000, 6001, false}};
    for (const auto& size : sizes) {
        Recording bare;
        bare.window = {0, 0, size.width, size.height};
        Report none;
        const Image im = drawFindings(bare, none);
        CHECK(im.pixels.empty() == !size.drawn && (im.w > 0) == size.drawn && (im.h > 0) == size.drawn);
    }
    // Colours that hardly differ are nothing drawn.
    for (int step : {24, 25}) for (int shift : {0, 8, 16}) for (std::uint32_t base : {0x808080, 0x818181}) {
        Image page{0, 0, 8, 8, std::vector<std::uint32_t>(64, base)};
        page.pixels[27] += std::uint32_t(step) << shift;
        CHECK(busyCells(page).busy == std::vector<bool>({step == 25}));
    }
    // Two steps of 20 are one of 40, counted from the edge of the cell.
    Image slope{0, 0, 8, 8, {}};
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) slope.pixels.push_back(0x808080 + std::uint32_t(std::min({x, y, 2})) * 20);
    CHECK(busyCells(slope).busy == std::vector<bool>({true}));
}

TEST("the taskbar in front of a window") {
    Image page{0, 0, 80, 80, std::vector<std::uint32_t>(6400, 0xF0F0F0)};
    for (size_t i = 0; i < page.pixels.size(); i += 3) page.pixels[i] = 0;
    cover(page.pixels, page.w, page.h, {-40, 40, 1000, 60});         // wider and lower than the window
    Picture seen = busyCells(page);
    CHECK(seen.cols == 10 && seen.rows == 10);
    for (size_t i = 0; i < seen.busy.size(); i++) CHECK(seen.busy[i] == (i < 50));
    cover(page.pixels, page.w, page.h, {0, 200, 80, 40});            // not over it at all
    CHECK(busyCells(page).busy == seen.busy);
}

TEST("fifty doubts of one kind") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    for (int i = 0; i < 50; i++) w.add(Type::Button, "B" + std::to_string(i));
    Report r = w.run();
    std::string t = textReport(w.r, r);
    CHECK(r.count(Verdict::Unsure) == 50);
    CHECK(t.find("47 more with the same reason") != std::string::npos && t.find("with the same reason") == t.rfind("with the same reason") && t.find("47 more") > t.find("B2\""));
    CHECK(t.find("B2\"") != std::string::npos && t.find("B3\"") == std::string::npos);
    CHECK(parseJson(jsonReport(w.r, r)).find("findings")->items.size() == 50);
}

TEST("a finding about the window itself") {
    Recording r;
    r.title = "Setup";
    r.elements.push_back({});
    r.elements[0].rect = {5, 6, 70, 80};
    Report rep;
    for (Verdict v : {Verdict::NoName, Verdict::Unsure}) { Finding f = finding(v, 0); f.what = "Window \"Setup\""; f.why = "so"; rep.findings.push_back(f); }
    const std::string text = textReport(r, rep), json = jsonReport(r, rep), github = githubReport(r, rep);
    CHECK(text.find("no name      Window \"Setup\"\n    at 5,6 size 70x80\n    so\n") != std::string::npos && text.find("unsure       Window \"Setup\" at 5,6: so\n") != std::string::npos);
    CHECK(json.find("\"count\":1,\"rect\":[5,6,70,80]}") != std::string::npos && github.find("in window") == std::string::npos);
    // Without a control there is no place.
    rep.findings = {finding(Verdict::NoName, -1), finding(Verdict::NotChecked, -1)};
    CHECK(textReport(r, rep).find(" at ") == std::string::npos && jsonReport(r, rep).find("rect") == std::string::npos);
    // How far each direction got.
    rep.walk.forward.end = End::Running;
    CHECK(textReport(r, rep).find("Tab: not sent. Shift+Tab: not sent.") != std::string::npos);
    rep.walk.forward.stops = {1, 2};
    CHECK(textReport(r, rep).find("Tab: 2 stops, not finished.") != std::string::npos);
    // What a terminal must not get, and the signs right next to it.
    r.title = "a\x1F\x7F~!\xC2\x80\xC2\x9F\xC2\xA0\xC2";
    CHECK(textReport(r, rep).starts_with("window \"a  ~!  \xC2\xA0\xC2\"\n"));
}

TEST("random windows") {
    std::mt19937 rnd(7);
    auto pick = [&](int n) { return int(rnd() % unsigned(n)); };
    for (int round = 0; round < 3000; round++) {
        FakeWindow w;
        std::vector<int> all;
        int n = 2 + pick(14);
        for (int i = 0; i < n; i++) {
            Type t = Type(pick(int(Type::Unknown)));
            int e = w.add(t, pick(5) ? "Name " + std::to_string(pick(8)) : "", pick(3) ? 0 : pick(int(w.r.elements.size())));
            w[e].focusable = pick(2);
            if (pick(3) == 0) w[e].tabStop = bool(pick(2));
            if (pick(2)) w.order.push_back(e);
            all.push_back(e);
        }
        std::shuffle(w.order.begin(), w.order.end(), rnd);
        if (pick(2)) w.now = pick(int(w.r.elements.size()));
        if (!w.order.empty() && pick(4) == 0) w.swallows.insert(w.order[size_t(pick(int(w.order.size())))]);
        if (!w.order.empty() && pick(4) == 0) w.leaves[w.order[size_t(pick(int(w.order.size())))]] = Key::CtrlTab;
        if (pick(8) == 0) w.menuAt = pick(20);
        if (pick(8) == 0) w.awayAt = pick(20);
        if (pick(8) == 0) w.strangeAt = pick(20);
        Report r = w.run();
        CHECK(int(w.r.steps.size()) <= 2 * n + 30);
        for (auto& f : r.findings) {
            if (f.verdict != Verdict::Unreachable) continue;
            CHECK(!r.walk.reached[size_t(f.element)]);
            CHECK(r.complete);
            CHECK(!w[f.element].focusable || (w[f.element].tabStop && !*w[f.element].tabStop));
        }
        if (r.exitCode() == 0) CHECK(r.complete && r.count(Verdict::NotChecked) == 0);
        if (w.swallows.empty() && w.menuAt < 0 && w.awayAt < 0 && !w.order.empty()) for (int e : w.order) CHECK(r.walk.reached[size_t(e)]);
    }
}

TEST("damaged recordings do not crash") {
    FakeWindow w;
    int bar = w.add(Type::ToolBar, "Bar");
    w.stop(Type::Button, "OK", bar);
    w.stop(Type::Edit, "");
    w.dead(Type::Button, "Save (Ctrl+S)");
    w.run();
    std::string good = writeRecording(w.r);
    std::mt19937 rnd(3);
    for (int i = 0; i < 20000; i++) {
        std::string bad = good;
        for (int k = 0; k < 1 + int(rnd() % 3); k++) bad[rnd() % bad.size()] = "{}[]\",:0129-tfn\\ "[rnd() % 17];
        try {
            Recording r = readRecording(bad);
            Report rep = judge(r);
            if (i % 100 == 0 && r.window.w < 2000 && r.window.h < 2000) drawFindings(r, rep);
            textReport(r, rep);
        } catch (const std::runtime_error&) {}
    }
}

// From here on: what no test noticed when one sign outside src/judge.cpp was changed at a time.

TEST("spaces, capitals and signs around a key") {
    for (auto t : {"Save ( Ctrl+S )", "Save (  Ctrl+S  )"}) CHECK(shortcutIn(t) == "Ctrl+S");
    CHECK(shortcutIn("(Ctrl+S)") == "Ctrl+S" && shortcutIn(" (F5)") == "F5" && shortcutIn("Reload\tCtrl+F5") == "Ctrl+F5" && shortcutIn("Help(Shift+F1)") == "Shift+F1");
    for (auto t : {"Sum (a+b)", "Go (F1/)", "Go (F1:)", "Go ( )"}) CHECK(shortcutIn(t).empty());
    std::string no;
    auto k = openingKeys("CTRL+Z Alt+A", no);
    CHECK(k && (*k)[0].keys == std::vector<std::string>({"ctrl", "z"}) && (*k)[1].keys == std::vector<std::string>({"alt", "a"}));
    for (auto t : {"{", ":", "ctrl+{", "ctrl+:"}) CHECK(!openingKeys(t, no));
}

TEST("the walk after the keys of the user") {
    Recording r;
    r.leave = "ctrl+m";
    r.elements.resize(3);
    r.elements[1].parent = r.elements[2].parent = 0;
    auto press = [&](Key k, int uia, std::optional<int> typed = std::nullopt) { Step s; s.key = k; s.uia = uia; s.typed = typed; r.steps.push_back(s); };
    press(Key::Tab, 1);
    press(Key::Tab, 1, 1);
    press(Key::Tab, 1, 0);
    press(Key::CtrlTab, 1);
    press(Key::Leave, 1);
    CHECK(follow(r).next == Key::Tab && follow(r).typed == 1 && follow(r).silent == 1);
    const std::vector<Step> before = r.steps;
    // One Tab shows whether they helped.
    press(Key::Tab, 1);
    CHECK(follow(r).next == Key::ShiftTab && follow(r).forward.end == End::Stuck);
    r.steps = before;
    press(Key::Tab, 2);
    Walk w = follow(r);
    CHECK(w.typed == 0 && w.silent == 0 && w.leftWith.size() == 1 && w.leftWith[0] == std::pair(1, Key::Leave));
    // Only Win32 knows the first control, or the two name different ones.
    r.steps.clear();
    press(Key::Tab, -1);
    r.steps[0].win32 = 1;
    CHECK(follow(r).reached[1] && !follow(r).conflict);
    r.steps[0].uia = 1;
    r.steps[0].win32 = 2;
    CHECK(follow(r).conflict);
}

TEST("letters and numbers at the edge of what JSON allows") {
    CHECK(parseJson("\"\\udc00\\udc01\"").text == "\xEF\xBF\xBD\xEF\xBF\xBD" && parseJson("\"\\ud800\\ue000\"").text == "\xEF\xBF\xBD\xEE\x80\x80");
    CHECK(parseJson("123456789012345678").number == 123456789012345678 && throws([] { parseJson("1234567890123456789"); }));
}

TEST("a report to the letter") {
    FakeWindow w("Setup");
    int first = w.stop(Type::Button, "");
    w.stop(Type::Button, "OK");
    w.dead(Type::Button, "Reset", w.add(Type::Group, "Colors"));
    w[w.dead(Type::Button, "Bold")].accessKey = "Alt+B";
    w[w.add(Type::Button, "Import")].focusable = true;
    w.r.notes = {"\xC2\x9B" "a\xC2\x9B"};
    Report r = w.run();
    const std::string gap(4, ' ');
    CHECK(textReport(w.r, r) == "window \"Setup\"\nTab: 2 stops, came round. Shift+Tab: 2 stops, came round.\n a \n"
        "\nunreachable  Button \"Reset\"\n" + gap + "at 20,180 size 120x24\n" + gap + "in Window \"Setup\" > Group \"Colors\"\n" + gap + r.findings[0].why + "\n"
        "\nno name      Button without a name\n" + gap + "at 20,90 size 120x24\n" + gap + "in Window \"Setup\"\n" + gap + "it got focus, and its name is empty\n"
        "\nunsure       Button \"Import\" at 20,240: Tab did not stop here, yet the control says it can take focus\n"
        "other key    Button \"Bold\" at 20,210: Tab does not stop here; it declares the access key Alt+B\n"
        "\nThe program may have a key of its own for what is unreachable here, and that cannot be seen from outside. So it does not count without --strict.\n"
        "\n0 trap, 1 without a name, 1 unreachable not counted; 1 unsure. 2 of 5 controls got focus.\n");
    CHECK(r.findings[1].element == first && githubReport(w.r, r).find("Button without a name in window \"Setup\": it got focus") != std::string::npos);

    // Nothing is wrong, but the walk did not end, and that is about no control.
    w.awayAt = 1;
    w[first].name = "Back";
    CHECK(textReport(w.r, w.run()).find("\nnot checked  Window \"Setup\": another window came to the front, so the walk stopped\n\ncould not check everything; 0 unsure. ") != std::string::npos);
    // A trap and a missing name do not cancel each other.
    FakeWindow t;
    t.stop(Type::Button, "");
    t.swallows.insert(t.stop(Type::Edit, "Notes"));
    CHECK(textReport(t.r, t.run()).find("\n1 trap, 1 without a name; ") != std::string::npos);
    // Eight of a kind: three lines and one count.
    FakeWindow many;
    many.stop(Type::Button, "OK");
    many.stop(Type::Button, "Cancel");
    for (int i = 0; i < 8; i++) many.add(Type::Button, "B" + std::to_string(i));
    const std::string s = textReport(many.r, many.run());
    CHECK(s.find("\nunsure       5 more with the same reason, --json has them all\n\nno fault") != std::string::npos && s.find("Button \"B3\"") == std::string::npos);
    // Every button of a toolbar.
    FakeWindow bar;
    bar.stop(Type::Button, "OK");
    bar.stop(Type::Button, "Cancel");
    int extra = bar.dead(Type::ToolBar, "Extra");
    for (const char* n : {"Bold", "Italic", "Red"}) bar.dead(Type::Button, n, extra);
    CHECK(parseJson(jsonReport(bar.r, bar.run())).find("findings")->items[0].find("also")->items.size() == 3);
}

TEST("the closer of two entries with stars") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::Button, "Reset");
    Report r = w.run();
    accept(w.r, r, {{Verdict::Unreachable, "Button *", "*", "wide", 1}, {Verdict::Unreachable, "Button \"Re*", "*", "close", 1}});
    CHECK(r.findings[0].reason == "close");
    CHECK(writeAccepted({{Verdict::Trap, "a", "b", "", 1}}).find("count") == std::string::npos && writeAccepted({{Verdict::Trap, "a", "b", "", 2}}).find("\"count\": 2") != std::string::npos);
}

TEST("small numbers survive a saved walk") {
    Recording r;
    r.elements.resize(2);
    Element& e = r.elements[1];
    e.parent = 0;
    e.down = e.up = 0;
    e.command = 1;
    r.menu = {{"A", "A", "", "", 1}};
    Step s;
    s.key = Key::Tab;
    s.uia = s.win32 = 0;
    s.ms = 1;
    s.typed = 30000000;
    r.steps = {s};
    const Recording again = readRecording(writeRecording(r));
    CHECK(again.elements[0].parent == -1 && again.elements[0].down == -1 && again.elements[0].up == -1 && again.elements[1].down == 0 && again.elements[1].up == 0);
    CHECK(again.elements[1].command == 1 && again.menu[0].id == 1 && again.start.uia == -1 && again.start.win32 == -1);
    CHECK(again.steps[0].uia == 0 && again.steps[0].win32 == 0 && again.steps[0].ms == 1 && again.steps[0].typed == 1000000);
    // Four cells per digit, the first one on the left.
    CHECK(readRecording(R"({"format":1,"picture":{"at":[0,0,4,3],"busy":"af9"}})").picture.busy == std::vector<bool>({1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1}));
}

TEST("a long row of brackets takes no time") {
    CHECK(shortcutIn(std::string(400000, '(') + ")").empty());
    // A bracket without its other half hides nothing behind it, and a long row of them takes no time either.
    CHECK(shortcutIn("Interval [0, 1) (Alt+I)") == "Alt+I" && shortcutIn("Insert [ (Ctrl+B)") == "Ctrl+B" && shortcutIn("Insert ( [Ctrl+B]") == "Ctrl+B");
    CHECK(shortcutIn("Insert ( [ here").empty() && shortcutIn(std::string(400000, '[') + "(Ctrl+B)") == "Ctrl+B");
    // One kind inside the other, and a bracket that is the key itself.
    CHECK(shortcutIn("Bold (the marked text [Ctrl+B])") == "Ctrl+B" && shortcutIn("Insert [here (Ctrl+I)]") == "Ctrl+I" && shortcutIn("Zoom [in (Space)]") == "Space");
    CHECK(shortcutIn("Smaller (Ctrl+[)") == "Ctrl+[" && shortcutIn("Smaller (Ctrl+()") == "Ctrl+(" && shortcutIn("Smaller (than before (Ctrl+()") == "Ctrl+(" && shortcutIn("Open [file(s)]").empty());
    std::string pairs;
    for (int i = 0; i < 200000; i++) pairs += "([";
    CHECK(shortcutIn(pairs + "])").empty() && shortcutIn(pairs + "(Ctrl+B)") == "Ctrl+B");
}

TEST("a file that is not quite JSON") {
    for (auto s : {R"({"a" 1})", R"({"a":1 "b":2})", R"({a":1})", "[1 2]", "[trux]", "[falsy]", "[nul1]", "\"\\u004", "\"\\u"}) {
        if (!throws([&] { parseJson(s); })) std::printf("    %s was read\n", s);
        CHECK(throws([&] { parseJson(s); }));
    }
}

TEST("the count of doubts stands where the lines stop, and the window from the start is named") {
    Recording r;
    r.title = "Setup";
    Report rep;
    for (const char* why : {"a", "a", "a", "a", "b", "a", "a"}) rep.findings.push_back({Verdict::Unsure, -1, 1, "Button", "", why});
    const std::string line = "unsure       Button: ", more = "unsure       3 more with the same reason, --json has them all\n";
    CHECK(textReport(r, rep).find(line + "a\n" + line + "a\n" + line + "a\n" + more + line + "b\n\n") != std::string::npos);
    CHECK(textReport(r, rep).find("The opening keys") == std::string::npos);
    r.sameWindow = true;
    CHECK(textReport(r, rep).find("The opening keys brought up no new window, so this is the one from the start.\n") != std::string::npos);
}

TEST("a picture with less than no width") {
    for (auto at : {"-4,0", "0,-4"}) {
        const std::string walk = R"({"format":1,"window":[0,0,9,9],"elements":[{"type":"Window"}],"start":{},"steps":[],"picture":{"at":[0,0,)" + std::string(at) + "]}}";
        CHECK(throws([&] { readRecording(walk); }));
    }
    CHECK(readRecording(R"({"format":1,"window":[0,0,9,9],"elements":[{"type":"Window"}],"start":{},"steps":[],"picture":{"at":[0,0,4,0]}})").picture.cols == 4);
}

TEST("a list of accepted findings that is no list, and two faults with the same words") {
    const auto refused = [](const char* json) { try { readAccepted(json); } catch (const std::exception&) { return true; } return false; };
    CHECK(refused(R"({"format": 1, "accepted": {}})") && refused(R"({"format": 1, "accepted": [{"verdict": "trap", "what": "", "where": "*"}]})"));
    CHECK(refused(R"({"format": 1, "accepted": [{"what": "x", "where": "*"}]})") && refused(R"({"format": 1, "accepted": [{"verdict": "trap", "what": "x", "where": "*", "count": "2"}]})"));
    CHECK(readAccepted("{\t\"format\":\r\n1, \"accepted\": [ ]}").empty());
    Report rep;
    for (Verdict v : {Verdict::Unreachable, Verdict::NoName}) { Finding f = finding(v, 1); f.what = "Button without a name"; f.where = "Window \"A\""; rep.findings.push_back(f); }
    std::vector<Accepted> list;
    CHECK(addAccepted(rep, list) == 2 && list.size() == 2 && list[0].count == 1);
}

TEST("an arrow alone in brackets, and Win32 inside of UI Automation") {
    CHECK(!shortcutIn("Next (\xE2\x86\x92)").empty());
    Recording r;
    for (int i = 0; i < 3; i++) { Element e; e.parent = i - 1; r.elements.push_back(e); }
    r.start.uia = 1;
    r.start.win32 = 2;
    CHECK(!follow(r).conflict);
    Element other;
    other.parent = 0;
    r.elements.push_back(other);
    r.start.win32 = 3;
    CHECK(follow(r).conflict);
}

TEST("a file in another encoding") {
    // The first and the last letter of each length, and what lies next to them.
    for (const char* s : {"\x7F", "\xC2\x80", "\xDF\xBF", "\xE0\xA0\x80", "\xE1\x80\x80", "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xBF\xBF", "\xF0\x90\x80\x80", "\xF1\x80\x80\x80", "\xF4\x8F\xBF\xBF"}) {
        CHECK(parseJson("\"" + std::string(s) + "\"").text == s);
    }
    for (const char* s : {"\x80", "\xBF", "\xC0\x80", "\xC1\xBF", "\xE0\x9F\xBF", "\xED\xA0\x80", "\xF0\x8F\xBF\xBF", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xFF",
                          "\xC2", "\xC2 ", "\xC2\xC2", "\xE1\x80", "\xE1\x80 ", "\xE1 \x80", "\xF1\x80\x80", "\xF1\x80\x80 ", "\xF1\x80 \x80", "\xD6" "ffnen"}) {
        std::string why;
        try { parseJson("[\"\xC3\x84\", \"" + std::string(s) + "\"]"); } catch (const std::runtime_error& e) { why = e.what(); }
        CHECK(why == "JSON: not UTF-8 at byte 8");
    }
    CHECK(throws([] { parseJson("\"\xC2"); }) && throws([] { parseJson("\"\xF1\x80\x80"); }));
}

TEST("what is wrong with a file, and where") {
    const std::pair<const char*, const char*> cases[] = {
        {"", "unexpected end at byte 0"}, {"{\"a\":", "unexpected end at byte 5"}, {"[1 2]", "unexpected character at byte 3"}, {"[.5]", "unexpected character at byte 1"},
        {"[tru]", "unknown word at byte 1"}, {"\"\\u12", "short \\u escape at byte 3"}, {"\"\\u12x4\"", "bad \\u escape at byte 6"}, {"\"ab", "open string at byte 3"}, {"\"ab\\", "open string at byte 4"},
        {"\"a\tb\"", "control character in string at byte 3"}, {"\"\\x\"", "bad escape at byte 3"}, {"1234567890123456789", "number too long at byte 18"}, {"{} x", "text after the end at byte 3"}};
    for (auto& [json, wanted] : cases) {
        std::string why;
        try { parseJson(json); } catch (const std::runtime_error& e) { why = e.what(); }
        if (why != "JSON: " + std::string(wanted)) std::printf("    %s: %s\n", json, why.c_str());
        CHECK(why == "JSON: " + std::string(wanted));
    }
    std::string deep;
    try { parseJson(std::string(65, '[')); } catch (const std::runtime_error& e) { deep = e.what(); }
    CHECK(deep == "JSON: nested too deep at byte 64");
    CHECK(parseJson("\"a\\nb\\tc\\rd\\be\\ff\\/g\\\\h\\\"i\"").text == "a\nb\tc\rd\be\ff/g\\h\"i");
}

TEST("every key that has a name") {
    for (const char* key : {"Space", "Spacebar", "Enter", "Return", "Esc", "Escape", "Tab", "Del", "Delete", "Ins", "Insert", "Home", "End", "PgUp", "PgDn", "PageUp", "PageDown", "Page Up", "Page Down",
                            "Backspace", "Left", "Right", "Up", "Down", "Plus", "\xE2\x86\x90", "\xE2\x86\x91", "\xE2\x86\x92", "\xE2\x86\x93", "F1", "F24"}) {
        const std::string name = key, both = "Ctrl+" + name;
        if (shortcutIn("Go (" + name + ")") != name) std::printf("    %s\n", key);
        CHECK(shortcutIn("Go (" + name + ")") == name && shortcutIn("Go (" + both + ")") == both);
    }
    CHECK(shortcutIn("Go (Hom)").empty() && shortcutIn("Go (Ctrl+Hom)").empty() && shortcutIn("Go (F25)").empty() && shortcutIn("Go (F0)").empty());
}

TEST("the JSON and the annotations to the letter") {
    Recording r = readRecording(R"({"format":1,"program":"x.exe","title":"Main","window":[0,0,600,400],"notes":["one","two"],"elements":[
        {"type":"Window","name":"Main","rect":[0,0,600,400]},
        {"parent":0,"type":"Button","name":"OK","framework":"Win32","rect":[10,20,80,30],"focusable":true,"clickable":true,"tabStop":true,"added":true},
        {"parent":0,"type":"Button","framework":"Win32","rect":[110,21,81,31],"focusable":true,"clickable":true,"tabStop":true,"added":true},
        {"parent":0,"type":"Button","name":"Reset","framework":"Win32","rect":[210,22,82,32],"focusable":true,"clickable":true,"tabStop":false},
        {"parent":0,"type":"Button","name":"Import","framework":"Win32","rect":[310,23,83,33],"focusable":true,"clickable":true,"tabStop":true}],
        "start":{"uia":1},"steps":[{"key":"Tab","uia":2},{"key":"Tab","uia":1},{"key":"Tab","uia":2},{"key":"Shift+Tab","uia":1},{"key":"Shift+Tab","uia":2},{"key":"Shift+Tab","uia":1}]})");
    Report rep = judge(r);
    rep.strict = true;
    accept(r, rep, readAccepted(R"({"format":1,"accepted":[{"verdict":"no name","what":"Button without a name","where":"*"},{"verdict":"trap","what":"A","where":"*"},{"verdict":"trap","what":"B","where":"*"}]})"));
    std::vector<std::string> why;
    for (const Finding& f : rep.findings) why.push_back(f.why);
    CHECK(why.size() == 3 && why[0] != why[1] && why[1] != why[2]);
    CHECK(jsonReport(r, rep) == "{\"program\":\"x.exe\",\"window\":\"Main\",\"exit\":1,\"controls\":4,\"focused\":2,\"added\":2,\"unexplained\":-1,\"findings\":["
        "\n {\"verdict\":\"unreachable\",\"what\":\"Button \\\"Reset\\\"\",\"where\":\"Window \\\"Main\\\"\",\"why\":\"" + why[0] + "\",\"count\":1,\"rect\":[210,22,82,32]},"
        "\n {\"verdict\":\"unsure\",\"what\":\"Button \\\"Import\\\"\",\"where\":\"Window \\\"Main\\\"\",\"why\":\"" + why[1] + "\",\"count\":1,\"rect\":[310,23,83,33]},"
        "\n {\"verdict\":\"accepted\",\"what\":\"Button without a name\",\"where\":\"Window \\\"Main\\\"\",\"why\":\"" + why[2] + "\",\"count\":1,\"rect\":[110,21,81,31],\"was\":\"no name\",\"reason\":\"\"}"
        "],\"notes\":[\"one\",\"two\"],\"order\":[{\"what\":\"Button \\\"OK\\\"\",\"rect\":[10,20,80,30]},{\"what\":\"Button without a name\",\"rect\":[110,21,81,31]}],\"notNeeded\":[\"trap A\",\"trap B\"]}\n");
    const std::string end = " in window \"Main\"";
    CHECK(githubReport(r, rep) == "::error title=rsNoMouse%3A unreachable::Button \"Reset\"" + end + ": " + why[0] + "\n::notice title=rsNoMouse%3A unsure::Button \"Import\"" + end + ": " + why[1] +
        "\n::notice title=rsNoMouse%3A accepted finding not needed::trap A" + end + " is on the list, but it did not come up\n::notice title=rsNoMouse%3A accepted finding not needed::trap B" + end + " is on the list, but it did not come up\n");
    const std::string text = textReport(r, rep);
    CHECK(text.find("\n2 elements were missing from UI Automation's list and came from the child windows.\n") != std::string::npos);
    CHECK(text.find("\naccepted     Button without a name at 110,21: no name, accepted without a reason\nnot needed   trap A: on the list of accepted findings, but it did not come up\nnot needed   trap B: ") != std::string::npos);
    // Drawn, each frame has its number.
    drawFindings(r, rep);
    const std::string drawn = jsonReport(r, rep);
    CHECK(parseJson(drawn).find("findings")->items.size() == 3 && drawn.find("\"rect\":[210,22,82,32],\"mark\":1}") != std::string::npos && drawn.find("\"reason\":\"\",\"mark\":3}") != std::string::npos);
    r.elements[1].added = false;
    r.sameWindow = true;
    const std::string once = textReport(r, rep);
    CHECK(once.starts_with("window \"Main\"\nTab: 2 stops, came round. Shift+Tab: 2 stops, came round.\n1 element was missing from ") && once.find("\none\ntwo\nThe opening keys brought up no new window") != std::string::npos);
}

TEST("a report about no window, and about a walk that broke off") {
    Recording none = readRecording(R"({"format":1,"program":"x.exe","problem":"no window came up"})");
    Report rep = judge(none);
    CHECK(textReport(none, rep) == "x.exe\n\nnot checked  " + rep.findings[0].what + ": " + rep.findings[0].why + "\n\ncould not check everything; 0 unsure. 0 of 0 controls got focus.\n");
    CHECK(githubReport(none, rep) == "::warning title=rsNoMouse%3A not checked::" + rep.findings[0].what + ": " + rep.findings[0].why + "\n");
    // Without a title no window is named.
    FakeWindow w("");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::Button, "Reset");
    CHECK(githubReport(w.r, w.run()).find("::Button \"Reset\": ") != std::string::npos);
    // One way round, then a menu on the way back.
    w.menuAt = 4;
    const std::string s = textReport(w.r, w.run());
    if (s.find("came round. Shift+Tab: ") == std::string::npos || s.find(", stopped early.") == std::string::npos) std::printf("%s", s.c_str());
    CHECK(s.find("came round. Shift+Tab: ") != std::string::npos && s.find(", stopped early.") != std::string::npos);
}

TEST("lists for more than one window, and what makes an entry the closer one") {
    FakeWindow w("Main");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    w.dead(Type::Button, "Reset");
    auto entry = [](const char* what, const char* where, const char* reason) { return Accepted{Verdict::Unreachable, what, where, reason, 1}; };
    auto reason = [&](std::vector<Accepted> list) { Report r = w.run(); accept(w.r, r, list); return r.findings[0].reason; };
    CHECK(reason({entry("Button \"Reset\"", "*", "wide"), entry("Button \"Reset\"", "Window \"Main\"", "close")}) == "close");
    CHECK(reason({entry("Button \"Rese*\"", "*", "wide"), entry("Button \"Reset\"", "*", "close")}) == "close");
    // One file for several windows: what belongs to another one is no news here.
    Report r = w.run();
    accept(w.r, r, {entry("Button \"Other\"", "Window \"Settings\" > Group \"Colors\"", ""), entry("Button \"Gone\"", "Window \"Main\" > Group \"Colors\"", "")});
    CHECK(r.idle == std::vector<std::string>({"unreachable Button \"Gone\""}));
}

TEST("what is wrong with a list of accepted findings") {
    auto why = [](const std::string& s) { try { readAccepted(s); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
    const std::string start = R"({"format":1,"accepted":[{"verdict":"trap","what":"a","where":"b"},)";
    CHECK(why("{}") == "accepted findings: the file needs \"format\": 1 and a list named \"accepted\"");
    CHECK(why(start + R"({"verdict":"trap","what":"a","were":"b"}]})") == "accepted findings: entry 2: \"were\" is unknown or has the wrong kind of value");
    CHECK(why(start + R"({"verdict":"trap","what":"a","where":"b","count":"2"}]})") == "accepted findings: entry 2: \"count\" is unknown or has the wrong kind of value");
    CHECK(why(start + R"({"verdict":"unsure","what":"a","where":"b"}]})") == "accepted findings: entry 2: \"verdict\" must be unreachable, trap, no name or no focus sign");
    CHECK(why(start + R"({"verdict":"trap","what":"a","where":"b","reason":")" + std::string(10000, 'r') + "\"}]}").empty());
    CHECK(why(start + R"({"verdict":"trap","what":"a","where":"b","reason":")" + std::string(10001, 'r') + "\"}]}") == "accepted findings: entry 2: \"reason\" is longer than 10000 bytes");
    CHECK(why(start + R"({"verdict":"trap","what":"a"}]})") == "accepted findings: entry 2: \"what\" and \"where\" are needed, * stands for any text");
}

TEST("the names in a saved walk") {
    // Another spelling, or two that changed places, and older walks would be read wrong.
    const char* names[] = {"Button", "CheckBox", "ComboBox", "Edit", "Hyperlink", "Image", "ListItem", "List", "Menu", "MenuBar", "MenuItem", "ProgressBar", "RadioButton", "ScrollBar", "Slider", "Spinner",
        "StatusBar", "Tab", "TabItem", "Text", "ToolBar", "ToolTip", "Tree", "TreeItem", "Custom", "Group", "Thumb", "DataGrid", "DataItem", "Document", "SplitButton", "Window", "Pane", "Header", "HeaderItem",
        "Table", "TitleBar", "Separator", "Unknown"};
    int n = 0;
    for (Type type : {Type::Button, Type::CheckBox, Type::ComboBox, Type::Edit, Type::Hyperlink, Type::Image, Type::ListItem, Type::List, Type::Menu, Type::MenuBar, Type::MenuItem, Type::ProgressBar, Type::RadioButton,
             Type::ScrollBar, Type::Slider, Type::Spinner, Type::StatusBar, Type::Tab, Type::TabItem, Type::Text, Type::ToolBar, Type::ToolTip, Type::Tree, Type::TreeItem, Type::Custom, Type::Group, Type::Thumb,
             Type::DataGrid, Type::DataItem, Type::Document, Type::SplitButton, Type::Window, Type::Pane, Type::Header, Type::HeaderItem, Type::Table, Type::TitleBar, Type::Separator, Type::Unknown}) {
        CHECK(typeName(type) == names[n] && typeFromName(names[n]) == type);
        n++;
    }
    CHECK(n == int(std::size(names)));
}

TEST("each value of a saved walk under its own name") {
    Recording r;
    r.elements.resize(3);
    r.elements[1].parent = r.elements[2].parent = 0;
    r.picture = {3, 5, 6, 1, {true, false, false, true, true, false}};
    auto line = [&](const Step& s) { r.steps = {s}; const std::string w = writeRecording(r); const size_t at = w.find("\"steps\":[\n ") + 11; return w.substr(at, w.rfind("]}") - at); };
    Step s;
    s.key = Key::Tab;
    s.uia = 1;
    s.win32 = 2;
    s.ms = 7;
    CHECK(line(s) == R"({"key":"Tab","uia":1,"win32":2,"ms":7})");
    s.menu = true;
    CHECK(line(s) == R"({"key":"Tab","uia":1,"win32":2,"menu":true,"ms":7})");
    s.menu = false, s.away = true;
    CHECK(line(s) == R"({"key":"Tab","uia":1,"win32":2,"away":true,"ms":7})");
    s.away = false, s.strange = true, s.typed = 0, s.drawn = false;
    CHECK(line(s) == R"({"key":"Tab","uia":1,"win32":2,"strange":true,"typed":0,"drawn":false,"ms":7})");
    CHECK(writeRecording(r).find(R"("picture":{"at":[3,5,6,1],"busy":"98"})") != std::string::npos);
    const Picture back = readRecording(writeRecording(r)).picture;
    CHECK(back.x == 3 && back.y == 5 && back.cols == 6 && back.rows == 1 && back.busy == r.picture.busy);
}

TEST("what is wrong with a saved walk") {
    auto why = [](const std::string& s) { try { readRecording("{\"format\":1" + s + "}"); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
    const std::pair<const char*, const char*> cases[] = {
        {R"(,"elements":[7])", "an object is missing"}, {R"(,"title":7)", "title has the wrong kind of value"}, {R"(,"elements":[{"command":1000001}])", "command is out of range"},
        {R"(,"window":[1,2,3])", "a rect needs four numbers"}, {R"(,"window":[1,2,3,4,5])", "a rect needs four numbers"}, {R"(,"window":[1,2,3,"4"])", "a rect needs four numbers"}, {R"(,"window":[1,2,3,1000001])", "rect is out of range"},
        {R"(,"steps":[{"key":"Tab","uia":0}])", "a step points past the element list"}, {R"(,"picture":{"at":[0,0,4,1],"busy":"00"})", "the picture has the wrong size"}, {R"(,"picture":{"at":[0,0,4,1],"busy":"g"})", "the picture is not in hex"},
        {R"(,"steps":[{"key":"Enter"}])", "the walk never sends Enter"}, {R"(,"format":2)", "unknown format"}, {R"(,"notes":[1])", "notes has the wrong kind of value"}, {R"(,"elements":[{"parent":0}])", "an element comes before its parent"},
        {R"(,"elements":[{"type":"Buton"}])", "there is no control of the type Buton"}, {R"(,"elements":[{"down":1}])", "an arrow key leads past the element list"}};
    for (auto& [json, wanted] : cases) {
        if (why(json) != "recording: " + std::string(wanted)) std::printf("    %s: %s\n", json, why(json).c_str());
        CHECK(why(json) == "recording: " + std::string(wanted));
    }
    std::string many = ",\"elements\":[{}";
    for (int i = 0; i < 6000; i++) many += ",{\"parent\":0}";
    CHECK(why(many + "]") == "recording: more elements than a walk reads");
}

TEST("what is drawn over the edges of the window") {
    // Once wider than high and further down than right, once the other way round.
    for (const Rect& window : {Rect{50, 60, 100, 80}, Rect{60, 50, 80, 100}}) {
        Recording r;
        r.window = window;
        r.picture = {window.x - 8, window.y - 16, 20, 20, std::vector<bool>(400, true)};
        const int right = window.right(), bottom = window.bottom();
        for (Rect box : {window, Rect{window.x - 9, window.y - 7, 30, 20}, Rect{right - 11, bottom - 13, 40, 50}, Rect{window.x - 20, window.y - 20, 300, 300}}) { r.elements.push_back({}); r.elements.back().rect = box; }
        Report none;
        const Image im = drawFindings(r, none);
        CHECK(im.pixels.size() == 8000);
        int wrong = 0;
        for (int y = window.y; y < bottom; y++) for (int x = window.x; x < right; x++) {
            auto edge = [&](const Rect& b) { return x >= b.x && x < b.right() && y >= b.y && y < b.bottom() && (x == b.x || x == b.right() - 1 || y == b.y || y == b.bottom() - 1); };
            const std::uint32_t want = edge(r.elements[1].rect) || edge(r.elements[2].rect) ? 0xA0A8B4 : 0xE4E8EE;
            wrong += im.pixels[size_t(y - window.y) * size_t(window.w) + size_t(x - window.x)] != want;
        }
        CHECK(wrong == 0);
    }
    Image shot{30, 70, 16, 24, std::vector<std::uint32_t>(16 * 24, 0)};
    const Picture cells = busyCells(shot);
    CHECK(cells.x == 30 && cells.y == 70 && cells.cols == 2 && cells.rows == 3);
}

TEST("which findings get a frame") {
    Recording r;
    r.window = {0, 0, 400, 200};
    for (Rect box : {Rect{0, 0, 400, 200}, Rect{20, 40, 60, 20}, Rect{120, 40, 60, 20}, Rect{25, 45, 10, 10}, Rect{900, 40, 60, 20}, Rect{220, 40, 60, 20}, Rect{320, 40, 60, 20}}) {
        r.elements.push_back({});
        r.elements.back().rect = box;
        r.elements.back().parent = r.elements.size() > 1 ? 0 : -1;
    }
    r.elements[3].parent = 1;
    auto framed = [&](const Image& im, int e) { const Rect& b = r.elements[size_t(e)].rect; return im.pixels[size_t(b.y + 10) * 400 + size_t(b.x - 2)] != 0xFFFFFF; };
    Report rep;
    // What has no frame stands before what has one: a line about the window, another key, a part of the control itself, something outside.
    for (auto [verdict, element] : {std::pair{Verdict::NotChecked, 0}, std::pair{Verdict::NotChecked, -1}, std::pair{Verdict::OtherKey, 2}, std::pair{Verdict::Unsure, 1}, std::pair{Verdict::Accepted, 6}}) {
        rep.findings.push_back({});
        rep.findings.back().verdict = verdict;
        rep.findings.back().element = element;
    }
    rep.findings[3].also = {3, 4, 5};
    const Image im = drawFindings(r, rep);
    CHECK(framed(im, 1) && framed(im, 5) && framed(im, 6) && !framed(im, 2));
    CHECK(im.pixels[50 * 400 + 23] == 0xFFFFFF);
    CHECK(rep.findings[3].mark == 1 && rep.findings[4].mark == 2 && !rep.findings[0].mark && !rep.findings[2].mark);
}

TEST("a long text full of control characters takes no time") {
    // Each of them moved everything behind it, and a million took 23 seconds.
    Recording r;
    std::string odd;
    for (int k = 0; k < 1000000; k++) odd += "\xC2\x85";
    r.notes = {odd};
    const auto start = std::chrono::steady_clock::now();
    const std::string s = textReport(r, Report{});
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
    CHECK(s.find("\n" + std::string(1000000, ' ') + "\n") != std::string::npos);
}

TEST("what a message repeats from a file") {
    CHECK(printable("a\x1B[31m\xC2\x9B" "b\n") == "a [31m b " && printable("").empty());
    const std::string a(298, 'a');
    CHECK(printable(a + "bc") == a + "bc" && printable(a + "bcd") == a + "bc...");
    // No half letter at the end.
    CHECK(printable(a + "b\xC3\xBC") == a + "b..." && printable(a + "\xC3\xBC") == a + "\xC3\xBC" && printable(a + "\xC3\xBC" "b") == a + "\xC3\xBC...");
}

TEST("JSON behind what is there already") {
    std::string s = "a";
    addJson(s, "b\"\n");
    CHECK(s == "a\"b\\\"\\n\"");
    // Room for a long text is made once, with some left for what comes after it.
    const std::string text(1 << 20, 'x');
    addJson(s, text);
    CHECK(s.size() == text.size() + 10 && s.capacity() < text.size() * 5 / 4 && s.capacity() > text.size() * 21 / 20);
}

TEST("no text of a walk is a command for the machines of GitHub") {
    Recording r;
    r.program = "\t ::stop-commands::x";
    r.notes = {"::add-mask::e", "\xC2\xA0::debug::x", "Pressed \"a::b\".", "x ##[error]y", "#", "##[a]##[b]"};
    const std::string s = textReport(r, Report{});
    CHECK(s.starts_with("  : :stop-commands::x\n"));
    CHECK(s.find("\n: :add-mask::e\n\xC2\xA0: :debug::x\nPressed \"a::b\".\nx ## [error]y\n#\n## [a]## [b]\n") != std::string::npos);
    CHECK(printable("##[error]") == "## [error]");
    CHECK(quoteJson("##[a][") == "\"##\\u005ba][\"" && parseJson(quoteJson("##[a][")).text == "##[a][");
    r.title = "##[group]";
    CHECK(textReport(r, Report{}).starts_with("window \"## [group]\"\n"));
}

TEST("a missing focus sign can be accepted") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    int b = w.stop(Type::Button, "Reset");
    w.stop(Type::Button, "Cancel");
    w.paint();
    w.plain = {b};
    Report r = w.run();
    std::vector<Accepted> list;
    CHECK(addAccepted(r, list) == 1);
    const std::string file = writeAccepted(list);
    CHECK(file.find("\"verdict\": \"no focus sign\"") != std::string::npos);
    accept(w.r, r, readAccepted(file));
    CHECK(r.exitCode() == 0 && r.count(Verdict::Accepted) == 1 && r.idle.empty());
}

TEST("which pixels speak for a control") {
    // Two controls of 10 x 10 in a picture of 100 x 40, with 20 pixels between them.
    const std::vector<std::uint32_t> before(4000, 0x808080);
    const Rect a{10, 10, 10, 10}, b{40, 10, 10, 10};
    auto one = [&](int x, int y, std::uint32_t c = 0) { auto after = before; after[size_t(y * 100 + x)] = c; return std::pair{signs(before, after, 100, a, b), signs(before, after, 100, b, a)}; };
    using P = std::pair<int, int>;
    CHECK(signs(before, before, 100, a, b) == 0);
    CHECK(one(12, 12) == P(1, 0) && one(45, 12) == P(0, 1));
    CHECK(one(75, 30) == P(1, 1) && one(0, 0) == P(1, 1));               // somewhere else, that may be a sign for either
    CHECK(one(12, 12, 0x808081) == P(1, 0) && one(12, 12, 0xFF808080) == P(0, 0));
    // The frame around the other one is explained up to six pixels.
    CHECK(one(55, 12) == P(0, 1) && one(56, 12) == P(1, 1) && one(34, 12) == P(0, 1) && one(33, 12) == P(1, 1));
    CHECK(one(45, 4) == P(0, 1) && one(45, 3) == P(1, 1) && one(45, 25) == P(0, 1) && one(45, 26) == P(1, 1));
    // Close together: what lies up to four pixels from a control is its own as well.
    const Rect c{22, 10, 10, 10};
    auto close = [&](int x) { auto after = before; after[size_t(12 * 100 + x)] = 0; return std::pair{signs(before, after, 100, a, c), signs(before, after, 100, c, a)}; };
    CHECK(close(17) == P(1, 0) && close(18) == P(1, 1) && close(23) == P(1, 1) && close(24) == P(0, 1));
    // Pictures of two sizes: only what both have.
    CHECK(signs(before, std::vector<std::uint32_t>(10, 0), 100, a, b) == 10 && signs(std::vector<std::uint32_t>{}, before, 100, a, b) == 0);
}

TEST("what the focus changed survives a saved walk") {
    FakeWindow w;
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Reset");
    w.run();
    w.r.steps[0].came = 0;
    w.r.steps[1].went = 30000000;
    w.r.steps[2].came = -5;
    const Recording r = readRecording(writeRecording(w.r));
    CHECK(r.steps[0].came == 0 && !r.steps[0].went && r.steps[1].went == 1000000 && !r.steps[1].came && r.steps[2].came == 0);
    for (const char* bad : {R"("came":true)", R"("went":"1")", R"("came":1000001)", R"("went":[])"}) {
        bool refused = false;
        try { readRecording(std::string(R"({"format":1,"program":"x","window":[0,0,9,9],"elements":[{}],"steps":[{"key":"Tab",)") + bad + "}]}"); } catch (const std::runtime_error&) { refused = true; }
        CHECK(refused);
    }
}
