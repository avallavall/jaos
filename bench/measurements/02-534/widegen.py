"""usage: widegen.py KIND N SEED OUT: a model with one quadratic row over N columns: diag, chain or ball with integers"""
import random, sys
k, n, r = sys.argv[1], int(sys.argv[2]), random.Random(int(sys.argv[3]))
out = ["NAME W", "ROWS", " N obj", " L q", " G s", "COLUMNS"]
for j in range(n):
    if k == "int": out.append(" M%d 'MARKER' '%s'" % (j, "INTORG" if j % 100 == 0 else "INTEND"))
    out += [" x%d obj %d" % (j, -r.randint(1, 9)), " x%d s 1" % j]
if k == "int": out.append(" ME 'MARKER' 'INTEND'")
out += ["RHS", " rhs q %d" % n, " rhs s 1", "BOUNDS"] + [" LO b x%d -3" % j for j in range(n)] + [" UP b x%d 3" % j for j in range(n)]
out.append("QCMATRIX q")
for j in range(n):
    out.append(" x%d x%d %d" % (j, j, 4 if k == "chain" else r.randint(1, 3)))
    if k == "chain" and j + 1 < n: out += [" x%d x%d -1" % (j, j + 1), " x%d x%d -1" % (j + 1, j)]
open(sys.argv[4], "w").write("\n".join(out + ["ENDATA"]) + "\n")
