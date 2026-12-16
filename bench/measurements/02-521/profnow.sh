# profnow.sh TAG INSTANCE... — 02-519's prof.c on the working tree's src, the root alone, one thread, 1200 s, three at a time; profTAG-INSTANCE.txt has the seconds by function, and the stacks stay in ~/j521/prof
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
P=$S/../02-519
tag=$1; shift
T=~/j521/prof-$tag; O=~/j521/prof; mkdir -p $O
[ -e $T ] && { echo "$T is there already"; exit 1; }
mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T); cp $R/src/*.c $R/src/*.h $T/src/
(cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
gcc-14 -O2 -shared -fPIC -o $O/prof.so $P/prof.c || exit 1
one() {
  ( ulimit -v 4500000; PROF_OUT=$O/$tag-$1.stacks LD_PRELOAD=$O/prof.so $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary > $O/$tag-$1.out 2>&1 )
  { grep -E '^(status|time|work_units)' $O/$tag-$1.out
    python3 $P/profread.py $T/build/cli/jaos $O/$tag-$1.stacks
    for f in submip_for_point fj_for_point jm_symmetry_find strong_probe; do echo "== under $f"; python3 $P/profread.py $T/build/cli/jaos $O/$tag-$1.stacks $f | head -20; done
  } > $S/prof$tag-$1.txt
}
export -f one; export R O T S P tag
printf '%s\n' "$@" | xargs -n 1 -P 3 bash -c 'one "$0"'
