"""usage: psratio.py A B: per-instance ratio of work and iterations B/A, totals and the extremes"""
import sys, re, math
def rd(p):
    o = {}
    for l in open(p):
        m = re.search(r"work=(\d+)", l); i = re.search(r"iters=(\d+)", l); q = re.search(r"presolve=\S+->(\S+)", l)
        if m: o[l.split()[0]] = (int(m[1]), int(i[1]) if i else 0, q[1] if q else "", l.split()[1], "ok" if "checker=ok" in l or "checker" not in l else "BAD")
    return o
a, b = rd(sys.argv[1]), rd(sys.argv[2]); r = []
for n in a:
    if n not in b: print("missing", n); continue
    if a[n][3:] != b[n][3:]: print("DIFFERS", n, a[n], b[n])
    r.append((b[n][0] / max(a[n][0], 1), n))
r.sort(); same = sum(a[n][2] == b[n][2] for _, n in r)
tot = sum(b[n][0] for _, n in r) / sum(a[n][0] for _, n in r); geo = math.exp(sum(math.log(x) for x, _ in r) / len(r))
print(f"{len(r)} total {tot:.3f} geo {geo:.3f} unchanged size {same} iters {sum(b[n][1] for _, n in r)/max(1,sum(a[n][1] for _, n in r)):.3f}")
show = lambda q: " ".join(f"{n} {x:.2f}" for x, n in q)
print("best ", show(r[:9])); print("worst", show(r[::-1][:9]))
