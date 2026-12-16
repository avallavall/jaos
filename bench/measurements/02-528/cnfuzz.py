"""random small conic models with an interior on both sides: the float answer inside the exact bounds, both checkers on the proof, and changed proofs"""
import random, subprocess, sys, os, tempfile
from fractions import Fraction
sys.path.insert(0, os.path.join(os.getcwd(), "tools"))
import proofcheck as pc
J = os.path.join(os.getcwd(), "build/cli/jaos")
seed0, count = int(sys.argv[1]), int(sys.argv[2])
d = tempfile.mkdtemp(dir=os.path.expanduser("~")); stats = {}; widest = 0.0
def gen(r, path):
    sense = r.choice(["MIN", "MAX"]); sg = 1 if sense == "MIN" else -1
    cones, n = [], 0; x0 = []; z0 = []
    for _ in range(r.randint(0, 3)):
        k = r.choice(["QUAD", "RQUAD"]); w = r.randint(1, 3)
        for v in (x0, z0):
            t = [r.randint(-4, 4) / 2 for _ in range(w)]; s = sum(a * a for a in t) ** .5 + r.randint(1, 4)
            v.extend([float(int(s) + 1)] + ([float(int(s) + 1)] if k == "RQUAD" else []) + t)
        size = w + (2 if k == "RQUAD" else 1); cones.append((k, list(range(n, n + size)))); n += size
    extra = r.randint(0 if n else 2, 3); lo, hi = [None] * n, [None] * n
    for _ in range(extra):
        v = float(r.randint(-3, 3)); z = r.random(); x0.append(v)
        lo.append(v - r.randint(1, 3) if z < .7 else None); hi.append(v + r.randint(1, 3) if .4 < z < .9 else None)
        z0.append(0.0 if lo[-1] is None and hi[-1] is None else float(r.randint(1, 3)) * (1 if hi[-1] is None else -1 if lo[-1] is None else r.choice([-1, 1]))); n += 1
    for j in range(n - extra):
        if r.random() < .3: lo[j] = x0[j] - r.randint(1, 2)
        if r.random() < .3: hi[j] = x0[j] + r.randint(1, 2)
    m = r.randint(1, 4); A = [[r.randint(-3, 3) if r.random() < .6 else 0 for _ in range(n)] for _ in range(m)]
    q = None
    if r.random() < .4:
        F = [[r.choice([0, 0, 1, -1]) for _ in range(n)] for _ in range(2)]; q = [[sum(f[i] * f[j] for f in F) for j in range(n)] for i in range(n)]
        if not any(any(l) for l in q): q = None
    y0, types, rhs = [], [], []
    for i in range(m):
        act = sum(a * b for a, b in zip(A[i], x0)); t = r.choice("LGE")
        y0.append(float(r.randint(-3, 3)) if t == "E" else r.randint(0, 2) * (1.0 if t == "G" else -1.0)); types.append(t); rhs.append(act + (0 if t == "E" else r.randint(1, 3) * (1 if t == "L" else -1)))
    c = [z0[j] + sum(A[i][j] * y0[i] for i in range(m)) for j in range(n)]
    out = ["NAME c", "OBJSENSE", "    " + sense, "ROWS", " N obj"] + [" %s r%d" % (t, i) for i, t in enumerate(types)]
    if q: out.append(" L q")
    out.append("COLUMNS")
    for j in range(n):
        out.append("    x%d obj %r" % (j, sg * c[j]))
        out += ["    x%d r%d %r" % (j, i, float(A[i][j])) for i in range(m) if A[i][j]]
    out.append("RHS"); out += ["    rhs r%d %r" % (i, float(v)) for i, v in enumerate(rhs)]
    if q: out.append("    rhs q %r" % float(sum(q[i][j] * x0[i] * x0[j] for i in range(n) for j in range(n)) + r.randint(1, 5)))
    out.append("BOUNDS")
    for j in range(n):
        if lo[j] is None: out.append(" FR b x%d" % j if hi[j] is None else " MI b x%d" % j)
        else: out.append(" LO b x%d %r" % (j, float(lo[j])))
        if hi[j] is not None: out.append(" UP b x%d %r" % (j, float(hi[j])))
    if q:
        out.append("QCMATRIX q"); out += ["    x%d x%d %r" % (i, j, float(q[i][j])) for i in range(n) for j in range(n) if q[i][j]]
    for k, (t, cols) in enumerate(cones): out += ["CSECTION K%d 0.0 %s" % (k, t)] + ["    x%d" % j for j in cols]
    out.append("ENDATA"); open(path, "w").write("\n".join(out) + "\n")
    return bool(cones or q)
def run(*a):
    p = subprocess.run([J, *a], capture_output=True, text=True, timeout=60)
    return dict(l.split(" ", 1) for l in p.stdout.splitlines() if " " in l), p
for s in range(seed0, seed0 + count):
    r = random.Random(s); mp, pr = d + "/m.mps", d + "/m.proof"
    if not gen(r, mp): continue
    f, _ = run("solve", mp); e, p1 = run("solve", mp, "--exact", "--proof", pr); bad = None
    key = e.get("status", "none: " + p1.stderr[:80])
    if key == "numerical_error": key += ": " + p1.stderr.split("exact solving:")[-1].strip()[:60]
    stats[key] = stats.get(key, 0) + 1
    if key == "optimal":
        lo, hi, v = Fraction(e["objective_at_least"]), Fraction(e["objective_at_most"]), float(f["objective"]); tol = 1e-5 * (1 + abs(v)); widest = max(widest, float(hi - lo) / (1 + abs(v)))
        if not (lo <= hi and float(lo) - tol <= v <= float(hi) + tol): bad = "float %r outside %r %r" % (v, float(lo), float(hi))
        c, p2 = run("check", mp, "--proof", pr)
        try: py = pc.bounds(pc.read_mps(mp), pc.opened(pr))
        except Exception as x: py = "no: " + repr(x)
        if c.get("proof") != "holds" or not py.startswith("bounds"): bad = bad or "C %s python %s %s" % (c.get("proof"), py, p2.stderr[:100])
        if os.path.exists(pr):
            lines = open(pr).read().split("\n"); pick = [k for k, l in enumerate(lines) if l.split(" ")[0] in ("col", "row", "lower", "upper")]
            for _ in range(2):
                k = r.choice(pick); w = lines[k].split(" "); g = r.randrange(2 if w[0] in ("col", "row") else 1, len(w)); a, _, b = w[g].partition("/")
                w[g] = str(int(a) + r.choice([-1, 1])) + ("/" + b if b else ""); L = list(lines); L[k] = " ".join(w); open(pr, "w").write("\n".join(L))
                c, _ = run("check", mp, "--proof", pr)
                try: pc.bounds(pc.read_mps(mp), pc.opened(pr)); py = "holds"
                except pc.Broken: py = "broken"
                except Exception: py = "file"
                stats["mut " + c.get("proof", "file")] = stats.get("mut " + c.get("proof", "file"), 0) + 1
                if (c.get("proof") == "holds") != (py == "holds"): bad = "mutated: C %s python %s" % (c.get("proof"), py)
    if bad:
        keep = d + "/bad-%d" % s; open(keep + ".mps", "w").write(open(mp).read()); print("seed", s, bad, keep, flush=True)
    if os.path.exists(pr): os.remove(pr)
print(stats, "widest %.2g" % widest)
