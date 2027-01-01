<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/banner-light.webp"><img width="100%" src="docs/images/art/banner-dark.webp" alt="rsNoMouse. A mousetrap with a Tab key as bait."></picture>

Unplug the mouse and open your own Windows program. Can you still press every button?

rsNoMouse does that round for you. It starts the program, presses Tab until it is back where it began, does the same with Shift+Tab, and lists the buttons and boxes that never got the focus. It also names the buttons that get it without showing it, so that nobody can see where they are, and those that Tab passes by and comes back to later. It runs on the command line and as a GitHub Action.

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/how-light.webp"><img width="100%" src="docs/images/art/how-dark.webp" alt="Three steps. Your program starts. Tab is pressed until it is back where it began. Buttons that never got the focus are listed."></picture>

> **State:** 3.1.0, the last planned work on rsNoMouse, corrections only. `unreachable` is listed and no longer fails a build by itself, `--strict` brings that back. See [How often is it wrong?](#how-often-is-it-wrong) The tests with planted windows passed on Windows on 1 January 2027. Some corrections in 0.4.4 need a moment that no planted window shows, and those ran only on Linux against made-up windows. The [changelog](CHANGELOG.md) lists what changed.

![A test window. Red frames with the numbers 1 to 3 mark a button and a check box that Tab leaves out and a button without a name.](docs/planted.png)

This is a window from the tests. Tab never gets to 1 and 2, and 3 has no name that a screen reader could say.

## Try it

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/use-light.webp"><img align="right" width="110" src="docs/images/art/use-dark.webp" alt=""></picture>

Download the zip from the [releases](https://github.com/Revengesuzuki/rsNoMouse/releases) and unpack it, or [build it](#build). Then open a terminal in that folder and put your program after `--`. PowerShell wants `.\rsnomouse` instead of `rsnomouse`:

```
rsnomouse --picture window.png -- build\MyApp.exe
```

The report looks like this one. The walk behind it is saved in this repository, so the line works on Linux too, once you have [built it](#build). The program is `build/rsnomouse` there, and the zip does not have the walk in it:

```
$ rsnomouse --replay tests/example.json
window "Export"
Tab: 5 stops, came round. Shift+Tab: 5 stops, came round.

unreachable  Button "Reset"
    at 540,262 size 80x26
    in Window "Export" > Group "Format"
    Tab made a full round (5 stops) and so did Shift+Tab (5 stops) without stopping here, and it has no Tab stop style (WS_TABSTOP)

no name      Button without a name
    at 556,170 size 30x24
    in Window "Export"
    it got focus, and its name is empty

other key    Button "Advanced" at 216,404: Tab does not stop here; it declares the access key Alt+A

The program may have a key of its own for what is unreachable here, and that cannot be seen from outside. So it does not count without --strict.

0 trap, 1 without a name, 1 unreachable not counted; 0 unsure. 6 of 8 controls got focus.
```

Five stops make six controls here because of the two radio buttons. Tab stops at one of them, the arrow keys lead to the other, and both count.

### Getting to the right window

These options lead to the window you mean:

| You want | Option |
|---|---|
| a window that a key opens | `--open "ctrl+f"`, or `--open "alt+t o"` for a menu entry |
| to get rid of a welcome dialog | `--dismiss "Skip"` presses the button with that name |
| to get out of an editor that types a tab | `--leave "ctrl+m"`, or whatever key your editor has for it |
| more time to start | `--wait 8000`, in milliseconds |

`rsnomouse --help` lists the rest.

### All windows of a program in one run

Most programs have more than one window, and the forgotten button is as often in the settings as in the main one. Write the windows into a file, for example `windows.json`:

```json
{"format": 1, "windows": [
  {"name": "main"},
  {"name": "find", "open": "ctrl+f", "title": "Find*"},
  {"name": "settings", "open": "alt+t o", "dismiss": ["Skip"], "wait": 5000}
]}
```

```
rsnomouse --windows windows.json --picture window.png -- build\MyApp.exe
```

The program starts anew for each window, so one window cannot spoil the next. You get a report for each, pictures named `window-main.png` and `window-find.png`, one JSON file for all, and this at the end:

```
3 windows
    main      no fault found
    find      not checked
    settings  no fault found, 1 unreachable not counted

In the menu, but not in this plan. Three dots mostly mean a window:
    File > Export... (Alt+F E)
```

- `open`, `dismiss`, `leave` and `wait` do what the options do. `arguments` is a list that comes behind the arguments of the command line, for example to open another file.
- `title` is what the title has to be, and `*` stands for any text. With another title the window is `not checked`. If the keys changed nothing and you would get the main window a second time, that is `not checked` too. For that the main window has to be in the file, as in the first line above.
- The list of menu entries needs a menu bar of Windows itself, like the other keys that rsNoMouse reads. No entry is tried out.
- The exit code is 1 if any window has a fault, and 2 if there is none but a window was not checked. One list of accepted findings serves all windows.
- `--record walk.json` saves one walk for each window, and `--windows windows.json --replay walk.json` judges them again.
- 30 windows at most. Each takes as long as a run of its own.

## What the words mean

| Result | Meaning | Exit code |
|---|---|---|
| `unreachable` | Tab and Shift+Tab went all the way round without stopping there, and the control itself says that it is no Tab stop or cannot take the focus | 0, or 1 with `--strict` |
| `trap` | the focus gets in, and Tab, Shift+Tab and Ctrl+Tab do not get it out | 1 |
| `no name` | it gets the focus, but a screen reader has nothing to say | 1 |
| `no focus sign` | it gets the focus with Tab and with Shift+Tab, and not one pixel of the window changes when it comes or goes | 0, or 1 with `--strict` |
| `not checked` | the walk could not be finished, the report says why | 2 |
| `unsure` | only half of the evidence is there | 0, or 2 if Tab stays in that control, because the walk ends there |
| `out of order` | Tab gets there, but it passed the control by on its way and comes back to it later | 0 |
| `other key` | Tab does not stop there, but an access key, a shortcut or a menu entry does the same. Also an editor that keeps Tab and lets it go after your `--leave` keys | 0 |
| `arrow keys` | the arrow keys of a toolbar, a list or a dialog lead there | 0 |
| `accepted` | a fault you have put on your list | 0 |

A wrong option, a program that does not exist, or a file that cannot be read or written ends with 3.

Some doubts come in groups, for example the buttons of a toolbar that Tab does not enter. They share a line and a number in the picture, and `--json` names every one of them. If more than five other doubts have the same reason, the report shows three and a count.

Two controls that Tab leaves out, with the same name and less than 16 pixels apart, count as one, because an icon and its text often are. If they are two buttons, the report shows one of them, and only `"count"` in the JSON says that there are two. A group of radio buttons that Tab leaves out is one finding as well, under the name of its first button.

### Why unreachable does not fail the build

A program can handle a key by itself, in its own code, and say so nowhere. From outside such a button looks the same as a forgotten one. Most wrong alarms so far were of this kind, and no rule finds them all.

So `unreachable` stands in the report and in the picture, and does not change the exit code. In GitHub Actions it is a notice. Look at what it names in your program. If that is right, `--strict` makes it a fault, and a button that somebody forgets later fails the build. What has a key of its own goes [on the list](#findings-you-can-live-with). `--strict` does the same for `no focus sign`.

### A focus that nobody sees

Somebody without a mouse has to see which button Enter would press. WCAG asks for that in [2.4.7 Focus Visible](https://www.w3.org/WAI/WCAG22/Understanding/focus-visible.html). Windows draws a frame by itself, but it is lost when a program draws its buttons on its own, or when a WPF style sets `FocusVisualStyle` to nothing.

rsNoMouse takes a picture of the window before and after each key and compares them. A button counts as `no focus sign` only if nothing changed anywhere in the window, apart from the control that had the focus before or gets it next. Before it believes that, it looks again for 1.2 seconds, because some frames fade in. This goes for buttons, check boxes, radio buttons, links, sliders and combo boxes.

One pixel is enough for rsNoMouse to say nothing. A sign that is there but too weak to see is not found, and neither is a missing one if something else in the window changes at the same moment. If no control in the window shows the focus, the pictures may be at fault, and all of them share one `unsure`.

`no focus sign` is a warning, because nobody knows yet [how often it is wrong](#how-often-is-it-wrong). Look at what it names in your program. If that is right, `--strict` makes it a fault with exit code 1 from then on.

### The order of Tab

In most windows Tab follows the order in which the controls were made, and not the one in which they stand there. So a box that somebody adds between two others a year later comes last: Tab jumps over it, goes through the buttons, and only then back up. WCAG asks for an order that makes sense in [2.4.3 Focus Order](https://www.w3.org/WAI/WCAG22/Understanding/focus-order.html).

`--path way.png` draws the way of Tab into a picture of the window, with a number at each stop, and lists the stops:

![A form with a line from box to box and a number at each stop. Three orange numbers at the end belong to a box, a check box and a button that Tab passed by.](docs/path.png)

A control is `out of order` if Tab goes from one stop to the next, this one stands between the two in the same row or column, and Tab gets to it only later. The same goes for a group that Tab leaves and comes back to. Row by row, column by column and blocks are all fine, and so are buttons at the edge that go from right to left. The report says from where to where the jump goes, so you see which control to move in the code.

It never fails a build, because only a person can say whether an order makes sense. Not every odd order is found, see [below](#where-it-does-not-work).

### Keys that are not pressed

The other keys are not pressed. rsNoMouse reads what the controls, the dialog and the menu bar declare, without opening a menu.

Exit code 0 means that no new fault was found. It does not mean that the window is accessible.

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/divider-light.webp"><img width="100%" src="docs/images/art/divider-dark.webp" alt=""></picture>

## In GitHub Actions

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/action-light.webp"><img align="right" width="110" src="docs/images/art/action-dark.webp" alt=""></picture>

```yaml
jobs:
  keyboard:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v5
      - run: cmake -S . -B build && cmake --build build --config Release
      - uses: Revengesuzuki/rsNoMouse@v3.1.0
        with:
          program: build\Release\MyApp.exe
          strict: true    # once you have looked at the first report
```

The Action builds rsNoMouse from its source first, so the runner needs CMake and a C++ compiler. `windows-latest` has both.

The step fails when a fault is found or the window could not be checked. `unchecked: warn` lets the second case pass. A wrong input always fails. `strict: true` does what `--strict` does, and the step needs it to fail for a button that Tab never reaches. Each fault becomes an error annotation, a button without a focus sign or an unfinished walk a warning, and a doubt or an `unreachable` that does not count a notice. GitHub shows ten of each kind per step, the report on the summary page has all faults.

The inputs `windows`, `open`, `dismiss`, `leave`, `wait`, `accept` and `arguments` do what the options do; `dismiss` and `arguments` take one entry per line. The outputs are `result` (the exit code), `report` (the path of a JSON file), `picture` (the path of the PNG with the findings) and `path` (the one with the way of Tab). With `windows` the last two have one path per line. A path is empty if there is no such file.

[rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example) is a small repository that uses the Action, with a window that passes and one with a forgotten button. No other project is known to use it yet.

## Findings you can live with

Maybe the program has a key of its own for that button, or the fix has to wait. This writes every fault of a run into a file, and what would be one with `--strict`, here with only one entry:

```
rsnomouse --accept-new accepted.json -- build\MyApp.exe
```

```json
{"format": 1, "accepted": [
  {"verdict": "unreachable",
   "what": "Button \"Reset\"",
   "where": "Window \"Export\" > Group \"Format\"",
   "reason": ""}
]}
```

Fill in the reason and use `--accept accepted.json` from then on. An entry covers one finding, or as many as its `"count"` says, so a new fault still fails the build. If several entries fit, the one that says the most is used first. A `*` in `what` or `where` stands for any text, for example for a file name in the title. A star that belongs to the name is written as `**`. The report tells you when an entry is not needed any more.

## Is it safe to run?

Use test data, and do not try it on a window with work that is not saved. Moving the focus can have effects: it can select a radio button, and an editor gets a few tabs typed into it. At the end the program is closed without a question. Leave the keyboard and the mouse alone during the walk.

- The walk presses Tab, Shift+Tab and, where Tab gets stuck, Ctrl+Tab. It never sends Enter, Space, Esc or F6 on its own, and `--open` and `--leave` take letters, digits, the comma, arrow keys and F1 to F24, with Ctrl, Alt and Shift. They refuse everything else, Enter, Space, Esc, Delete and Backspace among it, and Alt+F4.
- It presses no button, except the ones you name with `--dismiss`.
- It looks at the front window before every key and sends nothing if that is another one. It then goes back to your window and starts again, once.
- If a window comes up in the very moment between that look and the key, it gets this one key.
- The program and everything it started are closed at the end, without saving. That goes for a run that you stop with Ctrl+C too, and no key stays down then. If somebody ends rsNoMouse in the Task Manager while it holds a key, for 60 milliseconds each time, Windows can take that key for pressed until you press it once yourself.
- A program that you name without its folder is taken from the current folder, from the folders of Windows or from `PATH`. If there is one here and another one elsewhere, nothing starts and the message names the other. `.\MyApp.exe` is always the one here.
- It writes only the files you name. If one of them is the program itself or a file that you pass to it, it stops with exit code 3 and writes nothing. Any other file with that name is replaced, and a link is followed to the file behind it. A file that is read-only stays as it is, with exit code 3.
- It does not use the network, changes no settings of Windows and starts nothing but your program.
- The picture shows whatever the window shows. Look at it before you pass it on.

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/divider-light.webp"><img width="100%" src="docs/images/art/divider-dark.webp" alt=""></picture>

## How often is it wrong?

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/measured-light.webp"><img align="right" width="110" src="docs/images/art/measured-dark.webp" alt=""></picture>

About 300 open-source programs were started on 25 December 2026. Not every one showed a window that could be walked. Every finding counts here as the version of that moment reported it:

| Result | Looked up in the source code | Right | Wrong |
|---|---|---|---|
| `unreachable` | 56 | 11 | 45 |
| `trap` | 2 | 1 | 1 |
| `no name` | 130 | 115 | 15 |

40 of the 45 wrong `unreachable` are the buttons of one calculator, whose keys you can type. The other five come from four programs, and most had a key or a menu entry. The right ones come from six programs.

13 of the 15 wrong `no name` had a tooltip that Qt hands out in a place where rsNoMouse did not look. The `no name` of the very first runs are not in the table, because nobody wrote down how many there were. At least three of them were wrong, links with their text inside.

The wrong `trap` was a mistake of rsNoMouse. It let go of Tab faster than a finger can, and the program missed the key. The key is held for 60 milliseconds now.

0.4.1 and 0.4.2 have rules for these cases, 0.4.3 has shorter reports. The last 109 programs were picked because their source code seems to take buttons out of the Tab order. Judged again on 26 December with the rules of that day they give four `unreachable`, all right. The rules were made from these same programs, so that says little about yours. No real program has been walked with 0.4.2 or later yet, only the saved walks were judged again. That was not possible for the last changes in 0.4.4, because the walks were no longer at hand.

36 of these programs were walked only after the rules of 0.4.1 were written. They gave one `unreachable`, which is right, and 33 `no name`. 21 of those were looked up, all right.

Four are too few for a rate, so since 3.1.0 `unreachable` counts only with `--strict`. In 43 windows that were not picked this way, `unreachable` did not come up at all.

To see more cases, 31 dialogs were taken from the source code of other programs and shown on their own, most of them chosen because a control there has no Tab stop. `unreachable` came up 70 times: 55 right, 8 wrong and 7 not looked up. The wrong ones have a key that the program handles by itself, a media key for example.

`no focus sign` came with 2.0.0 and has not been tried on a real program yet, so nobody knows how often it is wrong. That is why it is only a warning since 2.0.1. In the test windows it named the six buttons that were made without a sign and none of more than 40 controls of Win32, Windows Forms and WPF that have one.

`out of order` came with 3.0.0. It was tried on twelve windows of four open-source projects, search, options and archive dialogs most of them, and only under Wine on Linux. Wine has no UI Automation, so a trial version read the controls from the Win32 windows there. Everything else was the same: the keys, the walk and the rule. Two controls were named, one right and one wrong. The wrong one was blamed for a group that is hidden on that page. Hidden groups no longer count, and the twelve walks judged again give the right one only. On Windows itself no program of somebody else has been walked with it. The dialogs of Windows could be measured without starting anything, because their files hold every control with its place and its number in the order. Of 3117 such dialogs with four stops or more 38 have a jump. Looked at one by one, 34 of them are what the report says, one is a matter of taste, and in three the dialog shows several pages in one place, which a real walk would not see. The rule was made with half of these dialogs. Nine dialogs of Windows and its toolkits that were really walked have none. If one control after the other is moved to the end of the order, 4 of 10 are found, so an empty list says little.

Many walks do not get to the end. In the last random draw, 29 programs gave 9 clean windows, 6 with faults, 12 `not checked` and 2 that did not start. Most of the 12 draw everything themselves or start in an editor that keeps Tab.

## Where it does not work

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/limits-light.webp"><img align="right" width="110" src="docs/images/art/limits-dark.webp" alt=""></picture>

- Programs that draw everything themselves show no controls to Windows and end as `not checked`. If most of a window is one list or map that draws itself, that area is `unsure`, as long as Tab stops at it and at two other controls.
- `no focus sign` does not look at lists, tab strips and boxes for text. An empty list of Windows itself shows no focus either. It says nothing about a window that moves by itself, a control that another window covers, and one that lies inside the control before or after it. A frame that takes longer than 1.2 seconds to come up counts as missing. In a window with very many such buttons only about the first twenty are named, and the report says so.
- `out of order` needs two neighbors: a control at the end of the order is found only if it stands between two stops that follow each other, in one row, or below the one and above the other. Rows that Tab goes through from right to left are never named, and neither is anything on web pages, in a window with fewer than four stops, or if Shift+Tab goes another way than Tab. The walk has to begin at the first control. If the program puts the focus somewhere else, a jump can be missed.
- In a browser window the address of a link comes up in a corner when the link has the focus. That is a change, so a missing sign next to links is not found there.
- A walk that takes longer than 90 seconds or 600 keys ends as `not checked`, and so does a window with more than 5000 elements or one whose list takes longer than 15 seconds to read. Up to a minute more goes into the looks for a missing focus sign. A program that does not answer Windows for 20 seconds is ended, and that is `not checked` too.
- A key that the program handles by itself cannot be seen from outside, so a control with such a key is called unreachable. That does not count without `--strict`. With it, put the control on the list.
- Menus drawn by the program are not read, and neither are entries that it adds when a menu opens. Qt, WPF and WinForms draw theirs. If the window has such a menu bar, a control that Tab leaves out is `unsure` at most, because an entry may do the same. A button that Tab leaves out is `unsure` as well if another button opens a menu.
- Some programs give the focus to parts that Windows only knows as the window itself, WPF programs most of all. Tab goes on from there, but the report cannot say what the part is.
- If a program throws controls away and makes them again somewhere else while Tab goes round, for example in a list that scrolls, rsNoMouse knows them by what stands around them. If that has changed too, they count as missing from the list. The window is `not checked` then, and a button that Tab leaves out is only named there. The same goes for a list that shows Windows nothing but the rows on the screen.
- If a control keeps Tab and every other Tab stop had the focus before, because the walk began there or Shift+Tab leads there, that control is `unsure` and not a `trap`. No control is known to wait behind it then. The exit code is 2.
- Two runs with `--accept-new` can write to one list at the same time, the second waits for the first. If the first takes longer than a second for its part, for example with a very large file, entries of one of them can get lost.
- Focus that gets lost after a button was pressed is not found.
- A dialog that is open next to the window is named, but not walked.
- A window that only a click or Enter opens cannot stand in a file for `--windows`, because rsNoMouse sends neither. Its walk needs a key, a menu entry with a letter, or an argument of the program.
- If a program hangs so badly that it cannot be left after 35 seconds, the windows behind it in the file are `not checked`.
- Programs with administrator rights do not get our keys unless rsNoMouse has them too.
- Not tried: Windows 10, Windows on ARM, high contrast, several screens, right-to-left windows.

## Other tools

[Accessibility Insights](https://accessibilityinsights.io/docs/windows/getstarted/fastpass/) shows the Tab stops while you press the keys yourself, and it checks much more than the keyboard. [axe-windows](https://github.com/microsoft/axe-windows) reads the properties of controls without pressing keys. The old [AccChecker](https://learn.microsoft.com/en-us/windows/win32/winauto/verification-routines) from the Windows SDK documents a Tab check as well. Microsoft calls it a legacy tool.

Two young tools look for the same faults in the source code, without starting the program: [XamlA11y](https://github.com/HSU-YU-MING/cornhsu-xamla11y) in XAML files and [WinForms Tab Audit](https://github.com/justtesting-some/winforms-tab-audit) in the designer files of Windows Forms.

What changed from version to version is in the [changelog](CHANGELOG.md).

## Build

CMake 3.20 and a C++20 compiler, no other libraries. The tests need CMake 3.21.

```
git clone https://github.com/Revengesuzuki/rsNoMouse
cd rsNoMouse
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

The program is `build/rsnomouse` then, or `build\Release\rsnomouse.exe` with Visual Studio.

One test needs Python 3 and is left out without it. On Windows the tests open small windows and need the keyboard for about nine minutes. Built with Visual Studio's compiler on Windows and with GCC on Linux. On Linux the program can judge saved walks, nothing more.

## License

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/license-light.webp"><img align="right" width="110" src="docs/images/art/license-dark.webp" alt=""></picture>

GPL-3.0-or-later, see [LICENSE](LICENSE). Copies must keep the [NOTICE](NOTICE) file.
