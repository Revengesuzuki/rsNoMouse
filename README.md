# rsNoMouse

Unplug the mouse and open your own program. Can you still press every button?

People who cannot use a mouse find out on the first day. The developer usually does not, because the button works fine when clicked. rsNoMouse does the unplugged round for you: it starts a Windows program, presses Tab until it comes back to where it began, does the same with Shift+Tab, and compares the controls that got focus with all the controls in the window.

> **State:** 0.3.0, an early version. The numbers below are from 25 December 2026.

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

With `--picture window.png` it also saves the window with a numbered frame around each finding, and the report names the numbers. This is the window from our own tests:

![A test window. Red frames with the numbers 1 to 3 mark a button and a check box that Tab leaves out and a button without a name.](docs/planted.png)

A solid red line is a fault, a long dashed orange one is `unsure`, a short dashed gray one is accepted. The picture shows whatever the window shows, so look at it before you pass it on. A saved walk holds no picture. With `--replay` you get the controls as plain boxes.

On Windows, put your program after `--`:

```
rsnomouse -- build\MyApp.exe
rsnomouse --open "ctrl+f" -- build\MyApp.exe
```

The second line walks whatever window Ctrl+F opens. If the keys open a menu, add the letter of an entry, as in `--open "alt+t o"`. `--record`, `--json` and `--github` are described in `rsnomouse --help`.

## Findings you can live with

Maybe the program has a key of its own for that button, or the fix has to wait. Let rsNoMouse write the faults of this run into a file, then fill in the reasons:

```
rsnomouse --accept-new accepted.json -- build\MyApp.exe
```

```json
{"format": 1, "accepted": [
  {"verdict": "unreachable",
   "what": "Button \"Reset\"",
   "where": "Window \"Export\" > Group \"Format\"",
   "reason": "Ctrl+R does the same"}
]}
```

From then on `--accept accepted.json` lists this finding as `accepted`, with your reason, and it no longer fails the build. A new fault still does. One entry covers one finding. If the window has three nameless buttons and the entry says `"count": 2`, the third one is news. A `*` in `what` or `where` stands for any text, which helps when the title holds a file name or a version.

When an accepted fault does not come up any more, the report says that its entry is not needed. Only `unreachable`, `trap` and `no name` can be accepted. A window that could not be checked stays `not checked`.

## In GitHub Actions

```yaml
jobs:
  keyboard:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v5
      - run: cmake -S . -B build && cmake --build build --config Release
      - uses: Revengesuzuki/rsNoMouse@v0.3.0
        with:
          program: build\Release\MyApp.exe
          accept: accepted.json      # optional
```

The step fails when a fault is found, writes each one as an annotation and puts the report on the summary page. It also fails when the window could not be checked; `unchecked: warn` turns that into a pass. `open`, `wait` and `arguments` (one per line) do what they do on the command line. The outputs are `result` (the exit code), `report`, the path of the JSON file, and `picture`, the path of the PNG. Neither file leaves the machine unless you upload it.

The Action has been tried from inside this repository only. It builds rsNoMouse from source on the first use in a job. It needs a runner with a desktop, such as GitHub's `windows-latest`.

## When it dares to say "unreachable"

It wants two pieces of evidence: Tab went all the way round in both directions without stopping there, and the control itself reports that it cannot take the focus. With only one of the two the result is `unsure`, which is listed but does not fail your build.

Tab is not the only key in a Windows dialog. The arrow keys go round inside a group of controls, Tab stop or not, Enter presses the default button and Esc the one for "Cancel". rsNoMouse sends none of these. It reads the styles of the controls, works out where the keys would lead, and lists such a control as `arrow keys` or `other key` instead.

If the window has a classic menu bar, rsNoMouse reads the entries without opening a menu. A button that sends the same command as an entry becomes `other key`, and the report names the entry and its keys. That also works for the buttons of a Windows toolbar. An entry that only has the same name is not proof enough and gives `unsure`.

