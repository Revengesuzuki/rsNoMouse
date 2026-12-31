// SPDX-License-Identifier: GPL-3.0-or-later
#include "keys.h"

#include <algorithm>
#include <array>
#include <utility>

namespace nomouse {
namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return out;
}
std::string_view trim(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
}
bool modifier(std::string_view k) { return k == "ctrl" || k == "control" || k == "alt" || k == "shift" || k == "win" || k == "strg" || k == "cmd"; }
bool functionKey(std::string_view k) {
    if (k.size() < 2 || k.size() > 3 || k[0] != 'f' || k[1] == '0') return false;     // F04 would get past the check for Alt+F4
    int n = 0;
    for (char c : k.substr(1)) { if (c < '0' || c > '9') return false; n = n * 10 + (c - '0'); }
    return n >= 1 && n <= 24;
}
bool named(std::string_view k) {
    static constexpr std::array<std::string_view, 25> names = {
        "space", "spacebar", "enter", "return", "esc", "escape", "tab", "del", "delete", "ins", "insert", "home", "end",
        "pgup", "pgdn", "pageup", "pagedown", "page up", "page down", "backspace", "left", "right", "up", "down", "plus"};
    static constexpr std::array<std::string_view, 4> arrows = {"\xE2\x86\x90", "\xE2\x86\x91", "\xE2\x86\x92", "\xE2\x86\x93"};
    return std::find(names.begin(), names.end(), k) != names.end() || std::find(arrows.begin(), arrows.end(), k) != arrows.end();
}
bool oneCharacter(std::string_view k) {
    if (k.empty()) return false;
    unsigned char c = static_cast<unsigned char>(k[0]);
    return k.size() == (c < 0x80 ? 1u : c < 0xE0 ? 2u : c < 0xF0 ? 3u : 4u);
}

// "Ctrl+Shift+S": modifiers first, then one key. Returns how sure we are: 2 with a modifier, 1 without.
int chord(std::string_view text) {
    std::string s = lower(trim(text));
    bool mod = false;
    size_t at = 0;
    for (;;) {
        size_t plus = s.find('+', at + 1);
        std::string_view part = trim(std::string_view(s).substr(at, plus == std::string::npos ? std::string::npos : plus - at));
        if (plus == std::string::npos) {
            if (functionKey(part) || named(part)) return mod ? 2 : 1;
            return oneCharacter(part) ? (mod ? 2 : 1) : 0;
        }
        if (!modifier(part)) return 0;
        mod = true;
        at = plus + 1;
    }
}

}

std::string shortcutIn(std::string_view text) {
    // In brackets, anywhere: "Play (Space)", "Undo [Ctrl+Z]". A list such as "(Ctrl+S, F2)" counts too.
    // Both kinds are followed on their own, so one inside the other or without its other half hides nothing.
    constexpr size_t none = std::string_view::npos;
    size_t first[2] = {none, none}, before[2] = {none, none}, last[2] = {none, none};     // the first one and the last two that opened since this kind was closed
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        const bool square = c == '[' || c == ']';
        if (c == '(' || c == '[') {
            if (first[square] == none) first[square] = last[square] = i;
            before[square] = std::exchange(last[square], i);
        }
        if ((c != ')' && c != ']') || first[square] == none) continue;
        // "Bold (the marked text (Ctrl+B))": the innermost pair is looked at as well. Looking at all of them would take minutes for a long row of brackets.
        // The one before it is for "(Ctrl+()", where the last bracket is the key.
        for (const size_t from : {first[square], before[square], last[square]}) {
            const std::string_view in = text.substr(from + 1, i - from - 1);
            // "File(s)" is a plural, not a key.
            const bool apart = from > 0 && (text[from - 1] == ' ' || text[from - 1] == '\n');
            if (const int sure = chord(in.substr(0, in.find(", "))); sure == 2 || (sure == 1 && apart)) return std::string(trim(in));
        }
        first[square] = none;
    }
    // Without brackets a modifier is required, and the key ends its line: "Save\tCtrl+S", "Save - Ctrl+S".
    while (!text.empty()) {
        const std::string_view line = text.substr(0, text.find_first_of("\r\n"));
        text.remove_prefix(std::min(line.size() + 1, text.size()));
        const size_t from = line.find_last_of("\t ");
        if (from != std::string_view::npos && chord(line.substr(from + 1)) == 2) return std::string(line.substr(from + 1));
        if (chord(line) == 2) return std::string(trim(line));
    }
    return "";
}

std::optional<std::vector<Chord>> openingKeys(std::string_view text, std::string& refused) {
    std::vector<Chord> out;
    std::string all = lower(text);
    size_t at = 0;
    while (at < all.size()) {
        if (all[at] == ' ') { at++; continue; }
        size_t end = std::min(all.find(' ', at), all.size());
        std::string word = all.substr(at, end - at);
        at = end;
        refused = word;
        Chord c;
        size_t p = 0;
        for (;;) {
            size_t plus = word.find('+', p);
            c.keys.push_back(word.substr(p, plus == std::string::npos ? std::string::npos : plus - p));
            if (plus == std::string::npos) break;
            p = plus + 1;
        }
        bool alt = false;
        for (size_t i = 0; i + 1 < c.keys.size(); i++) {
            if (c.keys[i] != "ctrl" && c.keys[i] != "alt" && c.keys[i] != "shift") return std::nullopt;
            alt |= c.keys[i] == "alt";
        }
        const std::string& k = c.keys.back();
        bool plain = k.size() == 1 && ((k[0] >= 'a' && k[0] <= 'z') || (k[0] >= '0' && k[0] <= '9') || k[0] == ',');
        bool move = k == "left" || k == "right" || k == "up" || k == "down";
        if (!plain && !move && !functionKey(k)) return std::nullopt;
        if (alt && k == "f4") return std::nullopt;
        out.push_back(std::move(c));
    }
    refused.clear();
    return out;
}

}
