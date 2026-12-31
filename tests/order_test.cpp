// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/order.h"
#include "../src/picture.h"
#include "../src/report.h"
#include "check.h"
#include "window.h"

using namespace nomouse;

namespace {

// Edit boxes at the given places, and Tab goes through them in the order of the list.
struct Boxes : FakeWindow {
    int box(const std::string& name, int x, int y, Type t = Type::Edit, int parent = 0, int w = 120) {
        const int i = stop(t, name, parent);
        (*this)[i].rect = {x, y, w, 24};
        return i;
    }
    int group(const std::string& name, Rect at, int parent = 0) {
        const int i = dead(Type::Group, name, parent);
        (*this)[i].rect = at;
        return i;
    }
    // What is out of order, as "Zip, Red".
    std::string odd(int start = -1) {
        now = start;
        const Report rep = run();
        std::string s;
        for (const Finding& f : rep.findings) if (f.verdict == Verdict::OutOfOrder) {
            s += (s.empty() ? "" : ", ") + r.elements[size_t(f.element)].name;
            for (int i : f.also) s += "+" + r.elements[size_t(i)].name;
        }
        return s;
    }
    std::string why(const std::string& name) {
        now = -1;
        for (const Finding& f : run().findings) if (f.verdict == Verdict::OutOfOrder && r.elements[size_t(f.element)].name == name) return f.why;
        return "";
    }
};

}

TEST("a box that was added at the end of the order") {
    Boxes w;
    w.box("Name", 20, 20);
    w.box("Street", 20, 50);
    w.box("Town", 20, 110);
    w.box("OK", 200, 200, Type::Button);
    w.box("Cancel", 340, 200, Type::Button);
    CHECK(w.odd().empty());
    w.box("Zip", 20, 80);
    CHECK(w.odd() == "Zip" && w.why("Zip") == "Tab passes it on the way from Edit \"Street\" to Edit \"Town\" and gets here later");
    w.now = -1;
    const Report rep = w.run();
    CHECK(rep.exitCode() == 0 && rep.faults() == 0 && rep.complete && rep.order.size() == 6);
    CHECK(textReport(w.r, rep).find("\nout of order Edit \"Zip\" at 20,80: Tab passes it") != std::string::npos);
    CHECK(githubReport(w.r, rep).find("::notice title=rsNoMouse%3A out of order::Edit \"Zip\"") == 0);
    // In its place it is fine, and so is a walk that begins at another box.
    w.order = {1, 2, 6, 3, 4, 5};
    CHECK(w.odd().empty());
    for (int start = 1; start <= 6; start++) CHECK(w.odd(start).empty());
}

TEST("orders that people use") {
    // Row by row, column by column, and in blocks. None of them is wrong.
    for (int way = 0; way < 4; way++) {
        Boxes w;
        for (int k = 0; k < 12; k++) {
            const int x = way == 0 ? k % 3 : way == 1 ? k / 4 : way == 2 ? k % 3 : k / 6 * 2 + k % 2, y = way == 0 ? k / 3 : way == 1 ? k % 4 : way == 2 ? 3 - k / 3 : k % 6 / 2;
            w.box("B" + std::to_string(k), 20 + x * 150, 20 + y * 30);
        }
        w.box("OK", 320, 300, Type::Button);
        w.box("Cancel", 470, 300, Type::Button);
        CHECK(w.odd().empty());
        CHECK(w.run().order.size() == 14);
    }
    // Buttons at the right edge are often made from right to left, also when there is nothing else in the window.
    for (bool alone : {false, true}) for (bool down : {false, true}) {
        Boxes w;
        if (!alone) w.box("Name", 20, 20);
        for (int k = 0; k < 4; k++) w.box("B" + std::to_string(k), down ? 200 : 600 - k * 130, down ? 400 - k * 30 : 200, Type::Button);
        for (int start = -1; start <= 4; start++) CHECK(w.odd(start).empty());
    }
    // A box and its button in each line, and all buttons after all boxes.
    Boxes w;
    for (int k = 0; k < 4; k++) w.box("Path" + std::to_string(k), 20, 20 + 30 * k);
    for (int k = 0; k < 4; k++) w.box("Browse" + std::to_string(k), 150, 20 + 30 * k, Type::Button);
    CHECK(w.odd().empty());
}

