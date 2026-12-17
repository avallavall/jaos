# SPDX-License-Identifier: Apache-2.0
"""Set a reading of the 240 beside an older one and beside what others solve.

    python3 compare.py NEW OLD [--factor F]

NEW and OLD are records of 02-491's run.sh. Prints for each the solved, the
runs still at the root and those with no incumbent; what NEW gained and lost;
then the instances that Mittelmann's serial HiGHS or SCIP solves inside the
limit divided by F and NEW does not, by how NEW ended on them, each with the
faster of the two's seconds and NEW's nodes.
"""
import argparse
import collections
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "02-491"))
sys.dont_write_bytecode = True
import summarise as S  # noqa: E402


def root(r):
    return S.norm(r["status"]) == "time_limit" and r["nodes"] in ("", "0", "1")


def bare(r):
    return S.norm(r["status"]) == "time_limit" and not r["objective"]


def ending(r):
    if root(r):
        return "at the root"
    if not r["objective"]:
        return "in the tree, no incumbent"
    a, b = float(r["objective"]), float(r["reference"])
    gap = abs(a - b) / max(abs(a), abs(b), 1e-9)
    if gap <= 1e-6:
        return "holds the optimum, no proof"
    return "incumbent within 1%" if gap <= 1e-2 else "incumbent farther"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("new")
    ap.add_argument("old")
    ap.add_argument("--factor", type=float, default=0.995)
    a = ap.parse_args()
    limit, new = S.read_records([a.new])
    _, old = S.read_records([a.old])
    new, old = new["jaos"], old["jaos"]
    done = {}
    for label, rows in (("new", new), ("old", old)):
        done[label] = {n for n in rows
                       if S.solved(rows[n], limit, "miplib", False)}
        print(f"{label}: solved {len(done[label])}, at the root "
              f"{sum(map(root, rows.values()))}, no incumbent "
              f"{sum(map(bare, rows.values()))}")
    print("gained:", *sorted(done["new"] - done["old"]))
    print("lost:", *sorted(done["old"] - done["new"]))
    print("at the root now and not before:",
          *sorted(n for n in new if root(new[n]) and not root(old[n])))
    print("incumbent before and none now:",
          *sorted(n for n in new if bare(new[n]) and old[n]["objective"]))

    table = S.read_mittelmann(HERE.parent / "02-491" / "mittelmann")
    secs = {s: {n: t for n, (t, ok) in table[s].items()
                if ok and n in new and t <= limit / a.factor}
            for s in ("highs", "scip")}
    either = set(secs["highs"]) | set(secs["scip"])
    print(f"\nHiGHS solves {len(secs['highs'])}, SCIP {len(secs['scip'])}, "
          f"either {len(either)}; new alone:",
          *sorted(done["new"] - either))
    ends = collections.defaultdict(list)
    for n in either - done["new"]:
        t = min(secs[s][n] for s in secs if n in secs[s])
        ends[ending(new[n])].append((t, n, new[n]["nodes"]))
    print(f"either and not new: {sum(map(len, ends.values()))}, "
          f"{sum(t <= 60 for v in ends.values() for t, _, _ in v)} of them "
          f"in 60 s")
    for what, v in sorted(ends.items(), key=lambda e: -len(e[1])):
        print(f"\n{what}: {len(v)}")
        for t, n, nodes in sorted(v):
            print(f"  {n:24s} {t:5.0f} s  {nodes} nodes")


if __name__ == "__main__":
    main()
