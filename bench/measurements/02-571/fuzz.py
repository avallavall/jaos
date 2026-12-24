import random,subprocess,sys,os,re
from concurrent.futures import ThreadPoolExecutor
b,seed0,n,out=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4]
other=sys.argv[5] if len(sys.argv)>5 and sys.argv[5]!='-' else None
os.makedirs(out,exist_ok=True)
def cover(r):
    N,M=r.randint(12,45),r.randint(10,45); d=r.uniform(.06,.2)
    c=[1]*N if r.random()<.6 else [r.randint(1,4) for _ in range(N)]
    rows=[]
    for i in range(M):
        t=[j for j in range(N) if r.random()<d]
        while len(t)<2: t=sorted(set(t+[r.randrange(N)]))
        rows.append(' + '.join('v%d'%j for j in t)+' >= %d'%(1 if len(t)<4 or r.random()<.8 else 2))
    return 'min',['%d v%d'%(c[j],j) for j in range(N)],rows,['0 <= v%d <= 1'%j for j in range(N)],['v%d'%j for j in range(N)]
def pack(r):
    N,M=r.randint(8,30),r.randint(10,90)
    rows=[]
    for i in range(M):
        t=r.sample(range(N),min(N,r.choice([2,2,2,3,3,4,6])))
        rows.append(' + '.join('v%d'%j for j in t)+(' = 1' if r.random()<.05 else ' <= 1'))
    if r.random()<.5:
        t=r.sample(range(N),min(N,8)); rows.append(' + '.join('%d v%d'%(r.randint(2,9),j) for j in t)+' <= %d'%r.randint(8,25))
    return 'max',['%d v%d'%(r.randint(1,9) if r.random()<.9 else -2,j) for j in range(N)],rows,['0 <= v%d <= 1'%j for j in range(N)],['v%d'%j for j in range(N)]
def defined(r):
    N,M=r.randint(6,18),r.randint(3,10); k=r.randint(1,3); g=r.choice([1,1,2,3]); neg=r.random()<.3
    rows=[]; o=[]; bnd=[]
    for q in range(k):
        s=r.choice([1,1,-1,2]); t=[j for j in range(N) if r.random()<.6] or [0]
        rows.append('%d z%d'%(s*g,q)+''.join(' + %d v%d'%(-g*r.randint(1,9)*s*r.choice([1,1,1,2]),j) for j in t)+' = %d'%(g*s*r.randint(0,3)))
        o.append('%d z%d'%(r.randint(1,3),q)); bnd.append('z%d >= 0'%q if not neg else 'z%d free'%q)
    for i in range(M):
        t=[j for j in range(N) if r.random()<.5]
        if len(t)<2: continue
        c=[r.randint(1,30) for _ in t]
        rows.append(' + '.join('%d v%d'%(a,j) for a,j in zip(c,t))+' >= %d'%r.randint(1,sum(c)))
    ub=r.choice([1,1,3]); bnd+=['0 <= v%d <= %d'%(j,ub) for j in range(N)]
    return 'min',o,rows,bnd,['v%d'%j for j in range(N)]
def tied(r):
    N=r.randint(8,22); ub=[r.choice([1,1,1,1,2,3]) for _ in range(N)]; rows=[]
    lin=lambda t:' + '.join('%d v%d'%(a,j) for a,j in t)
    for i in range(r.randint(3,9)):
        t=[(r.choice([1,1,-1,-2]),j) for j in r.sample(range(N),r.randint(2,6))]
        k=r.randint(0,3); b=r.choice([0,0,0,1])
        if k==0: rows+=[lin(t)+' <= %d'%b,lin([(-a,j) for a,j in t])+' <= %d'%-b]
        elif k==1: rows.append(lin(t)+' = %d'%b)
        elif k==2:
            y=r.randrange(N); z=[(1,j) for _,j in t if j!=y]
            if z: rows+=[lin(z+[(-len(z),y)])+' <= 0',lin(z+[(-len(z),y)])+' >= 0'] if r.random()<.5 else [lin(z+[(-len(z)-r.randint(0,3),y)])+' <= 0']
        else: rows.append(lin([(abs(a)*r.randint(1,7),j) for a,j in t])+r.choice([' <= %d',' >= %d'])%r.randint(3,20))
    f=r.random()<.3
    return r.choice(['min','max']),[('%d v%d'%(r.randint(-9,15),j) if not f else '%.2f v%d'%(r.uniform(-3,5),j)) for j in range(N)],rows,['0 <= v%d <= %d'%(j,ub[j]) for j in range(N)],['v%d'%j for j in range(N) if j<N-2 or r.random()<.7]
