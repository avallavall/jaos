# swath.sh NODES... — swath1 on pair.sh's two binaries to the same node, no memory cap: peak memory, work and whether the two solves say the same but for seconds
M=$(cd "$(dirname "$0")/../../.." && pwd)/bench/instances-miplib2017-bench/swath1.mps
O=~/j519/swath; mkdir -p $O
for n in "$@"; do
  for leg in base new; do
    (/usr/bin/time -f "%M" -o $O/$leg.$n.peak ~/j519/$leg/build/cli/jaos solve $M --threads 1 --node-limit $n > $O/$leg.$n.out 2>&1) &
  done
  wait
  for leg in base new; do grep -vE "^time |secs|[0-9]s$" $O/$leg.$n.out > $O/$leg.$n.cmp; done
  same=SAME; cmp -s $O/base.$n.cmp $O/new.$n.cmp || same=DIFFERS
  echo "swath1 nodes $n peak_kb $(tail -1 $O/base.$n.peak) -> $(tail -1 $O/new.$n.peak) time $(awk '/^time /{print $2}' $O/base.$n.out) -> $(awk '/^time /{print $2}' $O/new.$n.out) work $(awk '/^work_units/{print $2}' $O/new.$n.out) $same"
done
