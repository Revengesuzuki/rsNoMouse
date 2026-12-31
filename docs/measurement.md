# Measuring wrong alarms again, a plan that was dropped

Dropped on 1 January 2027. The owner had not agreed to the run by then, and that was the last day for it, see the end of this page. No program was walked for it, neither for the small run nor for the measurement, so nobody knows how often rsNoMouse is wrong on programs that it was not made with. The README keeps its numbers. The plan below is as it was written and stays here because `tests/measure.py` counts by it.

The numbers in the README come from the programs that the rules were made with. This measurement takes programs that nobody has looked at, and one version that does not change until every finding is counted. It starts only when the owner has agreed to the run.

The question: how often does a build fail although nothing is wrong with the window? "Unreachable" is too rare for a rate of its own. It did not come up in 43 windows of a random draw.

Which programs:

1. The start is the public package list as it was on 25 December 2026, 21:16 UTC. A script keeps open-source programs with a start menu entry that come as one zip, 7z or exe from a GitHub release, without an installer, and are below 150 MB.
2. Browsers, network clients, system tools, games and the like go out by words in their description. The words were fixed before the shuffle, nothing is struck by hand.
3. Programs that were walked before go out. 184 are known from the saved walks. The lists of the first runs were not kept, so a few may slip through.
4. One program per GitHub owner, or one author could decide the result.
5. The rest is sorted by address and shuffled with the seed 20270104. That leaves 272. The SHA-256 of the shuffled addresses, one per line, is `55cd8bad7677e449d264d99eef5831dbc30eb313a10f781bfae3d19d90f9aeec`. The names stay out.

First a small run with 0.4.3, from its tag if `main` has moved on, and the first 12 programs of the list, to see whether the way of counting works. It is ready and has not been started, the owner has not agreed to it yet. About five minutes for the tests and four to five for the programs, with a limit of eight. Some six windows with exit code 0 or 1 are to be expected, which is too few for a rate, so the README gets no number from it. The measurement takes the 56 programs after these 12.

How it runs:

- One run with 0.4.4, the next 56 programs, the first window of each program, `--wait 8000`, no other option. No second try and no replacement: what does not download or shows no window is counted as that.
- In the last run of this kind 40 programs took 15 minutes, and 21 of them ended with exit code 0 or 1. 56 programs should take about 21 minutes and give about 29 such windows. With the tests that is about 26 minutes.

How it is counted:

- `tests/measure.py form` writes a line for every fault, `tests/measure.py count` counts the filled form and says which row of the table below holds. It refuses a form with a fault missing, there twice, or without an answer and a proof. The form holds names out of other programs and stays out of this repository.
- Every fault is looked up in the source code of the walked version. It is wrong if the control can be reached with the keyboard after all, or if a screen reader gets a name for it.
- What cannot be decided counts as wrong in the main number and is listed on its own.
- The main number is the share of windows with exit code 0 or 1 in which at least one fault is wrong. Twenty nameless buttons in one window count once.
- Next to it: right and wrong for each verdict, by finding and by program, and how many windows ended as "not checked".

The form, for each fault:

1. Version: which tag or commit is the walked file from?
2. Place: which file and line makes the control?
3. "Unreachable": who takes the Tab stop away, the program or the toolkit? Is there an access key, a shortcut, a menu entry with the same command, or a key handler in the control, its parents or the window?
4. "Trap": what does the control do with Tab? Does another key lead out, and does the program say so?
5. "No name": is there a name, a label tied to the control, or a text that the toolkit hands out as the name?
6. State: was the control in a state that a person would meet, or only half set up at the start?
7. Answer: `right`, `wrong` or `open`.
8. Proof: file and line, and one sentence. For `open`, what is missing.

The answer comes from the source code, not from the reason in the report. After the last line ten answers, chosen by lot with the seed 20270104, are looked up once more without the first answer in sight. If two or more differ, all of them are done again.

`measure.py` was tried on the 371 saved walks with made-up answers. Walks, exit codes and faults were counted a second time from the text report, and all numbers agreed. That last run had 48 faults in 40 walks, so 56 programs should give about 70 to look up.

What the result means:

| Wrong windows | Consequence |
|---|---|
| none in 29 or more | the README may say "fewer than 1 in 10" (95% upper bound 9.8%) |
| at most 1 in 10, or none in fewer than 29 | goal met, the README prints the counts and no rate |
| more than 1 in 10 | goal missed, the README says so at the top, and the weak toolkit goes to "unsure" or "not checked" |

With fewer than 10 "unreachable" from 5 programs the README keeps saying that they are too few. Programs picked for their source code are never mixed in. Rules that come out of this run are checked with its saved walks, but the measured number stays the one of the version that was measured. There is no second draw.

Dates: the small run as soon as it is allowed, the measurement and the look at every fault by 1 January, because nothing new starts after that. If the run is not allowed by then, it is dropped and the README stays as it is.
