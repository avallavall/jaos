"""usage: cmcmp.py A B: two readings of CBLIB's mixed-integer set side by side"""
import sys, math
def rd(p):
    o = {}
    for l in open(p):
        w = l.split(); d = dict(zip(w[1::2], w[2::2])); o[w[0]] = d
    return o
a, b = rd(sys.argv[1]), rd(sys.argv[2]); f = lambda d, k: float(d[k]) if k in d and d[k] not in ("none",) else None
def gap(d):
    i, g = f(d, "incumbent"), f(d, "bound")
    if i is None or g is None or math.isinf(g): return float("inf")
    return abs(i - g) / (1e-10 + abs(i)) * 100
bad = 0; w = []
for n in a:
    x, y = a[n], b.get(n, {}); gx, gy = gap(x), gap(y); both = x.get("status") == y.get("status") == "optimal"
    note = ""
    if both:
        w.append(f(y, "work_units") / f(x, "work_units"))
        if abs(f(x, "objective") - f(y, "objective")) > 1e-5 * (1 + abs(f(x, "objective"))): note = "DIFFERENT"; bad += 1
    print(f"{n:24s} {x.get('status','none'):11s} {y.get('status','none'):11s} gap {gx:9.3f} {gy:9.3f} work {(f(x,'work_units') or 0):.2e} {(f(y,'work_units') or 0):.2e} nodes {x.get('nodes','-'):>6s} {y.get('nodes','-'):>6s} {y.get('check_ok','')} {note}")
s = lambda o: sum(d.get("status") == "optimal" for d in o.values())
print("optimal", s(a), s(b), "different", bad, "geo work where both", math.exp(sum(map(math.log, w)) / max(1, len(w))), "better gap", sum(gap(b[n]) < gap(a[n]) - 1e-6 for n in a if n in b), "worse", sum(gap(b[n]) > gap(a[n]) + 1e-6 for n in a if n in b))
