// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/keys.h"
#include "../src/model.h"

namespace nomouse {

struct Options {
    int waitMs = 3000;
    std::vector<std::string> dismiss;            // buttons to press before anything else, by name
    std::vector<Chord> open;                     // keys that open the window to walk
    std::vector<Chord> leave;                    // keys that lead out of a control that keeps Tab
    std::string leaveText;
};

// Starts the program, walks its front window and closes what it started.
// Never throws for things that go wrong on the screen: those end up in Recording::problem.
// A program that does not exist is a wrong input, for that it throws std::runtime_error.
Recording recordProgram(const std::vector<std::string>& command, const Options& options);
// Throws for every command that recordProgram would throw for, and starts nothing.
void checkCommand(const std::vector<std::string>& command);

std::string toUtf8(const wchar_t* s);
std::wstring toWide(const std::string& s);
bool sameName(const std::wstring& a, const std::wstring& b);     // small and capital letters are the same, as in the names of files
std::string programPath(const std::string& name);                 // the file that would start, empty when that is not clear
unsigned prepareConsole();         // gives the code page from before
void leaveConsole(unsigned before);   // the console belongs to the user, and other programs print to it as well

}
