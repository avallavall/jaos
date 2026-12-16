# sweep.sh — the constants of the lifting solver, one changed at a time in a copy built for it: the exact part of 35 Netlib models and of the four longest (best of two solves less the same solve without --exact), and seven exact MIPs; other jobs shared the machine
L="25fv47 bnl2 cycle czprob d2q06c d6cube degen2 degen3 dfl001 fit1p ganges gfrd-pnc greenbea greenbeb grow7 grow15 grow22 maros maros-r7 modszk1 nesm perold pilot pilot-ja pilot-we pilot4 pilot87 pilotnov scfxm3 scrs8 scsd8 sctap3 ship12l sierra stair standmps stocfor2 wood1p woodw"
run() { # label sed
  rm -f /tmp/sw/*; mkdir -p /tmp/sw; cp -r src include cli Makefile tools /tmp/sw/ 2>/dev/null
  sed -i "$2" /tmp/sw/src/verify.c /tmp/sw/src/dixon.c
  (cd /tmp/sw && make -j8 build/cli/jaos > make.log 2>&1) || tail -3 /tmp/sw/make.log
  python3 -I - "$1" /tmp/sw/build/cli/jaos $L <<'X'
import subprocess, sys, time
tool = sys.argv[2]; tot = {"lp": 0.0, "big": 0.0, "mip": 0.0}
for n in sys.argv[3:]:
    f = "bench/instances/%s.mps" % n
    t = min(subprocess.run([tool, "solve", f, "--exact", "--exact-decimal", "--quiet"], capture_output=True) and 0 or 0 for _ in range(0)) if False else None
    best = 1e9; base = 1e9
    for _ in range(2):
        a = time.monotonic(); subprocess.run([tool, "solve", f, "--exact", "--exact-decimal", "--quiet"], capture_output=True); b = time.monotonic()
        subprocess.run([tool, "solve", f, "--quiet"], capture_output=True); c = time.monotonic()
        best = min(best, b - a); base = min(base, c - b)
    k = "big" if n in ("maros-r7", "pilot87", "pilot", "d2q06c") else "lp"
    tot[k] += best - base
for n in ("misc07", "l152lav", "blend2", "gen", "stein27", "dcmulti", "khb05250"):
    f = "bench/instances-miplib/%s.mps" % n
    a = time.monotonic(); subprocess.run([tool, "solve", f, "--exact", "--exact-decimal", "--quiet", "--threads", "1"], capture_output=True); tot["mip"] += time.monotonic() - a
print("%-22s exact part: 35 models %6.2f s, the four large %6.2f s; seven MIPs %6.2f s" % (sys.argv[1], tot["lp"], tot["big"], tot["mip"]), flush=True)
X
}
for t in 2 8 16 24 48 96; do run "rows $t" "s/VERIFY_LIFT_ROWS = 24/VERIFY_LIFT_ROWS = $t/"; done
for t in 0.1 0.6 2.0; do run "dense $t" "s/DIXON_DENSE = 0.3/DIXON_DENSE = $t/"; done
for t in 4 32; do run "first $t" "s/DIXON_FIRST = 12/DIXON_FIRST = $t/"; done
for t in 1 16; do run "columns $t" "s/DIXON_COLUMNS = 4/DIXON_COLUMNS = $t/"; done
for t in 8 60; do run "fold $t" "s/DIXON_FOLD = 32/DIXON_FOLD = $t/"; done
