# mapsweep.sh — the working tree's jm_lu_factor over ~/j520/bin's bases with LU_MAP_MIN and LU_MAP_ROWS moved one at a time, ms a factorization, the best of three runs of four passes; mapsweep.txt
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=~/j520/ms; rm -rf $W; mkdir -p $W
(cd $R && make -s build/release/libjaos.a > $W/build.log 2>&1) || { tail -3 $W/build.log; exit 1; }
v="64,8 16,8 32,8 128,8 512,8 64,2 64,4 64,16 64,32"
for c in $v; do
  IFS=, read m r <<< "$c"
  sed "s/^\(constexpr int64_t LU_MAP_MIN = \).*/\1$m;/; s/^\(constexpr int64_t LU_MAP_ROWS = \).*/\1$r;/" $R/src/lu.c > $W/lu-$c.c
  gcc-14 -std=c23 -O3 -flto -ffp-contract=off -DNDEBUG -pthread -I$R/include -I$R/src -o $W/b-$c $S/../02-506/fbench.c $W/lu-$c.c $R/build/release/libjaos.a -lm 2> /dev/null || exit 1
done
printf '%-20s' "MIN,ROWS"; printf ' %9s' $v; echo
for i in $(cat $S/list6.txt); do
  printf '%-20s' $i; h=
  for c in $v; do
    o=$(for q in 1 2 3; do $W/b-$c ~/j520/bin/$i.bin 4; done)
    h="$h $(awk '{print $6}' <<< "$o" | sort -u)"
    printf ' %9.2f' $(awk '{print $NF}' <<< "$o" | sort -n | head -1)
  done
  echo "  hashes $(tr ' ' '\n' <<< "$h" | grep . | sort -u | wc -l)"
done
