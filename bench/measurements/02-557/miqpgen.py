"""miqpgen.py OUT : writes 40 mixed-integer convex QPs in LP format to the folder OUT, ten of each kind: portfolios with a cardinality row, lot sizing with quadratic production costs, facility location with congestion, and whole-number least squares under knapsacks"""
import os, random, sys

def lin(t): return " ".join("%+g %s" % (c, v) for v, c in t if c) or "0 z"

def write(path, cost, quad, rows, bounds, bins, ints):
    with open(path, "w", newline="\n") as f:
        f.write("Minimize\n obj: " + lin(cost) + " + [ " + " ".join(
            "%+g %s" % (c, v + "^2" if v == w else v + " * " + w) for (v, w), c in quad.items() if c) + " ] / 2\nSubject To\n")
        for k, (t, s, b) in enumerate(rows): f.write(" r%d: %s %s %g\n" % (k, lin(t), s, b))
        f.write("Bounds\n" + "".join(" %g <= %s <= %g\n" % (l, v, u) for v, l, u in bounds))
        if bins: f.write("Binary\n " + " ".join(bins) + "\n")
        if ints: f.write("General\n " + " ".join(ints) + "\n")
        f.write("End\n")

def portfolio(r, p, n):
    F = [[r.randint(-3, 3) for _ in range(n)] for _ in range(4)]
    q = {}
    for i in range(n):
        for j in range(i, n):
            c = sum(f[i] * f[j] for f in F) + (r.randint(4, 12) if i == j else 0)
            q["x%d" % i, "x%d" % j] = c if i == j else 2 * c
    x, y = ["x%d" % i for i in range(n)], ["y%d" % i for i in range(n)]
    rows = [([(v, 1) for v in x], "=", 1), ([(v, 1) for v in y], "<=", 4)]
    for a, b in zip(x, y):
        rows += [([(a, 1), (b, -.5)], "<=", 0), ([(a, 1), (b, -.125)], ">=", 0)]
    write(p, [(v, -r.randint(0, 8) / 4) for v in x], q, rows, [(v, 0, 1) for v in x], y, [])

def lots(r, p, n):
    cost, q, rows, b, bins = [], {}, [], [], []
    for t in range(n):
        d = r.randint(2, 12)
        cost += [("p%d" % t, r.randint(1, 4)), ("s%d" % t, r.randint(1, 3)), ("y%d" % t, r.randint(20, 60))]
        q["p%d" % t, "p%d" % t] = r.choice([.125, .25, .5])
        rows += [([("p%d" % t, 1), ("s%d" % t, -1)] + ([("s%d" % (t - 1), 1)] if t else []), "=", d),
                 ([("p%d" % t, 1), ("y%d" % t, -30)], "<=", 0)]
        b += [("p%d" % t, 0, 30), ("s%d" % t, 0, 40)]; bins.append("y%d" % t)
    write(p, cost, q, rows, b, bins, [])

def sites(r, p, n):
    m, cost, q, rows, b = n // 2 + 1, [], {}, [], []
    cap = [r.randint(12, 24) for _ in range(m)]
    for i in range(m): cost.append(("y%d" % i, r.randint(20, 50))); q["l%d" % i, "l%d" % i] = .25; b.append(("l%d" % i, 0, 40))
    for j in range(n):
        rows.append(([("x%d_%d" % (i, j), 1) for i in range(m)], "=", r.randint(2, 7)))
        cost += [("x%d_%d" % (i, j), r.randint(1, 9)) for i in range(m)]; b += [("x%d_%d" % (i, j), 0, 7) for i in range(m)]
    for i in range(m):
        rows += [([("x%d_%d" % (i, j), 1) for j in range(n)] + [("l%d" % i, -1)], "=", 0), ([("l%d" % i, 1), ("y%d" % i, -cap[i])], "<=", 0)]
    write(p, cost, q, rows, b, ["y%d" % i for i in range(m)], [])

def squares(r, p, n):
    x, q, cost = ["x%d" % i for i in range(n)], {}, []
    A = [[r.randint(-3, 3) for _ in range(n)] for _ in range(n)]
    t = [r.randint(-9, 9) for _ in range(n)]
    for i in range(n):
        cost.append((x[i], -2 * sum(A[k][i] * t[k] for k in range(n))))
        for j in range(i, n):
            c = 2 * sum(A[k][i] * A[k][j] for k in range(n)); q[x[i], x[j]] = c if i == j else 2 * c
    rows = [([(v, r.randint(1, 12)) for v in x], "<=", r.randint(2 * n, 6 * n)) for _ in range(3)]
    write(p, cost, q, rows, [(v, 0, 6) for v in x], [], x)

out = sys.argv[1]; os.makedirs(out, exist_ok=True)
for kind, sizes in ((portfolio, (12, 24)), (lots, (10, 24)), (sites, (6, 12)), (squares, (6, 11))):
    for k in range(10):
        r = random.Random("%s %d" % (kind.__name__, k))
        kind(r, "%s/%s-%d.lp" % (out, kind.__name__, k), sizes[0] + (sizes[1] - sizes[0]) * k // 9)
