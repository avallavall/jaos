S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
I=$R/bench/instances-miplib2017-bench/swath1.mps
set -e
for v in head nodx; do
  T=~/j514/$v; rm -rf $T; mkdir -p $T; (cd $R && git archive ebff1f81 | tar -x -C $T)
  [ $v = nodx ] && python3 $S/swv.py $T nodx > /dev/null
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
set +e
one() {
  tag=$1; v=$2; shift 2
  ( ulimit -v 5000000; ~/j514/$v/build/cli/jaos solve $I --threads 1 --log summary --work-limit 40000000000 --time-limit 900 "$@" > ~/j514/sw-$tag.out 2>&1 )
  echo "$tag $(grep -E '^(status|nodes|work_units|bound|incumbent|first_incumbent|time)' ~/j514/sw-$tag.out | tr '\n' ' ') | $(grep -m1 '^root: relaxation' ~/j514/sw-$tag.out | cut -c1-60)"
}
one head head &
one head-cut head --cutoff 379.0713 &
one nodx nodx &
one nodx-cut nodx --cutoff 379.0713 &
wait
one restart head --restart &
one cut20 head --cut-rounds 20 &
one cut20-restart head --cut-rounds 20 --restart &
wait
one cut2 head --cut-rounds 2 &
one cut3 head --cut-rounds 3 &
one cut5 head --cut-rounds 5 &
one cut10 head --cut-rounds 10 &
one cut20-cut head --cut-rounds 20 --cutoff 379.08 &
wait
