# ends.sh JAOS DIR SECONDS JOBS : each model of DIR under --exact, one line a model: name, status, objective, nodes, bound
export J=$1 TL=$3
one() {
  b=$(basename "$1" .mps); d=; case $b in *.d) d=--exact-decimal;; esac
  echo "$b $("$J" solve "$1" --exact --threads 1 --time-limit "$TL" $d 2>&1 | awk '$1=="status"{s=$2} $1=="objective"{o=$2} $1=="nodes"{n=$2} $1=="bound"{b=$2} END{print s, o, n, b}')"
}
export -f one
ls "$2"/*.mps | xargs -P "$4" -n 1 bash -c 'one "$0"' | sort
