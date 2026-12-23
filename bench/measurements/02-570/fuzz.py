import random,subprocess,sys,os
from concurrent.futures import ThreadPoolExecutor
b,seed0,n,out=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4]
os.makedirs(out,exist_ok=True)
def lot(r):
    I,T=r.randint(1,3),r.randint(3,6); o=[];rows=[];bnd=[];gen=[];
    cap=r.randint(20,60)
    for i in range(I):
        for t in range(T):
            o+=['%d x%d_%d'%(r.randint(0,3),i,t),'%d y%d_%d'%(r.randint(10,90),i,t),'%d s%d_%d'%(r.randint(1,4),i,t)]
            d=r.randint(0,cap//I)
            p='s%d_%d'%(i,t-1) if t else None
            rows.append(('- 1 %s '%p if 0 else '')+'x%d_%d'%(i,t)+(' + '+p if p else '')+' - s%d_%d = %d'%(i,t,d))
            rows.append('x%d_%d - %d y%d_%d <= 0'%(i,t,r.choice([cap,cap,cap//2+7]),i,t))
            if r.random()<.2: gen.append('y%d_%d'%(i,t)); bnd.append('0 <= y%d_%d <= 2'%(i,t))
            else: bnd.append('0 <= y%d_%d <= 1'%(i,t)); gen.append('y%d_%d'%(i,t))
    for t in range(T): rows.append(' + '.join('x%d_%d + %d y%d_%d'%(i,t,r.randint(1,9),i,t) for i in range(I))+' <= %d'%(cap+10))
    return 'min',o,rows,bnd,gen
def mix(r):
    N,M=r.randint(6,14),r.randint(2,7);ni=r.randint(3,N)
    o=['%d v%d'%(r.randint(-20,20),j) for j in range(N)];rows=[];bnd=[]
    for i in range(M):
        t=[(r.randint(-30,60) if r.random()<.5 else r.randint(1,9),j) for j in range(N) if r.random()<.6]
        t=[a for a in t if a[0]]
        if not t: continue
        s=sum(abs(a) for a,_ in t)
        rows.append(' + '.join('%d v%d'%a for a in t)+' %s %d'%(r.choice(['<=','>=','<=']),r.randint(-s//4,s)))
    for j in range(N): bnd.append('%d <= v%d <= %d'%(r.choice([0,0,0,-3]),j,r.choice([1,1,3,10])))
    return r.choice(['min','max']),o,rows,bnd,['v%d'%j for j in range(ni)]
def one(k):
    r=random.Random(seed0*1000003+k)
    s,o,rows,bnd,gen=(lot if k%2 else mix)(r)
    p='%s/%d.lp'%(out,k)
    fix=lambda q:q.replace('+ -','- ')
    open(p,'w').write(('Minimize' if s=='min' else 'Maximize')+'\n obj: '+fix(' + '.join(o))+'\nSubject To\n'+''.join(' c%d: %s\n'%(i,fix(q)) for i,q in enumerate(rows))+'Bounds\n'+''.join(' '+x+'\n' for x in bnd)+'General\n '+' '.join(gen)+'\nEnd\n')
    def run(*a):
        q=subprocess.run([b,'solve',p,'--threads','1','--work-limit','3000000000','--log','summary',*a],capture_output=True,text=True)
        d=dict(l.split(None,1) for l in q.stdout.splitlines() if len(l.split(None,1))==2)
        return d.get('status','?'+q.stderr[-100:]),d.get('objective'),q.stderr
    s1,o1,l1=run(); s2,o2,_=run('--cut-rounds','0','--mir-rounds','0','--cover-rounds','0','--cut-depth','0','--clique-rounds','0','--hull-rounds','0')
    took='starts again' in l1; ran='more rounds' in l1
    bad=s1!=s2 or (o1 is not None and o2 is not None and abs(float(o1)-float(o2))>1e-6*(1+abs(float(o2)))) 
    if not bad: os.remove(p)
    return bad,took,ran,k,s1,o1,s2,o2
with ThreadPoolExecutor(3) as ex: res=list(ex.map(one,range(n)))
print('models',n,'ran',sum(r[2] for r in res),'took',sum(r[1] for r in res),'bad',sum(r[0] for r in res),'optimal',sum(r[4]=='optimal' for r in res))
for r in res:
    if r[0]: print(r[3:])
