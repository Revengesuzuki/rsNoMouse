// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

namespace nomouse {

// A fault that somebody looked at and decided to live with, for example because the program has a key of its own for it.
struct Accepted {
    Verdict verdict = Verdict::Unreachable;
    std::string what, where;         // as in the report; * stands for any text, ** for a star
    std::string reason;
    int count = 1;                   // how many findings with these words are fine
};

std::vector<Accepted> readAccepted(std::string_view json);        // throws std::runtime_error
std::string writeAccepted(const std::vector<Accepted>& list);

// Turns the faults on the list into Verdict::Accepted. Entries for this window that matched nothing go into Report::idle,
// but not after an unfinished walk, because then a missing fault says nothing.
void accept(const Recording& r, Report& rep, const std::vector<Accepted>& list);

// Adds every fault that is still one, without a reason. Returns how many.
int addAccepted(const Report& rep, std::vector<Accepted>& list);

}
