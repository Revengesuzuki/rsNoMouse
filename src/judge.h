// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "model.h"
#include "walk.h"

namespace nomouse {

enum class Verdict {
    Unreachable,     // the walk went all the way round without it, and the control itself cannot take focus
    Trap,            // no key we send gets out, and the control swallowed Tab without using it
    NoName,          // had focus, says nothing to a screen reader
    Unsure,          // only one of the two pieces of evidence, or a likely other way
    OtherKey,        // an access key or shortcut is declared; it was not tried
    ArrowKeys,       // inside a group that Tab enters once; arrows were not tried
    NotChecked       // the walk could not tell
};
std::string_view verdictName(Verdict v);
inline bool isFault(Verdict v) { return v == Verdict::Unreachable || v == Verdict::Trap || v == Verdict::NoName; }

// From here on a window counts as not fully checked.
constexpr int maxUnexplained = 50;

struct Finding {
    Verdict verdict;
    int element = -1;
    int count = 1;                       // controls folded into this line
    std::string what;                    // Button "Reset"
    std::string where;                   // Window "Settings" > Group "Colors"
    std::string why;
};

struct Report {
    std::vector<Finding> findings;       // faults first
    Walk walk;
    int controls = 0;                    // interactive controls that were judged
    int focused = 0;                     // of those, how many got focus
    int unexplained = -1;                // percent of the drawn window that no element accounts for, -1 unknown
    bool complete = false;               // both directions finished and could be read
    int count(Verdict v) const;
    // 1 a fault was found, 2 nothing found but something could not be checked, 0 otherwise
    int exitCode() const;
};

Report judge(const Recording& r);

}
