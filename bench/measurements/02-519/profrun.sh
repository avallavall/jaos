# profrun.sh INSTANCE... — prof.c on root8.sh's build, the root alone, 1200 s, three at a time; profile-INSTANCE.txt has the seconds by function of the whole root, and of its sub-MIPs, its jump and its symmetry search where they took a second
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j519/split; O=~/j519/prof; mkdir -p $O
gcc-14 -O2 -shared -fPIC -o $O/prof.so $S/prof.c || exit 1
one() {
  ( ulimit -v 4500000; PROF_OUT=$O/$1.stacks LD_PRELOAD=$O/prof.so $T/build/cli/jaos solve $R/bench/instances-miplib2017-bench/$1.mps --threads 1 --node-limit 1 --time-limit 1200 --log summary > $O/$1.out 2>&1 )
  { grep -E '^(status|time|work_units)' $O/$1.out
    python3 $S/profread.py $T/build/cli/jaos $O/$1.stacks
    for f in submip_for_point fj_for_point jm_symmetry_find; do echo "== under $f"; python3 $S/profread.py $T/build/cli/jaos $O/$1.stacks $f | head -16; done
  } > $S/profile-$1.txt
}
export -f one; export R O T S
printf '%s\n' "$@" | xargs -n 1 -P 3 bash -c 'one "$0"'
