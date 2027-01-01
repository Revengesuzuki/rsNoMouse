# Where each rule lives

The rules of [design.md](design.md), the place in the code that follows them, and a test that fails without it. As of 1 January 2027.

Rules 1 to 56 were taken out of a copy of the code or bent, in 136 places, and rules 57 to 60 in 14. A test stands at these rules only if it failed then or covers another part of the rule. Others may fail as well. How it was done is in the [history](history.md).

`judge`, `walk`, `keys`, `picture`, `order`, `accept` and `report` are files in `src`, `screen` and `session` are in `win`. The names of the tests are those that the test programs `tests`, `session`, `screen` and `whole` print.

## Rules against wrong alarms

| Rule | Code | Tests |
|---|---|---|
| 1 | `session`: `readTree` | `session`: "a control that comes up late" |
| 2 | `walk`: `focusOf`, `follow`; `judge`: `one` | `tests`: "UI Automation is silent but Win32 knows the focus", "the two focus sources disagree" |
| 3 | `judge`: `wanted` | `tests`: "parts of a control are not controls" |
| 4 | `judge`: `wanted` | `tests`: "controls outside the window are skipped" |
| 5 | `judge`: `windowButton` | `tests`: "window buttons drawn by the program" |
| 6 | `judge`: `stuck` | `tests`: "a window with one stop is not a trap", "a control that keeps Tab after everything else had the focus", "only Shift+Tab leads out, and to everything else" |
| 7 | `judge`: `run` | `tests`: "a control that swallows Tab is a trap" |
| 8 | `judge`: `judgeMissed`, `one` | `tests`: "nested clickable pieces" |
| 9 | `session`: `go`; `judge`: `run` | `session`: "a control that comes up late"; `tests`: "focus on something that is not in the list" |
| 10 | `keys`: `shortcutIn`; `judge`: `one` | `tests`: "a declared access key or shortcut is another way" |
| 11 | `screen`: `addChildWindows` | `screen`: "child windows that UI Automation leaves out" |
| 12 | `judge`: `stuck` | `tests`: "an area that may draw its own controls is no trap" |
| 13 | `walk`: `follow` | `tests`: "a drawn area is walked until the focus comes out" |
| 14 | `judge`: `unexplained`, `run` | `tests`: "what nobody accounts for is not called clean", "55 percent is the limit", "how much of a window is known" |
| 15 | `judge`: `run` | `tests`: "a round without one control is not clean" |
| 16 | `screen`: `press` | `screen`: "keys go down in order and come up the other way round" |
| 17 | `screen`: `focused`, `madeAnew` | `screen`: "elements with a new id every time", "a control that was made anew somewhere else" |
| 18 | `judge`: `one`, `names`, `stuck` | `tests`: "parts of Windows' own file dialog", "boxes that Tab leaves out" |
| 19 | `screen`: `addDialogKeys`; `judge`: `followArrows`, `one` | `screen`: "the arrow keys of a dialog"; `tests`: "in a dialog the arrow keys reach what Tab leaves out" |
| 20 | `screen`: `addDialogKeys`; `judge`: `one` | `screen`: "Enter and Esc in a dialog", "a dialog in front of the window has other programs next to it" |
| 21 | `judge`: `one`, `opensFrom` | `tests`: "a label with a key leads to the button behind it" |
| 22 | `judge`: `names` | `tests`: "the inner part of a box with a name", "controls that show up late" |
| 23 | `judge`: `one` | `tests`: "boxes that Tab leaves out" |
| 24 | `session`: `go` | `session`: "a greeting that makes room for the window", "the keys that open a window, and the button to press first" |
| 25 | `session`: `go`; `judge`: `run` | `session`: "the keys that open a window, and the button to press first"; `tests`: "opening keys that end in a menu" |
| 26 | `judge`: `command`, `menuFor`, `one` | `tests`: "the menu has the same command" |
| 27 | `judge`: `dialog`, `run` | `tests`: "a dialog inside a web page", "a window that is a web page itself is no dialog in one" |
| 28 | `judge`: `unexplained` | `tests`: "a dividing line is nothing to look for" |
| 29 | `judge`: `wanted` | `tests`: "a toolbar with nothing but words on it" |
| 30 | `screen`: `describe`; `judge`: `one` | `screen`: "lists, toolbars and pictures"; `tests`: "a clickable picture is not claimed to be a control" |
| 31 | `session`: `readTree` | `session`: "a page that is still loading" |
| 32 | `session`: `go`, `recall` | `session`: "another window is measured after it was read", "another program in front gets no key", "a window that is made small" |
| 33 | `session`: `go`, `asleep` | `session`: "a window that sleeps until it was left once" |
| 34 | `picture`: `busyCells` | `tests`: "the picture" |
| 35 | `judge`: `describe` | `tests`: "which ids and classes stand in for a name" |
| 36 | `screen`: `describe`; `judge`: `one`, `names` | `screen`: "everything UI Automation says about a control arrives"; `tests`: "a declared access key or shortcut is another way", "names" |
| 37 | `judge`: `drawnMenu`, `one` | `tests`: "a menu that the program draws" |
| 38 | `judge`: `numberPads` | `tests`: "number pads" |
| 39 | `walk`: `follow` | `tests`: "controls that show up late" |
| 40 | `screen`: `withoutKey` | `screen`: "elements with a new id every time" |
| 41 | `judge`: `random`, `describe` | `tests`: "ids that change with every run" |
| 42 | `judge`: `stuck` | `tests`: "a cell and a list that keep Tab", "a table that Tab does not get out of" |
| 43 | `judge`: `menuButton`, `one` | `tests`: "a button with a menu in it" |
| 44 | `screen`: `focus` | `screen`: "a window that names itself although a control has the focus" |
| 45 | `walk`: `follow`; `judge`: `one` | `tests`: "stops that are only known as the window", "the walk, key by key" |
| 46 | `judge`: `drawnStops`, `run` | `tests`: "a list that draws itself" |
| 47 | `session`: `recall` | `session`: "a dialog that locks the window" |
| 48 | `screen`: `shoot`; `picture`: `cover` | `screen`: "every taskbar is painted over" |
| 49 | `screen`: `walk` | `screen`: "lists, toolbars and pictures" |
| 50 | `judge`: `describe`, `pascal` | `tests`: "ids of Delphi and Lazarus" |
| 51 | `judge`: `together`, `docks` | `tests`: "many controls with one doubt", "nameless control outside the window", "buttons of docked panels" |
| 52 | `judge`: `run` | `tests`: "when Tab stops at no control, none of them is to blame", "controls that show up late" |
| 53 | `judge`: `ownedWindows` | `tests`: "a dialog next to the window" |
| 54 | `judge`: `wanted` | `tests`: "nothing to stop at" |
| 55 | `judge`: `names`, `textInside` | `tests`: "where the text of a nameless control comes from", "many controls with one doubt" |
| 56 | `screen`: `walk`, `read`; `walk`: `follow`; `session`: `go`, `recordProgram` | `screen`: "a window with too much in it"; `tests`: "walks that end in some other way"; `session`: "a walk that takes too long", "a program that hangs" |
| 57 | `picture.h`: `signs`; `session`: `go`, `compare` | `tests`: "which pixels speak for a control"; `session`: "a control that does not show the focus" |
| 58 | `session`: `compare`, `spot`; `screen`: `focusedRect`, `inSight` | `session`: "a focus that shows only after a moment", "a control that does not show the focus", "another window comes up during a look"; `screen`: "where the focus is now", "a control that can be seen" |
| 59 | `judge`: `signs`, `painted` | `tests`: "half of the evidence for a missing focus sign", "no picture shows any focus"; `session`: "no control shows the focus" |
| 60 | `session`: `compare` | `session`: "very many controls that do not show the focus" |

