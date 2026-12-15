# runsweep.sh — the jump's CPU seconds with MIP_FJ_SORT_RUN at 4, 8, 16 and 32, the arms of an instance side by side
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
for v in 4 8 16 32; do
  T=~/j517/run$v
  [ -x $T/build/cli/jaos ] && continue
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  cp $R/src/*.c $R/src/*.h $T/src/
  sed -i "s/^constexpr int64_t MIP_FJ_SORT_RUN = 16;/constexpr int64_t MIP_FJ_SORT_RUN = $v;/" $T/src/mip.c
  grep -q "MIP_FJ_SORT_RUN = $v;" $T/src/mip.c || exit 1
  python3 $S/billlog.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
O=~/j517/sweep; rm -rf $O; mkdir -p $O
one() {
  ( ulimit -v 3500000; JAOS_FJ_ONLY=1 ~/j517/run$2/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 200 --log summary 2>&1 | grep -E '^fjbill:' > $O/$1.$2 )
}
export -f one; export R O
for n in "$@"; do for v in 4 8 16 32; do echo "$n $v"; done; done | xargs -P 4 -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  printf '%-22s' $n
  for v in 4 8 16 32; do printf ' run %2d: %s s, ops %s |' $v "$(awk '{s += $19} END {printf "%.2f", s}' $O/$n.$v)" "$(awk '{s += $7} END {print s}' $O/$n.$v)"; done
  echo
done | tee $S/runsweep.txt
