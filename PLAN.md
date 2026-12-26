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
| other key | not reached by Tab, but an access key or shortcut is declared, or Enter or Esc does it in a dialog; the key was not tried | 0, listed |
| arrow keys | member of a toolbar, tab strip, list, radio group or dialog group; arrows were not tried | 0, listed |
| accepted | a fault that the user put on a list with a reason | 0, listed |
| not checked | menu open, focus lost, empty tree, program running as administrator, step limit | 2 |

A wrong option, a missing program or an unreadable file ends with 3, so `unchecked: warn` in the Action cannot hide it.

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
11. Visible child windows that UI Automation leaves out are added to the list. Only under a window, pane, group, tab or custom control, because child windows of anything else are its parts, and only for Win32 and WinForms. One that lies under another counts as off screen.
12. A stuck Tab on a plain pane is "unsure". The pane may draw its own controls and move between them unseen.
13. If Tab leaves the focus in place, types nothing and changes the picture, the area seems to move the focus itself. It gets up to 30 Tabs to let the focus out.
14. The window is cut into squares of 40 pixels. If more than half (55%) of the squares with something drawn in them touch no known control, the window is "not checked". Containers such as panes do not count as known.
15. A round in which none of the controls got the focus is "not checked", and nothing in it is "unreachable".
16. A key is held for 60 ms.
17. If a toolkit gives an element a new id with every question, the same kind, name and place make it the same element.
18. Parts of Windows' own file dialog are "unsure" at most, and so is a "?" button.
19. The arrow keys of a dialog go round inside a group, Tab stop or not, until a control keeps them for itself or a label stands in the way. A control on that way is "arrow keys". WinForms, Delphi and Lazarus know no groups there and go through everything with the same parent.
20. In a Windows dialog, Enter presses the default button and Esc the one with the id of "Cancel". Both are "other key".
21. A label with an access key counts for any control behind it, not only for boxes. The "access key" Down that Qt gives every combo box does not count.
22. A nameless box inside a box that has a name is "unsure", and so is a nameless control that was missing from the list.
23. A box that only shows text is "unsure" at most.
24. If the first window is gone before its list was read, the tool looks for the window once more. With `--open` it does not.
25. If the opening keys end in a menu, the report says so and no key is sent.
26. A control that sends the same command as a menu entry is "other key", unless the two names have no word in common. The numbers of WinForms, Delphi and Lazarus are not used, they give out their own. The same name alone makes it "unsure".
27. If every stop lies inside one dialog of a web page, the dialog holds the focus on purpose. What is behind it is "not checked", in one line.
28. In rule 14, a column of squares with nothing but a vertical line in it does not count.
29. Buttons of a toolbar that has only words on it are menu items to UI Automation. They count as controls when the toolbar is one of Windows' own.
30. A picture that reports clicks (SS_NOTIFY) and that Tab leaves out is "unsure".
31. If the page shows no control yet, the tool looks again for up to 12 seconds.
32. If another window takes the front, the walk waits three seconds, comes back and starts again, once. If the keys of `--leave` minimized the window, it goes on without them.
33. If the focus never leaves the window itself, the window is left and entered once, as with Alt+Tab. If Tab works after that, the report says so.
34. Straight lines do not count as something drawn. Since then the limit in rule 14 is 55%: of 43 windows, the ones that draw everything have 59 to 100, the others at most 50.
35. Ids that are window handles or addresses change with every run and stay out of the names in the report. Of the classes of a web page only the first one is used.
36. Qt puts the tooltip into the full description and leaves the help text empty. Both are read. A key in the tooltip makes it "other key", a nameless control with a tooltip is "unsure".
37. If the window has a menu bar whose entries cannot be read, a control that Tab leaves out is "unsure" at most.
38. Buttons next to all ten digits are a number pad, "unsure" in one line.
39. A control that comes up late but has no size does not make the list incomplete.
40. Qt before 5.12 writes the key behind the name of a button, and that key changes with the focus. The name without it decides.
41. An id or a class with a GUID in it is made up anew in every run and stays out of the names in the report.
42. A table or list that keeps Tab and changes its picture with it is "unsure". Tab may go from cell to cell. If Tab ends at the last cell and Shift+Tab at the first one, the report names the table, not the cell.
43. If Tab reaches a button that opens a menu, a button or link that Tab leaves out is "unsure" at most. Boxes to tick and to fill in are not, a menu seldom repeats them. Qt does not say that a button has a menu, so there every tool button with a word on it counts. On web pages such a button says more often that it opens a part of the page, so the rule does not hold there.
44. If the window says that it has the focus itself, the elements inside are asked as well, and the last one that claims the focus has it.
45. Once a control had the focus, the window itself may have it for 20 keys in a row before the walk gives up, before that for three. If Tab stopped there at all, nothing is "unreachable".
46. An area that draws itself counts as known in rule 14 if Tab stops at it, no control lies in it and at least two other controls got the focus. It is "unsure" then, and the walk counts as finished.
47. A dialog that comes up during the walk and locks the window is walked instead of the window.
48. The taskbar is painted over before the picture is looked at. The bottom of a tall window lies under it.
49. Of a list, tree or table only the first 300 items are read.
50. Delphi and Lazarus make the window handle the id of a control, and it stays out of the names in the report.
51. Controls with the same doubt share a line: those with a help text and no name, nameless ones outside the window, and the buttons and tabs that Qt adds to docked panels.
52. If no control got the focus, or if the list was incomplete, the controls that Tab left out get no doubt of their own. "Other key" and "arrow keys" stay.
53. A window with a title bar right under the walked one is a dialog of its own. It is named, and its controls do not count.
54. WPF gives the focus to the entries of a list and not to the list, so an empty one is no control. The arrow of a narrow Qt toolbar is none either.
55. The text in a combo box is its value and no name. If the box has a help text, that counts.