TEST("a button in a row, and two in the wrong order") {
    Boxes w;
    w.box("Name", 20, 20);
    w.box("OK", 20, 200, Type::Button);
    w.box("Cancel", 280, 200, Type::Button);
    w.box("Preview", 150, 200, Type::Button);
    CHECK(w.odd() == "Preview");
    // Buttons of other heights on one line, eight pixels apart in the middle. One more is another line.
    w[4].rect.y = 208;
    CHECK(w.odd() == "Preview");
    w[4].rect.y = 209;
    CHECK(w.odd().empty());
    w[4].rect.y = 192;
    CHECK(w.odd() == "Preview");
    w[4].rect.y = 191;
    CHECK(w.odd().empty());
    // Eight pixels over the neighbor are allowed as well.
    w[4].rect = {132, 200, 120, 24};
    CHECK(w.odd() == "Preview");
    w[4].rect.x = 131;
    CHECK(w.odd().empty());
    w[4].rect = {168, 200, 120, 24};
    CHECK(w.odd() == "Preview");
    w[4].rect.x = 169;
    CHECK(w.odd().empty());
}

TEST("right under one of the two") {
    // The last box of a column, and Tab goes on with a button that stands further right.
    Boxes w;
    w.box("Name", 20, 20);
    w.box("Street", 20, 50);
    w.box("OK", 300, 200, Type::Button);
    w.box("Cancel", 430, 200, Type::Button);
    w.box("Town", 20, 80);
    CHECK(w.odd() == "Town");
    // The button has to be a whole line further down. Otherwise they may be two blocks side by side.
    for (int y : {128, 127}) {
        w[3].rect.y = w[4].rect.y = y;
        CHECK(w.odd() == (y == 128 ? "Town" : ""));
    }
    // Above the next stop and not under the last one.
    Boxes v;
    v.box("Name", 300, 20);
    v.box("Town", 20, 128);
    v.box("OK", 20, 200, Type::Button);
    v.box("Zip", 20, 80);
    CHECK(v.odd() == "Zip");
    v[4].rect.x = 28;
    CHECK(v.odd() == "Zip");
    v[4].rect.x = 29;
    CHECK(v.odd().empty());
    v[4].rect.x = 20;
    v[2].rect.y = 127;
    CHECK(v.odd().empty());
    // In one column with both of them there is no such gap. Eight pixels over the neighbor are allowed.
    v[1].rect.x = 20;
    CHECK(v.odd() == "Zip");
    v[2].rect.y = 96;
    CHECK(v.odd() == "Zip");
    v[2].rect.y = 95;
    CHECK(v.odd().empty());
    v[2].rect.y = 128;
    v[1].rect.y = 64;
    CHECK(v.odd() == "Zip");
    v[1].rect.y = 65;
    CHECK(v.odd().empty());
}

TEST("two lists and the buttons between them") {
    Boxes w;
    w.box("Name", 20, 20);
    w.box("All", 20, 100, Type::List);
    w.box("Chosen", 320, 100, Type::List);
    w.box("Add", 160, 160, Type::Button);
    w[2].rect.h = w[3].rect.h = 144;
    CHECK(w.odd().empty());
    // With boxes of a height like its own it is the forgotten one.
    w[2].rect = {20, 148, 120, 48};
    CHECK(w.odd() == "Add");
    w[2].rect = {20, 147, 120, 49};
    CHECK(w.odd().empty());
}

