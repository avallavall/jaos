# read.sh OUT [LIMIT] — each Maros-Meszaros model under --exact --exact-decimal, three at a time, LIMIT seconds (120) each; OUT gets one line a model: the wall seconds, the status, the objective, the length of the exact one, the pivots and the size of the last optimality system or the reason there is no proof, and the catalogue's value
S=$(cd "$(dirname "$0")" && pwd)
R=${JAOS_ROOT:-$(cd "$S/../../.." && pwd)}
export R TL=${2:-120}
one() {
  n=$(basename "$1" | sed 's/\..*//'); t=$(mktemp)
  a=$(date +%s.%N); timeout $TL "$R/build/cli/jaos" solve "$1" --exact --exact-decimal --log summary > "$t" 2>&1; b=$(date +%s.%N)
  echo "$n $(echo "$b-$a" | bc) $(grep -E '^status' "$t") $(grep '^objective ' "$t") len $(grep '^objective_exact' "$t" | wc -c) $(grep -E 'quadratic program proved|ends numerical_error: exact' "$t" | sed 's/.*after/after/; s/.*exact solving:/WHY/' | cut -c1-120) $(grep "^$n " "$R/bench/results/maros-meszaros.txt" | grep -o 'ref=[^[]*' | head -1)"
  rm -f "$t"
}
export -f one
ls "$R"/bench/instances-maros-meszaros/*.mps* | xargs -n 1 -P 3 bash -c 'one "$0"' | sort > "$1"
