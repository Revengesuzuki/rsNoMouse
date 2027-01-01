# How it decides

rsNoMouse opens a window of a Windows program, walks it with Tab and Shift+Tab, and lists the controls that never got focus. This page has the rules as they are now. Where they come from is in [history.md](history.md), what comes next in [PLAN.md](../PLAN.md). Which code follows a rule and which test holds it is in [rules.md](rules.md).

## Verdicts

| Verdict | Meaning | Exit code |
|---|---|---|
| unreachable | Tab and Shift+Tab finished a full round and never got there, and the control says it is no Tab stop or cannot take focus. If Shift+Tab gets stuck on its way round, the control is "unsure" | 0, listed with room, and 1 with `--strict`. A key that the program handles by itself cannot be seen from outside |
| trap | Tab, Shift+Tab and Ctrl+Tab all leave focus in place while other controls wait, Tab typed nothing, and the place is a known kind of control | 1 |
| no name | got focus, but has an empty name and no help text or text inside | 1 |
| no focus sign | a button, check box, radio button, link, slider or combo box had the focus, and nothing in the window changed when it came and when it went, with Tab and with Shift+Tab | 0 and a warning, 1 with `--strict`. Its rate of wrong alarms is not known |
| unsure | only one piece of evidence, or a likely other way | 0, listed. 2 if Tab stays in that control, because the walk ends there |
| out of order | got focus, but in the round of Tab two stops follow each other between which it stands, and it comes later. Or a group that Tab leaves and comes back to. Only if Shift+Tab goes the same way back, and not on web pages | 0, listed |
| other key | not reached by Tab, but an access key or shortcut is declared, a menu entry sends the same command, or Enter or Esc does it in a dialog; the key was not tried. Also an editor that keeps Tab and lets it go after the keys of `--leave`, and those were pressed | 0, listed |
| arrow keys | member of a toolbar, tab strip, list or dialog group; arrows were not tried. If Tab stops at one button of a radio group, the others count as reached and are not listed. Where the arrow keys of a dialog are known (rule 19), they tell its groups apart, otherwise everything with the same parent is one group. A group without a stop gets one line | 0, listed |
| accepted | a fault that the user put on a list with a reason | 0, listed |
| not checked | menu open, focus lost, empty tree, window closed or too large, program running as administrator, limit of time or keys | 2 |

A wrong option, a missing program or a file that cannot be read or written ends with 3, so `unchecked: warn` in the Action cannot hide it.

A run with any "not checked" window never prints that it passed. If a run has both, 1 wins and the unchecked part is still listed.

## Rules against wrong alarms

