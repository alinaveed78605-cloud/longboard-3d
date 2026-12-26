# MakeHuman people for the open jeep: make_people.py -- person.blend index r,g,b suit skin mhdata cotton.jpg outDir
import sys,os,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
bl,ix,rgb,suitn,skin,D,jer,out=args(); rgb=None if rgb=='-' else np.array([float(x) for x in rgb.split(',')],np.float32); bpy.ops.wm.open_mainfile(filepath=bl)
rig=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]; rig.data.pose_position='REST'; bpy.context.view_layer.update(); bones=[b for b in rig.data.bones if b.name!='Root']; idx={b.name:i for i,b in enumerate(bones)}
g3=lambda v:(v[0],v[2],-v[1])
with open(f'{out}/p{ix}.rig','wb') as f:
    f.write(struct.pack('<I',len(bones)))
    for b in bones: f.write(b.name.encode().ljust(24,b'\0')+struct.pack('<i',idx.get(b.parent.name,-1) if b.parent else -1)+struct.pack('<6f',*g3(b.head_local),*g3(b.tail_local)))
def weights(me,o):
    n=len(me.vertices); I=np.zeros((n,4),np.uint8); W=np.zeros((n,4),np.float32); vg={g.index:g.name for g in o.vertex_groups}
    for v in me.vertices:
        g=sorted([(x.weight,idx[vg[x.group]]) for x in v.groups if vg.get(x.group) in idx and x.weight>0],reverse=True)[:4] or [(1,idx['head'])]; s=sum(x[0] for x in g)
        for k,(w,i) in enumerate(g): I[v.index,k]=i; W[v.index,k]=w/s
    Q=np.round(W*255).astype(int); Q[:,0]+=255-Q.sum(1); return I,Q.astype(np.uint8)
parts=[o for o in bpy.data.objects if o.type=='MESH']; subs=[]
for o in parts:
    for m in list(o.modifiers):
        if m.type=='ARMATURE': o.modifiers.remove(m)
for o in parts:
    if o.name=='Human' or 'shoe' in o.name or 'teeth' in o.name: d=o.modifiers.new('d','DECIMATE'); d.ratio=.45
    r=geo(o,weights=weights); g=np.vstack([x[0] for x in r.values()]); w=(np.vstack([x[1][0] for x in r.values()]),np.vstack([x[1][1] for x in r.values()])); q=o.name.lower()
    n=f'p{ix}_skin' if o.name=='Human' else 'eye' if 'low-poly' in q else 'teeth' if 'teeth' in q else 'pshoe' if 'shoe' in q else f'p{ix}_suit' if 'suit' in q else f'p{ix}_hair'; subs.append((n,g,w))
lbm(f'{out}/p{ix}.lbm',subs,True)
def flat(f,r): n=np.zeros((8,8,3),np.float32)+.5; n[...,2]=r; save(n,f)
save(load(glob.glob(f'{D}/skins/{skin}/*.png')[0],(1024,1024))[...,:3],f'{out}/p{ix}_skin.jpg'); flat(f'{out}/p{ix}_skin_n.jpg',.52)
hr=[o for o in parts if o.name.startswith('Human.') and not any(k in o.name for k in('suit','shoe','teeth','low-poly'))][0].name.split('.')[1]; hf=glob.glob(f'{D}/hair/{hr}/*diffuse.png')[0]; h=load(hf,(1024,1024)); print('PR hair',hr,'alpha',h[...,3].mean()); save(h,f'{out}/p{ix}_hair.png'); flat(f'{out}/p{ix}_hair_n.jpg',.55)
S=1024; sd=f'{D}/clothes/{suitn}/{suitn}_'; col=load(sd+'diffuse.png',(S,S)); nor=load(sd+'normal.png',(S,S),True); ao=load(sd+'ao.png',(S,S),True)[...,:1]; c2=col[...,:3]*(.6+.4*ao)
if rgb is not None:
    suit=[o for o in parts if 'suit' in o.name][0]; me=suit.data; adj={}; seen={}; top=[]
    for e in me.edges: a,b=e.vertices; adj.setdefault(a,[]).append(b); adj.setdefault(b,[]).append(a)
    for v in range(len(me.vertices)):
        if v in seen: continue
        st=[v]; seen[v]=len(top); z=-9
        while st:
            x=st.pop(); z=max(z,me.vertices[x].co.z)
            for y in adj.get(x,[]):
                if y not in seen: seen[y]=len(top); st.append(y)
        top.append(z)
    mask=np.zeros((S,S),bool); uvd=me.uv_layers.active.data
    for p in me.polygons:
        if top[seen[p.vertices[0]]]<1.2: continue
        q=np.array([uvd[l].uv[:] for l in p.loop_indices])*S
        for k in range(1,len(q)-1):
            A,B,C=q[0],q[k],q[k+1]; x0,y0=np.maximum(np.floor(np.minimum(np.minimum(A,B),C)).astype(int)-2,0); x1,y1=np.minimum(np.ceil(np.maximum(np.maximum(A,B),C)).astype(int)+2,S-1); X,Y=np.meshgrid(np.arange(x0,x1+1)+.5,np.arange(y0,y1+1)+.5); d=(B[0]-A[0])*(C[1]-A[1])-(B[1]-A[1])*(C[0]-A[0])
            if abs(d)<1e-6: continue
            u=((X-A[0])*(C[1]-A[1])-(Y-A[1])*(C[0]-A[0]))/d; v=((B[0]-A[0])*(Y-A[1])-(B[1]-A[1])*(X-A[0]))/d; e=.1; mask[y0:y1+1,x0:x1+1]|=(u>-e)&(v>-e)&(u+v<1+e)
    J=np.tile(load(jer,(256,256)),(4,4,1))[...,:3]; J=J/J.mean((0,1)); c2=np.where(mask[...,None],rgb*J*(.55+.45*ao),c2); print('PR shirt',mask.mean(),top)
save(c2,f'{out}/p{ix}_suit.jpg',92); nor[...,2]=.85; save(nor[...,:3],f'{out}/p{ix}_suit_n.jpg',94)
if ix=='0':
    save(load(D+'/teeth/teeth_base/teeth.png',(256,256))[...,:3],out+'/teeth.jpg'); flat(out+'/teeth_n.jpg',.3); s=D+'/clothes/shoes04/shoes04_'; save(load(s+'diffuse.png',(512,512))[...,:3],out+'/pshoe.jpg'); n=load(s+'normal.png',(512,512),True); n[...,2]=.5; save(n[...,:3],out+'/pshoe_n.jpg')
