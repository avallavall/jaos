# sortrun.sh — the jumps of HEAD against the working tree's src, both under billlog.py, the two legs of an instance side by side; the jump's lines must agree in everything but the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
A=~/j517/bill; B=~/j517/bill2
if [ ! -x $A/build/cli/jaos ]; then
  rm -rf $A; mkdir -p $A; (cd $R && git archive HEAD | tar -x -C $A)
  python3 $S/billlog.py $A || exit 1
  (cd $A && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $A/build.log; exit 1; }
fi
rm -rf $B; mkdir -p $B; (cd $R && git archive HEAD | tar -x -C $B)
cp $R/src/*.c $R/src/*.h $B/src/
python3 $S/billlog.py $B || exit 1
(cd $B && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $B/build.log; exit 1; }
O=~/j517/sort; rm -rf $O; mkdir -p $O
one() {
  n=$1; leg=$2; T=$A; [ $leg = new ] && T=$B
  d=instances-miplib2017-bench; t=150
  [ -f $R/bench/instances-miplib/$n.mps ] && { d=instances-miplib; t=60; }
  ( ulimit -v 4000000; JAOS_FJ_ONLY=1 $T/build/cli/jaos solve $R/bench/$d/$n.mps --threads 1 --node-limit 1 --time-limit $t --log summary 2>&1 | grep -E '^(fjbill:|status|work_units)' > $O/$n.$leg )
}
export -f one; export R O A B
for n in "$@"; do echo "$n old"; echo "$n new"; done | xargs -P 2 -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  paste -d'|' <(grep '^fjbill' $O/$n.old) <(grep '^fjbill' $O/$n.new) | awk -F'|' -v n=$n '{
    split($1, a, " "); split($2, b, " ");
    same = "same"; for (i = 1; i <= 17; i++) if (a[i] != b[i]) same = "DIFFER";
    printf "%-24s %-5s left %-6s ops %-12s jumps %-10s %s  secs %8.2f -> %8.2f  %.2fx\n", n, a[3], a[5], a[7], a[15], same, a[19], b[19], (b[19] > 0 ? a[19] / b[19] : 0) }'
  cmp -s <(grep -v fjbill $O/$n.old) <(grep -v fjbill $O/$n.new) || echo "$n: status or work differs: $(grep -v fjbill $O/$n.old | tr '\n' ' ') | $(grep -v fjbill $O/$n.new | tr '\n' ' ')"
done | tee $S/sort-read.txt
