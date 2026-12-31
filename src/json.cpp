// SPDX-License-Identifier: GPL-3.0-or-later
#include "json.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace nomouse {
namespace {

// Each value takes up to 200 bytes of memory, whatever little it takes in the file. The largest walk that can be
// saved has fewer than 200000: 6000 elements with all they can have, 3000 menu entries and 600 steps.
constexpr int maxValues = 1000000;

struct Reader {
    std::string_view s;
    size_t i = 0;
    int depth = 0, values = 0;

    [[noreturn]] void fail(const char* what) { throw std::runtime_error("JSON: " + std::string(what) + " at byte " + std::to_string(i)); }
    void space() { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++; }
    char peek() { space(); if (i >= s.size()) fail("unexpected end"); return s[i]; }
    bool take(char c) { if (peek() != c) return false; i++; return true; }
    void need(char c) { if (!take(c)) fail("unexpected character"); }
    void word(std::string_view w) { if (s.substr(i, w.size()) != w) fail("unknown word"); i += w.size(); }

    unsigned hex4() {
        if (i + 4 > s.size()) fail("short \\u escape");
        unsigned v = 0;
        for (int k = 0; k < 4; k++) {
            char c = s[i++];
            v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : (fail("bad \\u escape"), 0));
        }
        return v;
    }
    static void utf8(std::string& out, unsigned c) {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
        else { out += char(0xF0 | c >> 18); out += char(0x80 | (c >> 12 & 63)); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
    }
    std::string string() {
        need('"');
        std::string out;
        // A text that grows letter by letter takes up to three times its size on the way.
        size_t end = i;
        while (end < s.size() && s[end] != '"') end += s[end] == '\\' ? 2 : 1;
        out.reserve(std::min(end, s.size()) - i);
        for (;;) {
            if (i >= s.size()) fail("open string");
            char c = s[i++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in string");
            if (c != '\\') { out += c; continue; }
            if (i >= s.size()) fail("open string");
            switch (c = s[i++]) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case '"': case '\\': case '/': out += c; break;
                case 'u': {
                    unsigned v = hex4();
                    if (v >= 0xD800 && v < 0xDC00 && s.substr(i, 2) == "\\u") {
                        const size_t next = i;
                        i += 2;
                        const unsigned low = hex4();
                        if (low >= 0xDC00 && low < 0xE000) v = 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00);
                        else i = next;                                 // a letter of its own
                    }
                    if (v >= 0xD800 && v < 0xE000) v = 0xFFFD;
                    utf8(out, v);
                    break;
                }
                default: fail("bad escape");
            }
        }
    }
    Json value() {
        if (++depth > 64) fail("nested too deep");
        if (++values > maxValues) fail("more than 1000000 values, no walk or list has that many");
        Json j;
        char c = peek();
        if (c == '{') {
            i++;
            j.kind = Json::Object;
            if (!take('}')) do { space(); std::string k = string(); need(':'); j.fields[k] = value(); } while (take(',') || (need('}'), false));
        } else if (c == '[') {
            i++;
            j.kind = Json::Array;
            if (!take(']')) do j.items.push_back(value()); while (take(',') || (need(']'), false));
        } else if (c == '"') { j.kind = Json::String; j.text = string(); }
        else if (c == 't') { word("true"); j.kind = Json::Bool; j.flag = true; }
        else if (c == 'f') { word("false"); j.kind = Json::Bool; }
        else if (c == 'n') word("null");
        else {
            bool minus = c == '-';
            if (minus) i++;
            size_t from = i;
            for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; i++) {
                if (i - from > 17) fail("number too long");
                j.number = j.number * 10 + (s[i] - '0');
            }
            if (i == from) fail("unexpected character");
            if (minus) j.number = -j.number;
            j.kind = Json::Number;
        }
        depth--;
        return j;
    }
};

// Where the text stops being UTF-8, or npos. An editor may have saved the file in another encoding.
size_t notUtf8(std::string_view s) {
    for (size_t i = 0; i < s.size();) {
        auto at = [&](size_t k) { return i + k < s.size() ? static_cast<unsigned char>(s[i + k]) : 0u; };
        const unsigned c = at(0);
        const size_t more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        for (size_t k = 1; k <= more; k++) if ((at(k) & 0xC0) != 0x80) return i;
        // Longer than it had to be, half of a pair, or past the last letter there is.
        const unsigned two = c << 8 | at(1);
        if (more && (c < 0xC2 || c > 0xF4 || (c == 0xE0 && two < 0xE0A0) || (c == 0xED && two > 0xED9F) || (c == 0xF0 && two < 0xF090) || (c == 0xF4 && two > 0xF48F))) return i;
        i += more + 1;
    }
    return std::string_view::npos;
}

}

Json parseJson(std::string_view text) {
    if (text.size() > maxJson) Reader{text, maxJson}.fail("more than 64 MB, no walk or list is that large");
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);       // some Windows editors put this in front
    Reader r{text};
    if (const size_t at = notUtf8(text); at != std::string_view::npos) { r.i = at; r.fail("not UTF-8"); }
    Json j = r.value();
    r.space();
    if (r.i != text.size()) r.fail("text after the end");
    return j;
}

// Without this a string with one long text in it moves once more for the next letter, and is in memory twice for that.
void makeRoom(std::string& out, size_t more) {
    if (more > 65536) out.reserve(out.size() + more + more / 16);
}

void addJson(std::string& out, std::string_view text) {
    makeRoom(out, text.size());
    out += '"';
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (static_cast<unsigned char>(c) < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        // Some terminals take U+009B for the start of a command, and "--json -" may print to one.
        else if (c == 0x7F) out += "\\u007f";
        else if (c == '\xC2' && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) < 0xA0) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", static_cast<unsigned char>(text[++i])); out += b; }
        // The same letter, but the machines of GitHub take ##[ anywhere in the output for a command.
        else if (c == '[' && out.ends_with("##")) out += "\\u005b";
        else out += c;
    }
    out += '"';
}

std::string quoteJson(std::string_view text) {
    std::string out;
    addJson(out, text);
    return out;
}

}
