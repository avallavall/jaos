#!/bin/bash
# record.sh OUT: one line a model that read.sh finished
top=$(cd "$(dirname "$0")/../../.." && pwd)
for f in "$1"/*.out; do
  n=$(basename "$f" .out)
  ref=$(awk -v n="$n" '$1 == n { print $5 }' "$top/bench/miplib2017-bench.manifest")
  awk -v n="$n" -v ref="$ref" '$1 == "status" { s = $2 }
    $1 == "incumbent" || ($1 == "objective" && o == "") { o = $2 }
    $1 == "bound" { b = $2 } $1 == "nodes" { k = $2 }
    END { printf "%-20s ref=%s %s obj=%s bound=%s nodes=%s\n", n, ref, s, o, b, k }' "$f"
done
