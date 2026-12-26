# small high-wing propeller plane that pulls the banner: make_plane.py -- outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
out,=args(); reset(); S=256; C=[(.62,.035,.03),(.86,.85,.82),(.03,.045,.06),(.05,.05,.055)]; R=[.32,.34,.10,.55]
p=np.zeros((S,S,3)); n=np.full((S,S,3),.5)
for i in range(4): p[:,i*64:(i+1)*64]=np.array(C[i])**(1/2.2); n[:,i*64:(i+1)*64,2]=R[i]
save(p,out+'/plane.jpg',95); save(n,out+'/plane_n.jpg',95); T=[]
def skin(P,cell,close=False):
    """P: rows x cols x 3 points; cell(i,j) = colour of that patch"""
    P=np.array(P,float); r,c,_=P.shape; N=np.zeros_like(P); F=[]
    for i in range(r-1):
        for j in range(c-1):
            for t in(((i,j),(i,j+1),(i+1,j+1)),((i,j),(i+1,j+1),(i+1,j))):
                a,b,d=[P[k] for k in t]; q=np.cross(b-a,d-a); 
                if np.linalg.norm(q)<1e-9: continue
                F.append((t,cell(i,j)))
                for k in t: N[k]+=q
    if close: s=N[:,0]+N[:,-1]; N[:,0]=s; N[:,-1]=s
    mid=P.reshape(-1,3).mean(0); N/=np.maximum(np.linalg.norm(N,axis=2,keepdims=True),1e-9)
    if ((P-P.mean(1,keepdims=True))*N).sum()<0: N=-N
    for t,k in F:
        for q in t: T.append([*P[q],*N[q],(k+.5)/4,.5])
def ring(z,cy,w,h,e=2.4,m=24):
    o=[]
    for k in range(m+1):
        a=2*math.pi*k/m; c,s=math.cos(a),math.sin(a); o.append((w*math.copysign(abs(c)**(2/e),c),cy+h*math.copysign(abs(s)**(2/e),s),z))
    return o
body=[(-3.3,.0,.02,.02),(-3.28,.0,.30,.28),(-3.1,.0,.44,.42),(-2.4,.0,.50,.50),(-1.75,.04,.54,.56),(-1.2,.24,.56,.80),(-.6,.28,.56,.86),(.2,.28,.55,.84),(.8,.22,.50,.72),(1.6,.14,.38,.50),(2.6,.12,.24,.32),(3.7,.14,.09,.16),(3.9,.15,.02,.06)]
def bc(i,j):
    a=(j+.5)/24*2*math.pi; s=math.sin(a)
    if 4<=i<=7 and .30<s<.93: return 2
    return 0 if s>-.15 else 1
skin([ring(*b) for b in body],bc,True)
def wing(half,z0,z1,y,t,cell,dih=0,sweep=0):
    rows=[]
    for u in np.linspace(-1,1,17):
        k=1-max(0,abs(u)-.86)**2*22; x=u*half; a=[]
        for v in range(17):
            q=2*math.pi*v/16; c=(1-math.cos(q))/2; th=t*k*(math.sqrt(max(c,0))*1.5-c*1.5+.02)*(1 if q<math.pi else -.45); m=(z0+z1)/2; a.append((x,y+abs(x)*dih+th,m+((z0+(z1-z0)*c)-m)*max(k,.3)+abs(x)*sweep))
        rows.append(a)
    skin(rows,cell,True)
wing(5.4,-1.35,.35,1.13,.34,lambda i,j:0 if i in(0,1,2,13,14,15) else 1,.018); wing(1.75,2.95,3.95,.22,.12,lambda i,j:0,0,.05)
fin=[]
for y,a,b in((.15,2.7,3.95),(.7,3.05,4.08),(1.15,3.35,4.15),(1.42,3.62,4.12),(1.48,3.8,4.0)):
    fin.append([(.05*math.sin(2*math.pi*v/12)*(1-.5*(y>1)),y,(a+b)/2-(b-a)/2*math.cos(2*math.pi*v/12)) for v in range(13)])
skin(fin,lambda i,j:0 if i!=1 else 1,True)
def tube(a,b,r,c,m=8,r2=None):
    a,b=np.array(a,float),np.array(b,float); d=(b-a)/np.linalg.norm(b-a); u=np.cross(d,[0,0,1] if abs(d[2])<.9 else [0,1,0]); u/=np.linalg.norm(u); v=np.cross(d,u)
    skin([[q+(u*math.cos(2*math.pi*k/m)+v*math.sin(2*math.pi*k/m))*w for k in range(m+1)] for q,w in((a,1e-3),(a,r),(b,r2 or r),(b,1e-3))],lambda i,j:c,True)
for s in(-1,1):
    tube((s*.5,-.38,-.75),(s*2.7,1.12,-.75),.045,1); tube((s*.5,-.38,-.55),(s*2.7,1.12,-.2),.04,1); tube((s*.35,-.40,-1.5),(s*1.0,-1.12,-1.6),.05,1); tube((s*.93,-1.15,-1.6),(s*1.10,-1.15,-1.6),.30,3,16)
tube((0,-.02,3.6),(0,-.28,3.85),.03,3); tube((-.03,-.30,3.88),(.03,-.30,3.88),.10,3,10); tube((0,0,-3.28),(0,0,-3.55),.17,0,14,.05)
lbm(out+'/plane.lbm',[('plane',np.array(T,np.float32),None)]); T.clear()
for s in(-1,1): skin([[(s*x-w*math.cos(2*math.pi*k/8)*math.cos(t),0+w*math.cos(2*math.pi*k/8)*0+.0,0) if 0 else (w*math.cos(2*math.pi*k/8)*math.cos(t),s*x,.022*math.sin(2*math.pi*k/8)+w*math.cos(2*math.pi*k/8)*math.sin(t)) for k in range(9)] for x,w,t in((.05,.05,.9),(.4,.10,.6),(.8,.09,.35),(1.0,.02,.3))],lambda i,j:3,True)
lbm(out+'/prop.lbm',[('plane',np.array(T,np.float32),None)]); print('DONE')
