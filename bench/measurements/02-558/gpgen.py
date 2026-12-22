"""gpgen.py SEED OUT.cbf [infeasible|unbounded] : a geometric program whose
answer is known.

min c'x  subject to  sum_k exp(a_ik'x + b_ik) <= 1  for every i.

It draws the point x, the exponents a, the weights p_i of each posynomial
(positive, summing 1) and the multipliers y_i > 0 of the constraints, and
sets b_ik = ln p_ik - a_ik'x and c = -sum_i y_i sum_k p_ik a_ik. The point
meets every constraint with equality and the gradient conditions with y, and
the program is convex, so x is optimal and the optimum is c'x. Some
constraints are drawn slack: their p_i sums less than 1 and their y_i is 0.
Prints the optimum.

infeasible adds the monomials exp(g) <= 1 and exp(d - g) <= 1 for an affine g
and d > 0, which no point meets. unbounded adds a variable of cost -1 whose
exponents are all negative, so it grows for ever."""
import math, random, sys

def spoil(seed, kind, n, c, rows):
    r = random.Random(seed + 1)
    if kind == "infeasible":
        a = {j: r.choice((-2.0, -1.0, 1.0, 2.0))
             for j in r.sample(range(n), min(n, r.randint(1, 3)))}
        b, d = r.uniform(-2.0, 2.0), math.exp(r.uniform(-4.0, 1.0))
        rows.append([(a, b)])
        rows.append([({j: -v for j, v in a.items()}, d - b)])
        return n
    c.append(-1.0)
    for row in rows:
        for a, _ in row:
            if r.random() < 0.4:
                a[n] = r.choice((-2.0, -1.0, -0.5))
    return n + 1

def build(seed):
    r = random.Random(seed)
    n = r.choice((1, 2, 3, 5, 8, 15, 30, 60))
    wide = r.choice((1.0, 1.0, 4.0, 12.0))
    far = r.choice((0.0, 1.0, 5.0))
    x = [r.uniform(-far, far) for _ in range(n)]
    c = [0.0] * n
    rows = []
    for i in range(r.randint(1, 2 * n)):
        terms = r.randint(1, 5)
        w = [math.exp(r.uniform(-wide, 0.0)) for _ in range(terms)]
        slack = r.random() < 0.25
        total = sum(w) * (r.uniform(1.1, 5.0) if slack else 1.0)
        y = 0.0 if slack else math.exp(r.uniform(-2.0, 2.0))
        row = []
        for k in range(terms):
            p = w[k] / total
            a = {j: float(r.choice((-3, -2, -1, -0.5, 0.5, 1, 2, 3)))
                 for j in r.sample(range(n), min(n, r.randint(1, 3)))}
            row.append((a, math.log(p) - sum(v * x[j] for j, v in a.items())))
            for j, v in a.items():
                c[j] -= y * p * v
        rows.append(row)
    return n, c, rows, sum(u * v for u, v in zip(c, x))

def write(f, n, c, rows):
    terms = [t for row in rows for t in row]
    m, nt = len(rows), len(terms)
    f.write(f"VER\n3\n\nOBJSENSE\nMIN\n\nVAR\n{n + nt} 1\nF {n + nt}\n\n")
    f.write(f"CON\n{m + 3 * nt} {nt + 1}\nL- {m}\n" + "EXP 3\n" * nt)
    cost = [(j, v) for j, v in enumerate(c) if v != 0.0]
    if cost:
        f.write(f"\nOBJACOORD\n{len(cost)}\n")
        f.writelines(f"{j} {v!r}\n" for j, v in cost)
    a, b = [], [(i, -1.0) for i in range(m)]
    t = 0
    for i, row in enumerate(rows):
        for e, shift in row:
            a.append((i, n + t, 1.0))
            at = m + 3 * t
            a.append((at, n + t, 1.0))
            b.append((at + 1, 1.0))
            a.extend((at + 2, j, v) for j, v in sorted(e.items()))
            if shift != 0.0:
                b.append((at + 2, shift))
            t += 1
    f.write(f"\nACOORD\n{len(a)}\n")
    f.writelines(f"{i} {j} {v!r}\n" for i, j, v in a)
    f.write(f"\nBCOORD\n{len(b)}\n")
    f.writelines(f"{i} {v!r}\n" for i, v in b)

if __name__ == "__main__":
    n, c, rows, best = build(int(sys.argv[1]))
    if len(sys.argv) > 3:
        n, best = spoil(int(sys.argv[1]), sys.argv[3], n, c, rows), sys.argv[3]
    with open(sys.argv[2], "w") as f:
        write(f, n, c, rows)
    print(repr(best))
