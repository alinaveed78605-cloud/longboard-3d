# models the longboard: deck, trucks, wheels (all made by code)
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
import bmesh
tex,out=args(); reset(); LEN,WID,TH=1.0,.245,.0115 # deck lies along game z
def halfw(t): # t -1..1 along the deck: drop-through shape with narrow ends
    a=abs(t); w=WID/2*(1-.10*a*a)
    if a>.70: k=(a-.70)/.30; w=w*(1-.42*min(1,k*3.2)**2*(3-2*min(1,k*3.2))) if k<.3125 else w*.58
    if a>.93: w*=math.sqrt(max(0,1-((a-.93)/.07)**2))
    return max(w,.002)
def surf(x,t): u=x/(WID/2); return .010*u*u+.012*max(0,abs(t)-.72)/.28*1.2-.006*(1-t*t)*.6 # concave, ends up, little camber
nz,nx=72,12; top=[];bot=[];side=[]
def P(i,j): t=-1+2*i/nz; x=halfw(t)*(-1+2*j/nx); return x,surf(x,t),t*LEN/2
def quad(L,a,b,c,d,na,nb,nc,nd,uv):
    for k in((0,1,2),(0,2,3)):
        for q in k: p=(a,b,c,d)[q]; n=(na,nb,nc,nd)[q]; L.append([*p,*n,*uv[q]])
def nrm(i,j,s):
    a=np.array(P(min(i+1,nz),j))-np.array(P(max(i-1,0),j)); b=np.array(P(i,min(j+1,nx)))-np.array(P(i,max(j-1,0))); n=np.cross(a,b); n=n/max(1e-9,np.linalg.norm(n)); n=n if n[1]>0 else -n; return n*s
for i in range(nz):
    for j in range(nx):
        c=[(i,j),(i+1,j),(i+1,j+1),(i,j+1)]; p=[np.array(P(*q)) for q in c]; uv=[(q[0]/WID+.5,q[2]/LEN+.5) for q in p]
        quad(top,*p,*[nrm(*q,1) for q in c],uv); d=np.array([0,-TH,0]); r=c[::-1]; quad(bot,*[np.array(P(*q))+d for q in r],*[nrm(*q,-1) for q in r],[uv[3],uv[2],uv[1],uv[0]])
for j,s in((0,-1),(nx,1)):
    for i in range(nz):
        a,b=np.array(P(i,j)),np.array(P(i+1,j)); t=b-a; n=np.array([t[2],0,-t[0]])*s; n=n/max(1e-9,np.linalg.norm(n)); d=np.array([0,-TH,0]); q=[a,b,b+d,a+d] if s<0 else [b,a,a+d,b+d]
        z=[x[2]*3 for x in q]; quad(side,*q,n,n,n,n,[(z[0],0),(z[1],0),(z[2],1),(z[3],1)])
def A(l): return np.array(l,np.float32)
def fixw(g): # make the winding agree with the normals
    g=g.reshape(-1,3,8); n=np.cross(g[:,1,:3]-g[:,0,:3],g[:,2,:3]-g[:,0,:3]); f=(n*g[:,:,3:6].sum(1)).sum(1)<0; g[f]=g[f][:,::-1]; return g.reshape(-1,8)
def obj(bm,name='o',bevel=0,smooth=35):
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o)
    if bevel: b=o.modifiers.new('b','BEVEL'); b.width=bevel; b.segments=3; b.limit_method='ANGLE'
    bpy.context.view_layer.objects.active=o; o.select_set(True); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth)); o.select_set(False); bpy.context.view_layer.update(); return o
def cyl(r,l,axis='X',loc=(0,0,0),seg=24,r2=None,bevel=0,smooth=35):
    bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=seg,radius1=r,radius2=r if r2 is None else r2,depth=l); R={'X':M.Rotation(math.pi/2,4,'Y'),'Y':M.Rotation(math.pi/2,4,'X'),'Z':M.Identity(4)}[axis]; bmesh.ops.transform(bm,matrix=M.Translation(loc)@R,verts=bm.verts); return obj(bm,'c',bevel,smooth)
