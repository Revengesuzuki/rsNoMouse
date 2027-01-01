# What was done, and what came out

The rounds of work so far, the oldest first, as they were written down at the time. It began on 25 December 2026, after a trial on GitHub's `windows-latest` machine. "Today" and "now" mean the day in the heading. The rules with their numbers are in [design.md](design.md).

## What already exists

| Tool | Presses Tab itself | Compares with every control | State |
|---|---|---|---|
| Accessibility Insights for Windows, Tab stops | no, a person does | no | maintained |
| axe-windows | no, reads properties | reads the tree only | maintained |
| accessibility-verifier (Focus Check) | no, its README says it never sends input | reads the tree only | commits in November 2026 |
| AccChecker (Windows SDK) | documented, yes | documented, "MissingItemInTabOrder" | Microsoft calls it legacy |

AccChecker is the closest. Its Tab check was not seen at work here, and its graphical version was not tried.

Missing names are already covered by axe-windows, so that check stays small here.

## What the trial showed

- UI Automation, focus and key sending all work on `windows-latest`.
- On a window with planted faults, the probe found every planted fault and flagged nothing else. The window without a trap gave the same verdicts in three runs.
- On real programs it found controls that the source code confirms cannot take focus.
- Raw results also held many wrong alarms. The [rules](design.md) come from those.

## What the later runs showed, 25 December

- Option pages that were created as their own window and moved into a dialog later are missing from the UI Automation list. The planted window has such a page now: three elements were missing and came back through the child windows. On the real options dialog that had failed before, 28 came back and all 19 controls got focus.
- The change for links with a text inside holds on Windows: three wrong "no name" became "unsure", the fourth, a box without a name, stayed.
- For the draw, a public package list was cut to open-source programs that unpack without an installer (1018) and shuffled with the seed 20261225. Browsers, Java bundles, network clients and very large downloads were struck by hand before the first run, then the first 32 were taken.
- Of the 32, two could not be downloaded, two were not done after a minute and four showed no window. The two slow ones are not hanging: the watch for hangs, which was added afterwards, did not go off. Why they are slow is open.
- Windows has a newer UI Automation client (CUIAutomation8) with time limits for each call. It calls a box with several lines a document instead of an edit box, which broke two planted tests. The older client stays, and a watch of our own ends a walk when the program is silent for 20 seconds.
- A plain window that never handles Tab now says so: "Tab does not bring the focus to any control". It stays "not checked".
- The program list goes in at dispatch time and is not kept here.

## The two loose ends of 0.1.0

- The slow programs were both made with the same toolkit. They were not slow (half a second per key), the walk had no end: every question about the focus came back with a new id, so each stop looked like a new control. One recording had 1297 of them. Rule 17 is the answer.
- The "trap" that the source code did not confirm was our own fault. The program checks whether Tab is still down when it gets to the key, and we let go of it in the same instant. No finger is that fast. Rule 16 is the answer, and the planted window has such a box now.

Decisions: the 50% in rule 14 comes from 14 recorded windows. The ones with ordinary controls had 0 to 26%, the ones that draw everything had 100%.

## Settings dialogs, 25 December

All eleven Windows tests pass on `main`.

- 67 programs with a classic menu, 16 minutes on Windows. 38 showed no menu with access keys to UI Automation, 13 had no window in front and 8 no suitable entry. The keys were tried on the other 8, and 5 of those opened a dialog, 7 dialogs in all.
- "Unreachable" did not come up. All runs so far: 5 times, 4 right and 1 wrong. The wrong one was a button in Windows' own file dialog, before rule 18.
- Both slow programs of 0.1.0 were walked to the end: 19 of 19 and 53 of 55 controls got focus. In the second one some controls came up late, so it stays "not checked".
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
- The rule waits until the measurement is done. Then it goes into the fixes, with a test for each kind of box, one for "Search (/)" and one for "Find (Ctrl+F)".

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

What has not been tried on Windows yet is listed in [PLAN.md](../PLAN.md).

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

## The walk on Linux, every file number by number, 26 December, evening

No program was walked, nothing ran on GitHub or on Windows. `src` was not changed.

`win/session.cpp` leads the walk and could only be read so far. It is built on Linux now, with headers that stand in for Windows (`tests/fake`) and a desk with a clock, windows and other programs (`tests/session_test.cpp`). 25 tests, they take less than a second and also pass with the address, undefined behaviour and thread checks of GCC. They show the order of things. What Windows really does they cannot show, and `win/screen.cpp` is not part of it.

- The three corrections from the afternoon have a test each. All three fail with the code from before.
- Tried for the first time: the 90 seconds, a window that closes, another program in front once and twice, a minimized window, a dialog that locks it, a greeting, a page that is still loading, a window that sleeps, `--open`, `--leave`, `--dismiss`, a program that hangs or does not start.
- Two faults came out, each shown by a failing test first. A program that took 3.5 seconds for each answer about the focus was silent for more than 20 seconds during one key and was ended as hanging. And if the window closed during the walk, the report blamed another window. Closed during the second reading, it "could not be read".
- Whether a real program answers that slowly was not looked up.

Then one sign, number or statement at a time was changed in the files that had only had their signs changed before:

| File | Could be built | Missed before | Missed now |
|---|---|---|---|
| `walk`, `accept`, `json`, `keys`, `recording`, `report` | 1392 | 111 | 56 |
| `main.cpp`, with `files.cmake` | 166 | 31 | 27 |
| `win/session.cpp` | 518 | 309 | 174 |

- The 56 make no difference with valid input, as far as reading them tells. One is about how letters are counted in an entry with several stars.
- Of the 27, most matter on Windows only. Three are in the help text.
- Of the 174, 54 are waits, sizes and limits that are off by one, and 30 sit in the two functions that convert text, where the stand-ins ignore most values. The rest was not looked at one by one.
- A shortcut in brackets inside other brackets, "Save (now (Ctrl+S))", is not seen. That stays as it is until somebody has such a name.
- While `main.cpp` was changed, one of the changed programs wrote over `tests/accepted.json` in the working copy. The run was done again with copies, and the file is the same as before.
- 147 tests in `tests` and 25 in `session` pass with GCC and Clang, `files.cmake` passes too. `options.cmake`, `action.cmake` and `measure.cmake` were not run.

The plan had grown to more than 500 lines. The rules are in [design.md](design.md) now, the rounds here, the measurement in [measurement.md](measurement.md).

## The other half of `win` on Linux, seven faults, 26 December, night

No program was walked, nothing ran on GitHub or on Windows. `src` and `tests/options.cmake` were not changed. The 371 saved walks were not at hand again, so they were not judged and not compared with the reports of `d67d813`.

`win/screen.cpp` was read from the first line to the last. To show a fault before correcting it, the file is built on Linux now as well: `tests/fake` has more stand-ins, and `tests/screen_test.cpp` has windows, menus, a screen, processes and a UI Automation behind them. 22 tests. They show what the file makes of an answer. Whether Windows gives that answer they cannot show.

Each of these was shown by a failing test first. Five are in `screen.cpp`:

- Nothing gave a sign of life while child windows were asked. 40 of them with 0.7 seconds each made 29 seconds of silence, and after 20 a program counts as hanging. The limit of 15 seconds for the list did not hold there either.
- The same silence in three more places, with 3.5 seconds for each answer: 42 seconds when a control that is not on the list lies ten areas deep, 175 seconds in the search for a button. Asking for the length of a text took 17.5 seconds, just below the limit. The changelog had promised a sign of life with every answer.
- `towupper` knows only A to Z as long as no language is set, and nothing here sets one. "&Öffnen" and "L&öschen" counted as two letters, and the report named a key for both. `CharUpperW` of Windows does not depend on that.
- Only the first taskbar was painted over. The bars of further screens have a class of their own, `Shell_SecondaryTrayWnd`.
- A dialog in front of the window is on the list too. Its parent is the desktop, so the question for the arrow keys went to every window there, also to those of other programs. They only got the question which keys they take, but it is none of our business, and a hanging one costs half a second.

Two are in `session.cpp`:

- For a window that has just closed `GetWindowThreadProcessId` gives 0, and with 0 `GetGUIThreadInfo` answers for the window in front. If that one had a menu open, the walk ended with "a menu was open".
- If another window was in front for a single look only, the report gave the title of the walked window as the other one. It needs a very bad moment.

Then one sign, number, word or statement at a time was changed:

| File | Could be built | Missed before | Missed now |
|---|---|---|---|
| `win/screen.cpp` | 991 | 232 with the first tests | 174 |
| `win/session.cpp` | 539 | 184 | 140 |

