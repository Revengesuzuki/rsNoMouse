// SPDX-License-Identifier: GPL-3.0-or-later
#include "keys.h"
#include "report.h"
#ifdef _WIN32
#include "../win/session.h"
#endif

#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>

#ifndef RSNOMOUSE_VERSION
#define RSNOMOUSE_VERSION "dev"
#endif

using namespace nomouse;

static const char usage[] =
R"(rsNoMouse walks a window with Tab and lists the controls that never get focus.

  rsnomouse [options] -- program.exe [arguments]    start a program and walk its window
  rsnomouse [options] --replay file                 judge a saved walk again

  --wait ms         time for the window to come up (default 3000)
  --open "keys"     press these first, for example "alt+t o" or "ctrl+f"
  --record file     save the walk
  --json file       write the findings as JSON, - for standard output
  --github          also print GitHub annotations
  --version

Exit code: 0 no fault found, 1 fault found, 2 something could not be checked.
Enter, Space and Esc are never sent.
)";

static bool save(const std::string& path, const std::string& text) {
    if (path == "-") return std::fwrite(text.data(), 1, text.size(), stdout) == text.size();
    std::ofstream f(path, std::ios::binary);
    f << text;
    f.close();
    return bool(f);
}

static int run(const std::vector<std::string>& args) {
    std::string replay, record, json, open;
    std::vector<std::string> program;
    int wait = 3000;
    bool github = false;
    auto wrong = [](const std::string& why) { std::fprintf(stderr, "rsnomouse: %s\n", why.c_str()); return 2; };

    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--") { program.assign(args.begin() + long(i) + 1, args.end()); break; }
        if (a == "--help" || a == "-h") { std::fputs(usage, stdout); return 0; }
        if (a == "--version") { std::puts("rsnomouse " RSNOMOUSE_VERSION); return 0; }
        if (a == "--github") { github = true; continue; }
        std::string* to = a == "--replay" ? &replay : a == "--record" ? &record : a == "--json" ? &json : a == "--open" ? &open : nullptr;
        if (!to && a != "--wait") return wrong("unknown option " + a + " (see --help)");
        if (++i == args.size()) return wrong(a + " needs a value");
        if (to) { *to = args[i]; continue; }
        if (args[i].empty() || args[i].size() > 6 || args[i].find_first_not_of("0123456789") != std::string::npos) return wrong("--wait needs a number of milliseconds");
        wait = std::stoi(args[i]);
    }
    if (replay.empty() == program.empty()) { std::fputs(usage, stderr); return 2; }

    Recording r;
    if (!replay.empty()) {
        std::ifstream f(replay, std::ios::binary);
        if (!f) return wrong("cannot read " + replay);
        std::string text((std::istreambuf_iterator<char>(f)), {});
        r = readRecording(text);
    } else {
        std::string refused;
        auto keys = openingKeys(open, refused);
        if (!keys) return wrong("--open does not send \"" + refused + "\"");
#ifdef _WIN32
        r = recordProgram(program, *keys, wait);
#else
        (void)wait;
        return wrong("walking a program needs Windows; --replay works here");
#endif
    }
    if (!record.empty() && !save(record, writeRecording(r))) return wrong("cannot write " + record);
    Report rep = judge(r);
    if (json != "-") std::fputs(textReport(r, rep).c_str(), stdout);
    if (github) std::fputs(githubReport(r, rep).c_str(), json == "-" ? stderr : stdout);
    if (!json.empty() && !save(json, jsonReport(r, rep))) return wrong("cannot write " + json);
    return rep.exitCode();
}

static int guarded(const std::vector<std::string>& args) {
    try { return run(args); }
    catch (const std::exception& e) { std::fprintf(stderr, "rsnomouse: %s\n", e.what()); return 2; }
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) args.push_back(toUtf8(argv[i]));
    prepareConsole();
    return guarded(args);
}
#else
int main(int argc, char** argv) { return guarded({argv + 1, argv + argc}); }
#endif
