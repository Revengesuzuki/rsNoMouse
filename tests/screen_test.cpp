// SPDX-License-Identifier: GPL-3.0-or-later
// win/screen.cpp on Linux. Everything below it is made up in fake/desk.h: windows, menus, a screen, processes and
// UI Automation. So these tests say what the file makes of the answers, and nothing about Windows.
#include "check.h"
#include "fake/desk.h"

#include <sys/wait.h>
#include <unistd.h>

constexpr CONTROLTYPEID button = UIA_ButtonControlTypeId, edit = UIA_EditControlTypeId, pane = UIA_PaneControlTypeId, label = UIA_TextControlTypeId;

TEST("everything UI Automation says about a control arrives") {
    HWND main = start();
    Thing* t = thing(button, L"Save", main->thing);
    t->className = L"class"; t->automationId = L"id"; t->framework = L"Qt"; t->accessKey = L"Alt+S"; t->shortcut = L"Ctrl+S"; t->help = L"help";
    t->enabled = false; t->offscreen = t->focusable = t->invoke = t->expands = true;
    t->rect = {1, 2, 3, 4};
    Thing* box = thing(edit, L"Path", main->thing);
    box->value = box->readOnly = box->expands = true;
    box->tip = L"tip";
    Thing* both = thing(UIA_MenuItemControlTypeId, L"Both", t);
    both->help = L"help";
    both->tip = L"tip";
    both->readOnly = both->value = both->expands = true;
    Thing* same = thing(edit, L"Same", main->thing);
    same->help = same->tip = L"help";
    same->value = true;
    {
        const Reader r(main);
        CHECK(r.whole && r.nodes.size() == 5 && !r.tree.tooMany() && r.nodes[0].parent == -1 && r.nodes[0].window == main && !r.nodes[0].tabStop);
        const screen::Node& n = r[L"Save"];
        CHECK(n.parent == 0 && n.type == button && n.className == L"class" && n.automationId == L"id" && n.framework == L"Qt" && n.accessKey == L"Alt+S" && n.shortcut == L"Ctrl+S" && n.help == L"help");
        CHECK(!n.enabled && n.offscreen && n.focusable && n.clickable && n.popup && !n.readOnly && !n.added && !n.window && !n.tabStop && n.rect.left == 1 && n.rect.bottom == 4 && n.down == -1 && n.up == -1);
        CHECK(r[L"Path"].enabled && !r[L"Path"].offscreen && !r[L"Path"].focusable && !r[L"Path"].clickable && !r[L"Path"].popup && r[L"Path"].readOnly && r[L"Path"].help == L"tip");
        CHECK(r[L"Both"].help == L"help\ntip" && r[L"Both"].parent == r.find(L"Save") && r[L"Both"].popup && !r[L"Both"].readOnly && r[L"Same"].help == L"help" && !r[L"Same"].readOnly);
    }
    // A button that opens nothing, and a box that says it only shows text but has no value to show.
    t->expands = box->value = false;
    CHECK(!Reader(main)[L"Save"].popup && !Reader(main)[L"Path"].readOnly);
    CHECK(clean());
    // Where one property has no answer, nothing of the one before it is taken for it.
    for (PROPERTYID none : std::initializer_list<PROPERTYID>{UIA_ClassNamePropertyId, UIA_AutomationIdPropertyId, UIA_FrameworkIdPropertyId, UIA_AccessKeyPropertyId, UIA_AcceleratorKeyPropertyId, UIA_HelpTextPropertyId, 30159, UIA_ValueIsReadOnlyPropertyId}) {
        t->silent = {none};
        const Reader r(main);
        const screen::Node& n = r[L"Save"];
        CHECK((n.className.empty() + n.automationId.empty() + n.framework.empty() + n.accessKey.empty() + n.shortcut.empty() + n.help.empty()) == int(none < 30159 && none != UIA_ValueIsReadOnlyPropertyId));
    }
    CHECK(clean());
    desk.automation = false;
    CHECK(Reader(main).error == "UI Automation is not available");
}

TEST("child windows that take their time are no hanging program") {
    // 40 helper windows that nobody can use, and each question about one takes most of a second.
    HWND main = start();
    for (int i = 0; i < 40; i++) control(main, pane, L"helper", 0, nullptr)->thing->framework = L"Chrome";
    desk.slow = 700;
    const Reader r(main);
    CHECK(desk.silence < 5000);
    // The limit of 15 seconds is there for them as well.
    CHECK(!r.whole && !r.tree.tooMany() && r.nodes.size() == 1 && desk.now < 20000);
}

TEST("a slow program gives a sign of life with every answer") {
    HWND main = start();
    Thing* deep = main->thing;
    for (int i = 0; i < 12; i++) deep = thing(pane, L"p" + std::to_wstring(i), deep);
    Reader r(main);
    // The control that has the focus is new, and so are the ten areas around it.
    for (int i = 0; i < 10; i++) deep = thing(pane, L"new", deep);
    desk.focus = thing(button, L"late", deep);
    desk.focus->text = L"text";
    desk.slow = 3500;
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.focused(r.nodes) == 13 && r[L"late"].parent == 12);
    CHECK(desk.silence < 8000);
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.focusedTextLength() == 4);
    CHECK(desk.silence < 12000);
    const auto silence = [&](auto&& f) { screen::alive(); desk.silence = 0; f(); return desk.silence; };
    desk.focus = main->thing;
    main->thing->held = L"abc";
    CHECK(silence([&] { CHECK(r.tree.focused(r.nodes) == 0); }) < 4000);
    CHECK(silence([&] { CHECK(r.tree.focusedTextLength() == 3); }) < 8000);
    main->thing->held.reset();
    CHECK(silence([&] { CHECK(r.tree.focusedTextLength() == 0); }) < 8000);
    screen::alive();
    desk.silence = 0;
    CHECK(r.tree.press(main, L"late") == -1);
    CHECK(desk.silence < 15000);
    // A toolbar that is asked for thirty commands, and a dialog with thirty controls.
    main = start();
    main->thing->className = L"#32770";
    HWND bar = control(main, UIA_ToolBarControlTypeId, L"bar", 0, main->thing);
    bar->thing->className = L"ToolbarWindow32";
    thing(button, L"one", bar->thing)->place = 1;
    std::vector<screen::Entry> menu(30);
    for (int i = 0; i < 30; i++) menu[size_t(i)].id = i + 1;
    for (int i = 0; i < 30; i++) control(main, button, L"b", 0, main->thing);
    Reader d(main);
    desk.slow = 400;
    CHECK(silence([&] { screen::matchToolbars(d.nodes, menu); }) < 1000);
    desk.slow = 100;
    CHECK(silence([&] { CHECK(Reader(main).whole); }) < 1000);
}

TEST("two menu entries take turns, whatever the size of the letter") {
    HWND main = start();
    HMENU bar = main->menu = &desk.menus.emplace_back(), file = &desk.menus.emplace_back();
    bar->lines = {{L"&Datei", 0, file}, {L"&Hilfe", 7}, {L"", 8}};
    file->lines = {{L"&Öffnen\tStrg+O", 1}, {L"Verschl&üsseln", 2}, {L"Auflö&sen", 3}, {L"L&öschen", 4}, {L"&\u041E\u0442", 5}, {L"\u041F\u0435\u0440&\u043E", 6}};
    const auto menu = screen::menuOf(main);
    CHECK(menu.size() == 7 && menu[0].path == L"Datei > Öffnen" && menu[0].name == L"Öffnen" && menu[0].shortcut == L"Strg+O" && menu[6].keys == L"Alt+H" && menu[6].id == 7);
    CHECK(menu[0].keys.empty() && menu[3].keys.empty() && menu[4].keys.empty() && menu[5].keys.empty());
    CHECK(menu[1].keys == L"Alt+D Ü" && menu[2].keys == L"Alt+D S");
}

