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

// The pixels that say something about "own" when the focus moves between it and "other": all that changed, apart from the place of "other".
// A frame can lie a little outside its control. Where the two are that close, a change counts for both.
template <class Pixel> int signs(const std::vector<Pixel>& before, const std::vector<Pixel>& after, int w, const Rect& own, const Rect& other) {
    auto around = [](const Rect& r, int x, int y, int d) { return x >= r.x - d && y >= r.y - d && x < r.right() + d && y < r.bottom() + d; };
    int n = 0;
    for (size_t i = 0; i < before.size() && i < after.size(); i++) {
        if (((before[i] ^ after[i]) & 0xFFFFFF) == 0) continue;
        const int x = int(i % size_t(w)), y = int(i / size_t(w));
        n += around(own, x, y, 4) || !around(other, x, y, 6);
    }
    return n;
}

// Frames every fault, doubt and accepted finding and gives each a number, which goes into Finding::mark.
// Without a picture of the window (a saved walk has none) the controls are drawn as plain boxes.
// Empty when the window is missing or absurdly large.
Image drawFindings(const Recording& r, Report& rep);

// The way of Tab through the window: a line from stop to stop, with the number of each. Where it leaves something out the line has another colour.
// Empty when there was no full round, and without a window as above.
Image drawPath(const Recording& r, const Report& rep);

// Marks the cells with something in them. A straight line counts as nothing: borders and dividers are no controls.
Picture busyCells(const Image& shot);

std::string writePng(const Image& image);

}