- The list of changes was made anew, so the 184 are not the 174 from the last round, but nearly the same ones. All of them were looked at this time.
- New tests in `session` came out of that: a list that cannot be read or takes too long, at the first, the second and a later reading; a window that closes twice; two buttons with the name for `--dismiss`; a long `--wait`; keys that minimize the window a moment later; a focus that gets lost on the way; another window right after the last key. One of them led to the wrong title above. The rest passed at once.
- Of the 140, 28 sit in the two functions that convert text and in the preparation of the console, 55 are waits and limits that are off by one. The others change nothing that a valid answer could show, or only how long the walk waits for a focus that nobody knows.
- Of the 174, most are a zero for a one in an argument that the stand-ins do not look at, or limits that are off by one, or checks for answers that the stand-ins never give.
- 147 tests in `tests`, 26 in `session` and 22 in `screen` pass with GCC and Clang, with the address checks too, and `session` with the thread check. `files.cmake`, `example` and `accepted` pass. `options.cmake`, `action.cmake` and `measure.cmake` were not run.

Seen and left alone: rule 17 also holds for toolkits whose ids do not change. If a control comes up during the walk and has the kind, name and size of exactly one control on the list, it is taken for that one. To change it, the saved walks should be at hand.

The README, the rules and `--help` were compared with the code. `--help` is right. In the README the limits for large and slow windows were missing. In `design.md` the limits were missing as well (rule 56 now), the text said that `win` has no code of rsNoMouse in it, although `session` is there and `screen` takes one function from `src/picture.h`, and that the Windows job is short.

## Planted windows and the Action, two faults, 26 December, late evening

No program was walked, nothing ran on GitHub or on Windows. `src`, `win` and `tests/options.cmake` were not changed. The 371 saved walks were not at hand, so they were not judged and not compared with the reports of `d67d813`.

`planted.cpp`, `planted.cmake`, `dialogs.cpp` and `menukeys.cpp` were read next to `win` as it is now, then `action.yml` and `windows.yml`. Both faults were shown by a failing test first:

- The Action looks for the program in the folder `Release`. Visual Studio makes that folder, but a job can set `CMAKE_GENERATOR` for its own project, and the Action gets it too. With Makefiles and with Ninja the program was one folder higher, with Ninja Multi-Config it was in place. Now the Action names the folder and the build type itself. `action.cmake` takes the two calls of CMake out of `action.yml` and builds a stand-in with them. With the same arguments `rsnomouse` itself ended up in `Release` with all three generators.
- `menukeys` looked for the last letter from A to Z in a key. In "Alt+Ö" that is the "t" of "Alt", so it pressed Alt+T and wrote down keys that do not exist. It leaves out such a menu now, because `--open` does not send the letter anyway. The file is built on Linux too, as part of the test `screen`.

Four planted windows are new, for changes in 0.4.4 that no planted window showed:

| Window | What it shows |
|---|---|
| `letters` | the entries "Öffnen" and "Löschen" have the same letter and get no key, "Über" gets one |
| `clock` | a second taskbar over the window changes all the time, and the change after Tab still counts |
| `closing` | the window closes after the second Tab, and the report says so |
| `palette` | a small window of the program is on the list, and a window next to it that does not belong to it is not asked for its keys |

None of them was tried on Windows, and there was no compiler for Windows at hand. The code was checked with GCC and Clang and throwaway headers, without the part for UI Automation, which did not change. For `letters`, `closing` and `palette` the expected findings were compared with made-up walks, and the menu keys of the old version fail there. For `clock` they are those of `canvas`.

- `dialogs.cpp` needs no change. Nothing in it depends on what changed in `win`.
- `windows.yml` was read without finding a fault.
- `planted.cmake` reads the output as UTF-8 now. Before, CMake on Windows went by the code page of the console.
- 147 tests in `tests`, 26 in `session` and 23 in `screen` pass with GCC and Clang, with GCC also with the address checks. The nine tests of CMake pass, `options` as administrator only.

Seen and left alone: `program` of the Action may be the name of a folder. `Test-Path` says yes to that as well, and the walk would end with 2 and not with 3. There was no PowerShell at hand to show it.

## The saved walks again, and small changes in `src`, 26 December, night

Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed.

**The saved walks.** They were looked for in the notes of the earlier rounds and in the files of all 28 Windows runs on GitHub. Nine runs still had theirs, a few minutes to some hours before GitHub deletes them: 226 walks of programs and 31 of dialogs, 257 of the 371. The rest came from older runs and was gone.

- Each of the 257 was judged by `d67d813` and by the draft. Exit code, report, JSON and picture are the same for all of them. No verdict changed, so there was none to read.
- The question about keys on a line of their own is settled for these walks. They hold 4480 different names and tooltips, 84 of them with more than one line. Not one gives another key than before. The rule stays, the tests show what it is for.
- The numbers in the README that these walks can show were counted again: 70 "unreachable" in 16 dialogs, and four different controls in three of the last 109 programs. Both are right.

**Small changes in `src`.** In all files but `judge.cpp` one sign, number, word or statement at a time was changed, and the tests `core`, `example`, `accepted`, `files` and `options` ran against it, the last one as administrator.

| File | Could be built | Missed before | Missed now |
|---|---|---|---|
| `keys.cpp` | 266 | 8 | 11 |
| `walk.cpp` | 168 | 4 | 4 |
| `accept.cpp` | 154 | 5 | 5 |
| `report.cpp` | 152 | 10 | 8 |
| `main.cpp` | 151 | 15 | 14 |
| `json.cpp` | 304 | 11 | 7 |
| `recording.cpp` | 376 | 12 | 11 |
| `picture.cpp` | 769 | 54 | 54 |

- One fault came out of it. A key in brackets inside other brackets was not seen: "Bold (the marked text (Ctrl+B))". The test was there first and failed, then `keys.cpp` was corrected. The new lines are why more is missed there now, all of it without an effect.
- New tests: JSON without a colon or a comma, words that only begin like `true`, an escape cut off at the end of the file, a picture with a negative side, the place of the line that counts doubts, the sentence about a window from the start, two dashes with nothing behind them, and a row of 400000 brackets.
- What is still missed was read. In `main.cpp` it is mostly the part for Windows, and a list that may not be written, which an administrator can write anyway. In `picture.cpp` it is how the PNG is packed, not what is in it, and limits that are off by one. The rest changes nothing that anybody can see.

**The texts.** README, `design.md`, `measurement.md`, the entry for 0.4.4, `action.yml` and `--help` were read against the code, `judge.cpp` included. Corrected:

- The README did not say why five stops make six controls, or that the Action builds the program first and needs a compiler.
- `design.md` called the other buttons of a radio group "arrow keys". They count as reached and are not listed. In rule 28 it is each square that is left out, not a column of them.
- `measurement.md` spoke of 40 programs in the last random draw. The draw had 29, the run 40.
- The output `result` of the Action is 3 for files too, and `--help` says what `--record` is for.

No new fault was found in `judge.cpp`. 151 tests in `tests` pass with GCC and Clang, with GCC also with the address checks.

## Rule 17, one fault, and the four windows again, 26 December, late night

Nothing ran on GitHub or on Windows, and no program was walked. `src` and `tests/options.cmake` were not changed.

**Rule 17.** Seven Windows runs still had their files, with 209 of the saved walks. Judged by `d67d813` and by the draft they give the same exit codes, reports, JSON and pictures. The question from "The other half of `win` on Linux" was whether a new control is ever taken for an old one with the same kind, name and size.

- Once it was. In a web page Tab opens a palette, goes through "Yellow", "Orange", "Green" and so on, and then opens the next one. That one has an "Orange" as well. The walk wrote down the first "Orange" again, three pixels away from the "Red" that had the focus before, and both are 22 pixels wide. Two buttons of one row cannot lie like that. So the round counted as finished after 27 stops, and the report said that Tab goes round in a loop and never returns to 8 controls.
- The ids of that toolkit do not change. The size is only there for toolkits that give out a new id with every question, so the tool now asks for the focus a second time. If the id is still the same, the control is a new one. The test was there first and failed.
- The place still counts for every toolkit. A button that a page makes anew in the same place is the same button.
- All 239 rounds in these walks were looked at. Four came back to something other than one of the first two stops. Two of them are in this walk, one is a table that moves Tab between its cells, one a window with four stops.
- What the walks cannot show: how often the size was right for a control that a page made anew somewhere else, because a walk does not say how a control was recognized. Such a control now counts as missing from the list. That costs findings and makes no wrong ones.

**`letters`, `clock`, `closing` and `palette`** were read once more next to `win`, and no fault was found. The 20 planted walks of the last Windows run were at hand this time. `planted.cmake` accepts all of them when the draft judges them. For the four new windows such a walk was changed by hand: a menu and three buttons, a small window, a walk that ends after the second Tab, and for `clock` the walk of `canvas` as it is. It accepts those too. That says something about the expected findings and nothing about Windows.

