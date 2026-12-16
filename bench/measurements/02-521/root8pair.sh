# root8pair.sh TAG -- INSTANCE... — HEAD against the working tree's src, the root alone, one thread, 1200 s, the two legs of an instance side by side, two at a time, both built in a new directory of ~/j521; pairTAG.txt has status, work, objective and seconds, and SAME or DIFFER in everything but the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tag=$1; shift 2
W=$(mktemp -d ~/j521/roots-XXXXXX)
for l in head new; do
  mkdir -p $W/$l/out; (cd $R && git archive HEAD | tar -x -C $W/$l)
  [ $l = new ] && cp $R/src/*.c $R/src/*.h $W/new/src/
  (cd $W/$l && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $W/$l/build.log; exit 1; }
done
one() {
  ( ulimit -v 4500000; $W/$2/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary 2>&1 | grep -E '^(status|time|nodes|objective|incumbent|bound|work_units)' > $W/$2/out/$1 )
}
export -f one; export R W
for n in "$@"; do echo "$n head"; echo "$n new"; done | xargs -P 2 -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  h=$W/head/out/$n; q=$W/new/out/$n
  v=SAME; cmp -s <(grep -v '^time' $h) <(grep -v '^time' $q) || v=DIFFER
  echo "$n $(awk '$1=="status"{print $2}' $q) work $(awk '$1=="work_units"{print $2}' $q) secs $(awk '$1=="time"{print $2}' $h) -> $(awk '$1=="time"{print $2}' $q) $v"
done | tee $S/pair$tag.txt