## Safety

- The key sender takes a fixed list of keys. Enter and Space are not on it, and `--open` refuses them too.
- Before every key the tool checks which window is in front. If it is not the walked one, no key is sent, and rule 32 says how it goes on.
- Esc is never sent. It can close a dialog and drop input.
- F6 is never sent unasked. In the first field run it opened the "move" dialog of a file manager.
- Moving focus can still select a radio button. The README says to use test data.

## Build

C++20 and CMake, no third-party libraries.

- `core`: tree, walk, verdicts, reports. No Windows headers, so it builds and is tested on Linux.
- `win`: start a program, read UI Automation, send keys. rsScaled needs the same layer, so it stays in its own folder with no rsNoMouse code in it.
- `--record file` saves a run and `--replay file` judges it again. Most tests replay recordings on Linux, which keeps Windows minutes low.
- One short Windows job runs the planted-fault window.

## Dates

- Done on 25 December: `core`, recordings, planted-fault window, the Windows side, the Action, field runs, 0.1.0 to 0.4.1, accepted findings, the picture, the way past dialogs and editors.
- 10 January: if wrong alarms are well above 1 in 10 by then, the README says so.
- 20 January: end of new work. The field test on at least 20 programs with every finding checked by hand is done.
- From 21 January: checks and fixes only. Final version ready on 23 January, last day 25 January.

Target for the field test: at most 1 wrong alarm in 10 "unreachable" verdicts. If it is not met, the README prints the measured number and the weak toolkits stay in "not checked".

## Not planned

Web pages, macOS, Linux, trying the arrow keys by default, pressing buttons that nobody named. Focus that is lost after a button is pressed cannot be found, because the tool never presses one.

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
- Both Flutter programs were walked to the end: 19 of 19 and 53 of 55 controls got focus. In the second one some controls came up late, so it stays "not checked".
- Rule 16 is proven by the planted box. The program that led to it could not be walked again: its first window was gone before the list was read.

## Dialog templates, 25 December, evening

The first idea was to sort the templates (RT_DIALOG) out of program files. 892 packages of a public list were unpacked on Linux, 209 of them had dialogs, 11187 dialogs in all. Only 29 leave a named button or a box without a Tab stop: the resource compiler sets WS_TABSTOP by itself, so somebody has to take it away on purpose. A search in public source code for exactly that gave 24 programs instead. 31 dialogs were compiled and shown, most of them from these programs, the others because the arrow keys should do the job there.

- The big finding was about our own rules. In a Windows dialog the arrow keys go round inside a group whether a control has a Tab stop or not. 0.1.0 would have called all of those "unreachable". Rules 19 and 20 are the answer.
- `tests/dialogs.cpp` shows a template, tries the arrow keys from every Tab stop and writes down where they lead. Our first two readings of the groups were wrong, once in four dialogs and once in three. Three details mattered: Windows also starts from a control without a Tab stop if it has the focus, the end of the list is no border between two groups, and a label in the way stops the key instead of being passed over. The rule as it is now was first checked on Linux against all 40 records of real key presses and explains every one.
- "Unreachable" came up for 70 controls in 16 dialogs. Looked up in the source code: 55 right in 12 dialogs, 8 wrong in 2 (media keys, the Up key), 7 in 2 dialogs not looked up.
- 11 programs were started whose XAML or dialog takes a button out of the Tab order. One "unreachable", and it was wrong: a "?" button with a key of its own. Two showed no window, and for three others the walk could not be finished.
- "No name" of the settings run: 7 right, 2 wrong. Rule 22 is the answer. In the last run 2 of 2 right.
- All runs with real programs so far: "unreachable" 6 times, 4 right and 2 wrong.

Decisions:

- 0.2.0 comes out, because there are more than 20 confirmed cases from more than 5 programs. The rate is 8 wrong of 63, above the goal of 1 in 10. The README prints it and says that the dialogs are no random sample.
- The arrow keys, Enter and Esc are still not sent. The styles tell where they lead.
- The 7 open controls stay open. Looking them up would not change the picture.

## Accepted findings, picture, menus, 25 December, night

All Windows tests pass, and the Action was tried with an accepted list, with a list that does not exist and with its picture.

Accepted findings:

- The file is JSON, because the reader is there already and a reason needs a place. An entry has the verdict, the control and where it is, in the words of the report. No positions: they differ from machine to machine.
- One entry covers one finding unless it says otherwise. Three nameless buttons in one panel have the same words, and a fourth one must not slip through.
- "Not checked" and "unsure" cannot be accepted. The first has its own switch in the Action, the second never fails a build.
- `--accept-new` writes an empty reason. The report then says "accepted without a reason".

Picture:

- PNG, with an encoder of our own of about a hundred lines. It was compared with another decoder on 300 pictures.
- Faults, doubts and accepted findings get a frame. "Other key" and "arrow keys" do not, nobody has to do anything about them.
- The picture is never part of a saved walk, because it may show private things. A replay draws the controls as boxes instead.

