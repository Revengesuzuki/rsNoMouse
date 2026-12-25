# rsNoMouse

Unplug the mouse and open your own program. Can you still press every button?

People who cannot use a mouse find out on the first day. The developer usually does not, because the button works fine when clicked. rsNoMouse does the unplugged round for you: it starts a Windows program, presses Tab until it comes back to where it began, does the same with Shift+Tab, and compares the controls that got focus with all the controls in the window.

> **State:** work in progress, no release yet. The numbers below are from 25 December 2026.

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

## When it dares to say "unreachable"

It wants two pieces of evidence: Tab went all the way round in both directions without stopping there, and the control itself reports that it cannot take the focus. With only one of the two the result is `unsure`, which is listed but does not fail your build.

| Result | Exit code |
|---|---|
| `unreachable`, `trap`, `no name` | 1 |
| `not checked`: the focus could not be read, a menu was open, another window came up, the program shows no controls | 2 |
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

On 27 real programs with 32 windows it said "unreachable" four times. The source code confirms all four. They come from a single program, though, so this says little about the rate of wrong alarms. The rules were also shaped by 17 of those programs; the other ten had never been seen and got no "unreachable" at all. Eight of the 32 windows could not be checked, or only in part. A larger trial is planned for January.

`no name` was reported 19 times. Four of those looked wrong afterwards: three links with a text inside, and a box outside the visible window. Both rules have changed since. The one for links was not measured again.

## Where it does not work

- Only Windows programs. On Linux and macOS the tool can replay a saved walk, nothing more.
- Not tried: Windows on ARM, Windows 10, high contrast, several screens, right-to-left windows.
- Programs that draw everything themselves show no controls. One GTK program ended this way, as `not checked`.
- Programs with administrator rights do not get our keys unless rsNoMouse has them too.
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
