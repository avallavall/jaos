"""usage: psshare.py A B...: for pairs (A, B) the share of rows+cols removed beside the work ratio, sorted by share, with running geometric means from the top"""
import sys, re, math
def rd(p):
    o = {}
    for l in open(p):
        m = re.search(r"work=(\d+)", l); q = re.search(r"presolve=\S+->(\d+)/(\d+)/(\d+)", l)
        if m and q: o[l.split()[0]] = (int(m[1]), *map(int, q.groups()))
    return o
r = []
for a, b in zip(sys.argv[1::2], sys.argv[2::2]):
    A, B = rd(a), rd(b)
    for n in A:
        if n in B and A[n][1:] != B[n][1:]:
            s = 1 - (B[n][1] + B[n][2]) / max(1, A[n][1] + A[n][2]); r.append((s, 1 - B[n][3] / max(1, A[n][3]), B[n][0] / max(1, A[n][0]), n, A[n][0]))
r.sort(reverse=True); g = 0.0
for k, (s, z, x, n, w) in enumerate(r, 1):
    g += math.log(x); print(f"{n:12s} rows+cols {100*s:5.1f}% nz {100*z:5.1f}% work {x:5.2f} running geo {math.exp(g/k):.3f}  ({w:.2g})")