TEST("every taskbar is painted over") {
    HWND main = start();
    main->rect = {1000, 100, 1100, 200};
    main->frame = 20;
    screen::Shot s = screen::shoot(main);
    CHECK(s.pixels.back() == 200099);
    for (const wchar_t* name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Shell_SecondaryTrayWnd"}) window(name, nullptr)->ex = WS_EX_TOPMOST;
    HWND first = desk.top[1], second = desk.top[2], third = desk.top[3];
    first->rect = {0, 180, 1000, 230};
    second->rect = {2000, 180, 3000, 230};
    third->rect = {1000, 190, 2000, 230};
    s = screen::shoot(main);
    CHECK(s.x == 1000 && s.y == 120 && s.w == 100 && s.h == 80 && s.pixels.size() == 8000 && s.pixels[0] == 121000 && s.pixels[69 * 100 + 5] == 190005);
    CHECK(s.pixels[70 * 100] == 0xF0F0F0 && s.pixels.back() == 0xF0F0F0);
    // A bar that is hidden or lies under the window covers nothing, and neither does any bar cover a window that stays on top.
    third->style = 0;
    CHECK(screen::shoot(main).pixels.back() == 200099);
    third->style = WS_VISIBLE;
    third->ex = 0;
    CHECK(screen::shoot(main).pixels.back() == 200099);
    first->rect = third->rect;
    s = screen::shoot(main);
    CHECK(s.pixels.back() == 0xF0F0F0 && s.pixels[69 * 100 + 5] == 190005);
    first->rect = {1010, 190, 1020, 195};
    s = screen::shoot(main);
    CHECK(s.pixels[74 * 100 + 19] == 0xF0F0F0 && s.pixels[74 * 100 + 20] == 195020 && s.pixels[75 * 100 + 19] == 196019 && s.pixels[70 * 100 + 9] == 191009);
    main->ex = WS_EX_TOPMOST;
    CHECK(screen::shoot(main).pixels[74 * 100 + 19] != 0xF0F0F0);
    CHECK(clean());
}

TEST("a picture that cannot be taken, and what differs between two") {
    HWND main = start();
    main->rect = {0, 0, 10, 10};
    const screen::Shot a = screen::shoot(main);
    CHECK(screen::differences(a, a) == 0);
    screen::Shot b = a;
    b.pixels[3] ^= 16;
    CHECK(screen::differences(a, b) == 0);
    b.pixels[3] = a.pixels[3] + 17;
    b.pixels[4] = a.pixels[4] + (17 << 8);
    b.pixels[5] = a.pixels[5] + (17 << 16);
    b.pixels[6] = a.pixels[6] + (17 << 16) + 17;
    b.pixels[7] = a.pixels[7] + (200u << 24);
    CHECK(screen::differences(a, b) == 4 && screen::differences(b, a) == 4);
    main->rect = {0, 0, 5, 20};
    CHECK(screen::differences(a, screen::shoot(main)) == -1);
    main->rect = {0, 0, 10, 5};
    CHECK(screen::differences(a, screen::shoot(main)) == -1);
    window(L"Shell_TrayWnd", nullptr)->ex = WS_EX_TOPMOST;
    for (RECT none : {RECT{0, 0, 0, 10}, RECT{0, 0, 10, 0}}) { main->rect = none; const screen::Shot s = screen::shoot(main); CHECK(s.pixels.empty() && s.w == 0 && s.h == 0); }
    main->rect = {0, 0, 10, 10};
    desk.pixel = nullptr;
    const screen::Shot none = screen::shoot(main);
    CHECK(none.pixels.empty() && none.w == 0 && screen::differences(none, none) == -1);
    main->open = false;
    CHECK(screen::shoot(main).pixels.empty() && clean());
}

TEST("child windows that UI Automation leaves out") {
    HWND main = start();
    HWND area = control(main, pane, L"area", 0, main->thing);
    HWND lost = control(area, button, L"lost", WS_TABSTOP, nullptr);
    lost->thing->invoke = true;
    Thing* inner = thing(label, L"inner", lost->thing);
    HWND frame = window(L"frame", area); // nobody has an answer for this one
    HWND deeper = control(frame, edit, L"deeper", 0, nullptr);
    deeper->thing->framework = L"WinForm";
    HWND seen = control(main, button, L"seen", 0, main->thing);
    seen->thing->window = nullptr;      // on the list, but without its window
    control(seen, button, L"part of seen", 0, nullptr);
    HWND combo = control(main, UIA_ComboBoxControlTypeId, L"combo", 0, main->thing);
    control(combo, edit, L"part of combo", 0, nullptr);
    HWND web = control(main, pane, L"web", 0, nullptr);
    web->thing->framework = L"Chrome";
    control(web, button, L"in web", 0, nullptr);
    control(main, button, L"no control", 0, nullptr)->thing->control = false;
    control(main, button, L"hidden", 0, nullptr)->style = WS_CHILD;
    HWND below = control(main, button, L"below", 0, nullptr);
    HWND above = control(main, button, L"above", 0, nullptr);
    std::swap(main->kids[main->kids.size() - 1], main->kids[main->kids.size() - 2]);
    above->rect = below->rect = {200, 200, 300, 220};
    for (CONTROLTYPEID t : {UIA_WindowControlTypeId, UIA_GroupControlTypeId, UIA_TabControlTypeId, UIA_TabItemControlTypeId, UIA_CustomControlTypeId})
        control(control(main, t, L"holder", 0, main->thing), button, L"held " + std::to_wstring(t), 0, nullptr);
    // The window right around it counts, and what is on the list already stays where it is.
    HWND nearer = control(area, pane, L"nearer", 0, area->thing);
    HWND inNearer = control(nearer, button, L"in nearer", 0, nullptr);
    inNearer->thing->kids.push_back(seen->thing);
    for (HWND w : {area, lost, deeper}) w->rect = {10, 100, 90, 120};
    const Reader r(main);
    CHECK(r.whole);
    const screen::Node &l = r[L"lost"], &d = r[L"deeper"];
    CHECK(l.added && l.parent == r.find(L"area") && l.window == lost && l.tabStop == true && l.clickable && !l.offscreen && !r[L"area"].added);
    CHECK(r[L"inner"].added && r[L"inner"].parent == r.find(L"lost") && r[L"inner"].type == inner->type);
    CHECK(d.added && d.parent == r.find(L"area") && d.framework == L"WinForm" && d.tabStop == false);
    CHECK(r.find(L"part of seen") < 0 && r.find(L"part of combo") < 0 && r.find(L"web") < 0 && r.find(L"no control") < 0 && r.find(L"hidden") < 0);
    CHECK(r[L"in nearer"].parent == r.find(L"nearer"));
    CHECK(r[L"in web"].added && r[L"in web"].parent == 0);
    CHECK(r[L"below"].offscreen && !r[L"above"].offscreen && r[L"below"].added);
    CHECK(std::count_if(r.nodes.begin(), r.nodes.end(), [&](const screen::Node& n) { return n.name.starts_with(L"held ") && r.nodes[size_t(n.parent)].name == L"holder"; }) == 5);
    CHECK(std::count_if(r.nodes.begin(), r.nodes.end(), [](const screen::Node& n) { return n.name == L"seen"; }) == 1);
}

TEST("what lies over a control") {
    HWND main = start();
    HWND one = control(main, button, L"one", 0, nullptr);
    one->rect = {100, 100, 200, 140};
    HWND part = window(L"part", one);
    part->rect = {140, 110, 160, 130};
    CHECK(!Reader(main)[L"one"].offscreen);
    // Windows looks through a control that is switched off and names the window around it.
    one->style |= WS_DISABLED;
    CHECK(!Reader(main)[L"one"].offscreen);
    one->style &= ~LONG_PTR(WS_DISABLED);
    // Another window of the desk is in front there. That is no fault of the control.
    HWND other = window(L"Other", nullptr);
    other->rect = {140, 110, 160, 130};
    std::swap(desk.top[0], desk.top[1]);
    CHECK(!Reader(main)[L"one"].offscreen);
    std::swap(desk.top[0], desk.top[1]);
    HWND cover = window(L"cover", main);
    std::swap(main->kids[0], main->kids[1]);
    cover->rect = {150, 120, 151, 121}; // the middle, to the pixel
    CHECK(Reader(main)[L"one"].offscreen);
    cover->rect = {151, 120, 160, 121};
    CHECK(!Reader(main)[L"one"].offscreen);
    cover->rect = {150, 121, 151, 130};
    CHECK(!Reader(main)[L"one"].offscreen);
}

TEST("lists, toolbars and pictures") {
    HWND main = start();
    for (CONTROLTYPEID t : {UIA_ListControlTypeId, UIA_TreeControlTypeId, UIA_TableControlTypeId, UIA_DataGridControlTypeId}) {
        Thing* long_ = thing(t, L"long", main->thing);
        for (int i = 0; i < 301; i++) thing(UIA_ListItemControlTypeId, L"item", long_);
    }
    HWND bar = control(main, UIA_ToolBarControlTypeId, L"bar", 0, main->thing);
    bar->thing->className = L"ToolbarWindow32";
    for (int i = 1; i < 5; i++) thing(button, L"b" + std::to_wstring(i), bar->thing)->place = i;
    thing(button, L"deeper", bar->thing->kids[0])->place = 2;
    HWND bare = control(main, UIA_ToolBarControlTypeId, L"bare", 0, main->thing);
    bare->thing->className = L"ToolbarWindow32";
    HWND second = control(main, UIA_ToolBarControlTypeId, L"second", 0, main->thing);
    second->thing->className = L"ToolbarWindow32";
    thing(button, L"s1", second->thing)->place = 1;
    thing(button, L"s5", second->thing)->place = 5;
    Thing* drawn = thing(UIA_ToolBarControlTypeId, L"no window", main->thing);
    drawn->className = L"ToolbarWindow32";
    thing(button, L"n1", drawn)->place = 1;
    HWND picture = control(main, UIA_ImageControlTypeId, L"picture", SS_NOTIFY, main->thing), plain = control(main, UIA_ImageControlTypeId, L"plain", 0, main->thing);
    HWND text = control(main, label, L"text", SS_NOTIFY, main->thing), own = control(main, UIA_ImageControlTypeId, L"own", SS_NOTIFY, main->thing);
    picture->thing->className = plain->thing->className = text->thing->className = L"Static";
    CHECK(!own->thing->invoke);
    Reader r(main);
    CHECK(r.whole && std::count_if(r.nodes.begin(), r.nodes.end(), [](const screen::Node& n) { return n.name == L"item"; }) == 1200);
    CHECK(r[L"picture"].clickable && !r[L"plain"].clickable && !r[L"text"].clickable && !r[L"own"].clickable);
    CHECK(r[L"b1"].place == 1 && r[L"b4"].place == 4 && r[L"deeper"].place == 0 && r[L"s1"].place == 1);
    // The first bar answers for two commands, the second is silent.
    bar->places = {{40, 0}, {41, 2}, {43, 4}};
    second->places = {{41, 0}};
    std::vector<screen::Entry> menu(5);
    menu[0].id = 0; menu[1].id = 40; menu[2].id = 41; menu[3].id = 42; menu[4].id = 43;
    second->deaf = true;
    bar->places[0] = 3;
    for (HWND w : {bar, second, bare}) w->asked = 0;
    screen::matchToolbars(r.nodes, menu);
    CHECK(r[L"b1"].command == 40 && r[L"b2"].command == 0 && r[L"b3"].command == 41 && r[L"b4"].command == 0 && r[L"s1"].command == 0 && r[L"s5"].command == 0);
    CHECK(bar->asked == 4 && second->asked == 1 && bare->asked == 0);
    second->deaf = false;
    screen::matchToolbars(r.nodes, menu);
    CHECK(r[L"s1"].command == 41);
}

TEST("a window with too much in it") {
    HWND main = start();
    for (int i = 0; i < 1000; i++) thing(label, L"t", main->thing);
    Reader r(main);
    CHECK(r.whole && r.nodes.size() == 1001);
    thing(label, L"t", main->thing);
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany() && r.nodes.size() == 1001);
    Thing* gone = main->thing->kids[500];
    main->thing->kids.resize(3);        // the same reader once more
    CHECK(r.tree.read(main, r.nodes) && !r.tree.tooMany() && r.nodes.size() == 4);
    desk.focus = main->thing->kids[1];
    CHECK(r.tree.focused(r.nodes) == 2);
    desk.focus = gone;                  // from the first reading, with a place that the list no longer has
    gone->rect.right++;
    CHECK(r.tree.focused(r.nodes) == 4 && r.nodes.size() == 5);
    main = start();
    Thing* deep = main->thing;
    for (int i = 0; i < 60; i++) deep = thing(pane, L"p", deep);
    CHECK(Reader(main).whole);
    thing(pane, L"p", deep);
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany());
    main = start();
    for (int i = 0; i < 7; i++) { Thing* t = thing(pane, L"p", main->thing); for (int k = 0; k < 714; k++) thing(label, L"t", t); }
    r = Reader(main);
    CHECK(!r.whole && r.tree.tooMany() && r.nodes.size() == 5000);
    // Too slow is something else than too much.
    main = start();
    for (int i = 0; i < 100; i++) thing(label, L"t", main->thing);
    desk.slow = 500;
    r = Reader(main);
    CHECK(!r.whole && !r.tree.tooMany() && desk.now > 15000 && desk.now < 18000 && !r.nodes.empty() && desk.silence < 2000);
    main->thing = nullptr;
    CHECK(!r.tree.read(main, r.nodes) && r.nodes.empty());
}