TEST("one stop explains several jumps") {
    // Without the last one the order is fine, so the others are not to blame.
    Boxes w;
    w.box("A", 20, 20);
    w.box("C", 20, 80);
    w.box("D", 20, 110);
    w.box("OK", 300, 200, Type::Button);
    w.box("B", 20, 50);
    CHECK(w.odd() == "B");
    // Two that changed places give one finding and not two.
    Boxes v;
    v.box("A", 20, 20);
    v.box("C", 20, 80);
    v.box("B", 20, 50);
    v.box("D", 20, 110);
    v.box("OK", 300, 200, Type::Button);
    CHECK(v.odd() == "B");
    // Four stops, and two of them come late.
    Boxes t;
    t.box("A", 20, 20);
    t.box("D", 20, 110);
    t.box("B", 20, 50);
    t.box("C", 20, 80);
    CHECK(t.odd() == "B, C");
    // Five get a line each, more than five share one.
    Boxes five;
    for (int k = 0; k < 12; k += 2) five.box("E" + std::to_string(k), 20, 20 + 30 * k);
    for (int k = 1; k < 11; k += 2) five.box("E" + std::to_string(k), 20, 20 + 30 * k);
    CHECK(five.odd() == "E1, E3, E5, E7, E9");
    Boxes u;
    for (int k = 0; k < 14; k += 2) u.box("E" + std::to_string(k), 20, 20 + 30 * k);
    for (int k = 1; k < 13; k += 2) u.box("E" + std::to_string(k), 20, 20 + 30 * k);
    const Report rep = u.run();
    CHECK(rep.count(Verdict::OutOfOrder) == 1 && rep.findings[0].count == 6 && rep.findings[0].also.size() == 5);
    CHECK(rep.findings[0].why == "Tab leaves out this and 5 more on its way and gets to them later: Edit \"E1\", Edit \"E3\", Edit \"E5\", Edit \"E7\", Edit \"E9\" and 1 more");
}

TEST("a group that Tab leaves and comes back to") {
    Boxes w;
    w.box("Name", 20, 20);
    w.group("Colors", {10, 60, 320, 100});
    w.box("Red", 20, 80, Type::CheckBox);
    w.box("Blue", 170, 80, Type::CheckBox);
    w.box("Size", 400, 80);
    w.box("OK", 400, 200, Type::Button);
    CHECK(w.odd().empty());
    w.box("Green", 170, 120, Type::CheckBox);
    CHECK(w.odd() == "Green" && w.why("Green") == "it stands in Group \"Colors\", but Tab leaves that group first and comes back later");
    // The walk may begin anywhere outside, and with as many stops outside it is still the late one.
    CHECK(w.odd(5) == "Green");
    w.order = {1, 3, 4, 5, 7, 6};
    CHECK(w.odd() == "Green");
    w.box("White", 20, 120, Type::CheckBox);
    w.box("Black", 20, 140, Type::CheckBox);
    w.order = {1, 3, 4, 7, 5, 6, 8, 9};
    CHECK(w.odd() == "White+Black" && w.why("White") == "it stands in Group \"Colors\", but Tab leaves that group first and comes back later. 1 more comes right after it");
    // A stop from outside in the middle of the group.
    w.order = {1, 3, 4, 5, 7, 8, 9, 6};
    CHECK(w.odd() == "Size" && w.why("Size") == "Tab comes here from the middle of Group \"Colors\" and then goes back into that group");
    // The report counts them, however many they are, and one group stays one line.
    auto count = [](Boxes& b) { b.now = -1; const Report rep = b.run(); return rep.count(Verdict::OutOfOrder) == 1 ? rep.findings[0].count : -1; };
    w.box("Kind", 550, 80);
    w.box("Grey", 170, 140, Type::CheckBox);
    w.order = {1, 3, 4, 7, 5, 10, 8, 9, 11, 6};
    CHECK(count(w) == 2 && w.why("Size") == "Tab comes here from the middle of Group \"Colors\" and then goes back into that group. 1 more comes right after it");
    Boxes m;
    m.box("Name", 20, 20);
    m.group("Colors", {10, 60, 320, 400});
    for (int k = 0; k < 7; k++) m.box("Front" + std::to_string(k), 20, 80 + 30 * k, Type::CheckBox);
    for (int k = 0; k < 7; k++) m.box("Size" + std::to_string(k), 400, 80 + 30 * k);
    for (int k = 0; k < 6; k++) m.box("Back" + std::to_string(k), 170, 80 + 30 * k, Type::CheckBox);
    m.box("OK", 400, 500, Type::Button);
    CHECK(count(m) == 6 && m.why("Back0").ends_with("comes back later. 5 more come right after it"));
    // Half of it stands outside of the group, so it is not in it. Eight pixels do not matter.
    Boxes h;
    h.group("Colors", {10, 60, 320, 100});
    h.box("Red", 20, 80, Type::CheckBox);
    h.box("Blue", 170, 80, Type::CheckBox);
    h.box("Size", 400, 80);
    h.box("Shade", 218, 120, Type::ComboBox);
    h.box("OK", 400, 200, Type::Button);
    CHECK(h.odd() == "Shade");
    h[5].rect.x = 219;
    CHECK(h.odd().empty());
    h[5].rect.x = 2;
    CHECK(h.odd() == "Shade");
    h[5].rect.x = 1;
    CHECK(h.odd().empty());
    // The frame of a group that belongs to another page and is hidden here. Nobody sees that Tab leaves it.
    w.order = {1, 3, 4, 5, 6, 7};
    CHECK(w.odd() == "Green");
    w[2].offscreen = true;
    CHECK(w.odd().empty());
    // Two pieces of the same size: nobody can say which one is wrong.
    Boxes v;
    v.group("Colors", {10, 60, 320, 100});
    v.box("Red", 20, 80, Type::CheckBox);
    v.box("Size", 400, 80);
    v.box("Blue", 170, 120, Type::CheckBox);
    v.box("OK", 400, 200, Type::Button);
    CHECK(v.odd().empty());
}

