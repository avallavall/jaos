S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j514/split
O=~/j515/long; mkdir -p $O
one() {
  n=$1; f=$O/$n.out
  grep -q '^status' $f 2>/dev/null && return
  ( ulimit -v 2700000; timeout --foreground -s KILL 1320 $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$n.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary 2>&1 | grep -E '^(root piece:|root split:|status|time|nodes|objective|bound|heuristic_points|work_units)' > $f )
}
export -f one; export R O T
for n in bab6 ex9 radiationm40-10-02 rd-rplusc-21 triptim1 uccase9 neos-4413714-turia ns1116954 k1mushroom snp-02-004-104 chromaticindex512-7 map16715-04 neos-3402294-bobin neos-3988577-wolgan physiciansched6-2 splice1k1 square41; do echo $n; done | xargs -n 1 -P 3 bash -c 'one "$0"'
for f in $O/*.out; do
  n=$(basename $f .out)
  echo "$n $(grep '^status' $f) $(grep '^time' $f) | $(sed -n 's/^root split: total \([0-9]*\) work \([0-9.]*\) s; stop \([a-z_]*\);.*/total \2 s stop \3/p' $f)"
done