Menus:

- Windows hands out the entries of a classic menu bar to anybody (GetMenu, GetSubMenu, GetMenuString), without opening it and without asking the program.
- UI Automation does not give the command number of a toolbar button. It gives the position, and TB_COMMANDTOINDEX tells which position a command has, without a pointer into the other program.
- Four programs have a toolbar that Tab does not enter. In one, 31 of 32 buttons were matched by command. In two others most buttons only share a name with an entry, because their toolbars use numbers of their own. The fourth draws its menu itself.

Web technology:

- 46 open-source programs from a public list, without browsers, network clients and programs that need an account. The 33 with a download below 150 MB were taken, in the order of the seed 20261225. Two more tries went to programs that had not come up in time, and both worked with a wait of 15 seconds.
- Two "unreachable" and 16 "no name". All 18 were looked up in the source code and are right.
- Three programs greeted us with a dialog and hid everything behind it. Rule 27 is the answer. Before, one of them ended with 21 doubts and exit code 0.
- Eight classic programs in the same runs gave two more "no name", both right.
- All runs with real programs so far: "unreachable" 8 times, 6 right and 2 wrong. "No name" since the settings run: 27 right, 2 wrong.

## Walks that stopped halfway, 25 December, late

The eleven web programs that had ended as "not checked" were taken apart with their saved walks, then walked again. Each cause has a planted window now.

| Cause | Programs | Now |
|---|---|---|
| a dialog keeps the focus | 3 | `--dismiss` got two of them through. In the third the focus stays on the page after the dialog is gone |
| an editor keeps Tab | 3 | not checked. Two are older editors without a key to leave. In the third Ctrl+M minimizes the window |
| the page was still loading | 1 | done, rule 31 |
| the program ignored Tab until it was entered again | 1 | done, rule 33. The report tells it, because a person has to do the same |
| lines counted as drawn content | 1 | done, rule 34 |
| the old web engine shows no controls, even after 12 seconds | 1 | not checked |
| another window of the program stays in front | 1 | not checked, the report names the window it did see |

Decisions:

- `--dismiss` presses a button through UI Automation, because the user names it. No key is sent. If there are two with that name outside the frame, the tool stops. If there is none, for example on the second start, the walk goes on and says so.
- `--leave` sends the keys only where Tab, and then Ctrl+Tab, did not help. The report suggests Ctrl+M for the two editors that document it, CodeMirror 6 and Monaco, and does not send it unasked: many web programs use it to minimize.

More programs:

- 29 new ones, drawn with the seed 20270110 from 559 open-source programs that are a zip or 7z on GitHub, without network tools and system tools. A few of the earlier groups may be among them, their lists were not kept.
- 14 settings and search dialogs of classic programs.
- "Unreachable" did not come up in any of these 43 windows. The count stays at 8, 6 right and 2 wrong. One "trap", the first in a real program, and it is right: the box drops every key that is not a digit, Tab included.
- 52 "no name". 29 were looked up and are right.

## Looking in the source first, 25 December, night

A random draw does not find "unreachable" often enough, so the search went the other way round.

- The start was a list of 1255 programs, all those of a public package list that have a start menu entry and a release on GitHub. Their window descriptions (XAML, Qt Designer, WinForms, Delphi and Lazarus forms, resource files, web markup) and code were fetched and searched for named controls that are taken out of the Tab order. The search matched 170 programs with a desktop toolkit and 100 with a `tabindex="-1"` in web markup. The matches were not checked one by one. The second kind never becomes "unreachable", because a web page then still says that the control can take focus.
- 109 programs, nearly all from these, were started in three runs of 44, 47 and 36 walks. 46 walks ended as "not checked", mostly programs that draw everything themselves and Qt windows whose focus stays on the window for UI Automation.
- A third of the first run stopped at a welcome or language dialog. `--dismiss` got past most of them in the second run.
- "Unreachable" came up 48 times, 5 right and 43 wrong. 40 are one calculator, two had a key in a menu, one had a twin in a menu that a tool button opens. Rules 36 to 38 are the answer. They cost one right finding, which is "unsure" now because of the menu bar.
- The third run came after rules 36 to 41 were written, with programs that had not been walked before: one "unreachable", right. Rule 42 comes from a "trap" in that run that four keys were too little for. Whether it is one was not found out.
- The 23 "no name" that were open from the last session: 21 right, 2 wrong, both tooltips of Qt. In one more Qt window 10 of 11 were wrong for the same reason, and one of the older ones was as well. After rule 36, 39 more were looked up and are right.
- Three more things were fixed on the way: a list of accepted findings that starts with a byte order mark is read, `--picture -` is refused instead of writing a broken file, and places far off the screen no longer make a saved walk unreadable.
- 23000 damaged copies of saved walks were judged with the address and undefined behaviour checks of GCC. Nothing came up.

Decisions:

- Rule 37 makes the tool weaker for Qt, WPF and WinForms programs with a menu bar. Without it, every tool button with a twin in the menu would be a wrong alarm unless its tooltip names the key. A wrong alarm in a build costs more than a doubt in a list.
- The names of the programs are not kept here, as before.

## The two loose ends and the walks that stopped, 26 December

All of this comes from the saved walks and from source code. No program was started.

