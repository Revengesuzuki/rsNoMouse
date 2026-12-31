// SPDX-License-Identifier: GPL-3.0-or-later
#include "order.h"

#include <algorithm>
#include <cstdlib>

namespace nomouse {
namespace {

constexpr int slack = 8;             // pixels that controls of one line may be off
constexpr int line = 24;             // about the height of a box with one line of text

bool leftEdge(const Rect& a, const Rect& b) { return std::abs(a.x - b.x) <= slack; }
bool sameRow(const Rect& a, const Rect& b) { return std::abs(2 * a.y + a.h - 2 * b.y - b.h) <= 2 * slack && a.y < b.bottom() && b.y < a.bottom(); }

// Does b lie between a and c, in one row or in one column, the way people read?
bool between(const Rect& a, const Rect& b, const Rect& c) {
    // Two lists with small buttons between them: both lists first and then the buttons is an order that people use.
    if (sameRow(a, b) && sameRow(b, c)) return a.right() <= b.x + slack && b.right() <= c.x + slack && 2 * b.h >= std::min(a.h, c.h);
    if (a.bottom() > b.y + slack) return false;
    if (leftEdge(a, b) && leftEdge(b, c)) return b.bottom() <= c.y + slack;
    // Only right under a, or only right above c. Then a whole line has to fit in below b, or b and c are two blocks side by side.
    return (leftEdge(a, b) || leftEdge(b, c)) && b.bottom() + line <= c.y;
}

struct Finder {
    const Recording& r;
    std::vector<int> round;          // from the first stop of the walk on
    const Rect& at(int i) const { return r.elements[size_t(i)].rect; }
    size_t next(size_t k) const { return (k + 1) % round.size(); }

    // The stops that Tab went past on its way from the k-th to the next one, and that it got to only later.
    std::vector<int> past(size_t k) const {
        std::vector<int> found;
        if (k + 2 >= round.size()) return found;
        const int a = round[k], c = round[k + 1], parent = r.elements[size_t(a)].parent;
        if (r.elements[size_t(c)].parent != parent) return found;
        bool upwards = !leftEdge(at(a), at(c));                      // from c on, Tab climbs a column that a is no part of
        for (size_t i = k + 2; i < round.size(); i++) {
            const int b = round[i];
            upwards = upwards && leftEdge(at(round[i - 1]), at(b)) && at(b).bottom() <= at(round[i - 1]).y + slack;
            if (!upwards && r.elements[size_t(b)].parent == parent && between(at(a), at(b), at(c))) found.push_back(b);
        }
        return found;
    }
    // Everything in one line, and Tab goes through it backwards. That is often meant.
    bool backwards() const {
        size_t up = 0;
        for (size_t k = 0; k < round.size(); k++) {
            const Rect &a = at(round[k]), &b = at(round[next(k)]);
            const bool row = sameRow(a, b);
            if (!row && !leftEdge(a, b)) return false;
            up += row ? a.x < b.x : a.y < b.y;
        }
        return up == 1;
    }
    // Tab leaves a group and comes back to it. The smallest piece is the one in the wrong place.
    Jump torn(int g) const {
        const Rect& box = at(g);
        auto in = [&](int i) { const Rect& e = at(i); return i != g && (isInside(r, i, g) || box.holds({e.x + slack, e.y + e.h / 2, std::max(e.w - 2 * slack, 1), 1})); };
        // Begins where a piece begins, because the walk may have started in the middle of one.
        size_t from = 0;
        while (from < round.size() && in(round[from]) == in(round[(from + round.size() - 1) % round.size()])) from++;
        std::vector<std::vector<int>> pieces;
        size_t outside = 0;                                          // the piece around the group
        for (size_t k = 0; k < round.size() && from < round.size(); k++) {
            const int i = round[(from + k) % round.size()];
            if (pieces.empty() || in(i) != in(pieces.back()[0])) pieces.emplace_back();
            pieces.back().push_back(i);
            if (i == round[0]) outside = pieces.size() - 1;
        }
        if (pieces.size() < 4) return {};
        auto inside = [&](size_t p) { return in(pieces[p][0]); };
        // With the start in the group, the largest piece outside has to do.
        if (inside(outside)) for (size_t p = 0; p < pieces.size(); p++) if (!inside(p) && (inside(outside) || pieces[p].size() > pieces[outside].size())) outside = p;
        size_t small = pieces.size(), same = 0;
        for (bool of : {true, false}) for (size_t p = 0; p < pieces.size(); p++) {
            if (inside(p) != of || p == outside) continue;
            if (small == pieces.size() || pieces[p].size() < pieces[small].size()) { small = p; same = 0; }
            same += inside(p) == inside(small) && pieces[p].size() == pieces[small].size();
        }
        if (same > 1) return {};                                     // two halves, and nobody can say which one is wrong
        Jump j;
        j.passed = pieces[small];
        j.group = g;
        j.guest = !inside(small);
        return j;
    }
};

}

std::vector<int> tabRound(const Recording& r, const Walk& w) {
    const Pass &there = w.forward, &back = w.back;
    if (there.end != End::Round || back.end != End::Round) return {};
    std::vector<int> round(there.stops.begin() + long(there.loopFrom), there.stops.end()), other(back.stops.begin() + long(back.loopFrom), back.stops.end());
    auto turn = [](std::vector<int>& list, int first) { if (auto at = std::find(list.begin(), list.end(), first); at != list.end()) std::rotate(list.begin(), at, list.end()); };
    turn(round, focusOf(r, r.start));
    std::reverse(other.begin(), other.end());
    turn(other, round.front());
    return round == other ? round : std::vector<int>{};
}

std::vector<Jump> findJumps(const Recording& r, const std::vector<int>& all) {
    Finder f{r, {}};
    for (int i : all) if (const Element& e = r.elements[size_t(i)]; i > 0 && !e.offscreen && e.rect.w > 0 && e.rect.h > 0) f.round.push_back(i);
    std::vector<Jump> out;
    if (f.round.size() < 4 || f.backwards()) return out;
    auto take = [&](const Jump& j) { out.push_back(j); std::erase_if(f.round, [&](int i) { return std::find(j.passed.begin(), j.passed.end(), i) != j.passed.end(); }); };
    // One stop in the wrong place can make others look passed by as well. The one that explains the most goes first.
    while (f.round.size() >= 3) {
        std::vector<int> votes(r.elements.size());
        for (size_t k = 0; k < f.round.size(); k++) for (int b : f.past(k)) votes[size_t(b)]++;
        int most = 0;
        for (int b : f.round) if (votes[size_t(b)] > votes[size_t(most)]) most = b;
        if (!most) break;
        for (size_t k = 0; k < f.round.size(); k++) {
            const std::vector<int> p = f.past(k);
            if (std::find(p.begin(), p.end(), most) != p.end()) { take({{most}, f.round[k], f.round[k + 1]}); break; }
        }
    }
    for (size_t g = 1; g < r.elements.size(); g++) if (r.elements[g].type == Type::Group && !r.elements[g].offscreen) while (f.round.size() >= 4) {
        const Jump j = f.torn(int(g));
        if (j.passed.empty()) break;
        take(j);
    }
    return out;
}

}
