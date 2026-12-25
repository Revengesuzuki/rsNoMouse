// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/json.h"
#include "../src/keys.h"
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

TEST("a recording survives writing and reading") {
    FakeWindow w("T\xC3\xBCr \"1\"");
    int a = w.stop(Type::Button, "OK\n");
    w[a].tabStop = true;
    w[a].help = "h";
    w[a].framework = "Win32";
    w[a].added = true;
    w.stop(Type::Edit, "x");
    w.r.picture = {-8, 4, 3, 3, {1, 0, 0, 1, 1, 0, 0, 0, 1}};
    w.r.cut = "slow";
    w.r.sameWindow = true;
    w.run();
    CHECK(w.r.picture.busy == std::vector<bool>({1, 0, 0, 1, 1, 0, 0, 0, 1}));
    CHECK(w.r.picture.x == -8 && w.r.cut == "slow" && w.r.sameWindow);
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
    CHECK(t.find('\x1B') == std::string::npos);
    CHECK(t.find("1 unreachable, 0 trap, 0 without a name") != std::string::npos);
    CHECK(t.find("WS_TABSTOP") != std::string::npos);
    CHECK(t.find("child windows") == std::string::npos);
    w[b].added = true;
    CHECK(textReport(w.r, r).find("1 element was missing") != std::string::npos);
    CHECK(g.find("::error title=rsNoMouse%3A unreachable::Button \"50%25") == 0);
    CHECK(parseJson(jsonReport(w.r, r)).find("exit")->number == 1);

    FakeWindow ok;
    ok.stop(Type::Button, "OK");
    std::string clean = textReport(ok.r, ok.run());
    CHECK(clean.find("no fault found") != std::string::npos);
    CHECK(clean.find("passed") == std::string::npos);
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
        try { Recording r = readRecording(bad); textReport(r, judge(r)); } catch (const std::runtime_error&) {}
    }
}
