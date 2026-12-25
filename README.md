# rsNoMouse

Unplug the mouse and open your own program. Can you still press every button?

People who cannot use a mouse find out on the first day. The developer usually does not, because the button works fine when clicked. rsNoMouse does the unplugged round for you: it starts a Windows program, presses Tab until it comes back to where it began, does the same with Shift+Tab, and compares the controls that got focus with all the controls in the window.

> **State:** 0.1.0, an early version. The numbers below are from 25 December 2026.

## What it prints

You can try this on any system, because the walk is already saved in the repository:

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

On Windows, put your program after `--`:

```
rsnomouse -- build\MyApp.exe
rsnomouse --open "ctrl+f" -- build\MyApp.exe
```

The second line walks whatever window Ctrl+F opens. `--record`, `--json` and `--github` are described in `rsnomouse --help`.

## In GitHub Actions

```yaml
jobs:
  keyboard:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v5
      - run: cmake -S . -B build && cmake --build build --config Release
      - uses: Revengesuzuki/rsNoMouse@v0.1.0
        with:
          program: build\Release\MyApp.exe
```

The step fails when a fault is found, writes each one as an annotation and puts the report on the summary page. It also fails when the window could not be checked; `unchecked: warn` turns that into a pass. `open`, `wait` and `arguments` (one per line) do what they do on the command line. The outputs are `result` (0, 1 or 2) and `report`, the path of the JSON file.

The Action has been tried from inside this repository only. It builds rsNoMouse from source on the first use in a job. It needs a runner with a desktop, such as GitHub's `windows-latest`.

## When it dares to say "unreachable"

It wants two pieces of evidence: Tab went all the way round in both directions without stopping there, and the control itself reports that it cannot take the focus. With only one of the two the result is `unsure`, which is listed but does not fail your build.

| Result | Exit code |
|---|---|
| `unreachable`, `trap`, `no name` | 1 |
| `not checked`: Tab moved the focus nowhere we could see, a menu was open, another window came up, the program shows no controls | 2 |
| `unsure`, `other key` (access key or shortcut declared), `arrow keys` (inside a toolbar, list or tab strip) | 0 |

Exit code 0 means no fault was found. It does not mean that the window is accessible, and an unreachable button may still have a menu entry the tool did not see.

## Is it safe to run?

Moving the focus is not free of effects, so use test data.

- The walk sends Tab, Shift+Tab and, where Tab gets stuck, Ctrl+Tab. The code has no way to send Enter, Space, Esc or F6 during a walk, and `--open` refuses Enter, Space, Esc, Delete, Backspace and Alt+F4.
- It looks at the front window before every key. If that is no longer the window it started with, it stops.
- An editor that uses Tab gets a few tabs typed into it.
- Tab can select a radio button.
- The program and everything it started are closed at the end, without saving.

## How often is it wrong?

A window with planted faults is part of the tests. All of them are found and nothing else is reported.

On real programs it was tried in two groups.

- 27 programs picked by hand, 32 windows. It said "unreachable" four times, and the source code confirms all four. They come from a single program. 17 of the 27 also shaped the rules. `no name` came 19 times and four of those were wrong: three links with a text inside and a box outside the visible window. Both rules have changed, and the same windows were walked again to check.
- 32 programs drawn at random from a public package list, before any of them was looked at. 24 of them came up with a window and gave a result within a minute. It said "unreachable" not once. Two buttons without a name are confirmed in the source code. One "trap" is not: it was an area that draws its own controls, where focus may move without anyone being told. Such areas are only `unsure` now.

So nobody can tell yet how often "unreachable" is wrong. Four cases from one program are too few to say.

What the draw did show is how much stays open: of the 24 windows, 11 were checked to the end and 13 were not, mostly because the program draws everything itself and shows no controls to Windows. One of the 11 was only an error message, because GitHub's machine has no graphics card.

## Where it does not work

- Only Windows programs. On Linux and macOS the tool can replay a saved walk, nothing more.
- Not tried: Windows on ARM, Windows 10, high contrast, several screens, right-to-left windows.
- Programs that draw everything themselves show no controls and end as `not checked`.
- Some option pages are missing from the list Windows gives out. For ordinary Win32 and WinForms windows rsNoMouse finds them another way and says how many it added.
- Programs with administrator rights do not get our keys unless rsNoMouse has them too.
- A walk that takes longer than 90 seconds, or a program that hangs, ends as `not checked`.
- It never presses a button, so it cannot see focus that gets lost after one.
- One window per run.

## Other tools

[Accessibility Insights](https://accessibilityinsights.io/docs/windows/getstarted/fastpass/) shows the Tab stops while you press the keys yourself, and it checks much more than the keyboard. [axe-windows](https://github.com/microsoft/axe-windows) reads the properties of controls without pressing keys. [Focus Check](https://github.com/KitsuneTech1/accessibility-verifier) does not send keys either.

The closest relative is [AccChecker](https://learn.microsoft.com/en-us/windows/win32/winauto/ui-accessibility-checker) from the Windows SDK, which Microsoft calls a legacy tool. Its documentation describes a Tab check. In SDK 10.0.26100 on GitHub's Windows machine, its command line did not offer that check and the library for it did not load. We have not tried its graphical version.

## Build

CMake 3.20 and a C++20 compiler, no other libraries.

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

On Windows the tests open small windows and need the keyboard for less than a minute. Built with Visual Studio's compiler on Windows and with GCC on Linux.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Copies must keep the [NOTICE](NOTICE) file.