TEST("where the focus is") {
    HWND main = start(), box = control(main, edit, L"box", 0, main->thing);
    Thing* one = thing(button, L"one", main->thing);
    Thing* many = thing(UIA_ListControlTypeId, L"many", main->thing);
    Thing* item = thing(UIA_ListItemControlTypeId, L"item", many);
    Reader r(main);
    const size_t n = r.nodes.size();
    CHECK(r.tree.focused(r.nodes) == -1);
    desk.focus = main->thing;
    CHECK(r.tree.focused(r.nodes) == 0);
    desk.focus = one;
    CHECK(r.tree.focused(r.nodes) == r.find(L"one"));
    desk.focus = item;
    CHECK(r.tree.focused(r.nodes) == r.find(L"item"));
    // An entry that was not on the list stands for the list.
    desk.focus = thing(button, L"in entry", thing(UIA_ListItemControlTypeId, L"new entry", many));
    CHECK(r.tree.focused(r.nodes) == r.find(L"many") && r.nodes.size() == n);
    for (CONTROLTYPEID t : {UIA_TreeControlTypeId, UIA_TreeItemControlTypeId, UIA_DataGridControlTypeId, UIA_TableControlTypeId, UIA_ComboBoxControlTypeId, UIA_EditControlTypeId}) {
        Thing* owner = thing(t, L"owner", main->thing);
        Reader again(main);
        desk.focus = thing(label, L"part " + std::to_wstring(t), owner);
        CHECK(again.tree.focused(again.nodes) == again.find(L"owner"));
        owner->name = L"done";
    }
    // Another element with the same window.
    desk.focus = thing(pane, L"other face", nullptr);
    desk.focus->window = box;
    CHECK(r.tree.focused(r.nodes) == r.find(L"box"));
    // Anything else is added, once.
    Thing* late = desk.focus = thing(button, L"late", thing(pane, L"new area", main->thing));
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1 && r.nodes.back().name == L"late" && r.nodes.back().parent == 0);
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1);
    late->rect.right += 50;
    late->name.clear();
    CHECK(r.tree.focused(r.nodes) == int(n) && r.nodes.size() == n + 1);
    desk.focus = thing(pane, L"other face", nullptr);
    desk.focus->window = main;
    CHECK(r.tree.focused(r.nodes) == 0);
    // Outside of the window.
    desk.focus = thing(button, L"elsewhere", thing(UIA_WindowControlTypeId, L"Other", nullptr));
    CHECK(r.tree.focused(r.nodes) == -2 && r.nodes.size() == n + 1);
}

