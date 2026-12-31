# An example for the Action

This folder is meant for a public repository of its own. The workflow has not been run yet. The program has, without the Action, in the tests of rsNoMouse on Windows. The Action has only been tried from inside rsNoMouse, and there it is used by its path, not by its name and version.

1. Make a public repository. In a private one the minutes on Windows can cost money.
2. Put `CMakeLists.txt`, `main.cpp` and `accepted.json` into it, and `keyboard.yml` into `.github/workflows`.
3. In `keyboard.yml`, the four lines with `uses: Revengesuzuki/rsNoMouse@v3.0.0` name the version. To try it before the release, put the name of a branch or a commit there.
4. Start the workflow `keyboard`. It asks for `windows-latest` and nothing else.

The program is one window with two buttons, and with the argument `faults` a third one that Tab leaves out. Expected are:

| Step | Outcome | `result` |
|---|---|---|
| `good` | success | 0 |
| `faults` | failure, with one error annotation for `Button "Forgotten"` | 1 |
| `accepted` | success | 0 |
| `missing`, a program that does not exist | failure, although `unchecked` is `warn` | 3 |

The last step compares all four and is the one that decides. It also looks at the report and at the picture.
