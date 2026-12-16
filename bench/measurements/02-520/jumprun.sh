# jumprun.sh (02-518's) TAG LEG... -- INSTANCE... — jumplog.py on each leg, "head" (HEAD's src), "count" (HEAD's src with the repeats counted) or "new" (the working tree's src, rebuilt), the legs of an instance one after another in the queue, three at a time, 500 s each, the root ended after the jumps; jumpTAG.txt has each jump per leg, and SAME or DIFFER against the first leg in everything but the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tag=$1; shift
legs=(); while [ "$1" != -- ]; do legs+=("$1"); shift; done; shift
for l in "${legs[@]}"; do
  T=~/j520/$l
  [ $l = new ] && rm -rf $T
  [ -x $T/build/cli/jaos ] && continue
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  [ $l = new ] && cp $R/src/*.c $R/src/*.h $T/src/
  if [ $l = count ]; then python3 $S/../02-518/jumplog.py $T count || exit 1; else python3 $S/../02-518/jumplog.py $T || exit 1; fi
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
O=~/j520/jump$tag; rm -rf $O; mkdir -p $O
one() {
  d=instances-miplib2017-bench; [ -f $R/bench/instances-miplib/$1.mps ] && d=instances-miplib
  ( ulimit -v 4500000; JAOS_FJ_ONLY=1 ~/j520/$2/build/cli/jaos solve $R/bench/$d/$1.mps --threads 1 --node-limit 1 --time-limit 500 --log summary 2>&1 | grep -E '^(jump:|status|work_units)' > $O/$1.$2 )
}
export -f one; export R O
for n in "$@"; do for l in "${legs[@]}"; do echo "$n $l"; done; done | xargs -P 3 -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  for l in "${legs[@]}"; do
    v=SAME; cmp -s <(awk '$1 == "jump:" {print $3, $5, $7, $9; next} {print}' $O/$n.${legs[0]}) <(awk '$1 == "jump:" {print $3, $5, $7, $9; next} {print}' $O/$n.$l) || v=DIFFER
    awk -v n=$n -v l=$l -v v=$v '$1 == "jump:" {printf "%-22s %-6s %-5s left %-6s ops %-12s steps %-9s secs %8.2f %s", n, l, $3, $5, $7, $9, $11, v; if ($13 > 0) printf "  repeats %.3f of %s evals, look %.2f a miss, bumps %.3f of steps", $15 / $13, $13, $17 / $13, $19 / $9; print ""}' $O/$n.$l
  done
done | tee $S/jump$tag.txt
