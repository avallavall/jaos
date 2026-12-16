# leave300.sh TREE INSTANCE... — the tool built in TREE on each INSTANCE at 300 s, one thread, all at once; leave300.txt has the status, the nodes, the bound and the seconds
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=$1; shift
for i in "$@"; do
  ( $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$i.mps --threads 1 --time-limit 300 --log summary 2>&1 | awk -v n=$i '$1 ~ /^(status|nodes|bound|time)$/ {v[$1] = $2} END {print n, v["status"], "nodes", v["nodes"], "bound", v["bound"], "secs", v["time"]}' ) &
done | sort > $S/leave300.txt
cat $S/leave300.txt
