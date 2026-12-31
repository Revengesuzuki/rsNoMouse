// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "walk.h"

namespace nomouse {

// Tab passes some stops by and comes back to them later.
struct Jump {
    std::vector<int> passed;         // the stops that were passed by, in the order of Tab
    int from = -1, to = -1;          // it went from here to there, and "passed" lies between the two
    int group = -1;                  // or it left this group and came back
    bool guest = false;              // "passed" does not belong to the group, and Tab went there from the middle of it
};

// The stops of one round of Tab, from the first one of the walk on. Empty if Tab and Shift+Tab did not go the same way round.
std::vector<int> tabRound(const Recording& r, const Walk& w);

std::vector<Jump> findJumps(const Recording& r, const std::vector<int>& round);

}
