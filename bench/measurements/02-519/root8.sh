# root8.sh — 02-514's split build of HEAD on list8.txt, the root alone, one thread, 1200 s, three at a time under 4.3 GB each; root8-read.txt is the root by piece in seconds, read by 02-516's root17.py, and root8-pieces.txt every piece with its work, its seconds and its million work units a second
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j519/split; O=~/j519/root8; mkdir -p $O
if [ ! -x $T/build/cli/jaos ]; then
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  python3 $S/../02-514/split514.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
fi
one() {
  f=$O/$1.out
  grep -q '^status' $f 2>/dev/null && return
  ( ulimit -v 4500000; timeout --foreground -s KILL 1320 $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log progress > $f.all 2>&1; grep -E '^(root piece:|root split:|status|time|nodes|objective|bound|heuristic_points|work_units)' $f.all > $f )
}
export -f one; export R O T
xargs -n 1 -P 3 bash -c 'one "$0"' < $S/list8.txt
python3 $S/../02-516/root17.py $O | tee $S/root8-read.txt
for n in $(cat $S/list8.txt); do awk -v n=$n '/^root piece:/ && $5 >= 1 {printf "%-22s %-16s work %-13s secs %8.1f  %7.0f M/s\n", n, $3, $4, $5, $4 / $5 / 1e6}' $O/$n.out; done > $S/root8-pieces.txt
cat $S/root8-pieces.txt
