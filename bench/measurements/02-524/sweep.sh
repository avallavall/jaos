# sweep.sh SECONDS BITS,ROUNDS... -- INSTANCE... — the exact tree on MIPLIB 3 instances with EXACT_MIP_CUT_BITS and EXACT_MIP_CUT_ROUNDS moved, --exact-decimal, one thread, three at a time; a line each with the status, the root after its cuts, the cuts kept, the nodes of the exact tree, the nodes solved exactly, the bound and the seconds; bits.txt (30 s, rounds at 6), rounds.txt (30 s, bits at 14) and hard.txt (60 s)
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=$(mktemp -d ~/j522/sweep-XXXXXX); export R W
export L=$1; shift; V=()
while [ "$1" != -- ]; do V+=("$1"); shift; done; shift
for v in "${V[@]}"; do
  IFS=, read b n <<< "$v"; mkdir -p $W/$v
  (cd $R && git archive HEAD | tar -x -C $W/$v); cp $R/src/*.c $R/src/*.h $W/$v/src/
  sed -i "s/^\(constexpr int EXACT_MIP_CUT_BITS = \).*/\1$b;/; s/^\(constexpr int EXACT_MIP_CUT_ROUNDS = \).*/\1$n;/" $W/$v/src/exactmip.c
  (cd $W/$v && make -s build/cli/jaos > build.log 2>&1) || { grep -m3 error $W/$v/build.log; exit 1; }
done
one() {
  $W/$2/build/cli/jaos solve $R/bench/instances-miplib/$1.mps --threads 1 --exact --exact-decimal --time-limit $L --log summary 2>&1 | awk -v i=$1 -v b=$2 '
    /^exact: root/ {for (k = 1; k <= NF; k++) if ($k == "after") r = $(k - 1); kept = $(NF - 1)}
    /^exact: optimum/ {for (k = 1; k <= NF; k++) if ($k == "nodes," && !t) t = $(k - 1); e = $(NF - 3)}
    /^(status|time|nodes|bound) / {v[$1] = $2}
    END {printf "%-9s %-6s %-11s root %-18s kept %-3s nodes %-8s exact %-5s bound %-20s secs %.2f\n", i, b, v["status"], r, kept, t ? t : v["nodes"], e, v["bound"], v["time"]}'
}
export -f one
for i in "$@"; do for v in "${V[@]}"; do echo $i $v; done; done | xargs -P 3 -n 2 bash -c 'one "$0" "$1"' | sort
