// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/accept.h"
#include "../src/json.h"
#include "../src/keys.h"
#include "../src/picture.h"
#include "../src/report.h"
#include "check.h"
#include "window.h"

#include <random>
#include <stdexcept>

using namespace nomouse;

template <class F> static bool throws(F&& f) { try { f(); } catch (const std::runtime_error&) { return true; } return false; }

TEST("shortcuts written in names") {
    struct { const char *text, *key; } yes[] = {
        {"Save (Ctrl+S)", "Ctrl+S"}, {"Play/pause (Space)", "Space"}, {"Set start (i)", "i"}, {"Undo [Ctrl+Z]", "Ctrl+Z"},
        {"Refresh (F5)", "F5"}, {"Previous (Alt+\xE2\x86\x90)", "Alt+\xE2\x86\x90"}, {"Save\tCtrl+Shift+S", "Ctrl+Shift+S"},
        {"Save - Ctrl+S", "Ctrl+S"}, {"Copy (Ctrl+C, Ctrl+Insert)", "Ctrl+C, Ctrl+Insert"}, {"Zoom (Ctrl++)", "Ctrl++"}, {"Ctrl+F", "Ctrl+F"}};
    for (auto& t : yes) { if (shortcutIn(t.text) != t.key) std::printf("    %s -> %s\n", t.text, shortcutIn(t.text).c_str()); CHECK(shortcutIn(t.text) == t.key); }
    for (auto t : {"", "File(s)", "DROP FILE(S)", "Reset (all)", "C++", "Search (beta)", "Size (10 MB)", "Go up", "Tab", "Enter", "Page F5", "a + b", "(", "Total (12)", "Left", "1 + 1", "Copy (Ctrl+)"})
        { if (!shortcutIn(t).empty()) std::printf("    %s -> %s\n", t, shortcutIn(t).c_str()); CHECK(shortcutIn(t).empty()); }
}

TEST("keys that may open a window") {
    std::string no;
    auto k = openingKeys("alt+t o  Ctrl+Shift+F5 ctrl+,", no);
    CHECK(k && k->size() == 4 && no.empty());
    CHECK((*k)[0].keys == std::vector<std::string>({"alt", "t"}));
    for (auto t : {"enter", "space", "ctrl+enter", "alt+space", "esc", "alt+f4", "ctrl+alt+f4", "delete", "win+r", "tab", "ctrl+", "+", "return", "f25", "ctrl+ctrl"})
        { no.clear(); if (openingKeys(t, no)) std::printf("    %s was allowed\n", t); CHECK(!openingKeys(t, no)); CHECK(!no.empty()); }
}

TEST("the walk has no word for Enter or Space") {
    for (auto t : {"Enter", "Space", "Esc", "F6", "Alt+F4", "tab"}) CHECK(throws([&] { keyFromName(t); }));
    CHECK(throws([] { readRecording(R"({"format":1,"elements":[{"type":"Window"}],"steps":[{"key":"Enter"}]})"); }));
    // A recording whose keys are out of order was not made by the walk.
    Recording r = readRecording(R"({"format":1,"elements":[{"type":"Window"},{"parent":0,"type":"Button"}],"steps":[{"key":"Ctrl+Tab","uia":1}]})");
    CHECK(throws([&] { judge(r); }));
}

TEST("JSON") {
    Json j = parseJson(R"( {"a":[1,-2,true,null,"x\n\u00e9\ud83d\ude00"],"b":{}} )");
    CHECK(j.find("a")->items.size() == 5);
    CHECK(j.find("a")->items[1].number == -2);
    CHECK(j.find("a")->items[4].text == "x\n\xC3\xA9\xF0\x9F\x98\x80");
    for (auto t : {"", "{", "[1,]", "{\"a\"}", "tru", "\"\\x\"", "\"a", "1 2", "--1", "[", "\"\\u12\"", "99999999999999999999", "1.5"}) CHECK(throws([&] { parseJson(t); }));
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
    std::string once = writeRecording(w.r);
    CHECK(writeRecording(readRecording(once)) == once);
}

TEST("reports") {
    FakeWindow w("Setup");
    w.stop(Type::Button, "OK");
    w.stop(Type::Button, "Cancel");
    int b = w.dead(Type::Button, "50% \x1B[31m, a:b");
    w[b].tabStop = false;
    Report r = w.run();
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
    CHECK(list.size() == 1 && list[0].count == 2 && list[0].where == "Window \"Setup > new*\"");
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
    CHECK(t.find("47 more with the same reason") != std::string::npos);
    CHECK(t.find("B2\"") != std::string::npos && t.find("B3\"") == std::string::npos);
    CHECK(parseJson(jsonReport(w.r, r)).find("findings")->items.size() == 50);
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
