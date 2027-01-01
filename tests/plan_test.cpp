// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/accept.h"
#include "../src/plan.h"
#include "../src/report.h"
#include "check.h"
#include "window.h"

#include <algorithm>

#include <stdexcept>

using namespace nomouse;

static std::string refused(std::string_view json) { try { readPlan(json); } catch (const std::runtime_error& e) { return e.what(); } return ""; }
static std::string one(const std::string& window) { return "{\"format\":1,\"windows\":[" + window + "]}"; }

// A window with some buttons, and Tab reaches those in "stops".
static Recording made(const std::string& title, int buttons, const std::vector<int>& stops) {
    FakeWindow w(title);
    for (int i = 1; i <= buttons; i++) {
        w.add(Type::Button, "Button " + std::to_string(i));
        const bool stop = std::find(stops.begin(), stops.end(), i) != stops.end();
        w[i].framework = "Win32";
        w[i].tabStop = stop;
        if (stop) w.order.push_back(i);
    }
    w.now = stops[0];
    w.run();
    return w.r;
}

TEST("a plan is read, and a wrong one says where") {
    const auto p = readPlan(R"({"format":1,"windows":[{"name":"main"},{"name":"Find 2","open":"ctrl+f","leave":"ctrl+m","dismiss":["Got it","Skip"],"arguments":["--new",""],"title":"Find*","wait":5}]})");
    CHECK(p.size() == 2 && p[0].name == "main" && p[0].open.empty() && !p[0].wait && p[1].open == "ctrl+f" && p[1].leave == "ctrl+m" && p[1].dismiss.size() == 2 && p[1].arguments.size() == 2 && p[1].title == "Find*" && p[1].wait == 5);
    for (const char* bad : {"", "[]", "{}", R"({"windows":[{"name":"a"}]})", R"({"format":2,"windows":[{"name":"a"}]})", R"({"format":1,"windows":{}})", R"({"format":1,"windows":[]})", R"({"format":1,"windows":[{"name":"a"}],"more":1})"}) CHECK(!refused(bad).empty());
    for (const char* bad : {"{}", R"({"name":""})", R"({"name":" a"})", R"({"name":"a "})", R"({"name":"a/b"})", R"({"name":"..\\x"})", R"({"name":"a.b"})", R"({"name":"a:b"})", R"({"name":"a\nb"})", R"({"name":"\u00e4"})", R"({"name":5})", R"({"name":"a","open":""})", R"({"name":"a","keys":"b"})",
                            R"({"name":"a","wait":-1})", R"({"name":"a","wait":1000000})", R"({"name":"a","dismiss":"x"})", R"({"name":"a","dismiss":[""]})", R"({"name":"a","arguments":[1]})",
                            R"({"name":"a","open":"f5\u0000"})", R"({"name":"a","dismiss":["Skip\u0000 all"]})", R"({"name":"a","arguments":["a\u0000b"]})"}) CHECK(refused(one(bad)).find("window 1") != std::string::npos);
    CHECK(refused(one("{\"name\":\"" + std::string(41, 'a') + "\"}")) != "" && refused(one("{\"name\":\"" + std::string(40, 'a') + "\"}")) == "");
    CHECK(refused(one(R"({"name":"a"},{"name":"A"})")).find("another one") != std::string::npos);
    std::string many = "{\"name\":\"w0\"}";
    for (int i = 1; i < 30; i++) many += ",{\"name\":\"w" + std::to_string(i) + "\"}";
    CHECK(refused(one(many)).empty() && !refused(one(many + ",{\"name\":\"w30\"}")).empty());
}

TEST("each window has files of its own") {
    CHECK(fileFor("window.png", "find") == "window-find.png" && fileFor("window.png", "") == "window.png" && fileFor("a.b/walk", "x") == "a.b/walk-x" && fileFor("a.b\\walk", "x") == "a.b\\walk-x");
    CHECK(fileFor(".hidden", "x") == ".hidden-x" && fileFor("d/.hidden", "x") == "d/.hidden-x" && fileFor("a.tar.gz", "x") == "a.tar-x.gz");
}

TEST("keys that did nothing do not count as a second window") {
    std::vector<PlanWindow> plan(2);
    plan[0].name = "main"; plan[1].name = "find"; plan[1].open = "ctrl+f";
    std::vector<Recording> all{made("Main", 3, {1, 2}), made("Main", 3, {1, 2})};
    all[1].sameWindow = true;
    auto seen = [&] { Report rep = judge(all[1]); rep.strict = true; checkPlace(plan, all, 1, rep); return rep; };
    Report rep = seen();
    CHECK(rep.findings.size() == 1 && rep.findings[0].why == "the keys ctrl+f changed nothing, this is \"main\" once more" && rep.exitCode() == 2);
    // A search box that comes up in the window itself is what the keys were for, a control that shows up only during the walk is not.
    all[0].elements.back().late = true;
    CHECK(seen().exitCode() == 1);
    all[1].elements.back().late = true;
    CHECK(seen().exitCode() == 2);
    all[0].elements.back().late = all[1].elements.back().late = false;
    all[1].elements[2].enabled = false;
    CHECK(seen().count(Verdict::NotChecked) == 0);
    all[1].elements[2].enabled = true;
    all[1].title = "Main - find";
    CHECK(seen().exitCode() == 1);
    all[1].title = "Main";
    plan[1].arguments = {"other.txt"};
    CHECK(seen().exitCode() == 1);
    plan[1].arguments.clear();
    all[1].sameWindow = false;
    CHECK(seen().exitCode() == 1);
    // Another title than the plan says.
    plan[1].title = "Find*";
    CHECK(seen().exitCode() == 2 && seen().findings.size() == 1);
    plan[1].title = "Ma*";
    CHECK(seen().exitCode() == 1);
    all[1].problem = "it did not start";
    plan[1].title = "Find*";
    CHECK(seen().findings[0].why.find("it did not start") != std::string::npos);
}

