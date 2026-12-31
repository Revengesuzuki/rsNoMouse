// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace nomouse {
namespace {

using Colour = std::uint32_t;

struct Canvas {
    Image& im;
    void fill(const Rect& r, Colour c) {
        for (int y = std::max(r.y, im.y); y < std::min(r.bottom(), im.y + im.h); y++)
            for (int x = std::max(r.x, im.x); x < std::min(r.right(), im.x + im.w); x++) im.pixels[size_t(y - im.y) * size_t(im.w) + size_t(x - im.x)] = c;
    }
    // A frame of the given width inside the rectangle. With gaps, only every other piece of it is drawn.
    void frame(const Rect& r, int width, Colour c, int gap = 0) {
        for (int y = std::max(r.y, im.y); y < std::min(r.bottom(), im.y + im.h); y++)
            for (int x = std::max(r.x, im.x); x < std::min(r.right(), im.x + im.w); x++) {
                bool across = y < r.y + width || y >= r.bottom() - width, down = x < r.x + width || x >= r.right() - width;
                if (!across && !down) { x = r.right() - width - 1; continue; }         // over the inside, containers are large
                if (gap && (across ? x - r.x : y - r.y) / gap % 2) continue;
                im.pixels[size_t(y - im.y) * size_t(im.w) + size_t(x - im.x)] = c;
            }
    }
    // From the middle of one control to that of the next, with a dot at the end. Both ends lie in the picture.
    void line(int x, int y, int toX, int toY, int width, Colour c, bool gaps) {
        const int n = std::max({std::abs(toX - x), std::abs(toY - y), 1});
        for (int i = 0; i <= n; i++) if (!gaps || i / 8 % 2 == 0) fill({x + (toX - x) * i / n - width / 2, y + (toY - y) * i / n - width / 2, width, width}, c);
    }
    void digits(const std::string& s, int x, int y, Colour c) {
        // Five by seven, one row per number, the highest of the five bits on the left.
        static constexpr unsigned char font[10][7] = {
            {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31}, {31, 2, 4, 2, 1, 17, 14}, {2, 6, 10, 18, 31, 2, 2},
            {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8}, {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12}};
        for (char d : s) {
            for (int row = 0; row < 7; row++) for (int col = 0; col < 5; col++)
                if (font[d - '0'][row] >> (4 - col) & 1) fill({x + col * 2, y + row * 2, 2, 2}, c);
            x += 12;
        }
    }
};

// Deflate with the fixed code table. Screens are mostly flat, so looking for one earlier match is enough.
struct Deflater {
    std::string out;
    unsigned bits = 0;
    int have = 0;
    void put(unsigned value, int count) {
        bits |= value << have;
        for (have += count; have >= 8; have -= 8, bits >>= 8) out += char(bits & 255);
    }
    void code(unsigned value, int count) { unsigned turned = 0; for (int i = 0; i < count; i++) turned |= (value >> i & 1) << (count - 1 - i); put(turned, count); }
    void symbol(int s) {
        if (s < 144) code(unsigned(0x30 + s), 8);
        else if (s < 256) code(unsigned(0x190 + s - 144), 9);
        else if (s < 280) code(unsigned(s - 256), 7);
        else code(unsigned(0xC0 + s - 280), 8);
    }
    // Lengths and distances share one scheme: a few codes without extra bits, then groups that double.
    static std::array<int, 3> split(int v, int perGroup) {       // code, extra bits, their value
        if (v < 2 * perGroup) return {v, 0, 0};
        int extra = 0;
        while ((v >> extra) >= 2 * perGroup) extra++;
        return {extra * perGroup + (v >> extra), extra, v & ((1 << extra) - 1)};
    }
    void match(int length, int distance) {
        auto [l, lx, lv] = split(length - 3, 4);
        if (length == 258) { l = 28; lx = lv = 0; }
        symbol(257 + l);
        put(unsigned(lv), lx);
        auto [d, dx, dv] = split(distance - 1, 2);
        code(unsigned(d), 5);
        put(unsigned(dv), dx);
    }
    void run(const std::string& in) {
        put(1, 1);
        put(1, 2);
        std::vector<size_t> last(1 << 15, std::string::npos);
        auto slot = [&](size_t i) { return (unsigned(static_cast<unsigned char>(in[i])) << 10 ^ unsigned(static_cast<unsigned char>(in[i + 1])) << 5 ^ unsigned(static_cast<unsigned char>(in[i + 2]))) & 0x7FFF; };
        for (size_t i = 0; i < in.size();) {
            size_t length = 0, from = 0;
            if (i + 3 <= in.size()) {
                size_t& s = last[slot(i)];
                from = s;
                s = i;
                if (from != std::string::npos && i - from <= 32768) while (length < 258 && i + length < in.size() && in[from + length] == in[i + length]) length++;
            }
            if (length < 3) { symbol(static_cast<unsigned char>(in[i++])); continue; }
            match(int(length), int(i - from));
            i += length;
        }
        symbol(256);
        if (have) put(0, 8 - have);
    }
};

void number(std::string& s, unsigned v) { for (int i = 24; i >= 0; i -= 8) s += char(v >> i & 255); }

void chunk(std::string& png, const std::string& kind, const std::string& data) {
    number(png, unsigned(data.size()));
    unsigned crc = ~0u;
    for (const std::string* s : {&kind, &data}) for (char c : *s) {
        crc ^= static_cast<unsigned char>(c);
        for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    png += kind + data;
    number(png, ~crc);
}

void sketch(const Recording& r, Canvas c) {
    c.fill(r.window, 0xFFFFFF);
    const Picture& p = r.picture;
    for (int y = 0; y < p.rows; y++) for (int x = 0; x < p.cols; x++)
        if (p.busy[size_t(y) * size_t(p.cols) + size_t(x)]) c.fill({p.x + x * Picture::cell, p.y + y * Picture::cell, Picture::cell, Picture::cell}, 0xE4E8EE);
    for (size_t i = 1; i < r.elements.size(); i++) if (!r.elements[i].offscreen) c.frame(r.elements[i].rect, 1, 0xA0A8B4);
}

// The picture of the window, or a sketch of it. Empty when the window is missing or absurdly large.
Image ground(const Recording& r) {
    if (!r.shot.pixels.empty()) return r.shot;
    const Rect& w = r.window;
    if (w.w <= 0 || w.h <= 0 || w.w > 20000 || w.h > 20000 || (long long)w.w * w.h > 60000000) return {};
    Image im{w.x, w.y, w.w, w.h, std::vector<Colour>(size_t(w.w) * size_t(w.h))};
    sketch(r, {im});
    return im;
}

// Would a number here lie on a control or a text?
bool hides(const Recording& r, const Rect& p) {
    return std::any_of(r.elements.begin() + 1, r.elements.end(), [&](const Element& e) {
        const bool holder = e.type == Type::Pane || e.type == Type::Group || e.type == Type::Window || e.type == Type::Custom || e.type == Type::Document || e.type == Type::Tab;
        return !holder && !e.offscreen && e.rect.touches(p);
    });
}

}

Picture busyCells(const Image& s) {
    constexpr int c = Picture::cell;
    Picture p{s.x, s.y, s.w / c, s.h / c, {}};
    p.busy.reserve(size_t(p.cols) * size_t(p.rows));
    auto apart = [](Colour a, Colour b) {
        for (int k = 0; k < 24; k += 8) if (std::abs(int(a >> k & 255) - int(b >> k & 255)) > 24) return true;
        return false;
    };
    for (int row = 0; row < p.rows; row++) for (int col = 0; col < p.cols; col++) {
        auto at = [&](int x, int y) { return s.pixels[size_t(row * c + y) * size_t(s.w) + size_t(col * c + x)]; };
        bool down = false, across = false;                           // does a column change on its way down, a row on its way across?
        for (int y = 0; y < c; y++) for (int x = 0; x < c; x++) { down |= apart(at(x, y), at(x, 0)); across |= apart(at(x, y), at(0, y)); }
        p.busy.push_back(down && across);
    }
    return p;
}

Image drawFindings(const Recording& r, Report& rep) {
    Image im = ground(r);
    if (im.pixels.empty()) return im;
    Canvas c{im};
    const Rect whole{im.x, im.y, im.w, im.h};
    struct Mark { Rect box; Colour colour; std::string number; };
    std::vector<Mark> marks;
    int number = 0;
    for (Finding& f : rep.findings) {
        const bool doubt = f.verdict == Verdict::Unsure || f.verdict == Verdict::OutOfOrder, known = f.verdict == Verdict::Accepted;
        if (f.element < 0 || (!isFault(f.verdict) && !doubt && !known)) continue;
        // Controls that share a line in the report share its number.
        std::vector<int> all = f.also;
        all.insert(all.begin(), f.element);
        for (int i : all) {
            if (i != f.element && isInside(r, i, f.element)) continue;     // the frame of the toolbar is around it already
            const Rect& e = r.elements[size_t(i)].rect;
            if (e.w <= 0 || e.h <= 0 || !whole.touches(e)) continue;
            // Cut to the picture, so that all four sides can be seen.
            Rect box{std::max(e.x - 3, im.x), std::max(e.y - 3, im.y), 0, 0};
            box.w = std::min(e.right() + 3, whole.right()) - box.x;
            box.h = std::min(e.bottom() + 3, whole.bottom()) - box.y;
            const Colour colour = known ? 0x5F6670 : doubt ? 0xB35900 : 0xC8102E;
            // Three kinds of line, for people who cannot tell the colours apart.
            c.frame(box, doubt || known ? 3 : 4, 0xFFFFFF);
            c.frame(box, doubt || known ? 2 : 3, colour, known ? 2 : doubt ? 6 : 0);
            if (!f.mark) f.mark = ++number;
            marks.push_back({box, colour, std::to_string(f.mark)});
        }
    }
    std::vector<Rect> taken;
    for (const Mark& m : marks) {
        const int w = int(m.number.size()) * 12 + 6, h = 20;
        const Rect &b = m.box;
        const Rect places[] = {{b.x, b.y - h, w, h}, {b.right() - w, b.y - h, w, h}, {b.x, b.bottom(), w, h}, {b.right() - w, b.bottom(), w, h}, {b.right(), b.y, w, h}, {b.x - w, b.y, w, h}, {b.x, b.y, w, h}};
        auto free = [&](const Rect& p) { return whole.holds(p) && std::none_of(taken.begin(), taken.end(), [&](const Rect& t) { return t.touches(p); }); };
        const Rect* at = std::find_if(std::begin(places), std::end(places), [&](const Rect& p) { return free(p) && !hides(r, p); });
        if (at == std::end(places)) at = std::find_if(std::begin(places), std::end(places), free);
        if (at == std::end(places)) at--;
        taken.push_back(*at);
        c.fill(*at, m.colour);
        c.digits(m.number, at->x + 4, at->y + 3, 0xFFFFFF);
    }
    return im;
}

Image drawPath(const Recording& r, const Report& rep) {
    if (rep.order.empty()) return {};
    Image im = ground(r);
    if (im.pixels.empty()) return im;
    Canvas c{im};
    std::vector<int> passed;
    for (const Finding& f : rep.findings) if (f.verdict == Verdict::OutOfOrder) { passed.push_back(f.element); passed.insert(passed.end(), f.also.begin(), f.also.end()); }
    struct Point { int x, y; bool odd; };
    std::vector<Point> points;
    for (int i : rep.order) {
        const Rect& e = r.elements[size_t(i)].rect;
        points.push_back({std::clamp(e.x + e.w / 2, im.x, im.x + im.w - 1), std::clamp(e.y + e.h / 2, im.y, im.y + im.h - 1), std::find(passed.begin(), passed.end(), i) != passed.end()});
    }
    // The way from the last stop back to the first is left out, every window has one.
    for (int width : {5, 2}) for (size_t k = 1; k < points.size(); k++) {
        const bool odd = points[k - 1].odd || points[k].odd;
        c.line(points[k - 1].x, points[k - 1].y, points[k].x, points[k].y, width, width == 5 ? 0xFFFFFF : odd ? 0xB35900 : 0x0B57D0, width == 2 && odd);
    }
    for (size_t k = 0; k < points.size(); k++) {
        const std::string number = std::to_string(k + 1);
        const int w = int(number.size()) * 12 + 6, h = 20;
        const Rect box{std::clamp(points[k].x - w / 2, im.x, std::max(im.x, im.x + im.w - w)), std::clamp(points[k].y - h / 2, im.y, std::max(im.y, im.y + im.h - h)), w, h};
        c.fill({box.x - 1, box.y - 1, w + 2, h + 2}, 0xFFFFFF);
        c.fill(box, points[k].odd ? 0xB35900 : 0x0B57D0);
        c.digits(number, box.x + 4, box.y + 3, 0xFFFFFF);
    }
    return im;
}

std::string writePng(const Image& im) {
    std::string raw;
    raw.reserve(size_t(im.h) * (size_t(im.w) * 3 + 1));
    for (size_t y = 0; y < size_t(im.h); y++) {
        raw += char(y ? 2 : 0);                                      // each row as the difference to the one above
        for (size_t x = 0; x < size_t(im.w); x++) {
            const Colour now = im.pixels[y * size_t(im.w) + x], above = y ? im.pixels[(y - 1) * size_t(im.w) + x] : 0;
            for (int k = 16; k >= 0; k -= 8) raw += char((now >> k & 255) - (above >> k & 255));
        }
    }
    Deflater d;
    d.out = "\x78\x01";
    d.run(raw);
    unsigned a = 1, b = 0;
    for (char ch : raw) { a = (a + static_cast<unsigned char>(ch)) % 65521; b = (b + a) % 65521; }
    number(d.out, b << 16 | a);

    std::string png = "\x89PNG\r\n\x1A\n", head;
    number(head, unsigned(im.w));
    number(head, unsigned(im.h));
    head += std::string("\x08\x02\0\0\0", 5);                        // eight bits each for red, green and blue
    chunk(png, "IHDR", head);
    chunk(png, "IDAT", d.out);
    chunk(png, "IEND", "");
    return png;
}

}
