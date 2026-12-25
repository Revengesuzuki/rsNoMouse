# Changelog

All versions so far are early versions. The numbers on wrong alarms are in the [README](README.md#how-often-is-it-wrong).

## 0.4.3, 26 December 2026

Shorter reports. No new options, and no fault was added or taken away in the saved walks.

- Controls that only have a help text and no name share one line. The same goes for nameless controls outside the window and for the buttons that Qt adds to docked panels. They share a number in the picture, and `--json` lists the others under `also`.
- If the walk says nothing about the controls that Tab left out, because it reached none at all or because the list was incomplete, they no longer get a doubt each. The `not checked` line stands for them.
- A dialog that is open next to the window gets one line. Its buttons no longer count as left out by Tab.
- An empty WPF list and the arrow of a narrow Qt toolbar are not reported any more.
- Close, minimize and maximize buttons are known by ids like `CaptionCloseButton` too.
- A combo box with a tooltip no longer passes its value off as a name.
- Tooltips are shown without HTML and cut to 80 characters.

## 0.4.2, 26 December 2026

Fewer wrong alarms and fewer walks that stop halfway. No new options.

- If another button opens a menu, a button that Tab leaves out is `unsure`, because the menu may have the same command. Qt does not tell which buttons have a menu, so there every tool button with a word on it counts.
- Qt windows with a focus proxy are walked. They name themselves when Windows asks for the focus.
- If the focus goes to a part that Windows only knows as the window itself, the walk goes on for up to 20 keys instead of giving up after three.
- A list or map that draws itself is `unsure` if Tab stops at it. Before, it could make the whole window `not checked`.
- A dialog that comes up during the walk and locks the window is walked.
- The taskbar in front of a tall window no longer counts as part of the program, and it is not in the picture any more.
- Long lists are read up to the 300th item. If a window still has too many elements, the report says so.
- If Tab goes through the cells of a table and never leaves it, the report names the table.
- The ids that Delphi and Lazarus make from window handles stay out of the report. Entries for such controls in a list of accepted findings have to be written again.

## 0.4.1, 25 December 2026

Fewer wrong alarms. No new options.

- Tooltips of Qt programs are read. A key in a tooltip makes the control `other key`, and a button that has only a tooltip is `unsure` instead of `no name`.
- If the window has a menu bar whose entries cannot be read, a control that Tab leaves out is `unsure` at most.
- The buttons of a number pad give one line instead of forty.
- A table that moves Tab from cell to cell is `unsure`, not a `trap`.
- A control without a size that comes up late no longer spoils the whole walk, and neither do the changing button names of Qt before 5.12.
- Ids that are made up anew in every run stay out of the report.
- A list of accepted findings that starts with a byte order mark can be read. `--picture -` is refused.

## 0.4.0, 25 December 2026

- `--dismiss` presses a button before the walk, for example in a welcome dialog.
- `--leave` names the keys that lead out of an editor that keeps Tab.
- A page that is still loading gets up to 12 more seconds.
- If another window takes the front, the walk starts again, once.
- If a window takes Tab only after it was left and entered again, the walk goes on and the report tells it.
- Straight lines no longer count as drawn content.
- The Action has the inputs `dismiss` and `leave`.

## 0.3.0, 25 December 2026

- `--accept` and `--accept-new` keep a list of accepted findings. The Action has the input `accept`.
- `--picture` saves a PNG of the window with the findings marked.
- The entries of a classic menu bar are read without opening it.
- A dialog inside a web page that keeps the focus is reported in one line.
- A wrong option or an unreadable file ends with exit code 3. It was 2 before.

## 0.2.0, 25 December 2026

- The arrow keys of a Windows dialog are followed as Windows does it. Such controls are `arrow keys`.
- Buttons that Enter or Esc presses in a Windows dialog are `other key`.
- If the first window closes before it was read, the tool looks for the next one, once.
- Combo boxes without a Tab stop are found.

## 0.1.0, 25 December 2026

First version: a command line tool for Windows x64 and a GitHub Action.