TEST("two keys that lead to the same place count once") {
    // Nobody put the window from the start into the file.
    std::vector<PlanWindow> plan(2);
    plan[0].name = "find"; plan[0].open = "ctrl+f"; plan[1].name = "replace"; plan[1].open = "ctrl+h";
    std::vector<Recording> all{made("Main", 2, {1, 2}), made("Main", 2, {1, 2})};
    all[0].sameWindow = all[1].sameWindow = true;
    auto seen = [&](size_t i) { Report rep = judge(all[i]); checkPlace(plan, all, i, rep); return rep; };
    CHECK(seen(0).exitCode() == 0 && seen(1).exitCode() == 2 && seen(1).findings[0].why == "the keys ctrl+h brought up the same as \"find\", this is that window once more");
    all[0].sameWindow = false;
    CHECK(seen(1).exitCode() == 0);
}

TEST("keys that opened a menu did not change nothing") {
    std::vector<PlanWindow> plan(2);
    plan[0].name = "main"; plan[1].name = "options"; plan[1].open = "alt+t";
    std::vector<Recording> all{made("Main", 2, {1, 2}), made("Main", 2, {1, 2})};
    all[1].sameWindow = all[1].start.menu = true;
    Report rep = judge(all[1]);
    checkPlace(plan, all, 1, rep);
    CHECK(rep.exitCode() == 2 && rep.findings[0].why.find("opened a menu and picked nothing") != std::string::npos);
}

TEST("menu entries with three dots that no window of the plan opens") {
    std::vector<PlanWindow> plan(2);
    plan[1].open = "ctrl+f";
    std::vector<Recording> all(2);
    all[0].menu = {{"Edit > Find...", "Find...", "Alt+E F", "Ctrl+F", 1}, {"File > Open...", "Open...", "Alt+F O", "Ctrl+O", 2}, {"File > Exit", "Exit", "Alt+F X", "", 3}, {"File > Print\xE2\x80\xA6", "Print\xE2\x80\xA6", "", "", 4}, {"File > Save as...", "Save as...", "", "F12", 5}};
    all[1].menu = all[0].menu;
    const std::vector<std::string> wanted{"File > Open... (Alt+F O)", "File > Print\xE2\x80\xA6", "File > Save as... (F12)"};
    CHECK(notInPlan(plan, all) == wanted);
    plan[1].open = "ALT+E F";
    CHECK(notInPlan(plan, all) == wanted);
    for (const char* same : {"ctrl+f", "alt+e  f"}) { plan[1].open = same; CHECK(notInPlan(plan, all) == wanted); }
    all[0].menu[0].keys.clear();
    all[0].menu[0].shortcut = "Ctrl+Shift+F";
    all[1].menu.clear();
    plan[1].open = "shift+ctrl+f";
    CHECK(notInPlan(plan, all) == wanted);
    // The machines of GitHub take :: for a command, behind blanks as well.
    CHECK(planSummary({"main"}, std::vector<Report>(1), {"::error::x > Open..."}).find("    : :error::x > Open...\n") != std::string::npos);
    const std::string s = planSummary({"main", "find"}, std::vector<Report>(2), std::vector<std::string>(21, "a\nb"));
    CHECK(s.find("2 windows\n    main  not checked\n    find  not checked\n") == 0 && s.find("    a b\n") != std::string::npos && s.find("and 1 more") != std::string::npos);
}

TEST("one list for several windows") {
    const std::vector<Recording> all{made("Main", 3, {1, 2}), made("Main", 2, {1, 2})};
    auto run = [&](const std::vector<Accepted>& list) { std::vector<Report> reps{judge(all[0]), judge(all[1])}; for (Report& rep : reps) rep.strict = true; acceptAll(all, reps, list); return reps; };
    CHECK(exitCode(run({})) == 1);
    // The second window has the same title and does not need the entry. The first one does.
    const auto reps = run({{Verdict::Unreachable, "Button \"Button 3\"", "Window \"Main\"", "", 1}, {Verdict::Trap, "x", "Window \"Main\"", "", 1}});
    CHECK(exitCode(reps) == 0 && reps[0].idle.size() == 1 && reps[1].idle.empty());
    CHECK(exitCode({}) == 0);
    // The walk that needs the entry was not finished, so nobody knows whether it is idle.
    std::vector<Report> half{judge(all[1]), judge(all[1])};
    half[1].complete = false;
    acceptAll({all[1], all[1]}, half, {{Verdict::Trap, "x", "Window \"Main\"", "", 1}});
    CHECK(half[0].idle.empty());
    // One that hangs has no title, and it may have been this one.
    half = {judge(all[1]), Report{}};
    acceptAll({all[1], Recording{}}, half, {{Verdict::Trap, "x", "Window \"Main\"", "", 1}});
    CHECK(half[0].idle.empty());
    const Recording other = made("Other", 2, {1, 2});
    half = {judge(all[1]), judge(other)};
    half[1].complete = false;
    acceptAll({all[1], other}, half, {{Verdict::Trap, "x", "Window \"Main\"", "", 1}});
    CHECK(half[0].idle.size() == 1);
}
