# detailed cars: make_cars.py -- outDir tag=file.glb=length ... ; every car is cut into paint (cp), clear glass (cg), lamps (cl), inside (ci), wheels (cw) and the rest (cx)
import sys,os,re,hashlib; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
out,*jobs=args(); TEX={}; PAL=[]; info=[]
def node(mt,s):
    b=[x for x in mt.node_tree.nodes if x.type=='BSDF_PRINCIPLED'][0]; i=b.inputs[s]; st=[k.from_node for k in i.links]; f=1.
    while st:
        q=st.pop()
        if q.type=='TEX_IMAGE': return q.image,f
        if q.type=='MATH' and q.operation=='MULTIPLY': f*=np.prod([z.default_value for z in q.inputs[:2] if not z.links])
        st+=[k.from_node for z in q.inputs for k in z.links]
    v=i.default_value; return None,(tuple(v[:3]) if hasattr(v,'__len__') else float(v))
def tint(mt): # a plain colour that is multiplied with the picture
    b=[x for x in mt.node_tree.nodes if x.type=='BSDF_PRINCIPLED'][0]; i=b.inputs['Base Color']
    if not i.links: return np.ones(3)
    q=i.links[0].from_node; r=np.ones(3)
    for z in q.inputs:
        if z.type=='RGBA' and not z.links and q.type in('MIX','MIX_RGB') and z.name in('A','B','Color1','Color2'): r=r*np.array(z.default_value[:3])
    return np.maximum(r,.02)**(1/2.2)
def fit(im,n):
    w,h=im.size; return px(im,(min(n,w),min(n,h)) if max(w,h)>n else None)
