// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nomouse {

// One window of a program, as a file for --windows names it. The program is started anew for each.
struct PlanWindow {
    std::string name;                // stands in the report and in the names of its files
    std::string open, leave;         // keys, as for the options
    std::vector<std::string> dismiss, arguments;     // the arguments come behind those of the command line
    std::string title;               // what the title has to be, * stands for any text; empty when anything goes
    std::optional<int> wait;
};

constexpr size_t mostWindows = 30;

std::vector<PlanWindow> readPlan(std::string_view json);          // throws std::runtime_error

// window.png and "find" give window-find.png. Without a name the path stays as it is.
std::string fileFor(const std::string& path, const std::string& name);

// The walk may have ended up in another window than the one that was meant. Then its findings say nothing about that one,
// and a single line takes their place. "all" holds the walks of the whole plan, in its order.
void checkPlace(const std::vector<PlanWindow>& plan, const std::vector<Recording>& all, size_t which, Report& rep);

// Menu entries that end with three dots open a window, by an old custom. These are the ones that no window of the plan opens, with their keys.
std::vector<std::string> notInPlan(const std::vector<PlanWindow>& plan, const std::vector<Recording>& all);

// 1 if any window has a fault, else 2 if any could not be checked, else 0.
int exitCode(const std::vector<Report>& reps);

}
