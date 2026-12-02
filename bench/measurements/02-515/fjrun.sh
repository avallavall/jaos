S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j515/log
if [ ! -x $T/build/cli/jaos ]; then
  rm -rf $T; mkdir -p $T; (cd $R && git archive 2f3dca0f | tar -x -C $T)
  python3 $S/fjlog.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
fi
O=~/j515/fj; mkdir -p $O
one() {
  d=$1; n=$2; t=$3; f=$O/$n.out
  grep -q '^status' $f 2>/dev/null && return
  ( ulimit -v 2700000; timeout --foreground -s KILL $((t + 120)) $T/build/cli/jaos solve $R/bench/$d/$n.mps --threads 1 --node-limit 1 --time-limit $t --log summary 2>&1 | grep -E '^(fj:|swap:|status|time|nodes|heuristic_points|first_incumbent|work_units|root: relaxation)' > $f )
}
export -f one; export R O T
grep -v '^#' $R/bench/miplib.manifest | awk '{print $1}' | xargs -n 1 -P 3 bash -c 'one instances-miplib "$0" 60'
grep -v '^#' $R/bench/miplib2017-bench.manifest | awk '{print $1}' | xargs -n 1 -P 3 bash -c 'one instances-miplib2017-bench "$0" 120'
python3 $S/fjread.py $O > $O/read.txt 2>&1
cat $O/read.txt
