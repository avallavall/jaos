#!/bin/bash
# read.sh BIN LIST OUT LIMIT JOBS [args]: each model of LIST once
bin=$1; list=$2; out=$3; lim=$4; jobs=$5; shift 5
dir=$(cd "$(dirname "$0")/../../.." && pwd)/bench/instances-miplib2017-bench
export bin out lim dir ARGS="$*"
mkdir -p "$out"
one() {
  [ -s "$out/$1.out" ] && exit 0
  timeout -s KILL $((lim * 3 / 2 + 60)) "$bin" solve "$dir/$1.mps" --threads 1 \
    --time-limit "$lim" --log progress $ARGS > "$out/$1.tmp" 2> "$out/$1.log"
  mv "$out/$1.tmp" "$out/$1.out"
}
export -f one
xargs -P "$jobs" -n 1 bash -c 'one $1' _ < "$list"
