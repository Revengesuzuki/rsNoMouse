// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

namespace nomouse {

// Frames every fault, doubt and accepted finding and gives each a number, which goes into Finding::mark.
// Without a picture of the window (a saved walk has none) the controls are drawn as plain boxes.
// Empty when the window is missing or absurdly large.
Image drawFindings(const Recording& r, Report& rep);

// Marks the cells with something in them. A straight line counts as nothing: borders and dividers are no controls.
Picture busyCells(const Image& shot);

std::string writePng(const Image& image);

}
