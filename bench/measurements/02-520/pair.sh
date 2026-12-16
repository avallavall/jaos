# pair.sh [LIST TAG]... — 02-501's pair.sh at 300 s, HEAD against the working tree's src, both built in a new directory of ~/j520, on each LIST of 02-516 or of this folder, the record kept as pairTAG-record.txt
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
W=$(mktemp -d ~/j520/pair-XXXXXX)
for l in base new; do
  mkdir -p "$W/$l"
  (cd "$R" && git archive HEAD | tar -x -C "$W/$l")
  [ $l = new ] && cp "$R"/src/*.c "$R"/src/*.h "$W/new/src/"
  (cd "$W/$l" && make -s build/cli/jaos > build.log 2>&1) || { tail -5 "$W/$l/build.log"; exit 1; }
done
cmp -s "$W/base/src/lu.c" "$W/new/src/lu.c" && { echo "the two trees are the same"; exit 1; }
while [ $# -ge 2 ]; do
  L=$S/$1; [ -r "$L" ] || L=$S/../02-516/$1
  bash "$R/bench/measurements/02-501/pair.sh" -a "$W/base/build/cli/jaos" -b "$W/new/build/cli/jaos" -n "$L" -t 300 -j 3 -o "$W/out$2"
  cp "$W/out$2/record.txt" "$S/pair$2-record.txt"
  shift 2
done