TEST("places far beyond any screen") {
    // Some programs report them. The difference of two such numbers does not fit into the type that they have.
    const RECT far{2000000000, 2000000000, -2000000000, -2000000000};
    HWND main = start();
    HWND lost = control(main, button, L"lost", 0, nullptr);
    lost->rect = lost->thing->rect = far;
    main->rect = far;
    Reader r(main);
    CHECK(r.whole && r[L"lost"].added && !r[L"lost"].offscreen);
    Thing* again = thing(button, L"lost", main->thing);
    again->className = lost->thing->className;
    again->rect = {-2000000000, -2000000000, 2000000000, 2000000000};
    desk.focus = again;
    CHECK(r.tree.focused(r.nodes) == 2);
    screen::Program p;
    std::string error;
    CHECK(p.start(L"C:\\here\\program.exe", L"program.exe", error) && p.mainWindow() == main);
}
TEST("elements with a new id every time") {
    HWND main = start();
    std::vector<Thing*> all;
    for (int i = 0; i < 3; i++) all.push_back(thing(button, i < 2 ? L"Delete" : L"Copy", main->thing));
    for (Thing* t : all) t->restless = true;
    Reader r(main);
    for (int i = 0; i < 3; i++) { desk.focus = all[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 1); }
    // The page scrolls. "Copy" is still the only one of its kind, "Delete" is not.
    for (Thing* t : all) { t->rect.top -= 7; t->rect.bottom -= 7; t->rect.left += 3; t->rect.right += 3; }
    desk.focus = all[2];
    CHECK(r.tree.focused(r.nodes) == 3);
    desk.focus = all[0];
    CHECK(r.tree.focused(r.nodes) == 4 && r.nodes.size() == 5);
    // Another size, kind, class or id is another control.
    const auto fresh = [&](auto&& change) {
        HWND w = start();
        Thing* t = thing(button, L"Copy", w->thing);
        t->restless = true;
        t->className = L"x";
        t->automationId = L"z";
        Reader now(w);
        t->rect = {50, 50, 50 + t->rect.right - t->rect.left, 50 + t->rect.bottom - t->rect.top};
        change(*t);
        desk.focus = t;
        return now.tree.focused(now.nodes);
    };
    CHECK(fresh([](Thing&) {}) == 1 && fresh([](Thing& t) { t.rect.right++; }) == 2 && fresh([](Thing& t) { t.rect.bottom++; }) == 2 && fresh([](Thing& t) { t.type = pane; }) == 2);
    CHECK(fresh([](Thing& t) { t.className = L"y"; }) == 2 && fresh([](Thing& t) { t.automationId = L"y"; }) == 2 && fresh([](Thing& t) { t.name = L"Cut"; }) == 2);
    // Without a name only the place tells.
    main = start();
    Thing* t = thing(button, L"", main->thing);
    t->restless = true;
    Reader now(main);
    desk.focus = t;
    CHECK(now.tree.focused(now.nodes) == 1);
    t->rect.top--; t->rect.bottom--;
    CHECK(now.tree.focused(now.nodes) == 2);
    // The key behind the name changes with the focus.
    main = start();
    t = thing(button, L"Save Alt+S", main->thing);
    t->accessKey = L"Alt+S";
    t->restless = true;
    Reader old(main);
    t->name = L"Save Enter";
    t->accessKey.clear();
    desk.focus = t;
    CHECK(old.tree.focused(old.nodes) == 1);
    t->name = L"Rave Enter";
    CHECK(old.tree.focused(old.nodes) == 2);
    for (const wchar_t* name : {L"S", L"S Alt+S"}) {
        main = start();
        t = thing(button, name, main->thing);
        t->accessKey = L"Alt+S";
        t->restless = true;
        Reader now2(main);
        t->name = L"S Enter";
        desk.focus = t;
        CHECK(now2.tree.focused(now2.nodes) == 1);
    }
}

TEST("two controls that look the same, where ids stay") {
    // As in a saved walk of a web page: two palettes, one after the other, and both have a button "Orange" of the same size.
    HWND main = start();
    Reader r(main);
    const auto palette = [&](int x) {
        for (const wchar_t* name : {L"Red", L"Orange"}) { Thing* t = thing(button, name, main->thing); t->rect = {x, 180, x + 22, 203}; x += 27; }
        return std::vector<Thing*>(main->thing->kids.end() - 2, main->thing->kids.end());
    };
    const auto first = palette(313);
    for (int i = 0; i < 2; i++) { desk.focus = first[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 1); }
    main->thing->kids.clear();
    const auto second = palette(343);
    for (int i = 0; i < 2; i++) { desk.focus = second[size_t(i)]; CHECK(r.tree.focused(r.nodes) == i + 3); }
    // A control on the list is no other one either.
    main = start();
    thing(button, L"Close", main->thing);
    Reader listed(main);
    desk.focus = thing(button, L"Close", main->thing);
    desk.focus->rect.left += 100;
    desk.focus->rect.right += 100;
    CHECK(listed.tree.focused(listed.nodes) == 2 && listed.tree.focused(listed.nodes) == 2 && listed.nodes.size() == 3);
    // Made anew at the same place, it is the same one.
    desk.focus = thing(button, L"Close", main->thing);
    desk.focus->rect = main->thing->kids[0]->rect;
    CHECK(listed.tree.focused(listed.nodes) == 1 && listed.nodes.size() == 3);
    // Without any id the looks have to do. If nobody answers the second time, nothing speaks for the old one.
    for (bool mute : {false, true}) {
        main = start();
        Thing* t = thing(button, L"Close", main->thing);
        Reader now(main);
        t->rect.left += 100;
        t->rect.right += 100;
        if (mute) t = thing(button, L"Close", main->thing);
        else t->id = 0;
        desk.focus = t;
        if (mute) desk.onAnswer = [] { desk.focus = nullptr; };
        CHECK(now.tree.focused(now.nodes) == (mute ? 2 : 1));
        desk.onAnswer = {};
    }
}

