// SPDX-License-Identifier: GPL-3.0-or-later
// A pretend window. It answers the keys the walk asks for, so the walk and the judge run for real.
#pragma once
#include "../src/judge.h"

#include <algorithm>
#include <map>
#include <set>

struct FakeWindow {
    nomouse::Recording r;
    std::vector<int> order;                       // Tab order
    std::set<int> swallows;                       // keeps the focus whatever we press
    std::map<int, nomouse::Key> leaves;           // keeps Tab, but this key gets out
    std::map<int, int> inside;                    // draws its own parts, this many Tabs until the focus leaves
    std::set<int> opens, freed;                   // lets Tab go once the keys of the user came
    std::set<int> types;                          // Tab types a character here
    std::set<int> silentUia;                      // UI Automation says nothing about the focus here
    std::map<int, int> win32Says;                 // Win32 names another control
    std::map<int, int> jump, jumpBack;            // Tab or Shift+Tab goes here instead
    bool watched = false;                         // the pictures before and after each key were compared
    std::set<int> plain;                          // nothing shows the focus here
    int now = -1, menuAt = -1, awayAt = -1, strangeAt = -1;

    explicit FakeWindow(std::string title = "Settings") {
        r.title = std::move(title);
        r.window = {0, 0, 1000, 800};
        nomouse::Element w;
        w.type = nomouse::Type::Window;
        w.name = r.title;
        w.rect = r.window;
        r.elements.push_back(w);
    }
    // Controls get their own place from top to bottom unless the test moves them.
    int add(nomouse::Type t, std::string name, int parent = 0) {
        nomouse::Element e;
        e.parent = parent;
        e.type = t;
        e.name = std::move(name);
        e.focusable = true;
        e.clickable = t == nomouse::Type::Button;
        e.rect = {20, 60 + 30 * int(r.elements.size() % 24), 120, 24};
        r.elements.push_back(e);
        return int(r.elements.size()) - 1;
    }
    int stop(nomouse::Type t, std::string name, int parent = 0) { int i = add(t, std::move(name), parent); order.push_back(i); return i; }
    int dead(nomouse::Type t, std::string name, int parent = 0) { int i = add(t, std::move(name), parent); r.elements[i].focusable = false; return i; }
    nomouse::Element& operator[](int i) { return r.elements[size_t(i)]; }

    // Something is drawn on every control, and the pictures before and after each key are compared.
    void paint() {
        r.picture = {0, 0, 125, 100, std::vector<bool>(12500)};
        for (size_t i = 0; i < r.picture.busy.size(); i++) for (size_t k = 1; k < r.elements.size(); k++) if (r.elements[k].rect.touches({int(i) % 125 * 8, int(i) / 125 * 8, 8, 8})) r.picture.busy[i] = true;
        watched = true;
    }
    nomouse::Step see(nomouse::Key k) const {
        nomouse::Step s;
        s.key = k;
        if (now >= 0) {
            s.uia = silentUia.count(now) ? -1 : now;
            auto w = win32Says.find(now);
            s.win32 = w != win32Says.end() ? w->second : silentUia.count(now) ? now : -1;
        }
        return s;
    }
    nomouse::Report run() {
        using nomouse::Key;
        r.steps.clear();
        r.start = see(Key::None);
        int spent = 0;
        freed.clear();
        for (;;) {
            Key k = nomouse::follow(r).next;
            if (k == Key::None) break;
            int before = now;
            bool held = swallows.count(now) || (leaves.count(now) && leaves[now] != k);
            bool moves = inside.count(now) && k != Key::CtrlTab && ++spent < inside[now];
            held |= moves || (inside.count(now) && k == Key::CtrlTab);
            if (!held) spent = 0;
            if (k == Key::Leave && opens.count(now)) freed.insert(now);
            if (freed.count(now)) held = k == Key::Leave || k == Key::CtrlTab;
            bool plainTab = k == Key::Tab || k == Key::ShiftTab || (leaves.count(now) && leaves[now] == k);
            if (!held && plainTab && !order.empty()) {
                auto at = std::find(order.begin(), order.end(), now);
                size_t n = order.size();
                if (k != Key::ShiftTab && jump.count(now)) now = jump[now];
                else if (k == Key::ShiftTab && jumpBack.count(now)) now = jumpBack[now];
                else if (at == order.end()) now = k == Key::ShiftTab ? order.back() : order.front();
                else now = order[(size_t(at - order.begin()) + (k == Key::ShiftTab ? n - 1 : 1)) % n];
            }
            nomouse::Step s = see(k);
            if (now == before && now >= 0) s.typed = types.count(now) && k == Key::Tab ? 1 : 0;
            if (now == before && moves) s.drawn = true;
            int count = int(r.steps.size());
            if (watched && count > 0 && now != before && now > 0 && before > 0) {
                s.came = plain.count(now) ? 0 : 9;
                s.went = plain.count(before) ? 0 : 9;
            }
            s.menu = count == menuAt;
            s.away = count == awayAt;
            s.strange = count == strangeAt;
            r.steps.push_back(s);
        }
        // Every pretend window also goes through the file format.
        r = nomouse::readRecording(nomouse::writeRecording(r));
        return nomouse::judge(r);
    }
};
