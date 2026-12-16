# fb.sh REPS BIN... -- TREE... — jm_lu_factor of each tree (HEAD, or wt for the working tree) over ~/j520/bin's bases, best of REPS passes, one process at a time, three rounds, with 02-506's hash of L and U
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
reps=$1; shift; bins=
while [ "$1" != -- ]; do bins="$bins $1"; shift; done; shift
for rev in "$@"; do
  T=~/j520/t-$rev; rm -rf $T; mkdir -p $T
  (cd $R && git archive $([ $rev = wt ] && echo HEAD || echo $rev) | tar -x -C $T)
  [ $rev = wt ] && cp $R/src/*.c $R/src/*.h $T/src/
  (cd $T && make -s build/release/libjaos.a > build.log 2>&1) || { grep -m5 error $T/build.log; exit 1; }
  gcc-14 -std=c23 -O3 -flto -ffp-contract=off -DNDEBUG -pthread -I$T/include -I$T/src -g -o ~/j520/bench-$rev $S/../02-506/fbench.c $T/src/lu.c $T/build/release/libjaos.a -lm 2> /dev/null || exit 1
done
for r in 1 2 3; do for b in $bins; do for rev in "$@"; do
  printf "%-6s %-22s " $rev $b; ~/j520/bench-$rev ~/j520/bin/$b.bin $reps
done; done; done
