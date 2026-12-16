# read.sh OUT TOOL [LIMIT] — each of the 94 Netlib models under --exact --exact-decimal with TOOL, one at a time, LIMIT seconds (600) each; OUT gets one line a model: status, the wall seconds, the seconds of the same solve without --exact, the length and the md5 of objective_exact, and the reason when there is no proof
S=$(cd "$(dirname "$0")" && pwd)
R=${JAOS_ROOT:-$(cd "$S/../../.." && pwd)}
: > "$1"
for f in "$R"/bench/instances/*.mps; do
  n=$(basename "$f" .mps)
  a=$(date +%s%N); timeout "${3:-600}" "$2" solve "$f" --exact --exact-decimal > /tmp/rd.$$ 2>&1; b=$(date +%s%N)
  "$2" solve "$f" --quiet > /dev/null 2>&1; c=$(date +%s%N)
  awk -v n="$n" -v t=$(((b - a) / 1000000)) -v u=$(((c - b) / 1000000)) '/^status/{s=$2} /^objective_exact/{o=$2} /^jaos:/{e=$0} END{
    cmd = "printf %s \"" o "\" | md5sum"; cmd | getline h; printf "%-10s %-16s %9.3f s  float %8.3f s  digits %5d  %s %s\n", n, s == "" ? "timeout" : s, t / 1000, u / 1000, length(o), substr(h, 1, 12), e}' /tmp/rd.$$ | tee -a "$1"
done
rm -f /tmp/rd.$$
