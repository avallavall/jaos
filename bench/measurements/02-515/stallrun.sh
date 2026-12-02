S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j515/stall
if [ ! -x $T/build/cli/jaos ]; then
  rm -rf $T; mkdir -p $T; (cd $R && git archive 2f3dca0f | tar -x -C $T)
  python3 $S/stalllog.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
fi
O=~/j515/st; mkdir -p $O
one() {
  n=$1; f=$O/$n.out
  grep -q '^status' $f 2>/dev/null && return
  d=instances-miplib2017-bench; t=120
  [ -f $R/bench/instances-miplib/$n.mps ] && { d=instances-miplib; t=60; }
  ( ulimit -v 2700000; JAOS_FJ_ONLY=1 timeout --foreground -s KILL $((t + 120)) $T/build/cli/jaos solve $R/bench/$d/$n.mps --threads 1 --node-limit 1 --time-limit $t --log summary 2>&1 | grep -E '^(fj:|fjstall:|status|time|work_units)' > $f )
}
export -f one; export R O T
awk '!/^#/ && $1 != "instance" && ($3 == "lp" || $3 == "zero") {print $1}' $S/read.txt | sort -u | xargs -n 1 -P 3 bash -c 'one "$0"'
python3 $S/stallread.py $O > $O/stall.txt 2>&1
tail -40 $O/stall.txt
