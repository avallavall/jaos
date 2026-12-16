# mapmin.sh — LU_MAP_MIN again with the machine idle: jm_lu_factor over ~/j520/bin's bases, ms a factorization, the fastest and the slowest of six and of four rounds, in two groups of values; then 02-506's cycles.py inside the solver at 64, 24 and 16, the root LP alone, the three at once, two rounds; mapmin.txt
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=$(mktemp -d ~/j520/min-XXXXXX)
(cd $R && make -s build/release/libjaos.a > $W/build.log 2>&1) || { tail -3 $W/build.log; exit 1; }
group() {
  n=$1; shift
  for c in "$@"; do
    sed "s/^\(constexpr int64_t LU_MAP_MIN = \).*/\1$c;/" $R/src/lu.c > $W/lu-$c.c
    gcc-14 -std=c23 -O3 -flto -ffp-contract=off -DNDEBUG -pthread -I$R/include -I$R/src -o $W/b-$c $S/../02-506/fbench.c $W/lu-$c.c $R/build/release/libjaos.a -lm 2> /dev/null || exit 1
  done
  for i in $(cat $S/list6.txt); do
    printf '%-20s' $i
    for q in $(seq $n); do for c in "$@"; do echo "$c $($W/b-$c ~/j520/bin/$i.bin 4)"; done; done > $W/raw
    for c in "$@"; do printf '  %s %s' $c "$(awk -v c=$c '$1==c{print $NF}' $W/raw | sort -n | sed -n '1p;$p' | paste -sd-)"; done
    echo
  done
}
group 6 16 24 32 64 128
group 4 4 8 12 16 24
for t in 64 24 16; do
  D=$W/$t; mkdir -p $D; (cd $R && git archive HEAD | tar -x -C $D); cp $R/src/*.c $R/src/*.h $D/src/
  sed -i "s/^\(constexpr int64_t LU_MAP_MIN = \).*/\1$t;/" $D/src/lu.c
  python3 $S/../02-506/cycles.py $D/src/lu.c && (cd $D && make -s build/cli/jaos > build.log 2>&1) || { tail -3 $D/build.log; exit 1; }
done
O="--threads 1 --time-limit 60 --node-limit 1 --opt mip_cut_rounds=0 --opt mip_cover_rounds=0 --opt mip_mir_rounds=0 --opt mip_clique_rounds=0 --opt mip_heuristics=false --opt mip_dive_heuristic=0 --opt mip_feaspump=0 --opt mip_rins=0 --opt mip_reliability=0 --opt mip_zi_round=false"
for i in snp-02-004-104 radiationm40-10-02 mzzv11 ex9 dano3_3; do for r in 1 2; do
  for t in 64 24 16; do ( $W/$t/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$i.mps $O > $W/o.$t 2>&1 ) & done; wait
  for t in 64 24 16; do grep FACTOR $W/o.$t | awk -v t=$t -v i=$i -v it="$(grep -m1 '^iterations' $W/o.$t | cut -d' ' -f2)" '{printf "%-22s %-5s iterations %7s factorizations %5s Mcycles each %8.2f share %5.1f%%\n", i, t, it, $3, $5/$3, 100*$5/$7}'; done
done; done
