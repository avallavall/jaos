#!/bin/bash
# sweep.sh DIR CBLIB [COUNT]: one variant at a time of the exponential cone's
# constants, built from copies of the tree at DIR, over 8 x COUNT of gpfuzz.py's
# programs of known optimum, as many infeasible and unbounded ones, and the
# CBLIB files under 400 KB in CBLIB (34 of the 47). Prints, a variant a line, the programs
# with no right answer of each kind and the iterations.
D=$1; C=$2; N=${3:-250}
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d "$HOME/sweep.XXXXXX")
trap 'rm -rf "$T"' EXIT
kinds() {
    for kind in optimal infeasible unbounded; do
        for k in 0 1 2 3 4 5 6 7; do
            python3 "$H/gpfuzz.py" "$1" $((30001 + k * N)) "$N" ${kind/optimal/} > "$T/$kind.$k" &
        done
        wait
        cat "$T/$kind".? | awk -v k=$kind '/^jaos/{b+=$5; i+=$7} / got /{b++}
            END{printf "%s %d (%d it)  ", k, b, i}'
    done
    n=0; it=0
    for f in $(find "$C" -name '*.cbf.gz' -size -400k | sort); do
        o=$("$1" solve "$f" --threads 1 2>/dev/null)
        case "$o" in *"status optimal"*|*"status infeasible"*) ;; *) n=$((n + 1)) ;; esac
        it=$((it + $(echo "$o" | awk '/^iterations/{print $2}')))
    done
    echo "cblib $n ($it it)"
}
one() {
    cp -r "$D/src" "$D/include" "$D/cli" "$D/Makefile" "$T/v/" 2>/dev/null
    [ -z "$2" ] || sed -i "$2" "$T/v/src/$1"
    (cd "$T/v" && make -j8 cli > /dev/null 2>&1) || { echo "build failed"; return; }
    kinds "$T/v/build/cli/jaos"
}
mkdir -p "$T/v"
echo -n "as built: "; one conic.c ""
for v in 0.5 0.7 0.9; do
    echo -n "CONIC_EXP_BACK $v: "; one conic.c "s/\(CONIC_EXP_BACK *= \)[^;]*/\1$v/"
done
for v in 1e-8 1e-4 1e-2; do
    echo -n "CONIC_EXP_SPREAD $v: "; one conic.c "s/\(CONIC_EXP_SPREAD *= \)[^;]*/\1$v/"
done
for v in 1e-6 1e-5 1e-3; do
    echo -n "CONIC_EXP_ROUGH $v: "; one conic.c "s/\(CONIC_EXP_ROUGH *= \)[^;]*/\1$v/"
done
for v in 1e-14 1e-12 1e-6 1e30; do
    echo -n "EXP_CENTRAL $v: "; one expcone.c "s/\(EXP_CENTRAL *= \)[^;]*/\1$v/"
done
