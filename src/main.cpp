// SPDX-License-Identifier: GPL-3.0-or-later
#include "accept.h"
#include "json.h"
#include "keys.h"
#include "picture.h"
#include "report.h"
#ifdef _WIN32
#include "../win/session.h"
#endif

#include <cstdio>
#include <cstring>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <stdexcept>
#include <utility>
#include <vector>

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
  --dismiss name    press this button first, for example "Skip" in a welcome dialog,
                    once more for each further button
  --leave "keys"    for editors that keep Tab: the keys that lead out, for example "ctrl+m"
  --record file     save the walk, for --replay
  --accept file     faults listed there do not count, see below
  --accept-new file add the faults of this run to such a file, or start one
  --picture file    save a PNG of the window with the findings marked
  --json file       write the findings as JSON, - for standard output
  --github          also print GitHub annotations
  --version, --help

Exit code: 0 no new fault, 1 fault found, 2 something could not be checked,
3 wrong option, missing program, or a file that cannot be read or written.

The file with accepted findings is JSON. Each entry has "verdict", "what" and "where"
as in the report, and a "reason". A * in "what" and "where" stands for any text,
and ** for a star.
Keys are letters, digits, the comma, arrows as in "alt+down" and F1 to F24, with
ctrl, alt and shift. Alt+F4 is refused.
Enter, Space and Esc are never sent, and no button is pressed unless you name it.
)";

// Names come as UTF-8, also on Windows.
static std::filesystem::path place(const std::string& path) { return std::u8string(path.begin(), path.end()); }

static bool save(const std::string& path, const std::string& text) {
    if (path == "-") return std::fwrite(text.data(), 1, text.size(), stdout) == text.size() && std::fflush(stdout) == 0;
    std::ofstream f(place(path), std::ios::binary);
    f << text;
    f.close();
    return bool(f);
}

// Reasons in a list were written by hand. The old list goes only when the new one is on the disk.
static bool replaceList(std::string path, const std::string& text) {
    std::error_code e;
    // A link stays one, and the list that it leads to is replaced.
    if (std::filesystem::is_symlink(place(path), e)) {
        const std::u8string real = std::filesystem::weakly_canonical(place(path), e).u8string();
        if (e) return false;
        path.assign(real.begin(), real.end());
    }
    std::string fresh = path + ".new";
    while (std::filesystem::exists(std::filesystem::symlink_status(place(fresh), e))) fresh += "_";     // a link to nothing is taken as well
    bool done = save(fresh, text);
    if (done && std::filesystem::exists(place(path), e)) done = bool(std::ofstream(place(path), std::ios::binary | std::ios::app));
    if (done) std::filesystem::rename(place(fresh), place(path), e);
    if (!done || e) std::filesystem::remove(place(fresh), e);
    return done && !e;
}

static std::optional<std::string> load(const std::string& path) {
    std::ifstream f(place(path), std::ios::binary);
    if (!f) return std::nullopt;
    // One byte more than allowed is enough to refuse it. A folder can be opened on Linux, but not read.
    std::string text;
    std::vector<char> part(1 << 16);
    while (f && text.size() <= maxJson) { f.read(part.data(), std::streamsize(part.size())); text.append(part.data(), size_t(f.gcount())); }
    if (f.bad()) return std::nullopt;
    return text;
}