1. Read the tree twice. Chromium builds it only after someone asks.
2. Take focus from two places, UI Automation and Win32. If only Win32 knows, use it. If they contradict each other, the verdict is "unsure".
3. Fold parts into their control: slider pages, spinner arrows, combo box arrows, the arrow half of a split button.
4. Skip controls outside the window rectangle, for example closed dock panels.
5. Minimize, maximize and close buttons drawn by the program are "other key".
6. A window with one focusable control is not a trap. If every other Tab stop had the focus before the control that keeps Tab, because the walk began there or Shift+Tab leads there, that control is "unsure": no control is known to wait behind it.
7. After a trap, the rest of the window is "not checked", not "unreachable".
8. Nested clickable elements count once, and so do two controls with the same name that Tab leaves out and that are less than 16 pixels apart, an icon and its text for example.
9. A control that got focus but was missing from the list means the list is incomplete. Read again once; if it happens again, nothing is "unreachable" any more.
10. A shortcut written in the name or tooltip, such as "(Alt+Left)" or "Ctrl+B" at the end of a line, makes it "other key".
11. Visible child windows that UI Automation leaves out are added to the list. Only under a window, pane, group, tab or custom control, because child windows of anything else are its parts, and only for Win32 and WinForms. One that lies under another counts as off screen.
12. A stuck Tab on a plain pane, or on anything else that is no known kind of control, is "unsure". It may draw its own controls and move between them unseen.
13. If Tab leaves the focus in place, types nothing and changes the picture, the area seems to move the focus itself. It gets up to 30 Tabs to let the focus out.
14. The window is cut into squares of 40 pixels. If more than half (55%) of the squares with something drawn in them touch no known control, the window is "not checked". Containers such as panes do not count as known. With fewer than ten such squares nothing is said about it.
15. A round in which none of the controls got the focus is "not checked", and nothing in it is "unreachable".
16. A key is held for 60 ms.
17. If a toolkit gives an element a new id with every question, the same kind, name and place make it the same element. After the page has scrolled the same kind, name and size do, if only one control has them. Where ids stay, a control with a new id is a new one, unless the program threw an old one away and made it again. For that the old one has to be gone, and the new one, its neighbours and everything around it have to look the same, up to something that kept its id. In the same place the neighbours do not count. If two old ones fit, or if the old one was missing from the list itself, it is a new one.
18. The parts that Windows itself draws in its file dialog are "unsure" at most, whether Tab leaves them out, stops there without a name or does not get out of them. So is a "?" button that Tab leaves out.
19. The arrow keys of a dialog go round inside a group, Tab stop or not, until a control keeps them for itself or a label stands in the way. A control on that way is "arrow keys". WinForms, Delphi and Lazarus know no groups there and go through everything with the same parent.
20. In a Windows dialog, Enter presses the default button and Esc the one with the id of "Cancel". Both are "other key".
21. A label with an access key counts for any control behind it, not only for boxes. The "access key" Down that Qt gives every combo box does not count.
22. A nameless box inside a box that has a name is "unsure", and so is a nameless control that was missing from the list.
23. A box that only shows text is "unsure" at most if Tab leaves it out. If Tab stops there and it has no name, that is "no name", because a screen reader has nothing to say then.
24. If the first window is gone before its list was read, the tool looks for the window once more. With `--open` it does not.
25. If the opening keys end in a menu, the report says so and no key is sent.
26. A control that sends the same command as a menu entry is "other key", unless the two names have no word in common. The numbers of WinForms, Delphi and Lazarus are not used, they give out their own. The same name alone makes it "unsure".
27. If every stop lies inside one dialog of a web page, the dialog holds the focus on purpose. What is behind it is "not checked", in one line. The walked window itself is no such dialog.
28. In rule 14, a square with nothing but a vertical line in it does not count.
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
48. The taskbar is painted over before the picture is looked at, on every screen. The bottom of a tall window lies under it. For a window that stays on top of others this is left out.
49. Of a list, tree or table only the first 300 items are read.
50. Delphi and Lazarus make the window handle the id of a control, and it stays out of the names in the report.
51. Controls with the same doubt share a line: those with a help text and no name, nameless ones outside the window, and the buttons and tabs that Qt adds to docked panels.
52. If no control got the focus, or if the list was incomplete, the controls that Tab left out get no doubt of their own. "Other key" and "arrow keys" stay.
53. A window with a title bar right under the walked one is a dialog of its own. It is named, and its controls do not count.
54. WPF gives the focus to the entries of a list and not to the list, so an empty one is no control. The arrow of a narrow Qt toolbar is none either.
55. The text in a combo box is its value and no name. A box with nothing but a value stays "unsure", and if it has a help text, the report names that instead.
56. There are limits, and behind each of them the window is "not checked": 5000 elements, 1000 children of one element, 60 levels, 15 seconds for reading the list, 600 keys, 90 seconds for the walk, 20 seconds in which the program answers nothing.
57. The picture before a key and the one after it are compared pixel by pixel. For the control that got the focus everything counts that changed, apart from the place of the control before it and six pixels around that. For the one that lost it, the other way round. What lies up to four pixels from a control always counts for it. The first key is left out, because Windows shows its frames only from then on.
58. If nothing changed, three more looks follow within 1.2 seconds. A text cursor of Windows is a sign by itself. Nothing is measured in a window that moves, for a control that is covered or not fully in the window, and for two controls of which one lies in the other.
59. "No focus sign" needs a zero from coming and one from going, one with Tab and one with Shift+Tab, and no change at any time. If nothing is drawn in the place of the control, or if no control in the window ever showed a change, it is "unsure".
60. After 30 seconds of such looks in one direction the rest of the controls is not measured, and a note says so. The 90 seconds of rule 56 grow by the time of the looks.

## Safety

- The key sender takes a fixed list of keys. Enter and Space are not on it, and `--open` and `--leave` refuse them too.
- Before every key the tool checks which window is in front. If it is not the walked one, no key is sent, and rule 32 says how it goes on. The keys of `--open` go to whichever window of the program is in front, because they are there to bring up another one.
- Esc is never sent. It can close a dialog and drop input.
- F6 is never sent unasked. In the first field run it opened the "move" dialog of a file manager.
- Moving focus can still select a radio button. The README says to use test data.

## Build

C++20 and CMake, no third-party libraries.

- `core`: walk, verdicts, reports, pictures, files. No Windows headers, so it builds and is tested on Linux.
- `win`: `screen` starts a program, reads UI Automation and sends keys. It knows nothing about walks and verdicts, so that another tool can use the same layer. All it takes from `src` is the function that paints over a part of a picture. `session` leads the walk.
- `--record file` saves a run and `--replay file` judges it again. Most tests judge made-up walks on Linux, so they need no Windows machine.
- `--accept-new` makes the file for the new list, `list.json.new`, only if nothing has that name, and reads the list again after that. A second run waits up to a second for that file to go away. Then it takes it for somebody's own and picks another name.
- A saved walk or a list of accepted findings with more than 64 MB or a million values is refused, and `--record` and `--accept-new` write none above 64 MB. In a saved walk, names, ids, keys and menu entries longer than 4000 bytes are cut when it is read, because the report repeats them. Help texts stay whole, a key may stand at their end. A message about a damaged file repeats at most 300 bytes and no control characters.
- Both files in `win` are also built on Linux with stand-ins for Windows (`tests/fake`, `tests/session_test.cpp`, `tests/screen_test.cpp`). `tests/whole_test.cpp` takes both and the verdicts together, with a pair of windows for each verdict. That tests the order of things and what the code makes of an answer, and nothing about Windows.
- A Windows job, started by hand, walks the planted windows. A second one takes only the package from it and tries the commands of the README on a machine of its own.

## Not planned

Web pages, macOS, Linux, trying the arrow keys by default, pressing buttons that nobody named. Focus that is lost after a button is pressed cannot be found, because the tool never presses one.
