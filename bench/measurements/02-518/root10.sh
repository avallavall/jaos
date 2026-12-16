# root10.sh — 02-514's split build of HEAD on list10.txt, the root alone, one thread, 1200 s, three at a time under 4.3 GB each; root10-read.txt is the root by piece, read by 02-516's root17.py
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j518/split; O=~/j518/root10; mkdir -p $O
if [ ! -x $T/build/cli/jaos ]; then
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  python3 $S/../02-514/split514.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
fi
one() {
  f=$O/$1.out
  grep -q '^status' $f 2>/dev/null && return
  ( ulimit -v 4500000; timeout --foreground -s KILL 1320 $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary 2>&1 | grep -E '^(root piece:|root split:|status|time|nodes|objective|bound|heuristic_points|work_units)' > $f )
}
export -f one; export R O T
xargs -n 1 -P 3 bash -c 'one "$0"' < $S/list10.txt
python3 $S/../02-516/root17.py $O | tee $S/root10-read.txt
