<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/banner-light.webp"><img width="100%" src="docs/images/art/banner-dark.webp" alt="rsNoMouse. A mousetrap with a Tab key as bait."></picture>

Unplug the mouse and open your own Windows program. Can you still press every button?

rsNoMouse does that round for you. It starts the program, presses Tab until it is back where it began, does the same with Shift+Tab, and lists the buttons and boxes that never got the focus. It runs on the command line and as a GitHub Action.

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/how-light.webp"><img width="100%" src="docs/images/art/how-dark.webp" alt="Three steps. Your program starts. Tab is pressed until it is back where it began. Buttons that never got the focus are listed."></picture>

> **State:** 0.4.3, an early version. Look at the first report yourself before you let it fail a build, see [How often is it wrong?](#how-often-is-it-wrong)

![A test window. Red frames with the numbers 1 to 3 mark a button and a check box that Tab leaves out and a button without a name.](docs/planted.png)

This is a window from the tests. Tab never gets to 1 and 2, and 3 has no name that a screen reader could say.

## Try it

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/use-light.webp"><img align="right" width="110" src="docs/images/art/use-dark.webp" alt=""></picture>

Download the zip from the [releases](https://github.com/Revengesuzuki/rsNoMouse/releases) or [build it](#build), then put your program after `--`:

```
rsnomouse --picture window.png -- build\MyApp.exe
```

The report looks like this one. The walk behind it is saved in this repository, so the line works on Linux and macOS too:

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

1 unreachable, 0 trap, 1 without a name; 0 unsure. 6 of 8 controls got focus.
```

### Getting to the right window

One run walks one window. These options lead to it:

| You want | Option |
|---|---|
| a window that a key opens | `--open "ctrl+f"`, or `--open "alt+t o"` for a menu entry |
| to get rid of a welcome dialog | `--dismiss "Skip"` presses the button with that name |
| to get out of an editor that types a tab | `--leave "ctrl+m"`, or whatever key your editor has for it |
| more time to start | `--wait 8000`, in milliseconds |

`rsnomouse --help` lists the rest.

## What the words mean

| Result | Meaning | Exit code |
|---|---|---|
| `unreachable` | Tab and Shift+Tab went all the way round without stopping there, and the control itself says it cannot take the focus | 1 |
| `trap` | the focus gets in, and Tab, Shift+Tab and Ctrl+Tab do not get it out | 1 |
| `no name` | it gets the focus, but a screen reader has nothing to say | 1 |
| `not checked` | the walk could not be finished, the report says why | 2 |
| `unsure` | only half of the evidence is there | 0 |
| `other key` | Tab does not stop there, but an access key, a shortcut or a menu entry does the same | 0 |
| `arrow keys` | the arrow keys of a toolbar, a list or a dialog lead there | 0 |
| `accepted` | a fault you have put on your list | 0 |

A wrong option or a file that cannot be read ends with 3.

Controls with the same doubt share a line, and a number in the picture. `--json` lists each of them.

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
      - uses: Revengesuzuki/rsNoMouse@v0.4.3
        with:
          program: build\Release\MyApp.exe
```

The step fails when a fault is found or the window could not be checked. `unchecked: warn` lets the second case pass. Each fault becomes an annotation, and the report goes to the summary page.

The inputs `open`, `dismiss`, `leave`, `wait`, `accept` and `arguments` do what the options do; `dismiss` and `arguments` take one entry per line. The outputs are `result` (the exit code), `report` (the path of a JSON file) and `picture` (the path of the PNG).

The Action has been tried from inside this repository only.

## Findings you can live with

Maybe the program has a key of its own for that button, or the fix has to wait. This writes the faults of a run into a file:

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

Fill in the reason and use `--accept accepted.json` from then on. An entry covers one finding, or as many as its `"count"` says, so a new fault still fails the build. A `*` in `what` or `where` stands for any text, for example for a file name in the title. The report tells you when an entry is not needed any more.

## Is it safe to run?

Use test data. Moving the focus can have effects: it can select a radio button, and an editor gets a few tabs typed into it.

- The walk presses Tab, Shift+Tab and, where Tab gets stuck, Ctrl+Tab. It never sends Enter, Space, Esc or F6 on its own, and `--open` and `--leave` refuse Enter, Space, Esc, Delete, Backspace and Alt+F4.
- It presses no button, except the ones you name with `--dismiss`.
- It looks at the front window before every key and stops if that is another one.
- The program and everything it started are closed at the end, without saving.
- The picture shows whatever the window shows. Look at it before you pass it on.

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/divider-light.webp"><img width="100%" src="docs/images/art/divider-dark.webp" alt=""></picture>

## How often is it wrong?

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/measured-light.webp"><img align="right" width="110" src="docs/images/art/measured-dark.webp" alt=""></picture>

More than 300 open-source programs were started and walked on 25 December 2026. Every finding counts here as the version of that moment reported it:

| Result | Looked up in the source code | Right | Wrong |
|---|---|---|---|
| `unreachable` | 56 | 11 | 45 |
| `trap` | 1 | 1 | 0 |
| `no name` | 130 | 115 | 15 |

40 of the 45 wrong `unreachable` are the buttons of one calculator, whose keys you can type. The other five come from four programs, and most had a key or a menu entry. The right ones come from six programs.

13 of the 15 wrong `no name` had a tooltip that Qt hands out in a place where rsNoMouse did not look.

0.4.1 and 0.4.2 have rules for these cases, 0.4.3 has shorter reports. The last 109 programs were picked because their source code seems to take buttons out of the Tab order. Judged again with the rules of today they give four `unreachable`, all right. The rules were made from these same programs, so that says little about yours. No real program has been walked with 0.4.2 or 0.4.3 yet, only the saved walks were judged again.

36 of these programs were walked only after the rules of 0.4.1 were written. They gave one `unreachable`, which is right, and 33 `no name`. 21 of those were looked up, all right.

Four are too few for a rate. In 43 windows that were not picked this way, `unreachable` did not come up at all.

To see more cases, 31 dialogs were taken from the source code of other programs and shown on their own, most of them chosen because a control there has no Tab stop. `unreachable` came up 70 times: 55 right, 8 wrong and 7 not looked up. The wrong ones have a key that the program handles by itself, a media key for example.

Many walks do not get to the end. In the last random draw, 29 programs gave 9 clean windows, 6 with faults, 12 `not checked` and 2 that did not start. Most of the 12 draw everything themselves or start in an editor that keeps Tab.

## Where it does not work

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/limits-light.webp"><img align="right" width="110" src="docs/images/art/limits-dark.webp" alt=""></picture>

- Programs that draw everything themselves show no controls to Windows and end as `not checked`. A single list or map that draws itself is `unsure` if Tab stops at it. So does a walk that takes longer than 90 seconds.
- A key that the program handles by itself cannot be seen from outside. If your program has one for a control that is called unreachable, put it on the list.
- Menus drawn by the program are not read, and neither are entries that it adds when a menu opens. Qt, WPF and WinForms draw theirs. If the window has such a menu bar, a control that Tab leaves out is `unsure` at most, because an entry may do the same. A button that Tab leaves out is `unsure` as well if another button opens a menu.
- Some programs give the focus to parts that Windows only knows as the window itself, WPF programs most of all. Tab goes on from there, but the report cannot say what the part is.
- Focus that gets lost after a button was pressed is not found.
- A dialog that is open next to the window is named, but not walked.
- Programs with administrator rights do not get our keys unless rsNoMouse has them too.
- Not tried: Windows 10, Windows on ARM, high contrast, several screens, right-to-left windows.

## Other tools

[Accessibility Insights](https://accessibilityinsights.io/docs/windows/getstarted/fastpass/) shows the Tab stops while you press the keys yourself, and it checks much more than the keyboard. [axe-windows](https://github.com/microsoft/axe-windows) reads the properties of controls without pressing keys. The old [AccChecker](https://learn.microsoft.com/en-us/windows/win32/winauto/ui-accessibility-checker) from the Windows SDK documents a Tab check, but the command line in SDK 10.0.26100 did not offer it.

What changed from version to version is in the [changelog](CHANGELOG.md).

## Build

CMake 3.20 and a C++20 compiler, no other libraries.

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

On Windows the tests open small windows and need the keyboard for about two minutes. Built with Visual Studio's compiler on Windows and with GCC on Linux. On Linux the program can judge saved walks, nothing more.

## License

<picture><source media="(prefers-color-scheme: light)" srcset="docs/images/art/license-light.webp"><img align="right" width="110" src="docs/images/art/license-dark.webp" alt=""></picture>

GPL-3.0-or-later, see [LICENSE](LICENSE). Copies must keep the [NOTICE](NOTICE) file.
