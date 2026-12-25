// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

namespace nomouse {

std::string textReport(const Recording& r, const Report& rep);
std::string jsonReport(const Recording& r, const Report& rep);
std::string githubReport(const Recording& r, const Report& rep);   // workflow commands

}
