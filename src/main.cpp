// SPDX-License-Identifier: GPL-3.0-or-later
#include "accept.h"
#include "json.h"
#include "keys.h"
#include "picture.h"
#include "report.h"
#ifdef _WIN32
#include "../win/session.h"
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#endif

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

// A report that nobody gets is a lost finding. A program without a console may have started this one with no output at all, that is no loss.
static bool print(const std::string& text) {
#ifdef _WIN32
    if (_fileno(stdout) < 0) return true;
#endif
    return save("-", text);
}

// Makes an empty file, but only if nothing has that name.
static bool claim(const std::string& path) {
#ifdef _WIN32
    // Windows would go through a link to nothing and make the file behind it.
    std::error_code e;
    if (std::filesystem::symlink_status(place(path), e).type() != std::filesystem::file_type::not_found) return false;
    int f = -1;
    if (_wsopen_s(&f, place(path).c_str(), _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _SH_DENYNO, _S_IREAD | _S_IWRITE)) return false;
    _close(f);
#else
    const int f = ::open(place(path).c_str(), O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (f < 0) return false;
    ::close(f);
#endif
    return true;
}

// Reasons in a list were written by hand. The old list goes only when the new one is on the disk.
// The new text is asked for once no other run can replace the list any more. Without a text it stays as it is.
template <class F> static bool replaceList(std::string path, F&& text) {
    std::error_code e;
    using Kind = std::filesystem::file_type;
    auto kind = [](const std::filesystem::path& p) { std::error_code none; return std::filesystem::symlink_status(p, none).type(); };
    // A link stays one, and the list that it leads to is replaced.
    Kind now = kind(place(path));
    if (now == Kind::symlink) {
        std::filesystem::path end = std::filesystem::weakly_canonical(place(path), e);
        // One that leads to nothing yet is still a link here, and the list starts where it leads.
        now = kind(end);
        for (int i = 0; i < 40 && !e && now == Kind::symlink; i++) { end = end.parent_path() / std::filesystem::read_symlink(end, e); now = kind(end); }
        const std::u8string real = end.u8string();
        path.assign(real.begin(), real.end());
    }
    if (e || now == Kind::symlink || now == Kind::none) return false;     // nobody could say what is there
    // Two runs may want to add to one list. The second waits until the file of the first has taken the place of the list.
    std::string fresh = path + ".new";
    for (const auto start = std::chrono::steady_clock::now(); !claim(fresh);) {
        if (std::chrono::steady_clock::now() - start < std::chrono::seconds(1)) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); continue; }
        // It does not go away, so it is somebody's own. A link to nothing is taken as well.
        if (now = kind(place(fresh)); now == Kind::none || now == Kind::not_found) return false;
        fresh += "_";
    }
    const std::optional<std::string> list = text();
    if (!list) { std::filesystem::remove(place(fresh), e); return true; }
    bool done = save(fresh, *list);
    if (done && std::filesystem::exists(place(path), e)) done = bool(std::ofstream(place(path), std::ios::binary | std::ios::app));
    // Whoever could read the old one can read the new one. Where a disk knows no such rights this fails, and nothing is lost.
    if (const auto old = std::filesystem::status(place(path), e); done && old.type() == Kind::regular) std::filesystem::permissions(place(fresh), old.permissions(), e);
    // Windows does not replace a file while another run is reading it. That takes a moment, an open editor stays.
    for (int i = 0; done; i++) {
        std::filesystem::rename(place(fresh), place(path), e);
        if (!e || i == 50) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    done = done && !e;
    if (!done) std::filesystem::remove(place(fresh), e);
    return done;
}

static std::optional<std::string> load(const std::string& path) {
    std::ifstream f(place(path), std::ios::binary);
    std::error_code e;
    // Another run may be putting a new list there at this moment.
    for (int i = 0; !f && i < 10 && std::filesystem::exists(place(path), e); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); f.clear(); f.open(place(path), std::ios::binary); }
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
    auto name = [&](const std::string& s) { return std::filesystem::absolute(place(s), e).lexically_normal().native(); };
#ifdef _WIN32
    // Neither file is there yet, and Windows makes one file of List.json and list.json.
    return sameName(name(a), name(b));
#else
    return name(a) == name(b);
#endif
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
    std::vector<std::string> theirs = program;
#ifdef _WIN32
    if (!program.empty()) if (const std::string found = programPath(program[0]); !found.empty()) theirs.push_back(found);
#endif
    for (const auto& [option, path] : files) if (path != &replay && path != &known && !path->empty()) for (const std::string& a : theirs) {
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
    // Two names can lead to one file in ways that show only when it is there, through a link to nothing for example.
    std::vector<const std::pair<const char*, const std::string*>*> there;
    auto own = [&](const std::string& path) {
        const auto* mine = std::find_if(std::begin(files), std::end(files), [&](const auto& f) { return f.second == &path; });
        for (const auto* f : there) if (path != "-" && sameFile(*f->second, path)) { lost = wrong(std::string(f->first) + " and " + mine->first + " name the same file, only " + f->first + " was written"); return false; }
        there.push_back(mine);
        return true;
    };
    if (!record.empty()) if (const std::string walk = writeRecording(r); fits(walk, record) && own(record)) written(save(record, walk), record);
    Report rep = judge(r);
    accept(r, rep, accepted);
    if (!fresh.empty()) {
        std::vector<Accepted> longer;
        int n = 0;
        auto grow = [&] { longer = accepted; n = addAccepted(rep, longer); };
        grow();
        bool told = false;           // why there is no new list
        auto text = [&]() -> std::optional<std::string> {
            // A walk takes its time, and another run may have added to the list since this one read it.
            try {
                std::error_code e;
                if (std::filesystem::exists(place(fresh), e)) if (std::vector<Accepted> now = read(fresh, readAccepted); starting || writeAccepted(now) != writeAccepted(accepted)) {
                    starting = false;
                    accepted = std::move(now);
                    rep = judge(r);
                    accept(r, rep, accepted);
                    grow();
                }
            } catch (const std::exception& e) { lost = wrong(e.what()); told = true; return std::nullopt; }
            if (!n && !starting) return std::nullopt;
            std::string list = writeAccepted(longer);
            if (told = !fits(list, fresh); told) return std::nullopt;
            return list;
        };
        const bool saved = (!n && !starting) || (own(fresh) && written(replaceList(fresh, text), fresh) && !told);
        if (saved) accepted = std::move(longer);
        if (saved && n) std::fprintf(stderr, "rsnomouse: %d new in %s, please add the reasons\n", n, fresh.c_str());
        else if (saved && starting) std::fprintf(stderr, "rsnomouse: no fault to accept, %s is an empty list\n", fresh.c_str());
        rep = judge(r);
        accept(r, rep, accepted);
    }
    if (!picture.empty()) {
        const Image drawn = drawFindings(r, rep);
        if (drawn.pixels.empty()) std::fputs("rsnomouse: no window, so no picture\n", stderr);
        else if (own(picture)) written(save(picture, writePng(drawn)), picture);
    }
    bool shown = json == "-" || print(textReport(r, rep));
    if (github && json == "-") std::fputs(githubReport(r, rep).c_str(), stderr);
    else if (github && shown) shown = print(githubReport(r, rep));
    written(shown, "the report to standard output");
    if (!json.empty() && own(json)) written(save(json, jsonReport(r, rep)), json);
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
