# MakeHuman person -> game rider with bones.  make_rider.py -- rider.blend mhdata helmet.glb jersey.jpg outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
bl,D,helm,jer,out=args(); bpy.ops.wm.open_mainfile(filepath=bl); sc=bpy.context.scene
rig=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]; rig.data.pose_position='REST'; bpy.context.view_layer.update()
bones=[b for b in rig.data.bones if b.name!='Root']; keep=[b.name for b in bones]; idx={n:i for i,n in enumerate(keep)}
def g3(v): return (v[0],v[2],-v[1])
with open(out+'/rider.rig','wb') as f:
    f.write(struct.pack('<I',len(bones)))
    for b in bones: f.write(b.name.encode().ljust(24,b'\0')+struct.pack('<i',idx.get(b.parent.name,-1) if b.parent else -1)+struct.pack('<6f',*g3(b.head_local),*g3(b.tail_local)))
print('PR bones',len(bones))
def weights(me,o):
    n=len(me.vertices); I=np.zeros((n,4),np.uint8); W=np.zeros((n,4),np.float32); vg={g.index:g.name for g in o.vertex_groups}
    for v in me.vertices:
        g=sorted([(x.weight,idx[vg[x.group]]) for x in v.groups if vg.get(x.group) in idx and x.weight>0],reverse=True)[:4]
        if not g: g=[(1,idx['head'])]
        s=sum(x[0] for x in g)
        for k,(w,i) in enumerate(g): I[v.index,k]=i; W[v.index,k]=w/s
    Q=np.round(W*255).astype(int); Q[:,0]+=255-Q.sum(1); return I,Q.astype(np.uint8)
parts=[o for o in bpy.data.objects if o.type=='MESH']; subs=[]
for o in parts:
    for m in list(o.modifiers):
        if m.type=='ARMATURE': o.modifiers.remove(m)
body=[o for o in parts if o.name=='Human'][0]; suit=[o for o in parts if 'casualsuit' in o.name][0]
def all_(o): r=geo(o,weights=weights); return np.vstack([x[0] for x in r.values()]),(np.vstack([x[1][0] for x in r.values()]),np.vstack([x[1][1] for x in r.values()]))
for o in parts:
    g,w=all_(o); n='skin' if o is body else 'eye' if 'poly' in o.name else 'suit' if o is suit else 'glove' if 'glove' in o.name else 'shoe'
    if n=='skin': H=g[g[:,1]>1.62]; print('PR head box',H[:,:3].min(0),H[:,:3].max(0))
    subs.append((n,g,w))
# helmet, fitted on the head
hs=[o for o in gltf(helm) if o.type=='MESH']; hg=np.vstack([x[0] for o in hs for x in geo(o).values()]); shell=hg[hg[:,1]>14] ; lo,hi=H[:,:3].min(0),H[:,:3].max(0)
sw=shell[:,0].max()-shell[:,0].min(); k=(hi[0]-lo[0]+.058)/sw; hg[:,:3]*=k; sh=hg[hg[:,1]>14*k]
hg[:,0]-=(sh[:,0].min()+sh[:,0].max())/2; hg[:,1]+=hi[1]+.022-hg[:,1].max(); hg[:,2]+=(lo[2]+hi[2])/2-.004-(sh[:,2].min()+sh[:,2].max())/2
print('PR helmet scale',k,'box',hg[:,:3].min(0),hg[:,:3].max(0)); wi=np.zeros((len(hg),4),np.uint8); wi[:,0]=idx['head']; ww=np.zeros((len(hg),4),np.uint8); ww[:,0]=255; subs.append(('helmet',hg,(wi,ww)))
him=[i for i in bpy.data.images if i.name.startswith('Image_')]; print('PR helmet images',[(i.name,i.size[:],px(i,(8,8))[...,:3].mean((0,1)).round(2)) for i in him])
hm=hs[0].data.materials[0]; bs=[n for n in hm.node_tree.nodes if n.type=='BSDF_PRINCIPLED'][0]
def src(s):
    l=bs.inputs[s].links
    if not l: return None
    n=l[0].from_node
    while n.type!='TEX_IMAGE':
        q=[x for i in n.inputs for x in i.links]
        if not q: return None
        n=q[0].from_node
    return n.image
