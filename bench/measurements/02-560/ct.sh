# ct.sh ROUNDS "dirs" names... : conic seconds, least of ROUNDS, work, iterations, objective; ratios to the first
R=$1; read -ra DS <<< "$2"; shift 2
for n in "$@"; do f=$(ls ~/jg18/bench/instances-cblib/$n.cbf.gz)
for i in $(seq $R); do for d in "${DS[@]}"; do timeout 120 ~/$d/build/cli/jaos solve $f --threads 1 2>/dev/null | awk -v d=$d '/^status/{s=$2}/^iter/{i=$2} /^work_u/{w=$2} /^time/{t=$2} /^obj/{o=$2} END{print d,t,i,w,o,s}'; done; done | awk -v n=$n -v L="${DS[*]}" '{if(!($1 in m)||$2<m[$1])m[$1]=$2; z[$1]=$3" "$5" "$6; w[$1]=$4} END{k=split(L,o," "); printf "%s",n; for(i=1;i<=k;i++)printf " | %s %.3f (%.2f, work %.2f) %s",o[i],m[o[i]],m[o[i]]/m[o[1]],w[o[i]]/w[o[1]],z[o[i]]; print ""}'
done
