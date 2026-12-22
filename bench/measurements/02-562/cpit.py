# SPDX-License-Identifier: Apache-2.0
"""CPIT models of MineLib: write one as MPS, or judge a point from the raw files.

  cpit.py write DIR NAME OUT.mps.gz     w<b>_<t> = 1 when block b is mined by period t
  cpit.py check DIR NAME POINT          POINT holds `w<b>_<t> value` lines
"""
import gzip, os, re, sys


def read(d, n):
    head, res, prof, use = {}, {}, {}, {}
    sec = None
    for line in open(os.path.join(d, n, n + ".cpit")):
        w = line.split()
        if not w or w[0] == "EOF":
            continue
        if w[0].endswith(":"):
            sec = w[0][:-1]
            if len(w) > 1:
                head[sec] = w[1]
            continue
        if sec == "RESOURCE_CONSTRAINT_LIMITS":
            res[int(w[0]), int(w[1])] = (w[2], [float(v) for v in w[3:]])
        elif sec == "OBJECTIVE_FUNCTION":
            prof[int(w[0])] = float(w[1])
        elif sec == "RESOURCE_CONSTRAINT_COEFFICIENTS":
            use.setdefault(int(w[1]), {})[int(w[0])] = float(w[2])
        else:
            raise SystemExit("section " + str(sec))
    prec = {}
    for line in open(os.path.join(d, n, n + ".prec")):
        w = [int(v) for v in line.split()]
        if w:
            assert len(w) == 2 + w[1]
            prec[w[0]] = w[2:]
    B, T = int(head["NBLOCKS"]), int(head["NPERIODS"])
    assert len(prof) == B == len(prec) and all(v[0] == "L" for v in res.values())
    assert len(res) == T * int(head["NRESOURCE_SIDE_CONSTRAINTS"])
    return B, T, float(head["DISCOUNT_RATE"]), prof, use, res, prec


def write(d, n, out):
    B, T, rate, prof, use, res, prec = read(d, n)
    df = [1.0 / (1.0 + rate) ** t for t in range(T)] + [0.0]
    after = [[] for _ in range(B)]
    for b, p in prec.items():
        for a in p:
            after[a].append(b)
    with gzip.open(out, "wt", compresslevel=1) as f:
        f.write("NAME %s\nOBJSENSE\n    MAX\nROWS\n N obj\n" % n)
        for r, t in sorted(res):
            f.write(" L r%d_%d\n" % (r, t))
        for t in range(T):
            for b in range(B):
                if t > 0:
                    f.write(" L k%d_%d\n" % (b, t))
                for a in prec[b]:
                    f.write(" L p%d_%d_%d\n" % (b, a, t))
        f.write("COLUMNS\n    M1 'MARKER' 'INTORG'\n")
        for b in range(B):
            for t in range(T):
                c = "    w%d_%d " % (b, t)
                v = prof[b] * (df[t] - (df[t + 1] if t + 1 < T else 0.0))
                if v:
                    f.write("%sobj %r\n" % (c, v))
                for r, q in use.items():
                    if q.get(b):
                        f.write("%sr%d_%d %r\n" % (c, r, t, q[b]))
                        if t + 1 < T:
                            f.write("%sr%d_%d %r\n" % (c, r, t + 1, -q[b]))
                if t > 0:
                    f.write("%sk%d_%d -1\n" % (c, b, t))
                if t + 1 < T:
                    f.write("%sk%d_%d 1\n" % (c, b, t + 1))
                for a in prec[b]:
                    f.write("%sp%d_%d_%d 1\n" % (c, b, a, t))
                for a in after[b]:
                    f.write("%sp%d_%d_%d -1\n" % (c, a, b, t))
        f.write("    M2 'MARKER' 'INTEND'\nRHS\n")
        for (r, t), (_, v) in sorted(res.items()):
            f.write("    rhs r%d_%d %r\n" % (r, t, v[0]))
        f.write("BOUNDS\n")
        for b in range(B):
            for t in range(T):
                f.write(" BV bnd w%d_%d\n" % (b, t))
        f.write("ENDATA\n")


def check(d, n, point):
    B, T, rate, prof, use, res, prec = read(d, n)
    when = [T] * B
    seen = 0
    for line in open(point):
        m = re.match(r"(?:col\s+)?w(\d+)_(\d+)\s+(\S+)", line.strip())
        if m:
            seen += 1
            if float(m[3]) > 0.5:
                b, t = int(m[1]), int(m[2])
                when[b] = min(when[b], t)
    late = sum(when[a] > when[b] for b in range(B) for a in prec[b] if when[b] < T)
    over = 0.0
    for (r, t), (_, v) in res.items():
        got = sum(q for b, q in use.get(r, {}).items() if when[b] == t)
        over = max(over, got / v[0] - 1.0)
    value = sum(prof[b] / (1.0 + rate) ** when[b] for b in range(B) if when[b] < T)
    print("%s: %d values read, %d of %d blocks mined, value %.2f, %d precedences "
          "broken, worst capacity excess %.2e" % (n, seen, sum(w < T for w in when), B,
                                                 value, late, over))


if __name__ == "__main__":
    {"write": write, "check": check}[sys.argv[1]](*sys.argv[2:])
