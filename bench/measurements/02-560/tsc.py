import sys,re
p=sys.argv[1]; new=sys.argv[2]=='new'; s=open(p,newline='').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(a[:80],s.count(a)); s=s.replace(a,b)
sub('#include <string.h>\n','''#include <string.h>
#include <stdio.h>
#include <x86intrin.h>
static unsigned long long TS[8]; static long long TC[8];
__attribute__((destructor)) static void ts_show(void){ static const char *const N[8]={"fw1","fwN","mid","bw1","bwN","num","sym","perm"}; for(int i=0;i<8;i++) if(TS[i]) fprintf(stderr,"%s %.0fM/%lld ",N[i],TS[i]/1e6,TC[i]); fprintf(stderr,"\\n"); }
#define TK(i) do{unsigned long long q=__rdtsc();TS[i]+=q-t0_;TC[i]++;t0_=q;}while(0)
#define T0 unsigned long long t0_=__rdtsc()
''')
i=s.index('void jm_ldlt_solve('); j=s.index('void jm_chol_solve(')
b=s[i:j]
b=b.replace('    for (int64_t k = 0; k < n; k++)\n        y[k] = b[c->perm[k]];\n','    T0;\n    for (int64_t k = 0; k < n; k++)\n        y[k] = b[c->perm[k]];\n    TK(7);\n',1)
b=b.replace('    for (int64_t k = 0; k < n; k++)\n        y[k] /= c->d[k];\n','    TK(1);\n    for (int64_t k = 0; k < n; k++)\n        y[k] /= c->d[k];\n    TK(2);\n',1)
b=b.replace('    for (int64_t k = 0; k < n; k++)\n        b[c->perm[k]] = y[k];\n','    TK(4);\n    for (int64_t k = 0; k < n; k++)\n        b[c->perm[k]] = y[k];\n    TK(7);\n',1)
s=s[:i]+b+s[j:]
i=s.index('jaos_status jm_ldlt_numeric('); j=s.index('void jm_ldlt_solve(')
b=s[i:j]; b=b.replace('    int64_t eliminated = 0;\n','    int64_t eliminated = 0; T0;\n',1).replace('    int64_t gathered = 0, eliminated = 0;\n','    int64_t gathered = 0, eliminated = 0; T0;\n',1)
k=b.rindex('    return JAOS_OK;'); b=b[:k]+'    TK(5);\n'+b[k:]
s=s[:i]+b+s[j:]
open(p,'w',newline='').write(s)
