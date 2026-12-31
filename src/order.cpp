// SPDX-License-Identifier: GPL-3.0-or-later
#include "order.h"
#include "walk.h"

#include <algorithm>
#include <cstdlib>

namespace nomouse {
namespace {

constexpr int slack = 8;             // pixels that controls of one line may be off

bool leftEdge(const Rect& a, const Rect& b) { return std::abs(a.x - b.x) <= slack; }
bool sameRow(const Rect& a, const Rect& b) { return std::abs(2 * a.y + a.h - 2 * b.y - b.h) <= 2 * slack && a.y < b.bottom() && b.y < a.bottom(); }

// Does b lie between a and c, in one row or in one column, the way people read?
bool between(const Rect& a, const Rect& b, const Rect& c) {
    if (sameRow(a, b) && sameRow(b, c)) return a.right() <= b.x + slack && b.right() <= c.x + slack;
    // Tab goes on below, and right under one of the two or above the other there is a stop that it left out.
    if (!leftEdge(a, b) && !leftEdge(b, c)) return false;
    return a.bottom() <= b.y + slack && b.bottom() <= c.y + slack;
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
        for (size_t i = k + 2; i < round.size(); i++) if (r.elements[size_t(round[i])].parent == parent && between(at(a), at(round[i]), at(c))) found.push_back(round[i]);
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
    // Tab leaves a group and comes back to it. The smallest piece, inside or outside, is the one in the wrong place.
    Jump torn(int g) const {
        const Rect& box = at(g);
        auto in = [&](int i) { const Rect& e = at(i); return i != g && (isInside(r, i, g) || box.holds({e.x + e.w / 2, e.y + e.h / 2, 1, 1})); };
        std::vector<std::vector<int>> pieces;
        size_t from = 0;
        while (from < round.size() && in(round[from]) == in(round[(from + round.size() - 1) % round.size()])) from++;
        if (from == round.size()) return {};
        for (size_t k = 0; k < round.size(); k++) {
            const int i = round[(from + k) % round.size()];
            if (pieces.empty() || in(i) != in(pieces.back()[0])) pieces.emplace_back();
            pieces.back().push_back(i);
        }
        if (pieces.size() < 4) return {};
        auto shorter = [](const auto& a, const auto& b) { return a.size() < b.size(); };
        const auto small = std::min_element(pieces.begin(), pieces.end(), shorter);
        // Two halves of the same size: nobody can say which one is wrong.
        if (std::count_if(pieces.begin(), pieces.end(), [&](const auto& p) { return p.size() == small->size(); }) > 1) return {};
        Jump j;
        j.passed = *small;
        j.group = g;
        j.guest = !in(small->front());
        return j;
    }
};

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
    for (size_t g = 1; g < r.elements.size(); g++) if (r.elements[g].type == Type::Group) while (f.round.size() >= 4) {
        const Jump j = f.torn(int(g));
        if (j.passed.empty()) break;
        take(j);
    }
    return out;
}

}
