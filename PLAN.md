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

A wrong option or an unreadable file ends with 3, so `unchecked: warn` in the Action cannot hide it.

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

The first idea was to sort the templates (RT_DIALOG) out of program files. 892 packages of a public list were unpacked on Linux, 209 of them had dialogs, 11187 dialogs in all. Only 29 leave a named button or a box without a Tab stop: the resource compiler sets WS_TABSTOP by itself, so somebody has to take it away on purpose. A search in public source code for exactly that gave 24 programs instead. One dialog of each was compiled and shown, and 8 more where the arrow keys should do the job.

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

## Next

1. Until 10 January no new features, only fixes.
2. If one more run with programs is made, it should take the six walks that rules 44, 45, 47 and 49 are for, and the second Qt program.
3. Try the Action from another repository once this one is public.
4. Windows minutes: the tests take about five minutes, and Windows counts double. The next run is the one before the final version, unless a fix needs it.
5. From 21 January: checks and fixes only. Final version on 23 January.