151 tests in `tests`, 26 in `session` and 24 in `screen` pass with GCC and Clang, with GCC also with the address checks. The nine tests of CMake pass, `options` as administrator only.

## Controls that are made anew, and a pair of windows for each verdict, 26 December, last round

Nothing ran on GitHub or on Windows, and no program was walked. `src` and `tests/options.cmake` were not changed.

The round before had left a question: does a finding get lost when a page makes a button anew somewhere else? No test could answer it, because none had a walk and the reading of `screen.cpp` in it at once. `tests/whole_test.cpp` has both, and the verdicts, over the made-up Windows that `screen_test.cpp` already had (now in `tests/fake/desk.h`). Every window comes with a forgotten button and without one. What the report should say was written down before the first run of each window, and stayed. One window was changed after its first run: the moving button came back to its old place whenever it had the focus, so it showed nothing.

| Window | `d913f37` | `496b7e7` | now |
|---|---|---|---|
| nothing changes | right | right | right |
| a toolbar is drawn anew, once | right | right | right |
| a toolbar is drawn anew after every key | right | **lost** | right |
| a list makes its rows anew when it scrolls | right | **lost, and stuck in the list** | right |
| the same, with a "Delete" in every row | **lost, and stuck** | **lost, and stuck** | right |
| a list that has only the rows one can see | not checked | not checked | not checked |
| a button moves and keeps its id | right | right | right |
| a button moves and is made anew | right | **lost** | right |
| two palettes with an "Orange" each | **round too short** | right | right |

- So the correction of the round before did lose findings. It took every new id for a new control. Now a control counts as an old one that was made anew if the old one is gone and everything around the new one looks as it did around the old one.
- The "Delete" in every row is an older fault. After the list has moved by one row, the button of row 5 stands exactly where that of row 4 was. The place alone does not count any more, what the button stands in has to look the same.
- No window got a wrong fault, before or after.

What is left, and the README says so: if the neighbours change as well, or if a list has only the rows one can see, the window is "not checked". The report names the button there, but it is no fault then. That comes from rule 9 in `judge.cpp`. Two palettes that are the same in everything are still taken for one if the first was open at the start.

**One pair for each verdict.** There are eight. On Linux none of them had gone all the way through both files in `win`. `session_test` had some of them, with a list that was made up. Now each has a window that gets it and one that must not, in `whole_test`. On Windows the planted windows have all of them but "accepted", which only the trial of the Action uses. One pair is one reason: "unsure" alone has more than twenty, and the others are still tested with saved and made-up walks only.

The 209 walks at hand were judged by `d67d813` and by the draft once more: the same exit codes, reports, JSON and pictures. They cannot show the new rule, because it works while a window is walked.

In the new part of `screen.cpp` one sign or word at a time was changed. Of 76 changes that could be built the tests missed 9. One got a test. The rest are limits that no window here reaches, a list that changes between two questions, and two that only cost time.

151 tests in `tests`, 26 in `session`, 25 in `screen` and 14 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only.

## Taken apart piece by piece, 26 December, late night

Nothing ran on GitHub or on Windows, and no program was walked. `src`, `win` and `tests/options.cmake` were not changed, so the saved walks were not judged again. All changes to the code named here were made in a copy.

**Conditions and statements.** So far one sign, number, word or statement at a time had been changed, in `judge.cpp` only signs and numbers. This time one part of a condition after the other was replaced by `true` or `false`. In `judge.cpp` and `win` single statements were taken out as well, and `true` and `false` swapped.

| File | Could be built | Missed before | Missed now |
|---|---|---|---|
| `src/judge.cpp` | 915 | 140 | 41 |
| `win/screen.cpp` | 717 | 109 | 104 |
| `win/session.cpp` | 373 | 71 | 68 |
| `keys`, `walk`, `accept`, `report`, `json`, `recording`, `picture` | 280 | 29 | 21 |

- Of the 41, most only keep the code from reading outside a list or a word. The others change nothing in a report, as far as reading them tells. Two lists of ids for the window buttons do the same job twice.
- What is left in `win` was read by line and not run one by one. Most of it are checks for answers that the stand-ins never give, waits, and memory that is given back.
- `main.cpp` was not part of this.
- The new tests: 10 in `judge_test`, 2 in `rest_test`, 2 in `session_test` and one in `whole_test`, and more lines in two others. Among them are a walk of more than 600 keys, which would have passed as finished, a program with higher rights, a window of the program in front that locks nothing, and radio buttons next to other buttons.

**A fault in `judge.cpp`, not corrected.** One of the new tests had a window with two controls. Tab goes from the first into the second, and no key gets it out again. The exit code is 0. `stuck()` counts the stops of Tab and the controls that never had the focus. The first control is neither, because the walk began there. The same way nothing is said if Shift+Tab leads from the control to all the others. PLAN.md has the details and what a correction does to the saved walks. One of them shows the trap in a real program.

**The rules.** Each of the 56 rules in `design.md` was taken out of the code or bent, in 105 places, and the tests had to notice. All were noticed but one: a nameless control that was missing from the list is "unsure" and not a fault (the second half of rule 22). It has a test now. Rule 17 was done in the round before. Two rules said less than the code does: rule 12 holds for everything that is no known kind of control, and rule 14 says nothing about a window with fewer than ten squares with something in them.

163 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only.

## `main.cpp`, three faults, and the README line by line, 27 December

Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed. No saved walk was at hand, and the pages of the old runs do not offer them any more, so none was judged again. Of `src` only `main.cpp` changed. It reads and writes the files and judges nothing.

**One change at a time.** The round before had left out `main.cpp`. Its signs, numbers, words, names, statements and texts were changed one by one, and every part of a condition became `true` and `false`. The part for Windows and the text of `--help` stayed out. Then `files`, `options`, `measure` and `accepted` ran.

| `src/main.cpp` | Could be built | Missed |
|---|---|---|
| before | 515 | 40 |
| now, as administrator | 558 | 25 |
| now, as an ordinary user | 558 | 18 |

- An administrator can write a list that is locked. The new test for that runs only without these rights, as on GitHub's Linux machine. `files` ran once that way here. `options` did not, that run waits for a yes.
- Of the 18, four are about `--wait`, which only counts on Windows. Two need a list that cannot take the place of the old one although it could be written. The others change a file name nobody sees, or nothing at all.
- The first count was wrong. A changed program had written into `tests/accepted.json`, and from there on every test failed for that reason. Each change gets its own copy of the tests now.

**Three faults, found by hand on the way, corrected.**

- `--accept list.json --json list.json` read the list and then wrote the findings over it. The reasons were lost, and the exit code was that of the findings. `--replay` with the same name for another file lost the saved walk. Two options that name one file are refused now, also if the names are written differently or one is a link.
- `--accept-new list.json` writes `list.json.new` first. A file that had this name before was overwritten and removed. A free name is taken now.
- A folder in the place of a file gave an error of the C++ library that did not say which file it was about. That happened on Linux only.

Looked at and left alone: if the list is a link, the new list takes the place of the link. The report itself on a full disk is cut off without exit code 3, only `--json -` notices that.

**The README.** Every command in it that Linux can run ran in a clean folder, and the exit codes were compared with the table, one saved walk made up for each result. All were right, and so was the report of the example. Three things were missing: where the program is after a build, that PowerShell wants `.\rsnomouse`, and that `options` fails on Linux without administrator rights.

The README has pictures since today, the same ones on `main`. The drawing for "Install" is not used, there is no such section.

163 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only.

## Damaged files, and names and texts one by one, 27 December, night

Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed. In `src` it was `json.cpp` and `main.cpp`. How a walk is judged is the same, so no saved walk is missing for this round. The branch `readme-pictures` was the same as `main` and is deleted.

**Damaged files.** Saved walks and lists were damaged by a program that keeps every input that reaches new code: bytes changed, cut off, put in or taken out, values out of range or of another kind, parts of other files, letters that are not UTF-8. About 740000 inputs went through the final reader, with the address checks of GCC. 133000 of them came from 14 files in which each byte was taken out, cut off at or replaced in turn. What could be read was judged, reported, drawn, written and read again.

- No crash, no access outside of anything, no input that took three seconds.
- A walk or list that was written and read again was the same one and got the same report. A new list covered its own faults each time.
- A file that is not UTF-8 was read. An entry with an umlaut from an editor that saves in another encoding fitted nothing, and the report did not say why. The same bytes went on into the file of `--json`, which is no JSON then. Such a file is refused now, with the place.
- The key of a step is only looked at when the walk is followed. A wrong one was refused without the name of the file, after `--record` had written the walk again. It is refused while reading now.
- Large files, up to 200 MB: the slowest took five seconds, a list with 100000 entries for a window with 6000 controls. A file with ten million numbers needs 2 GB of memory before it is refused. That is left alone, no walk looks like that.