- The one wrong "unreachable" that was left is a start button whose command also sits in the menu of a tool button. Rule 43 is the answer. Qt has a flag for buttons with a menu, but its UI Automation part does not pass it on (qtbase 5.15 and 6.10), so the word on the button has to do. Of the five "unreachable" in the last 109 programs this one is gone and the four right ones stay.
- Qt windows that seem to keep the focus: a window can name another control as its focus proxy. `QWidget::hasFocus` is then true for the window as well, and `QAccessibleWidget::focusChild` returns the window before it looks any further. One of the two programs does exactly that in its source code. The effect was seen again in a small window with Qt 6.12 on Linux: with the proxy the answer is the window, and the editor still says that it has the focus. Rule 44 is the answer. In the second program no proxy of the window was found, so its cause is open.

The 46 walks of the last three runs that ended as "not checked":

| Cause | Walks | Now |
|---|---|---|
| the program shows no controls, or only a loading window | 11 | not checked. One of them had a dialog in front that locked the window, rule 47 |
| the focus stays on the window | 11 | one is explained by rule 44, and it may help with others. In three more the focus had been on controls before, rule 45 |
| an editor, a canvas or a table keeps Tab | 10 | not checked. In one of them the report names the table now |
| no window came up or it did not come to the front | 5 | not checked |
| more than 55% drawn by the program | 4 | three are finished, rule 46. The fourth is a telephone with buttons that Windows does not know, and it is right |
| controls that were missing from the list | 2 | one was the changing names of old Qt, done with rule 40. The other is a web page that adds buttons while Tab goes through it |
| reading the list took too long | 1 | rule 49, if it is a long list |
| Tab goes round without reaching a control | 1 | right, its toolbars do not take the focus |
| a dialog in a web page | 1 | not checked, the report says how to get past it |

- Judged again, 43 of the 46 are still "not checked". For six of these there is a fix now that only a new walk can prove: rules 44, 45, 47 and 49.
- The new Windows parts are tested with planted windows: one that names itself instead of its button (`proxy`) and one that a dialog locks (`locked`). That a taskbar is painted over is tested on Linux only.
- 5000 damaged copies of saved walks went through the address and undefined behaviour checks of GCC. Nothing came up.

Decisions:

- Rule 43 makes the tool weaker for Qt programs with tool buttons, for the same reason as rule 37.
- Rule 46 turns three windows from exit code 2 to 0 with a doubt in the list. If the area is a list, its inside belongs to the arrow keys, and those are not tried anywhere.
- The changes have a file of their own now, `CHANGELOG.md`.
- The saved walks are not kept here because they name the programs. GitHub deletes them after a day.

## Fewer doubts, 26 December, night

The last three runs gave 294 "unsure" in 125 walks. Nobody reads that many, so they were sorted by reason. No program was started.

| Reason | Before | After | What changed |
|---|---|---|---|
| no name, only a help text | 101 | 23 | one line per window, rule 51 |
| Tab left it out, but the walk says nothing about it | 36 | 0 | rule 52 |
| buttons of docked Qt panels | 26 | 3 | rule 51 |
| no name, but text or entries inside | 38 | 34 | rule 55 |
| toolbars that Tab does not enter | 21 | 19 | one line per toolbar already, two fell under rule 52 |
| Tab left it out, but it says that it can take the focus | 17 | 10 | rules 51, 53 and 54 |
| no name and outside the window | 13 | 6 | rule 51 |
| Tab left it out, and it has no name | 9 | 5 | more ids of close buttons in rule 5 |
| everything else | 33 | 35 | two lines are new and name a dialog of its own, rule 53 |

- 294 became 135. No fault was added or taken away, and no exit code changed. No doubt became "unreachable".
- A help text is worth a doubt and not more: NVDA reads it out as the description (`_get_description` in its UI Automation part, switched on by default). A name is still missing for somebody who controls the program by voice.
- WPF switches the Tab stop off for `ListBox` and `DataGrid` in its own source code, which explains the empty lists. Qt does not: "can take the focus" is also true for a control that only takes it after a click, so three buttons of a Qt program stay a doubt.
- The second Qt window that seems to keep the focus was looked at again. Its source code sets a proxy for the page in the window, not for the window. A window built the same way with Qt 6.12 on Linux names the right control. The cause stays open until the program is walked with rule 44.
- 5000 more damaged copies of saved walks went through the checks of GCC. Nothing came up.

Decisions:

- The line for many controls names five of them. The report on the screen is for people, and `--json` has the rest.
- The nameless combo boxes with a value stay "unsure". Three are left, too few to call the rule right.

## Reading everything against the code, 26 December, late

README, changelog, plan, help text and workflows were read next to the code. Every command and example that works on Linux was run. No program was walked.

- The package of 0.4.3 was opened on Linux and its program started with Wine 9. `--version`, `--help`, saved walks, lists, pictures and about 90 calls with wrong options and broken files gave the same exit codes as the Linux build. A walk ends there with "UI Automation is not available" and exit code 2, because Wine has none.
- The step of the Action, as it was in 0.4.3, was run with PowerShell on Linux and a stand-in for the program: all inputs arrive, and the exit codes and outputs were compared.
- What did not match is in the changelog under 0.4.4. `tests/options.cmake` checks the exit codes, the report and the list shown in the README, and the version numbers.
- The README said two minutes for the Windows tests. The last run took 192 seconds.
- This plan spoke of 24 dialogs and 8 more, the README of 31. The saved walks of three runs hold 31 different dialogs each, so 31 is right. Judged again by 0.2.0 and by the rules of today they give 70 "unreachable" in 16 dialogs, as written.

