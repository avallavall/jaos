"""cutfuzz.py SEED COUNT [BIG]: random fixed-charge networks, parity systems, small knapsacks, lot sizing and packings; float answer, exact answer, both checkers, and proofs with one number changed. Run from the repository's root"""
import os, random, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.getcwd(), "tools"))
import proofcheck as pc
J = os.path.join(os.getcwd(), "build/cli/jaos")
seed0, count = int(sys.argv[1]), int(sys.argv[2])
BIG = int(sys.argv[3]) if len(sys.argv) > 3 else 0
d = tempfile.mkdtemp(dir=os.path.expanduser("~"))
stats = {}


class Model:
    def __init__(self, decimal):
        self.decimal = decimal
        self.cols, self.rows, self.sense = [], [], "MIN"

    def col(self, cost, lo, hi, whole):
        self.cols.append([cost, lo, hi, whole, []])
        return len(self.cols) - 1

    def row(self, kind, rhs, terms):
        i = len(self.rows)
        self.rows.append((kind, rhs))
        seen = {}
        for j, v in terms:
            seen[j] = seen.get(j, 0) + v
        for j, v in seen.items():
            if v:
                self.cols[j][4].append((i, v))

    def write(self, path):
        out = ["NAME f", "OBJSENSE", "    " + self.sense, "ROWS", " N obj"]
        out += [" %s r%d" % (k, i) for i, (k, _) in enumerate(self.rows)]
        out.append("COLUMNS")
        for j, (cost, lo, hi, whole, terms) in enumerate(self.cols):
            if whole:
                out.append("    M%d 'MARKER' 'INTORG'" % j)
            out.append("    x%d obj %r" % (j, float(cost)))
            out += ["    x%d r%d %r" % (j, i, float(v)) for i, v in terms]
            if whole:
                out.append("    M%d 'MARKER' 'INTEND'" % j)
        out.append("RHS")
        out += ["    rhs r%d %r" % (i, float(b)) for i, (_, b) in enumerate(self.rows)]
        out.append("BOUNDS")
        for j, (cost, lo, hi, whole, terms) in enumerate(self.cols):
            if lo:
                out.append(" LO b x%d %r" % (j, float(lo)))
            out.append(" PL b x%d" % j if hi is None else " UP b x%d %r" % (j, float(hi)))
        out.append("ENDATA")
        open(path, "w").write("\n".join(out) + "\n")


def network(r, m):
    n, total = r.randint(3, 6 + BIG), r.randint(2, 12 + 10 * BIG)
    unit = 0.1 if m.decimal and r.random() < .5 else r.choice([1, 1, 0.5])
    arcs = [(a, b) for a in range(n) for b in range(n) if a != b and r.random() < .5]
    out = [[] for _ in range(n)]
    for a, b in arcs:
        cap = r.choice([total, r.randint(1, total), None]) if r.random() < .8 else None
        f = m.col(r.randint(0, 3), 0, None if r.random() < .5 else total * unit, False)
        out[a].append((f, 1))
        out[b].append((f, -1))
        if r.random() < .85:
            y = m.col(r.randint(1, 20), 0, 1, True)
            m.row("L", 0, [(f, 1), (y, -round((cap or total) * unit, 1))])
    left = total
    for v in range(1, n):
        need = r.randint(0, left) if v < n - 1 else left
        left -= need
        m.row("E" if r.random() < .8 else "L", -round(need * unit, 1), out[v])
    m.row("L", round(total * unit, 1), out[0])


def parity(r, m):
    n = r.randint(2, 6 + 2 * BIG)
    x = [m.col(r.randint(-3, 3), 0, r.choice([1, 1, 1, 3]), True) for _ in range(n)]
    for _ in range(r.randint(1, n)):
        s = m.col(0, 0, r.randint(2, 6), True)
        some = r.sample(x, r.randint(1, n))
        m.row("E", r.randint(0, 5), [(j, r.choice([1, 1, -1, 3])) for j in some] + [(s, r.choice([2, -2, 4]))])


def knapsack(r, m):
    for _ in range(r.randint(1, 3 + BIG)):
        k = r.randint(2, 4)
        x = [m.col(r.randint(-9, 9), r.choice([0, 0, -2]), r.randint(1, 5), True) for _ in range(k)]
        div = r.choice([1, 1, 10])
        m.row(r.choice("LG"), r.randint(1, 60) / div, [(j, r.randint(1, 25) / div) for j in x])
    n = len(m.cols)
    for _ in range(r.randint(0, 2 + 2 * BIG)):
        m.row(r.choice("LGE"), r.randint(-4, 12), [(j, r.randint(-3, 3)) for j in r.sample(range(n), min(n, 4))])


