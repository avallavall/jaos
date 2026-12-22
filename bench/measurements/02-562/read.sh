#!/bin/bash
# SPDX-License-Identifier: Apache-2.0
# bash read.sh JAOS MINELIB WORK: MINELIB holds newman1/, zuck_small/ and kd/
# as MineLib ships them; WORK gets the models, the points and the logs.
set -u
jaos=$1 lib=$2 work=$3
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$work"
for n in newman1 zuck_small kd; do
    [ -f "$work/$n.mps.gz" ] || python3 -I "$here/cpit.py" write "$lib" "$n" "$work/$n.mps.gz"
    echo "== $n"
    "$jaos" solve "$work/$n.mps.gz" --time-limit 600 --log progress \
        --write-point "$work/$n.pt" 2> "$work/$n.log" |
        grep -E '^(status|objective|bound|nodes|time) '
    [ -f "$work/$n.pt" ] && python3 -I "$here/cpit.py" check "$lib" "$n" "$work/$n.pt"
done
