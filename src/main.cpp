// SPDX-License-Identifier: GPL-3.0-or-later
#include "accept.h"
#include "json.h"
#include "keys.h"
#include "picture.h"
#include "plan.h"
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
R"(rsNoMouse walks a window with Tab and lists the controls that never get the focus
or do not show it.

  rsnomouse [options] -- program.exe [arguments]    start a program and walk its window
  rsnomouse [options] --replay file                 judge a saved walk again

  --windows file    walk several windows, each with a new start of the program, see below
  --wait ms         time for the window to come up (default 3000)
  --open "keys"     press these first, for example "alt+t o" or "ctrl+f"
  --dismiss name    press this button first, for example "Skip" in a welcome dialog,
                    once more for each further button
  --leave "keys"    for editors that keep Tab: the keys that lead out, for example "ctrl+m"
  --record file     save the walk, for --replay
  --accept file     faults listed there do not count, see below
  --accept-new file add the faults of this run to such a file, or start one
  --strict          a control that Tab never reaches, or that does not show the focus,
                    is a fault, exit code 1
  --picture file    save a PNG of the window with the findings marked
  --path file       save a PNG with the way of Tab drawn into it, and list the stops
  --json file       write the findings as JSON, - for standard output
  --github          also print GitHub annotations
  --version, --help

Exit code: 0 no new fault, 1 fault found, 2 something could not be checked,
3 wrong option, missing program, or a file that cannot be read or written.

The file with accepted findings is JSON. Each entry has "verdict", "what" and "where"
as in the report, and a "reason". A * in "what" and "where" stands for any text,
and ** for a star.
The file for --windows is JSON as well: {"format": 1, "windows": [{"name": "main"},
{"name": "find", "open": "ctrl+f"}]}. Each window needs a "name". "open", "leave", "wait",
and the lists "dismiss" and "arguments" do what the options do for this window alone, and
"title" is what its title has to be. Files get the name: window.png becomes window-find.png.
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
    std::string replay, record, json, open, leave, known, fresh, picture, way, windows;
    std::vector<std::string> program, dismiss;
    int wait = 3000;
    bool github = false, strict = false;
    auto wrong = [](const std::string& why) { std::fprintf(stderr, "rsnomouse: %s\n", why.c_str()); return 3; };

    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--") { program.assign(args.begin() + long(i) + 1, args.end()); break; }
        if (a == "--help" || a == "-h") { std::fputs(usage, stdout); return 0; }
        if (a == "--version") { std::puts("rsnomouse " RSNOMOUSE_VERSION); return 0; }
        if (a == "--github") { github = true; continue; }
        if (a == "--strict") { strict = true; continue; }
        const bool given = i + 1 < args.size() && !args[i + 1].empty();
        if (a == "--dismiss") {
            if (!given) return wrong("--dismiss needs the name of a button");
            dismiss.push_back(args[++i]);
            continue;
        }
        std::string* to = a == "--replay" ? &replay : a == "--record" ? &record : a == "--json" ? &json : a == "--open" ? &open :
            a == "--leave" ? &leave : a == "--accept" ? &known : a == "--accept-new" ? &fresh : a == "--picture" ? &picture : a == "--path" ? &way : a == "--windows" ? &windows : nullptr;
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
    if (picture == "-" || way == "-" || record == "-" || fresh == "-") return wrong((picture == "-" ? "--picture" : way == "-" ? "--path" : record == "-" ? "--record" : "--accept-new") + std::string(" needs the name of a file"));
    if (!known.empty() && !fresh.empty()) return wrong("--accept-new reads the file as well, leave out --accept");
    if (!windows.empty() && (!open.empty() || !leave.empty() || !dismiss.empty())) return wrong("with --windows the keys and buttons stand in the file");

    auto read = [](const std::string& path, auto&& reader) {
        const auto text = load(path);
        if (!text) throw std::runtime_error("cannot read " + path);
        try { return reader(*text); }
        catch (const std::exception& e) { throw std::runtime_error(path + ": " + printable(e.what())); }
    };
    // Without a plan there is one window, and it has no name.
    std::vector<PlanWindow> plan(1);
    if (!windows.empty()) plan = read(windows, readPlan);
    else plan[0] = {"", open, leave, dismiss, {}, "", {}};
    const bool several = !windows.empty();

    // One would take the place of the other, and with it a saved walk or the reasons in a list.
    struct File { const char* option; std::string path; bool input; };
    std::vector<File> files;
    auto file = [&](const char* option, const std::string& path, bool input) { if (!path.empty()) files.push_back({option, path, input}); };
    for (const PlanWindow& w : plan) file("--replay", replay.empty() ? "" : fileFor(replay, w.name), true);
    file("--windows", windows, true);
    file("--accept", known, true);
    file("--accept-new", fresh, false);
    for (const PlanWindow& w : plan) file("--record", record.empty() ? "" : fileFor(record, w.name), false);
    for (const PlanWindow& w : plan) file("--picture", picture.empty() ? "" : fileFor(picture, w.name), false);
    for (const PlanWindow& w : plan) file("--path", way.empty() ? "" : fileFor(way, w.name), false);
    file("--json", json, false);
    for (size_t i = 0; i < files.size(); i++) for (size_t k = i + 1; k < files.size(); k++)
        if (!(files[i].input && files[k].input && several) && sameFile(files[i].path, files[k].path)) return wrong(std::string(files[i].option) + " and " + files[k].option + " name the same file");

    // The program and the files it gets are somebody's work. A name in the wrong place must not cost them.
    std::vector<std::string> theirs = program;