static bool sameFile(const std::string& a, const std::string& b) {
    std::error_code e;
    if (std::filesystem::equivalent(place(a), place(b), e)) return true;
    auto name = [&](const std::string& s) {
        auto whole = std::filesystem::absolute(place(s), e).lexically_normal().native();
#ifdef _WIN32
        // Neither file is there yet, and Windows makes one file of List.json and list.json.
        for (wchar_t& c : whole) c = wchar_t(std::towlower(c));
#endif
        return whole;
    };
    return name(a) == name(b);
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
        const bool given = i + 1 < args.size() && !args[i + 1].empty();
        if (a == "--dismiss") {
            if (!given) return wrong("--dismiss needs the name of a button");
            dismiss.push_back(args[++i]);
            continue;
        }
        std::string* to = a == "--replay" ? &replay : a == "--record" ? &record : a == "--json" ? &json : a == "--open" ? &open :
            a == "--leave" ? &leave : a == "--accept" ? &known : a == "--accept-new" ? &fresh : a == "--picture" ? &picture : nullptr;
        if (!to && a != "--wait") return wrong("unknown option " + a + " (see --help)");
        // A file with the name of the next option helps nobody. If it has to be, ./--name works.
        if (!given || args[i + 1].starts_with("--")) return wrong(a + " needs a value");
        i++;
        if (to) { *to = args[i]; continue; }
        if (args[i].size() > 6 || args[i].find_first_not_of("0123456789") != std::string::npos) return wrong("--wait needs a number of milliseconds, 999999 at most");
        wait = std::stoi(args[i]);
    }
    if (replay.empty() == program.empty()) { std::fputs(usage, stderr); return 3; }
    // Only the findings go to standard output. The report would end up behind anything else.
    if (picture == "-" || record == "-" || fresh == "-") return wrong((picture == "-" ? "--picture" : record == "-" ? "--record" : "--accept-new") + std::string(" needs the name of a file"));
    if (!known.empty() && !fresh.empty()) return wrong("--accept-new reads the file as well, leave out --accept");
    // One would take the place of the other, and with it a saved walk or the reasons in a list.
    const std::pair<const char*, const std::string*> files[] = {{"--replay", &replay}, {"--accept", &known}, {"--accept-new", &fresh}, {"--record", &record}, {"--picture", &picture}, {"--json", &json}};
    for (size_t i = 0; i < std::size(files); i++) for (size_t k = i + 1; k < std::size(files); k++) {
        const std::string &a = *files[i].second, &b = *files[k].second;
        if (!a.empty() && !b.empty() && sameFile(a, b)) return wrong(std::string(files[i].first) + " and " + files[k].first + " name the same file");
    }

    // The program and the files it gets are somebody's work. A name in the wrong place must not cost them.
    for (const auto& [option, path] : files) if (path != &replay && path != &known && !path->empty()) for (const std::string& a : program) {
        std::error_code e;
        // Windows finds the program without its ending as well.
        if (std::filesystem::equivalent(place(a), place(*path), e) || std::filesystem::equivalent(place(a + ".exe"), place(*path), e)) return wrong(std::string(option) + " names a file of the program, " + a);
    }

    auto read = [](const std::string& path, auto&& reader) {
        const auto text = load(path);
        if (!text) throw std::runtime_error("cannot read " + path);
        try { return reader(*text); }
        catch (const std::exception& e) { throw std::runtime_error(path + ": " + printable(e.what())); }
    };
    // Before the walk, so that a typing error in the file does not cost one.
    std::vector<Accepted> accepted;
    bool starting = false;
    if (const std::string& path = known.empty() ? fresh : known; !path.empty()) {
        // A list that is there but cannot be read must not be replaced by a new one.
        std::error_code e;
        starting = !fresh.empty() && !std::filesystem::exists(place(path), e) && !e;
        if (!starting) accepted = read(path, readAccepted);
    }

    Recording r;
    if (!replay.empty()) {
        // A key that the walk would not have pressed shows only when it is followed.
        r = read(replay, [](const std::string& text) { Recording walk = readRecording(text); follow(walk); return walk; });
    } else {
        std::string refused;
        auto keys = openingKeys(open, refused);
        if (!keys) return wrong("--open does not send \"" + refused + "\"");
        auto out = openingKeys(leave, refused);
        if (!out) return wrong("--leave does not send \"" + refused + "\"");
        if ((!open.empty() && keys->empty()) || (!leave.empty() && out->empty())) return wrong(std::string(keys->empty() && !open.empty() ? "--open" : "--leave") + " names no key");
#ifdef _WIN32
        r = recordProgram(program, {wait, dismiss, *keys, *out, leave});
#else
        (void)wait;
        return wrong("walking a program needs Windows; --replay works here");
#endif
    }
    // From here on a file that cannot be written does not cost the findings.
    int lost = 0;
    auto written = [&](bool ok, const std::string& path) { if (!ok) lost = wrong("cannot write " + path); return ok; };
    auto fits = [&](const std::string& text, const std::string& path) {
        if (text.size() > maxJson) lost = wrong("cannot write " + path + ", with more than 64 MB nothing here could read it");
        return text.size() <= maxJson;
    };
    if (!record.empty()) if (const std::string walk = writeRecording(r); fits(walk, record)) written(save(record, walk), record);
    Report rep = judge(r);
    accept(r, rep, accepted);
    if (!fresh.empty()) {
        std::vector<Accepted> longer = accepted;
        const int n = addAccepted(rep, longer);
        const std::string list = n || starting ? writeAccepted(longer) : "";
        const bool saved = list.empty() || (fits(list, fresh) && written(replaceList(fresh, list), fresh));
        if (saved) accepted = std::move(longer);
        if (saved && n) std::fprintf(stderr, "rsnomouse: %d new in %s, please add the reasons\n", n, fresh.c_str());
        else if (saved && starting) std::fprintf(stderr, "rsnomouse: no fault to accept, %s is an empty list\n", fresh.c_str());
        rep = judge(r);
        accept(r, rep, accepted);
    }
    if (!picture.empty()) {
        const Image drawn = drawFindings(r, rep);
        if (drawn.pixels.empty()) std::fputs("rsnomouse: no window, so no picture\n", stderr);
        else written(save(picture, writePng(drawn)), picture);
    }
    if (json != "-") std::fputs(textReport(r, rep).c_str(), stdout);
    if (github) std::fputs(githubReport(r, rep).c_str(), json == "-" ? stderr : stdout);
    if (!json.empty()) written(save(json, jsonReport(r, rep)), json);
    return lost ? lost : rep.exitCode();
}

static int guarded(const std::vector<std::string>& args) {
    try { return run(args); }
    catch (const std::exception& e) { std::fprintf(stderr, "rsnomouse: %s\n", e.what()); return 3; }
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    const unsigned before = prepareConsole();
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) args.push_back(toUtf8(argv[i]));
    const int code = guarded(args);
    std::fflush(stdout);             // what is still on its way is UTF-8
    leaveConsole(before);
    return code;
}
#else
int main(int argc, char** argv) { return guarded({argv + 1, argv + argc}); }
#endif
