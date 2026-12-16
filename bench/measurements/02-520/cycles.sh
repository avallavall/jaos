# cycles.sh SECONDS INSTANCE... — 02-506's cycles.py: the cycles a factorization takes inside the solver, HEAD against the working tree's src, both at once on the root LP alone
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tl=$1; shift
for t in HEAD wt; do
  D=~/j520/cy-$t; rm -rf $D; mkdir -p $D; (cd $R && git archive HEAD | tar -x -C $D)
  [ $t = wt ] && cp $R/src/*.c $R/src/*.h $D/src/
  python3 $S/../02-506/cycles.py $D/src/lu.c && (cd $D && make -s build/cli/jaos > build.log 2>&1) || { tail -3 $D/build.log; exit 1; }
done
O="--threads 1 --time-limit $tl --node-limit 1 --opt mip_cut_rounds=0 --opt mip_cover_rounds=0 --opt mip_mir_rounds=0 --opt mip_clique_rounds=0 --opt mip_heuristics=false --opt mip_dive_heuristic=0 --opt mip_feaspump=0 --opt mip_rins=0 --opt mip_reliability=0 --opt mip_zi_round=false"
for i in "$@"; do
  for t in HEAD wt; do ( ~/j520/cy-$t/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$i.mps $O > ~/j520/cy-$t.$i 2>&1 ) & done; wait
  for t in HEAD wt; do grep FACTOR ~/j520/cy-$t.$i | awk -v t=$t -v i=$i -v it="$(grep -m1 '^iterations' ~/j520/cy-$t.$i | cut -d' ' -f2)" '{printf "%-22s %-5s iterations %7s factorizations %5s Mcycles each %8.2f share %5.1f%%\n", i, t, it, $3, $5/$3, 100*$5/$7}'; done
done