#ifdef _WIN32
    if (!program.empty()) if (const std::string found = programPath(program[0]); !found.empty()) theirs.push_back(found);
#endif
    for (const PlanWindow& w : plan) theirs.insert(theirs.end(), w.arguments.begin(), w.arguments.end());
    for (const File& f : files) if (!f.input) for (const std::string& a : theirs) {
        std::error_code e;
        // Windows finds the program without its ending as well.
        if (std::filesystem::equivalent(place(a), place(f.path), e) || std::filesystem::equivalent(place(a + ".exe"), place(f.path), e)) return wrong(std::string(f.option) + " names a file of the program, " + a);
    }

    // Before the walk, so that a typing error in the file does not cost one.
    std::vector<Accepted> accepted;
    bool starting = false;
    if (const std::string& path = known.empty() ? fresh : known; !path.empty()) {
        // A list that is there but cannot be read must not be replaced by a new one.
        std::error_code e;
        starting = !fresh.empty() && !std::filesystem::exists(place(path), e) && !e;
        if (!starting) accepted = read(path, readAccepted);
    }

    std::vector<Recording> walks;
    if (!replay.empty()) {
        // A key that the walk would not have pressed shows only when it is followed.
        for (const PlanWindow& w : plan) walks.push_back(read(fileFor(replay, w.name), [](const std::string& text) { Recording walk = readRecording(text); follow(walk); return walk; }));
    } else {
        std::vector<std::pair<std::vector<Chord>, std::vector<Chord>>> keys;
        // All of them before the first window, so that a typing error in the last one does not cost the walks.
        for (const PlanWindow& w : plan) {
            const std::string at = several ? "window \"" + w.name + "\": \"" : "--";
            std::string refused;
            auto in = openingKeys(w.open, refused);
            if (!in) return wrong(at + "open" + (several ? "\"" : "") + " does not send \"" + refused + "\"");
            auto out = openingKeys(w.leave, refused);
            if (!out) return wrong(at + "leave" + (several ? "\"" : "") + " does not send \"" + refused + "\"");
            if ((!w.open.empty() && in->empty()) || (!w.leave.empty() && out->empty())) return wrong(at + (in->empty() && !w.open.empty() ? "open" : "leave") + (several ? "\"" : "") + " names no key");
            keys.push_back({std::move(*in), std::move(*out)});
        }
#ifdef _WIN32
        std::vector<std::vector<std::string>> commands(plan.size(), program);
        for (size_t i = 0; i < plan.size(); i++) {
            commands[i].insert(commands[i].end(), plan[i].arguments.begin(), plan[i].arguments.end());
            checkCommand(commands[i]);
        }
        for (size_t i = 0; i < plan.size(); i++) {
            const PlanWindow& w = plan[i];
            if (several) std::fprintf(stderr, "rsnomouse: window %d of %d, %s\n", int(i + 1), int(plan.size()), w.name.c_str());
            try { walks.push_back(recordProgram(commands[i], {w.wait.value_or(wait), w.dismiss, keys[i].first, keys[i].second, w.leave})); }
            catch (const std::exception& e) {
                if (!i) throw;
                // The windows before this one have been walked, and their findings stay.
                walks.emplace_back().program = walks[0].program;
                walks.back().problem = printable(e.what());
            }
            if (picture.empty() && way.empty()) walks.back().shot = {};     // thirty large windows would fill the memory for nothing
        }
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
    std::vector<File> there;
    auto own = [&](const char* option, const std::string& path) {
        for (const File& f : there) if (path != "-" && sameFile(f.path, path)) { lost = wrong(std::string(f.option) + " and " + option + " name the same file, only " + f.option + " was written"); return false; }
        there.push_back({option, path, false});
        return true;
    };
    if (!record.empty()) for (size_t i = 0; i < plan.size(); i++) {
        const std::string path = fileFor(record, plan[i].name);
        if (const std::string walk = writeRecording(walks[i]); fits(walk, path) && own("--record", path)) written(save(path, walk), path);
    }
    std::vector<Report> plain, reps;     // without the list, and with it
    for (const Recording& r : walks) { plain.push_back(judge(r)); plain.back().strict = strict; }
    if (several) for (size_t i = 0; i < plan.size(); i++) checkPlace(plan, walks, i, plain[i]);
    auto acceptNow = [&] { reps = plain; acceptAll(walks, reps, accepted); };
    acceptNow();
    if (!fresh.empty()) {
        std::vector<Accepted> longer;
        int n = 0;
        auto grow = [&] {
            longer = accepted;
            n = 0;
            for (size_t i = 0; i < walks.size(); i++) {
                // Two windows of a plan can show the same fault. The entry for the first covers the second.
                Report rep = plain[i];
                accept(walks[i], rep, longer);
                n += addAccepted(rep, longer);
            }
        };
        grow();
        bool told = false;           // why there is no new list
        auto text = [&]() -> std::optional<std::string> {
            // A walk takes its time, and another run may have added to the list since this one read it.
            try {
                std::error_code e;
                if (std::filesystem::exists(place(fresh), e)) if (std::vector<Accepted> now = read(fresh, readAccepted); starting || writeAccepted(now) != writeAccepted(accepted)) {
                    starting = false;
                    accepted = std::move(now);
                    acceptNow();
                    grow();
                }
            } catch (const std::exception& e) { lost = wrong(e.what()); told = true; return std::nullopt; }
            if (!n && !starting) return std::nullopt;
            std::string list = writeAccepted(longer);
            if (told = !fits(list, fresh); told) return std::nullopt;
            return list;
        };
        const bool saved = (!n && !starting) || (own("--accept-new", fresh) && written(replaceList(fresh, text), fresh) && !told);
        if (saved) accepted = std::move(longer);
        if (saved && n) std::fprintf(stderr, "rsnomouse: %d new in %s, please add the reasons\n", n, fresh.c_str());
        else if (saved && starting) std::fprintf(stderr, "rsnomouse: no fault to accept, %s is an empty list\n", fresh.c_str());
        acceptNow();
    }
    auto draw = [&](const char* option, const std::string& name, size_t i, const Image& drawn, const char* without) {
        const std::string to = fileFor(name, plan[i].name);
        if (drawn.pixels.empty()) std::fprintf(stderr, "rsnomouse: no %s%s, so no picture\n", without, several ? (" for " + plan[i].name).c_str() : "");
        else if (own(option, to)) written(save(to, writePng(drawn)), to);
    };
    if (!picture.empty()) for (size_t i = 0; i < plan.size(); i++) draw("--picture", picture, i, drawFindings(walks[i], reps[i]), "window");
    if (!way.empty()) for (size_t i = 0; i < plan.size(); i++) draw("--path", way, i, drawPath(walks[i], reps[i]), reps[i].order.empty() ? "order of Tab" : "window");
    std::string text, notes, data;
    std::vector<std::string> names;
    for (size_t i = 0; i < plan.size(); i++) {
        if (several) text += "=== " + plan[i].name + " ===\n";
        text += textReport(walks[i], reps[i]);
        if (!way.empty()) text += "\n" + orderList(walks[i], reps[i]);
        if (several) text += "\n";
        if (github) notes += githubReport(walks[i], reps[i]);
        if (!json.empty()) data += several ? std::string(i ? ",\n" : "") + "{\"name\":" + quoteJson(plan[i].name) + "," + jsonReport(walks[i], reps[i]).substr(1) : jsonReport(walks[i], reps[i]);
        names.push_back(plan[i].name);
    }
    if (several) {
        const std::vector<std::string> missing = notInPlan(plan, walks);
        text += planSummary(names, reps, missing);
        std::string list;
        for (const std::string& s : missing) list += (list.empty() ? "" : ",") + quoteJson(s);
        data = "{\"exit\":" + std::to_string(exitCode(reps)) + ",\"notInPlan\":[" + list + "],\"windows\":[\n" + data + "]}\n";
    }
    bool shown = json == "-" || print(text);
    if (github && json == "-") std::fputs(notes.c_str(), stderr);
    else if (github && shown) shown = print(notes);
    written(shown, "the report to standard output");
    if (!json.empty() && own("--json", json)) written(save(json, data), json);
    return lost ? lost : exitCode(reps);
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
