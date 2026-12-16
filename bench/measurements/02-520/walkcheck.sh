# walkcheck.sh SECONDS INSTANCE... — walkcheck.py on the working tree's src, the root alone, three at a time; instances of the 2017 set or of MIPLIB 3
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j520/wc; rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T); cp $R/src/*.c $R/src/*.h $T/src/
python3 $S/walkcheck.py $T && (cd $T && make -s build/cli/jaos > build.log 2>&1) || { grep -m3 error $T/build.log; exit 1; }
tl=$1; shift
one() {
  f=$R/bench/instances-miplib2017-bench/$1.mps; [ -r $f ] || f=$R/bench/instances-miplib/$1.mps
  o=$( (ulimit -v 4500000; $T/build/cli/jaos solve $f --threads 1 --node-limit 1 --time-limit $tl) 2>&1 )
  echo "$1 $(grep -m1 ^status <<< "$o") $(grep -E '^walks|DIFFERS' <<< "$o" | tr '\n' ' ')"
}
export -f one; export R T tl
printf '%s\n' "$@" | xargs -n 1 -P 3 bash -c 'one "$0"'