TEST("a control that was made anew somewhere else") {
    // A frame with a bar of three buttons in it. "Copy" gets a new id and stands lower. What else has changed says whether it is still the same one.
    struct Bar { Thing *frame, *bar, *cut, *copy, *paste; };
    const auto build = [](Thing* top, LONG y) {
        Bar b;
        b.frame = thing(pane, L"Frame", top);
        b.bar = thing(pane, L"Bar", b.frame);
        b.bar->className = L"bar";
        for (auto [name, out] : {std::pair{L"Cut", &b.cut}, {L"Copy", &b.copy}, {L"Paste", &b.paste}}) { *out = thing(button, name, b.bar); (*out)->rect = {10, y, 60, y + 20}; }
        return b;
    };
    const auto place = [&](auto&& change) {
        HWND main = start();
        const Bar b = build(main->thing, 40);
        thing(button, L"End", main->thing);
        Reader r(main);
        change(b, r);
        desk.focus->rect = {10, 90, 60, 110};
        const int first = r.tree.focused(r.nodes);
        CHECK(first == r.tree.focused(r.nodes) && (first == r.find(L"Copy")) == (r.nodes.size() == 7));
        return first == r.find(L"Copy");
    };
    const auto anew = [](Thing* t) { t->id += 5000; };
    CHECK(place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); }));
    CHECK(place([&](const Bar& b, Reader&) { for (Thing* t : {b.bar, b.cut, b.copy, b.paste}) anew(t); desk.focus = b.copy; }));
    CHECK(place([&](const Bar& b, Reader&) { for (Thing* t : {b.frame, b.bar, b.cut, b.copy, b.paste}) anew(t); desk.focus = b.copy; }));
    // A second time as well.
    CHECK(place([&](const Bar& b, Reader& r) { anew(desk.focus = b.copy); b.copy->rect.top++; b.copy->rect.bottom++; CHECK(r.tree.focused(r.nodes) == 4); anew(b.copy); }));
    // The list has scrolled by one row, in either direction.
    CHECK(place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.bar->kids.erase(b.bar->kids.begin()); thing(button, L"Print", b.bar); }));
    CHECK(place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.bar->kids.pop_back(); b.bar->kids.insert(b.bar->kids.begin(), thing(button, L"Open", nullptr)); b.bar->kids[0]->parent = b.bar; }));
    CHECK(!place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.bar->kids.erase(b.bar->kids.begin()); b.paste->name = L"Print"; }));
    // Another neighbour before or behind it, or another bar around it.
    CHECK(!place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.cut->name = L"Red"; }));
    CHECK(!place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.paste->name = L"Red"; }));
    CHECK(!place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.paste->type = pane; }));
    CHECK(!place([&](const Bar& b, Reader&) { anew(desk.focus = b.copy); b.paste->automationId = L"x"; }));
    CHECK(!place([&](const Bar& b, Reader&) { anew(b.bar); anew(desk.focus = b.copy); b.bar->className = L"other"; }));
    // The old one is still there, next to it or in a bar of its own.
    CHECK(!place([&](const Bar& b, Reader&) { desk.focus = thing(button, L"Copy", b.bar); }));
    CHECK(!place([&](const Bar& b, Reader&) { desk.focus = build(b.frame->parent, 90).copy; }));
    CHECK(!place([&](const Bar& b, Reader&) { desk.focus = thing(button, L"Copy", b.frame); b.bar->kids.erase(b.bar->kids.begin() + 1); }));
    // Two that look the same all around: nobody can say which one it was.
    {
        HWND w = start();
        build(w->thing, 40);
        const Bar b = build(w->thing, 60);
        Reader r(w);
        for (Thing* t : w->thing->kids) for (Thing* k : {t, t->kids[0], t->kids[0]->kids[0], t->kids[0]->kids[1], t->kids[0]->kids[2]}) anew(k);
        w->thing->kids.erase(w->thing->kids.begin());
        desk.focus = b.copy;
        desk.focus->rect = {10, 90, 60, 110};
        CHECK(r.tree.focused(r.nodes) == 11);
    }
    // In the place of an old one it is that one, whatever its neighbours say now. Not so in a bar that is another one.
    const auto still = [&](auto&& change) { return place([&](const Bar& b, Reader& r) { b.copy->rect = {10, 90, 60, 110}; r = Reader(desk.front); anew(desk.focus = b.copy); change(b); }); };
    CHECK(still([](const Bar& b) { b.cut->name = L"Red"; }) && still([](const Bar& b) { b.bar->kids.pop_back(); }));
    CHECK(!still([&](const Bar& b) { anew(b.bar); b.bar->name = L"Other"; }));
    // Of one that came after the list was read only the place is known.
    HWND main = start();
    Reader r(main);
    desk.focus = build(main->thing, 40).copy;
    CHECK(r.tree.focused(r.nodes) == 1);
    anew(desk.focus);
    CHECK(r.tree.focused(r.nodes) == 1);
    anew(desk.focus);
    desk.focus->rect = {10, 90, 60, 110};
    CHECK(r.tree.focused(r.nodes) == 2);
    CHECK(desk.strings == 0);
}

TEST("a window that names itself although a control has the focus") {
    HWND main = start();
    Thing* outer = thing(pane, L"outer", main->thing);
    Thing* inner = thing(edit, L"inner", outer);
    Reader r(main);
    desk.focus = main->thing;
    CHECK(r.tree.focused(r.nodes) == 0);
    outer->claims = inner->claims = true;
    inner->held = L"four";
    CHECK(r.tree.focused(r.nodes) == 2 && r.tree.focusedTextLength() == 4);
    desk.focus = outer;
    CHECK(r.tree.focused(r.nodes) == 1);
    // A control with a window of its own is believed.
    HWND own = control(main, button, L"own", 0, main->thing);
    desk.focus = own->thing;
    CHECK(r.tree.focused(r.nodes) == 3);
    CHECK(desk.strings == 0);
}

TEST("the length of a text") {
    HWND main = start(), box = control(main, edit, L"box", 0, main->thing);
    Reader r(main);
    CHECK(!r.tree.focusedTextLength());
    desk.focus = thing(button, L"none", main->thing);
    CHECK(!r.tree.focusedTextLength());
    desk.focus = box->thing;
    box->answers[WM_GETTEXTLENGTH] = 9;
    CHECK(r.tree.focusedTextLength() == 9);
    box->thing->held = L"";
    CHECK(r.tree.focusedTextLength() == 0);
    box->thing->held = L"seven!!";
    CHECK(r.tree.focusedTextLength() == 7);
    box->thing->text = L"12345";
    CHECK(r.tree.focusedTextLength() == 5);
    box->thing->text = std::wstring(1000001, L'x');
    CHECK(r.tree.focusedTextLength() == 1000000);
    box->thing->text.reset();
    box->thing->held.reset();
    box->deaf = true;
    CHECK(!r.tree.focusedTextLength());
}

// A dialog out of buttons. A small letter in front of the name: g starts a group, l is a label, h hidden, d disabled, e keeps the arrow keys, t has a Tab stop.
struct Dialog {
    HWND main;
    Reader r;
    static HWND build(const std::vector<std::wstring>& list, const std::wstring& name, const std::wstring& framework) {
        HWND w = start();
        w->thing->className = name;
        w->thing->framework = framework;
        for (const std::wstring& s : list) {
            const size_t at = s.find_first_of(L"ABCDEF");
            const auto has = [&](wchar_t c) { return s.find(c) < at; };
            HWND k = control(w, button, s.substr(at), has(L'g') * WS_GROUP | has(L'd') * WS_DISABLED | has(L't') * WS_TABSTOP, w->thing);
            if (has(L'h')) k->style &= ~LONG_PTR(WS_VISIBLE);
            k->answers[WM_GETDLGCODE] = has(L'l') ? DLGC_STATIC : has(L'e') ? DLGC_WANTARROWS : has(L'a') ? DLGC_WANTALLKEYS : DLGC_BUTTON;
            k->id = int(w->kids.size()) + 100;
        }
        return w;
    }
    explicit Dialog(const std::vector<std::wstring>& list, const std::wstring& name = L"#32770", const std::wstring& framework = L"Win32") : main(build(list, name, framework)), r(main) {}
    // Where the arrow keys lead, "A>B<C": down from A comes B, up from A comes C.
    std::wstring keys() const {
        std::wstring out;
        for (size_t i = 1; i < r.nodes.size(); i++) {
            const screen::Node& n = r.nodes[i];
            out += n.name + (n.down < 0 ? L"-" : r.nodes[size_t(n.down)].name) + (n.up < 0 ? L"-" : r.nodes[size_t(n.up)].name) + L" ";
        }
        return out;
    }
};

