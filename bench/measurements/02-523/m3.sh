# m3.sh — the 24 MIPLIB 3 instances of make miplib under --exact --exact-decimal, one thread, 60 s each, two at a time; miplib3.txt has the status, the exact objective, the second tree's nodes and how they closed, and the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
(cd $R && make -s build/cli/jaos) || exit 1
one() {
  $R/build/cli/jaos solve $R/bench/instances-miplib/$1.mps --threads 1 --exact --exact-decimal --time-limit 60 --log summary 2>&1 | awk -v n=$1 '
    /^exact: (optimum|infeasibility) proved/ {for (i = 1; i <= NF; i++) {if ($i == "nodes," || $i == "nodes") {if (!t) t = $(i - 1)} if ($i == "bound,") b = $(i - 5); if ($i == "ray,") r = $(i - 4)} e = $(NF - 3)}
    /^(status|objective_exact|bound|time) / {v[$1] = $2}
    END {printf "%-10s %-10s %-24s tree %7s by-bound %6s by-ray %6s exact %5s bound %-20s secs %6.2f\n", n, v["status"], (length(v["objective_exact"]) > 24 ? "ratio" : v["objective_exact"]), t ? t : "-", t ? b : "-", t ? r : "-", t ? e : "-", v["bound"], v["time"]}'
}
export -f one; export R
ls $R/bench/instances-miplib/*.mps | xargs -n 1 basename | sed 's/\.mps$//' | xargs -n 1 -P 2 bash -c 'one "$0"' | sort | tee $S/miplib3.txt
