# bend signs, and ground_h.png (heights of asphalt, gravel, grass ground for deep-looking surfaces): make_signs.py -- texDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
D,out=args(); reset(); S=1024
def hgt(n):
    h=load(f'{D}/{n}_disp.jpg',(S,S),True)[...,0]; a,b=np.percentile(h,[1,99]); return np.clip((h-a)/(b-a),0,1)
save(np.dstack([hgt('asphalt_02'),hgt('forest_ground_04'),hgt('leafy_grass')]),out+'/ground_h.png')
s=512; y,x=np.mgrid[0:s,0:s]/s; x=x+.5/s; y=y+.5/s; rng=np.random.default_rng(3)
def blur(a,n):
    for _ in range(n): a=(a+np.roll(a,1,0)+np.roll(a,-1,0)+np.roll(a,1,1)+np.roll(a,-1,1))/5
    return a
cl=blur(rng.random((s,s)),60); cl=(cl-cl.min())/(cl.max()-cl.min()); fine=blur(rng.random((s,s)),3)
# the board fills the picture; the strip on the right is bare metal
px_=x*1.25; m=px_<1; p=np.zeros((s,s,3)); yel=np.array([.93,.62,.05]); p[:]=yel*(.86+.14*cl[...,None])
e=np.minimum(np.minimum(px_,1-px_),np.minimum(y,1-y)); bl=np.zeros((s,s),bool); bl|=(e>.025)&(e<.05)
u=(px_-.5+y-.5)*.7071; v=(y-.5-(px_-.5))*.7071 # upright axes of the diamond
def seg(ax,ay,bx,by,w):
    dx,dy=bx-ax,by-ay; t=np.clip(((u-ax)*dx+(v-ay)*dy)/(dx*dx+dy*dy),0,1); return np.hypot(u-ax-t*dx,v-ay-t*dy)<w
pts=[(-.06,-.34),(-.06,-.10),(-.04,.0),(.02,.08),(.10,.16)]
for a,b in zip(pts,pts[1:]): bl|=seg(*a,*b,.042)
hx,hy=.215,.275; d=np.array([.707,.707]); al=(hx-u)*d[0]+(hy-v)*d[1]; sd=np.abs((u-hx)*d[1]-(v-hy)*d[0]); bl|=(al>0)&(al<.19)&(sd<al*.68)
p[bl&m]=np.array([.03,.03,.03]); gr=np.array([.42,.43,.44]); p[~m]=gr*(.8+.4*cl[~m][:,None]); rust=np.clip((cl*.6+fine*.6-.62)*6,0,1)*np.clip(1-e*9,0,1); p=p*(1-rust[...,None]*.8)+np.array([.25,.11,.05])*rust[...,None]*.8; p*=(.9+.2*fine)[...,None]
save(p,out+'/sign.jpg',92); n=np.dstack([np.full((s,s),.5),np.full((s,s),.5),np.where(m,.45,.6)+.1*cl]); save(n,out+'/sign_n.jpg',92)
def quad(a,b,c,d,nn,uv): return [[*q,*nn,*t] for q,t in ((a,uv[0]),(b,uv[1]),(c,uv[2]),(a,uv[0]),(c,uv[2]),(d,uv[3]))]
for tag,mir in(('r',1),('l',-1)):
    g=[]; r=.53; cy=2.05; z=.035; P=[(0,cy-r),(r,cy),(0,cy+r),(-r,cy)]; T=[(0,1),(.8,1),(.8,0),(0,0)] # bottom, right, top, left
    T=[(0,1),(.8,1),(.8,0),(0,0)] if mir>0 else [(0,1),(0,0),(.8,0),(.8,1)]
    g+=quad(*[(a,b,z) for a,b in P],(0,0,1),T); g+=quad(*[(a,b,z-.012) for a,b in P[::-1]],(0,0,-1),[(.85,.1),(.97,.1),(.97,.9),(.85,.9)])
    for k in range(8):
        a,b=[2*math.pi*(k+i)/8 for i in(0,1)]; w=.032; A,B=(math.cos(a)*w,math.sin(a)*w),(math.cos(b)*w,math.sin(b)*w); nn=(math.cos((a+b)/2),0,math.sin((a+b)/2)); g+=quad((A[0],-.5,A[1]-.01),(B[0],-.5,B[1]-.01),(B[0],2.45,B[1]-.01),(A[0],2.45,A[1]-.01),nn,[(.84,.98),(.98,.98),(.98,.02),(.84,.02)])
    lbm(f'{out}/sign_{tag}.lbm',[('sign',np.array(g,np.float32),None)])
print('DONE')
