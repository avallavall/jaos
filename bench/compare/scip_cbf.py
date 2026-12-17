# SPDX-License-Identifier: Apache-2.0
import sys

from pyscipopt import Model, quicksum

from cbf import read_cbf


def cone(m, kind, e):
    if kind == "F":
        return
    if kind == "L+":
        for v in e:
            m.addCons(v >= 0)
    elif kind == "L-":
        for v in e:
            m.addCons(v <= 0)
    elif kind == "L=":
        for v in e:
            m.addCons(v == 0)
    elif kind == "Q":
        m.addCons(e[0] >= 0)
        m.addCons(e[0] * e[0] >= quicksum(v * v for v in e[1:]))
    elif kind == "QR":
        m.addCons(e[0] >= 0)
        m.addCons(e[1] >= 0)
        m.addCons(2 * e[0] * e[1] >= quicksum(v * v for v in e[2:]))
    else:
        raise ValueError(f"cone {kind} is not read here")


def build(cbf):
    m = Model()
    n = sum(size for _, size in cbf["var"])
    ints = set(cbf["int"])
    x = [m.addVar(lb=None, vtype="I" if j in ints else "C") for j in range(n)]
    at = 0
    for kind, size in cbf["var"]:
        cone(m, kind, x[at:at + size])
        at += size
    nrow = sum(size for _, size in cbf["con"])
    rows = [[] for _ in range(nrow)]
    for i, j, a in cbf["a"]:
        rows[i].append((j, a))
    b = [0.0] * nrow
    for i, v in cbf["b"]:
        b[i] = v
    expr = [quicksum(a * x[j] for j, a in rows[i]) + b[i] for i in range(nrow)]
    at = 0
    for kind, size in cbf["con"]:
        cone(m, kind, expr[at:at + size])
        at += size
    obj = quicksum(a * x[j] for j, a in cbf["obja"]) + cbf["objb"]
    m.setObjective(obj, "maximize" if cbf["sense"] == "MAX" else "minimize")
    return m


m = build(read_cbf(sys.argv[1]))
m.hideOutput()
m.setParam("limits/time", float(sys.argv[2]))
m.setParam("limits/gap", 1e-6)
m.setParam("parallel/maxnthreads", 1)
m.optimize()
obj = m.getObjVal() if m.getNSols() > 0 else float("nan")
print(f"{m.getStatus()}\t{obj!r}\t{m.getNNodes()}\t{m.getSolvingTime():.3f}")