## Verdicts and safety

"Unsure" and "other key" have no line of their own, the rules above are what leads to them.

| What | Code | Tests |
|---|---|---|
| unreachable | `judge`: `cannotFocus`, `one`; `walk`: `follow` | `tests`: "a control that says it can take focus is only unsure", "a window where Tab reaches everything", "Shift+Tab does not come round", "a control that Tab leaves out counts only with strict" |
| trap | `walk`: `follow`; `judge`: `stuck` | `tests`: "Ctrl+Tab gets out of an editor", "an editor that types a tab is not called a trap" |
| no name | `judge`: `names` | `tests`: "names", "a nameless link around a text" |
| no focus sign | `judge`: `signs` | `tests`: "a control that does not show the focus", "a missing focus sign can be accepted"; `whole`: "a button that does not show the focus"; on Windows `planted-signs`, `planted-styled`, `planted-blind` and `tests/signs.ps1` |
| out of order | `order`: `tabRound`, `findJumps`; `judge`: `jumps`; `picture`: `drawPath`; `report`: `orderList` | `tests`: "a box that was added at the end of the order", "orders that people use", "right under one of the two", "two lists and the buttons between them", "a group that Tab leaves and comes back to", "where the order says nothing", "one round of Tab", "the picture of the way of Tab, and the list", "why there is no list of the stops"; `whole`: "a button that Tab passes by"; on Windows `planted-orderly` and `planted-late` |
| arrow keys | `judge`: `judgeMissed` | `tests`: "a toolbar is one line", "radio buttons", "two radio groups right in one dialog" |
| accepted | `accept`: `accept` | `tests`: "accepted findings" |
| not checked | `judge`: `run`; `session`: `go` | `tests`: "an interrupted walk never blames a control", "Tab does nothing", "walks that end in some other way"; `whole`: "a program with higher rights"; `session`: "a list of controls that cannot be read" |
| exit codes | `judge`: `exitCode`, `counts`; `report`: `textReport`; `session`: `recordProgram` | `tests`: "an interrupted walk never blames a control", "a control that swallows Tab is a trap", "a report to the letter"; `session`: "programs that do not start, and windows that do not come" |
| keys that are never sent | `keys`: `openingKeys` | `tests`: "keys that may open a window" |
| the program that starts | `screen`: `findProgram`; `session`: `batchLine`, `prepareConsole` | `screen`: "which file a name stands for"; `session`: "only the file that was found is started"; `tests/search.cmake` on Windows |
| the list of accepted findings | `main`: `replaceList` | `tests/files.cmake` |
| several windows | `plan`: `readPlan`, `checkPlace`, `notInPlan`; `accept`: `acceptAll`; `session`: `recordProgram`; `screen`: `stop` | `tests`: "a plan is read, and a wrong one says where", "keys that did nothing do not count as a second window", "two keys that lead to the same place count once", "menu entries with three dots that no window of the plan opens", "one list for several windows"; `session`: "the program is gone before the next one starts", "a program that cannot be left lets no other window be walked"; `tests/plan.cmake`, and `tests/windows.cmake` on Windows |
| the window in front | `session`: `go` | `session`: "another program in front gets no key", "the keys that open a window, and the button to press first" |

The exit code 3 of `main.cpp`, for wrong options and for files that cannot be read or written, is held by `tests/options.cmake` and `tests/files.cmake`. That an output is not the program itself is held by `tests/search.cmake` as well, on Windows.

The limits for files are `maxJson` in `json.h`, `maxValues` in `json.cpp`, `maxElements`, `maxDepth` and `maxLabel` in `recording.cpp`, and the one for a reason in `readAccepted`. In `tests` they are held by "a file with more values than any walk or list is refused before it fills the memory", "the size of a file has a limit, and the largest walk fits", "a recording larger than any walk is refused", "a long name or id is cut, because the report repeats it for every finding" and "what is wrong with a list of accepted findings", and `tests/files.cmake` tries them with the program itself.
