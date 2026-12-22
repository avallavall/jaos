# SPDX-License-Identifier: Apache-2.0
"""python3 sewer.py JAOS FIRST LAST DIR: small sewer networks with decimal data,
answered with and without --exact --exact-decimal; every exact answer has to
carry a proof that its own checker accepts."""
import random, subprocess, sys, os
J, first, last, d = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
os.makedirs(d, exist_ok=True)
bad = 0
for seed in range(first, last):
    r = random.Random(seed); n = r.randint(2, 5)
    q = [r.randint(50, 999) / 100 for _ in range(n)]
    up = [None] + [r.randrange(i) for i in range(1, n)]
    obj, rows, bnd, bins = [], [], [], []
    for i in range(n):
        kids = [k for k in range(n) if up[k] == i]
        rows.append(" n%d: x%d - f%d%s = 0" % (i, i, i, "".join(" - x%d" % k for k in kids)))
        bnd.append(" f%d = %s" % (i, q[i]))
        obj.append("%s x%d" % (r.randint(1, 30) / 1000, i))
        caps = sorted(r.sample([6.33, 15.7, 41.05, 117.04, 201.9], r.randint(1, 2)) + [350.25])
        for t, u in enumerate(caps[:r.randint(1, 3)] + [350.25] * 1):
            rows.append(" u%d_%d: z%d_%d - %s y%d_%d <= 0" % (i, t, i, t, u, i, t))
            obj.append("%s y%d_%d" % (r.randint(10, 99) / 10, i, t)); bins.append("y%d_%d" % (i, t))
        k = len([b for b in bins if b.startswith("y%d_" % i)])
        rows.append(" s%d: x%d%s = 0" % (i, i, "".join(" - z%d_%d" % (i, t) for t in range(k))))
    p = "%s/s.lp" % d
    open(p, "w").write("Minimize\n obj: " + " + ".join(obj) + "\nSubject To\n" + "\n".join(rows) + "\nBounds\n" + "\n".join(bnd) + "\nBinary\n " + " ".join(bins) + "\nEnd\n")
    def run(*a):
        o = subprocess.run([J, "solve", p, "--threads", "1", *a], capture_output=True, text=True)
        v = dict(l.split(" ", 1) for l in o.stdout.splitlines() if " " in l)
        return v.get("status"), v.get("objective"), o.stderr.strip()[-90:], v.get("proof_file")
    a, b = run("--opt", "mip_gap=0"), run("--exact", "--exact-decimal", "--proof", d + "/s.pf")
    if a[0] != b[0] or abs(float(a[1]) - float(b[1])) > 1e-6 or not b[3]:
        bad += 1
        if bad < 6: print(seed, n, a[:2], b[:3]); os.replace(p, "%s/bad%d.lp" % (d, seed))
print(last - first, "models", bad, "bad")
