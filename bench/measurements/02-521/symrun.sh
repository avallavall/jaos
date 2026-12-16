# symrun.sh TAG JOBS -- INSTANCE... — symlog.py on HEAD's src and on the working tree's, the search alone; symTAG.txt has the seconds of both, and DIFFER where the generators, the orbits, the work or their hash do
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
tag=$1; jobs=$2; shift 3
for l in head new; do
  T=~/j521/sym$l
  [ $l = new ] && rm -rf $T
  [ -x $T/build/cli/jaos ] && continue
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  [ $l = new ] && cp $R/src/*.c $R/src/*.h $T/src/
  python3 $S/../02-519/symlog.py $T || exit 1
  (cd $T && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
done
O=~/j521/sym$tag; rm -rf $O; mkdir -p $O
one() {
  d=instances-miplib2017-bench
  [ -f $R/bench/instances-miplib2017/$1.mps ] && d=instances-miplib2017
  [ -f $R/bench/instances-miplib/$1.mps ] && d=instances-miplib
  ~/j521/sym$2/build/cli/jaos solve $R/bench/$d/$1.mps --threads 1 --log summary 2>&1 | grep '^sym:' > $O/$1.$2
}
export -f one; export R O
for n in "$@"; do echo "$n head"; echo "$n new"; done | xargs -P $jobs -n 2 bash -c 'one "$0" "$1"'
for n in "$@"; do
  paste -d' ' $O/$n.head $O/$n.new | awk -v n=$n '$1 != "sym:" {print n, "no search"; next} {v = ($5 == $18 && $7 == $20 && $9 == $22 && $11 == $24) ? "SAME" : "DIFFER"; printf "%-24s gens %-4s orbits %-6s work/size %7.1f  secs %8.3f -> %8.3f %s\n", n, $5, $7, $9 / $3, $13, $26, v}'
done | tee $S/sym$tag.txt
