# Plan

What rsNoMouse does and by which rules is in [docs/design.md](docs/design.md). The finished rounds of work are in [docs/history.md](docs/history.md), the measurement planned for January is in [docs/measurement.md](docs/measurement.md).

## State, 31 December 2026

- This repository has been public since 31 December. GitHub Actions is on. A push that touches the code starts the tests on Linux, unless its message has `[skip ci]`. The tests on Windows are started by hand.
- 1.0.0 is the last release, with `--windows`. Do not use 0.4.3 or older on Windows, they can start a program of the same name from the folder of rsNoMouse or the current one.
- The tests for `src` and for both files in `win`, those with stand-ins for Windows, pass on Linux with GCC and Clang. `tests/whole_test.cpp` has a pair of windows for each of the eight verdicts, one that gets it and one that does not.
- 257 of the 371 saved walks were judged again with the draft on 26 December. Reports, findings and pictures are the same as with `d67d813`, byte for byte. 209 of them were at hand once more late that night, with the same result. The other 114, 43 of programs and 71 of dialogs, come from runs whose files GitHub had already deleted. All walks are kept outside this repository, because they name the programs. On 27 December none was at hand, and GitHub has none left. Since then only `main.cpp`, `json.cpp`, `json.h`, `recording.cpp`, `accept.cpp`, `report.cpp` and `report.h` have changed in `src`. They judge nothing. On 31 December `judge.cpp` changed as well, and nothing could be judged again, because no walk is at hand. A saved walk with a name or an id of more than 4000 bytes is read with a shorter one since 0.4.4.
- [docs/rules.md](docs/rules.md) names the code and a test for each rule. Whoever changes a rule changes that line too.
- The code for several windows was read as a whole after it was finished. Eleven faults came out, all before the release, see the end of the [history](docs/history.md).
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

Run 52 of `windows`, on `b85b7dd`, the code of 1.0.0, passed all 37 tests, `tests/harmless.ps1`, `tests/calling.ps1`, the trial of the Action and the package on a second machine. Run 51 had passed as well, on the code before the eleven corrections, and run 50 was red.

Until 0.4.5 the tests ran twenty times on `windows-latest`, without other programs, the last seven times with the Action. The last of these, on `503f442`, the code of 0.4.5, passed all 35. 26 of the 35 tests use a planted window and one the window of `docs/action-example`. Nine runs were red, one on purpose, two for a fault that they found, and six for mistakes in a test. One more was stopped, because a new test took too long. That covers:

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
- four windows of the planted program in one run (`windows`): one from the start, one behind a key, a key that does nothing, and one behind a greeting. Also with the Action, with the package, and with the witness that looks for harm
- the package on a second machine that has no source and no build of it, with the commands of the README: the picture, the list, a saved walk, `--dismiss`, `--leave`, `--open`, `--wait` and the wrong inputs

## Not tried on Windows yet

- a program that cannot be left even by ending it, with further windows behind it in the file. Only the test with stand-ins shows that they are not walked
- a program that allows only one copy of itself, with several windows in one run. That the next start waits for the end of the last one is shown with stand-ins
- what no planted window shows: a program or a window that takes seconds for each answer, more than 25 keys for `--open`, a focus that only Win32 knows, and everything that needs a very bad moment. The first two would cost about half a minute each
- rule 17 as it is now, for controls that a program makes anew. A saved walk shows one of the faults behind it, but only the tests with stand-ins show that they are gone. A real list that scrolls and a toolbar that is drawn anew are still to be seen
- an output that names the program after a real walk. It is refused before anything starts, and that is what the test shows

## Next

The owner set new rules on 31 December. Main numbers come in order, 1.0.0, 2.0.0, 3.0.0, and each brings one large new feature that somebody who uses rsNoMouse notices. Corrections, checks, documents and changes of a number come out with a small number.

### 2.0.0, a candidate: controls that get the focus without showing it

Why this one. Somebody without a mouse is lost on such a control, and WCAG asks for a sign in 2.4.7. rsNoMouse already presses the keys and takes pictures.

First it has to be shown that the pictures tell the two apart. Nothing of this has been tried:

1. Planted windows: a button, a check box, a radio button, a box for text, a list, a link and a slider of Windows itself, and buttons that draw themselves, one with a frame for the focus, one with another color, and one with nothing.
2. For each step from one control to the next, compare the picture before the key and after it in the rectangle of the new control and a few pixels around it. Do the same when the focus leaves it. A control is a case only if nothing changed there on the way in and on the way out, with Tab and with Shift+Tab.
3. Known traps: the text cursor blinks, so one picture can miss it. `GetGUIThreadInfo` says whether there is one. Windows shows its frames only after the first key. Some programs fade them in, so one more look after a while is needed. A window that moves by itself says nothing. A control that is covered or off screen says nothing.
4. It becomes a feature if no control of Windows itself is a case, the one with nothing is one, and three runs say the same. Otherwise another feature is needed, and the reason goes here.

### 3.0.0, open

A candidate is the order in which Tab goes through a window.

## Dates

7 January 2027, 0:00 is the goal. A date does not loosen what stands below. What is not ready by then is written down here.

The goal for wrong alarms: at most 1 in 10. If it is missed, the README prints the measured number and the weak toolkits stay in "not checked".

## What each main number needs

- one large feature for a real need, with the reason written down here before it is built
- the tests on Linux and on Windows, and `tests/harmless.ps1` and `tests/calling.ps1` with the new code
- a full check of the new code that finds nothing
- the package and the commands of the README tried on a second machine, and the Action in [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example)
- damaged, empty, very large and hostile input for everything new that reads something
- README, changelog and known limits up to date

What the project does not have so far: a walk of a real program with 0.4.2 or later, `--windows` with a real program among it, and a measured rate of wrong alarms.
