# longqp.py CHAIN FREE > model.lp: a convex QP whose optimality system has CHAIN columns tied in a chain, whose exact values take about 107 CHAIN bits, and FREE columns that stand alone
import random, sys
n, free = int(sys.argv[1]), int(sys.argv[2])
r = random.Random(7)
f = lambda: repr(r.uniform(0.5, 1.5))
out = ["minimize", " obj:"]
out += [" - %s x%d" % (f(), j) for j in range(n)]
out += [" - %s y%d" % (f(), j) for j in range(free)]
out.append(" + [")
out += [" + %s x%d ^ 2" % (repr(4 + r.random()), j) for j in range(n)]
out += [" + %s x%d * x%d" % (f(), j, j + 1) for j in range(n - 1)]
out += [" + y%d ^ 2" % j for j in range(free)]
out.append(" ] / 2")
out += ["subject to", " c: x0 <= 100", "bounds"]
out += [" -100 <= x%d <= 100" % j for j in range(n)]
out += [" -100 <= y%d <= 100" % j for j in range(free)]
out.append("end")
print("\n".join(out))
