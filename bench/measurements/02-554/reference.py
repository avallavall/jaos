# optimum of a circulation QP to 120 digits by Murty's principal pivoting, rounded to doubles
import sys
from decimal import Decimal as D, getcontext
getcontext().prec=160
def read(p):
    c={};A={};lo={};up={};q={};sec='';cols=[]
    for l in open(p):
        if not l.startswith(' '): sec=l.split()[0]; continue
        f=l.split()
        if sec=='COLUMNS':
            if f[0] not in A: A[f[0]]=[];cols.append(f[0]);c[f[0]]=D(0);lo[f[0]]=D(0);up[f[0]]=None
            for r,v in zip(f[1::2],f[2::2]):
                if r=='obj': c[f[0]]=D(float(v))
                else: A[f[0]].append((int(r[1:]),D(float(v))))
        elif sec=='BOUNDS':
            if f[0]=='MI': lo[f[2]]=None
            elif f[0]=='UP': up[f[2]]=D(float(f[3]))
            elif f[0]=='LO': lo[f[2]]=D(float(f[3]))
        elif sec in('QUADOBJ','QMATRIX'): q[f[0]]=D(float(f[2]))
    return cols,c,A,lo,up,q
def solve(S,b):
    n=len(b);S=[r[:] for r in S];b=b[:]
    for k in range(n):
        for i in range(k+1,n):
            if S[i][k]!=0:
                f=S[i][k]/S[k][k]
                for j in range(k,n): S[i][j]-=f*S[k][j]
                b[i]-=f*b[k]
    for k in range(n-1,-1,-1):
        b[k]=(b[k]-sum(S[k][j]*b[j] for j in range(k+1,n)))/S[k][k]
    return b
p,out=sys.argv[1:3]
cols,c,A,lo,up,q=read(p); n=1+max(r for j in cols for r,_ in A[j]); reg=D(10)**-60
st={j:0 for j in cols}
def at(st):
    S=[[D(0)]*n for _ in range(n)];b=[D(0)]*n
    for i in range(n): S[i][i]=reg
    for j in cols:
        if st[j]==0:
            for r,v in A[j]:
                b[r]+=v*c[j]/q[j]
                for r2,v2 in A[j]: S[r][r2]+=v*v2/q[j]
        else:
            x=lo[j] if st[j]<0 else up[j]
            for r,v in A[j]: b[r]-=v*x
    y=solve(S,b); x={};d={}
    for j in cols:
        ay=sum(v*y[r] for r,v in A[j])
        x[j]=(ay-c[j])/q[j] if st[j]==0 else (lo[j] if st[j]<0 else up[j])
        d[j]=c[j]+q[j]*x[j]-ay
    return x,d,y
best=10**9;tries=0;it=0
while True:
    x,d,y=at(st);it+=1
    bad=[]
    for j in cols:
        if st[j]==0:
            if lo[j] is not None and x[j]<lo[j]: bad.append((j,-1))
            elif up[j] is not None and x[j]>up[j]: bad.append((j,1))
        elif st[j]<0 and d[j]<0: bad.append((j,0))
        elif st[j]>0 and d[j]>0: bad.append((j,0))
    if not bad: break
    if len(bad)<best: best=len(bad);tries=10
    else: tries-=1
    for j,s in (bad if tries>0 else bad[-1:]): st[j]=s
res=max(abs(sum(v*x[j] for j in cols for r,v in A[j] if r==i)) for i in range(n))
print('pivots',it,'pinned',sum(s!=0 for s in st.values()),'row residual %.1e'%res,'max |x| %.3e'%max(abs(v) for v in x.values()),'max |y| %.3e'%max(abs(v) for v in y),'obj %.17g'%sum(c[j]*x[j]+q[j]*x[j]*x[j]/2 for j in cols))
fr=[j for j in cols if st[j]==0];print('free',len(fr),'curvature %.1e..%.1e'%(min(q[j] for j in fr),max(q[j] for j in fr)))
print('nearest call: slack %.1e'%min([abs(x[j]-b) for j in fr for b in(lo[j],up[j]) if b is not None]),'dual %.1e'%min(abs(d[j]) for j in cols if st[j]!=0))
open(out+'.pt','w').writelines('%s %.17g\n'%(j,x[j]) for j in cols)
open(out+'.du','w').writelines('n%d %.17g\n'%(i,y[i]) for i in range(n))
open(out+'.st','w').writelines('%s %d\n'%(j,st[j]) for j in cols)
