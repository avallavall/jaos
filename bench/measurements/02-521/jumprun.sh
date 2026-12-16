# jumprun.sh TAG JOBS -- INSTANCE... — 02-518's jumplog.py on HEAD's src and on the working tree's, both built in a new directory of ~/j521, the root ended after the jumps, 500 s each; jumpTAG.txt has each jump per leg, and SAME or DIFFER against HEAD in everything but the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tag=$1; jobs=$2; shift 3
W=$(mktemp -d ~/j521/jump-XXXXXX)
for l in head new; do
  mkdir -p $W/$l/out; (cd $R && git archive HEAD | tar -x -C $W/$l)
  [ $l = new ] && cp $R/src/*.c $R/src/*.h $W/new/src/
  python3 $S/../02-518/jumplog.py $W/$l || exit 1
  (cd $W/$l && make -s build/cli/jaos > build.log 2>&1) || { grep -m5 error $W/$l/build.log; exit 1; }
done
one() {
  d=instances-miplib2017-bench; [ -f $R/bench/instances-miplib/$1.mps ] && d=instances-miplib
  ( ulimit -v 4500000; JAOS_FJ_ONLY=1 $W/$2/build/cli/jaos solve $R/bench/$d/$1.mps --threads 1 --node-limit 1 --time-limit 500 --log summary 2>&1 | grep -E '^(jump:|status|work_units)' > $W/$2/out/$1 )
}
export -f one; export R W
for n in "$@"; do for l in head new; do echo "$n $l"; done; done | xargs -P $jobs -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  for l in head new; do
    v=SAME; cmp -s <(awk '$1 == "jump:" {print $3, $5, $7, $9; next} {print}' $W/head/out/$n) <(awk '$1 == "jump:" {print $3, $5, $7, $9; next} {print}' $W/$l/out/$n) || v=DIFFER
    awk -v n=$n -v l=$l -v v=$v '$1 == "jump:" {printf "%-22s %-6s %-5s left %-6s ops %-12s steps %-9s secs %8.2f %s\n", n, l, $3, $5, $7, $9, $11, v}' $W/$l/out/$n
  done
done | tee $S/jump$tag.txt
