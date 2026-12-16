"""usage: m17cmp.py A B: two MIPLIB 2017 results side by side: status, nodes, work, incumbent, bound and gap to the reference"""
import re, sys
def rd(p):
    o = {}
    for l in open(p):
        w = l.split()
        if len(w) < 5 or "work=" not in l: continue
        g = lambda k: (re.search(k + r"=(\S+?)(\[|\s|$)", l) or [None, ""])[1]
        st = "opt" if " optimal " in l else "lim" if "limit" in l else w[1]; o[w[0]] = (st, g("nodes"), int(g("work") or 0), g("obj") or g("inc"), g("bound"), g("ref"))
    return o
a, b = rd(sys.argv[1]), rd(sys.argv[2]); f = lambda v: float(v) if v not in ("", "none") else None
def gap(r, k):
    v, ref = f(r[k]), f(r[5]); return float("nan") if v is None or ref is None else abs(v - ref) / max(1, abs(ref)) * 100
ga = gb = 0
for n in a:
    x, y = a[n], b.get(n)
    if y is None: print("missing", n); continue
    print(f"{n:22s} {x[0]:4s}{y[0]:4s} work {y[2]/max(1,x[2]):6.2f} nodes {x[1]:>7s} {y[1]:>7s}  inc gap {gap(x,3):7.2f} {gap(y,3):7.2f}  bound gap {gap(x,4) if x[0]=='lim' else 0:7.2f} {gap(y,4) if y[0]=='lim' else 0:7.2f}")
print("solved", sum(r[0] == "opt" for r in a.values()), sum(r[0] == "opt" for r in b.values()))