def box(s,loc=(0,0,0),rot=0,bevel=.003):
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1); bmesh.ops.transform(bm,matrix=M.Translation(loc)@M.Rotation(rot,4,'X')@M.Diagonal((*s,1)),verts=bm.verts); return obj(bm,'b',bevel)
def G(os_): return np.vstack([x[0] for o in os_ for x in geo(o).values()])
# Blender: board along y (game z = -y); x across; z up
bolts=[cyl(.004,.004,'Z',(sx*.021,s*(.39+k*.027),surf(0,.8)+.001),10) for s in(-1,1) for sx in(-1,1) for k in(-1,1)]
base=[box((.056,.085,.010),(0,s*.39,surf(0,.78)-TH-.005)) for s in(-1,1)]
lbm(out+'/board.lbm',[('grip',fixw(A(top)),None),('deckwood',fixw(A(bot)),None),('deckside',fixw(A(side)),None),('metal',G(bolts+base),None)])
# truck: origin at the middle of the axle, kingpin leaning to +y (game -z)
tr=[cyl(.0125,.150,'X',(0,0,0),20,bevel=.002),cyl(.004,.222,'X',(0,0,0),12),box((.05,.030,.030),(0,.010,.010),.6,.006),cyl(.016,.020,'Z',(0,.020,.022),18,bevel=.003),cyl(.013,.016,'Z',(0,.026,.006),18,bevel=.003)]
for o in tr[3:]: o.rotation_euler=(-.5,0,0)
bpy.context.view_layer.update(); lbm(out+'/truck.lbm',[('metal',G(tr),None)])
# wheel: 70 mm, axle along x, printed core
w=cyl(.035,.050,'X',(0,0,0),40,bevel=.0075,smooth=60); core=cyl(.0135,.0515,'X',(0,0,0),24,bevel=.001); nut=cyl(.0055,.057,'X',(0,0,0),6)
lbm(out+'/wheel.lbm',[('urethane',G([w]),None),('core',G([core]),None),('metal',G([nut]),None)])
# pictures
rng=np.random.default_rng(4); S=512
def nn(f,r,amp=0):
    n=np.zeros((S,S,3),np.float32)+.5; n[...,2]=r
    if amp: h=rng.random((S,S)).astype(np.float32); n[...,0]+=(np.roll(h,1,1)-h)*amp; n[...,1]+=(np.roll(h,1,0)-h)*amp
    save(n,out+'/'+f,95)
g=rng.random((S,S,1)).astype(np.float32); y,x=np.mgrid[0:S,0:S]/S; c=.055+.075*g**3+.0; c=np.repeat(c,3,2)
scuff=np.zeros((S,S)); 
for cy in(.27,.74): scuff+=np.exp(-(((x-.5)/.33)**2+((y-cy)/.09)**2)*1.5)
c+=(scuff[...,None]*(.05+.06*rng.random((S,S,1)))*.7).astype(np.float32); save(c,out+'/grip.jpg'); nn('grip_n.jpg',.93,.35)
wood=load(tex,(S,S))[...,:3]; m=wood.mean((0,1)); 
yy=(y*S).astype(int); grain=np.cumsum(rng.normal(0,1,(S,)))[:S]; grain=(grain-np.convolve(grain,np.ones(61)/61,'same')); grain/=np.abs(grain).max(); w_=np.zeros((S,S,3),np.float32)+np.array([.74,.54,.33],np.float32); xx=((x+.006*np.sin(y*9)+.003*np.sin(y*31))*S).astype(int)%S; w_*=(1+.16*grain[xx])[...,None]
stripe=(np.abs(x-.5-.18*np.sin(y*3.14159*2))<.07)|(np.abs(x-.5-.18*np.sin(y*3.14159*2)-.12)<.02); w_=np.where(stripe[...,None],np.array([.80,.28,.12],np.float32)*(1+.1*grain[xx])[...,None],w_); save(w_,out+'/deckwood.jpg'); nn('deckwood_n.jpg',.35)
ply=np.zeros((S,S,3),np.float32)+np.array([.70,.50,.30]); k=(y*7).astype(int)%2; ply*=np.where(k==0,1,.62)[...,None]; save(ply,out+'/deckside.jpg'); nn('deckside_n.jpg',.55)
save(np.zeros((8,8,3),np.float32)+.62,out+'/metal.jpg'); n=np.zeros((8,8,3),np.float32)+.5; n[...,2]=.32; save(n,out+'/metal_n.jpg'); save(np.zeros((8,8,3),np.float32)+np.array([.86,.40,.08]),out+'/urethane.jpg'); n[...,2]=.42; save(n,out+'/urethane_n.jpg'); save(np.zeros((8,8,3),np.float32)+.88,out+'/core.jpg'); n[...,2]=.4; save(n,out+'/core_n.jpg'); print('DONE')
