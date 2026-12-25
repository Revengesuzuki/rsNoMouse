# Plan

rsNoMouse opens a window of a Windows program, walks it with Tab and Shift+Tab, and lists the controls that never got focus. It runs from the command line and as a GitHub Action.

Written 25 December 2026, after a trial on GitHub's `windows-latest` machine.

## What already exists

| Tool | Presses Tab itself | Compares with every control | State |
|---|---|---|---|
| Accessibility Insights for Windows, Tab stops | no, a person does | no | maintained |
| axe-windows | no, reads properties | reads the tree only | maintained |
| accessibility-verifier (Focus Check) | no, its README says it never sends input | reads the tree only | commits in November 2026 |
| AccChecker (Windows SDK) | documented, yes | documented, "MissingItemInTabOrder" | Microsoft calls it legacy |

AccChecker is the closest. In SDK 10.0.26100 its console lists ten routines and the Tab check is not one of them. The library that should hold the UI Automation version failed to load on GitHub's machine, in both the x64 and x86 builds. Its graphical version was not tried.

Missing names are already covered by axe-windows, so that check stays small here.

## What the trial showed

- UI Automation, focus and key sending all work on `windows-latest`.
- On a window with planted faults, the probe found every planted fault and flagged nothing else. The window without a trap gave the same verdicts in three runs.
- On real programs it found controls that the source code confirms cannot take focus.
- Raw results also held many wrong alarms. The rules below come from those.

## Verdicts

| Verdict | Meaning | Exit code |
|---|---|---|
| unreachable | Tab finished a full round and never got there, no other key is known | 1 |
| trap | Tab, Shift+Tab, Ctrl+Tab and F6 all leave focus in place while other controls wait | 1 |
| no name | got focus, but has an empty name | 1 |
| other key | not reached by Tab, but an access key or shortcut is declared; the key was not tried | 0, listed |
| arrow keys | member of a toolbar, tab strip, list or radio group; arrows were not tried | 0, listed |
| not checked | menu open, focus lost, empty tree, program running as administrator, step limit | 2 |

A run with any "not checked" window never prints that it passed. If a run has both, 1 wins and the unchecked part is still listed.

## Rules against wrong alarms

1. Read the tree twice. Chromium builds it only after someone asks.
2. Take focus from two places, UI Automation and Win32. If they disagree, the verdict is "not checked".
3. Fold parts into their control: slider pages, spinner arrows, combo box arrows, the arrow half of a split button.
4. Skip controls outside the window rectangle, for example closed dock panels.
5. Minimize, maximize and close buttons drawn by the program are "other key".
6. A window with one focusable control is not a trap.
7. After a trap, the rest of the window is "not checked", not "unreachable".
8. Nested clickable elements count once.
9. A shortcut written in the name or tooltip, such as "(Alt+Left)", makes it "other key".

## Safety

- The key sender takes a fixed list of keys. Enter and Space are not on it, and `--open` refuses them too.
- Before every key the tool checks that the front window belongs to the program it started. If not, it stops.
- Esc is never sent. It can close a dialog and drop input.
- Moving focus can still select a radio button. The README will say to use test data.

## Build

C++20 and CMake, no third-party libraries.

- `core`: tree, walk, verdicts, reports. No Windows headers, so it builds and is tested on Linux.
- `win`: start a program, read UI Automation, send keys. rsScaled needs the same layer, so it stays in its own folder with no rsNoMouse code in it.
- `--record file` saves a run and `--replay file` judges it again. Most tests replay recordings on Linux, which keeps Windows minutes low.
- One short Windows job runs the planted-fault window.

## Dates

- 28 December: this plan checked.
- 3 January: `core`, recordings, planted-fault window.
- 10 January: 0.1.0 with text and JSON output, exit codes, the Action.
- 20 January: accepted-findings file, a picture that marks each finding, field test on at least 20 programs with every finding checked by hand.
- 21 to 23 January: fixes only, final version.

Target for the field test: at most 1 wrong alarm in 10 "unreachable" verdicts. If it is not met, the README prints the measured number and the weak toolkits stay in "not checked".

## Not planned

Web pages, macOS, Linux, trying the arrow keys by default, pressing the buttons it finds. Focus that is lost after a button is pressed cannot be found, because the tool never presses one.
