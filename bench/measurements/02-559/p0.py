import math,re,sys
def rd(t):
    d={}
    for l in t.splitlines():
        if l.startswith('#') or not l.strip(): continue
        f=l.split('\t')
        if len(f)>=6: d.setdefault(f[0],{})[f[1]]=(f[2],f[4],float(f[5].strip(',')) if f[5].strip(',').replace('.','').isdigit() else None)
    return d
a=rd(open(sys.argv[1]).read()); b=rd(open(sys.argv[2]).read())
g=lambda v: math.exp(sum(map(math.log,v))/len(v)) if v else 0
for s in ('clp','highs','soplex'):
    for nm,keep in (('floor of the old record',a),('floor of the new',b)):
        S=[k for k in a if all(keep[k].get(x) and keep[k][x][2] and keep[k][x][2]>=0.05 for x in ('jaos',s)) and all(d[k].get(x) and d[k][x][2] for d in (a,b) for x in ('jaos',s))]
        print(s,nm,len(S),'old %.3f new %.3f | jaos new/old %.3f %s new/old %.3f'%(g([a[k]['jaos'][2]/a[k][s][2] for k in S]),g([b[k]['jaos'][2]/b[k][s][2] for k in S]),g([b[k]['jaos'][2]/a[k]['jaos'][2] for k in S]),s,g([b[k][s][2]/a[k][s][2] for k in S])))
S=[k for k in a if a[k].get('clp') and a[k]['clp'][2] and a[k]['clp'][2]>=0.05 and a[k]['jaos'][2]>=0.05]
for k in S: print('%-9s jaos %.3f %.3f clp %.3f %.3f  ratio %.2f %.2f'%(k,a[k]['jaos'][2],b[k]['jaos'][2],a[k]['clp'][2],b[k]['clp'][2],a[k]['jaos'][2]/a[k]['clp'][2],b[k]['jaos'][2]/b[k]['clp'][2]))
