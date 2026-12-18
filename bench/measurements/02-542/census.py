# SPDX-License-Identifier: Apache-2.0
"""Which models the MIP presolve of one build changes against another.

    python3 census.py BASE NEW DIR

Runs every model of DIR, smallest first, two at a time, with both binaries.
Reads the `MIP presolve:` lines of each summary log and kills the solve once
the presolve is over. Prints a line for each model whose lines differ: the
columns fixed and the rows dropped by both, the coefficients NEW lowers and the
rows it adds, and the size it leaves.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor


def run(jaos, path):
    p = subprocess.Popen([jaos, "solve", path, "--threads", "1",
                          "--time-limit", "150", "--log", "summary"],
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
    return [x for x in out if "mirrored" not in x]


def counts(lines):
    if lines and "substituted" in lines[0]:
        return [int(x) for x in re.findall(r"\d+", lines[0])]
    return [0] * 7


def main():
    base, new, folder = sys.argv[1:4]
    names = sorted((f for f in os.listdir(folder) if f.endswith(".mps")),
                   key=lambda f: os.path.getsize(os.path.join(folder, f)))

    def one(f):
        path = os.path.join(folder, f)
        return f[:-4], run(base, path), run(new, path)

    with ThreadPoolExecutor(2) as pool:
        for name, a, b in pool.map(one, names):
            if a == b:
                continue
            x, y = counts(a), counts(b)
            extra = [line for line in b if "lowered" in line]
            e = [int(v) for v in re.findall(r"\d+", extra[0])] if extra else [0, 0]
            print(f"{name:34s} fixed {x[1]}->{y[1]} rows dropped {x[3]}->{y[3]} "
                  f"lowered {e[0]} added {e[1]} | left {y[5]} x {y[6]}",
                  flush=True)
    print("census done")


if __name__ == "__main__":
    main()
