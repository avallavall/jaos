# root5.sh — the root's seconds of the five that leave it, under the cap at 1000 iterations and at 500
R=/mnt/c/Users/vall-/Desktop/projectes/jaos
I=$R/bench/instances-miplib2017-bench
O=~/j516/nubu; mkdir -p $O
root() {
  [ -s $O/r$2.$1 ] && return
  ( ulimit -v 4500000; JAOS_PIT=$2 ~/j516/v/build/cli/jaos solve $I/$1.mps --threads 1 --node-limit 1 --time-limit 400 --log summary 2>&1 | grep -E '^(status|nodes|time|work_units)' | tr '\n' ' ' > $O/r$2.$1 )
}
export -f root; export I O
{ for n in chromaticindex512-7 map16715-04 physiciansched6-2 splice1k1 square41; do echo "root $n 1000"; done; echo "root square41 500"; } | xargs -P 3 -I{} bash -c '{}'
for f in $O/r1000.* $O/r500.*; do echo "$(basename $f) $(cat $f)"; done
