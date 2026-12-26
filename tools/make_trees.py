# light fir trees and grass from Poly Haven pictures.  make_trees.py -- workDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
D,out=args(); reset(); LF=D+'/leaf/'
def fill(c): # spread colour into the see-through parts, so far-away copies get no dark edges
    a=c[...,3:4]; lv=[(c[...,:3]*a,a)]
    while min(lv[-1][0].shape[:2])>1:
        p,q=lv[-1]; h,w=p.shape[0]//2*2,p.shape[1]//2*2; f=lambda x:(x[0:h:2,0:w:2]+x[1:h:2,0:w:2]+x[0:h:2,1:w:2]+x[1:h:2,1:w:2])/4; lv.append((f(p),f(q)))
    r=lv[-1][0]/np.maximum(lv[-1][1],1e-6)
    for p,q in lv[-2::-1]:
        u=np.repeat(np.repeat(r,2,0),2,1); u=np.pad(u,((0,max(0,p.shape[0]-u.shape[0])),(0,max(0,p.shape[1]-u.shape[1])),(0,0)),mode='edge')[:p.shape[0],:p.shape[1]]; k=np.minimum(1,q); r=np.where(q>1e-4,p/np.maximum(q,1e-4),u)*k+u*(1-k)
    o=c.copy(); o[...,:3]=r; return o
col=load(LF+'fir_tree_01_twig_diff.png')[::-1].copy(); col[...,:3]=np.clip(col[...,:3]*np.array([1.75,1.6,1.7],np.float32),0,1); al=load(LF+'fir_tree_01_twig_alpha.png',None,True)[::-1,:,0]; nor=load(LF+'fir_tree_01_twig_nor_gl.png',None,True)[::-1]; N0=col.shape[0]
TW=[(.19,.42,.04,.32,.304,.312),(.64,.945,.04,.372,.81,.368),(.31,.645,.40,.785,.479,.775),(.625,.955,.45,.838,.789,.828)] # left right top bottom, foot x y
def twig(k): l,r,t,b,fx,fy=TW[k]; s=np.s_[int(t*N0):int(b*N0),int(l*N0):int(r*N0)]; return col[s],al[s],nor[s],((fx-l)*N0,(fy-t)*N0)
Tw=[twig(k) for k in range(4)]; rng=np.random.default_rng(7)
def blit(C,NM,k,x,y,ang,size,shade): # foot at x,y (pixels, y up), pointing ang from up, size = height in pixels
    c,a,n,(fx,fy)=Tw[k]; h=fy; s=h/size; H,W=C.shape[:2]; R=int(size*1.25); x0,x1=max(0,int(x-R)),min(W,int(x+R)); y0,y1=max(0,int(y-R)),min(H,int(y+R))
    if x1<=x0 or y1<=y0: return
    X,Y=np.meshgrid(np.arange(x0,x1)-x,np.arange(y0,y1)-y); ca,sa=math.cos(ang),math.sin(ang); u=(X*ca-Y*sa)*s+fx; v=fy-(X*sa+Y*ca)*s
    ok=(u>=0)&(v>=0)&(u<c.shape[1]-1)&(v<c.shape[0]-1); ui,vi=np.where(ok,u,0).astype(int),np.where(ok,v,0).astype(int); m=int(max(1,s)); A=np.zeros_like(u,dtype=np.float32)
    for d in range(3):
        for e in range(3): A+=a[np.clip(vi+int((d-1)*s*.34),0,c.shape[0]-1),np.clip(ui+int((e-1)*s*.34),0,c.shape[1]-1)]
    A=np.clip(A/9*1.25,0,1)*ok; A=A[...,None]; t=C[y0:y1,x0:x1]; cc=c[vi,ui,:3]*shade; t[...,:3]=t[...,:3]*(1-A)+cc*A; t[...,3:]=t[...,3:]+(1-t[...,3:])*A
    nx,ny=n[vi,ui,0]*2-1,n[vi,ui,1]*2-1; q=NM[y0:y1,x0:x1]; r=np.stack([nx*ca+ny*sa,-nx*sa+ny*ca],-1)*.5+.5; q[...,:2]=q[...,:2]*(1-A)+r*A