def gap(r):
    A,J=r.randint(2,4),r.randint(5,10); rows=[];o=[];g=[]
    w=[[r.randint(5,25) for _ in range(J)] for _ in range(A)]
    for a in range(A):
        for j in range(J): o.append('%d x%d_%d'%(r.randint(10,40),a,j)); g.append('x%d_%d'%(a,j))
    for j in range(J): rows.append(' + '.join('x%d_%d'%(a,j) for a in range(A))+' = 1')
    for a in range(A): rows.append(' + '.join('%d x%d_%d'%(w[a][j],a,j) for j in range(J))+' <= %d'%int(sum(w[a])/A*r.uniform(.8,1.1)))
    return 'min',o,rows,['0 <= %s <= 1'%v for v in g],g
def one(k):
    r=random.Random(seed0*1000003+k)
    s,o,rows,bnd,gen=([cover,pack,defined,gap,tied][k%5] if len(sys.argv)<=6 else globals()[sys.argv[6]])(r)
    p='%s/%d.lp'%(out,k)
    fix=lambda q:q.replace('+ -','- ')
    open(p,'w').write(('Minimize' if s=='min' else 'Maximize')+'\n obj: '+fix(' + '.join(o))+'\nSubject To\n'+''.join(' c%d: %s\n'%(i,fix(q)) for i,q in enumerate(rows))+'Bounds\n'+''.join(' '+x+'\n' for x in bnd)+'General\n '+' '.join(gen)+'\nEnd\n')
    def run(b,*a):
        q=subprocess.run([b,'solve',p,'--threads','1','--work-limit','3000000000','--log','summary',*a],capture_output=True,text=True)
        d=dict(l.split(None,1) for l in q.stdout.splitlines() if len(l.split(None,1))==2)
        return d.get('status','?'+q.stderr[-100:]),d.get('objective'),q.stderr,int(d.get('nodes','0')),int(d.get('work_units','0'))
    s1,o1,l1,n1,w1=run(b); s2,o2,_,n2,w2=run(b,'--no-mip-presolve','--cut-rounds','0','--mir-rounds','0','--cover-rounds','0','--cut-depth','0','--clique-rounds','0','--hull-rounds','0','--no-heuristics') if not other else run(other)
    m=re.search(r'point at the bound ran (\d+) times for (\d+)',l1)
    bad=s1!=s2 or (o1 is not None and o2 is not None and abs(float(o1)-float(o2))>1e-6*(1+abs(float(o2))))
    hit=int(m.group(2)) if m else 0
    if not bad and not hit: os.remove(p)
    return bad,'joined a row' in l1,'became one equality' in l1,'as the rest of an equality' in l1,'coefficients lowered' in l1,'follow a binary' in l1,m is not None,hit,'an equality gives' in l1,k,s1,o1,s2,o2,n1,n2,w1,w2
with ThreadPoolExecutor(3) as ex: res=list(ex.map(one,range(n)))
print('models',n,*sum(([w,sum(r[i]>0 for r in res)] for i,w in ((1,'joined'),(2,'opposite'),(3,'replaced'),(4,'lowered'),(5,'followed'),(6,'aimed'),(7,'found'),(8,'grid'),(0,'bad'))),[]),'optimal',sum(r[10]=='optimal' for r in res),'work',sum(r[16] for r in res),sum(r[17] for r in res))
for r in res:
    if r[0]: print('BAD',r[9:])
