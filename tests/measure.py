#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Counts wrong alarms in saved walks. How it is meant is in docs/measurement.md.

  measure.py form  rsnomouse walks form.csv        writes one line for every fault, to be filled in by hand
  measure.py count rsnomouse walks form.csv 56     counts the filled form, 56 is the number of programs that were drawn

"walks" is the folder with P01-1.json and so on. The form holds names out of other people's programs, so it stays out
of the repository.
"""
import csv
import json
import math
import pathlib
import re
import subprocess
import sys

COLUMNS = ["walk", "line", "verdict", "what", "where", "why", "answer", "proof"]
FAULTS = ["unreachable", "trap", "no name", "no focus sign"]
ANSWERS = ["right", "wrong", "open"]


def judge(tool, folder):
    """The report of every saved walk, by the name of its file."""
    reports = {}
    for path in sorted(pathlib.Path(folder).glob("P*-*.json")):
        if not re.fullmatch(r"P\d+-\d+", path.stem):
            continue
        run = subprocess.run([tool, "--replay", str(path), "--json", "-"], capture_output=True)
        if run.returncode not in (0, 1, 2):
            sys.exit(f"{path.name}: {run.stderr.decode('utf-8', 'replace').strip()}")
        reports[path.stem] = json.loads(run.stdout)
    return reports


def faults(reports):
    for walk, report in reports.items():
        found = [f for f in report["findings"] if f["verdict"] in FAULTS]
        for line, fault in enumerate(found, 1):
            yield {"walk": walk, "line": str(line), "answer": "", "proof": "", **{k: fault[k] for k in ("verdict", "what", "where", "why")}}


def write_form(reports, path):
    if pathlib.Path(path).exists():
        sys.exit(f"{path} is there already, and somebody may have filled it in")
    with open(path, "w", newline="", encoding="utf-8-sig") as file:
        out = csv.DictWriter(file, COLUMNS)
        out.writeheader()
        out.writerows(faults(reports))


def read_form(reports, path):
    """The answers, checked against the walks: every fault once, nothing else, and a proof for each."""
    with open(path, newline="", encoding="utf-8-sig") as file:
        # Excel separates with semicolons where the comma is for decimals.
        head = file.readline()
        file.seek(0)
        rows = list(csv.DictReader(file, delimiter=";" if ";" in head else ","))
    if rows and set(COLUMNS) - set(rows[0]):
        sys.exit(f"{path}: columns are missing: {', '.join(sorted(set(COLUMNS) - set(rows[0])))}")
    given, wrong = {}, []
    for number, row in enumerate(rows, 2):
        key = (row["walk"], row["line"], row["verdict"], row["what"])
        row["answer"] = (row["answer"] or "").strip().lower()
        if row["answer"] not in ANSWERS:
            wrong.append(f"line {number}: the answer must be right, wrong or open")
        elif not (row["proof"] or "").strip():
            wrong.append(f"line {number}: the proof is missing")
        if key in given:
            wrong.append(f"line {number}: this fault is there twice")
        given[key] = row
    wanted = {(f["walk"], f["line"], f["verdict"], f["what"]) for f in faults(reports)}
    wrong += [f"not in the form: {k[0]} line {k[1]}" for k in sorted(wanted - set(given))]
    wrong += [f"not in the walks: {k[0]} line {k[1]}" for k in sorted(set(given) - wanted)]
    if wrong:
        sys.exit("\n".join([f"{path}:"] + wrong[:20] + ([f"and {len(wrong) - 20} more"] if len(wrong) > 20 else [])))
    return list(given.values())


def upper_bound(hits, n):
    """The highest share that still gives so few hits in one of 20 tries (Clopper and Pearson, one side)."""
    if n == 0 or hits >= n:
        return 1.0
    low, high = hits / n, 1.0
    for _ in range(60):
        p = (low + high) / 2
        if sum(math.comb(n, k) * p**k * (1 - p) ** (n - k) for k in range(hits + 1)) > 0.05:
            low = p
        else:
            high = p
    return high


def outcome(bad, windows):
    if windows == 0:
        return "no window was judged, so there is no result"
    if bad * 10 > windows:
        return "goal missed, the README says so at the top"
    if bad == 0 and windows >= 29:
        return "goal met, the README may say fewer than 1 in 10"
    return "goal met, the README prints the counts and no rate"


def count(reports, rows, programs):
    walked = {walk.split("-")[0] for walk in reports}
    if len(walked) != len(reports):
        sys.exit("a program was walked twice, one window of each is counted")
    if programs < len(reports):
        sys.exit(f"{len(reports)} walks, but only {programs} programs were drawn")
    ends = [report["exit"] for report in reports.values()]
    judged = ends.count(0) + ends.count(1)
    # A missing focus sign is a warning, so a window with one can still end with 2. It is counted below, not here.
    bad = {row["walk"] for row in rows if row["answer"] != "right" and reports[row["walk"]]["exit"] != 2}
    all_bad = {walk for walk in bad if all(row["answer"] != "right" for row in rows if row["walk"] == walk)}
    print(f"programs drawn           {programs}")
    print(f"no walk was saved        {programs - len(reports)}")
    print(f"not checked (exit 2)     {ends.count(2)}")
    print(f"no fault (exit 0)        {ends.count(0)}")
    print(f"with a fault (exit 1)    {ends.count(1)}")
    print(f"\nwindows with a wrong fault: {len(bad)} of {judged}, 95% upper bound {upper_bound(len(bad), judged) * 100:.1f}%")
    print(f"of these with nothing right in them: {len(all_bad)}")
    print("\nverdict       faults  right  wrong  open  programs")
    for verdict in FAULTS:
        mine = [row for row in rows if row["verdict"] == verdict]
        n = [sum(row["answer"] == a for row in mine) for a in ANSWERS]
        print(f"{verdict:<13} {len(mine):>6} {n[0]:>6} {n[1]:>6} {n[2]:>5} {len({row['walk'] for row in mine}):>9}")
    print(f"\n{outcome(len(bad), judged)}")


def main(args):
    if len(args) == 4 and args[0] == "form":
        write_form(judge(args[1], args[2]), args[3])
    elif len(args) == 5 and args[0] == "count" and args[4].isdecimal():
        reports = judge(args[1], args[2])
        count(reports, read_form(reports, args[3]), int(args[4]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
