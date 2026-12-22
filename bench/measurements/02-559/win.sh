# win.sh : the same source for Windows without and with AVX2, beside Linux's two builds, alternated, least of 5
# PLAIN and WIDE are the Linux tools; bp and bv the mingw-w64 builds, bv with -DJAOS_VEC_UNALIGNED
# -Wa,-muse-unaligned-vector-move on src/vec.c and its first #if opened to _WIN32
for n in 25fv47 80bau3b d2q06c degen3 greenbea maros-r7 pilot pilot-ja stocfor3 truss dfl001; do
  g=$(ls m.$n.* | head -1)
  for r in 1 2 3 4 5; do
    for c in "lp $PLAIN" "lw $WIDE" "wp ./bp/jaos.exe" "ww ./bv/jaos.exe"; do
      set -- $c
      $2 solve $g --threads 1 2>/dev/null | tr -d '\r' | awk -v d=$1 '/^time/{print d,$2}'
    done
  done | awk -v n=$n '{if(!($1 in m)||$2<m[$1])m[$1]=$2} END{printf "%-9s linux %.3f windows %.3f\n",n,m["lw"]/m["lp"],m["ww"]/m["wp"]}'
done
