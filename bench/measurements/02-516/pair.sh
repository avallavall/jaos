# pair.sh [LIST TAG]... — 02-501's pair.sh at 300 s, HEAD against the working tree's src (rebuilt when it differs from the copy), on each LIST, the record kept as pairTAG-record.txt
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
B=~/j516/base; N=~/j516/new
if [ ! -x $B/build/cli/jaos ]; then
  rm -rf $B; mkdir -p $B; (cd $R && git archive HEAD | tar -x -C $B)
  (cd $B && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $B/build.log; exit 1; }
fi
cmp -s $R/src/mip.c $N/src/mip.c || rm -rf $N
if [ ! -x $N/build/cli/jaos ]; then
  rm -rf $N; mkdir -p $N; (cd $R && git archive HEAD | tar -x -C $N)
  cp $R/src/*.c $R/src/*.h $N/src/
  (cd $N && make -s build/cli/jaos > build.log 2>&1) || { tail -5 $N/build.log; exit 1; }
fi
cmp -s $B/src/mip.c $N/src/mip.c && { echo "the two trees are the same"; exit 1; }
while [ $# -ge 2 ]; do
  bash $R/bench/measurements/02-501/pair.sh -a $B/build/cli/jaos -b $N/build/cli/jaos -n $S/$1 -t 300 -j 3 -o ~/j516/pair$2
  cp ~/j516/pair$2/record.txt $S/pair$2-record.txt
  shift 2
done
