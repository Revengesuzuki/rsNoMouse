# Plan

What rsNoMouse does and by which rules is in [docs/design.md](docs/design.md). The finished rounds of work are in [docs/history.md](docs/history.md), the measurement planned for January is in [docs/measurement.md](docs/measurement.md).

## State, 31 December 2026

- This repository has been public since 31 December. GitHub Actions is on. A push that touches the code starts the tests on Linux, unless its message has `[skip ci]`. The tests on Windows are started by hand.
- 3.0.1 is the last release, fixes only. 3.0.0 has the code of 0.4.4 with another number, which brings 20 projects to one version. 0.4.4 came out a few hours before it, because 0.4.3 can start a program of the same name from the folder of rsNoMouse or the current one.
- The tests for `src` and for both files in `win`, those with stand-ins for Windows, pass on Linux with GCC and Clang. `tests/whole_test.cpp` has a pair of windows for each of the eight verdicts, one that gets it and one that does not.
- 257 of the 371 saved walks were judged again with the draft on 26 December. Reports, findings and pictures are the same as with `d67d813`, byte for byte. 209 of them were at hand once more late that night, with the same result. The other 114, 43 of programs and 71 of dialogs, come from runs whose files GitHub had already deleted. All walks are kept outside this repository, because they name the programs. On 27 December none was at hand, and GitHub has none left. Since then only `main.cpp`, `json.cpp`, `json.h`, `recording.cpp`, `accept.cpp`, `report.cpp` and `report.h` have changed in `src`. They judge nothing. On 31 December `judge.cpp` changed as well, and nothing could be judged again, because no walk is at hand. A saved walk with a name or an id of more than 4000 bytes is read with a shorter one since 0.4.4.
- [docs/rules.md](docs/rules.md) names the code and a test for each rule. Whoever changes a rule changes that line too.
- Every source file has been taken apart one change at a time now, and the code that reads files has had damaged ones of every kind. The history has both. Nothing is open there.

## Waiting for the owner

The owner said on 31 December that nothing on the list of open work is to be left out. That covered 1, 3, 4 and 5 of the list as it was then, and all four are done, see the history:

- 1: `options.cmake` calls `chmod` itself, a name in `numberPads` is another one, `options` ran as a user without rights, and the script of the Action ran with PowerShell and stand-ins.
- 3: `dialog()` no longer returns the walked window.
- 4: `stuck()` sees controls that had the focus before. Such a control is "unsure" and not a "trap", because the one saved walk with a new trap is no longer at hand and nobody could look it up.
- 5: the parts of Windows' file dialog are "unsure" in every case. For a box that only shows text the sentence changed.

Two things are still not allowed, because the owner has not been told what they are:

1. The small run with the first 12 programs of the [measurement](docs/measurement.md) on GitHub's Windows machine.
2. The measurement with 56 programs. For both the list of programs is kept outside this repository, with the words that strike a program and the programs walked before. If that is lost, a new draw by the same rules is needed, with a new SHA-256 written down before the run.

One thing was added to the list after his answer and stays a known limit: a made-up saved walk of 24 MB with 6000 names of 4000 bytes is judged for 150 seconds. `plain()` in `src/judge.cpp` cleans the same names again and again. Keeping the cleaned names would help, and no verdict would change.

## Tried on Windows on 31 December

The tests ran twenty times on `windows-latest`, without other programs, the last seven times with the Action. The last run, on `503f442`, the code of 3.0.1, passed all 35, the two new scripts and the trial of the Action. 26 of the 35 tests use a planted window and one the window of `docs/action-example`. Nine runs were red, one on purpose, two for a fault that they found, and six for mistakes in a test. One more was stopped, because a new test took too long. That covers:

