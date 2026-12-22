# SPDX-License-Identifier: Apache-2.0
"""packfuzz.py's models under --exact: the answer against the plain tree's, and
the proof read by both checkers.

    python3 exactpack.py JAOS PROOFCHECK PACKFUZZ FIRST LAST DIR [decimal]
"""
import importlib.util
import random
import subprocess
import sys
from pathlib import Path


def lines(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    d = {}
    for ln in r.stdout.splitlines():
        k, _, v = ln.partition(" ")
        d.setdefault(k, v)
    return r.returncode, d, r.stderr


def main(jaos, judge, pack, first, last, folder, *more):
    spec = importlib.util.spec_from_file_location("packfuzz", pack)
    fuzz = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fuzz)
    kinds = (fuzz.routes, fuzz.machines, fuzz.choices, fuzz.bounds)
    d = Path(folder)
    d.mkdir(parents=True, exist_ok=True)
    seen = {"join": 0, "cut": 0, "side": 0}
    bad = n = 0
    for seed in range(int(first), int(last)):
        rng = random.Random(seed)
        m = fuzz.Model()
        kinds[seed % 4](rng, m)
        if more:
            m.rows = [(s, {j: round(v * 1.1, 6) for j, v in c.items()},
                       round(b * 1.1, 6)) for s, c, b in m.rows]
        mps, pf = d / "m.mps", d / "m.proof"
        fuzz.write(mps, m.cost, m.rows, m.lo, m.hi, m.whole)
        pf.unlink(missing_ok=True)
        _, a, _ = lines([jaos, "solve", mps, "--threads", "1", "--opt", "mip_gap=0"])
        _, b, err = lines([jaos, "solve", mps, "--threads", "1", "--exact", "--proof", pf,
                           "--time-limit", "120"]
                          + (["--exact-decimal"] if more else []))
        n += 1
        why = ""
        if a.get("status") != b.get("status"):
            why = "status %s, exact %s %s" % (a.get("status"), b.get("status"), err.strip())
        elif a["status"] == "optimal" and abs(float(a["objective"]) - float(b["objective"])) \
                > 1e-5 * max(1.0, abs(float(a["objective"]))):
            why = "objective %s, exact %s" % (a["objective"], b["objective"])
        elif pf.exists():
            text = pf.read_text()
            for k in seen:
                seen[k] += "\n" + k + " " in text
            rc, c, _ = lines([jaos, "check", mps, "--proof", pf])
            py = subprocess.run([sys.executable, "-I", judge, mps, pf],
                                capture_output=True, text=True)
            if rc != 0 or py.returncode != 0:
                why = "proof: %s line %s, python: %s" % (c.get("proof"), c.get("at_line"),
                                                         py.stdout.strip())
        else:
            why = "no proof written"
        if why:
            bad += 1
            print("seed", seed, why)
            mps.replace(d / ("bad%d.mps" % seed))
    print("%d models, %d differ; trees with join %d, cut %d, side %d"
          % (n, bad, seen["join"], seen["cut"], seen["side"]))
    return bad != 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