TEST("the arrow keys of a dialog") {
    CHECK(Dialog({L"gtA", L"B", L"C", L"gtD", L"E"}).keys() == L"ABC BCA CAB DEE EDD ");
    // The end of the list is no border, so a group without a start goes on at the first control.
    CHECK(Dialog({L"tA", L"B", L"gtC", L"D"}).keys() == L"ABD BCA CDB DAC ");
    CHECK(Dialog({L"gtA", L"hB", L"dC", L"D"}).keys() == L"ADD B-- C-- DAA ");
    CHECK(Dialog({L"gtA", L"lB", L"C"}).keys() == L"A-C BCA CA- ");
    CHECK(Dialog({L"gtA", L"eB", L"C"}).keys() == L"ABC B-- CAB ");
    CHECK(Dialog({L"gtA", L"aB", L"C"}).keys() == L"ABC B-- CAB ");
    CHECK(Dialog({L"A"}).keys() == L"A-- ");
    // Where every control has a Tab stop nobody is asked.
    CHECK(Dialog({L"tA", L"tB"}).keys() == L"A-- B-- ");
    for (const auto& [name, framework, one] : std::vector<std::tuple<std::wstring, std::wstring, bool>>{{L"Any", L"WinForm", true}, {L"Window", L"Win32", true}, {L"TForm", L"Win32", true}, {L"Tform", L"Win32", false}, {L"T", L"Win32", false}, {L"XForm", L"Win32", false}}) {
        const Dialog d({L"gtA", L"B", L"gC", L"lD", L"E"}, name, framework);
        CHECK((d.keys() == L"ABE BCA CEB DEC EAC ") == one);
    }
}

TEST("a dialog in front of the window has other programs next to it") {
    HWND main = start(), other = window(L"Other", nullptr), dialog = window(L"Dialog", nullptr);
    other->process = 20;
    dialog->thing = thing(UIA_WindowControlTypeId, L"Dialog", main->thing); // UI Automation lists it under the window
    dialog->thing->window = dialog;
    HWND a = control(dialog, button, L"A", WS_TABSTOP, dialog->thing), b = control(dialog, button, L"B", 0, dialog->thing);
    a->answers[WM_GETDLGCODE] = b->answers[WM_GETDLGCODE] = DLGC_BUTTON;
    const Reader r(main);
    CHECK(other->asked == 0 && main->asked == 0);
    CHECK(r[L"Dialog"].down == -1 && r[L"A"].down == r.find(L"B") && r[L"B"].up == r.find(L"A"));
}

TEST("Enter and Esc in a dialog") {
    const auto keys = [](const std::wstring& name, DWORD_PTR usual, auto&& change) {
        HWND main = start();
        main->thing->className = name;
        main->answers[DM_GETDEFID] = usual;
        for (int i = 1; i < 4; i++) {
            HWND k = control(main, button, L"b" + std::to_wstring(i), 0, main->thing);
            k->id = i;
            k->answers[WM_GETDLGCODE] = DLGC_BUTTON;
        }
        change(main);
        const Reader r(main);
        return r[L"b1"].shortcut + L"," + r[L"b2"].shortcut + L"," + r[L"b3"].shortcut;
    };
    const auto nothing = [](HWND) {};
    const DWORD_PTR has = DWORD_PTR(DC_HASDEFID) << 16;
    CHECK(keys(L"#32770", has | 1, nothing) == L"Enter,Esc," && keys(L"#32770", has | 2, nothing) == L",Enter," && keys(L"#32770", 1, nothing) == L",Esc," && keys(L"Main", has | 1, nothing) == L",,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[0]->style |= WS_TABSTOP; }) == L",Esc,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[0]->thing->shortcut = L"F5"; }) == L"F5,Esc,");
    CHECK(keys(L"#32770", has | 1, [](HWND w) { w->kids[1]->answers[WM_GETDLGCODE] = DLGC_STATIC; }) == L"Enter,,");
    CHECK(keys(L"#32770", has | 3, [](HWND w) { w->kids[2]->deaf = true; }) == L",Esc,");
    // A button inside another window of the dialog is not meant.
    CHECK(keys(L"#32770", has | 1, [](HWND w) {
        HWND area = control(w, pane, L"area", 0, w->thing), b = w->kids[0];
        w->kids.erase(w->kids.begin());
        area->kids.push_back(b);
        b->parent = area;
    }) == L",Esc,");
}

TEST("the menu bar") {
    HWND main = start();
    CHECK(screen::menuOf(main).empty());
    const auto menu = [] { return &desk.menus.emplace_back(); };
    HMENU bar = main->menu = menu(), file = menu(), recent = menu(), deep = menu(), quiet = menu();
    bar->lines = {{L"&File", 0, file}, {L"E&xit", 5}, {L"Tools", 0, quiet}, {L"", 0, deep}};
    file->lines = {{L"&Open...\tCtrl+O", 10}, {L"", 0, nullptr, MF_SEPARATOR}, {L"R&ecent", 0, recent}, {L"Copy && &paste", 11}, {L"", 12}, {L"&Same", 13}, {L"&same", 14}, {L"End&", 0x10000}, {L"&A&B", 0xFFFF}};
    recent->lines = {{L"&1 a.txt", 20}, {L"b.txt", 21}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}, {L"", 0, nullptr, 0}};
    quiet->lines = {{L"&Options", 30}};
    deep->lines = {{L"never", 40}};
    const auto m = screen::menuOf(main);
    std::wstring all;
    for (const screen::Entry& e : m) all += e.path + L"|" + e.name + L"|" + e.keys + L"|" + e.shortcut + L"|" + std::to_wstring(e.id) + L"\n";
    CHECK(all == L"File > Open...|Open...|Alt+F O|Ctrl+O|10\nFile > Recent > 1 a.txt|1 a.txt|Alt+F E 1||20\nFile > Recent > b.txt|b.txt|||21\n"
                 L"File > Recent > entry 3||||0\nFile > Recent > entry 4||||0\nFile > Recent > entry 5||||0\nFile > Recent > entry 6||||0\nFile > Recent > entry 7||||0\nFile > Recent > entry 8||||0\n"
                 L"File > Copy & paste|Copy & paste|Alt+F P||11\nFile > entry 5||||12\nFile > Same|Same|||13\nFile > same|same|||14\nFile > End&|End&|||0\nFile > AB|AB|Alt+F A||65535\n"
                 L"Exit|Exit|Alt+X||5\nTools > Options|Options|||30\n");
    main->style |= WS_CHILD;            // then the place of the menu holds a number
    CHECK(screen::menuOf(main).empty());
    // Seven levels, 500 entries in one menu, 3000 at all.
    main = start();
    HMENU at = main->menu = menu();
    for (int i = 0; i < 8; i++) { HMENU next = menu(); at->lines = {{L"x", UINT(i + 1)}, {L"m", 0, next}}; at = next; }
    CHECK(screen::menuOf(main).size() == 7);
    main->menu = menu();
    for (int i = 0; i < 8; i++) { HMENU next = menu(); next->lines.assign(501, {L"x", 1}); main->menu->lines.push_back({L"m", 0, next}); }
    CHECK(screen::menuOf(main).size() == 3000);
    main->menu->lines.resize(1);
    CHECK(screen::menuOf(main).size() == 500);
}

