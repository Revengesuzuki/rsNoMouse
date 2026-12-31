# An example for the Action

These files are in a public repository of their own, [rsNoMouse-example](https://github.com/Revengesuzuki/rsNoMouse-example), and the workflow runs there. The tests of rsNoMouse on Windows use the program from this folder, without the Action. To do the same in a repository of yours:

1. Make a public repository. In a private one the minutes on Windows can cost money.
2. Put `CMakeLists.txt`, `main.cpp` and `accepted.json` into it, and `keyboard.yml` into `.github/workflows`.
3. In `keyboard.yml`, the four lines with `uses: Revengesuzuki/rsNoMouse@v0.4.5` name the version.
4. Start the workflow `keyboard`. It asks for `windows-latest` and nothing else.

The program is one window with two buttons, and with the argument `faults` a third one that Tab leaves out. Expected are:

| Step | Outcome | `result` |
|---|---|---|
| `good` | success | 0 |
| `faults` | failure, with one error annotation for `Button "Forgotten"` | 1 |
| `accepted` | success | 0 |
| `missing`, a program that does not exist | failure, although `unchecked` is `warn` | 3 |

The last step compares all four and is the one that decides. It also looks at the report and at the picture.
