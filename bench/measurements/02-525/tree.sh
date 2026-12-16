# tree.sh DIR LIMIT OUT NAME... — each model under --exact --exact-decimal --proof, one thread, LIMIT seconds, three at a time; its tree judged by jaos check and by tools/proofcheck.py from the model alone. OUT gets one line a model: status, exact objective, nodes and cuts of the tree, the proof's bytes, both verdicts, and the seconds of the solve and of each check
S=$(cd "$(dirname "$0")" && pwd)
R=${JAOS_ROOT:-$(cd "$S/../../.." && pwd)}
dir=$1 limit=$2 out=$3; shift 3
W=$(mktemp -d); export R W dir limit
one() {
  f=$(ls "$dir/$1".mps "$dir/$1".mps.gz 2>/dev/null | head -1)
  "$R/build/cli/jaos" solve "$f" --threads 1 --exact --exact-decimal --time-limit "$limit" --proof "$W/$1.tree" > "$W/$1.out" 2>&1
  c="- - -" p="- -"
  if grep -q '^proof_file' "$W/$1.out"; then
    a=$(date +%s.%N); "$R/build/cli/jaos" check "$f" --proof "$W/$1.tree" > "$W/$1.chk"; b=$(date +%s.%N)
    c="$(awk '/^nodes/{n=$2} /^cuts/{c=$2} /^proof/{p=$2} END{print n, c, p}' "$W/$1.chk") $(stat -c %s "$W/$1.tree") $(echo "$b-$a" | bc)"
    a=$(date +%s.%N); v=$(timeout 3000 python3 -I "$R/tools/proofcheck.py" "$f" "$W/$1.tree" | cut -d: -f1); b=$(date +%s.%N)
    p="$v $(echo "$b-$a" | bc)"
  fi
  awk -v n="$1" -v c="$c" -v p="$p" '/^(status|objective_exact|bound|incumbent|time) /{v[$1]=$2} /^jaos:/{e=$0} END{print n, v["status"], (length(v["objective_exact"]) > 30 ? "ratio" : v["objective_exact"] == "" ? "-" : v["objective_exact"]), "secs", v["time"], "tree", c, "python", p, "bound", v["bound"], "inc", v["incumbent"], e}' "$W/$1.out"
  rm -f "$W/$1.tree"
}
export -f one
printf '%s\n' "$@" | xargs -n 1 -P 3 bash -c 'one "$0"' | tee "$out"