TEST("the button to press by its name") {
    HWND main = start();
    Reader r(main);
    const auto add = [&](CONTROLTYPEID t, Thing* parent) { Thing* b = thing(t, L"Skip", parent); b->invoke = true; return b; };
    CHECK(r.tree.press(main, L"Skip") == 0);
    Thing* text = add(label, main->thing);
    Thing* off = add(button, main->thing);
    off->enabled = false;
    Thing* hidden = add(button, main->thing);
    hidden->offscreen = true;
    Thing* frame = add(button, thing(UIA_TitleBarControlTypeId, L"bar", main->thing));
    Thing* corner = add(button, main->thing);
    corner->className = L"WinCaptionButton";
    CHECK(r.tree.press(main, L"Skip") == 0);
    Thing* one = add(UIA_HyperlinkControlTypeId, thing(pane, L"p", main->thing));
    CHECK(r.tree.press(main, L"Skip") == 1 && one->pressed == 1 && r.tree.press(main, L"skip") == 0);
    Thing* two = add(UIA_SplitButtonControlTypeId, main->thing);
    CHECK(r.tree.press(main, L"Skip") == -1 && one->pressed == 1 && two->pressed == 0);
    // The one in a dialog inside the window comes first.
    Thing* dialog = thing(UIA_WindowControlTypeId, L"Welcome", main->thing);
    Thing* three = add(button, thing(pane, L"p", dialog));
    CHECK(r.tree.press(main, L"Skip") == 1 && three->pressed == 1 && one->pressed == 1);
    three->refuses = true;
    CHECK(r.tree.press(main, L"Skip") == -1 && three->pressed == 2);
    three->invoke = false;
    CHECK(r.tree.press(main, L"Skip") == -1);
    add(button, dialog);
    CHECK(r.tree.press(main, L"Skip") == -1);
    CHECK(text->pressed + off->pressed + hidden->pressed + frame->pressed + corner->pressed == 0);
    main->open = false;
    CHECK(r.tree.press(main, L"Skip") == 0 && desk.strings == 0);
}

TEST("keys go down in order and come up the other way round") {
    start();
    screen::press({VK_CONTROL, VK_SHIFT, VK_LEFT});
    std::vector<std::pair<int, int>> seen;
    for (const INPUT& i : desk.keys) { CHECK(i.type == INPUT_KEYBOARD && i.ki.wScan == i.ki.wVk + 100); seen.push_back({i.ki.wVk, i.ki.dwFlags}); }
    const std::vector<std::pair<int, int>> wanted{{VK_CONTROL, 0}, {VK_SHIFT, 0}, {VK_LEFT, 1}, {VK_LEFT, 3}, {VK_SHIFT, 2}, {VK_CONTROL, 2}};
    CHECK(seen == wanted);
    CHECK(desk.sent.size() == 2 && desk.sent[1] - desk.sent[0] == 60);
    for (WORD k : {VK_RIGHT, VK_UP, VK_DOWN}) { desk.keys.clear(); screen::press({k}); CHECK(desk.keys.size() == 2 && desk.keys[0].ki.dwFlags == 1 && desk.keys[1].ki.dwFlags == 3); }
}

TEST("nobody who ends it early finds a key held down") {
    // In a process of its own, because no key is pressed after that.
    const pid_t child = fork();
    if (!child) {
        start();
        const auto ups = [] { std::vector<WORD> v; for (const INPUT& i : desk.keys) if (i.ki.dwFlags & KEYEVENTF_KEYUP) v.push_back(i.ki.wVk); return v; };
        // Two keys are down, and the end comes before they are up again.
desk.onSleep = [] { screen::letGo(); };
        screen::press({VK_CONTROL, VK_TAB});
        const bool once = desk.keys.size() == 4 && ups() == std::vector<WORD>{VK_TAB, VK_CONTROL};
        screen::press({VK_TAB});
        screen::letGo();
        _exit(once && desk.keys.size() == 4 ? 0 : 1);
    }
    int status = -1;
    CHECK(child > 0 && waitpid(child, &status, 0) == child && status == 0);
}

TEST("which file a name stands for") {
    start();
    desk.files = {L"C:\\here\\mine.exe", L"C:\\here\\both.exe", L"C:\\here\\bin\\deep.exe", L"C:\\here\\go.bat", L"C:\\here\\bare", L"C:\\here\\my.tool.exe", L"C:\\here\\on.exe",
                  L"C:\\windows\\system32\\both.exe", L"C:\\windows\\system32\\sys.exe", L"C:\\windows\\win.exe", L"D:\\one\\tool.exe", L"D:\\two\\tool.exe", L"D:\\two\\last.exe", L"\\\\server\\share\\far.exe", L"C:\\windows\\system32\\on"};
    desk.folders = {L"C:\\here\\bin", L"C:\\here\\folder.exe", L"C:\\here"};
    desk.path = L".;;bin;\"D:\\one\";D:/two;\\\\server\\share";
    std::wstring other;
    const auto at = [&](const wchar_t* name) { const std::wstring f = screen::findProgram(name, other); return f + (other.empty() ? L"" : L"?" + other); };
    CHECK(at(L"mine") == L"C:\\here\\mine.exe" && at(L"mine.exe") == L"C:\\here\\mine.exe" && at(L"go.bat") == L"C:\\here\\go.bat" && at(L"my.tool") == L"C:\\here\\my.tool.exe" && at(L"bare") == L"C:\\here\\bare");
    // Two with one name. Nobody but the user knows which is meant.
    CHECK(at(L"both") == L"?C:\\Windows\\system32\\both.exe" && at(L"BOTH.EXE") == L"?C:\\Windows\\system32\\BOTH.EXE" && at(L"on") == L"?C:\\Windows\\system32\\on");
    CHECK(at(L".\\both.exe") == L"C:\\here\\both.exe" && at(L"./both") == L"C:\\here\\both.exe" && at(L"bin\\deep") == L"C:\\here\\bin\\deep.exe" && at(L"C:\\Windows\\win.exe") == L"C:\\Windows\\win.exe");
    CHECK(at(L"sys") == L"C:\\Windows\\system32\\sys.exe" && at(L"win") == L"C:\\Windows\\win.exe" && at(L"tool") == L"D:\\one\\tool.exe" && at(L"last") == L"D:/two\\last.exe");
    // "." and "bin" in PATH are no places of their own.
    CHECK(at(L"deep") == L"" && at(L"folder") == L"" && at(L"folder.exe") == L"" && at(L"") == L"" && at(L"bin") == L"" && at(L"none") == L"" && at(L"C:\\none.exe") == L"");
    // The current folder may stand in PATH as well, that is one program and not two.
    desk.path = L"c:\\HERE;D:\\one";
    CHECK(at(L"mine") == L"C:\\here\\mine.exe");
    desk.path = L"";
    CHECK(at(L"tool") == L"" && at(L"sys") == L"C:\\Windows\\system32\\sys.exe");
}