TEST("where the order says nothing") {
    auto late = [](auto&& change) {
        Boxes w;
        for (int y : {20, 50, 110}) w.box("Y" + std::to_string(y), 20, y);
        w.box("OK", 300, 200, Type::Button);
        w.box("Zip", 20, 80);
        change(w);
        return w.odd();
    };
    CHECK(late([](Boxes&) {}) == "Zip");
    // A web page, a place that is not on the screen, no place at all.
    CHECK(late([](Boxes& w) { for (auto& e : w.r.elements) e.framework = "Chrome"; }).empty());
    CHECK(late([](Boxes& w) { w[5].offscreen = true; }).empty());
    CHECK(late([](Boxes& w) { w[5].rect.w = 0; }).empty());
    CHECK(late([](Boxes& w) { w[5].rect.h = 0; }).empty());
    // Shift+Tab goes another way, or the focus was on something that nobody knows.
    CHECK(late([](Boxes& w) { w.jumpBack[4] = 2; }).empty());
    CHECK(late([](Boxes& w) { w[3].late = true; }).empty());
    CHECK(late([](Boxes& w) { w.swallows = {4}; }).empty());
    CHECK(late([](Boxes& w) { w.strangeAt = 2; }).empty());
    CHECK(late([](Boxes& w) { w.win32Says[4] = 1; }).empty());
    // One stop on a web page is enough.
    CHECK(late([](Boxes& w) { w[4].framework = "Chrome"; }).empty());
    // Tab also goes to something that is only known as the window itself.
    CHECK(late([](Boxes& w) { const int i = w.box("Own", 500, 20, Type::Pane); w.silentUia = {i}; w.win32Says[i] = 0; }).empty());
    // Another parent.
    Boxes w;
    const int pane = w.dead(Type::Pane, "");
    for (int y : {20, 50, 110}) w.box("Y" + std::to_string(y), 20, y);
    w.box("OK", 300, 200, Type::Button);
    w.box("Zip", 20, 80, Type::Edit, pane);
    CHECK(w.odd().empty());
}

TEST("one round of Tab") {
    Boxes w;
    for (int y : {20, 50, 80}) w.box("Y" + std::to_string(y), 20, y);
    Report rep = w.run();
    CHECK(rep.order == std::vector<int>({1, 2, 3}));
    w.now = 2;
    rep = w.run();
    CHECK(rep.order == std::vector<int>({2, 3, 1}) && tabRound(w.r, rep.walk) == rep.order);
    // Only one of the two directions came round.
    Walk half = rep.walk;
    half.back.end = End::Stuck;
    CHECK(tabRound(w.r, half).empty());
    half = rep.walk;
    half.forward.end = End::NoFocus;
    CHECK(tabRound(w.r, half).empty());
    // The first focus was on something that is no stop.
    w.now = 0;
    w.r.elements[0].focusable = true;
    CHECK(w.run().order == std::vector<int>({1, 2, 3}));
    // Tab gets to one stop once and never again. It is no part of the round.
    Boxes v;
    for (int y : {20, 50, 80, 110}) v.box("Y" + std::to_string(y), 20, y);
    v.jump[4] = 2;
    v.jumpBack[2] = 4;
    v.now = 1;
    CHECK(v.run().order == std::vector<int>({2, 3, 4}));
}

