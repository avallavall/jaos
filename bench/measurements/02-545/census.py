# SPDX-License-Identifier: Apache-2.0
"""Which models of a set the MIP presolve takes a column of no cost out of.

    python3 census.py BASE NEW DIR [LIST]

Runs every model of DIR (or those LIST names), smallest first, two at a time,
with both binaries, reads the `MIP presolve:` lines of each summary log and
kills the solve once the presolve is over. Prints a line for each model where
NEW takes out a column of no cost that sits in one row: how many, the columns
each binary fixes, and the size each binary leaves.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor


def run(jaos, path):
    p = subprocess.Popen([jaos, "solve", path, "--threads", "1",
                          "--time-limit", "300", "--log", "summary"],
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True)
    out = []
    for line in p.stdout:
        if line.startswith("MIP presolve:"):
            out.append(line.strip()[14:])
        elif re.match(r"(coefficient tight|branch and bound|clique table|root|status)",
                      line):
            break
    p.kill()
    p.wait()
    return out


def left(lines):
    for x in lines:
        m = re.search(r"(\d+) rows and (\d+) columns left", x)
        if m:
            return int(m.group(1)), int(m.group(2))
    return None


def number(lines, pattern):
    for x in lines:
        m = re.search(pattern, x)
        if m:
            return int(m.group(1))
    return 0


def main():
    base, new, folder = sys.argv[1], sys.argv[2], sys.argv[3]
    names = None
    if len(sys.argv) > 4:
        names = {x.split()[0] for x in open(sys.argv[4]) if x.strip()}
    paths = sorted((os.path.join(folder, f) for f in os.listdir(folder)
                    if f.endswith(".mps") and
                    (names is None or f[:-4] in names)), key=os.path.getsize)
    print("# the models of the set where the MIP presolve takes out a "
          "column of no cost that sits in one row (census.py)")
    print("# name taken fixed before -> after | left before -> after "
          "(rows x columns)")

    def both(path):
        return path, run(base, path), run(new, path)

    with ThreadPoolExecutor(max_workers=2) as pool:
        for path, a, b in pool.map(both, paths):
            name = os.path.basename(path)[:-4]
            taken = number(b, r"(\d+) columns of no cost")
            if taken == 0:
                continue
            fa = number(a, r"(\d+) fixed,")
            fb = number(b, r"(\d+) fixed,")
            print(f"{name:34s} {taken:7d} {fa:7d} -> {fb:7d} | "
                  f"{left(a)} -> {left(b)}", flush=True)


if __name__ == "__main__":
    main()
