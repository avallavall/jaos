# SPDX-License-Identifier: Apache-2.0
"""Random small models whose rows hold binaries that exclude each other.

    python3 packfuzz.py JAOS FIRST LAST [DIR]

Each seed writes one model: routes with time windows, machines with big-M
orders, knapsacks over choice groups, or continuous columns with several
bounds forced by the same binaries. Each is solved with the MIP presolve and
without it, and the two must agree on the status and the objective; the point
of the first is judged by `jaos check`. Prints the seeds that differ and a
count of how many the presolve changed.
"""
import random
import subprocess
import sys
from pathlib import Path


def write(path, cost, rows, lo, hi, whole):
    out = ["NAME x", "ROWS", " N obj"]
    out += [f" {s} r{i}" for i, (s, _, _) in enumerate(rows)]
    out.append("COLUMNS")
    for kind in (True, False):
        if kind:
            out.append(" M1 'MARKER' 'INTORG'")
        for j in range(len(cost)):
            if whole[j] != kind:
                continue
            out.append(f" x{j} obj {cost[j]!r}")
            out += [f" x{j} r{i} {c[j]!r}"
                    for i, (_, c, _) in enumerate(rows) if c.get(j)]
        if kind:
            out.append(" M2 'MARKER' 'INTEND'")
    out.append("RHS")
    out += [f" RHS r{i} {b!r}" for i, (_, _, b) in enumerate(rows) if b]
    out.append("BOUNDS")
    for j in range(len(cost)):
        if lo[j] is None:
            out.append(f" MI B x{j}")
        else:
            out.append(f" LO B x{j} {lo[j]!r}")
        if hi[j] is not None:
            out.append(f" UP B x{j} {hi[j]!r}")
    out.append("ENDATA")
    path.write_text("\n".join(out) + "\n")


class Model:
    def __init__(self):
        self.cost, self.lo, self.hi, self.whole, self.rows = [], [], [], [], []

    def col(self, cost=0, lo=0, hi=1, whole=True):
        self.cost.append(cost)
        self.lo.append(lo)
        self.hi.append(hi)
        self.whole.append(whole)
        return len(self.cost) - 1

    def row(self, sense, coefs, b):
        c = {}
        for j, v in coefs:
            c[j] = c.get(j, 0) + v
        self.rows.append((sense, {j: v for j, v in c.items() if v}, b))


def routes(rng, m):
    n, depots = rng.randint(3, 5), rng.randint(1, 3)
    size = n + depots
    win = [(a := rng.randint(0, 40), a + rng.randint(3, 25)) for _ in range(n)]
    x = {(i, j): m.col(rng.randint(1, 60) if i != j else rng.randint(20, 90))
         for i in range(size) for j in range(size)}
    for i in range(size):
        m.row("E", [(x[i, j], 1) for j in range(size)], 1)
        m.row("E", [(x[j, i], 1) for j in range(size)], 1)
    t = [m.col(rng.choice((0, 0, 0, 1, -1)), *w, False) for w in win]
    big = rng.choice((60, 100, 400))
    for i in range(n):
        for j in range(n):
            if i == j:
                continue
            a = rng.randint(1, 30)
            own = rng.choice((0, a, a))
            scale = rng.choice((1, 1, 0.5, -1))
            c = [(x[depots + i, depots + i], own), (x[depots + i, depots + j], -big),
                 (t[i], -1), (t[j], 1)]
            m.row("G" if scale > 0 else "L", [(k, v * scale) for k, v in c],
                  (a - big) * scale)


def machines(rng, m):
    n, k = rng.randint(3, 5), rng.randint(2, 3)
    s = [m.col(0, a := rng.randint(0, 10), a + rng.randint(5, 30), False)
         for _ in range(n)]
    on = [[m.col(rng.randint(0, 20)) for _ in range(k)] for _ in range(n)]
    for i in range(n):
        m.row("E", [(v, 1) for v in on[i]], 1)
    for i in range(n):
        for j in range(i + 1, n):
            y, z = m.col(), m.col()
            m.row("L", [(y, 1), (z, 1)], 1)
            for q in range(k):
                m.row("G", [(y, 1), (z, 1), (on[i][q], -1), (on[j][q], -1)], -1)
            for a, b, w in ((i, j, y), (j, i, z)):
                p = [rng.randint(2, 12) for _ in range(k)]
                m.row("G", [(s[b], 1), (s[a], -1), (w, -80)]
                      + [(on[a][q], -p[q]) for q in range(k)], -80)
    end = m.col(rng.randint(1, 3), 0, None, False)
    for i in range(n):
        m.row("G", [(end, 1), (s[i], -1)]
              + [(v, -rng.randint(1, 12)) for v in on[i]], 0)