TEST("the program, its windows and its rights") {
    HWND main = start();
    {
        screen::Program p;
        std::string error;
        CHECK(p.start(L"C:\\a.exe", L"a.exe \"b c\"", error) && error.empty() && desk.line == L"a.exe \"b c\"" && desk.file == L"C:\\a.exe" && desk.resumed && !p.missing());
        HWND big = window(L"Big", nullptr), other = window(L"Other", nullptr), far = window(L"Far", nullptr);
        big->rect = {0, 0, 401, 300};
        far->rect = {3000, 2000, 3300, 2300};
        other->rect = {0, 0, 100000, 100000}; // more than fits into 32 bits
        other->process = 20;
        desk.processes[20].inJob = false;
        CHECK(p.owns(main) && !p.owns(other) && !p.owns(nullptr) && p.mainWindow() == big);
        desk.processes[20].opens = false;
        CHECK(!p.owns(other));
        desk.processes[20] = {};
        CHECK(p.mainWindow() == other);
        other->style = 0;
        CHECK(p.mainWindow() == big);
        big->minimized = true;
        CHECK(p.mainWindow() == main);
        main->rect = {5, 5, 5, 50};
        CHECK(p.mainWindow() == far);
        far->open = false;
        CHECK(p.mainWindow() == nullptr && !desk.killed);
        // Ending takes a moment, and the next start of the same program is not to meet the last one.
        desk.dying = 3;
        p.stop();
        CHECK(desk.killed && desk.dying == 0);
        // One that Windows cannot end is not waited for without an end.
        desk.dying = 1000000;
        const ULONGLONG from = desk.now;
        p.stop();
        CHECK(desk.now - from >= 4000 && desk.now - from <= 6000);
        desk.dying = 0;
        desk.killed = false;
    }
    CHECK(desk.killed && clean());
    const auto tried = [](DWORD error, bool job, bool joins) {
        start();
        desk.error = error;
        desk.job = job;
        desk.joins = joins;
        std::string why;
        { screen::Program p; CHECK(!p.start(L"C:\\x", L"x", why)); why += p.missing() ? ", missing" : ""; p.stop(); }
        CHECK(clean() && !desk.resumed);
        return why;
    };
    CHECK(tried(2, true, true) == "the program did not start (Windows error 2), missing" && tried(3, true, true) == "the program did not start (Windows error 3), missing");
    CHECK(tried(5, true, true) == "the program did not start (Windows error 5)" && tried(740, true, true) == "the program asks for administrator rights");
    CHECK(tried(0, false, true) == "could not prepare a job for the program" && tried(0, true, false) == "could not put the program into a job" && desk.ended);

    main = start();
    CHECK(!screen::elevatedAbove(main));
    desk.processes[10].level = 0x3000;
    CHECK(screen::elevatedAbove(main));
    desk.processes[1].level = 0x3000;
    CHECK(!screen::elevatedAbove(main));
    desk.processes[10].tells = false;
    CHECK(screen::elevatedAbove(main));
    desk.processes[10].opens = false;
    CHECK(screen::elevatedAbove(main) && clean());
    main->open = false;
    CHECK(screen::elevatedAbove(main));
}

TEST("windows in front and behind") {
    HWND main = start(), dialog = window(L"Dialog", nullptr);
    CHECK(screen::bringToFront(main) && desk.now == 1000);
    CHECK(screen::bringToFront(dialog) && desk.front == dialog && desk.now == 1100);
    desk.asks = [](HWND) { return 0; };
    CHECK(!screen::bringToFront(main) && desk.now == 2100 && desk.front == dialog);
    CHECK(!screen::leaveAndReturn(main));
    // Our own small window takes the front for a moment. It has to get there, and yours has to come back.
    desk.front = main;
    for (int yes : {1, 2, 0}) for (int back : {1, 0}) {
        desk.asks = [&](HWND w) { return w == main ? back : yes; };
        const ULONGLONG begin = desk.now;
        const bool done = screen::leaveAndReturn(main);
        HWND own = desk.top.back();
        CHECK(done == (yes == 1 && back == 1) && !own->open && own->process == 1 && own->style == LONG_PTR(WS_POPUP | WS_VISIBLE | WS_BORDER) && desk.now - begin >= 600);
        desk.front = main;
    }

    CHECK(screen::dialogOf(main) == main);
    main->popup = dialog;
    CHECK(screen::dialogOf(main) == main);
    main->style |= WS_DISABLED;
    CHECK(screen::dialogOf(main) == dialog);
    dialog->style |= WS_DISABLED;
    CHECK(screen::dialogOf(main) == main);
    dialog->style = 0;
    CHECK(screen::dialogOf(main) == main);
    main->popup = nullptr;
    CHECK(screen::dialogOf(main) == main);

    CHECK(screen::titleOf(main) == "Main");
    main->title.assign(300, L'x');
    CHECK(screen::titleOf(main).size() == 199);
    main->deaf = true;
    CHECK(screen::titleOf(main).empty());
}

#include "menukeys.cpp"

TEST("the helper of the field run presses only letters that a menu has") {
    HWND main = start(), open = window(L"#32768", nullptr);
    open->rect = {0, 0, 50, 50};
    Thing* bar = thing(UIA_MenuBarControlTypeId, L"Menu", main->thing);
    thing(UIA_MenuItemControlTypeId, L"Öffnen", bar)->accessKey = L"Alt+Ö"; // no key for it, and none made of "Alt"
    thing(UIA_MenuItemControlTypeId, L"Datei", bar)->accessKey = L"Alt+D";
    open->thing = thing(UIA_MenuControlTypeId, L"Datei", nullptr);
    thing(UIA_MenuItemControlTypeId, L"Options...", open->thing)->accessKey = L"O";
    std::wstring words[] = {L"menukeys", L"0", L"program.exe"};
    wchar_t* list[] = {words[0].data(), words[1].data(), words[2].data()};
    CHECK(wmain(3, list) == 0 && desk.line == L"\"program.exe\"" && clean());
    std::vector<WORD> down;
    for (const INPUT& i : desk.keys) if (!(i.ki.dwFlags & KEYEVENTF_KEYUP)) down.push_back(i.ki.wVk);
    CHECK((down == std::vector<WORD>{VK_MENU, 'D', VK_MENU}));
}

TEST("where the focus is now") {
    HWND main = start();
    Thing* t = thing(button, L"moves", main->thing);
    t->rect = {10, 20, 60, 40};
    Reader r(main);
    desk.focus = nullptr;
    CHECK(!r.tree.focusedRect());
    desk.focus = t;
    t->rect = {10, 50, 60, 70};
    const auto now = r.tree.focusedRect();
    CHECK(now && now->top == 50 && now->right == 60);
    for (RECT none : {RECT{10, 20, 10, 40}, RECT{10, 20, 60, 20}, RECT{60, 20, 10, 40}}) { t->rect = none; CHECK(!r.tree.focusedRect()); }
}

TEST("a control that can be seen") {
    HWND main = start();
    main->rect = {100, 100, 300, 200};
    CHECK(screen::inSight(main, {100, 100, 300, 200}) && screen::inSight(main, {150, 120, 153, 123}));
    for (RECT r : {RECT{99, 120, 140, 140}, RECT{120, 99, 140, 140}, RECT{120, 120, 301, 140}, RECT{120, 120, 140, 201}, RECT{120, 120, 122, 140}, RECT{120, 120, 140, 122}}) CHECK(!screen::inSight(main, r));
    // A child window belongs to it, and a window on top hides a control if it covers the middle or a corner.
    HWND other = window(L"Other", nullptr);
    desk.top = {other, main};
    for (RECT r : {RECT{110, 110, 130, 130}, RECT{190, 110, 230, 130}, RECT{110, 150, 130, 190}, RECT{190, 150, 230, 190}, RECT{150, 135, 170, 155}}) { other->rect = r; CHECK(!screen::inSight(main, {120, 120, 200, 170})); }
    other->rect = {210, 120, 230, 170};
    CHECK(screen::inSight(main, {120, 120, 200, 170}));
    main->open = false;
    CHECK(!screen::inSight(main, {120, 120, 200, 170}));
}
