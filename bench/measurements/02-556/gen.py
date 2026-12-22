"""gen.py SEED COUNT OUT: writes the models of 02-525 treefuzz.py to the folder OUT; .d.mps are read as decimals"""
import random, subprocess, sys, os, tempfile
sys.path.insert(0, os.path.join(os.getcwd(), "tools"))

J = os.path.join(os.getcwd(), "build/cli/jaos")
seed0, count, OUT = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]

stats = {}
DEC = False
QUAD = False
def num(r):
    k = r.random()
    if k < .6: return float(r.randint(-6, 6))
    if DEC and k < .9: return r.randint(-60, 60) / 10
    return r.randint(-999, 999) / 128
def gen(r, path):
    n, m = r.randint(2, 7), r.randint(1, 5)
    free = r.random() < .5 and not QUAD
    kinds = [r.choice("iicb") for _ in range(n)]
    out = ["NAME f", "OBJSENSE", "    " + r.choice(["MIN", "MAX"]), "ROWS", " N obj"]
    types = [r.choice("LGEL") for _ in range(m)]
    maxi = "MAX" in out[2]
    out += [" %s r%d" % (t, i) for i, t in enumerate(types)] + ["COLUMNS"]
    ind = {}
    bins = [j for j in range(n) if kinds[j] == "b"]
    for i in range(m):
        if bins and r.random() < .35 and types[i] != "E":
            ind[i] = (r.choice(bins), r.randint(0, 1))
    for j in range(n):
        if kinds[j] != "c": out.append("    M%d 'MARKER' 'INTORG'" % j)
        out.append("    x%d obj %r" % (j, num(r)))
        for i in range(m):
            if i in ind and ind[i][0] == j: continue
            if r.random() < .6:
                v = num(r)
                if v: out.append("    x%d r%d %r" % (j, i, v))
        if kinds[j] != "c": out.append("    M%d 'MARKER' 'INTEND'" % j)
    out.append("RHS")
    if r.random() < .3: out.append("    rhs obj %r" % num(r))
    for i in range(m): out.append("    rhs r%d %r" % (i, num(r) * 2))
    out.append("BOUNDS")
    for j in range(n):
        k = kinds[j]
        if k == "b": out.append(" BV b x%d" % j); continue
        z = r.random()
        if k == "c" and z < .2:
            lo = r.randint(1, 4)
            out.append(" LO b x%d %d" % (j, lo)); out.append(" SC b x%d %d" % (j, lo + r.randint(0, 6))); continue
        if free and z < .55: out.append(" PL b x%d" % j); 
        elif free and z < .7: out.append(" FR b x%d" % j)
        elif free and z < .8: out.append(" MI b x%d" % j); out.append(" UP b x%d %d" % (j, r.randint(0, 9)))
        else:
            lo = r.choice([0, 0, -3, -1]); 
            if lo: out.append(" LO b x%d %d" % (j, lo))
            out.append(" UP b x%d %r" % (j, lo + r.randint(1, 9) + (0.5 if r.random() < .2 else 0)))
    if r.random() < .5:
        out.append("SOS")
        for k in range(r.randint(1, 2)):
            t = r.randint(1, 2); c = r.sample(range(n), min(n, r.randint(2, 5)))
            out.append(" S%d s s%d" % (t, k)); out += ["    x%d %d" % (j, w + 1) for w, j in enumerate(c)]
    if QUAD:
        rank = r.randint(1, n)
        F = [[r.choice([0, 0, 1, -1, 2]) * r.choice([1, .5]) for _ in range(n)] for _ in range(rank)]
        out.append("QUADOBJ")
        for i in range(n):
            for j in range(i, n):
                v = (-1 if maxi else 1) * sum(f[i] * f[j] for f in F)
                if v: out.append("    x%d x%d %r" % (i, j, float(v)))
    if ind:
        out.append("INDICATORS")
        out += [" IF r%d x%d %d" % (i, z, v) for i, (z, v) in ind.items()]
    out.append("ENDATA")
    open(path, "w").write("\n".join(out) + "\n")
os.makedirs(OUT, exist_ok=True)
for s in range(seed0, seed0 + count):
    r = random.Random(s)
    mp = OUT + "/%d.mps" % s
    DEC = dec = r.random() < .5
    gen(r, mp)
    if not any(" BV" in l or "INTORG" in l or " SC" in l or l == "SOS" for l in open(mp)):
        os.remove(mp); continue
    if dec: os.rename(mp, OUT + "/%d.d.mps" % s)
