# Changelog

The numbers on wrong alarms are in the [README](README.md#how-often-is-it-wrong).

## 3.1.0, 1 January 2027

Corrections only, no new options. **If your build is meant to fail for a button that Tab never reaches, add `--strict`, or `strict: true` in the Action.**

- `unreachable` no longer changes the exit code by itself. 45 of the 56 that were looked up in the first runs were wrong. The rules made since then cover most of those cases, but a key that the program handles by itself cannot be seen from outside. The control still stands in the report, in the picture and in the JSON file, and the report says that it does not count. In GitHub Actions it is a notice and no longer an error.
- `--strict` makes it a fault with exit code 1, as it does for `no focus sign`. Lists of accepted findings work as before.
- A walk with thousands of controls that have very long names was judged for minutes, because the names were cleaned again for every pair of controls. They are cleaned once now.

## 3.0.0, 1 January 2027

**The order of Tab.** Tab can reach every control and still jump from the third box to the last button and back to the fourth box. rsNoMouse knew that order from every walk and said nothing about it.

- `--path file` saves a picture of the window with the way of Tab in it, a line from stop to stop and a number at each, and lists the stops behind the report.
- The new result `out of order` names a control that Tab passes by and comes back to later, with the two stops between which that happens, or a group that Tab leaves and comes back to. The exit code stays 0, and in GitHub Actions it is a notice.
- Row by row, column by column, blocks side by side, buttons from right to left, and two lists with their buttons afterwards are all fine.
- The JSON file has the list `order` with every stop and its place.
- The Action has the output `path`, the place of that picture. With `windows` it has one path per line.

## 2.0.2, 31 December 2026

**A key behind another bracket is seen.** rsNoMouse reads the keys that stand in names and tooltips. Some of them were hidden by a bracket:

- one without its other half, as in "Interval [0, 1) (Alt+I)"
- one of the other kind around the key, as in "Bold (the marked text [Ctrl+B])"

A control with such a name could be `unreachable` or `unsure`, and is `other key` now. If you have accepted one of these findings, the report says that its entry is not needed any more.

## 2.0.1, 31 December 2026

**A button without a focus sign no longer fails a build by itself.** 2.0.0 made `no focus sign` a fault. How often it is wrong was only counted in windows made for the tests, where it was right every time, and in no real program. That is too little to stop somebody's build.

- `no focus sign` stands in the report and in the picture as before, but the exit code stays 0. In GitHub Actions it is a warning.
- `--strict`, or `strict: true` for the Action, makes it a fault with exit code 1 again, as in 2.0.0.
- Lists of accepted findings work as before, and `--accept-new` writes these findings into the list too.
- The summary lines say how many there are, also if the window has no fault.

## 2.0.0, 31 December 2026

**Buttons that get the focus without showing it.** Until now such a button counted as fine, because Tab gets there. But somebody without a mouse cannot see where he is, and Enter presses something he did not choose.

- The new result `no focus sign` is a fault with exit code 1, so a build that passed with 1.0.0 can fail with 2.0.0. It can stand in the list of accepted findings like the others.
- rsNoMouse compares the picture of the window before and after each key. A button is named only if nothing in the window changed when it got the focus and when it lost it, with Tab and with Shift+Tab. It goes for buttons, check boxes, radio buttons, links, sliders and combo boxes.
- If no control of a window shows the focus, the pictures may be at fault, and that is one `unsure`.
- A saved walk has two new numbers per key, `came` and `went`: how many pixels changed for the control that got the focus and for the one that lost it. A walk that was saved by an older version is judged as before.
- A window with such buttons takes longer, about 1.2 seconds more for each of them and each direction, a minute at most.
- The summary line names the new faults only if there are any.

## 1.0.0, 31 December 2026

**All windows of a program in one run.** Until now one run walked one window, and whoever wanted to check the settings and the search as well had to write a command for each and put the results together.

- `--windows file` walks the windows that a JSON file names, each with a new start of the program and with its own keys, buttons, waiting time and arguments. There is a report for each window and a summary, one exit code, one JSON file, one list of accepted findings, and a picture and a saved walk per window.
- If the keys for a window changed nothing, it is `not checked` and does not count as a second clean window. With `"title"` the file can also say which window it has to be.
- The summary names the menu entries with three dots that no window in the file opens. So you see what nobody has checked yet.
- The next start waits until the program from the window before has ended, five seconds at most. Many programs look for a first copy of themselves.
- The Action has the input `windows`. Its output `picture` has one path per line then.
- Nothing changes without `--windows`: the options, the exit codes and the files are those of 0.4.5.

## 0.4.5, 31 December 2026

Fixes only, no new options. This code was out for a few hours as 3.0.0 and 3.0.1. Those two releases are withdrawn, so a workflow that names one of them needs `v0.4.5` instead.

- The Action builds rsNoMouse in a folder of its own from the start, no longer in the folder of your project.
- A run that was stopped with Ctrl+C, or a job that was called off, could leave Tab, Shift or Ctrl pressed, and the console kept the code page of rsNoMouse. The keys come up now, and the console gets its own page back.
- The README says what happens to a file that is already there, to one behind a link, and to work that is not saved.
- New tests on Windows compare files and settings before and after a run, and watch every key, library, program and connection.
- The Action has been tried from another repository, [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example).

## 0.4.4, 31 December 2026

Fixes only, no new options. If you use 0.4.3 or older on Windows, update: the first two entries are about programs and libraries that could start by mistake.

- A program that was named without its folder could be another one with the same name. Windows looks into the folder of rsNoMouse first and then into the current one, so a file left there, for example in a folder for downloads, was started in place of the real program. The folder of rsNoMouse does not count any more. If the current folder and Windows or `PATH` both have one, nothing starts, and the exit code is 3.
- Libraries of Windows with a borrowed name in the folder of rsNoMouse were loaded. They come from Windows only now.
- With `--accept-new List.json --json list.json` the findings took the place of the new list, because Windows makes one file of the two names. That is refused with exit code 3 now, with `Ä.json` and `ä.json` too. If two names turn out to be one file only when the first is written, through a link to nothing for example, the second is not written and the exit code is 3.
- `--accept-new` said that the new entries were in the list, with exit code 0, although the list could not be replaced, for example because another program had it open. It ends with exit code 3 now.
- Two runs with `--accept-new` and the same list took each other's entries out of it. The second one waits now and reads the list once more before it writes.
- A control that kept Tab was not reported if the walk began on the only other control, or if Shift+Tab led from it to all the others. The window counted as clean. The control is `unsure` now, and the exit code is 2.
- In a Windows dialog with two groups of radio buttons, a group that Tab leaves out counted as reached if Tab stopped at the other one. Its first button is `unreachable` now, and `"count"` in the JSON says how many are in the group.
- If Shift+Tab got stuck and Tab did not, the report said that both had made a full round, and a control that Tab left out was `unreachable`. It is `unsure` now.
- A window that is itself a web page of Chrome or Firefox counted as clean although most of it belonged to no known control. It is `not checked` now, like any other window.
- A part of Windows' own file dialog that gets the focus and has no name, or that keeps Tab, is `unsure`. It was `no name` or `trap`, and the program can change neither.
- A link to a list that did not exist yet was replaced by the list. The list starts where the link leads now.
- A new list has the read and write rights of the old one on Linux. With a strict umask nobody else could read it any more.
- If the report cannot be written to standard output, on a full disk for example, the exit code is 3. It said nothing about that before.
- `--json C:\tools\MyApp.exe -- MyApp` would have written the findings over a program that was found in `PATH`. That is refused now.
- U+0080 to U+009F no longer get into the JSON as they are. `--json -` may print to a terminal, and some take them for commands. They stand there as `\u0080` to `\u009f`, which is the same text.
- A control that reported a place far beyond any screen made a sum too large for its type.
- The console kept the code page of rsNoMouse after it had ended, and other programs could print wrong letters there. It gets its own back.
- `./go.bat` did not start. A batch file is started with the `cmd.exe` of Windows now, and an argument that `cmd.exe` could take for a second command is refused.
- If the first of several `--leave` keys brought up another window, the next one went to that window. Now nothing is sent there.
- `--accept-new` replaced a list that was there but could not be read, and the reasons in it were lost. It ends with exit code 3 now.
- A program that does not exist ends with exit code 3. It was 2 before, so `unchecked: warn` in the Action hid a typing error.
- `--json` lists the buttons of a toolbar and of a number pad under `also`, and the controls behind the `not checked` line of an incomplete list. Before, at most five were named.
- An entry with `*` in a list of accepted findings could use up a finding that a closer entry was there for, and the build failed. The entry that says the most comes first now.
- `--accept-new` writes an empty list if there is no fault. Before, there was no file, and the next run with `--accept` ended with exit code 3.
- `--open " "` and `--leave " "` are refused. They stood for no key, and with `--leave` the report said that the blanks had been tried.
- A file that cannot be written no longer costs the findings. The report and the other files still come, and the exit code is 3.
- `--accept-new` keeps the old list if the new one cannot be written, on a full disk for example. Before, the file was left empty.
- An error in a file names the file. On Linux that goes for a folder in the place of a file too.
- Two options that name the same file are refused with exit code 3. With `--accept list.json --json list.json` the findings took the place of the reasons in the list, and with `--replay` that of the saved walk.
- A file that is not UTF-8 is refused with exit code 3. An entry with an umlaut from a list saved in another encoding fitted nothing, and the same letters made the file of `--json` unreadable for others.
- A saved walk with a key that no walk would have pressed there was refused without the name of the file, and only after `--record` had written it again.
- `--accept-new list.json` overwrote and then deleted a file named `list.json.new` if you had one.
- A saved walk with a value of the wrong kind or an unknown type of control is refused. Before, the value counted as missing, and a damaged `tabStop` could become an `unreachable`.
- A walk in which Tab replaced a text of more than a million characters was saved in a way that `--replay` refused.
- A saved walk with more than 6000 elements or 150 levels is refused with exit code 3. No walk is that large, and judging such a file could take minutes.
- A saved walk or a list with more than a million values is refused with exit code 3 before it fills the memory. A file of 20 MB with ten million numbers took 2 GB before. The largest walk that can be saved has fewer than 200000 values.
- A saved walk or a list of more than 64 MB is refused with exit code 3, and only that much of it is read. `--record` and `--accept-new` write no file that large.
- A long id in a saved walk filled the memory, because the report repeats it for every finding. One of a megabyte took 4 GB. Names, ids, keys and menu entries are cut after 4000 bytes now when a saved walk is read. A reason in a list may have 10000 bytes.
- A saved walk with long names or tooltips takes up to half the memory, and so does a list of accepted findings with a long text.
- A text with very many characters from U+0080 to U+009F held up the report. A million of them took 23 seconds, now it is no time at all.
- `--accept-new` put a file in the place of a link to a list, and the list behind the link stayed as it was. The link stays now, and the list gets the new entries.
- `--json MyApp.exe -- MyApp.exe` would have written the findings over the program. An output that names the program, or a file that is passed to it, is refused with exit code 3 now.
- If `list.json.new` was a link to nothing, `--accept-new list.json` built the list behind it, and `list.json` became that link. Another name is taken now.
- A name with `##[` in it, or a note that began with `::`, was a command for the machines of GitHub, because they read the report too. A space stands in between now, and in JSON `##\u005b` stands for the same letters.
- The message about a damaged file could pass control characters from the file on to the terminal. They are left out now, and the message ends after 300 bytes.
- `--json -` ends with exit code 3 if the output cannot be written, on a full disk for example.
- Control characters in the texts of a program no longer get into the annotations, and U+0080 to U+009F not into the report either.
- `--record -` and `--accept-new -` are refused. The report ended up in the same output and spoiled the file.
- Two versions of the Action in one job no longer share a build. The second one ran the program of the first.
- The Action leaves the output `report` empty if there is no report.
- With `CMAKE_GENERATOR` set for the job, to Ninja for example, the Action built the program and then looked for it in the wrong folder. The place is fixed now, and `CMAKE_BUILD_TYPE` of the job no longer counts.
- Annotations no longer say `in window ""` or name the window twice.
- "1 controls" and "0 more buttons" are gone from the report.
- `--open "alt+f04"` got past the check for Alt+F4 and closed the window. F keys with a zero in front are refused now.
- A star in a name worked as a wildcard in a list of accepted findings. With the times button `*` of a calculator on the list, the next forgotten button passed as well. `--accept-new` writes such a star as `**` now, and `**` stands for a star. Entries from before keep their meaning.
- An option for a file, for keys or for the time with an empty value, or with the next option in its place, ends with exit code 3. `--json "$OUT"` with an empty variable wrote nothing and said nothing.
- A key on a line of its own in a tooltip, such as "Bold" and below it "Ctrl+B", is seen. A control that was `unreachable` or `unsure` before can be `other key` now.
- A key in brackets inside other brackets, as in "Bold (the marked text (Ctrl+B))", is seen.
- `--picture` took 45 seconds for a large window with thousands of nested areas. It is below one second now.
- Half a letter in a JSON file, as in `"\ud800\u0041"`, no longer takes the letter behind it along.

Changed on the Windows side. The tests with planted windows passed on Windows on 31 December, but they do not show every one of these cases:

- If another window came to the front while the text and the picture of yours were being read, it got the Tab. The front window is now looked at once more, right before the key.
- `--open` with more than about 25 keys, or `--leave` with more than about 120, ended the program with "stopped answering Windows", although it answered.
- Where only Win32 knows the focus, every Tab counted as one that left it in place. A `trap` could become `unsure` that way.
- If the walk goes on in another window, it checks again whether that window changes by itself.
- A program whose rights Windows does not tell counts as one with higher rights, and the report says so.
- If the first window closed right before its rights were read, the report blamed higher rights. The next window is walked now.
- A program that takes several seconds for each answer about the focus was ended as hanging. Every answer counts as a sign of life now. The same went for a slow window with many child windows and for the search for the button of `--dismiss`. The child windows also fall under the limit of 15 seconds now.
- Two menu entries with the same letter only take turns, and the report names no key for them. With letters other than A to Z, a small and a capital one counted as two, for example in "&Öffnen" and "L&öschen", and the report named a key that does not choose the entry.
- With several screens only the first taskbar was painted over. A clock on another one could look like a change in your window.
- If a dialog lay in front of the window, all other programs with a window on the desktop were asked which keys they take. Only your window is asked now.
- If the window closed while the focus was being looked up and another program had a menu open, the report blamed a menu.
- The report could give your own window as the one that came to the front, if that one was gone again right away.
- If the window closes during the walk, the report says so. Before, it only said that another window came to the front, or that the window could not be read.
- A program could be ended as hanging because two times were read in the wrong order. It needed a very bad moment.
- If a button came up during the walk and one with the same name and size had been seen elsewhere, the two were taken for one. The walk could end too early that way, and the report spoke of a loop that was not there. In a web page it happened with two palettes that both have a button "Orange".
- In a list that makes its rows anew when it scrolls, a button could be taken for the one of the row that stood there before, if every row has the same button. The walk got stuck there.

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
