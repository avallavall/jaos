# dump6.sh — every 100th basis that the whole roots of list6.txt factorize, by 02-506's dump.py on HEAD, three at a time, kept in ~/j520/bin
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
D=~/j520/dump; B=~/j520/bin; rm -rf $D $B; mkdir -p $D $B
(cd $R && git archive HEAD | tar -x -C $D)
python3 $S/../02-506/dump.py $D/src/lu.c
(cd $D && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $D/build.log; exit 1; }
one() {
  ( ulimit -v 4500000; JAOS_LU_DUMP=$B/$1.bin JAOS_LU_EVERY=100 $D/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 900 > $B/$1.out 2>&1 )
  echo "$1 $(grep -m1 ^status $B/$1.out) $(stat -c %s $B/$1.bin)"
}
export -f one; export R D B
xargs -n 1 -P 3 bash -c 'one "$0"' < $S/list6.txt
