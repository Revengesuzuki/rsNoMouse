# Plan

What rsNoMouse does and by which rules is in [docs/design.md](docs/design.md). The finished rounds of work are in [docs/history.md](docs/history.md), the measurement planned for January is in [docs/measurement.md](docs/measurement.md).

## State, 31 December 2026

- This repository has been public since 31 December. GitHub Actions is on. A push that touches the code starts the tests on Linux, unless its message has `[skip ci]`. The tests on Windows are started by hand.
- 0.4.3 is the last release. `draft-0.4.4` holds the next version, fixes only. It is not merged. On 31 December `7ac1836` passed all 32 tests on Windows, built with Visual Studio. On Linux it passed nine of ten. The tenth is `options`, for the reason under 1 below, so the merge and the release wait for that. `main` got the pictures of the README on 27 December and was then merged into the draft, so nothing stands in the way of the merge later.
- The tests for `src` and for both files in `win`, those with stand-ins for Windows, pass on Linux with GCC and Clang. `tests/whole_test.cpp` has a pair of windows for each of the eight verdicts, one that gets it and one that does not.
- 257 of the 371 saved walks were judged again with the draft on 26 December. Reports, findings and pictures are the same as with `d67d813`, byte for byte. 209 of them were at hand once more late that night, with the same result. The other 114, 43 of programs and 71 of dialogs, come from runs whose files GitHub had already deleted. All walks are kept outside this repository, because they name the programs. On 27 December none was at hand, and GitHub has none left. Since then only `main.cpp`, `json.cpp`, `json.h`, `recording.cpp`, `accept.cpp`, `report.cpp` and `report.h` have changed in `src`. They judge nothing, but a saved walk with a name or an id of more than 4000 bytes is read with a shorter one now.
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

After the first yes: corrections, tests on Linux, one Windows run with `action` switched on, then merge. That is a version of its own only if it comes well before 3.0.0, see the dates. After the second: the small run from the tag `v0.4.3`. The list of programs is kept outside this repository too, with the words that strike a program and the programs walked before. If all that is lost, a new draw by the same rules is needed, with a new SHA-256 written down before the run.

## Tried on Windows on 31 December

The ordinary tests ran twice, on `efea398` and on `7ac1836`, on `windows-latest`, without the Action and without other programs. All 32 passed both times, 25 of them with a planted window. That covers:

- a second `--leave` key after another window came up (`minimizer`)
- the four newest windows: `letters`, `clock`, `closing` and `palette`
- the corrections in `src/main.cpp` and `src/json.cpp` of 27 December, through `core` and `files`
- a missing program as exit code 3, and the new list in the place of the old one, through `files`
- what changed in `src` between the two: the report and the list with less memory, the message about a damaged file, an output that names the program, and texts that look like commands for GitHub, through `core` and `files`
- the build with Visual Studio, and `options.cmake`, `files.cmake`, `action.cmake` and `measure.cmake`
- the zip in another folder, with a saved walk and with `--dismiss`

## Not tried on Windows yet

- the changed Action: a folder for each version, the empty output `report`, and the place of the program with another generator. Only its two calls of CMake ran. It waits for the run under 1 above
- what no planted window shows: a program or a window that takes seconds for each answer, more than 25 keys for `--open`, a focus that only Win32 knows, and everything that needs a very bad moment. The first two would cost about half a minute each
- rule 17 as it is now, for controls that a program makes anew. A saved walk shows one of the faults behind it, but only the tests with stand-ins show that they are gone. A real list that scrolls and a toolbar that is drawn anew are still to be seen
- links to a list, and a link in the way of the new list. The tests for them run on Linux only
- an output that names the program after a real walk. It is refused before anything starts, and that is what the test shows

## Next

Everything that does not depend on the owner, on Windows or on real programs is done as of 31 December. What follows waits for one of them.

1. No new features, only fixes. After a change in how `src` judges, the saved walks have to be judged again. For that the 257 have to be at hand first, see above.
2. The six walks that rules 44, 45, 47 and 49 are for, and the second Qt program, if the owner agrees. They can go into the Windows run before the merge. They are no part of the measurement.
3. The small run and then the measurement. After it the rule for boxes with a unit in their name, chosen in the history under "A key in brackets, or a unit".
4. Try the Action from another repository. This one had to be public for that, and it is now.
5. Runs on Windows: the tests take less than six minutes. The standard machines of GitHub [cost nothing](https://docs.github.com/en/billing/concepts/product-billing/github-actions) in a public repository, larger ones do, so only `windows-latest` and `ubuntu-latest` are used. The next run is the one before the final version, unless a fix needs it.

## Dates

The owner changed them on 31 December.

- 5 January: end of work on what is still open. Nothing new starts that takes more than a day or two. If the runs are not allowed by then, the measurement is dropped and the README stays as it is. If wrong alarms are well above 1 in 10 by then, the README says so.
- From 6 January: checks and fixes only.
- 14 January at the latest: 3.0.0, straight from 0.4, as soon as everything below holds. The changelog will say that the number was chosen to bring 20 projects to the same version, and not for a break in this one.
- 17 January at the latest: the README is compared with 3.0.0 and renewed.

The goal: at most 1 wrong alarm in 10. If it is missed, the README prints the measured number and the weak toolkits stay in "not checked".

## What 3.0.0 needs

| | On 31 December |
|---|---|
| two full checks in a row that find nothing | none yet. The last one found four faults, all corrected |
| the tests on `main` pass on every system that is supported | open. `main` passes, but it has 0.4.3. The draft passes on Windows, and on Linux `options` fails, see 1 under "Waiting for the owner" |
| the zip tried in a clean place | in part. The run on Windows unpacks it into another folder of the same machine |
| the commands of the README tried | on Linux on 31 December. On Windows only what the tests do |
| the Action tried in a public example of its own | open |
| damaged, empty, very large and hostile files: no crash, and no file of the user harmed | tried on Linux, see the history. Nothing is known to be open |
| no pull request and no draft left | open. No pull request is open, but `draft-0.4.4` is not merged |
| README, changelog and known limits up to date | for the draft. Two known faults of `src/judge.cpp` wait for the owner, 3 and 4 above. The README names both |
