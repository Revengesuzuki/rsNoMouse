// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "model.h"

namespace nomouse {

enum class End { Running, Round, Stuck, NoFocus, Menu, Away, Limit };

struct Pass {                        // one direction
    End end = End::Running;
    std::vector<int> stops;          // in order, each once
    size_t loopFrom = 0;             // first stop the round came back to
    int stuckOn = -1;
};

struct Walk {
    Pass forward, back;
    Key next = Key::Tab;             // what to press now, None when finished
    std::vector<bool> reached;       // per element
    std::vector<std::pair<int, Key>> leftWith;  // Tab did not leave this one, the other key did
    bool strange = false;            // focus went somewhere the element list does not know
    bool late = false;               // a control got focus that the first reading had missed
    bool conflict = false;           // UI Automation and Win32 named unrelated controls
    int typed = 0;                   // Tab presses that changed the text of the control we got stuck on
    int silent = 0;                  // Tab presses there that did not
    int drawn = 0;                   // Tab presses that left the focus in place but changed the picture
    int still = 0;                   // Tab presses that changed neither
    int unseen = 0;                  // stops on something that is only known as the window itself, in one round of Tab
    int lost = 0;                    // keys in a row at the end that brought the focus to no control
};

constexpr int maxSteps = 600;
constexpr int maxUnseen = 20;        // keys in a row on the window itself, once a control had the focus
constexpr int maxInside = 30;        // Tab presses in an area that seems to move the focus itself

// Replays the steps so far. The recorder asks it for the next key, the judge for the outcome.
Walk follow(const Recording& r);

int focusOf(const Recording& r, const Step& s);
bool isInside(const Recording& r, int child, int ancestor);

}
