"""openfuzz.py SEED COUNT: the models of 02-525 treefuzz.py, answered with and without --exact, judged by both checkers, then three copies of each proof with one number changed. Run from the repository root"""
import random, subprocess, sys, os, tempfile
sys.path.insert(0, os.path.join(os.getcwd(), "tools"))
import proofcheck as pc
J = os.path.join(os.getcwd(), "build/cli/jaos")
seed0, count = int(sys.argv[1]), int(sys.argv[2])
d = tempfile.mkdtemp(dir=os.path.expanduser("~"))
stats = {}
DEC = False
QUAD = len(sys.argv) > 3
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
def run(*a):
    p = subprocess.run([J, *a], capture_output=True, text=True, timeout=60)
    return dict(l.split(" ", 1) for l in p.stdout.splitlines() if " " in l), p
KINDS = ("bound", "farkas", "cut", "hull", "fix", "side", "split", "point", "objective", "ray", "form")


def mutate(r, text):
    lines = text.split("\n")
    pick = [k for k, l in enumerate(lines) if l.split(" ")[0] in KINDS]
    if not pick:
        return None
    k = r.choice(pick)
    w = lines[k].split(" ")
    if len(w) < 2:
        return None
    q = r.randrange(1, len(w))
    t = w[q]
    if t in "=@" or t in ("c", "s", "l", "r", "z"):
        return None
    if t in ("u", "d"):
        w[q] = "d" if t == "u" else "u"
    elif t[0] in "crz" and r.random() < .5:
        w[q] = r.choice("crz") + t[1:]
    else:
        head, sep, v = t.rpartition(":")
        pre = head + sep if sep else t[0] if t[0] in "crz" else ""
        v = v if sep else t[len(pre):]
        step = r.choice([-1, 1])
        if "/" in v:
            a, b = v.split("/")
            v = "%d/%s" % (int(a) + step * r.choice([1, abs(int(a)) // 3 + 1]), b)
        else:
            v = str(int(v) + step * r.choice([1, abs(int(v)) // 3 + 1]))
        w[q] = pre + v
    lines[k] = " ".join(w)
    return "\n".join(lines)


for s in range(seed0, seed0 + count):
    r = random.Random(s)
    mp, pr = d + "/m.mps", d + "/m.tree"
    DEC = dec = r.random() < .5
    gen(r, mp)
    if not any(" BV" in l or "INTORG" in l or " SC" in l or l == "SOS" for l in open(mp)): continue
    f, p0 = run("solve", mp, "--threads", "1", "--node-limit", "3000")
    e, p1 = run("solve", mp, "--exact", "--proof", pr, "--threads", "1", "--node-limit", "6000", *([]), *(["--exact-decimal"] if dec else []))
    key = e.get("status", "none:" + p1.stderr.split(": ")[-1][:70].strip())
    stats[key] = stats.get(key, 0) + 1
    bad = None
    if "limit" in f.get("status", "") + key: continue
    if f.get("status") != e.get("status"): bad = "status %s against %s" % (f.get("status"), e.get("status"))
    elif key == "optimal" and abs(float(f["objective"]) - float(e["objective"])) > 1e-5 * (1 + abs(float(e["objective"]))): bad = "objective %s against %s" % (f["objective"], e["objective"])
    if key in ("optimal", "infeasible", "unbounded"):
        if "proof_file" not in e: bad = "no proof: " + p1.stderr
        else:
            c, _ = run("check", mp, "--proof", pr)
            try: claim, ch = pc.check(mp, pr); py = claim == key
            except Exception as x: py = False; bad = "python: %r" % x
            if c.get("proof") != "holds" or not py: bad = bad or "checker %s" % c
            text = open(pr).read()
            for _ in range(3):
                t = mutate(r, text)
                if t is None or t == text: continue
                open(pr, "w").write(t)
                c, _ = run("check", mp, "--proof", pr)
                try: pc.check(mp, pr); py = "holds"
                except pc.Broken: py = "broken"
                except Exception: py = "file"
                cc = c.get("proof", "file")
                stats["mut " + cc] = stats.get("mut " + cc, 0) + 1
                if (cc == "holds") != (py == "holds"): 
                    bad = "mutated: C %s python %s" % (cc, py); break
    if bad:
        keep = d + "/bad-%d" % s
        open(keep + ".mps", "w").write(open(mp).read())
        if os.path.exists(pr): open(keep + ".tree", "w").write(open(pr).read())
        print("seed", s, bad, keep, flush=True)
    if os.path.exists(pr): os.remove(pr)
print(stats)