def grey(a,n=256):
    k=max(1,a.shape[0]//n); return a[::k,::k]
def picname(mt,n,keep): # one name for each different picture set; keep: alpha is kept in the colour picture
    bi,bv=node(mt,'Base Color'); mi,mv=node(mt,'Metallic'); ri,rv=node(mt,'Roughness'); ni,_=node(mt,'Normal'); h=hashlib.md5()
    for i in(bi,mi,ri,ni): h.update(fit(i,64).tobytes() if i else b'-')
    tn=tint(mt); h.update(repr((bv,mv,rv,n,keep,tn.round(3).tolist())).encode()); k=h.hexdigest()
    if k not in TEX:
        t=TEX[k]=f'k{len(TEX)}'; b=fit(bi,n) if bi else np.dstack([np.full((8,8,1),c,np.float32) for c in((*[max(0,c)**(1/2.2) for c in bv],1))])
        if bi: b=b.copy(); b[...,:3]*=tn
        if bi and mt.name=='Base': l=np.clip((b[...,:3].max(2,keepdims=True)-.38)/.22,0,1); save(b[...,:3]*(1-l*(1-np.array([.80,.27,.20]))),f'{out}/jeep2.jpg',90) # the second jeep is red
        if bi and mt.name=='Base': l=np.clip((b[...,:3].max(2,keepdims=True)-.38)/.22,0,1); b[...,:3]*=1-l*(1-np.array([.50,.62,.44])) # the jeep: light sand becomes green
        if keep: save(b,f'{out}/{t}.png')
        else: save(b[...,:3],f'{out}/{t}.jpg',90)
        N=fit(ni,n) if ni else None; R=fit(ri,n)[...,1] if ri else None; s=(N.shape[:2] if N is not None else R.shape if R is not None else (8,8)); o=np.zeros((*s,3),np.float32)
        o[...,:2]=N[...,:2] if N is not None else 128/255; o[...,2]=(R if R.shape==s else np.asarray(px(ri,(s[1],s[0])))[...,1]) *rv if R is not None else rv; save(o,f'{out}/{t}_n.jpg',90)
        m=grey(fit(mi,n)[...,2])*mv if mi else np.full((8,8),mv,np.float32); save(np.dstack([m]*3),f'{out}/{t}_m.jpg',90); print('PR picture',t,mt.name,b.shape,'metal',round(float(m.mean()),2),'rough',round(float(o[...,2].mean()),2))
    return TEX[k]
def cell(mt): # plain colours share one picture
    c=node(mt,'Base Color')[1] or (.5,.5,.5); m=node(mt,'Metallic')[1]; r=node(mt,'Roughness')[1]; m=.0 if m is None else m; r=.5 if r is None else r; k=(*[round(max(x,.004),3) for x in c],round(m,2),round(r,2))
    if k not in PAL: PAL.append(k)
    i=PAL.index(k); return ((i%8+.5)/8,(i//8+.5)/8)
def tris(o):
    for m,(g,_) in geo(o).items(): yield o.data.materials[m],g
for job in jobs:
    tag,f,L=job.split('='); flip=L.endswith('!'); L=float(L.rstrip('!')); reset(); P=[(o.name,mt,g) for o in gltf(f) if o.type=='MESH' for mt,g in tris(o) if not re.search(r'^engine|hood_inner|hood_engine|trunk_?door_inner_UCB|exhaustpipe|antenna|anthena',o.name,re.I)]
    A=np.vstack([g[:,:3] for _,_,g in P]); lo,hi=A.min(0),A.max(0); ax=0 if hi[0]-lo[0]>hi[2]-lo[2] else 2
    F=[g[:,ax].mean() for n,_,g in P if re.search(r'headlight|bumper_front|front_glass|bumper_f',n,re.I)]; mid=(lo+hi)/2; s=L/(hi[ax]-lo[ax]); sg=-1 if (F and np.mean(F)>mid[ax]) else 1
    if tag=='jeep': sg=-1
    if flip: sg=-sg
    def fix(g):
        g=g.copy(); p=g[:,:3]-[mid[0],lo[1],mid[2]]; n=g[:,3:6]
        for q in(p,n):
            if ax==0: x,z=q[:,0].copy(),q[:,2].copy(); q[:,2]=x*sg; q[:,0]=-z*sg
            else: q[:,0]*=sg; q[:,2]*=sg
        g[:,:3]=p*s; g[:,3:6]=n; return g
    P=[(n,mt,fix(g)) for n,mt,g in P]; S={}; W=[]; steer=None; seat=None
    def add(k,g): S.setdefault(k,[]).append(g)
    for n,mt,g in P:
        m=mt.name; bi,_=node(mt,'Base Color'); blend=getattr(mt,'surface_render_method','')=='BLENDED'; w=re.search(r'wheel',n,re.I) and not re.search(r'steer|spare',n,re.I)
        if re.search(r'steering_?wheel',n,re.I): steer=(g[:,:3].min(0)+g[:,:3].max(0))/2
        if tag=='jeep' and n.startswith(('6_low.003','6_low.004')): w=True
        if tag=='jeep' and n.startswith('6_low.001'): # rear wheels and the spare wheel are one piece here
            t=g.reshape(-1,3,8); c=t[:,:,:3].mean(1); r=np.hypot(c[:,1]-.51*1.0,c[:,2]-(c[:,2][np.abs(c[:,0])>.6].min()+.505)); ok=(np.abs(c[:,0])>.42)&(c[:,1]<1.03)&(r<.53); add('cx_'+picname(mt,1024,False),t[~ok].reshape(-1,8)); g=t[ok].reshape(-1,8); w=True
        if blend and bi is None or (blend and 'GLASS' in m.upper() and not re.search('light',m,re.I)): add('ch' if re.search('light',n,re.I) else 'cg',g); continue
        if w:
            W.append(g)
            if bi is None and node(mt,'Normal')[0] is None: g=g.copy(); g[:,6:8]=cell(mt); add('cw_flat',g)
            else: add('cw_'+picname(mt,1024 if tag=='jeep' else 512,False),g)
            continue
        if blend: add('cl_'+picname(mt,512,True),g); continue
        if bi is None and re.search(r'body|doorshut',m,re.I): add('cp',g); continue
        inside=bool(re.search('interior|void|material_31',m,re.I)); lamp=re.search(r'headlights|^light',m,re.I) and bi is not None
        if lamp: add('cl_'+picname(mt,512,True),g); continue
        if bi is None and node(mt,'Normal')[0] is None: g=g.copy(); g[:,6:8]=cell(mt); add('ci_flat' if inside else 'cx_flat',g); continue
        add(('ci_' if inside else 'cx_')+picname(mt,512 if inside or re.search('badge|plate|brake',m,re.I) else 1024,False),g)
    w=np.vstack(W)[:,:3]; back=w[w[:,2]>0]; fr=w[w[:,2]<0]; c=lambda q:(q.min(0)+q.max(0))/2; b0,f0=c(back),c(fr); al=np.vstack([g for k,v in S.items() if k[:2] in('cp','cx','cg') for g in v])[:,:3]; y0=min(back[:,1].min(),fr[:,1].min())
    for v in S.values():
        for g in v: g[:,1]-=y0
    al=al-[0,y0,0]; side=np.percentile(np.abs(al[(al[:,1]>.4)&(al[:,1]<.8),0]),96); H=[]
    T=al.reshape(-1,3,3); T=T[(np.abs(T[:,:,0])<side*.8).any(1)]; t0,t1,ty,th=T[:,:,2].min(1),T[:,:,2].max(1),T[:,:,1].min(1),T[:,:,1].max(1)
    for b in range(16): z0=-L/2+L*b/16; z1=z0+L/16; q=ty[(t0<=z0+.05)&(t1>=z1-.05)]; r=th[(t0<=z1)&(t1>=z0)&(t1-t0<.5)]; H.append(max(q.max() if len(q) else .6,np.percentile(r,97) if len(r) else .6))
    lbm(f'{out}/{tag}.lbm',[(k,np.vstack(v),None) for k,v in sorted(S.items())]); st=steer-[0,y0,0] if steer is not None else np.zeros(3)
    info.append(f'{tag} {side:.3f} {L/2:.3f} {b0[1]-y0:.4f} {b0[2]:.4f} {f0[2]:.4f} {f0[1]-y0:.4f} '+' '.join(f'{h:.2f}' for h in H)+f' {st[0]:.3f} {st[1]:.3f} {st[2]:.3f}'); print('PR',info[-1],'width',round((hi[2 if ax==0 else 0]-lo[2 if ax==0 else 0])*s,2),'front from names',bool(F))
c=np.zeros((256,256,3),np.float32); n=c.copy(); m=c.copy()
for i,k in enumerate(PAL):
    y,x=slice(224-i//8*32,256-i//8*32),slice(i%8*32,i%8*32+32); c[y,x]=[max(0,v)**(1/2.2) for v in k[:3]]; n[y,x]=(128/255,128/255,k[4]); m[y,x]=k[3]
save(c,out+'/flat.jpg',95); save(n,out+'/flat_n.jpg',95); save(m,out+'/flat_m.jpg',95); open(out+'/cars.txt','w').write('\n'.join(info)+'\n'); print('PR done',len(TEX),'pictures',len(PAL),'plain colours')