def branch(W,H,seed):
    C=np.zeros((H,W,4),np.float32); NM=np.zeros((H,W,3),np.float32)+.5; r=np.random.default_rng(seed); cx=W/2
    for layer,sh in((0,.55),(1,.80),(2,1.05)):
        n=15+layer*3
        for i in range(n):
            t=(i+r.uniform(0,.8))/n; y=H*(.02+.80*t); sd=1 if (i+layer)%2 else -1; w=(.50*math.sin(math.pi*min(1,.18+t*.86))**.8+.10); sz=W*w*r.uniform(.8,1.12)*(1-.12*layer); an=sd*math.radians(r.uniform(42,66)-22*t); blit(C,NM,int(r.integers(1,4)),cx+sd*2,y,an,sz,sh*r.uniform(.82,1.12))
    blit(C,NM,2,cx,H*.72,r.uniform(-.1,.1),H*.27,1.05); blit(C,NM,3,cx,H*.55,.06,H*.27,1.0)
    y=np.arange(H); w=np.maximum(1.2,W*.011*(1-y/H*.9)); X=np.abs(np.arange(W)[None]-cx-np.sin(y/60.)[:,None]*2); m=(X<w[:,None])&(y[:,None]<H*.8); k=m&(C[...,3]<.6); C[k]=(.20,.15,.11,1); return C,NM
bs=[branch(512,1024,s) for s in(1,2)]; C=np.hstack([b[0] for b in bs]); NM=np.hstack([b[1] for b in bs]); NM[...,2]=.62; print('PR branch cover',C[...,3].mean()); save(fill(C),out+'/firbranch.png'); save(NM,out+'/firbranch_n.jpg',94)
import glob
T=D+'/mdl/fir_tree_01/textures/fir_tree_01_bark'; save(load(T+'_diff_2k.jpg',(512,512))[...,:3],out+'/firbark.jpg'); pack(T+'_nor_gl_2k.jpg',T+'_arm_2k.jpg',out+'/firbark_n.jpg',(512,512))
def tree(H,R,seed,first,spread): # game space, y up
    r=np.random.default_rng(seed); tv=[]; bv=[]; seg=8; rings=10
    def ring(i): t=i/rings; rad=R*(1-t)**.85+.012+(.35*R*max(0,1-t*14)); cx=.10*math.sin(t*4+seed)*t; return t*H,rad,cx
    for i in range(rings):
        for j in range(seg):
            q=[]
            for (a,b) in((i,j),(i+1,j),(i+1,j+1),(i,j+1)): y,rad,cx=ring(a); an=2*math.pi*b/seg; n=np.array([math.cos(an),.05,math.sin(an)]); q.append([cx+n[0]*rad,y,n[2]*rad,*(n*(.34 if y>first else .8)),b/seg*2,y/1.2])
            for k in(0,2,1,0,3,2): tv.append(q[k])
    y=first; w=0
    while y<H*.985:
        t=(y-first)/(H-first); Lb=spread*(1-t)**.78+.22; n=int(round(6-2*t)); w+=1
        for b in range(n):
            an=2*math.pi*(b+r.uniform(-.25,.25))/n+w*2.4; L=Lb*r.uniform(.78,1.15); up=math.radians(-14+52*t+r.uniform(-7,7)); d=np.array([math.cos(an),0,math.sin(an)]); sd=np.array([-d[2],0,d[0]]); yy=y+r.uniform(-.12,.12); wd=L*.30+.10; v0=.5*int(r.integers(0,2)); S=3; P=[]; cx=ring(yy/H*rings)[2]
            for s in range(S+1):
                f=s/S; pos=np.array([cx,yy,0])+d*(L*f*math.cos(up))+np.array([0,1,0])*(L*f*math.sin(up)-L*.20*f*f*(1-t)+L*.05*f**3); dn=wd*(.62 if t<.8 else .4); row=[]
                for e in(-1,0,1):
                    p=pos+sd*wd*e-np.array([0,dn*abs(e),0]); nn=d*(.35+.5*f)+np.array([0,.75,0])+sd*e*.35; nn/=np.linalg.norm(nn); ao=(.34+.66*f**.8)*(.62+.38*t); row.append([*p,*(nn*ao),v0+.25+.235*e,1-(.015+.975*f)])
                P.append(row)
            for s in range(S):
                for e in range(2):
                    q=(P[s][e],P[s+1][e],P[s+1][e+1],P[s][e+1])
                    for k in(0,1,2,0,2,3): bv.append(q[k])
        y+=(.46-.18*t)*r.uniform(.85,1.15)
    return np.array(tv,np.float32),np.array(bv,np.float32)