## Second reading, 26 December, night

`src`, the Action and every sentence of the README were read again, this time with broken and empty input in mind. No program was walked.

- Five more faults, each shown by a failing test first: control characters in annotations, wide entries in the list of accepted findings, no list when there is no fault, blanks as keys, and a full disk behind `--json -`.
- 2500 saved walks and 800 lists with values of the wrong kind went through the address and undefined behaviour checks of GCC. Nothing came up, and a walk that was saved again always gave the same exit code.
- A window with 4900 more controls is judged and drawn in 0.6 seconds.
- The four "unreachable" of the last 109 programs were counted again in the saved walks: four different controls in three programs.
- Two versions of the Action in one job shared one build. Each version has a folder of its own now, named after the place of its source. `tests/action.cmake` reads `action.yml` for that and for inputs that go nowhere. It does not run the Action, only the Windows run does.

## A key in brackets, or a unit

"Play (Space)" and "Select (V)" name a key, "Distance (m)" and "Margin (left)" do not. Today all four are "other key", so a box that Tab leaves out can be missed. The texts of 371 saved walks, 269 of programs and 102 of dialogs, counted by control and each control once:

| Control | One character alone | A named key alone | With Ctrl, Alt, Shift or an F key |
|---|---|---|---|
| buttons, ticks, radio buttons, links, menu items | 61 in 8 programs | 8 in 6 programs | 185 in 32 programs |
| boxes to fill in and to choose from | 2 in 2 programs | 0 | 2 in 2 programs |

- On things to press, 60 of the 61 read like keys. The other one is a number in a menu item, and menu items in a menu are not judged. Both boxes hold no key: a percent sign and a star that stands for any text.
- Of the 12 findings that rest on such a text, two rest on a key without Ctrl, Alt, Shift or F: a letter on a radio button and a named key on a button. None is on a box.
- Of all 371 walks together, 68 controls name a key without Ctrl, Alt, Shift or F, and two do not name one although it looks like it. That was read off the texts, not looked up in the source code.

Six rules were counted on these walks with a script of its own, the program is unchanged. The first two columns are what really changes. The others ask what would happen if Tab left out every one of the 70 controls and nothing but the text spoke for a key:

| Rule | Findings changed | Exit codes changed | Wrong faults of 68 | Needless doubts of 68 | Missed of 2 | Seen of 2 |
|---|---|---|---|---|---|---|
| as today | 0 | 0 | 0 | 0 | 2 | 0 |
| boxes: "unsure" | 0 | 0 | 0 | 0 | 0 | 2 as a doubt |
| boxes: no key | 0 | 0 | 0 | 0 | 0 | 2 as a fault |
| one character on anything: "unsure" | 1 | 0 | 0 | 60 | 0 | 2 as a doubt |
| one character on anything: no key | 1 | 0 | 47 | 0 | 0 | 2 as a fault |
| a list of units on anything: "unsure" | 0 | 0 | 0 | 17 | 1 | 1 as a doubt |

- Chosen: the second one. On an edit box, combo box, spinner or slider a key in the text counts only with Ctrl, Alt, Shift or as an F key. Any other one makes the control "unsure", with the reason that the text may name a key or a unit.
- No rule takes away a wrong alarm in these walks, and the chosen one changes no finding. It is for boxes like "Distance (m)" without a Tab stop, which are not in the walks.
- The third rule looks better here, but it rests on two boxes. "Search (/)" is a real key in many programs and would become a wrong fault.
- A button named "Distance (m)" stays "other key". Rules for buttons cost far more than they bring.
- The rule waits until the measurement is done. Then it goes into the fixes until 20 January, with a test for each kind of box, one for "Search (/)" and one for "Find (Ctrl+F)".

## Bad and very large input, 26 December, morning

The parts that read a saved walk, a list of accepted findings and the command line were built with the address and undefined behaviour checks of Clang and driven by its fuzzer. No program was walked.

- 415000 inputs, starting from 60 saved walks. Each one that could be read was judged, saved, read again, accepted as a whole and drawn. Nothing crashed, and a saved walk never judged differently after it was saved again.
- 4000 command lines out of options, file names, blanks and broken UTF-8, with the checks of GCC. The exit code was always 0, 1, 2 or 3.
- Files up to 100 MB, 240000 steps, 300000 menu entries, names of 5 MB, 300000 accepted entries: at most 1.3 seconds each.
- One fault: nothing limited the number of elements in a file. 50000 of them, or 5000 inside one another, kept the program busy for more than a minute. The walk itself stops at 5000 elements and 60 levels, so a file with more than 6000 or 150 is refused now. The largest walk that can come up is judged in about one second.
- All 371 saved walks give the same report as before.

## Error paths, 26 December, morning

Everything but `src/judge.cpp` was read once more for what happens when something goes wrong. Each fault was shown by a failing test first (`tests/files.cmake`, `tests/rest_test.cpp`).