def choices(rng, m):
    groups = [[m.col(rng.randint(-40, 10)) for _ in range(rng.randint(2, 5))]
              for _ in range(rng.randint(2, 5))]
    for g in groups:
        w = rng.choice((1, 1, 3))
        m.row(rng.choice("LLE"), [(v, w) for v in g], w)
    loose = [m.col(rng.randint(-20, 20), 0, rng.randint(1, 4)) for _ in range(2)]
    for _ in range(rng.randint(1, 5)):
        c = [(v, rng.choice((0, 1, 1)) * rng.randint(-25, 40))
             for g in groups for v in g] + [(v, rng.randint(-5, 9)) for v in loose]
        most = sum(max(0, v) for _, v in c)
        m.row(rng.choice("LLG"), c, rng.randint(-10, max(1, most // 2)))


def bounds(rng, m):
    groups = [[m.col(rng.randint(-30, 20)) for _ in range(rng.randint(1, 4))]
              for _ in range(rng.randint(2, 4))]
    for g in groups:
        if len(g) > 1:
            m.row("L", [(v, 1) for v in g], 1)
    every = [v for g in groups for v in g]
    for _ in range(rng.randint(1, 3)):
        hi = rng.randint(10, 40)
        c = m.col(rng.randint(-3, 3), rng.choice((0, 0, -5)),
                  rng.choice((hi, hi, None)), False)
        if m.hi[c] is None:
            m.cost[c] = abs(m.cost[c])
        for _ in range(rng.randint(2, 8)):
            v, e = rng.choice(every), rng.randint(0, hi)
            f = rng.choice((1, 1, 2.5, -1))
            extra = [(rng.choice(every), rng.randint(-6, 6))]
            if rng.random() < 0.4:
                m.row("L" if f > 0 else "G", [(c, f), (v, -(hi - e) * f)],
                      (e + rng.randint(0, 6)) * f)
            elif rng.random() < 0.5:
                m.row("G" if f > 0 else "L",
                      [(c, f), (v, -e * f)] + [(j, q * f) for j, q in extra], 0)
            else:
                m.row("L" if f > 0 else "G",
                      [(c, f), (v, (hi - e) * f)] + [(j, q * f) for j, q in extra],
                      hi * f)


def solve(jaos, path, *more):
    p = subprocess.run([jaos, "solve", str(path), "--threads", "1",
                        "--time-limit", "20", *more], capture_output=True, text=True)
    d = dict(line.split()[:2] for line in p.stdout.splitlines() if " " in line)
    return d.get("status", p.stderr.strip()), d.get("objective")


def main():
    jaos, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    where = Path(sys.argv[4] if len(sys.argv) > 4 else "packfuzz-tmp")
    where.mkdir(exist_ok=True)
    bad = cut = ends = 0
    for seed in range(first, last + 1):
        rng = random.Random(seed)
        m = Model()
        rng.choice((routes, machines, choices, bounds))(rng, m)
        f = where / f"m{first}.mps"
        write(f, m.cost, m.rows, m.lo, m.hi, m.whole)
        sol = where / f"m{first}.sol"
        sol.unlink(missing_ok=True)
        a = solve(jaos, f, "--solution", str(sol))
        b = solve(jaos, f, "--no-mip-presolve")
        same = a[0] == b[0] and (a[1] is None) == (b[1] is None)
        if same and a[1] is not None:
            u, v = float(a[1]), float(b[1])
            same = abs(u - v) <= 1e-6 * max(1.0, abs(v))
            same &= subprocess.run([jaos, "check", str(f), str(sol)],
                                   capture_output=True).returncode == 0
        ends += a[0] in ("optimal", "infeasible")
        log = subprocess.run([jaos, "solve", str(f), "--threads", "1", "--log",
                              "summary", "--node-limit", "1"],
                             capture_output=True, text=True).stderr
        cut += "coefficients lowered next to" in log
        if not same:
            bad += 1
            print(f"seed {seed}: {a} against {b}", flush=True)
            f.replace(where / f"bad{seed}.mps")
    print(f"{last - first + 1} models, {ends} ended, {cut} with a lowered "
          f"coefficient or a new row, {bad} differ")


if __name__ == "__main__":
    main()
