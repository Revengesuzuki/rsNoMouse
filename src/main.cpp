// SPDX-License-Identifier: GPL-3.0-or-later
#include "accept.h"
#include "keys.h"
#include "picture.h"
#include "report.h"
#ifdef _WIN32
#include "../win/session.h"
#endif

#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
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
  --dismiss name    press this button first, for example "Skip" in a welcome dialog
  --leave "keys"    for editors that keep Tab: the keys that lead out, for example "ctrl+m"
  --record file     save the walk
  --accept file     faults listed there do not count, see below
  --accept-new file add the faults of this run to such a file, or start one
  --picture file    save a PNG of the window with the findings marked
  --json file       write the findings as JSON, - for standard output
  --github          also print GitHub annotations
  --version

Exit code: 0 no new fault, 1 fault found, 2 something could not be checked,
3 wrong option or unreadable file.

The file with accepted findings is JSON. Each entry has "verdict", "what" and "where"
as in the report, and a "reason". A * in "what" and "where" stands for any text.
Enter, Space and Esc are never sent, and no button is pressed unless you name it.
)";

// Names come as UTF-8, also on Windows.
static std::filesystem::path place(const std::string& path) { return std::u8string(path.begin(), path.end()); }

static bool save(const std::string& path, const std::string& text) {
    if (path == "-") return std::fwrite(text.data(), 1, text.size(), stdout) == text.size();
    std::ofstream f(place(path), std::ios::binary);
    f << text;
    f.close();
    return bool(f);
}

static std::optional<std::string> load(const std::string& path) {
    std::ifstream f(place(path), std::ios::binary);
    if (!f) return std::nullopt;
    return std::string((std::istreambuf_iterator<char>(f)), {});
}

static int run(const std::vector<std::string>& args) {
    std::string replay, record, json, open, leave, known, fresh, picture;
    std::vector<std::string> program, dismiss;
    int wait = 3000;
    bool github = false;
    auto wrong = [](const std::string& why) { std::fprintf(stderr, "rsnomouse: %s\n", why.c_str()); return 3; };

    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--") { program.assign(args.begin() + long(i) + 1, args.end()); break; }
        if (a == "--help" || a == "-h") { std::fputs(usage, stdout); return 0; }
        if (a == "--version") { std::puts("rsnomouse " RSNOMOUSE_VERSION); return 0; }
        if (a == "--github") { github = true; continue; }
        if (a == "--dismiss") {
            if (++i == args.size() || args[i].empty()) return wrong("--dismiss needs the name of a button");
            dismiss.push_back(args[i]);
            continue;
        }
        std::string* to = a == "--replay" ? &replay : a == "--record" ? &record : a == "--json" ? &json : a == "--open" ? &open :
            a == "--leave" ? &leave : a == "--accept" ? &known : a == "--accept-new" ? &fresh : a == "--picture" ? &picture : nullptr;
        if (!to && a != "--wait") return wrong("unknown option " + a + " (see --help)");
        if (++i == args.size()) return wrong(a + " needs a value");
        if (to) { *to = args[i]; continue; }
        if (args[i].empty() || args[i].size() > 6 || args[i].find_first_not_of("0123456789") != std::string::npos) return wrong("--wait needs a number of milliseconds");
        wait = std::stoi(args[i]);
    }
    if (replay.empty() == program.empty()) { std::fputs(usage, stderr); return 3; }
    if (picture == "-") return wrong("--picture needs the name of a file");
    if (!known.empty() && !fresh.empty()) return wrong("--accept-new reads the file as well, leave out --accept");

    // Before the walk, so that a typing error in the file does not cost one.
    std::vector<Accepted> accepted;
    if (const std::string& path = known.empty() ? fresh : known; !path.empty()) {
        if (auto text = load(path)) accepted = readAccepted(*text);
        else if (fresh.empty()) return wrong("cannot read " + path);
    }

    Recording r;
    if (!replay.empty()) {
        auto text = load(replay);
        if (!text) return wrong("cannot read " + replay);
        r = readRecording(*text);
    } else {
        std::string refused;
        auto keys = openingKeys(open, refused);
        if (!keys) return wrong("--open does not send \"" + refused + "\"");
        auto out = openingKeys(leave, refused);
        if (!out) return wrong("--leave does not send \"" + refused + "\"");
#ifdef _WIN32
        r = recordProgram(program, {wait, dismiss, *keys, *out, leave});
#else
        (void)wait;
        return wrong("walking a program needs Windows; --replay works here");
#endif
    }
    if (!record.empty() && !save(record, writeRecording(r))) return wrong("cannot write " + record);
    Report rep = judge(r);
    accept(r, rep, accepted);
    if (!fresh.empty()) {
        if (int n = addAccepted(rep, accepted)) {
            if (!save(fresh, writeAccepted(accepted))) return wrong("cannot write " + fresh);
            std::fprintf(stderr, "rsnomouse: %d new in %s, please add the reasons\n", n, fresh.c_str());
        }
        rep = judge(r);
        accept(r, rep, accepted);
    }
    if (!picture.empty()) {
        const Image drawn = drawFindings(r, rep);
        if (drawn.pixels.empty()) std::fputs("rsnomouse: no window, so no picture\n", stderr);
        else if (!save(picture, writePng(drawn))) return wrong("cannot write " + picture);
    }
    if (json != "-") std::fputs(textReport(r, rep).c_str(), stdout);
    if (github) std::fputs(githubReport(r, rep).c_str(), json == "-" ? stderr : stdout);
    if (!json.empty() && !save(json, jsonReport(r, rep))) return wrong("cannot write " + json);
    return rep.exitCode();
}

static int guarded(const std::vector<std::string>& args) {
    try { return run(args); }
    catch (const std::exception& e) { std::fprintf(stderr, "rsnomouse: %s\n", e.what()); return 3; }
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