**One change at a time.** Names that could be mixed up, such as `x` and `y` or `className` and `automationId`, and texts had been tried in `main.cpp` only. Now they were in all files but `judge.cpp`. In `src` signs, words, statements, every part of a condition and, except in `picture.cpp`, numbers were done again, because the lists of the rounds before are gone.

| File | Could be built | Missed before | Missed now |
|---|---|---|---|
| `json.cpp` | 523 | 45 | 24 |
| `keys.cpp` | 505 | 49 | 25 |
| `accept.cpp` | 314 | 18 | 12 |
| `report.cpp` | 406 | 45 | 16 |
| `recording.cpp` | 773 | 64 | 13 |
| `walk.cpp` | 307 | 8 | 8 |
| `picture.cpp`, without numbers | 591 | 37 | 26 |
| `win/screen.cpp`, names and texts | 138 | 8 | 6 |
| `win/session.cpp`, names and texts | 126 | 18 | 12 |

- No fault came out of it. The gaps were real, though: 28 of the 29 names for keys such as "Home", most of the names of controls in a saved walk, `x` and `y` of the picture, the names in the JSON report, the messages about a damaged file, and entries of a list that belong to another window. All have tests now, twelve new ones in `tests` and more lines in `session` and `screen`.
- What is left was read. It changes nothing in a report, only how long something takes, or needs an answer that Windows does not give.

**Options and exit codes.** `--help`, the README, `design.md`, `action.yml` and the code were compared one by one. The exit codes agree, and so do the inputs and outputs of the Action. What was missing: `--help` did not say which keys `--open` and `--leave` take, that `--dismiss` can be given more than once, or that there is a `--help`. The README named only some of the keys that are refused, and nobody said that `--wait` ends at 999999.

175 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only. `files` passes as an ordinary user too.

## A limit for values, the rules with their tests, and the numbers in the README, 27 December, early morning

Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed. In `src` it was `json.cpp`, which judges nothing.

**Ten million numbers.** The round before had left alone that such a file needs 2 GB before it is refused. No real walk was at hand to be measured, so the limit comes from what the program can save: 6000 elements with every value there is, 3000 menu entries, 600 steps and the picture of a screen of 7680 by 4320 make fewer than 200000 values. The example in `tests` has 170. The limit is a million, five times the largest walk. It counts values and not bytes, because one value takes two bytes in the file and up to 200 in memory.

| File | Size | Before | Now |
|---|---|---|---|
| ten million numbers | 20 MB | 2063 MB, 1.3 s | 257 MB, 0.1 s |
| ten million empty texts | 30 MB | 2072 MB, 1.4 s | 267 MB, 0.2 s |
| five million objects with one number | 40 MB | 1770 MB, 1.4 s | 191 MB, 0.2 s |
| a walk of 6000 elements with every value, 2000 menu entries and 600 steps | 3 MB | 43 MB | 43 MB |

- The memory is the most that the program had at one time, on Linux, built with GCC.
- A list with 166000 entries is still read, with 235 MB. The files with 240000 steps and with 300000 entries that an earlier round tried are refused now. Nobody has such a list, and a walk ends after 600 keys.
- A large file with few values is not limited. One with a single text of 100 MB took 505 MB.

**The rules and their tests.** An earlier round had taken all 56 rules out of the code and seen the tests notice, but it had not written down which test holds which rule. This was done again for that, in 136 places, with the verdicts, the exit codes and the section "Safety" as well, which had not been part of it. The result is [rules.md](rules.md).

- Two places went unnoticed. Two nameless controls outside the window share a line (rule 51), and only one was ever tested. The limit of 90 seconds (rule 56) could be five seconds longer. Both have tests now.
- One sentence was missing in `design.md`: the keys of `--open` go to whichever window of the program is in front.
- Rules 18 and 23 say more than `judge.cpp` does. That is in PLAN.md and waits.

**The numbers in the README**, compared with the records in this file:

- "More than 300 programs were started and walked" was too much. The groups named here add up to 303 at the most, a few may be in it twice, and not every one showed a window. The README says "about 300 were started" now.
- The table had one `trap`. There were two in real programs. The first, of 0.1.0, was wrong and our own fault, see "The two loose ends of 0.1.0". The sentence further down that calls the second one the first in a real program is wrong.
- The 130 `no name` begin with the run of the settings dialogs. Those of the runs before were never counted, and at least three were wrong. The README says so now.
- 56 `unreachable` with 11 right and 45 wrong, 130 `no name` with 115 and 15, 13 of these 15 from tooltips of Qt, 43 windows without `unreachable`, 31 dialogs with 70, 55, 8 and 7, and the four that are left of the last 109 programs: all agree.
- Not written down here, and without the saved walks not to be counted again: that the right `unreachable` come from six programs and the other five wrong ones from four, 33 `no name` in the third run of which 21 were looked up, and 9, 6, 12 and 2 for the last draw of 29. They stay as they are.

**Other tools**, looked up again:

- Accessibility Insights: its page says that a person presses the keys, and the tool numbers the stops. AccChecker: the page still has a routine that sends Tab, `CheckTabbingUia`, and Microsoft calls the program a legacy tool. axe-windows: version 2.4.2 of November 2024 is still the newest.
- New are two tools that look for controls without a keyboard in the source code: XamlA11y for WPF, WinUI, Avalonia and MAUI (0.8.0 of 26 December 2026), and WinForms Tab Audit for `Designer.cs` files (0.2.0, a preview). Neither starts the program. They were not tried, this comes from their own pages.
- For web pages there are young tools that press Tab and compare, as rsNoMouse does for windows. None that does it for Windows programs was found.

176 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only. `files` passes as an ordinary user too.

## Long texts in a file, a build with mingw, and the rules read against the code, 27 December, morning

Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed.

**One long text.** The round before counts values and had left this open. The tests came first and failed with the old code.

| File | Size | Before | Now |
|---|---|---|---|
| a list with one text of 100 MB | 100 MB | 517 MB, read | 200 MB, refused |
| a walk with one name of 100 MB | 100 MB | 322 MB, read | 200 MB, refused |
| a walk with 1000 buttons in a window whose id has 1 MB | 1 MB | 4021 MB | 25 MB |
| the same walk with a short id, and one entry with a reason of 1 MB for all of them | 1 MB | 4028 MB | refused |
| a list with one text, right below the limit | 64 MB | 332 MB | 332 MB |
| a million values and one text, right below both limits | 64 MB | 512 MB | 512 MB |
| 6000 elements with every value, 3000 menu entries and 600 steps | 3 MB | 44 MB | 44 MB |

- The memory is the most that the program had at one time, on Linux, built with GCC.
- The limit is the size of the file, 64 MB. The walk takes names and help texts as long as the program hands them out, so there is no longest text to go by. What the walk does limit adds up to 37 MB for the menu, if each of 3000 entries lies seven menus deep and every name has 511 letters of three bytes, and to 3 MB for 6000 elements with ordinary names. A test writes such a walk with 500 bytes in each text of each element, 65.8 million bytes in all, and reads it again. The limit is 67108864.
- `--record` and `--accept-new` write no file above the limit. They end with exit code 3 then, the report still comes, and an old list stays. So `--replay` and `--accept` never refuse a file for its size that the tool wrote itself.
- Reading stops one block after the limit, so a file without an end does not fill the memory either.
- The two rows with 4 GB came out while the first one was measured. The report names the window for every finding, and it cuts names but no ids. Names, ids, classes, keys and menu entries are cut after 4000 bytes when a saved walk is read. Refusing them would not do, because a walk saves what the program says. Only a program with an id that long gets another report from `--replay` than from the walk. Help texts stay whole, because a key may stand at their end and the report shows 80 bytes of them. The reason in a list is refused above 10000 bytes and not cut, because somebody wrote it.
- 26 changes, one at a time, were made to the new lines. The tests noticed 25. The last one makes no difference: a text of exactly 4000 bytes is copied instead of handed on.

**mingw.** GCC 13 of mingw built the whole project on Linux, with the four newest planted windows `letters`, `clock`, `closing` and `palette` and both files in `win`. No error and no warning. Clang 18, told to build for Windows with the same headers, has nothing to say about `win`, `planted.cpp`, `dialogs.cpp` and `menukeys.cpp` either, only the known warning in `judge.cpp` about a name in `numberPads`. The programs were not started, so this says nothing about how the windows behave.

**The documents against the code.** Every rule in `design.md`, every sentence about behaviour in the README and every function and test named in `rules.md` was compared with the code. The numbers under "How often is it wrong?" and the other tools had their turn in the round before. All 204 names in the tables of `rules.md` exist. Wrong or missing were:

