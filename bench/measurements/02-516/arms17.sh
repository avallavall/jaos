# arms17.sh — MIPLIB 2017's 30 at 1e10 work units under the probe cap in iterations: off, 500, 250 and 100 at every node
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j516/v
[ -e $T/bench/instances-miplib2017 ] || ln -s $R/bench/instances-miplib2017 $T/bench/instances-miplib2017
O=~/j516/m17; mkdir -p $O
cd $T
arm() {
  [ -s $O/$1.txt ] && return
  ./build/bench/run -j 3 -m bench/miplib2017.manifest -e mip -d bench/instances-miplib2017 -L 1e10 -o $O/$1.tmp > /dev/null 2>&1
  mv $O/$1.tmp $O/$1.txt
}
arm off
JAOS_PIT=500 arm all500
JAOS_PIT=250 arm all250
JAOS_PIT=100 arm all100
cd $O && { python3 $R/bench/measurements/02-328/m17sum.py off=off.txt all500=all500.txt all250=all250.txt all100=all100.txt; python3 $R/bench/measurements/02-510/m3cmp.py off.txt all500.txt all250.txt all100.txt; } | tee $S/miplib2017-arms.txt
