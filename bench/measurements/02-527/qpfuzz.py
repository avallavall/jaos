"""random small convex QPs: the float answer, the exact answer, the C checker and the Python checker, and changed proofs"""
import random, subprocess, sys, os, tempfile
sys.path.insert(0, os.path.join(os.getcwd(), "tools"))
import proofcheck as pc
J = os.path.join(os.getcwd(), "build/cli/jaos")
seed0, count = int(sys.argv[1]), int(sys.argv[2])
d = tempfile.mkdtemp(dir=os.path.expanduser("~")); stats = {}
def gen(r, path, dec):
    n, m = r.randint(1, 8), r.randint(0, 6)
    num = lambda: float(r.randint(-5, 5)) if r.random() < .6 else (r.randint(-50, 50) / 10 if dec else r.randint(-99, 99) / 32)
    sense = r.choice(["MIN", "MAX"]); sg = 1 if sense == "MIN" else -1
    rank = r.randint(1, n + 1); F = [[r.choice([0, 0, 1, -1, 2, 3]) * r.choice([1, .5]) for _ in range(n)] for _ in range(rank)]
    q = [[sg * sum(F[k][i] * F[k][j] for k in range(rank)) for j in range(n)] for i in range(n)]
    out = ["NAME q", "OBJSENSE", "    " + sense, "ROWS", " N obj"] + [" %s r%d" % (r.choice("LGE"), i) for i in range(m)] + ["COLUMNS"]
    for j in range(n):
        out.append("    x%d obj %r" % (j, num()))
        for i in range(m):
            v = num() if r.random() < .6 else 0
            if v: out.append("    x%d r%d %r" % (j, i, v))
    out.append("RHS"); out += ["    rhs r%d %r" % (i, num() * 2) for i in range(m)]
    if r.random() < .3: out.append("    rhs obj %r" % num())
    if m and r.random() < .4: out += ["RANGES", "    rng r%d %r" % (r.randrange(m), abs(num()))]
    out.append("BOUNDS")
    for j in range(n):
        z = r.random()
        if z < .25: out.append(" FR b x%d" % j)
        elif z < .5: out.append(" UP b x%d %r" % (j, abs(num()) + (1 if r.random() < .8 else 0)))
        elif z < .6: out += [" LO b x%d %r" % (j, -abs(num())), " UP b x%d %r" % (j, abs(num()))]
        elif z < .65: out.append(" FX b x%d %r" % (j, num()))
    out.append("QUADOBJ")
    for i in range(n):
        for j in range(i, n):
            if q[i][j]: out.append("    x%d x%d %r" % (i, j, q[i][j]))
    out.append("ENDATA"); open(path, "w").write("\n".join(out) + "\n")
def run(*a):
    p = subprocess.run([J, *a], capture_output=True, text=True, timeout=60)
    return dict(l.split(" ", 1) for l in p.stdout.splitlines() if " " in l), p
for s in range(seed0, seed0 + count):
    r = random.Random(s); mp, pr = d + "/m.mps", d + "/m.proof"; dec = r.random() < .5
    gen(r, mp, dec)
    f, _ = run("solve", mp); e, p1 = run("solve", mp, "--exact", "--proof", pr, *(["--exact-decimal"] if dec else []))
    key = e.get("status", "none: " + p1.stderr[:80]); bad = None
    if key == "numerical_error": key += ": " + p1.stderr.split("exact solving:")[-1].strip()[:60]
    stats[key] = stats.get(key, 0) + 1
    if f.get("status") != e.get("status"): bad = "float %s exact %s" % (f.get("status"), key)
    elif key == "optimal" and abs(float(f["objective"]) - float(e["objective"])) > 1e-5 * (1 + abs(float(e["objective"]))): bad = "float %s exact %s" % (f["objective"], e["objective"])
    if key in ("optimal", "infeasible", "unbounded"):
        c, _ = run("check", mp, "--proof", pr)
        try: py = pc.vertex(pc.read_mps(mp), pc.opened(pr))
        except Exception as x: py = repr(x)
        if c.get("proof") != "holds" or py != key: bad = bad or "C %s python %s %s" % (c.get("proof"), py, p1.stderr[:100])
        if os.path.exists(pr):
            lines = open(pr).read().split("\n"); pick = [k for k, l in enumerate(lines) if l.split(" ")[0] in ("col", "row", "ray", "objective")]
            for _ in range(2):
                k = r.choice(pick); w = lines[k].split(" "); a, _, b = w[-1].partition("/")
                w[-1] = str(int(a) + r.choice([-1, 1])) + ("/" + b if b else ""); L = list(lines); L[k] = " ".join(w); open(pr, "w").write("\n".join(L))
                c, _ = run("check", mp, "--proof", pr)
                try: pc.vertex(pc.read_mps(mp), pc.opened(pr)); py = "holds"
                except pc.Broken: py = "broken"
                except Exception as x: py = "file"
                stats["mut " + c.get("proof", "file")] = stats.get("mut " + c.get("proof", "file"), 0) + 1
                if (c.get("proof") == "holds") != (py == "holds"): bad = "mutated: C %s python %s" % (c.get("proof"), py)
    if bad:
        keep = d + "/bad-%d" % s; open(keep + ".mps", "w").write(open(mp).read())
        print("seed", s, bad, keep, flush=True)
    if os.path.exists(pr): os.remove(pr)
print(stats)
