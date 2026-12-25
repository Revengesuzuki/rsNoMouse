// SPDX-License-Identifier: GPL-3.0-or-later
#include "check.h"
#include <exception>

int main() {
    int bad = 0;
    for (auto& t : tests()) {
        int before = failures();
        try { t.body(); } catch (const std::exception& e) { std::printf("    threw: %s\n", e.what()); failures()++; }
        if (failures() != before) { bad++; std::printf("FAILED %s\n", t.name); }
    }
    std::printf("%zu tests, %d failed\n", tests().size(), bad);
    return bad ? 1 : 0;
}
