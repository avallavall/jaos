#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Write the comparison's charts and tables from the records in results/.

    python3 bench/compare/report.py          write docs/img/*.svg and the tables
    python3 bench/compare/report.py --check  say which of them are out of date

A table goes between <!-- NAME --> and <!-- /NAME --> in README.md and in
bench/compare/README.md.
"""
import math
import re
import sys
from pathlib import Path

import summarise
import summarise_mip

ROOT = Path(__file__).resolve().parents[2]
RES = ROOT / "bench/compare/results"
IMG = ROOT / "docs/img"
NAME = {"jaos": "JAOS", "highs": "HiGHS", "scip": "SCIP", "clp": "Clp",
        "soplex": "SoPlex", "clarabel": "Clarabel", "ecos": "ECOS"}
THEME = {
    "light": dict(ink="#191919", muted="#59636e", rest="#a9b1ba", me="#257de0",
                  track="#eceff2", axis="#8c959f"),
    "dark": dict(ink="#f0f6fc", muted="#9198a1", rest="#656c76", me="#338ced",
                 track="#212830", axis="#656c76"),
}
FONT = ("-apple-system,BlinkMacSystemFont,'Segoe UI','Noto Sans',Helvetica,"
        "Arial,sans-serif")


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace('"', "&quot;")


class Svg:
    def __init__(self, w, h, title, theme):
        self.c = THEME[theme]
        self.o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" '
                  f'height="{h}" viewBox="0 0 {w} {h}" role="img" '
                  f'font-family="{FONT}"><title>{esc(title)}</title>']

    def text(self, x, y, s, size=13, color="ink", anchor="start", weight=400):
        self.o.append(f'<text x="{x:g}" y="{y:g}" font-size="{size}" '
                      f'fill="{self.c[color]}" text-anchor="{anchor}" '
                      f'font-weight="{weight}">{esc(s)}</text>')

    def bar(self, x, y, w, h, color):
        r = min(4, w / 2)
        self.o.append(f'<path d="M{x:g} {y:g}h{w - r:.1f}a{r:g} {r:g} 0 0 1 '
                      f'{r:g} {r:g}v{h - 2 * r:g}a{r:g} {r:g} 0 0 1 -{r:g} '
                      f'{r:g}h-{w - r:.1f}z" fill="{self.c[color]}"/>')

    def line(self, x1, y1, x2, y2, color, width=1.0, dash=""):
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.o.append(f'<line x1="{x1:.1f}" y1="{y1:g}" x2="{x2:.1f}" '
                      f'y2="{y2:g}" stroke="{self.c[color]}" '
                      f'stroke-width="{width:g}"{d}/>')

    def dot(self, x, y, color):
        self.o.append(f'<circle cx="{x:.1f}" cy="{y:g}" r="4.5" '
                      f'fill="{self.c[color]}" fill-opacity="0.55"/>')

    def done(self):
        return "\n".join(self.o) + "\n</svg>\n"


def mip(name):
    return summarise_mip.summary(RES / name)


def benchmark():
    rows = []
    for line in (RES / "mip-benchmark-240.txt").read_text().splitlines():
        if line and not line.startswith("#"):
            n, threads, solved = line.split("\t")
            rows.append((n, int(threads), int(solved)))
    return rows


def geo(v):
    return math.exp(sum(map(math.log, v)) / len(v))


def sets():
    """(title, what, instances, [(solver, solved)]) of the four panels."""
    n3, s3 = mip("mip-miplib.txt")
    nq, sq = mip("qp-maros-meszaros.txt")
    nc, sc = mip("conic-cblib.txt")
    one = {n: solved for n, threads, solved in benchmark() if threads == 1}
    pick = lambda s, who: [(k, s[k][0]) for k in who if k in s]
    return [
        ("Small MIPs", f"MIPLIB 3, {n3} models, 20 s", n3,
         pick(s3, ("jaos", "highs", "scip"))),
        ("Large MIPs", "MIPLIB 2017 benchmark set, 240 models, 300 s", 240,
         [(k, one[k]) for k in ("jaos", "highs", "scip")]),
        ("Convex QPs", f"Maros-Meszaros, {nq} models, 20 s", nq,
         pick(sq, ("jaos", "highs", "clp"))),
        ("Cone programs", f"CBLIB, {nc} continuous models, 20 s", nc,
         pick(sc, ("jaos", "clarabel", "ecos", "scip"))),
    ]


def solved_chart(theme):
    s = Svg(860, 372, "Models solved within the time limit, JAOS and others, "
            "one thread", theme)
    for k, (title, what, n, rows) in enumerate(sets()):
        x, y = (0, 450)[k % 2], (6, 186)[k // 2]
        s.text(x, y + 14, title, 15, weight=600)
        s.text(x, y + 33, what, 12.5, "muted")
        for i, (who, v) in enumerate(rows):
            t = y + 48 + 28 * i
            me = who == "jaos"
            s.text(x, t + 13, NAME[who], 13, weight=600 if me else 400)
            s.bar(x + 72, t, 270, 18, "track")
            s.bar(x + 72, t, max(270 * v / n, 3), 18, "me" if me else "rest")
            s.text(x + 352, t + 13, f"{v} of {n}", 13,
                   weight=600 if me else 400)
    return s.done()


def lp_rows():
    rec = summarise.read(RES / "P0.txt")
    return [(k, [r for _, r, _ in summarise.ratios(rec, k)])
            for k in ("highs", "clp", "soplex")]


def lp_chart(theme):
    rows = lp_rows()
    top = max(8.0, max(max(r) for _, r in rows))
    low = min(0.25, min(min(r) for _, r in rows))
    a, b = math.floor(math.log2(low)), math.ceil(math.log2(top))
    x0, x1 = 110, 780
    at = lambda v: x0 + (math.log2(v) - a) / (b - a) * (x1 - x0)
    s = Svg(860, 232, "JAOS's time over another solver's, one dot per Netlib "
            "model, log scale", theme)
    s.text(at(1) - 12, 14, "← JAOS faster", 12.5, "muted", "end")
    s.text(at(1) + 12, 14, "JAOS slower →", 12.5, "muted")
    for p in range(a, b + 1):
        v = 2.0 ** p
        s.line(at(v), 26, at(v), 192, "track")
        s.text(at(v), 210, (f"{v:g}" if p >= 0 else f"1/{2 ** -p}") + "×",
               12.5, "muted", "middle")
    s.line(at(1), 22, at(1), 192, "axis", 1.5, "6 4")
    for i, (who, r) in enumerate(rows):
        y = 54 + 52 * i
        s.text(0, y + 1, f"vs {NAME[who]}", 13.5, weight=600)
        s.text(0, y + 18, f"{len(r)} models", 12, "muted")
        for v in sorted(r):
            s.dot(at(v), y, "me")
        g = geo(r)
        s.line(at(g), y - 14, at(g), y + 14, "ink", 2.5)
        s.text(at(g), y + 29, f"mean {g:.2f}×", 12.5, "ink", "middle", 600)
    return s.done()


CHARTS = {"solved": solved_chart, "lp-ratio": lp_chart}


def lp_table():
    o = ["| | " + " | ".join(f"vs {NAME[k]}" for k, _ in lp_rows()) + " |",
         "|---|---|---|---|"]
    rec = summarise.read(RES / "P0.txt")
    cols = [summarise.ratios(rec, k) for k, _ in lp_rows()]
    it = [[p for p in c if p[2]] for c in cols]
    row = lambda h, v: o.append(f"| {h} | " + " | ".join(v) + " |")
    row("time per solve", [f"{geo([p[1] for p in c]):.2f}x" for c in cols])
    row("iterations", [f"{geo([p[2] for p in c]):.2f}x" for c in it])
    row("time per iteration", [
        f"{geo([p[1] for p in c]) / geo([p[2] for p in c]):.2f}x" for c in it])
    row("JAOS faster on", [
        f"{sum(p[1] < 1 for p in c)} of {len(c)}" for c in cols])
    worst = [max(c, key=lambda p: p[1]) for c in cols]
    row("worst instance", [f"`{w[0]}` {w[1]:.1f}x" for w in worst])
    return o


def set_table(files, who):
    o = ["| set | " + " | ".join(NAME[k] for k in who) + " | "
         + " | ".join(f"JAOS / {NAME[k]}" for k in who[1:]) + " |",
         "|---" * (2 * len(who)) + "|"]
    for what, f in files:
        n, s = mip(f)
        cells = [f"{s[k][0]} solved, {s[k][1]:.2f} s" for k in who]
        over = [f"{(s['jaos'][1] + 1) / (s[k][1] + 1):.2f}x" for k in who[1:]]
        o.append(f"| {what}, {n} instances | " + " | ".join(cells + over) + " |")
    return o


ALMOST = ("optimal", "gaplimit", "almostsolved",
          "close_to_optimal_solution_found")


def conic_table():
    f = RES / "conic-cblib.txt"
    limit, got = summarise_mip.read(f)
    _, near = summarise_mip.read(f, 1e-4, ALMOST)
    who = ("jaos", "clarabel", "ecos", "scip")
    n = len(got["jaos"])
    count = lambda g, k: sum(ok and t < limit for ok, t in g[k].values())
    o = ["| | " + " | ".join(NAME[k] for k in who) + " |", "|---|---|---|---|---|",
         f"| within 1e-6 of the optimum, of {n} | "
         + " | ".join(str(count(got, k)) for k in who) + " |",
         "| within 1e-4, answers called almost solved included | "
         + " | ".join(str(count(near, k)) for k in who) + " |"]
    cells = ["1"]
    for k in who[1:]:
        r = [got["jaos"][i][1] / got[k][i][1] for i in got[k]
             if got["jaos"][i][0] and got[k][i][0]
             and min(got["jaos"][i][1], got[k][i][1]) >= summarise.FLOOR]
        cells.append(f"{geo(r):.2f}× over {len(r)}" if len(r) > 2 else "")
    o.append("| JAOS's time over the other's, where both reach 1e-6 | "
             + " | ".join(cells) + " |")
    return o


def readme_table():
    o = ["| Set | Limit | JAOS solves | Others solve | Time, JAOS over the other |",
         "|---|---|---|---|---|"]
    lp = lp_rows()
    rec = summarise.read(RES / "P0.txt")
    right = {k: sum(v[0].endswith("/ok") for (_, s), v in rec.items() if s == k)
             for k in ("jaos", "highs", "clp", "soplex")}
    n = len({i for i, _ in rec})
    o.append(f"| Netlib, {n} LPs | none | {right['jaos']} | "
             + ", ".join(f"{NAME[k]} {right[k]}" for k, _ in lp) + " | "
             + ", ".join(f"{NAME[k]} {geo(r):.2f}×" for k, r in lp) + " |")
    for what, f in (("MIPLIB 3, {} small MIPs", "mip-miplib.txt"),
                    ("MIPLIB 2017, {} MIPs picked for their size", "mip-miplib2017.txt"),
                    ("Maros-Meszaros, {} QPs", "qp-maros-meszaros.txt"),
                    ("CBLIB, {} cone programs", "conic-cblib.txt")):
        n, s = mip(f)
        others = [k for k in ("highs", "clp", "clarabel", "ecos", "scip") if k in s]
        o.append(f"| {what.format(n)} | 20 s | {s['jaos'][0]} | "
                 + ", ".join(f"{NAME[k]} {s[k][0]}" for k in others) + " | "
                 + ", ".join(f"{NAME[k]} "
                             f"{(s['jaos'][1] + 1) / (s[k][1] + 1):.2f}×"
                             for k in others) + " |")
    one = {n: v for n, t, v in benchmark() if t == 1}
    o.insert(5, f"| MIPLIB 2017 benchmark set, 240 MIPs | 300 s | {one['jaos']} | "
             f"HiGHS {one['highs']}, SCIP {one['scip']} | not read |")
    return o


TABLES = {
    "README.md": {"measured": readme_table, "conic": conic_table},
    "bench/compare/README.md": {
        "lp": lp_table,
        "mip": lambda: set_table((("MIPLIB 3", "mip-miplib.txt"),
                                  ("MIPLIB 2017", "mip-miplib2017.txt")),
                                 ("jaos", "highs", "scip")),
        "qp": lambda: set_table((("Maros-Meszaros", "qp-maros-meszaros.txt"),),
                                ("jaos", "highs", "clp")),
        "conic": conic_table,
    },
}


def main():
    want = {}
    for name, draw in CHARTS.items():
        for theme in THEME:
            want[IMG / f"{name}-{theme}.svg"] = draw(theme)
    for f, tables in TABLES.items():
        text = (ROOT / f).read_text(encoding="utf-8")
        for name, rows in tables.items():
            text, n = re.subn(
                rf"(<!-- {name} -->\n).*?(<!-- /{name} -->)",
                lambda m: m.group(1) + "\n".join(rows()) + "\n" + m.group(2),
                text, flags=re.S)
            if n != 1:
                sys.exit(f"report.py: {f} has {n} tables named {name}")
        want[ROOT / f] = text
    stale = [p for p, t in want.items()
             if not p.exists() or p.read_text(encoding="utf-8") != t]
    if "--check" in sys.argv[1:]:
        for p in stale:
            print(f"report.py: {p.relative_to(ROOT)} is not what "
                  "bench/compare/results/ gives: run make compare-report")
        return 1 if stale else 0
    IMG.mkdir(parents=True, exist_ok=True)
    for p in stale:
        p.write_text(want[p], encoding="utf-8", newline="\n")
        print(f"wrote {p.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