- Rule 55 did not say that a combo box with nothing but a value is "unsure". That was decided earlier, see above.
- Rule 56 and the README left out the 20 seconds after which a program that does not answer is ended. The test for it is in `rules.md` now. Without the limit it does not come to an end.
- "Other key" in the table of `design.md` left out menu entries with the same command and editors that `--leave` gets out of. "Unreachable" left out controls without a Tab stop style.
- `design.md` said that most tests replay recordings. They judge walks made up in the code.

178 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only. The example and a walk of 6000 elements give the same JSON and the same saved walk as before, byte for byte.

## Public now, less memory for long texts, and the README from an empty folder, 31 December

The repository has been public since today. Nothing ran on GitHub or on Windows, and no program was walked. `src/judge.cpp`, `win` and `tests/options.cmake` were not changed.

**The texts.** `PLAN.md`, `measurement.md` and `design.md` still spoke of a hidden release and of Windows minutes that count double. The standard machines of GitHub cost nothing in a public repository, says its page on billing. What went wrong with a tool and a toolkit of others is no longer told under their names. The toolkits in the rules keep theirs, because the rules are about them.

**Memory.** The 512 MB of the section before were measured before names were cut. The last version of that day needed 364 MB for the same file. All files here are right below 64 MB, unless it says otherwise:

| File | Before | Now |
|---|---|---|
| a walk with one long name | 251 MB | 131 MB |
| a walk with 6000 elements, long names and long help texts | 230 MB | 144 MB |
| a million numbers and one long text | 364 MB | 301 MB |
| the same, with the text in a tooltip that comes first | 364 MB | 364 MB |
| a million numbers | 302 MB | 301 MB |
| a walk with one long text as the reason for "not checked" | 376 MB | 376 MB |
| a list with one long text | 323 MB | 387 MB |
| the largest ordinary walk, 3 MB | 43 MB | 43 MB |

- The memory is the most that the program had at one time, on Linux, built with GCC, the middle of three runs.
- Two things were changed. `json.cpp` looks for the end of a text first and takes the room for it at once, where the text grew letter by letter and was in memory twice while it moved. `recording.cpp` takes the texts out of the JSON and does not copy them.
- The list got worse. The program holds no more than before at any one time, but the C library on Linux keeps the room of the freed text and does not find a use for it. The copy that leaves this gap is made in `accept.cpp`, which was not part of this round.
- So the largest number has not come down. Where the report quotes a text of 64 MB it is built out of several copies, and that is in `report.cpp`. Nobody has such a file, so it stays.
- Left alone as well: a list of a million values takes 120 MB and for a moment 60 more while it grows. Counting them beforehand would save the 60, for files that do not exist.
- The program before and after the change got 20000 inputs, three walks and a list with up to two damaged places each. Exit code, report, annotations, JSON, saved walk, picture and messages were the same for all of them, byte for byte. 11578 of the walks could be read. The seven large files gave the same too.

**The README from an empty folder.** An ordinary user on Linux with nothing but the files of the draft typed every command that works there. The report of the example is the one in the README, letter by letter. The exit codes, the keys that are refused, the list, the stars and the picture are as described, and one test of ten fails, the one the README names. All links to GitHub and inside the page lead somewhere, and all pictures load. What stopped a newcomer:

- `rsnomouse --replay tests/example.json` was said to work on Linux, but the program is `build/rsnomouse` there. And who has only the zip has no `tests` folder. Both are said now.
- "Build" began with CMake and did not say where the source comes from.
- The list written for the example has two entries, the README showed one without saying so.

The Action, the zip and everything with a window of its own cannot be tried on Linux and were only read.

178 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. The ten tests of CMake pass, `options` as administrator only. GCC of mingw still builds the Windows side without a warning.

## The first run on Windows since 0.4.3, and the rest of the memory, 31 December, later

**On GitHub.** The ordinary tests ran once on Windows, on `efea398`: 32 of 32 passed in four and a half minutes, 25 of them with a planted window. The step with the zip passed too. The Action was not switched on and no other program was walked. `PLAN.md` says what that covers and what it does not. The tests on Linux ran on `d807c02`, with address checks: nine of ten passed. `options` failed where it was expected to, at `file(CHMOD ...)` in line 71, because the machine has no administrator. That correction waits for the owner, so nothing was merged and there is no release.

**Memory.** The largest number of the section before came from `accept.cpp` and `report.cpp`, which built one long text out of several copies. The report, the annotations and the JSON get each text right in its place now, the list takes its texts out of the JSON, and room for a long text is made once. All files are right below 64 MB:

| File | Before | Now |
|---|---|---|
| a walk that ended early, with one long text as the reason | 388 MB | 195 MB |
| the same with `--json` and `--github` | 444 MB | 196 MB |
| a walk with one long note | 260 MB | 132 MB |
| a list with one long text | 388 MB | 196 MB |
| the same with `--json` and `--github` | 448 MB | 196 MB |
| the same list for `--accept-new` | 516 MB | 260 MB |
| a list with 4400 entries of 15000 bytes | 198 MB | 159 MB |
| a million numbers, and one long text in a tooltip that comes first | 364 MB | 364 MB |

- The memory is the most that the program had at one time, on Linux, built with GCC, the middle of three runs.
- The last row is the largest now. It is made in `json.cpp`, where the numbers are read, and nobody has such a file.
- The program before and after the change got 28300 damaged and undamaged pairs of a walk and a list. Exit code, report, annotations, JSON, saved walk, picture and list were the same for all of them, byte for byte. The only difference was in messages about damaged files, see below.

**Everything outside `judge.cpp` read again.** Three faults came out, each shown first with the program from before:

- A character from U+0080 to U+009F was taken out of a text by moving everything behind it. A million of them in one text took 23 seconds, now 0.02.
- `--accept-new` with a link to a list put a file in the place of the link. The list behind it did not get the new entries, and whoever used that one saw the faults again.
- "There is no control of the type ..." and "... is unknown" repeated the text from the file as it was, with control characters and without a limit. A walk that somebody sends could give orders to the terminal that way.

`win` was read as well, and nothing was changed there. Long texts full of brackets or line breaks, 150000 menu entries next to 6000 elements and 249000 accepted entries take less than half a second each.

181 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. GCC of mingw still builds the Windows side without a warning. The three corrections have not been tried on Windows.

## Another check outside `judge.cpp`, and the second run on Windows, 31 December, night

**What was checked.** All of `src` but `judge.cpp`, `action.yml`, and every way in which a file of the user could be deleted or written over. Four faults came out, each shown first with the program from before:

