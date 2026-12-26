// SPDX-License-Identifier: GPL-3.0-or-later
#include "walk.h"

#include <algorithm>
#include <stdexcept>

namespace nomouse {

bool isInside(const Recording& r, int child, int ancestor) {
    // Parents come first in the list, so there is nothing to find above the ancestor.
    while (child > ancestor) child = r.elements[size_t(child)].parent;
    return child == ancestor && child >= 0;
}

int focusOf(const Recording& r, const Step& s) {
    if (s.uia > 0) return s.uia;
    // Some WinForms controls take the focus without telling UI Automation.
    if (s.win32 > 0) return s.win32;
    return r.elements.size() == 1 ? 0 : -1;
}

Walk follow(const Recording& r) {
    Walk w;
    w.reached.assign(r.elements.size(), false);
    int here = focusOf(r, r.start);
    int same = 0;
    int& lost = w.lost;
    bool any = false;                                                // a key has brought the focus to a control
    size_t used = 0;

    auto look = [&](const Step& s) {
        w.strange |= s.strange;
        if (s.uia > 0 && s.win32 > 0 && !isInside(r, s.uia, s.win32) && !isInside(r, s.win32, s.uia)) w.conflict = true;
        int f = focusOf(r, s);
        if (f >= 0) { w.reached[f] = true; w.late |= r.elements[f].late && r.elements[f].rect.w > 0 && r.elements[f].rect.h > 0; }
        return f;
    };
    look(r.start);

    auto pass = [&](Pass& p, Key key) {
        // Focus before the first Tab may be on something that is no Tab stop, so it is not a stop yet.
        Key now = key;
        bool freed = false;
        same = lost = 0;
        for (;;) {
            if (used == r.steps.size()) { w.next = now; return false; }
            if (used >= size_t(maxSteps)) { p.end = End::Limit; return true; }
            const Step& s = r.steps[used++];
            if (s.key != now) throw std::runtime_error("recording: step " + std::to_string(used) + " has the wrong key");
            if (s.away) { p.end = End::Away; return true; }
            if (s.menu) { p.end = End::Menu; return true; }
            int f = look(s);
            if (s.drawn) (*s.drawn ? w.drawn : w.still)++;
            if (f < 0) {
                if (now != key) now = key;
                if (&p == &w.forward && !s.strange && (s.uia == 0 || s.win32 == 0)) w.unseen++;
                if (++lost >= (any ? maxUnseen : 3)) { p.end = End::NoFocus; return true; }
                continue;
            }
            lost = 0;
            any = true;
            if (f == here) {
                if (now == key) {
                    if (s.typed) (*s.typed ? w.typed : w.silent)++;
                    if (std::find(p.stops.begin(), p.stops.end(), f) == p.stops.end()) p.stops.push_back(f);
                    // Tab changes the picture and types nothing: the area moves the focus between its own parts.
                    bool inside = s.drawn.value_or(false) && s.typed.value_or(1) == 0;
                    if (++same < (inside ? maxInside : 2)) continue;
                    if (&p == &w.back && w.forward.end == End::Stuck && w.forward.stuckOn == f) { p.end = End::Stuck; p.stuckOn = f; return true; }
                    if (freed) { p.end = End::Stuck; p.stuckOn = f; return true; }
                    now = Key::CtrlTab;
                } else if (now == Key::CtrlTab && !r.leave.empty()) now = Key::Leave;
                else if (now == Key::Leave && !freed) { freed = true; same = 1; now = key; }     // some editors let Tab go from now on
                else { p.end = End::Stuck; p.stuckOn = f; return true; }
                continue;
            }
            if (now != key || freed) { w.leftWith.push_back({here, now != key ? now : Key::Leave}); w.typed = w.silent = 0; now = key; }
            freed = false;
            same = 0;
            here = f;
            auto seen = std::find(p.stops.begin(), p.stops.end(), f);
            if (seen != p.stops.end()) { p.loopFrom = size_t(seen - p.stops.begin()); p.end = End::Round; return true; }
            p.stops.push_back(f);
        }
    };

    if (!pass(w.forward, Key::Tab)) return w;
    if (w.forward.end == End::Round || w.forward.end == End::Stuck) if (!pass(w.back, Key::ShiftTab)) return w;
    w.next = Key::None;
    return w;
}

}
