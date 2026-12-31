// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

namespace nomouse {

// For a message that repeats what stands in a damaged file: no control characters, and not more than 300 bytes.
std::string printable(std::string_view text);
std::string textReport(const Recording& r, const Report& rep);
std::string orderList(const Recording& r, const Report& rep);      // every stop of Tab with its number, as in the picture of the way
std::string jsonReport(const Recording& r, const Report& rep);
std::string githubReport(const Recording& r, const Report& rep);   // workflow commands

// The last lines of a run with several windows: one for each, and the windows that nobody asked for.
std::string planSummary(const std::vector<std::string>& names, const std::vector<Report>& reps, const std::vector<std::string>& missing);

}
