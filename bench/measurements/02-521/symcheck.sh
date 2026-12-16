# symcheck.sh INSTANCE... — symcheck.py on the working tree's src with HEAD's refinement beside it, the root alone with no heuristic and no cut, three at a time; a line each with the calls compared, or REFINE DIFFERS
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=$(mktemp -d ~/j521/symcheck-XXXXXX); T=$W/t; mkdir -p $T
(cd $R && git archive HEAD | tar -x -C $T); cp $T/src/symmetry.c $W/old.c; cp $R/src/*.c $R/src/*.h $T/src/
python3 $S/symcheck.py $T $W/old.c || exit 1
(cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
one() {
  f=$(ls $R/bench/instances-miplib/$1.mps $R/bench/instances-miplib2017/$1.mps $R/bench/instances-miplib2017-bench/$1.mps 2>/dev/null | head -1)
  $T/build/cli/jaos solve $f --threads 1 --node-limit 1 --opt mip_heuristics=false --opt mip_feaspump=0 --opt mip_cut_rounds=0 > $W/$1.out 2> $W/$1.err
  echo "$1 $(grep -m1 DIFFERS $W/$1.err) $(grep '^refinements' $W/$1.err | tail -1) $(grep -m1 '^symmetry_generators' $W/$1.out)"
}
export -f one; export R T W
printf '%s\n' "$@" | xargs -n 1 -P 3 bash -c 'one "$0"'
