# root8pair.sh TAG -- INSTANCE... — HEAD against the working tree's src, the root alone, one thread, 1200 s, the two legs of an instance side by side, two at a time; pairTAG.txt has status, work, objective and seconds, and SAME or DIFFER in everything but the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tag=$1; shift 2
for l in head new; do
  T=~/j519/r$l
  [ $l = new ] && rm -rf $T
  [ -x $T/build/cli/jaos ] && continue
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  [ $l = new ] && cp $R/src/*.c $R/src/*.h $T/src/
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
O=~/j519/rp$tag; rm -rf $O; mkdir -p $O
one() {
  ( ulimit -v 4500000; ~/j519/r$2/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary 2>&1 | grep -E '^(status|time|nodes|objective|incumbent|bound|work_units)' > $O/$1.$2 )
}
export -f one; export R O
for n in "$@"; do echo "$n head"; echo "$n new"; done | xargs -P 2 -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  v=SAME; cmp -s <(grep -v '^time' $O/$n.head) <(grep -v '^time' $O/$n.new) || v=DIFFER
  echo "$n $(awk '$1=="status"{print $2}' $O/$n.new) work $(awk '$1=="work_units"{print $2}' $O/$n.new) secs $(awk '$1=="time"{print $2}' $O/$n.head) -> $(awk '$1=="time"{print $2}' $O/$n.new) $v"
done | tee $S/pair$tag.txt
