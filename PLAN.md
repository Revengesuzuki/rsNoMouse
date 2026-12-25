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
| unreachable | Tab and Shift+Tab finished a full round and never got there, and the control says it cannot take focus | 1 |
| trap | Tab, Shift+Tab and Ctrl+Tab all leave focus in place while other controls wait, Tab typed nothing, and the place is a known kind of control | 1 |
| no name | got focus, but has an empty name and no help text or text inside | 1 |
| unsure | only one piece of evidence, or a likely other way | 0, listed |
| other key | not reached by Tab, but an access key or shortcut is declared; the key was not tried | 0, listed |
| arrow keys | member of a toolbar, tab strip, list or radio group; arrows were not tried | 0, listed |
| not checked | menu open, focus lost, empty tree, program running as administrator, step limit | 2 |

A run with any "not checked" window never prints that it passed. If a run has both, 1 wins and the unchecked part is still listed.

## Rules against wrong alarms

1. Read the tree twice. Chromium builds it only after someone asks.
2. Take focus from two places, UI Automation and Win32. If only Win32 knows, use it. If they contradict each other, the verdict is "unsure".
3. Fold parts into their control: slider pages, spinner arrows, combo box arrows, the arrow half of a split button.
4. Skip controls outside the window rectangle, for example closed dock panels.
5. Minimize, maximize and close buttons drawn by the program are "other key".
6. A window with one focusable control is not a trap.
7. After a trap, the rest of the window is "not checked", not "unreachable".
8. Nested clickable elements count once.
9. A control that got focus but was missing from the list means the list is incomplete. Read again once; if it happens again, nothing is "unreachable" any more.
10. A shortcut written in the name or tooltip, such as "(Alt+Left)", makes it "other key".
11. Visible child windows that UI Automation leaves out are added to the list. Only under a window, pane, group or tab, because child windows of anything else are its parts, and only for Win32 and WinForms. One that lies under another counts as off screen.
12. A stuck Tab on a plain pane is "unsure". The pane may draw its own controls and move between them unseen.
13. If Tab leaves the focus in place, types nothing and changes the picture, the area seems to move the focus itself. It gets up to 30 Tabs to let the focus out.
14. The window is cut into squares of 40 pixels. If at least half of the squares with something drawn in them touch no known control, the window is "not checked". Containers such as panes do not count as known.
15. A round in which none of the controls got the focus is "not checked".
16. A key is held for 60 ms.
17. If a toolkit gives an element a new id with every question, the same kind, name and place make it the same element.
18. Parts of Windows' own file dialog are "unsure" at most.

## Safety

- The key sender takes a fixed list of keys. Enter and Space are not on it, and `--open` refuses them too.
- Before every key the tool checks that the front window belongs to the program it started. If not, it stops.
- Esc is never sent. It can close a dialog and drop input.
- F6 is never sent. In the first field run it opened the "move" dialog of a file manager.
- Moving focus can still select a radio button. The README will say to use test data.

## Build

C++20 and CMake, no third-party libraries.

- `core`: tree, walk, verdicts, reports. No Windows headers, so it builds and is tested on Linux.
- `win`: start a program, read UI Automation, send keys. rsScaled needs the same layer, so it stays in its own folder with no rsNoMouse code in it.
- `--record file` saves a run and `--replay file` judges it again. Most tests replay recordings on Linux, which keeps Windows minutes low.
- One short Windows job runs the planted-fault window.

## Dates

- Done on 25 December: `core`, recordings, planted-fault window, the Windows side, the Action, field runs with 59 programs, 0.1.0.
- 10 January: if wrong alarms are well above 1 in 10 by then, the README says so.
- 20 January: accepted-findings file, a picture that marks each finding, field test on at least 20 programs with every finding checked by hand.
- From 21 January: checks and fixes only. Final version ready on 23 January, last day 25 January.

Target for the field test: at most 1 wrong alarm in 10 "unreachable" verdicts. If it is not met, the README prints the measured number and the weak toolkits stay in "not checked".

## Not planned

Web pages, macOS, Linux, trying the arrow keys by default, pressing the buttons it finds. Focus that is lost after a button is pressed cannot be found, because the tool never presses one.

## What the later runs showed, 25 December

- Option pages that were created as their own window and moved into a dialog later are missing from the UI Automation list. The planted window has such a page now: three elements were missing and came back through the child windows. On the real options dialog that had failed before, 28 came back and all 19 controls got focus.
- The change for links with a text inside holds on Windows: three wrong "no name" became "unsure", the fourth, a box without a name, stayed.
- For the draw, a public package list was cut to open-source programs that unpack without an installer (1018) and shuffled with the seed 20261225. Browsers, Java bundles, network clients and very large downloads were struck by hand before the first run, then the first 32 were taken.
- Of the 32, two could not be downloaded, two were not done after a minute and four showed no window. The two slow ones are not hanging: the watch for hangs, which was added afterwards, did not go off. Why they are slow is open.
- Windows has a newer UI Automation client (CUIAutomation8) with time limits for each call. It calls a box with several lines a document instead of an edit box, which broke two planted tests. The older client stays, and a watch of our own ends a walk when the program is silent for 20 seconds.
- A plain window that never handles Tab now says so: "Tab does not bring the focus to any control". It stays "not checked".
- The program list goes in at dispatch time and is not kept here.

## The two loose ends of 0.1.0

- The slow programs were both made with Flutter. They were not slow (half a second per key), the walk had no end: every question about the focus came back with a new id, so each stop looked like a new control. One recording had 1297 of them. Rule 17 is the answer.
- The "trap" that the source code did not confirm was our own fault. The program checks whether Tab is still down when it gets to the key, and we let go of it in the same instant. No finger is that fast. Rule 16 is the answer, and the planted window has such a box now.

Decisions: the 50% in rule 14 comes from 14 recorded windows. The ones with ordinary controls had 0 to 26%, the ones that draw everything had 100%.

## Settings dialogs, 25 December

All eleven Windows tests pass on `main`.

- 67 programs with a classic menu, 16 minutes on Windows. 38 showed no menu with access keys to UI Automation, 13 had no window in front and 8 no suitable entry. The keys were tried on the other 8, and 5 of those opened a dialog, 7 dialogs in all.
- "Unreachable" did not come up. All runs so far: 5 times, 4 right and 1 wrong. The wrong one was a button in Windows' own file dialog, before rule 18.
- That is still too little for a rate, so there is no 0.2.0 yet.
- Both Flutter programs were walked to the end: 19 of 19 and 53 of 55 controls got focus. In the second one some controls came up late, so it stays "not checked".
- Rule 16 is proven by the planted box. The program that led to it could not be walked again: its first window was gone before the list was read.
- The "no name" results of this run have not been looked up in the source code.
- `README.md` still describes 0.1.0. Update it together with 0.2.0.

## Next

1. More cases of "unreachable" without starting programs. The dialog templates (RT_DIALOG) lie in the program files. Sort them on Linux: which ones hold a visible, enabled button or box without WS_TABSTOP and without an access key? Then show these templates on Windows from a small test program and walk them. One run can hold hundreds of real dialogs. What the program changes at run time is lost, so look up the source code for a sample. Say in the README that these are templates.
2. When the first window is gone before the list is read, look for the window again, once.
3. `--open` with a menu that only opens and picks nothing: the walk ends as "the keyboard stayed inside a menu". Say that the opening keys led to no dialog.
4. 0.2.0 when there are at least 20 cases of "unreachable" from at least 5 programs, all looked up.
5. Accepted-findings file, so a known finding does not fail the build again.
6. A picture that marks each finding.
7. Try the Action from another repository once this one is public.