TEST("very many stops in the worst order") {
    // 298 stops, more do not fit into one walk. Every second one comes late, in one column.
    Boxes w;
    for (int k = 0; k < 298; k++) w.box("E", 20, 20 + 30 * (k < 149 ? 2 * k : 2 * (k - 149) + 1));
    for (int k = 0; k < 300; k++) w.group("G" + std::to_string(k), {0, 20 + 30 * k, 500, 3000});
    const Report rep = w.run();
    CHECK(rep.count(Verdict::OutOfOrder) == 1 && rep.order.size() == 298);
    CHECK(orderList(w.r, rep).find("\n   99  Edit \"E\"\n  100  Edit \"E\"\n") != std::string::npos);
    w.r.window = {0, 0, 7000, 8500};
    CHECK(!drawPath(w.r, rep).pixels.empty());
}

TEST("the picture of the way of Tab, and the list") {
    Boxes w;
    w.box("Name", 20, 20);
    w.box("Town", 20, 220);
    w.box("OK", 300, 400, Type::Button);
    w.box("Zip", 20, 120);
    Report rep = w.run();
    CHECK(orderList(w.r, rep) == "The order of Tab:\n    1  Edit \"Name\"\n    2  Edit \"Town\"\n    3  Button \"OK\"\n    4  Edit \"Zip\"\n");
    CHECK(jsonReport(w.r, rep).find("\"order\":[{\"what\":\"Edit \\\"Name\\\"\",\"rect\":[20,20,120,24]},") != std::string::npos);
    const Image im = drawPath(w.r, rep);
    auto at = [&](int x, int y) { return im.pixels[size_t(y) * size_t(im.w) + size_t(x)]; };
    CHECK(im.w == 1000 && im.h == 800);
    // Blue from the first to the second, orange dashes to and from the one that was left out. The way back to the first is not drawn.
    CHECK(at(80, 60) == 0x0B57D0 && at(80 + 280 / 4, 232 + 180 / 4) == 0x0B57D0);
    bool orange = false, white = false;
    for (int i = 60; i < 200; i++) { const auto c = at(360 - i, 412 - i); orange |= c == 0xB35900; white |= c == 0xFFFFFF; }
    CHECK(orange && white && at(73, 34) == 0x0B57D0 && at(73, 134) == 0xB35900);
    // Places outside the picture stay at its edge, and a window without a round has no such picture.
    w[2].rect = {-3000000, 220, 2999990, 24};
    w[3].rect = {900, 700, 3000000, 3000000};
    CHECK(drawPath(w.r, rep).pixels.size() == im.pixels.size());
    rep.order.clear();
    CHECK(drawPath(w.r, rep).pixels.empty());
}

