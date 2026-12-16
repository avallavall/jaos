# read.sh OUT_DIR [TOOL] — with --exact --exact-decimal: the 94 of Netlib one at a time, Maros-Meszaros's 138 and CBLIB's 29 continuous models three at a time, 600 seconds each, 3000 MiB a block and 1,000,000 limbs a number; one line a model: seconds, status, objective, the characters of the exact objective or how far apart the two bounds are, or the reason there is no proof
S=$(cd "$(dirname "$0")" && pwd)
export R=${JAOS_ROOT:-$(cd "$S/../../.." && pwd)}
export J=${2:-$R/build/cli/jaos} O=$1
one() {
  t=$(mktemp); n=$(basename "$1" | sed 's/\.cbf\.gz$//; s/\.mps.*//')
  a=$(date +%s%N); timeout 600 "$J" solve "$1" --exact --exact-decimal --log summary --opt exact_memory=3000 --opt exact_limbs=1000000 > "$t" 2>&1; b=$(date +%s%N)
  echo "$n $(((b - a) / 1000000))ms $(grep -E '^status' "$t") $(grep '^objective ' "$t") $(awk '/^objective_exact/ { print "len", length($2), $2 }' "$t" | { read -r l c v; [ -n "$c" ] && echo "$l $c $(printf %s "$v" | md5sum | cut -c1-12)"; }) $(grep -E 'two rationals|ends numerical_error: exact' "$t" | sed 's/.*two rationals/gap/; s/ apart.*//; s/.*exact solving:/WHY/' | cut -c1-120)"
  rm -f "$t"
}
export -f one
mkdir -p "$O"
ls "$R"/bench/instances/*.mps | xargs -n 1 -P 1 bash -c 'one "$0"' > "$O/netlib.txt"
ls "$R"/bench/instances-maros-meszaros/*.mps* | xargs -n 1 -P 3 bash -c 'one "$0"' | sort > "$O/maros-meszaros.txt"
ls "$R"/bench/instances-cblib/*.cbf.gz | xargs -n 1 -P 3 bash -c 'one "$0"' | sort > "$O/cblib.txt"
