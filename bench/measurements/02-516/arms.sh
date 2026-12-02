# arms.sh — MIPLIB 3 under the probe cap in iterations: off, 100, 250, 500 and 1000 at every node, and 500 at the root alone
S=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$S/../../.." && pwd)
T=~/j516/v
if [ ! -x $T/build/cli/jaos ] || [ ! -x $T/build/bench/run ]; then
  rm -rf $T; mkdir -p $T; (cd $R && git archive HEAD | tar -x -C $T)
  python3 $S/probeit.py $T || exit 1
  (cd $T && make -s build/cli/jaos build/bench/run > build.log 2>&1) || { tail -5 $T/build.log; exit 1; }
  ln -s $R/bench/instances-miplib $T/bench/instances-miplib
fi
O=~/j516/m3; mkdir -p $O
cd $T
arm() {
  [ -s $O/$1.txt ] && return
  ./build/bench/run -j 2 -m bench/miplib.manifest -e mip -d bench/instances-miplib -o $O/$1.tmp > /dev/null 2>&1
  mv $O/$1.tmp $O/$1.txt
}
arm off
JAOS_PIT=500 arm all500
JAOS_PIT=250 arm all250
JAOS_PIT=1000 arm all1000
JAOS_PIT=100 arm all100
JAOS_PIT=500 JAOS_PIT_ROOT=1 arm root500
cd $O && python3 $R/bench/measurements/02-510/m3cmp.py off.txt all100.txt all250.txt all500.txt all1000.txt root500.txt | tee $S/miplib3-arms.txt