- a second `--leave` key after another window came up (`minimizer`)
- the four newest windows: `letters`, `clock`, `closing` and `palette`
- everything that changed in `src` since 0.4.3, through `core` and `files`, links to a list and a link in the way of the new list among it
- a missing program as exit code 3, and the new list in the place of the old one, through `files`
- which program starts when only its name is given, batch files, and libraries with a borrowed name, through `search`
- a control that keeps Tab after the only other one had the focus (`couple`), a radio group that Tab leaves out next to one that it enters (`faults`), and several runs that add to one list at the same moment
- what a run leaves behind (`tests/harmless.ps1`): files, settings, keys, libraries, programs and connections, also when another window takes the front and when the run is ended while a key is down
- the build step of the Action next to 667 programs and 3432 libraries with borrowed names (`tests/calling.ps1`)
- the Action from inside this repository: five calls with the results 1, 0, 0, 3 and 0, the last with arguments that PowerShell could take for commands, its picture, its report and the empty output
- the build with Visual Studio, and `options.cmake`, `files.cmake`, `action.cmake` and `measure.cmake`
- the package on a second machine that has no source and no build of it, with the commands of the README: the picture, the list, a saved walk, `--dismiss`, `--leave`, `--open`, `--wait` and the wrong inputs

## Not tried on Windows yet

- what no planted window shows: a program or a window that takes seconds for each answer, more than 25 keys for `--open`, a focus that only Win32 knows, and everything that needs a very bad moment. The first two would cost about half a minute each
- rule 17 as it is now, for controls that a program makes anew. A saved walk shows one of the faults behind it, but only the tests with stand-ins show that they are gone. A real list that scrolls and a toolbar that is drawn anew are still to be seen
- an output that names the program after a real walk. It is refused before anything starts, and that is what the test shows

## Next

1. Nothing is planned. The work on this project ended with 3.0.1. If a fault turns up later: a failing test first, then the fix, then the tests on both systems.
2. After a change in how `src` judges, the saved walks have to be judged again, if they turn up. 257 of them were handed to the owner as a file on 26 December.
3. If the owner agrees: the small run, the measurement, and the six walks that rules 44, 45, 47 and 49 are for. After the measurement the rule for boxes with a unit in their name, chosen in the history under "A key in brackets, or a unit".
4. Runs on Windows take less than ten minutes. The standard machines of GitHub [cost nothing](https://docs.github.com/en/billing/concepts/product-billing/github-actions) in a public repository, larger ones do, so only `windows-latest` and `ubuntu-latest` are used.

## Dates

The owner changed them on 31 December, once more at 4:17. All dates from before are void.

- 1 January, midnight: end of work on what is still open. If the runs of the measurement are not allowed by then, it is dropped and the README stays as it is.
- 2 to 4 January: checks and fixes only.
- 5 January at the latest: 3.0.0, straight from 0.4, as soon as everything below holds, and the last README together with it. The changelog will say that the number was chosen to bring 20 projects to the same version, and not for a break in this one.
- 7 January, 0:00: everything is finished.

A date does not loosen what stands below.

The goal: at most 1 wrong alarm in 10. If it is missed, the README prints the measured number and the weak toolkits stay in "not checked".

## What 3.0.0 needed

| | On 31 December |
|---|---|
| two full checks in a row that find nothing | the thirteenth and the fourteenth, with `src/judge.cpp`, on the code of 0.4.4. 3.0.0 changes only the number |
| the tests on `main` pass on every system that is supported | ten of ten on Linux, 35 of 35 on Windows |
| the package tried in a clean place | with the package of 3.0.0, on a machine of its own |
| the commands of the README tried | on Linux and on Windows, with a planted window in the place of `MyApp.exe`. The steps under "Build" ran on both as part of the tests |
| the Action tried in a public example of its own | [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example), first with `v0.4.4`: four steps with the results 0, 1, 0 and 3, as expected |
| damaged, empty, very large and hostile files: no crash, and no file of the user harmed | see the history. A hostile walk can take minutes, see above |
| no pull request and no draft left | none |
| README, changelog and known limits up to date | done |

What it does not have: a walk of a real program with 0.4.2 or later, and a measured rate of wrong alarms.
