// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "judge.h"

#include <algorithm>

namespace nomouse {

// Paints over something that lies in front of the window and does not belong to it.
template <class Pixel> void cover(std::vector<Pixel>& pixels, int w, int h, const Rect& part) {
    for (int y = std::max(part.y, 0); y < std::min(part.bottom(), h); y++)
        for (int x = std::max(part.x, 0); x < std::min(part.right(), w); x++) pixels[size_t(y) * size_t(w) + size_t(x)] = 0xF0F0F0;
}

// Frames every fault, doubt and accepted finding and gives each a number, which goes into Finding::mark.
// Without a picture of the window (a saved walk has none) the controls are drawn as plain boxes.
// Empty when the window is missing or absurdly large.
Image drawFindings(const Recording& r, Report& rep);

// Marks the cells with something in them. A straight line counts as nothing: borders and dividers are no controls.
Picture busyCells(const Image& shot);

std::string writePng(const Image& image);

}
