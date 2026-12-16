#!/usr/bin/env bash
# usage: run.sh GMSJAOS GAMS_DIRECTORY: solve each model of this directory with
# JAOS under GAMS; a model aborts when an answer is wrong
set -u
link=$(realpath "$1")
gams=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/.config/GAMS"
"$link" --config > "$work/.config/GAMS/gamsconfig.yaml"
unset XDG_CONFIG_HOME
bad=0
cd "$work" || exit 1
for f in "$here"/*.gms; do
    n=$(basename "$f" .gms)
    if HOME=$work "$gams/gams" "$f" lo=2 lf="$n.log" o="$n.lst" lp=jaos mip=jaos \
            rmip=jaos qcp=jaos miqcp=jaos rmiqcp=jaos > /dev/null 2>&1 &&
            grep -q "SOLVER  JAOS" "$n.lst"; then
        echo "ok   $n"
    else
        bad=$((bad + 1))
        echo "FAIL $n"
        grep -E "^\*\*\*\* (Exec|[ 0-9])|JAOS:" "$n.lst" "$n.log" | head -8
    fi
done
[ $bad -eq 0 ] && echo "every GAMS model ends as it should"
exit $bad
