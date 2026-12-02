# nubu.sh — neos-3083819-nubu under the cap's arms, and the root's seconds of the five that leave it
R=/mnt/c/Users/vall-/Desktop/projectes/jaos
I=$R/bench/instances-miplib2017-bench
O=~/j516/nubu; mkdir -p $O
arm() {
  t=$1; shift
  [ -s $O/nubu.$t ] && return
  ( ulimit -v 4000000; env "$@" ~/j516/v/build/cli/jaos solve $I/neos-3083819-nubu.mps --threads 1 --time-limit 400 --log summary 2>&1 | grep -E '^(status|nodes|time|work_units|objective)' | tr '\n' ' ' > $O/nubu.$t )
}
root() {
  [ -s $O/root.$1 ] && return
  ( ulimit -v 4000000; ~/j516/new/build/cli/jaos solve $I/$1.mps --threads 1 --node-limit 1 --time-limit 400 --log summary 2>&1 | grep -E '^(status|nodes|time|work_units)' | tr '\n' ' ' > $O/root.$1 )
}
export -f arm root; export I O
{
  echo "arm root500 JAOS_PIT=500 JAOS_PIT_ROOT=1"
  echo "arm all250 JAOS_PIT=250"
  echo "arm all100 JAOS_PIT=100"
  echo "arm all1000 JAOS_PIT=1000"
  echo "arm off JAOS_NONE=1"
  for n in chromaticindex512-7 map16715-04 physiciansched6-2 splice1k1 square41; do echo "root $n"; done
} | xargs -P 3 -I{} bash -c '{}'
for f in $O/nubu.* $O/root.*; do echo "$(basename $f) $(cat $f)"; done
