// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace nomouse {

// Just enough JSON for recordings and reports. Numbers are integers.
struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    bool flag = false;
    long long number = 0;
    std::string text;
    std::vector<Json> items;
    std::map<std::string, Json> fields;

    const Json* find(const std::string& key) const {
        auto it = fields.find(key);
        return it == fields.end() ? nullptr : &it->second;
    }
};

// Longer texts are refused, and no file that long is written. The walk takes names and help texts as long as they come,
// so only the whole file has a limit. A walk of 6000 elements with ordinary names has 3 MB, and the longest menu that
// can be read has 37.
constexpr size_t maxJson = 64 << 20;

Json parseJson(std::string_view text);            // throws std::runtime_error
std::string quoteJson(std::string_view text);
void addJson(std::string& out, std::string_view text);   // the same, behind what is there already
void makeRoom(std::string& out, size_t more);            // before a long text is added

}