- A wrong folder for `--record`, `--picture` or `--accept-new` ended the program after the walk, before the report.
- A full disk emptied a list of accepted findings. The new list is written next to the old one now and takes its place at the end.
- With two files given, an error did not say which one was broken.
- A very large text that Tab replaced made a saved walk unreadable.
- In a saved walk a value of the wrong kind counted as missing. `"tabStop": "yes"` meant "no Tab stop", and the control was reported. Such a file is refused now. All 371 saved walks can still be read, with the same findings.
- The claims of the README and of `--help` were compared with the code again. Nothing new came up.

Not tried on Windows yet, all of it waits for the run before 0.4.4:

- a second `--leave` key after another window came up, with the new planted window `minimizer`
- a missing program as exit code 3, and the new list taking the place of the old one, on a real Windows (Wine did both)
- the changed Action: a folder for each version, the empty output `report`
- the six corrections in `win` that came after the reading at noon and the three after those, see below
- the build with Visual Studio, and `tests/options.cmake`, `files.cmake`, `action.cmake` and `measure.cmake` there

## Reading as a stranger, 26 December, noon

Everything but `src/judge.cpp` was read from top to bottom, and the README next to it. `win` and the tests that need Windows were only read, not built. No program was walked, nothing ran on GitHub.

- Six faults, all in the changelog: `alt+f04`, a star in a name, options without a value, keys on a line of their own, a slow picture, half a letter in JSON. Five were shown by a failing test first. The slow one was measured: 3840 by 2160 with 5000 areas of that size took 45 seconds and takes 0.3 now. 300 random pictures came out byte for byte as before.
- `**` for a star and not a backslash, because titles hold paths. `C:\work\*` would have changed its meaning.
- `--dismiss` still takes a name that starts with two dashes, a button may be called that. For a file `./--name` works.
- What no test noticed was found by changing one sign at a time in the code (`<` to `<=`, `and` to `or`, `true` to `false` and so on) and running the tests of Linux. Outside `src/main.cpp` and `src/judge.cpp` 197 of about 650 such changes went unnoticed before and about 60 do now. Most of those make no difference, for example a loop that looks at one more pixel outside the picture.
- New tests: the walk key by key, the limits of a saved walk, the words of the report, where the numbers in the picture go, the PNG read by a decoder of its own, what goes to standard output and what does not, a list that grows.
- Two sentences of the README did not hold: that `--open` refuses Alt+F4, and that a new fault fails the build although a list is there. They hold now. The README got one more sentence, for `**`.

Open from this reading:

- The key on a line of its own can turn "unreachable" or "unsure" into "other key". The saved walks are not in this repository, so they have to be judged again before 0.4.4 goes out. The README says what the rules of today give for them.
- `src/judge.cpp` was read and not changed. The same change of signs was done there afterwards, see the next section.

## The judge sign by sign, and `win` once more, 26 December

`src/judge.cpp` was not changed, only `tests/judge_test.cpp` got longer. `win` was read again and not built. No program was walked, nothing ran on GitHub.

- The 371 saved walks were not at hand, so they were not judged again. The question about keys on a line of their own stays open, and the reports of `d67d813` have not been compared with anything.
- One sign or number at a time was changed in `src/judge.cpp`, 1307 changes, of which 1073 could be built. `tests/judge_test.cpp` alone missed 414 of them, now it misses 124. With the address checks of GCC switched on, 109 are left. `tests/rest_test.cpp` and the tests that start the program were not part of this, so some of the 414 may have been noticed there.
- Of the 109 most make no difference, for example a search that starts at the window itself, which is never a control. Five hang on the first fault below. A few are left for windows one pixel wide, a tag `<z>` in a help text and a loop that differs in both directions.
- The new tests: how names are cut and compared, which ids and numbers count, the corner of the window buttons to the pixel, the limits of the picture (ten squares, 55 percent), one and several in every sentence, groups, menus the program draws, dialogs in front.
- `judge_test.cpp` has 114 tests now, 71 before. They pass with GCC and Clang on Linux. The rest of the tests were not run again, nothing they need was changed.

Found in `src/judge.cpp` on the way, not corrected:

- A window that is a web page as a whole can be called clean although most of it is unknown. If the window itself has the framework `Chrome` or `Gecko`, `dialog()` takes it for a dialog that holds every stop and returns 0. The two checks for the drawn part ask for `open < 0` and are skipped. Shown with a pretend window: two buttons, 100 percent unknown, exit code 0. The same window with `Win32` ends with 2. Whether real browsers name their window like this was not looked up. `dialog()` should not return the window itself.

Found in `win` by reading. Corrected in the draft afterwards, not run on Windows yet:

1. `Walker::go`: before a Tab the front window is checked, but then the length of the text is read and the picture is taken, and only after that the key goes out. If another window comes to the front in between, it gets the Tab. That can take long when the program hangs. The keys of `--leave` are checked one by one. The check belongs right before `press`.
2. `Walker::go`: every key of `--open` takes about 0.76 seconds, and nothing in that loop calls `alive()`. From about 26 keys on, the program is ended after 20 seconds with "stopped answering Windows", although it answers.
3. `quietFor`: `GetTickCount64() - lastSign` may read the clock first. If `alive()` stores a later time in between, the difference wraps round to a huge number, and the program is ended as if it hung. It needs a very bad moment. Reading `lastSign` into a variable first avoids it.
4. `Walker::go`: whether the focus stayed is decided by UI Automation alone. Where it says nothing and only Win32 knows the focus, every move counts as "stayed", and the changed picture is noted as `drawn`. A saved walk made by hand shows what follows: after eight silent boxes, a table that keeps Tab is "unsure" and no longer "trap". `win32` has to be compared as well.
5. `Walker::recall` may go on in another window, but whether a window changes by itself is measured only once, in the first one.
6. `rights` returns 0 when the token of the program cannot be read, and `elevatedAbove` then says "not higher". The walk would end with "Tab does not bring the focus to any control" in place of the real reason.

