// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/keys.h"
#include "../src/model.h"

namespace nomouse {

// Starts the program, walks its front window and closes what it started.
// Never throws for things that go wrong on the screen: those end up in Recording::problem.
Recording recordProgram(const std::vector<std::string>& command, const std::vector<Chord>& open, int waitMs);

std::string toUtf8(const wchar_t* s);
std::wstring toWide(const std::string& s);
void prepareConsole();

}
