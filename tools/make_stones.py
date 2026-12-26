# angular stones that match the cliff: make_stones.py -- texDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
import bmesh
from mathutils import noise
T,out=args(); rng=np.random.default_rng(5)
for k in range(4):
    reset(); bm=bmesh.new(); ax=np.array([(1,.8,.62),(.95,.6,.75),(1,.9,.45),(.8,.75,.8)][k])
    for i in range(16+k*3): d=rng.normal(size=3); d/=np.linalg.norm(d); bm.verts.new(V(d*ax*rng.uniform(.62,.78)))
    r=bmesh.ops.convex_hull(bm,input=bm.verts); bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bmesh.ops.bevel(bm,geom=list(bm.edges),offset=.035,segments=2,affect='EDGES',profile=.6); bmesh.ops.triangulate(bm,faces=bm.faces)
    for _ in range(3): bmesh.ops.subdivide_edges(bm,edges=[e for e in bm.edges if e.calc_length()>.13],cuts=1); bmesh.ops.triangulate(bm,faces=bm.faces)
    bm.normal_update(); o3=V((k*9.1,3,7))
    for v in bm.verts:
        p=v.co*1.9+o3; c=noise.voronoi(p*1.1)[0]; v.co+=v.normal*(.075*noise.fractal(p,1,2,4)-.05*max(0,.16-(c[1]-c[0]))/.16)
    me=bpy.data.meshes.new('s'); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new('s',me); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.objects.active=o; o.select_set(True)
    for l,q in enumerate((900,160)):
        for m in list(o.modifiers): o.modifiers.remove(m)
        d=o.modifiers.new('d','DECIMATE'); d.ratio=min(1,q/len(me.polygons)); bpy.ops.object.shade_smooth(); bpy.context.view_layer.update(); g=np.vstack([x[0] for x in geo(o).values()]); lo=g[:,:3].min(0); g[:,1]-=lo[1]
        t=g.reshape(-1,3,8); fn=np.cross(t[:,1,:3]-t[:,0,:3],t[:,2,:3]-t[:,0,:3]); a=np.abs(fn).argmax(1); S=1/2.6
        for x,(i,j) in enumerate(((2,1),(0,2),(0,1))): m_=a==x; t[m_,:,6]=t[m_][:,:,i]*S+.3*x+.2*k; t[m_,:,7]=-t[m_][:,:,j]*S+.17*x
        lbm(f'{out}/stone{k}_{l}.lbm',[('cliffstone',t.reshape(-1,8),None)])
c=load(f'{T}/marble_cliff_03_col.jpg',(2048,2048))[...,:3]; a=load(f'{T}/marble_cliff_03_ao.jpg',(2048,2048),True)[...,:1]; g=c.mean(2,keepdims=True); save((c*.72+g*np.array([.29,.275,.255]))[::2,::2]*(.5+.5*a[::2,::2])*.86,out+'/cliffstone.jpg'); pack(f'{T}/marble_cliff_03_nor.jpg',f'{T}/marble_cliff_03_rough.jpg',out+'/cliffstone_n.jpg',(1024,1024))