## The Windows side corrected, the other files sign by sign, 26 December

- All six points of the list above are corrected in `win`, one line to a few lines each. **Not run on Windows yet**, and not built there either. The changed lines for the front window and for the silent moves were compiled on Linux with stand-ins for Windows and decide as they should. That says nothing about the rest.
- A program whose token cannot be read now counts as one with higher rights. Whether Windows refuses the token of such a program was not looked up.
- The same change of signs in `keys`, `walk`, `accept`, `report`, `json` and `recording`: of 952 changes that could be built, `judge_test.cpp` and `rest_test.cpp` missed 135, now they miss 79. In `src/main.cpp` `files.cmake` missed 54 of 156, now it misses 43. 25 of those are in the help text and 11 in lines that only matter on Windows. `options.cmake` was not part of this.
- `src/picture.cpp` was not done again, it had its turn at noon.
- 143 tests in `tests` pass with GCC and Clang on Linux, also with address checks. `files.cmake` passes there too. `options.cmake`, `action.cmake` and `measure.cmake` were not run.
- The README and the entry for 0.4.4 were read against the code. Corrected: macOS was named although nobody tried it, not every doubt shares a line, a list that draws itself is `unsure` only next to two other controls, the tests on Linux need CMake 3.21 because of `file(COPY_FILE)`. The changelog said that no rule for a verdict changed, but a key on a line of its own can change one. The numbers from 25 December cannot be checked against the code.

## The six corrections read again, the picture sign by sign, 26 December, afternoon

No program was walked, nothing ran on GitHub or on Windows. `src` was not changed.

`win/session.cpp` and `win/screen.cpp` were read as if the six corrections were not there yet. Three of them hold as they are: the front window, the two times, the silent moves. The other three had something left, corrected now:

- The sign of life for every key of `--open` was missing for `--leave`. 150 of those keys left 24 seconds without one, and after 20 the program is ended. `send` gives the sign now, for both.
- Whether another window changes by itself was measured before the 2.5 seconds in which that window is read. One that was still moving then counted as restless for the whole walk, no picture was compared, and a list that keeps Tab was a `trap` instead of `unsure`. It is measured after the reading now, as for the first window.
- A window that has just closed has no program any more, and `elevatedAbove` says "higher" for that. The walk ended with a wrong reason, although the search for the next window comes a few lines later.

Each of the three was shown on Linux before and after: `win/session.cpp` itself, with stand-ins for Windows, for the reading of controls and for the clock. `win/screen.cpp` was only read.

Whether Windows refuses the token of a program with higher rights is answered in part. Microsoft's page on `OpenProcessToken` says that both programs must come from the same account, so a refusal is possible.

`src/picture.cpp` with one sign, number or statement changed at a time: 924 changes, of which 811 could be built. The tests missed 288, now they miss 52.

- 169 of the 288 were in the digits and the lines that draw them. No test had looked at them, so a 3 could have been drawn as an 8.
- New tests: the picture compared pixel by pixel with one that the test paints by itself, all six places for a number, a window too small for one, a saved walk drawn as boxes, colours that differ in one channel only. The decoder in the tests also refuses lengths and distances that the format does not know, and it checks the check sum.
- An empty window of 1000 by 800 has to stay below 30000 bytes. With one sign changed it had 2.4 million, and nothing noticed.
- Of the 52 left, three are about the limit of 60 million pixels, a test for that would need 240 MB. The others change nothing in the picture, at most the size of the file.
- `tests/rest_test.cpp` and `tests/judge_test.cpp` have 145 tests together. They pass with GCC and Clang on Linux, also with address checks. `files.cmake` passes too. The other scripts were not run.

The 371 saved walks were not at hand this time either. They were not judged again and not compared with `d67d813`.

## Measuring wrong alarms again, plan for January

The numbers in the README come from the programs that the rules were made with. This measurement takes programs that nobody has looked at, and one version that does not change until every finding is counted. It starts only when the owner has agreed to the run.

The question: how often does a build fail although nothing is wrong with the window? "Unreachable" is too rare for a rate of its own. It did not come up in 43 windows of a random draw.

Which programs:

1. The start is the public package list as it was on 25 December 2026, 21:16 UTC. A script keeps open-source programs with a start menu entry that come as one zip, 7z or exe from a GitHub release, without an installer, and are below 150 MB.
2. Browsers, network clients, system tools, games and the like go out by words in their description. The words were fixed before the shuffle, nothing is struck by hand.
3. Programs that were walked before go out. 184 are known from the saved walks. The lists of the first runs were not kept, so a few may slip through.
4. One program per GitHub owner, or one author could decide the result.
5. The rest is sorted by address and shuffled with the seed 20270104. That leaves 272. The SHA-256 of the shuffled addresses, one per line, is `55cd8bad7677e449d264d99eef5831dbc30eb313a10f781bfae3d19d90f9aeec`. The names stay out.