hc,hn,hr=src('Base Color'),src('Normal'),src('Roughness'); print('PR helm',hc,hn,hr); c=px(hc); save(c[...,:3],out+'/helmet.jpg')
n=np.zeros_like(c); n[...,:2]=.5
if hn: n[...,:2]=px(hn,c.shape[1::-1])[...,:2]
n[...,2]=px(hr,c.shape[1::-1])[...,1] if hr else .3; save(n[...,:3],out+'/helmet_n.jpg',95)
lbm(out+'/rider.lbm',subs,True)
# clothes picture: cotton on the shirt, the jeans stay
sd=D+'/clothes/male_casualsuit04/male_casualsuit04_'; S=2048; col=load(sd+'diffuse.png',(S,S)); nor=load(sd+'normal.png',(S,S),True); ao=load(sd+'ao.png',(S,S),True)[...,0]
me=suit.data; adj={}
for e in me.edges: a,b=e.vertices; adj.setdefault(a,[]).append(b); adj.setdefault(b,[]).append(a)
seen={}; comp=[]
for v in range(len(me.vertices)):
    if v in seen: continue
    st=[v]; seen[v]=len(comp); c_=[]
    while st:
        x=st.pop(); c_.append(x)
        for y in adj.get(x,[]):
            if y not in seen: seen[y]=len(comp); st.append(y)
    comp.append(c_)
top=[max(me.vertices[i].co.z for i in c_) for c_ in comp]; print('PR suit parts',[(len(c_),round(t,2)) for c_,t in zip(comp,top)])
mask=np.zeros((S,S),bool); uvd=me.uv_layers.active.data
for p in me.polygons:
    if top[seen[p.vertices[0]]]<1.25: continue
    q=np.array([uvd[l].uv[:] for l in p.loop_indices])*S
    for k in range(1,len(q)-1):
        A,B,C=q[0],q[k],q[k+1]; x0,y0=np.floor(np.minimum(np.minimum(A,B),C)).astype(int)-2; x1,y1=np.ceil(np.maximum(np.maximum(A,B),C)).astype(int)+2; x0,y0=max(x0,0),max(y0,0); x1,y1=min(x1,S-1),min(y1,S-1)
        X,Y=np.meshgrid(np.arange(x0,x1+1)+.5,np.arange(y0,y1+1)+.5); d=(B[0]-A[0])*(C[1]-A[1])-(B[1]-A[1])*(C[0]-A[0])
        if abs(d)<1e-6: continue
        u=((X-A[0])*(C[1]-A[1])-(Y-A[1])*(C[0]-A[0]))/d; v=((B[0]-A[0])*(Y-A[1])-(B[1]-A[1])*(X-A[0]))/d; e=.06; mask[y0:y1+1,x0:x1+1]|=(u>-e)&(v>-e)&(u+v<1+e)
print('PR shirt part of picture',mask.mean()); J=load(jer,(512,512)); J=np.tile(J,(4,4,1))[...,:3]; J=J/J.mean((0,1)); lum=col[...,:3]@np.array([.3,.59,.11],np.float32)
shirt=np.array([.62,.17,.10],np.float32)*J*(.55+.45*ao[...,None]); c2=np.where(mask[...,None],shirt,col[...,:3]*(.6+.4*ao[...,None])); save(c2,out+'/suit.jpg',93)
n=nor.copy(); n[...,2]=np.where(mask,.88,.80); save(n[...,:3],out+'/suit_n.jpg',95)
def flat(p,f,r): 
    n=np.zeros((8,8,3),np.float32)+.5; n[...,2]=r; save(n,f)
import glob
save(load(glob.glob(D+'/skins/young_caucasian_male/*.png')[0],(1024,1024))[...,:3],out+'/skin.jpg'); flat(0,out+'/skin_n.jpg',.52)
save(load(D+'/eyes/materials/brown_eye.png',(256,256))[...,:3],out+'/eye.jpg'); flat(0,out+'/eye_n.jpg',.15)
t=D+'/clothes/punkduck_tennis_shoes/tennisshoes'; save(load(t+'.png',(1024,1024))[...,:3],out+'/shoe.jpg'); n=load(t+'_normals.png',(1024,1024),True); n[...,2]=.6; save(n[...,:3],out+'/shoe_n.jpg',95)
save(np.zeros((8,8,3),np.float32)+np.array([.10,.10,.11]),out+'/glove.jpg'); flat(0,out+'/glove_n.jpg',.7)
