// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "model.h"
#include "walk.h"

namespace nomouse {

enum class Verdict {
    Unreachable,     // the walk went all the way round without it, and the control itself cannot take focus. Counts only with strict
    Trap,            // no key we send gets out, and the control swallowed Tab without using it
    NoName,          // had focus, says nothing to a screen reader
    NoSign,          // had focus, and nothing in the window showed it
    Unsure,          // only one of the two pieces of evidence, or a likely other way
    OutOfOrder,      // Tab passed it by and came back to it later
    OtherKey,        // an access key or shortcut is declared; it was not tried
    ArrowKeys,       // inside a group that Tab enters once; arrows were not tried
    Accepted,        // a fault that is on the list of accepted ones
    NotChecked       // the walk could not tell
};
std::string_view verdictName(Verdict v);
// The four that have all of their evidence. They get room in the report and a red frame, and somebody can accept them.
inline bool isFault(Verdict v) { return v == Verdict::Unreachable || v == Verdict::Trap || v == Verdict::NoName || v == Verdict::NoSign; }

// From here on a window counts as not fully checked.
constexpr int maxUnexplained = 55;

struct Finding {
    Verdict verdict;
    int element = -1;
    int count = 1;                       // controls folded into this line
    std::string what;                    // Button "Reset"
    std::string where;                   // Window "Settings" > Group "Colors"
    std::string why;
    std::optional<Verdict> was = {};     // the verdict before it was accepted
    std::string reason = {};             // and why somebody did
    int mark = 0;                        // its number in the picture, 0 without one
    std::vector<int> also = {};          // more elements with the same doubt, or the ones in a toolbar
};
void sortFindings(std::vector<Finding>& list);   // faults first
std::string describe(const Element& e);          // Button "Reset"

struct Report {
    std::vector<Finding> findings;       // faults first
    Walk walk;
    int controls = 0;                    // interactive controls that were judged
    int focused = 0;                     // of those, how many got focus
    int unexplained = -1;                // percent of the drawn window that no element accounts for, -1 unknown
    std::vector<int> order;              // the stops of one round of Tab, empty when there was no such round
    std::vector<std::string> idle;       // accepted findings for this window that did not come up
    bool complete = false;               // both directions finished and could be read
    bool strict = false;                 // what may be wrong for a reason that nobody can see from outside counts as well
    int count(Verdict v) const;
    // The program may have a key of its own for a control that Tab leaves out, and nobody knows how often a missing focus sign is a wrong alarm.
    bool counts(Verdict v) const { return isFault(v) && (strict || (v != Verdict::NoSign && v != Verdict::Unreachable)); }
    int faults() const;
    // 1 a fault was found, 2 nothing found but something could not be checked, 0 otherwise
    int exitCode() const;
};

Report judge(const Recording& r);

}