First a small run with 0.4.3, from its tag if `main` has moved on, and the first 12 programs of the list, to see whether the way of counting works. It is ready and has not been started, the owner has not agreed to it yet. About five minutes for the tests and four to five for the programs, with a limit of eight. Some six windows with exit code 0 or 1 are to be expected, which is too few for a rate, so the README gets no number from it. The measurement takes the 56 programs after these 12.

How it runs:

- One run with 0.4.4, the next 56 programs, the first window of each program, `--wait 8000`, no other option. No second try and no replacement: what does not download or shows no window is counted as that.
- In the last draw of this kind 40 programs took 15 minutes, and 21 of them ended with exit code 0 or 1. 56 programs should take about 21 minutes and give about 29 such windows. With the tests that is about 26 minutes, and Windows counts double.

How it is counted:

- `tests/measure.py form` writes a line for every fault, `tests/measure.py count` counts the filled form and says which row of the table below holds. It refuses a form with a fault missing, there twice, or without an answer and a proof. The form holds names out of other programs and stays out of this repository.
- Every fault is looked up in the source code of the walked version. It is wrong if the control can be reached with the keyboard after all, or if a screen reader gets a name for it.
- What cannot be decided counts as wrong in the main number and is listed on its own.
- The main number is the share of windows with exit code 0 or 1 in which at least one fault is wrong. Twenty nameless buttons in one window count once.
- Next to it: right and wrong for each verdict, by finding and by program, and how many windows ended as "not checked".

The form, for each fault:

1. Version: which tag or commit is the walked file from?
2. Place: which file and line makes the control?
3. "Unreachable": who takes the Tab stop away, the program or the toolkit? Is there an access key, a shortcut, a menu entry with the same command, or a key handler in the control, its parents or the window?
4. "Trap": what does the control do with Tab? Does another key lead out, and does the program say so?
5. "No name": is there a name, a label tied to the control, or a text that the toolkit hands out as the name?
6. State: was the control in a state that a person would meet, or only half set up at the start?
7. Answer: `right`, `wrong` or `open`.
8. Proof: file and line, and one sentence. For `open`, what is missing.

The answer comes from the source code, not from the reason in the report. After the last line ten answers, chosen by lot with the seed 20270104, are looked up once more without the first answer in sight. If two or more differ, all of them are done again.

`measure.py` was tried on the 371 saved walks with made-up answers. Walks, exit codes and faults were counted a second time from the text report, and all numbers agreed. The last random draw had 48 faults in 40 walks, so 56 programs should give about 70 to look up.

What the result means:

| Wrong windows | Consequence |
|---|---|
| none in 29 or more | the README may say "fewer than 1 in 10" (95% upper bound 9.8%) |
| at most 1 in 10, or none in fewer than 29 | goal met, the README prints the counts and no rate |
| more than 1 in 10 | goal missed, the README says so at the top, and the weak toolkit goes to "unsure" or "not checked" |

With fewer than 10 "unreachable" from 5 programs the README keeps saying that they are too few. Programs picked for their source code are never mixed in. Rules that come out of this run are checked with its saved walks, but the measured number stays the one of 0.4.4. There is no second draw.

Dates: the small run as soon as it is allowed, the measurement by 6 January, every fault looked up by 10 January, fixes until 20 January. If the run is not allowed by 10 January, it is dropped and the README stays as it is.

## Waiting for the owner

State of 26 December, noon. The branch `draft-0.4.4` holds the draft. It is not merged and was not built on GitHub. Three things wait for a yes, and nobody does them another way before:

1. Two small corrections and two runs. In `tests/options.cmake`, `file(CHMOD ...)` becomes a call of `chmod`, because CMake refuses to change a file that it cannot read. Until then the test `options` fails for everybody but an administrator, on the Linux machine of GitHub as well. In `src/judge.cpp`, a name in `numberPads` changes because Clang warns about it. Then `options` runs once as a user without rights, and the script of the Action once with PowerShell and a stand-in for the program.
2. The small run with the first 12 programs on GitHub's Windows machine.
3. The web window in `src/judge.cpp`: `dialog()` returns the window itself, and a page that is mostly unknown is called clean. The file stays as it is until then.

The measurement with 56 programs needs a yes of its own.

After the first yes: corrections, tests on Linux, one Windows run with `action` switched on, then the list "Not tried on Windows yet" above, merge, 0.4.4 as a hidden pre-release. After the second: the small run from the tag `v0.4.3`. The list of programs and the saved walks are kept outside this repository. The words that strike a program and the programs walked before are there as well. If all that is lost, a new draw by the same rules is needed, with a new SHA-256 written down before the run.

## Next

1. Until 10 January no new features, only fixes. Judge the saved walks again with the draft, because of the keys on a line of their own. The corrections in `win` need a Windows run, the web window needs a yes.
2. The six walks that rules 44, 45, 47 and 49 are for, and the second Qt program, if the owner agrees. They can go into the Windows run before 0.4.4. They are no part of the measurement.
3. The small run and then the measurement above. After it, the rule for boxes with a unit in their name.
4. Try the Action from another repository once this one is public.
5. Windows minutes: the tests take about five minutes, and Windows counts double. The next run is the one before the final version, unless a fix needs it.
6. From 21 January: checks and fixes only. Final version on 23 January.
