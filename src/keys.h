// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nomouse {

// Finds a shortcut written inside a control's name or tooltip, such as "Save (Ctrl+S)".
std::string shortcutIn(std::string_view text);

struct Chord { std::vector<std::string> keys; };

// Parses the keys given with --open, such as "alt+t o". Returns nothing if a key is not allowed:
// Enter, Space, Esc, Delete, Backspace, the Windows key and Alt+F4 are refused.
std::optional<std::vector<Chord>> openingKeys(std::string_view text, std::string& refused);

}