TEST("the way of Tab, pixel by pixel") {
    static constexpr std::uint32_t grey = 0x808080, white = 0xFFFFFF, blue = 0x0B57D0, orange = 0xB35900;
    auto paint = [](Boxes& w) {
        w.now = -1;
        const Report rep = w.run();
        w.r.shot = {0, 0, 1000, 800, std::vector<std::uint32_t>(800000, grey)};
        return drawPath(w.r, rep);
    };
    Boxes w;
    w.box("A", 20, 20);                                              // the middle is 80,32
    w.box("B", 220, 20);
    w.box("C", 220, 220);
    w.box("OK", 420, 320, Type::Button);
    w.box("D", 220, 120);                                            // late, between B and C
    w.box("E", 620, 420);
    Image im = paint(w);
    auto at = [&](int x, int y) { return im.pixels[size_t(y) * size_t(im.w) + size_t(x)]; };
    // The number 1 in its box, 18 by 20 with a white edge of one pixel.
    CHECK(at(70, 21) == white && at(69, 21) == grey && at(70, 20) == grey && at(89, 42) == white && at(89, 43) == grey);
    CHECK(at(71, 22) == blue && at(88, 41) == blue && at(78, 25) == blue && at(79, 24) == blue && at(79, 25) == white && at(80, 26) == white);
    // The next digit is no 1: two of its corners are drawn.
    CHECK(at(275, 25) == blue && at(277, 25) == white && at(275, 37) == white && at(284, 38) == white);
    // Across and down: two pixels of colour in five of white.
    for (int k = 0; k < 7; k++) CHECK(at(180, 29 + k) == (k == 0 || k == 6 ? grey : k == 2 || k == 3 ? blue : white) && at(277 + k, 80) == (k == 0 || k == 6 ? grey : k == 2 || k == 3 ? blue : white));
    // No gaps on the way from C to OK. From there to D and on to E there are, eight steps long, and white below them.
    CHECK(at(308, 246) == blue && at(316, 250) == blue);
    CHECK(at(447, 299) == orange && at(444, 296) == orange && at(452, 304) == white);
    CHECK(at(316, 159) == orange && at(308, 153) == white);
    CHECK(at(271, 122) == orange && at(471, 322) == blue && at(671, 422) == blue);
    // The number stays in the picture, and two stops in one place are no reason to fall over.
    w[6].rect = {960, 780, 80, 40};
    w[2].rect = w[1].rect;
    im = paint(w);
    CHECK(at(999, 799) == blue && at(982, 799) == blue && at(999, 780) == blue);
    // Two digits need more room.
    Boxes ten;
    for (int k = 0; k < 10; k++) ten.box("T" + std::to_string(k), 20, 20 + 40 * k);
    im = paint(ten);
    CHECK(at(63, 390) == grey && at(64, 390) == white && at(65, 390) == blue && at(94, 390) == blue && at(95, 390) == white && at(96, 390) == grey);
    // Everything that comes late has the other colour, also what shares a line in the report.
    Boxes g;
    g.box("Name", 20, 20);
    g.group("Colors", {10, 60, 320, 200});
    for (int k = 0; k < 3; k++) g.box("Front" + std::to_string(k), 20, 80 + 40 * k, Type::CheckBox);
    for (int k = 0; k < 2; k++) g.box("Size" + std::to_string(k), 400, 80 + 40 * k);
    for (int k = 0; k < 2; k++) g.box("Back" + std::to_string(k), 170, 100 + 60 * k, Type::CheckBox);
    g.box("OK", 400, 400, Type::Button);
    im = paint(g);
    CHECK(at(221, 102) == orange && at(221, 162) == orange && at(451, 82) == blue && at(71, 82) == blue);
}

TEST("why there is no list of the stops") {
    Boxes w;
    for (int y : {20, 50, 80, 110}) w.box("Y" + std::to_string(y), 20, y);
    // The report says "came round" twice above the list, so the list must not say that there was no round.
    w.jumpBack[4] = 2;
    CHECK(orderList(w.r, w.run()) == "The order of Tab: Shift+Tab did not go the same way back.\n");
    w.jumpBack.clear();
    w.now = -1;
    Report rep = w.run();
    CHECK(rep.order.size() == 4);
    w[2].name = "a\x1b[2J\nb";
    CHECK(orderList(w.r, rep).find("\n    2  Edit \"a [2J b\"\n") != std::string::npos);
    rep.order.clear();                                               // what checkPlace does with the wrong window
    rep.complete = false;
    CHECK(orderList(w.r, rep) == "The order of Tab: the window was not checked, see above.\n");
    for (Pass Walk::* way : {&Walk::forward, &Walk::back}) {
        Report half = rep;
        (half.walk.*way).end = End::Stuck;
        CHECK(orderList(w.r, half) == "The order of Tab: there was no full round in both directions.\n");
    }
    w.swallows = {4};
    CHECK(orderList(w.r, w.run()) == "The order of Tab: there was no full round in both directions.\n");
}
