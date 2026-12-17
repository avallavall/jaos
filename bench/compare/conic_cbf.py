# SPDX-License-Identifier: Apache-2.0
"""Solve a continuous CBF file with Clarabel or ECOS, one thread.

    python3 conic_cbf.py clarabel|ecos FILE SECONDS

Prints status, objective, iterations and the seconds of the setup and the
solve, the reading left out. Both take min c'x with b - Ax in a product of
cones: equalities, then non-negative rows, then second-order cones. A rotated
cone 2 e0 e1 >= |r|^2 is the cone of ((e0 + e1)/sqrt(2), (e0 - e1)/sqrt(2), r).
"""
import math
import sys
import time

import numpy as np
from scipy import sparse

from cbf import read_cbf

solver, path, limit = sys.argv[1], sys.argv[2], float(sys.argv[3])
cbf = read_cbf(path)
n = sum(size for _, size in cbf["var"])
m = sum(size for _, size in cbf["con"])
rows = [[] for _ in range(m)]
for i, j, v in cbf["a"]:
    rows[i].append((j, v))
const = [0.0] * m
for i, v in cbf["b"]:
    const[i] = v
zero, pos, soc = [], [], []


def scaled(e, f):
    return [(j, v * f) for j, v in e[0]], e[1] * f


def plus(a, b, f):
    d = dict(a[0])
    for j, v in b[0]:
        d[j] = d.get(j, 0.0) + f * v
    return list(d.items()), a[1] + f * b[1]


def add(kind, e):
    if kind == "L=":
        zero.extend(e)
    elif kind == "L+":
        pos.extend(e)
    elif kind == "L-":
        pos.extend(scaled(x, -1.0) for x in e)
    elif kind == "Q":
        soc.append(e)
    elif kind == "QR":
        h = math.sqrt(0.5)
        soc.append([scaled(plus(e[0], e[1], 1.0), h),
                    scaled(plus(e[0], e[1], -1.0), h)] + e[2:])
    elif kind != "F":
        raise ValueError(f"cone {kind} is not read here")


at = 0
for kind, size in cbf["var"]:
    add(kind, [([(j, 1.0)], 0.0) for j in range(at, at + size)])
    at += size
at = 0
for kind, size in cbf["con"]:
    add(kind, [(rows[i], const[i]) for i in range(at, at + size)])
    at += size


def matrix(e):
    r, c, v = [], [], []
    for i, (row, _) in enumerate(e):
        for j, a in row:
            r.append(i)
            c.append(j)
            v.append(-a)
    return (sparse.csc_matrix((v, (r, c)), shape=(len(e), n)),
            np.array([b for _, b in e], dtype=float))


sign = -1.0 if cbf["sense"] == "MAX" else 1.0
c = np.zeros(n)
for j, v in cbf["obja"]:
    c[j] += sign * v
flat = [x for e in soc for x in e]
if solver == "clarabel":
    import clarabel
    A, b = matrix(zero + pos + flat)
    cones = [clarabel.ZeroConeT(len(zero)), clarabel.NonnegativeConeT(len(pos))]
    cones += [clarabel.SecondOrderConeT(len(e)) for e in soc]
    s = clarabel.DefaultSettings()
    s.verbose = False
    s.max_threads = 1
    s.time_limit = limit
    t = time.monotonic()
    r = clarabel.DefaultSolver(sparse.csc_matrix((n, n)), c, A, b, cones, s).solve()
    t = time.monotonic() - t
    status, x, it = str(r.status), np.array(r.x), r.iterations
    status = {"Solved": "optimal", "MaxTime": "time_limit"}.get(status, status)
else:
    import ecos
    G, h = matrix(pos + flat)
    A, b = matrix(zero)
    d = {"l": len(pos), "q": [len(e) for e in soc]}
    t = time.monotonic()
    r = ecos.solve(c, G, h, d, A, b, verbose=False) if zero else \
        ecos.solve(c, G, h, d, verbose=False)
    t = time.monotonic() - t
    x, it = np.array(r["x"]), r["info"]["iter"]
    status = {0: "optimal"}.get(r["info"]["exitFlag"], r["info"]["infostring"])
    if t > limit:
        status = "time_limit"
obj = sign * float(c @ x) + cbf["objb"]
print(f"{status.replace(' ', '_')}\t{obj!r}\t{it}\t{t:.3f}")