- An output with the name of the program that is walked, or of a file that is passed to it, was not refused. The findings would have been written over it after the walk. This was seen in the code and in the missing message, no program was lost over it.
- With a link to nothing named `list.json.new` next to the list, `--accept-new list.json` wrote through that link, and `list.json` was the link afterwards.
- The machines of GitHub take a line that begins with `::`, and `##[` anywhere in a line, for a command. [Their source code](https://github.com/actions/runner/blob/main/src/Runner.Common/ActionCommand.cs) says so. A saved walk could carry such commands in its notes, and a program in the names of its controls.
- The same went for `--json -`. `[` is written as `\u005b` behind `##` now, which is the same letter for everybody who reads the file.

What stays as it is: an output replaces a file of the same name that has nothing to do with the program, as with other tools of the command line. A file inside an argument, such as `--file=notes.txt`, is not recognized as one.

**Files that mean harm.** 21000 made-up walks with extreme numbers, odd texts and lists that grow from one to the next went through the build with checks for addresses and undefined behaviour. About a third was refused with exit code 3, the rest was judged. No crash and no complaint. 6000 damaged pairs of a walk and a list gave the same as `efea398`, except for messages about damaged files. Empty files, `/dev/null` and a file without an end are refused with exit code 3. The large files of the round before were not measured again.

**On GitHub.** `7ac1836` passed 32 of 32 tests on Windows, with the zip step, without the Action and without other programs. On Linux nine of ten passed, `options` failed in line 71 as before.

The machine for Linux needed four minutes this time and is stopped after six, so its limit is ten now.

The README names the web page of 3 under "Waiting for the owner" as a known fault too, and the dates are the new ones.

182 tests in `tests`, 28 in `session`, 25 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks.

## Which program starts, a second machine, and links on Windows, 31 December, morning

**The second full check.** This time with everything that starts something else. rsNoMouse gave the name of the program to Windows and let it search. `tests/search.cmake` puts files with borrowed names in the way. They are harmless: `tests/impostor.cpp` writes a note next to itself and ends. The first run on Windows, before the correction, showed:

- An impostor named `hostname.exe` in the current folder ran, and not the program of Windows. One next to rsNoMouse ran as well, although nobody would look for it there.
- An impostor named `cmd.exe` did not run when a batch file was started, but `./go.bat` did not start at all.
- The argument `good&echo>bad.txt` for a batch file was accepted. The second command had no effect here, because the program was ended first. It is refused now.

The program is looked for in `findProgram` now, and Windows gets the whole path. With that correction the second run left one failure:

- About every library of Windows had a file with its name in the folder of rsNoMouse, with two words of text in it. The walk failed, so one of them was loaded. Which one was not looked up. In a folder for downloads that would be a way in for somebody else's code. `SetDefaultDllDirectories` and a switch of the linker allow only the folder of Windows now.

The machine of GitHub, `tests/field.ps1` and the Action start programs by their whole path or through PowerShell, which does not look into the current folder. That was read and not tried.

**A second machine.** The run on Windows has a second job now. It gets the package and a planted window, and neither the source nor a build. It looks at what is in the package and whether that needs the runtime of Visual Studio, types the commands of the README, and checks at the end that the walked program is unchanged, that no file is there which nobody asked for, and that nothing was left running.

**Links.** The tests for links to a list run on Windows as well. On the machine of GitHub they have to, elsewhere they are left out if the user may not make links.

**The third check.** All of `src` but `judge.cpp`, both files in `win` and the script of the Action, with the question what stays behind on the computer of the user. Two faults:

- `--accept-new List.json --json list.json` wrote the list and then the findings over it, because Windows knows no difference between the two names. Shown with Wine, corrected for the letters A to Z. With other letters, as in `Ä.json` and `ä.json`, it can still happen as long as neither file is there.
- rsNoMouse switched the console to UTF-8 and left it that way. With Wine the version from before left code page 65001 behind, and this one gives 850 back. `tests/search.cmake` asks the same on Windows, with a second program that does leave it changed. If somebody ends rsNoMouse with Ctrl+C, the console still stays as it is.

8000 more made-up walks with extreme numbers gave no crash and no complaint of the address checks, and 5000 damaged pairs of a walk and a list gave the same as `efea398`, except for the messages about them.

The second and the third check both found something, so the count of clean ones is at zero.

182 tests in `tests`, 29 in `session`, 26 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. On Windows 33 of 33 passed on `af08200`. On Linux nine of ten did, `options` failed as before.

## Files that cannot be replaced, made-up Windows by the thousand, and an example for the Action, 31 December, noon

The run on Linux for `af08200` was looked up. It is red because of `options`, in line 71 as before, and the other nine tests passed.

**The fourth check**, all of `src` but `judge.cpp`, both files in `win` and the Action, with the question what happens when a file is not what its name says. Each fault was shown first with the program from before:

- If the old list could be opened but not replaced, `--accept-new` said "1 new in list.json" and ended with exit code 0. The list was the old one. The code asked for the error only after it had removed the new file, and that had gone well. On Windows it is enough that another program has the list open.
- `Ä.json` and `ä.json` are one file for Windows, and the comparison knew only A to Z. It asks Windows now. A link to nothing and the file it leads to are one file as well, and that shows only when one of them is written. So every output is compared once more with those already written.
- A link to a list that did not exist yet became the list.
- A report that did not fit on the disk was lost without a word.
- An output with the path of a program that was found in `PATH` was not refused.
- U+009B got into the output of `--json -`.

**The fifth**, with every call that opens, reads, writes, renames or looks at a file failing once, in 423 runs on Linux: if Linux could not say whether a list is a link, a link was replaced. The same runs show the first fault above in the old program, and nothing in the new one.

**The sixth**, with odd surroundings: closed outputs, a current folder that is gone, long names, names that are not UTF-8, pipes. The new list lost the rights of the old one. Two things stay as they are. A second hard link to a list keeps the old text. On Windows a new list gets the rights of its folder, not those that somebody gave to the old file.

**The seventh** put random windows below both files in `win`: controls that come, go and are made anew, other windows in front, programs that answer slowly or not at all. After each walk it asked whether a key went to another program, whether every handle was given back, whether the program was closed, and whether the saved walk says the same as the live one. One fault came out, the difference of two places far beyond any screen. In three broken copies of `session.cpp`, each without one of its looks at the front window, the same runs found the missing look.

Looking for large files after that showed that the delete character took six times its room in JSON since that day. It is written as it is again. It also showed the slow file under 6 in `PLAN.md`.

**The eighth**, on the final code, found nothing: 6000 random windows, the 423 runs with a failing call, 4000 made-up walks with lists compared with the version from the morning, eight very large files, and cppcheck. One hostile file of 64 MB with nothing but U+009B needs 414 MB of memory now.

**The ninth** compared the README, the rules and `--help` with the program, 384 statements, links and names of tests in all. One thing was missing in the documents: two controls with the same name right next to each other count as one. That is meant for an icon and its text. Two buttons "Delete" side by side share a line as well, and only the JSON says that they are two. README and rule 8 say so now, and the program is as it was. So there are not two clean checks in a row yet.

What was not tried: two runs that write one list at the same moment. The later one can lose the entries of the other.

182 tests in `tests`, 29 in `session`, 27 in `screen` and 15 in `whole` pass with GCC and Clang, with GCC also with the address checks. On Windows 33 of 34 passed on `a999323`, and the red one was the window of `docs/action-example`: the arrow keys led to its forgotten button, so rsNoMouse was right and the example was not. It took two more runs until the groups were right, and then 34 of 34 passed on `18517be`. On Linux nine of ten did, `options` failed as before.

## What the owner allowed, and `judge.cpp` in the full checks, 31 December, afternoon

The owner wants nothing on the list of open work left out. So `src/judge.cpp` and `tests/options.cmake` were changed, for the first time since 26 December. Each fault was shown with a failing test first.

- `options` runs for a user without rights now. It did so on Linux here and on the machine of GitHub.
- Clang builds everything without a warning.
- `dialog()`, `stuck()` and the parts of Windows' file dialog follow the rules, as described in `PLAN.md` until today. A control that keeps Tab after every other Tab stop had the focus is "unsure" and not a "trap". One saved walk got a new trap from this change on 26 December. Whether it was a real one could not be looked up, because no walk is at hand any more: the machine that had them is gone, and GitHub has deleted its copies. So the more careful word was taken.
- For the same reason the new `judge.cpp` has not been compared with any saved walk. What replaces it is 60000 random windows, judged by the old and the new code. 6302 of them differ, and every kind of difference comes from today's changes.
- The two scripts of the Action ran with PowerShell on Linux, with stand-ins for CMake and for the program: 58 checks of arguments, exit codes, outputs and the summary, none failed. GitHub's way to start such a script turns every exit code that is not 0 into 1, so only the output `result` tells a 2 from a 3.

**Two runs, one list.** Two runs with `--accept-new list.json` at the same moment: in 385 of 400 pairs one took the entries of the other out of the list. Both could also have picked the same name for the new file. The new file is made only if nothing has its name now, and the list is read again after that, so the second run waits. In 2000 pairs nothing was lost, and nothing in 60 rounds with four runs each of the Windows program under Wine.

**The tenth check**, now with `judge.cpp`, found two faults there:

- If Shift+Tab got stuck and Tab did not, the report said that both had made a full round. A control that Tab left out was "unreachable" on half of the evidence that the rule asks for. It is "unsure" now.
- Two radio groups right in one Windows dialog have the same parent. If Tab entered one of them, the other counted as reached. The arrow keys of the dialog tell them apart now, where they are known.

The run on Windows found a third one, in the code from an hour before: Windows makes the file behind a link to nothing, although it was told to make a new one only.

**The eleventh** found a sentence in the README that was no longer true: "judged again with the rules of today". **The twelfth**, with 30000 made-up dialogs whose radio groups were known beforehand, found that two groups without any stop shared one line, so the second one was not named.

**The thirteenth**, on the final code, found nothing: 150000 plausible windows in which it was known what Tab reaches, 60000 dialogs with radio groups, 40000 random windows with seven rules that every report has to keep, 120000 damaged files, 480 runs with a failing call for a file, 500 pairs of runs with one list, both files in `win` read once more, cppcheck, and all tests with the address checks. In the plausible windows no reachable control was called unreachable, no trap was wrong, and nothing out of reach went without a line. The old code said nothing about 1785 stuck controls in 198316 such windows.

**The fourteenth**, on the same code, found nothing either. 6000 random windows ran through both files in `win` and the verdicts together: controls that never let go, that come up late, that change their name or their id. No key went to another window, every handle was given back, the program was always closed, the saved walk said the same as the live one, and no reachable control was called unreachable. The README, the rules and `--help` were read against today's changes, and 246 names of code, tests, links and headings in the documents were looked up.

What was not tried: the new rules on a real program.

`3197061` passed all ten tests on Linux, `options` among them, and all 35 on Windows, with the trial of the Action and the package on a second machine. Of the two runs on Windows before it one was red, for the link above and for a mistake in the new test.

**0.4.4** was merged and released the same day, with the advice to update for everybody on Windows. The Action was then tried from [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example), a public repository made for it, by its name and version. All four steps gave what was expected at the first try.

## Does it do any harm? 0.4.5, 31 December, noon

The owner asked for one last test: a run must not break anybody's project or computer. All of it ran on Linux here and on the machines of GitHub, with planted windows.

**On Windows**, in `tests/harmless.ps1`, with `tests/witness.cpp` watching from outside:

- Files before and after a walk with four outputs. In the project exactly the four named files were new. None of the 4239 files in the home folder and none of the 45 in the temporary folder changed. Files up to 1 MB were compared by content, larger ones by length and time. The rest of the disk was not compared.
- 1579357 entries of the registry: the current user, `SOFTWARE`, and `Control` of the system. Four differed after the walk, and the same four had changed before it, without rsNoMouse.
- All 18 keys went down while the walked program had the front, only Tab, Shift and Ctrl among them, and all came up again. When another window took the front, twice, no key arrived there.
- 35 libraries, all from the folder of Windows. One program was started, the walked one. No connection.
- Ctrl+C and Ctrl+Break while Tab was down: no key stayed down, no program was left. After `TerminateProcess` Tab was still down for Windows. Nobody can prevent that from inside, so it is in the README. The program was closed there as well.
- A file that is read-only and a folder in the place of an output end with exit code 3 and stay as they are. A file that is there is replaced, and a link is followed, also out of the folder. The README says so now.

**The fault behind the fifth point.** 0.4.4 had nothing that let the keys go when it was ended early. `screen::letGo()` does it now, for Ctrl+C, a closed console and a program that hangs. The console gets its code page back there too.

**The Action** builds in a folder of its own from the start. The build step ran in a project with 667 programs and 3432 libraries that borrow the names of Windows and of the compiler, and none of them was used. That was also so without the new line, so the change is a precaution here. That such a library leaves its note when it is loaded was only shown under Wine. Arguments and names with quotes, `$(...)`, backticks and `::error::` reached the program as text, and nothing in them ran.

**On Linux:** 6000 damaged walks and lists with the address checks, eleven walks with names that try to be commands of GitHub, PowerShell or a terminal, and seven files that are empty, 70 MB large or nested three million deep. No crash, the longest took 0.1 seconds, the most memory was 257 MB. `strace` saw no other program, no connection and no file but the two named ones.

This was a check of the changed code and of the questions above. The full check of everything was not repeated a fifteenth time.

The same code was out as 3.0.0 and 3.0.1 for a few hours. The owner decided against that: a new main number stands for a large new feature from now on. So it is 0.4.5, and the two other releases are withdrawn.

## All windows in one run. 1.0.0, 31 December, afternoon

The owner set new rules: 1.0.0, 2.0.0 and 3.0.0 come in this order, and each brings one large feature that somebody notices.

**Why this feature.** Faults sit in dialogs at least as often as in the main window: of 31 dialogs taken from the source code of other programs, `unreachable` came up 70 times, 55 of them right, while 43 main windows that were not picked for it gave none. But one run walked one window. Whoever wanted the settings as well wrote a command for each, put exit codes and files together by hand, and saw nowhere which windows nobody had looked at.

**Decisions on the way:**

- The program starts anew for each window. That takes longer, but closing a window would need Esc or Enter, and rsNoMouse sends neither.
- The plan is written by hand. The menu is only read to name what is missing in it. To try out the entries would be dangerous, because one of them may delete or send something.
- Keys that changed nothing give `not checked`. Otherwise the main window would be checked twice, and the report would look as if the settings were fine.
- After a program that cannot be left even by ending it, no further window is walked. The walk that still waits could come back and press keys in the wrong window.

**The check of the finished code** read all of it as if for the first time and found eleven faults. A test that failed before the correction was written for nine of them, 4 and 11 have none:

1. A menu entry that begins with `::error::` or another command of GitHub reached the log of the Action as a command, through the list of what is not in the plan.
2. The next start of the program did not wait until the last one had ended. A program that looks for a first copy of itself could have found the old one.
3. An argument that a batch file does not get was refused only when its window came up. The walks before it were lost.
4. So was every walk before it if something went wrong with a later window, for example a program that was replaced in the meantime.
5. An entry in the list of accepted findings was called not needed although the window that may need it had not been checked to the end.
6. Two keys that both did nothing gave two clean windows if the main window was not in the file.
7. Keys that opened a menu and picked nothing were said to have changed nothing.
8. `shift+ctrl+f` in the plan and `Ctrl+Shift+F` in the menu counted as different keys.
9. A text in the plan with a zero byte in it was cut there by Windows, so another button or argument than the written one could have been used. It is refused now.
10. A window that was left out after a hang named the program with its folder, the others without.
11. The list of missing menu entries took a time that grows with the square of its length. Now 30 made-up walks with 3000 entries each take 1.2 seconds.

After that, 40000 random plans whose results were known beforehand gave no wrong exit code, 3000 damaged plans no crash with the address checks, and cppcheck said nothing about `src` and `win/session.cpp`. The code was built with GCC and Clang on Linux, with MinGW for Windows, and with Visual Studio by GitHub.

Run 52 on Windows passed all 37 tests with this code, `tests/harmless.ps1` and `tests/calling.ps1`, the Action with several windows, and the package with several windows on a second machine.

**The harm test** found four new files, the named ones, and no change in the home and the temporary folder. In four windows 57 keys went down, all of them in the walked program, and none stayed down. Of 1579544 entries in the registry 20 differed after a run, and 17 of these had not changed in the minutes before without rsNoMouse. They belong to Windows Defender, its entries in the task list and Storage Sense. In run 51 it was 40, some of them of Windows Update. The test cannot say who wrote them, it only looks for the names of rsNoMouse and the planted program. But `rsnomouse.exe` takes no function from Windows that reads or writes the registry.

**What was not tried:** `--windows` with a real program, with a program that allows only one copy of itself, and a program on Windows that cannot be left even by ending it.

**1.0.0** was merged and released the same afternoon. The package is the one that run 52 had built. The Action was then tried from [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example) by its name and version, with a new step for two windows. All five steps gave what was expected at the first try.

## A focus that nobody sees. 2.0.0, 31 December, afternoon

**Why this feature.** Tab reaching a button is half of what somebody without a mouse needs. The other half is to see where he is, and until now rsNoMouse called a window fine in which nobody can.

**First the pictures.** Before any rule was written, a trial on `windows-latest` counted in three runs how many pixels change when the focus comes and when it goes:

| Window | Controls that show the focus | Made without a sign |
|---|---|---|
| Win32 without styles, 12 controls that show it | 37 to 4494 pixels | 0, all four |
| Win32 with styles, 15 | 31 to 4494 | 0, all four |
| Windows Forms, 9 | 59 to 659 | none in it |
| a web page in two browsers | 140 and more | 0 on the way there for one of four, never on both ways |

The three runs agreed. An empty list of Windows gave 0 as well, so lists are left out. WPF did not start in this trial because of a mistake in its script. In the second one it gave 69 to 844 pixels for seven controls and 0 for two: a button with a template of its own, and an ordinary button whose `FocusVisualStyle` was set to nothing. The second one was not expected, and the picture shows that it is right.

On web pages the browser shows the address of a link in a corner. That is a change for the link and for whatever comes next to it, so nothing is found there. The README says so.

**Decisions on the way:**

- One changed pixel anywhere is a sign. That misses weak ones, but a wrong alarm would cost more.
- The place of the other control is left out with six pixels around it, because its frame comes or goes at the same moment. What is that far from one control and close to the other counts for both.
- If nothing in a window ever changes, the pictures may be at fault. That is one doubt and no fault.
- On the way back only the controls are looked at again that showed nothing on the way there. The looks end after 30 seconds in each direction, or a window with a hundred such buttons would take five minutes.
- It is a fault by default. A build that passed can fail with 2.0.0, and that is what a new main number is for.

**The check of the finished code.** 37 changes were made to it, one at a time. The tests did not notice ten. Four were real gaps: the first key, a control inside another one, a second look at controls that had shown the focus, and another window with controls under the same numbers. They have tests now. The others change nothing that a report says, except that a Ctrl+Tab would count as Tab. A made-up walk with a picture of 16 million empty cells and 300 buttons as large as the window takes seven seconds. Before the correction every button read all cells, wherever it was. 3000 damaged walks with random numbers in the new fields gave no crash with the address checks.

**Run 53 on Windows** passed all 40 tests, the harm test, Windows Forms and WPF, the Action and the package on a second machine. In the harm test the four named files were new, nothing in the home and the temporary folder changed, and five of 1579853 entries in the registry did, all five without rsNoMouse as well.

**What was not tried:** a real program, Qt, GTK, Delphi, WinUI, high contrast, and windows that are drawn by the graphics card.

**2.0.0** was merged and released the same afternoon, with the package that run 53 had built. The Action was then tried from [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example) by its name and version, with a new step for a button that does not show the focus. All six steps gave what was expected at the first try.

## A warning first. 2.0.1, 31 December, evening

2.0.0 let `no focus sign` fail a build. The question that was left open: how often is it wrong? What is at hand are the windows of the tests. Six controls there were made without a sign, and all six were named. More than 40 of Win32, Windows Forms and WPF show the focus, and none of them was named. But those windows are the ones the rule was made with, and none of them is a real program. The saved walks of real programs are older than the numbers `came` and `went`, so they say nothing either.

So the rate is not known, and a fault that nobody has measured should not stop the build of somebody else. It is a warning now. Whoever has looked at the reports and found them right can say `--strict`. Leaving the option out was the other way, but then a build that relied on 2.0.0 could not get its check back.

## The order of Tab. Draft of 3.0.0, 31 December, evening

**First the trial.** The question was whether a jump can be told from the many orders that people use on purpose. Windows itself has thousands of dialogs, and a file for a dialog names every control with its kind, its place and its number in the order. Nothing has to be started to read that. A trial on `windows-latest` took all of them out of the system folder, without their texts: 3117 with four stops or more.

The first rule gave 44 of them. Looked at one by one, about 12 were no jump, and five only looked like one because the first stop was taken for the last. Two kinds of mistake:

- Two groups side by side. Under the last stop of the first row begins the left group, and Tab goes to the right one first. Now a whole line has to fit in between, unless all three stand in one column.
- Two lists with small buttons between them. Both lists first and then the buttons is common.

The walk also has to begin at the focus of the window and not at the first stop after it. With that, 39 dialogs were left, 14 of them new. 12 of the 14 are right, in one several pages lie on top of each other, and one was wrong: a box that stands half in a group and half outside. It counts as outside now, and 38 are left: 34 right, one a matter of taste, three with pages on top of each other. One pair of eyes has looked at them, and the rule was changed after the first 44.

**How much it misses.** In the dialogs without a finding one stop after the other was moved to the end, 18734 times. 7039 were found, and nothing but the moved one was named except 12 times. The others stand at the end of a line, in a corner, or alone.

**Real windows.** Nine dialogs of Windows and its toolkits were walked: open, save, font, color, page, print, folder, print preview and a property grid. None has a finding, and neither have the planted windows `good`, `faults`, `commands`, `signs`, `styled` and the new `orderly`. `late` is `orderly` with three controls that were made last, and exactly those three are named.

**The tests** were checked by changing `src/order.cpp` in 113 places, one at a time. 21 changes were not noticed. Six of them were gaps and have tests now, the others change nothing.

**The first full check** read all of `src` and `win`, `action.yml`, the scripts and the README. It found:

- Behind a report that says "came round" twice the list said "there was no full round". That happened if Shift+Tab goes another way than Tab, and for a window that is not the one the plan means. The list says now which of the three it is.
- Without a size for the window the message was "no full round of Tab, so no picture" although the list of the stops stood right there.
- A comment promised a dot at the end of each line, and there is none.

**The tests for the picture and the texts** were checked by changing `drawPath`, `line`, `jumps`, `orderList` and the new lines of `main.cpp` in 100 places, one at a time. 42 changes were not noticed, most of them in the picture: the number itself could be missing. There is a test now that looks at single pixels, and others for the rest. Five changes are left. They move a line by one pixel at the edge of the picture or under a number, or take away a guard that nothing here can show. Two gaps in `main.cpp` have tests as well: which option a message names when two outputs lead to one file, and, on Windows, that `--path` alone draws into the photo of the window and not into a sketch.

**Damaged and hostile walks with `--path`**: 2700 made-up walks, three of four of them damaged, went through a build that watches memory and arithmetic. Nothing fell over, every picture could be read, and no file came up that was not named. By hand: empty, cut off, zero bytes, places a million pixels away, a window of one pixel, 100 stops in one place, 5000 groups, 140 groups inside each other, names with commands for a terminal and for GitHub, and 298 stops in a window of 60 million pixels, which takes about two seconds.

**The second full check** found a fault in `src/keys.cpp`, and the one after it another. Neither is in the new code. They came out as 2.0.2, see below.

**The next full check** was the first one that also read the tests. It found:

- `tests/measure.py` counted a window that could not be checked to the end among those with a wrong fault. Since `no focus sign` is a warning, such a window can have one and still end with 2. With one window of that kind the script printed "1 of 0". No measurement has been made with it since. The test failed first.
- Nothing tried `--path` with the name of the walked program, of a file that it gets, or of the saved walk. All three are refused, and there are tests for that now.
- `tests/whole_test.cpp` promised a pair of windows for every verdict and had none for `out of order`.

The check after that read `tests/judge_test.cpp`, `tests/rest_test.cpp`, `tests/screen_test.cpp` and the large stand-ins for the first time and found nothing in them. The README was wrong in one place: the tests need CMake 3.21 on Windows as well, because `plan.cmake`, `windows.cmake` and `search.cmake` use `file(COPY_FILE)` too. With CMake 3.20.5 on Linux everything was built, and `options` and `plan` were the two tests of eleven that failed.

The second half of that check read the other tests, the scripts for Windows, the example for the Action, the changelog and the documents:

- The trial of the Action asked for at least one path in the output `path`, although three of its four windows have a way of Tab. With PowerShell on Linux and a stand-in for the program, an Action that names only the first picture passed that check. It asks for exactly three now, and the same Action fails. The Action itself was right.
- `docs/rules.md` said of all rules that they had been taken out of the code to find their tests. That was done for rules 1 to 56 only. Rules 57 to 60 were bent in 14 places now, and the tests named there failed each time.

**The check after that**, on 1 January, read every file but the pictures and `LICENSE` once more. Two comments were out of date. The one at the top of `tests/planted.cpp` named two of the four buttons that show no focus. The one at the top of `tests/judge_test.cpp` said that most cases come from the first trial on real programs, but the second half of the file came later. No code changed.

**The next one**, on the same day, found three more of that kind before it was through: the example for the Action did not name its argument `plain` at the top, `tests/measure.cmake` spoke of three walks and counts five, and `tests/order_test.cpp` had a line for a stop with another parent that changed no parent. The last block of that test does test it. The line is gone. No code of rsNoMouse changed.

**Real programs**, on 1 January. The owner no longer waits for the saved walks and asked for a trial with a few open-source programs under Wine. Wine has no UI Automation, so the part of `win/screen.cpp` that reads the controls was replaced in a copy, which is not in this repository, by one that goes through the Win32 windows. The planted window `late` gave the same three findings there as on Windows, and `orderly` none. Then 23 walks of four projects were started. Twelve windows had a round with four stops or more. The others were main windows with one stop, menus without the letter of an entry, a window that draws itself, and two that gave no report. Each of the two findings was looked at in the picture:

- A tick in a frame, and Tab leaves the frame after it for two controls and comes back. Right.
- A button that was said to stand in a group. That group belongs to another page of the dialog and is hidden here. Wrong. The test failed first, and hidden groups do not count any more.

The owner also dropped the rule of two clean full checks in a row before this release.

## Brackets around a key. 2.0.2, 31 December, night

The full checks of the draft for 3.0.0 found two faults, and neither is in the new code. Both are in `shortcutIn` in `src/keys.cpp`, which looks for a key in a name or a tooltip.

- It stopped at the first bracket whose other half was missing. In "Interval [0, 1) (Alt+I)" it did not see the key.
- It looked at pairs inside a pair only if they were of the same kind. In "Bold (the marked text [Ctrl+B])" it did not see the key either.

A button with such a name could be called unreachable. For both a test failed first. Round and square brackets are followed on their own now. The first way of doing that lost a key in 5 of 5 million random texts, all with a bracket as the key itself, so the pair before the innermost one is looked at too. With that, no key of 2.0.1 was lost in the 5 million, 8675 texts have one now, and in 332 another one of several is named.

The faults are in 2.0.1 as well, so the correction comes out by itself and does not wait for 3.0.0. No saved walk was at hand, so nobody knows how often a real program has such a name.

## 1 January 2027, the corrections for 3.1.0

- `unreachable` was wrong 45 times out of 56 in the first runs. Rules 10, 18, 20, 21, 26, 36 to 38 and 43 came out of these and similar cases. What is left is a key that the program handles by itself: 8 of 63 in the dialogs, media keys and the Up key. Nothing that Windows tells a program from outside shows such a key, so the result counts only with `--strict` now. The verdicts themselves are the same.
- The slow walk was made once more, 5990 controls with names of 4000 bytes, 24 MB. It takes half a second now, and two seconds if half of them are menu entries.
- 4000 made-up windows were judged by 3.0.0 and by the new code, both with `--strict`. 663 of them were refused by both. The reports of the other 3337 are the same byte for byte.
