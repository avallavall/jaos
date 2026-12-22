"""gpfuzz.py JAOS SEED COUNT [clarabel|infeasible|unbounded]: gpgen.py's
programs solved, against their known answer. One line for each program JAOS does not end optimal or
misses by more than 1e-7 relative, then the largest error, the iterations and
the same for Clarabel when it is asked for."""
import os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gpgen
jaos, seed, count = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
kind = sys.argv[4] if len(sys.argv) > 4 else ""
also, spoilt = kind == "clarabel", kind in ("infeasible", "unbounded")
if also:
    import clar
err, its, bad, cerr, cits, cbad = [], 0, 0, [], 0, 0
with tempfile.TemporaryDirectory() as d:
    f = os.path.join(d, "gp.cbf")
    for s in range(seed, seed + count):
        n, c, rows, best = gpgen.build(s)
        if spoilt:
            n = gpgen.spoil(s, kind, n, c, rows)
        with open(f, "w") as o:
            gpgen.write(o, n, c, rows)
        r = subprocess.run([jaos, "solve", f, "--threads", "1"],
                           capture_output=True, text=True)
        got = dict(l.split(None, 1) for l in r.stdout.splitlines()
                   if len(l.split(None, 1)) == 2)
        room = 1.0 + abs(best)
        its += int(got.get("iterations", "0").split()[0])
        if spoilt and got.get("status", "").strip() == kind:
            err.append(0.0)
        elif spoilt or got.get("status", "").strip() != "optimal":
            bad += 1
            print(s, "want", best, got.get("status"), r.stderr[:150].strip())
        else:
            err.append(abs(float(got["objective"]) - best) / room)
            if err[-1] > 1e-7:
                print(s, "want", best, "got", got["objective"])
        if also:
            st, v, k, _ = clar.solve(f)
            cits += k
            if st != "Solved":
                cbad += 1
            else:
                cerr.append(abs(v - best) / room)
def line(who, e, i, b):
    e = sorted(e)
    print(who, "optimal", len(e), "not", b, "iterations", i, "error median",
          "%.1e" % e[len(e) // 2], "most", "%.1e" % e[-1])
line("jaos", err, its, bad)
if also:
    line("clarabel", cerr, cits, cbad)
