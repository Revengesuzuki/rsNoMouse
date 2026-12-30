# Plan

What rsNoMouse does and by which rules is in [docs/design.md](docs/design.md). The finished rounds of work are in [docs/history.md](docs/history.md), the measurement planned for January is in [docs/measurement.md](docs/measurement.md).

## State, 31 December 2026

- This repository has been public since 31 December. GitHub Actions is switched off in its settings, so a push starts nothing, and the runs below need it switched on first.
- 0.4.3 is the last release. `draft-0.4.4` holds the next version, fixes only. It is not merged and was not built on GitHub. `main` got the pictures of the README on 27 December and was then merged into the draft, so nothing stands in the way of the merge later.
- The tests for `src` and for both files in `win`, those with stand-ins for Windows, pass on Linux with GCC and Clang. `tests/whole_test.cpp` has a pair of windows for each of the eight verdicts, one that gets it and one that does not.
- 257 of the 371 saved walks were judged again with the draft on 26 December. Reports, findings and pictures are the same as with `d67d813`, byte for byte. 209 of them were at hand once more late that night, with the same result. The other 114, 43 of programs and 71 of dialogs, come from runs whose files GitHub had already deleted. All walks are kept outside this repository, because they name the programs. On 27 December none was at hand, and GitHub has none left. Since then only `main.cpp`, `json.cpp`, `json.h`, `recording.cpp` and `accept.cpp` have changed in `src`. They judge nothing, but a saved walk with a name or an id of more than 4000 bytes is read with a shorter one now.
- [docs/rules.md](docs/rules.md) names the code and a test for each rule. Whoever changes a rule changes that line too.
- Every source file has been taken apart one change at a time now, and the code that reads files has had damaged ones of every kind. The history has both. Nothing is open there.

## Waiting for the owner

Five things wait for a yes, and nobody does them another way before:

1. Two small corrections and two runs. In `tests/options.cmake`, `file(CHMOD ...)` becomes a call of `chmod`, because CMake refuses to change a file that it cannot read. Until then the test `options` fails for everybody but an administrator, on the Linux machine of GitHub as well. In `src/judge.cpp`, a name in `numberPads` changes because Clang warns about it, for Linux and for Windows alike. Then `options` runs once as a user without rights, and the script of the Action once with PowerShell and a stand-in for the program.
2. The small run with the first 12 programs of the [measurement](docs/measurement.md) on GitHub's Windows machine.
3. The web window in `src/judge.cpp`: `dialog()` returns the window itself, and a page that is mostly unknown is called clean. The file stays as it is until then.
4. A trap that is not seen, in `stuck()` in `src/judge.cpp`. If the focus never comes back out of a control, the tool asks whether other controls wait. It counts the stops of Tab and the controls that never had the focus, and leaves out the first control and those that only Shift+Tab reached. So a window with two controls, where Tab goes from the first into the second and stays there, ends with exit code 0. The same happens if only Shift+Tab leads out and reaches all the others that way: no doubt is reported. In a copy the condition was changed so that controls that had the focus count as well. All tests pass with it, and 3 of 209 saved walks change: one gets a `trap`, two get an `unsure`. In the one with the trap the focus goes from a list into a box for a path, and no key gets it out. Nobody has looked that up in the source code of the program yet. Until this is allowed the README names the gap.
5. Rules 18 and 23 in [design.md](docs/design.md) promise more than `src/judge.cpp` does. Parts of Windows' own file dialog and boxes that only show text are to be "unsure" at most. That holds if Tab leaves them out. If one of them gets the focus and has no name, `names()` calls it "no name", and `stuck()` can call a part of the file dialog a "trap". Both end with exit code 1. Either the code follows the rules, or the rules say "if Tab leaves it out". For the file dialog the code should change, because the program cannot correct what belongs to Windows. For the box the sentence should change, because a box without a name is a fault even if it only shows text.

The measurement with 56 programs needs a yes of its own.

After the first yes: corrections, tests on Linux, one Windows run with `action` switched on, then the list below, merge, 0.4.4 as a pre-release. After the second: the small run from the tag `v0.4.3`. The list of programs is kept outside this repository too, with the words that strike a program and the programs walked before. If all that is lost, a new draw by the same rules is needed, with a new SHA-256 written down before the run.

## Not tried on Windows yet

All of it waits for the run before 0.4.4:

- a second `--leave` key after another window came up, with the new planted window `minimizer`
- the corrections in `src/main.cpp` and `src/json.cpp` of 27 December: two options that name one file, a free name for the new list, a folder in the place of a file, a file that is not UTF-8, a file with more than a million values or 64 MB
- a missing program as exit code 3, and the new list taking the place of the old one, on a real Windows (Wine did both)
- the changed Action: a folder for each version, the empty output `report`, and the place of the program with another generator. Only its two calls of CMake ran, on Linux
- everything that changed in `win` since 0.4.3. The changelog lists it, and Linux only shows what the code makes of an answer
- the four newest planted windows: `letters` (a menu with letters other than A to Z), `clock` (a second taskbar), `closing` (the window closes during the walk) and `palette` (nobody asks a window next door for its keys). GCC 13 of mingw builds them on Linux without a warning, and all the rest of the Windows side too. Visual Studio has not seen them, and nobody has seen them on a screen
- what no planted window shows: a program or a window that takes seconds for each answer, more than 25 keys for `--open`, a focus that only Win32 knows, and everything that needs a very bad moment. The first two would cost about half a minute each
- rule 17 as it is now, for controls that a program makes anew. A saved walk shows one of the faults behind it, but only the tests with stand-ins show that they are gone. A real list that scrolls and a toolbar that is drawn anew are still to be seen
- the sentence at the top of the README about the Windows side. It goes out after that run
- the build with Visual Studio, and `tests/options.cmake`, `files.cmake`, `action.cmake` and `measure.cmake` there

## Next

Everything that does not depend on the owner, on Windows or on real programs is done as of 31 December. What follows waits for one of them.

1. Until 10 January no new features, only fixes. After a change in how `src` judges, the saved walks have to be judged again. For that the 257 have to be at hand first, see above.
2. The six walks that rules 44, 45, 47 and 49 are for, and the second Qt program, if the owner agrees. They can go into the Windows run before 0.4.4. They are no part of the measurement.
3. The small run and then the measurement. After it the rule for boxes with a unit in their name, chosen in the history under "A key in brackets, or a unit".
4. Try the Action from another repository, once 0.4.4 is out. This one had to be public for that, and it is now.
5. Runs on Windows: the tests take about five minutes. The standard machines of GitHub [cost nothing](https://docs.github.com/en/billing/concepts/product-billing/github-actions) in a public repository, larger ones do, so only `windows-latest` and `ubuntu-latest` are used. The next run is the one before the final version, unless a fix needs it.

## Dates

- 10 January: if the runs are not allowed by then, the measurement is dropped and the README stays as it is. If wrong alarms are well above 1 in 10 by then, the README says so.
- 20 January: end of new work.
- From 21 January: checks and fixes only. Final version on 23 January, last day 25 January.

The goal: at most 1 wrong alarm in 10. If it is missed, the README prints the measured number and the weak toolkits stay in "not checked".