def lots(r, m):
    t, big, stock = r.randint(2, 5 + 3 * BIG), r.randint(5, 20), None
    for _ in range(t):
        p = m.col(r.randint(0, 3), 0, None, False)
        y = m.col(r.randint(3, 30), 0, 1, True)
        s = m.col(r.randint(0, 3), 0, r.choice([None, big]), False)
        need = r.randint(0, 9)
        m.row("L", 0, [(p, 1), (y, -big)])
        m.row("E", need, [(p, 1), (s, -1)] + ([(stock, 1)] if stock is not None else []))
        stock = s


def packing(r, m):
    n = r.randint(3, 8 + 8 * BIG)
    m.sense = "MAX"
    x = [m.col(r.randint(1, 9), 0, 1, True) for _ in range(n)]
    for _ in range(r.randint(1, n)):
        m.row("L", 1, [(j, 1) for j in r.sample(x, r.randint(2, n))])
    m.row("L", r.randint(3, 30), [(j, r.randint(1, 12)) for j in x])


def run(*a):
    p = subprocess.run([J, *a], capture_output=True, text=True, timeout=60)
    return dict(l.split(" ", 1) for l in p.stdout.splitlines() if " " in l), p


KINDS = ("bound", "farkas", "cut", "hull", "fix", "side", "split", "point", "objective")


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
    if t in "=@" or t in ("c", "s", "l"):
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
    dec = ["--exact-decimal"] if r.random() < .5 else []
    m = Model(bool(dec))
    family = r.choice([network, network, parity, knapsack, lots, packing])
    family(r, m)
    m.write(mp)
    if not any(c[3] for c in m.cols):
        continue
    f, _ = run("solve", mp, "--threads", "1", "--node-limit", "3000")
    e, p1 = run("solve", mp, "--exact", "--proof", pr, "--threads", "1", "--node-limit", "6000", *dec)
    key = e.get("status", "none: " + p1.stderr.split(": ")[-1][:70].strip())
    stats[family.__name__ + " " + key] = stats.get(family.__name__ + " " + key, 0) + 1
    bad = None
    if "limit" in f.get("status", "") + key:
        continue
    if f.get("status") != e.get("status"):
        bad = "status %s against %s" % (f.get("status"), e.get("status"))
    elif key == "optimal" and abs(float(f["objective"]) - float(e["objective"])) > 1e-5 * (1 + abs(float(e["objective"]))):
        bad = "objective %s against %s" % (f["objective"], e["objective"])
    first, both = int(f.get("nodes", 0)), int(e.get("nodes", 0))
    if not bad and key == "optimal" and both > first + 1:
        stop, _ = run("solve", mp, "--exact", "--threads", "1", "--node-limit", str(r.randint(first + 1, both - 1)), *dec)
        stats["stopped " + stop.get("status", "none")] = stats.get("stopped " + stop.get("status", "none"), 0) + 1
        sign, best = (-1 if m.sense == "MAX" else 1), float(e["objective"])
        if "bound" not in stop or sign * float(stop["bound"]) > sign * best + 1e-9 * (1 + abs(best)):
            bad = "stopped: bound %s past %s" % (stop.get("bound"), e["objective"])
    if key in ("optimal", "infeasible") and "proof_file" not in e:
        bad = "no proof: " + p1.stderr
    elif key in ("optimal", "infeasible"):
        c, _ = run("check", mp, "--proof", pr)
        try:
            py = pc.check(mp, pr)[0] == key
        except Exception as x:
            py, bad = False, "python: %r" % x
        if c.get("proof") != "holds" or not py:
            bad = bad or "checker %s" % c
        text = open(pr).read()
        for kind in KINDS:
            n = text.count("\n" + kind + " ")
            stats["record " + kind] = stats.get("record " + kind, 0) + n
        stats["record z"] = stats.get("record z", 0) + text.count(" z")
        for _ in range(4):
            t = mutate(r, text)
            if t is None or t == text:
                continue
            open(pr, "w").write(t)
            c, _ = run("check", mp, "--proof", pr)
            try:
                pc.check(mp, pr)
                py = "holds"
            except pc.Broken:
                py = "broken"
            except Exception:
                py = "file"
            cc = c.get("proof", "file")
            stats["changed " + cc] = stats.get("changed " + cc, 0) + 1
            if (cc == "holds") != (py == "holds"):
                bad = "changed: C %s python %s" % (cc, py)
                break
    if bad:
        keep = d + "/bad-%d" % s
        open(keep + ".mps", "w").write(open(mp).read())
        if os.path.exists(pr):
            open(keep + ".tree", "w").write(open(pr).read())
        print("seed", s, family.__name__, bad, keep, flush=True)
    if os.path.exists(pr):
        os.remove(pr)
print(stats)
