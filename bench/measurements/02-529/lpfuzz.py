"""random LPs full of duplicate, dominated and implied-bound columns: each solved with and without presolve, its certificate checked, the status and objective compared"""
import random, subprocess, sys, os, tempfile
J = os.environ.get("JX", os.path.join(os.getcwd(), "build/cli/jaos"))
R = os.environ.get("JREF", os.path.expanduser("~/jx-ref"))
seed0, count = int(sys.argv[1]), int(sys.argv[2]); extra = sys.argv[3:]
d = tempfile.mkdtemp(dir=os.path.expanduser("~")); stats = {}
def gen(r, path):
    n, mr = r.randint(1, 9), r.randint(1, 7); cols = []
    for j in range(n):
        z = r.random()
        if j and z < .45:
            b = r.choice(cols); s = r.choice([1, -1, 2, -2, .5, 3])
            e = {i: s * v for i, v in b["e"].items()}; c = s * b["c"] + r.choice([0, 0, 0, 1, -1])
            if r.random() < .15: e[r.randrange(mr)] = r.choice([1, 2, -1])
        else:
            e = {i: float(r.choice([-3, -2, -1, 1, 1, 2, 3, 4])) for i in range(mr) if r.random() < .5}; c = r.choice([0, 0, 1, 2, -1, -2, 3, 5])
        t = r.random(); a, w = r.randint(-3, 3), r.randint(0, 5)
        lo, hi = (0, None) if t < .4 else (a, a + w) if t < .7 else (None, None) if t < .78 else (None, a) if t < .88 else (a, None)
        cols.append(dict(e=e, c=c, lo=lo, hi=hi))
    x0 = [r.randint(c["lo"] if c["lo"] is not None else (c["hi"] if c["hi"] is not None else 2) - 4, c["hi"] if c["hi"] is not None else (c["lo"] if c["lo"] is not None else -2) + 4) for c in cols]
    rows = []
    for i in range(mr):
        act = sum(c["e"].get(i, 0) * x for c, x in zip(cols, x0)); t = r.random()
        if r.random() < .05: act += r.choice([-9, 9])
        rows.append(("E", act, None) if t < .25 else ("L", act + r.randint(0, 3), None) if t < .6 else ("G", act - r.randint(0, 3), None) if t < .9 else ("L", act + 1, r.randint(1, 4)))
    with open(path, "w") as f:
        f.write("NAME F\n" + ("OBJSENSE\n    MAX\n" if r.random() < .3 else "") + "ROWS\n N obj\n" + "".join(f" {t} r{i}\n" for i, (t, _, _) in enumerate(rows)) + "COLUMNS\n")
        for j, c in enumerate(cols):
            f.write(f" x{j} obj {c['c']}\n" + "".join(f" x{j} r{i} {v}\n" for i, v in sorted(c["e"].items())))
        f.write("RHS\n" + "".join(f" rhs r{i} {b}\n" for i, (_, b, _) in enumerate(rows)) + "RANGES\n" + "".join(f" rng r{i} {g}\n" for i, (_, _, g) in enumerate(rows) if g) + "BOUNDS\n")
        for j, c in enumerate(cols):
            if c["lo"] is None and c["hi"] is None: f.write(f" FR b x{j}\n"); continue
            f.write(f" MI b x{j}\n" if c["lo"] is None else f" LO b x{j} {c['lo']}\n")
            if c["hi"] is not None: f.write(f" UP b x{j} {c['hi']}\n")
        f.write("ENDATA\n")
def run(args, exe=J):
    p = subprocess.run([exe] + args, capture_output=True, text=True); o = {}
    for l in p.stdout.splitlines():
        w = l.split(None, 1)
        if len(w) == 2: o.setdefault(w[0], w[1])
    return p.returncode, o, p.stdout + p.stderr
bad = 0
for seed in range(seed0, seed0 + count):
    path = f"{d}/{seed}.mps"; gen(random.Random(seed), path)
    ra, a, ta = run(["solve", path, "--check", "--log", "summary", "--solution", path + ".sol"] + extra); rb, b, tb = run(["solve", path], R)
    why = ""
    if a.get("status") != b.get("status"): why = f"status {a.get('status')} {b.get('status')}"
    elif a.get("status") == "optimal":
        if abs(float(a["objective"]) - float(b["objective"])) > 1e-7 * (1 + abs(float(b["objective"]))): why = f"objective {a['objective']} {b['objective']}"
        elif a.get("check_ok") != "yes": why = "check"
        else:
            rc, v, tv = run(["verify", path] + [])
            if v.get("proof", v.get("status")) not in ("optimal",): why = "verify " + str(v.get("status")) + str(v.get("proof"))
    elif a.get("status") in ("infeasible", "unbounded"):
        rc, v, tv = run(["check", path, path + ".sol"]); rd, v2, _ = run(["solve", path, "--solution", path + ".ref"], R); re_, _, _ = run(["check", path, path + ".ref"])
        stats["cert %d ref %d" % (rc, re_)] = stats.get("cert %d ref %d" % (rc, re_), 0) + 1
        if rc > re_: why = "certificate"
    if ra < 0: why = f"signal {ra}"
    for k in ("tightened_bound", "duplicate_col", "dominated_col", "redundant_row", "forcing_row"):
        if k + "=" in ta and k + "=0" not in ta: stats[k] = stats.get(k, 0) + 1
    stats[a.get("status")] = stats.get(a.get("status"), 0) + 1
    if why:
        bad += 1
        if bad <= 6: print(seed, why, path)
        stats["BAD"] = bad
    else:
        for q in ("", ".sol", ".ref"):
            if os.path.exists(path + q): os.unlink(path + q)
print(stats)