trees=[tree(14.5,.19,1,1.7,2.9),tree(11,.15,5,.9,2.7),tree(17,.22,9,3.2,2.7)]
def save_lbm(p,a):
    f=open(p,'wb'); f.write(b'LBM1'+struct.pack('<II',2,0))
    for n,g in zip(('firbark','firbranch'),a):
        k=np.round(g*np.array([1e4]*3+[127]*3+[4096]*2)).astype(np.int64); _,ix,inv=np.unique(k,axis=0,return_index=True,return_inverse=True); f.write(n.encode().ljust(32,b'\0')+struct.pack('<II',len(ix),len(g))+g[ix].astype('<f4').tobytes()+inv.ravel().astype('<u4').tobytes())
    f.close(); print('PR tree',os.path.basename(p),'tris',[len(x)//3 for x in a])
for i,a in enumerate(trees): save_lbm(f'{out}/fir{i}.lbm',a)
# ---- far pictures of the trees and grass, made with Cycles
def mat(cf,alpha=None,ao=False):
    m=bpy.data.materials.new('m'); m.use_nodes=True; nt=m.node_tree; nt.nodes.clear(); N=nt.nodes.new; K=nt.links.new; o=N('ShaderNodeOutputMaterial'); e=N('ShaderNodeEmission'); t=N('ShaderNodeTexImage'); t.image=bpy.data.images.load(cf); t.image.alpha_mode='CHANNEL_PACKED'; c=t.outputs['Color']
    if ao: at=N('ShaderNodeAttribute'); at.attribute_name='ao'; mx=N('ShaderNodeMix'); mx.data_type='RGBA'; mx.blend_type='MULTIPLY'; mx.inputs[0].default_value=1; K(c,mx.inputs[6]); K(at.outputs['Color'],mx.inputs[7]); c=mx.outputs[2]
    K(c,e.inputs[0])
    if alpha is None and not cf.endswith('png'): K(e.outputs[0],o.inputs[0]); return m
    a=t.outputs['Alpha']
    if alpha: t2=N('ShaderNodeTexImage'); t2.image=bpy.data.images.load(alpha); t2.image.colorspace_settings.name='Non-Color'; a=t2.outputs['Color']
    g=N('ShaderNodeMath'); g.operation='GREATER_THAN'; g.inputs[1].default_value=.42; K(a,g.inputs[0]); tr=N('ShaderNodeBsdfTransparent'); mx=N('ShaderNodeMixShader'); K(g.outputs[0],mx.inputs[0]); K(tr.outputs[0],mx.inputs[1]); K(e.outputs[0],mx.inputs[2]); K(mx.outputs[0],o.inputs[0]); return m
def mesh(g,m):
    n=len(g); me=bpy.data.meshes.new('t'); me.from_pydata([(p[0],-p[2],p[1]) for p in g],[],[(i,i+1,i+2) for i in range(0,n,3)]); u=me.uv_layers.new(); u.data.foreach_set('uv',np.stack([g[:,6],1-g[:,7]],1).astype(np.float32).ravel()); a=me.attributes.new('ao','FLOAT_COLOR','POINT'); k=np.linalg.norm(g[:,3:6],axis=1); a.data.foreach_set('color',np.stack([k,k,k,k*0+1],1).astype(np.float32).ravel()); me.materials.append(m); o=bpy.data.objects.new('t',me); bpy.context.scene.collection.objects.link(o); return o
def shoot(w,h,cx,cz,size,az,f,samples=16):
    sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.samples=samples; sc.cycles.use_denoising=False; sc.cycles.transparent_max_bounces=64; sc.render.film_transparent=True; sc.view_settings.view_transform='Standard'; sc.render.resolution_x=w; sc.render.resolution_y=h; sc.render.image_settings.file_format='PNG'; sc.render.image_settings.color_mode='RGBA'; sc.render.filter_size=.8
    cd=bpy.data.cameras.new('c'); cd.type='ORTHO'; cd.ortho_scale=size; cd.clip_end=500; co=bpy.data.objects.new('c',cd); sc.collection.objects.link(co); sc.camera=co; a=math.radians(az); d=V((math.sin(a),-math.cos(a),0)); co.location=d*100+V((cx,0,cz)); co.rotation_euler=(-d).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=f; bpy.ops.render.render(write_still=True); return load(f)
mb,ml=mat(out+'/firbark.jpg',ao=True),mat(out+'/firbranch.png',ao=True); rows=[]
for i,(tv,bv) in enumerate(trees):
    a,b=mesh(tv,mb),mesh(bv,ml); H=(14.5,11,17)[i]; rows.append(np.hstack([shoot(256,512,0,H/2,H*1.08,az,D+'/_t.png') for az in(0,90,180,270)])); bpy.data.objects.remove(a); bpy.data.objects.remove(b)
rows.append(np.zeros_like(rows[0])); im=np.vstack(rows); im[...,3]=np.clip(im[...,3]*1.15,0,1); im=fill(im); save(im,out+'/firfar.png'); print('PR far trees cover',im[...,3].mean()) # row 0 (bottom) = tree 0
b0=set(bpy.data.objects); g=[o for o in gltf(D+'/mdl/grass_medium_01/grass_medium_01.gltf') if o.type=='MESH']; gm=mat(glob.glob(D+'/mdl/grass_medium_01/textures/*diff*')[0],LF+'grass_medium_01_Alpha.png')
for o in g: o.data.materials.clear(); o.data.materials.append(gm); o.hide_render=True; o['c']=0
r=np.random.default_rng(3); R=[]
for v in range(4):
    tmp=[]
    for k in range(46 if v<3 else 26):
        s=g[int(r.integers(0,11))]; o=bpy.data.objects.new('i',s.data); c=sum((V(q) for q in s.bound_box),V())/8; bpy.context.scene.collection.objects.link(o); x=r.normal(0,.13); sc_=r.uniform(.8,1.5)*(1.15-min(1,abs(x)/.4)*.5); o.matrix_world=M.Translation((x,r.uniform(-.12,.12),-.012))@M.Rotation(r.uniform(0,6.28),4,'Z')@M.Diagonal((sc_,sc_,sc_*r.uniform(1,1.5),1))@M.Translation((-c.x,-c.y,0)); tmp.append(o)
    bpy.context.view_layer.update(); R.append(shoot(512,256,0,.17,.72,0,D+'/_g.png',12))
    for o in tmp: bpy.data.objects.remove(o)
im=np.vstack([np.hstack(R[:2]),np.hstack(R[2:])]); im[...,3]=np.clip(im[...,3]*1.3,0,1); save(fill(im),out+'/grass.png'); print('PR grass cover',im[...,3].mean(),'DONE')
