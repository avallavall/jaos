#!/bin/bash
# cblib.sh JAOS DIR [NAMES...]: CBLIB's continuous models with exponential
# cones, fetched into DIR when they are not there, through JAOS and through
# Clarabel, one after the other on one thread. One line a model: name, the
# two statuses, objectives, iterations and seconds.
J=$1; D=$2; shift 2
H=$(cd "$(dirname "$0")" && pwd)
PY=${PY:-$H/../../../build/compare/venv/bin/python3}
[ $# -gt 0 ] || set -- beck751 beck752 beck753 bss1 bss2 car cx02-100 cx02-200 \
    demb761 demb762 demb763 demb781 demb782 fang88 fiac81a fiac81b gp_dave_1 \
    gp_dave_2 gp_dave_3 gptest isil01 jha88 mra01 mra02 rijc781 rijc782 \
    rijc783 rijc784 rijc785 rijc786 rijc787 varun \
    LogExpCR-n{20,100,500}-m{400,800,1200,1600,2000}
mkdir -p "$D"
for n in "$@"; do
    f=$D/$n.cbf.gz
    [ -s "$f" ] || curl -sf -m 120 -o "$f" \
        "https://cblib.zib.de/download/all/$n.cbf.gz" || { echo "$n not fetched"; continue; }
    a=$("$J" solve "$f" --threads 1 2>/dev/null | awk '/^status/{s=$2}
        /^objective/{o=$2} /^iterations/{i=$2} /^time/{t=$2}
        END{printf "%s %s %d %.4f", s, o == "" ? "-" : o, i, t}')
    b=$("$PY" "$H/clar.py" "$f" | cut -d' ' -f2-)
    echo "$n jaos $a clarabel $b"
done
