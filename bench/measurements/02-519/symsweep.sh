# symsweep.sh INSTANCE... — symlog.py on the working tree's src with SYM_SORT_RUN at 4, 8, 16 and 32, the search alone, one at a time; symsweep.txt has the seconds of each
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
for v in 4 8 16 32; do
  T=~/j519/sweep$v; rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  cp $R/src/*.c $R/src/*.h $T/src/
  sed -i "s/^constexpr int64_t SYM_SORT_RUN = 16;/constexpr int64_t SYM_SORT_RUN = $v;/" $T/src/symmetry.c
  grep -q "SYM_SORT_RUN = $v;" $T/src/symmetry.c || exit 1
  python3 $S/symlog.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
for n in "$@"; do
  d=instances-miplib2017-bench; [ -f $R/bench/instances-miplib/$n.mps ] && d=instances-miplib
  printf '%-20s' $n
  for v in 4 8 16 32; do ~/j519/sweep$v/build/cli/jaos solve $R/bench/$d/$n.mps --threads 1 --log summary 2>&1 | awk -v v=$v '/^sym:/ {printf "  run %2d: %7.3f s hash %s", v, $13, $11}'; done
  echo
done | tee $S/symsweep.txt