| Result | Exit code |
|---|---|
| `unreachable`, `trap`, `no name` | 1 |
| `not checked`: Tab moved the focus nowhere we could see, a menu was open, another window came up, the program shows no controls | 2 |
| `accepted`, `unsure`, `other key` (access key, shortcut or menu entry), `arrow keys` (inside a toolbar, list, tab strip or a group in a dialog) | 0 |
| A wrong option or a file that cannot be read | 3 |

Exit code 0 means no new fault was found. It does not mean that the window is accessible, and an unreachable button may still have another way the tool did not see.

## Is it safe to run?

Moving the focus is not free of effects, so use test data.

- The walk sends Tab, Shift+Tab and, where Tab gets stuck, Ctrl+Tab. The code has no way to send Enter, Space, Esc or F6 during a walk, and `--open` refuses Enter, Space, Esc, Delete, Backspace and Alt+F4.
- It looks at the front window before every key. If that is no longer the window it started with, it stops.
- An editor that uses Tab gets a few tabs typed into it.
- Tab can select a radio button.
- The program and everything it started are closed at the end, without saving.

## How often is it wrong?

A window with planted faults is part of the tests. All of them are found and no other fault is reported.

### Programs

Six groups of programs were started and walked:

- 27 picked by hand
- 32 drawn at random from a public package list
- 67 with a classic menu that could lead to a settings dialog
- 11 whose source code takes a button out of the Tab order
- 33 built with web technology (Electron, Tauri, Wails), from a public package list, without browsers, programs that need an account and downloads over 150 MB
- 8 picked by hand for their menus and toolbars

`unreachable` came up eight times. Six are right, in two programs, both built with web technology. Two were wrong: a button in Windows' own file dialog, and a "?" button in a program that has a key of its own for it. Both kinds are `unsure` now.

`no name` was looked up in the source code for the last four groups. 27 boxes and buttons really have no name, two were wrong: the inner part of a box whose name sits one level up, and a control that had been missing from the list. Both are `unsure` now.

Many windows cannot be checked to the end. In the random draw it was 13 of the 24 that gave a result. Of the 33 web programs, 6 had faults, 14 had none, 11 were `not checked` and 2 did not start. The usual reasons were a welcome dialog that keeps the focus, an editor that uses Tab itself, and a page that had not finished loading.

In the program with the largest toolbar, none of the 32 buttons has a name. 31 of them were matched to a menu entry through the command they send.

### Dialogs without their program

Eight findings are too few to say anything, so 31 dialogs were taken from the source code of open-source programs and shown by a small test program. Most of them were chosen because a control in them has no Tab stop, so this is no random sample. It tells how often such a control has another key after all.

- The arrow keys were tried for real in every dialog, and rsNoMouse was right about where they lead in all of them. Version 0.1.0 knew nothing about these keys and would have called many of those controls unreachable.
- `unreachable` came up for 70 controls in 16 dialogs, each from a different program. The source code confirms 55 of them in 12 dialogs. In 2 dialogs, 8 controls have another way: one program listens to the media keys of the keyboard, the other uses the Up key itself. The last 7, in 2 dialogs, were not looked up.

So about one in eight was wrong, for a reason that cannot be seen from outside: a program can handle any key itself and tell nobody. The goal was one in ten. If a finding is about a command that has a key in your program, it is not a fault.

What a program changes while it runs does not show in such a dialog. One of these programs, for example, switches its buttons off until something plays.

## Where it does not work

- Only Windows programs. On Linux and macOS the tool can replay a saved walk, nothing more.
- Not tried: Windows on ARM, Windows 10, high contrast, several screens, right-to-left windows.
- Programs that draw everything themselves show no controls and end as `not checked`.
- Only menus that Windows manages are read. Menus drawn by the program are not, and entries that the program adds when a menu opens are missing.
- While a dialog in a web page is open, what lies behind it is not checked.
- Some option pages are missing from the list Windows gives out. For ordinary Win32 and WinForms windows rsNoMouse finds them another way and says how many it added.
- Programs with administrator rights do not get our keys unless rsNoMouse has them too.
- A walk that takes longer than 90 seconds, or a program that hangs, ends as `not checked`.
- A key that the program handles by itself is invisible to the tool, see above.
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
