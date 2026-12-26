# shared helpers: writes models (.lbm) and packs textures. Blender (z up) -> game (y up)
import bpy,math,struct,sys,os,numpy as np
from mathutils import Vector as V, Matrix as M
def args(): return sys.argv[sys.argv.index('--')+1:]
def reset(): bpy.ops.wm.read_factory_settings(use_empty=True)
def gltf(f):
    b=set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f); bpy.context.view_layer.update(); return [o for o in bpy.data.objects if o not in b]
def px(im,size=None):
    if size:
        im=im.copy(); im.scale(*size)
    w,h=im.size; p=np.empty(w*h*4,np.float32); im.pixels.foreach_get(p); return p.reshape(h,w,4)
def load(f,size=None,raw=False):
    im=bpy.data.images.load(f); 
    if raw: im.colorspace_settings.name='Non-Color'
    im.alpha_mode='CHANNEL_PACKED'; return px(im,size)
def save(p,f,q=92):
    if p.shape[2]==3: p=np.dstack([p,np.ones(p.shape[:2],np.float32)])
    im=bpy.data.images.new('o',p.shape[1],p.shape[0],alpha=True); im.alpha_mode='CHANNEL_PACKED'; im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(np.clip(p,0,1).astype(np.float32).ravel()); im.filepath_raw=f; im.file_format='JPEG' if f.endswith('jpg') else 'PNG'
    s=bpy.context.scene.render.image_settings; s.quality=q; im.save(quality=q); bpy.data.images.remove(im)
def geo(o,mat=None,loc=None,want=lambda i:True,weights=None):
    """triangles of one object, as arrays per material slot; loc = extra 4x4 in Blender space"""
    dg=bpy.context.evaluated_depsgraph_get(); e=o.evaluated_get(dg); me=e.to_mesh(); me.calc_loop_triangles(); T=(loc or M.Identity(4))@o.matrix_world; N=T.to_3x3().inverted().transposed(); flip=T.determinant()<0
    nv=len(me.vertices); co=np.empty(nv*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); T_=np.array(T); co=co@T_[:3,:3].T+T_[:3,3]
    nl=len(me.loops); lv=np.empty(nl,np.int32); me.loops.foreach_get('vertex_index',lv); ln=np.empty(nl*3,np.float32); me.corner_normals.foreach_get('vector',ln); ln=ln.reshape(-1,3)@np.array(N).T; ln/=np.maximum(np.linalg.norm(ln,axis=1,keepdims=True),1e-9)
    uv=np.zeros(nl*2,np.float32)
    if me.uv_layers.active: me.uv_layers.active.data.foreach_get('uv',uv)
    uv=uv.reshape(-1,2); nt=len(me.loop_triangles); t=np.empty(nt*3,np.int32); me.loop_triangles.foreach_get('loops',t); t=t.reshape(-1,3); mi=np.empty(nt,np.int32); me.loop_triangles.foreach_get('material_index',mi)
    if flip: t=t[:,::-1]
    W=weights(me,e) if weights else None; out={}
    for m in np.unique(mi):
        if not want(m): continue
        L=t[mi==m].ravel(); a=np.hstack([co[lv[L]],ln[L],uv[L]]).astype(np.float32)
        g=np.stack([a[:,0],a[:,2],-a[:,1],a[:,3],a[:,5],-a[:,4],a[:,6],1-a[:,7]],1)
        out[int(m)]=(g,None if W is None else (W[0][lv[L]],W[1][lv[L]]))
    e.to_mesh_clear(); return out
def lbm(path,subs,skin=False):
    """subs: list of (material name, verts n x 8, weights or None)"""
    f=open(path,'wb'); f.write(b'LBM1'+struct.pack('<II',len(subs),1 if skin else 0)); tot=0
    for name,g,w in subs:
        q=np.round(g*np.array([1e4]*3+[127]*3+[4096]*2)).astype(np.int64)
        if w is not None: q=np.hstack([q,w[0]])
        _,ix,inv=np.unique(q,axis=0,return_index=True,return_inverse=True); inv=inv.ravel()
        order=np.argsort(np.unique(inv,return_index=True)[1]); rk=np.empty_like(order); rk[order]=np.arange(len(order)); g2=g[ix][order]; inv=rk[inv]
        f.write(name.encode()[:31].ljust(32,b'\0')+struct.pack('<II',len(g2),len(inv))); f.write(g2.astype('<f4').tobytes())
        if skin: f.write(w[0][ix][order].astype(np.uint8).tobytes()); f.write(w[1][ix][order].astype(np.uint8).tobytes())
        f.write(inv.astype('<u4').tobytes()); tot+=len(inv)//3
    f.close(); print('PR wrote',os.path.basename(path),'tris',tot,[s[0] for s in subs])
def decimate(o,n):
    k=sum(len(p.vertices)-2 for p in o.data.polygons)
    if n<k: d=o.modifiers.new('d','DECIMATE'); d.ratio=n/k; d.use_collapse_triangulate=True
def pack(nor,rough,f,size=None):
    """normal x, normal y, roughness"""
    n=load(nor,size,True); r=load(rough,size,True); g=1 if rough.find('arm')>=0 or rough.find('rough')>=0 else 0; o=n.copy(); o[...,2]=r[...,g]; o[...,3]=1; save(o,f,95)
