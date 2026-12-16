# read.sh OUT [LIMIT] — each CBLIB instance under --exact --exact-decimal, three at a time, LIMIT seconds (200) each; OUT gets one line a model: the wall seconds, the status, the objective, how far apart the two exact bounds are or the reason there are none, the characters of each bound, and the reference value
S=$(cd "$(dirname "$0")" && pwd)
R=${JAOS_ROOT:-$(cd "$S/../../.." && pwd)}
export R TL=${2:-200}
one() {
  n=$(basename "$1" | sed 's/\..*//'); t=$(mktemp)
  a=$(date +%s.%N); timeout $TL "$R/build/cli/jaos" solve "$1" --exact --exact-decimal --log summary > "$t" 2>&1; b=$(date +%s.%N)
  echo "$n $(echo "$b-$a" | bc) $(grep -E '^status' "$t") $(grep '^objective ' "$t") $(grep -E 'two rationals|ends numerical_error: exact' "$t" | sed 's/.*two rationals/gap/; s/ apart.*//; s/.*exact solving:/WHY/' | cut -c1-120) $(awk '$1 ~ /^objective_at_/ { printf "%s %d ", substr($1, 11), length($2) }' "$t") $(grep "^$n " "$R/bench/results/cblib.txt" | grep -o 'ref=[^[]*' | head -1)"
  rm -f "$t"
}
export -f one
ls "$R"/bench/instances-cblib/*.cbf.gz | xargs -n 1 -P 3 bash -c 'one "$0"' | sort > "$1"
