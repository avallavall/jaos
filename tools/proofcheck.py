#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a JAOS proof file against an MPS file, with no JAOS code.

    python3 tools/proofcheck.py MODEL.mps[.gz] PROOF[.gz]

It reads the model itself, keeps every number as a Fraction, and follows
docs/format-support.md: "The proof file" for a linear or convex quadratic
program, "Proofs of bounds" for a conic one, "Tree proof files" for a
MIP. It prints one line, and exits 0 when
the proof holds, 1 when it does not and 2 when a file cannot be read.
"""
import gzip
import itertools
import math
import operator
import sys
from fractions import Fraction

INF = float("inf")
HULL_COLS, HULL_POINTS = 64, 1 << 20


class Broken(Exception):
    pass


def opened(path):
    with open(path, "rb") as f:
        raw = f.read()
    if raw[:2] == b"\x1f\x8b":
        raw = gzip.decompress(raw)
    return raw.decode("utf-8", "surrogateescape").splitlines()


class Model:
    def __init__(self):
        self.sense = "min"
        self.cols, self.rows = [], []
        self.col_at, self.row_at = {}, {}
        self.kind, self.rhs, self.range = [], {}, {}
        self.cost, self.offset = {}, 0.0
        self.entries = []
        self.lo, self.hi, self.integer, self.semi = [], [], [], []
        self.sos, self.indicator = [], {}
        self.quad, self.row_quad, self.cones = {}, {}, []


def fields(line):
    return line.split()


def read_mps(path):
    m = Model()
    section, objective, integer = None, None, False
    bounded = set()
    free_rows = set()
    for line in opened(path):
        if not line.strip() or line.startswith("*"):
            continue
        if not line[0].isspace():
            parts = fields(line)
            section = parts[0].upper()
            if section == "QCMATRIX":
                curved = m.row_quad.setdefault(m.row_at[parts[1]], {})
            if section == "CSECTION":
                m.cones.append((parts[-1].upper(), []))
            if section == "OBJSENSE" and len(parts) > 1:
                m.sense = "max" if parts[1].upper().startswith("MAX") else "min"
            if section == "ENDATA":
                break
            continue
        p = fields(line)
        if section == "OBJSENSE":
            m.sense = "max" if p[0].upper().startswith("MAX") else "min"
        elif section == "ROWS":
            t, name = p[0].upper(), p[1]
            if t == "N":
                if objective is None:
                    objective = name
                else:
                    free_rows.add(name)
                    m.row_at[name] = len(m.rows)
                    m.rows.append(name)
                    m.kind.append("N")
                    m.entries.append({})
            else:
                m.row_at[name] = len(m.rows)
                m.rows.append(name)
                m.kind.append(t)
                m.entries.append({})
        elif section == "COLUMNS":
            if len(p) >= 3 and p[1].strip("'") == "MARKER":
                integer = p[2].strip("'") == "INTORG"
                continue
            name = p[0]
            if name not in m.col_at:
                m.col_at[name] = len(m.cols)
                m.cols.append(name)
                m.lo.append(0.0)
                m.hi.append(1.0 if integer else INF)
                m.integer.append(integer)
                m.semi.append(False)
            j = m.col_at[name]
            for k in range(1, len(p) - 1, 2):
                v = float(p[k + 1])
                if p[k] == objective:
                    m.cost[j] = v
                elif v != 0.0:
                    m.entries[m.row_at[p[k]]][j] = v
        elif section == "RHS":
            q = p[1:] if len(p) % 2 == 1 else p
            for k in range(0, len(q) - 1, 2):
                if q[k] == objective:
                    m.offset = -float(q[k + 1])
                else:
                    m.rhs[m.row_at[q[k]]] = float(q[k + 1])
        elif section == "RANGES":
            q = p[1:] if len(p) % 2 == 1 else p
            for k in range(0, len(q) - 1, 2):
                m.range[m.row_at[q[k]]] = float(q[k + 1])
        elif section == "BOUNDS":
            t = p[0].upper()
            bare = t in ("FR", "MI", "PL", "BV")
            q = p[1:]
            name = q[0] if len(q) == 1 or (bare and q[0] in m.col_at and
                                           len(q) < 2) else q[1]
            if not bare and len(q) == 2:
                name = q[0]
            j = m.col_at[name]
            v = None if bare else float(q[-1])
            first = j not in bounded
            bounded.add(j)
            if m.integer[j] and first and m.hi[j] == 1.0 and t in ("LO", "LI"):
                m.hi[j] = INF
            if t in ("UP", "UI", "SC", "SI"):
                if v < 0.0 and m.lo[j] == 0.0 and t in ("UP", "UI"):
                    m.lo[j] = -INF
                m.hi[j] = v if v < 1e30 else INF
                if t in ("SC", "SI"):
                    m.semi[j] = True
                if t in ("UI", "SI"):
                    m.integer[j] = True
            elif t in ("LO", "LI"):
                m.lo[j] = v if v > -1e30 else -INF
                if t == "LI":
                    m.integer[j] = True
            elif t == "FX":
                m.lo[j] = m.hi[j] = v
            elif t == "FR":
                m.lo[j], m.hi[j] = -INF, INF
            elif t == "MI":
                m.lo[j] = -INF
            elif t == "PL":
                m.hi[j] = INF
            elif t == "BV":
                m.lo[j], m.hi[j], m.integer[j] = 0.0, 1.0, True
            else:
                raise ValueError("bound type " + t)
        elif section in ("SOS", "SOS1", "SOS2"):
            if p[0].upper() in ("S1", "S2"):
                m.sos.append((int(p[0][1]), []))
            else:
                m.sos[-1][1].append((float(p[-1]), m.col_at[p[-2]]))
        elif section == "QCMATRIX":
            i, j, v = m.col_at[p[0]], m.col_at[p[1]], 2.0 * float(p[2])
            curved.setdefault(i, {})[j] = v
            curved.setdefault(j, {})[i] = v
        elif section == "CSECTION":
            m.cones[-1][1].append(m.col_at[p[0]])
        elif section in ("QUADOBJ", "QMATRIX", "QSECTION"):
            i, j, v = m.col_at[p[0]], m.col_at[p[1]], float(p[2])
            m.quad.setdefault(i, {})[j] = v
            if section != "QMATRIX":
                m.quad.setdefault(j, {})[i] = v
        elif section == "INDICATORS":
            m.indicator[m.row_at[p[1]]] = (m.col_at[p[2]], int(float(p[3])))
        else:
            raise ValueError("section " + str(section))
    return m


def sides(m, i):
    k, r = m.kind[i], m.rhs.get(i, 0.0)
    if k == "N":
        return -INF, INF
    lo = r if k in "EG" else -INF
    hi = r if k in "EL" else INF
    if i in m.range:
        w = m.range[i]
        if k == "E":
            lo, hi = (r, r + w) if w >= 0.0 else (r + w, r)
        elif k == "G":
            hi = r + abs(w)
        else:
            lo = r - abs(w)
    return lo, hi


class Checker:
    def __init__(self, m, decimal, col_of, form=1):
        self.form = form
        self.m, self.col_of = m, col_of
        self.num = ((lambda v: Fraction(repr(float(v)))) if decimal
                    else Fraction)
        sg = -1 if m.sense == "max" else 1
        self.sign = sg
        n = len(m.cols)
        self.cost = {j: sg * self.num(v) for j, v in m.cost.items() if v != 0.0}
        self.offset = sg * self.num(m.offset)
        self.quad = {i: {j: sg * self.num(v) for j, v in r.items()}
                     for i, r in m.quad.items()}
        if not convex(self.quad):
            raise Broken("the objective is not convex")
        self.lo, self.hi = [None] * n, [None] * n
        self.is_semi = [m.semi[j] and m.lo[j] > 0.0 for j in range(n)]
        for j in range(n):
            lo = 0.0 if self.is_semi[j] else m.lo[j]
            hi = m.hi[j]
            if m.integer[j]:
                lo = math.ceil(lo) if math.isfinite(lo) else lo
                hi = math.floor(hi) if math.isfinite(hi) else hi
            if math.isfinite(lo):
                self.lo[j] = self.num(lo)
            if math.isfinite(hi):
                self.hi[j] = self.num(hi)
        self.rows = []
        for i, e in enumerate(m.entries):
            lo, hi = sides(m, i)
            terms = {j: self.num(v) for j, v in e.items()}
            row = {"a": terms, "sw": m.indicator.get(i),
                   "lo": self.num(lo) if math.isfinite(lo) else None,
                   "hi": self.num(hi) if math.isfinite(hi) else None}
            row["whole"] = (all(m.integer[j] and v.denominator == 1
                                for j, v in terms.items()) and
                            all(s is None or s.denominator == 1
                                for s in (row["lo"], row["hi"])))
            self.rows.append(row)
        self.sets = [(t, [j for _, j in sorted(s, key=lambda q: q[0])])
                     for t, s in m.sos]
        self.grain = Fraction(0)
        used = set(self.cost) | set(self.quad)
        if all(m.integer[j] for j in used):
            for j in used:
                row = self.quad.get(j, {})
                for v in row.values():
                    self.grain = gcd(self.grain, abs(v))
                self.grain = gcd(self.grain, abs(self.cost.get(j, 0) +
                                                 Fraction(row.get(j, 0)) / 2))
        self.best = None
        self.point, self.ray = {}, {}
        self.undo, self.frames, self.nodes, self.cuts = [], [], 0, 0
        self.done = False

    def vector(self, words):
        out = {}
        for w in words:
            j, v = w.split(":")
            out[self.col_of[index(j)]] = Fraction(v)
        return out

    def split_at(self, words):
        if "@" not in words:
            return words, {}
        k = words.index("@")
        return words[:k], self.vector(words[k + 1:])

    def weights(self, words):
        scale = Fraction(2) ** -int(words[0])
        out = {}
        for w in words[1:]:
            i, v = w.split(":")
            out[index(i)] = Fraction(v) * scale
        return out

    def side(self, i, high):
        r = self.rows[i]
        if r["sw"] is not None:
            z, at = r["sw"]
            if not self.lo[z] == self.hi[z] == at:
                raise Broken("row %d is not switched on" % i)
        v = r["hi" if high else "lo"]
        if v is None:
            raise Broken("row %d has no such side" % i)
        return v

    def box(self, j, high):
        v = (self.hi if high else self.lo)[j]
        if v is None:
            raise Broken("column %s has no such side" % self.m.cols[j])
        return v

    def cut(self, j, v, high):
        s = self.hi if high else self.lo
        self.undo.append((s, j, s[j]))
        if s[j] is None or (v < s[j] if high else v > s[j]):
            s[j] = v

    def row_cut(self, i, v, high):
        r, k = self.rows[i], "hi" if high else "lo"
        self.undo.append((r, k, r[k]))
        if r[k] is None or (v < r[k] if high else v > r[k]):
            r[k] = v

    def back_to(self, mark):
        while len(self.undo) > mark:
            s, j, v = self.undo.pop()
            s[j] = v

    def empty(self):
        return any(a is not None and b is not None and a > b
                   for a, b in zip(self.lo, self.hi))

    def bound(self, words, with_cost):
        words, at = self.split_at(words)
        y = self.weights(words)
        d = dict(self.cost) if with_cost else {}
        total = self.offset if with_cost else Fraction(0)
        for i, x in at.items() if with_cost else ():
            for j, v in self.quad.get(i, {}).items():
                d[j] = d.get(j, 0) + v * x
                total -= v * x * at.get(j, 0) / 2
        for i, w in y.items():
            if w == 0:
                continue
            total += w * self.side(i, w < 0)
            for j, a in self.rows[i]["a"].items():
                d[j] = d.get(j, 0) - a * w
        for j, v in d.items():
            if v != 0:
                total += v * self.box(j, v < 0)
        return total, d

    def closes(self, value):
        if self.best is None:
            return False
        return value > self.best - self.grain if self.grain else value >= self.best

    def early(self):
        if self.form < 2 and (self.nodes or self.frames):
            raise ValueError("a record of format 1 belongs before the first node")

    def on_side(self, w):
        self.early()
        j, high, v = self.col_of[index(w[0])], w[1] == "u", Fraction(w[2])
        i, end = index(w[3]), w[4] == "u"
        rest, own = self.side(i, end), None
        for k, a in self.rows[i]["a"].items():
            if k == j:
                own = a
            else:
                rest -= a * self.box(k, (a < 0) == end)
        if own is None or ((own > 0) == end) != high:
            raise Broken("a side does not follow from its row")
        b = rest / own
        if self.m.integer[j]:
            b = Fraction(math.floor(b) if high else math.ceil(b))
        if v < b if high else v > b:
            raise Broken("a side is tighter than its row implies")
        self.cut(j, v, high)

    def settled(self, v):
        return (self.form >= 2 and v[0] == "c" and self.lo[v[1]] is not None and
                self.lo[v[1]] == self.hi[v[1]])

    def on_cut(self, w):
        self.early()
        scale, rhs, part = Fraction(w[0]), Fraction(w[1]), int(w[2])
        a = w.index("=")
        b = w.index("=", a + 1)
        q = self.vector(w[3:a])
        high = {(t[0], self.col_of[index(t[1:])] if t[0] == "c" else index(t[1:]))
                for t in w[a + 1:b]}
        if any(t not in "crz" or (i >= len(self.rows) and t != "c") for t, i in high):
            raise ValueError("a cut names no such column or row")
        y = self.weights(w[b + 1:])
        drop = {i for t, i in high if t == "z"}
        for i in drop:
            if (self.form < 2 or self.rows[i]["lo"] is None or
                    self.rows[i]["lo"] != self.rows[i]["hi"]):
                raise Broken("a row left out of a rounding has no single value")
        g = {}
        for i, v in y.items():
            for j, c in self.rows[i]["a"].items():
                g[("c", j)] = g.get(("c", j), 0) + c * v
        for i, v in y.items():
            g[("r", i)] = -v
        at = {}
        for v, c in g.items():
            if c != 0:
                at[v] = (self.box(v[1], v in high) if v[0] == "c"
                         else self.side(v[1], v in high))
        start = -sum(g[v] * s for v, s in at.items())
        f0 = start - math.floor(start)
        if f0 == 0:
            raise Broken("a cut rounds a whole number")
        pi, beta = {}, f0 * (1 - f0)
        for v, s in at.items():
            if self.settled(v) or (v[0] == "r" and v[1] in drop):
                continue
            t = -g[v] if v in high else g[v]
            whole = (self.m.integer[v[1]] if v[0] == "c"
                     else self.rows[v[1]]["whole"]) and s.denominator == 1
            if whole:
                f = t - math.floor(t)
                c = f * (1 - f0) if f <= f0 else (1 - f) * f0
            else:
                c = t * (1 - f0) if t >= 0 else -t * f0
            c = -c if v in high else c
            beta += c * s
            if v[0] == "c":
                pi[v[1]] = pi.get(v[1], 0) + c
            else:
                for j, e in self.rows[v[1]]["a"].items():
                    pi[j] = pi.get(j, 0) + c * e
        for j, c in q.items():
            pi[j] = pi.get(j, 0) - scale * c
        for j, c in pi.items():
            if c != 0:
                beta -= c * self.box(j, c > 0)
        if scale <= 0 or part < 0:
            raise ValueError("a cut needs a positive scale and denominator")
        beta /= scale
        if part > 0:
            if not all(self.m.integer[j] and (part * c).denominator == 1
                       for j, c in q.items()):
                raise Broken("a cut that rounds up is not over whole terms")
            beta = Fraction(math.ceil(part * beta), part)
        if rhs > beta:
            raise Broken("a cut is deeper than its derivation")
        self.rows.append({"a": q, "sw": None, "lo": rhs, "hi": None,
                          "whole": self.form >= 2 and part == 1 and
                          rhs.denominator == 1})
        self.cuts += 1

    def on_join(self, w):
        if self.form < 3:
            raise ValueError("a 'join' record needs a file of format 3")
        j, up, base, step = (self.col_of[index(w[0])], w[1] == "u", Fraction(w[2]),
                             Fraction(w[3]))
        if w[4] != "=" or step <= 0:
            raise ValueError("a 'join' needs its members and a positive step")
        at = self.box(j, up)
        if base < at if up else base > at:
            raise Broken("a join starts inside the box")
        end = w.index("=", 5) if "=" in w[5:] else len(w)
        want = base - step if up else base + step
        members = []
        for t in w[5:end]:
            c, i, e = t.split(":")
            c, i, high = self.col_of[index(c)], index(i), e == "u"
            if c in members or c == j:
                raise ValueError("a 'join' names a column twice")
            if not self.m.integer[c] or self.box(c, False) < 0 or self.box(c, True) > 1:
                raise Broken("a member of a join is no binary")
            rest, own = self.side(i, high), None
            for k, a in self.rows[i]["a"].items():
                if k == j:
                    own = a
                else:
                    rest -= a * (1 if k == c else self.box(k, (a < 0) == high))
            if not own or ((own > 0) == high) != up:
                raise Broken("a member's row does not reach the column's side")
            if rest / own > want if up else rest / own < want:
                raise Broken("a member leaves the column more room than the join says")
            members.append(c)
        if not members or (len(members) > 1) != (end < len(w)):
            raise ValueError("a 'join' of two or more needs one last row")
        if len(members) > 1:
            i, high = index(w[end + 1]), w[end + 2] == "u"
            sg = 1 if high else -1
            room, own = sg * self.side(i, high), []
            for k, a in self.rows[i]["a"].items():
                if k in members:
                    own.append(sg * a)
                else:
                    room -= sg * a * self.box(k, sg * a < 0)
            own.sort()
            if len(own) != len(members) or own[0] <= 0 or own[0] + own[1] <= room:
                raise Broken("a join's last row lets two of its members be 1")
        q = {c: -step for c in members}
        q[j] = Fraction(-1 if up else 1)
        self.rows.append({"a": q, "sw": None, "lo": -base if up else base,
                          "hi": None, "whole": False})
        self.cuts += 1

    def on_hull(self, w):
        i, rhs, q = index(w[0]), Fraction(w[1]), self.vector(w[2:])
        r = self.rows[i]
        if r["lo"] is not None or r["hi"] is not None:
            self.side(i, r["hi"] is not None)
        cols = list(r["a"])
        if self.form < 2 or len(cols) > HULL_COLS or any(j not in r["a"] for j in q):
            raise Broken("a hull cut names a column its row has not")
        box, count = [], 1
        for j in cols:
            lo, hi = self.lo[j], self.hi[j]
            if (not self.m.integer[j] or lo is None or hi is None or
                    lo.denominator != 1 or hi.denominator != 1):
                raise Broken("a hull cut needs whole bounds on whole columns")
            box.append(range(int(lo), int(hi) + 1))
            count *= max(len(box[-1]), 1)
            if count > HULL_POINTS:
                raise Broken("a hull cut has too many points to list")
        a = [r["a"][j] for j in cols]
        b = [q.get(j, Fraction(0)) for j in cols]
        ends = [v for v in (r["lo"], r["hi"]) if v is not None]
        d = math.lcm(*(v.denominator for v in a + ends))
        e = math.lcm(*(v.denominator for v in b + [rhs]))
        a, b = [int(v * d) for v in a], [int(v * e) for v in b]
        low = None if r["lo"] is None else int(r["lo"] * d)
        high = None if r["hi"] is None else int(r["hi"] * d)
        need = int(rhs * e)
        for v in itertools.product(*box):
            if sum(map(operator.mul, b, v)) >= need:
                continue
            act = sum(map(operator.mul, a, v))
            if (low is None or act >= low) and (high is None or act <= high):
                raise Broken("a hull cut leaves out a point of its row")
        self.rows.append({"a": q, "sw": None, "lo": rhs, "hi": None,
                          "whole": rhs.denominator == 1 and
                          all(v.denominator == 1 for v in q.values())})
        self.cuts += 1

    def on_form(self, w):
        q = self.vector(w)
        if self.form < 2 or not all(self.m.integer[j] and v.denominator == 1
                                    for j, v in q.items()):
            raise Broken("a form is not over whole columns")
        self.rows.append({"a": q, "sw": None, "lo": None, "hi": None,
                          "whole": True})

    def on_fix(self, w):
        self.early()
        a = w.index("=")
        base, d = self.bound(w[:a], True)
        new = []
        for t in w[a + 1:]:
            f, lo, hi = t.split(":")
            j, lo, hi = self.col_of[index(f)], Fraction(lo), Fraction(hi)
            c = d.get(j, 0)
            if self.hi[j] is None or hi < self.hi[j]:
                if not (self.m.integer[j] and c > 0 and
                        self.closes(base + c * (hi + 1 - self.lo[j]))):
                    raise Broken("a fixing does not follow")
            if self.lo[j] is None or lo > self.lo[j]:
                if not (self.m.integer[j] and c < 0 and
                        self.closes(base + c * (lo - 1 - self.hi[j]))):
                    raise Broken("a fixing does not follow")
            new.append((j, lo, hi))
        for j, lo, hi in new:
            self.cut(j, lo, False)
            self.cut(j, hi, True)

    def child(self, frame, up):
        kind, who, at, mark = frame[:4]
        self.back_to(mark)
        if kind == "c":
            self.cut(who, Fraction(at + 1 if up else at), not up)
        elif kind == "r":
            self.row_cut(who, Fraction(at + 1 if up else at), not up)
        elif kind == "z" and up:
            lo = self.m.lo[who]
            self.cut(who, self.num(math.ceil(lo) if self.m.integer[who] else lo),
                     False)
        elif kind == "z":
            self.cut(who, Fraction(0), False)
            self.cut(who, Fraction(0), True)
        else:
            t, cols = self.sets[who]
            keep = at + (1 if t == 1 else 0)
            for k, j in enumerate(cols):
                if k < keep if up else k > at:
                    self.cut(j, Fraction(0), False)
                    self.cut(j, Fraction(0), True)

    def on_split(self, w):
        kind, who, at, up = w[0], index(w[1]), int(w[2]), w[3] == "u"
        if kind == "r":
            self.early()
            if self.form < 2 or not self.rows[who]["whole"] or self.rows[who]["sw"]:
                raise Broken("a split on a row that is not whole")
        elif kind != "s":
            who = self.col_of[who]
            if not (self.m.integer[who] if kind == "c" else self.is_semi[who]):
                raise Broken("a split on a column that takes none")
        frame = [kind, who, at, len(self.undo), up, False, len(self.rows)]
        self.frames.append(frame)
        self.child(frame, up)

    def on_leaf(self, kind, w):
        if not self.empty():
            if kind == "empty":
                raise Broken("a box is not empty")
            value, _ = self.bound(w, kind == "bound")
            if not (self.closes(value) if kind == "bound" else value > 0):
                raise Broken("a leaf does not close")
        while self.frames and self.frames[-1][5]:
            self.back_to(self.frames.pop()[3])
        if not self.frames:
            self.done = True
            return
        f = self.frames[-1]
        f[5] = True
        del self.rows[f[6]:]
        self.child(f, not f[4])

    def point_holds(self):
        m, x = self.m, lambda j: self.point.get(j, Fraction(0))
        for j in range(len(m.cols)):
            v = x(j)
            if ((self.lo[j] is not None and v < self.lo[j]) or
                    (self.hi[j] is not None and v > self.hi[j]) or
                    (m.integer[j] and v.denominator != 1) or
                    (self.is_semi[j] and v != 0 and v < self.num(m.lo[j]))):
                raise Broken("the point leaves column " + m.cols[j])
        for i in range(len(m.rows)):
            r = self.rows[i]
            if r["sw"] is not None and x(r["sw"][0]) != r["sw"][1]:
                continue
            v = sum(a * x(j) for j, a in r["a"].items())
            if ((r["lo"] is not None and v < r["lo"]) or
                    (r["hi"] is not None and v > r["hi"])):
                raise Broken("the point breaks row " + m.rows[i])
        for t, cols in self.sets:
            on = [k for k, j in enumerate(cols)
                  if x(j) != 0 or self.ray.get(j, 0) != 0]
            if on and on[-1] - on[0] >= t:
                raise Broken("the point breaks a set")
        return (self.offset + sum(c * x(j) for j, c in self.cost.items()) +
                sum((v * x(i) * x(j) for i, r in self.quad.items()
                     for j, v in r.items()), Fraction(0)) / 2)

    def ray_holds(self):
        for j, d in self.ray.items():
            if d == 0:
                continue
            if (self.hi if d > 0 else self.lo)[j] is not None or (
                    self.is_semi[j] and not self.point.get(j, 0)):
                raise Broken("the ray meets a bound")
        for i in range(len(self.m.rows)):
            r = self.rows[i]
            if r["sw"] is not None:
                if self.ray.get(r["sw"][0], 0) != 0:
                    continue
                if self.point.get(r["sw"][0], 0) != r["sw"][1]:
                    continue
            v = sum(a * self.ray.get(j, 0) for j, a in r["a"].items())
            if (v > 0 and r["hi"] is not None) or (v < 0 and r["lo"] is not None):
                raise Broken("the ray breaks a row")
        if sum(c * self.ray.get(j, 0) for j, c in self.cost.items()) >= 0:
            raise Broken("the ray does not improve the objective")


def index(s):
    if not s.isdigit():
        raise ValueError("an index is " + s)
    return int(s)


def gcd(a, b):
    return Fraction(math.gcd(a.numerator * b.denominator,
                             b.numerator * a.denominator),
                    a.denominator * b.denominator)


def convex(quad):
    left = set(quad)
    while left:
        part, todo = [], [left.pop()]
        while todo:
            i = todo.pop()
            part.append(i)
            for j in quad[i]:
                if j in left:
                    left.discard(j)
                    todo.append(j)
        a = {i: dict(quad[i]) for i in part}
        part.sort(key=lambda i: len(a[i]))
        for i in part:
            d = a[i].get(i, 0)
            if d < 0 or (d == 0 and any(v != 0 for v in a[i].values())):
                return False
            row = {j: v for j, v in a.pop(i).items() if j != i and v != 0}
            for j, v in row.items():
                a[j].pop(i, None)
                if d != 0:
                    for k, w in row.items():
                        a[j][k] = a[j].get(k, 0) - v * w / d
    return True


def in_cone(kind, v):
    if kind == "QUAD":
        return v[0] >= 0 and v[0] * v[0] >= sum(w * w for w in v[1:])
    return v[0] >= 0 and v[1] >= 0 and 2 * v[0] * v[1] >= sum(w * w for w in v[2:])


def bounds(m, proof):
    decimal, x, at, own, y, said = False, {}, {}, {}, {}, {}
    for line in proof:
        w = line.split()
        if not w or w[0].startswith("#"):
            continue
        if w[0] == "sense" and w[1] != m.sense:
            raise ValueError("another sense")
        if w[0] == "data":
            decimal = w[1] == "decimal"
        elif w[0] in ("lower", "upper"):
            said[w[0]] = Fraction(w[1])
        elif w[0] == "col":
            j = m.col_at[w[1]]
            x[j], at[j], own[j] = Fraction(w[2]), Fraction(w[3]), Fraction(w[4])
        elif w[0] == "row":
            y[m.row_at[w[1]]] = Fraction(w[2])
    num = (lambda v: Fraction(repr(float(v)))) if decimal else Fraction
    sg = -1 if m.sense == "max" else 1
    side = lambda v: num(v) if math.isfinite(v) else None
    nc, nr = len(m.cols), len(m.rows)
    if len(x) != nc or len(y) != nr or len(said) != 2 or any(m.integer):
        raise ValueError("the file does not name everything")
    lo, hi = [side(v) for v in m.lo], [side(v) for v in m.hi]
    rows = [[side(v) for v in sides(m, i)] for i in range(nr)]
    cost_q = {i: {j: sg * num(v) for j, v in r.items()} for i, r in m.quad.items()}
    row_q = {i: {a: {b: num(v) for b, v in r.items()} for a, r in q.items()}
             for i, q in m.row_quad.items() if q}
    if not convex(cost_q):
        raise Broken("the objective is not convex")
    for i, q in row_q.items():
        s = 1 if rows[i][1] is not None else -1
        if None not in rows[i] or not convex(
                {a: {b: s * v for b, v in r.items()} for a, r in q.items()}):
            raise Broken("a row is not convex")
    half = lambda q, v: sum((c * v[a] * v[b] for a, r in q.items()
                             for b, c in r.items()), Fraction(0)) / 2
    def check_sides(v, l, u, what):
        if (l is not None and v < l) or (u is not None and v > u):
            raise Broken("the point leaves " + what)
    upper = sg * num(m.offset) + half(cost_q, x)
    for j in range(nc):
        check_sides(x[j], lo[j], hi[j], "column " + m.cols[j])
        upper += sg * num(m.cost.get(j, 0.0)) * x[j]
    for i in range(nr):
        v = sum((num(c) * x[j] for j, c in m.entries[i].items()), Fraction(0))
        check_sides(v + half(row_q.get(i, {}), x), *rows[i], "row " + m.rows[i])
    if not all(in_cone(k, [x[j] for j in c]) for k, c in m.cones):
        raise Broken("the point leaves a cone")
    d = [sg * num(m.cost.get(j, 0.0)) for j in range(nc)]
    lower = sg * num(m.offset) - half(cost_q, at)
    for a, r in cost_q.items():
        d[a] += sum(c * at[b] for b, c in r.items())
    for i in range(nr):
        v = sg * y[i]
        if v == 0:
            continue
        b = rows[i][0 if v > 0 else 1]
        if b is None:
            raise Broken("a multiplier on a side row " + m.rows[i] + " lacks")
        lower += v * (b + half(row_q.get(i, {}), at))
        for j, c in m.entries[i].items():
            d[j] -= v * num(c)
        for a, r in row_q.get(i, {}).items():
            d[a] -= v * sum(c * at[b] for b, c in r.items())
    held = set(j for _, c in m.cones for j in c)
    left = [sg * own[j] if j in held else d[j] for j in range(nc)]
    if not all(in_cone(k, [d[j] - left[j] for j in c]) for k, c in m.cones):
        raise Broken("the multipliers leave a cone")
    for j in range(nc):
        if left[j] == 0:
            continue
        b = (lo if left[j] > 0 else hi)[j]
        if b is None:
            raise Broken("column " + m.cols[j] + " has a slope and no side")
        lower += left[j] * b
    if sg < 0:
        lower, upper = -upper, -lower
    if (lower, upper) != (said["lower"], said["upper"]):
        raise Broken("the bounds claimed are not the ones that follow")
    return "bounds %.3g apart" % float(upper - lower)


def vertex(m, proof):
    claim, decimal, objective, x, y = None, False, None, {}, {}
    for line in proof:
        w = line.split()
        if not w or w[0].startswith("#"):
            continue
        if w[0] == "proof":
            claim = w[1]
        elif w[0] == "sense" and w[1] != m.sense:
            raise ValueError("another sense")
        elif w[0] == "data":
            decimal = w[1] == "decimal"
        elif w[0] == "objective":
            objective = Fraction(w[1])
        elif w[0] == "col" or (w[0] == "ray" and claim == "unbounded"):
            x[m.col_at[w[1]]] = Fraction(w[2])
        elif w[0] == "row" or w[0] == "ray":
            y[m.row_at[w[1]]] = Fraction(w[2])
    num = (lambda v: Fraction(repr(float(v)))) if decimal else Fraction
    sg = -1 if m.sense == "max" else 1
    side = lambda v: num(v) if math.isfinite(v) else None
    nc, nr = len(m.cols), len(m.rows)
    if claim != "infeasible" and len(x) != nc or claim != "unbounded" and len(y) != nr:
        raise ValueError("the file does not name everything")
    cost = [sg * num(m.cost.get(j, 0.0)) for j in range(nc)]
    quad = {i: {j: sg * num(v) for j, v in r.items()} for i, r in m.quad.items()}
    lo, hi = [side(v) for v in m.lo], [side(v) for v in m.hi]
    rows = [[side(v) for v in sides(m, i)] for i in range(nr)]
    a = [{j: num(v) for j, v in e.items()} for e in m.entries]
    back = [dict() for _ in range(nc)]
    for i, e in enumerate(a):
        for j, v in e.items():
            back[j][i] = v
    if claim == "infeasible":
        need = Fraction(0)
        for i, v in y.items():
            if v != 0:
                b = rows[i][0 if v > 0 else 1]
                if b is None:
                    raise Broken("a multiplier on a side the row lacks")
                need += v * b
        for j in range(nc):
            g = sum(v * y[i] for i, v in back[j].items())
            if g != 0:
                b = (hi if g > 0 else lo)[j]
                if b is None:
                    raise Broken("the combination leaves column " + m.cols[j])
                need -= g * b
        if need <= 0:
            raise Broken("the certificate does not separate")
        return claim
    act = [sum(v * x[j] for j, v in e.items()) for e in a]
    pull = [sum((v * x[j] for j, v in quad.get(i, {}).items()), Fraction(0))
            for i in range(nc)]
    if claim == "unbounded":
        ends = ([(x[j], (lo[j], hi[j])) for j in range(nc)] +
                [(act[i], rows[i]) for i in range(nr)])
        for v, (l, u) in ends:
            if (v > 0 and u is not None) or (v < 0 and l is not None):
                raise Broken("the ray meets a side")
        if any(pull) or sum(c * x[j] for j, c in enumerate(cost)) >= 0:
            raise Broken("the ray does not improve the objective for ever")
        return claim
    if not convex(quad):
        raise Broken("the objective is not convex")
    def rests(v, l, u, d, what):
        if (l is not None and v < l) or (u is not None and v > u):
            raise Broken(what + " is outside its sides")
        if (d > 0 and v != l) or (d < 0 and v != u):
            raise Broken(what + " has a multiplier of the wrong sign")
    for j in range(nc):
        d = cost[j] + pull[j] - sum(v * sg * y[i] for i, v in back[j].items())
        rests(x[j], lo[j], hi[j], d, "column " + m.cols[j])
    for i in range(nr):
        rests(act[i], rows[i][0], rows[i][1], sg * y[i], "row " + m.rows[i])
    value = sg * num(m.offset) + sum((cost[j] + pull[j] / 2) * x[j] for j in range(nc))
    if value != sg * objective:
        raise Broken("the point does not have the objective claimed")
    return claim


def check(model_path, proof_path):
    m = read_mps(model_path)
    claim, decimal, col_of, rows, c, form = None, False, [], [], None, 1
    ended = False
    for line in opened(proof_path):
        w = line.split()
        if not w or w[0].startswith("#"):
            continue
        k = w[0]
        if k == "proof":
            form = int(w[2]) if len(w) > 2 else 1
            if w[1] != "tree" or form not in (1, 2, 3):
                raise ValueError("not a tree proof of a format this reads")
        elif k == "claims":
            claim = w[1]
        elif k == "sense":
            if w[1] != m.sense:
                raise ValueError("another sense")
        elif k in ("columns", "rows"):
            if int(w[1]) != len(m.cols if k == "columns" else m.rows):
                raise ValueError("another size")
        elif k == "data":
            decimal = w[1] == "decimal"
        elif k == "col":
            col_of.append(m.col_at[w[1]])
        elif k == "row":
            rows.append(m.row_at[w[1]])
        elif k == "end":
            ended = True
        else:
            if c is None:
                if (sorted(col_of) != list(range(len(m.cols))) or
                        rows != list(range(len(m.rows)))):
                    raise ValueError("the names are not the model's")
                c = Checker(m, decimal, col_of, form)
            if c.done:
                raise Broken("a record follows a closed tree")
            if k == "objective":
                c.best = c.sign * Fraction(w[1])
            elif k == "point":
                c.point = c.vector(w[1:])
            elif k == "ray":
                c.ray = c.vector(w[1:])
            elif k == "side":
                c.on_side(w[1:])
            elif k == "cut":
                c.on_cut(w[1:])
            elif k == "join":
                c.on_join(w[1:])
            elif k == "fix":
                c.on_fix(w[1:])
            elif k == "hull":
                c.on_hull(w[1:])
            elif k == "form":
                c.on_form(w[1:])
            else:
                c.nodes += 1
                if k == "split":
                    c.on_split(w[1:])
                elif k in ("bound", "farkas", "empty"):
                    c.on_leaf(k, w[1:])
                else:
                    raise ValueError("record " + k)
    if c is None or not ended:
        raise ValueError("the file is not complete")
    if claim != "unbounded" and not c.done:
        raise Broken("the tree has open nodes")
    c.back_to(0)
    if claim != "infeasible":
        if c.point_holds() != c.best and claim == "optimal":
            raise Broken("the point does not have the objective claimed")
    if claim == "unbounded":
        c.ray_holds()
    return claim, c


def form(proof):
    for line in proof:
        w = line.split()
        if w and not w[0].startswith("#"):
            return w[1] if len(w) > 1 and w[0] == "proof" else None
    return None


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    try:
        proof = opened(argv[2])
        if form(proof) != "tree":
            judge = bounds if form(proof) == "bounds" else vertex
            print("holds: %s" % judge(read_mps(argv[1]), proof))
            return 0
        claim, c = check(argv[1], argv[2])
    except Broken as e:
        print("broken: %s" % e)
        return 1
    except (OSError, ValueError, KeyError, IndexError) as e:
        print("cannot judge: %s: %s" % (type(e).__name__, e))
        return 2
    print("holds: %s, %d nodes, %d cuts" % (claim, c.nodes, c.cuts))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
