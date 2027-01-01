# An example for the Action

These files are in a public repository of their own, [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example), and the workflow runs there. The tests of rsNoMouse on Windows use the program from this folder, without the Action. To do the same in a repository of yours:

1. Make a public repository. In a private one the minutes on Windows can cost money.
2. Put `CMakeLists.txt`, `main.cpp`, `accepted.json` and `windows.json` into it, and `keyboard.yml` into `.github/workflows`.
3. In `keyboard.yml`, the seven lines with `uses: Revengesuzuki/rsNoMouse@v3.1.0` name the version.
4. Start the workflow `keyboard`. It asks for `windows-latest` and nothing else.

The program is one window with two buttons, and with the argument `faults` a third one that Tab leaves out. With `plain` the third one gets the focus and does not show it. Expected are:

| Step | Outcome | `result` |
|---|---|---|
| `good` | success | 0 |
| `faults`, with `strict` | failure, with one error annotation for `Button "Forgotten"` | 1 |
| `plain`, with `strict` | failure, with one error annotation for `Button "Export"` | 1 |
| `warned`, the same without `strict` | success, with one warning for it | 0 |
| `accepted` | success | 0 |
| `missing`, a program that does not exist | failure, although `unchecked` is `warn` | 3 |
| `several`, the window without and with `faults` in one step, with `strict` | failure, with the same annotation, one report and two pictures | 1 |

The last step compares all seven and is the one that decides. It also looks at the reports and at the pictures.
