# Poly Haven rocks and road things, made light: make_rocks.py -- mdlDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
import glob
D,out=args()
for n,t,sz in(('concrete_road_barrier',(900,120),1024),):
    for k,q in enumerate(t):
        reset(); os_=[o for o in gltf(f'{D}/{n}/{n}.gltf') if o.type=='MESH']; o=os_[0]
        if n=='boulder_01': w=o.modifiers.new('w','WELD'); w.merge_threshold=.004
        decimate(o,q); bpy.context.view_layer.update(); r=geo(o); g=np.vstack([x[0] for x in r.values()]); lo,hi=g[:,:3].min(0),g[:,:3].max(0); g[:,0]-=(lo[0]+hi[0])/2; g[:,2]-=(lo[2]+hi[2])/2
        if n!='mountainside' and n[:4]!='rock': g[:,1]-=lo[1]
        print('PR',n,'size',(hi-lo).round(2),'mean normal',g[:,3:6].mean(0).round(2)); lbm(f'{out}/{n}_{k}.lbm',[(n,g,None)])
    T=f'{D}/{n}/textures/{n}'; d=glob.glob(T+'_diff*')[0]; nn=glob.glob(T+'_nor_gl*')[0]; rr=(glob.glob(T+'_arm*')+glob.glob(T+'_rough*'))[0]; save(load(d,(sz,sz))[...,:3],f'{out}/{n}.jpg'); pack(nn,rr,f'{out}/{n}_n.jpg',(sz,sz))
reset(); g=[o for o in gltf(D+'/fern_02/fern_02.gltf') if o.type=='MESH']
for tag,nm in(('a','fern_02_a'),('b','fern_02_d')):
    o=[x for x in g if x.name==nm][0]; q=np.vstack([x[0] for x in geo(o).values()]); lo,hi=q[:,:3].min(0),q[:,:3].max(0); q[:,0]-=(lo[0]+hi[0])/2; q[:,2]-=(lo[2]+hi[2])/2; lbm(f'{out}/fern_{tag}.lbm',[('fern',q,None)])
L=os.path.dirname(D)+'/leaf'; c=load(glob.glob(D+'/fern_02/textures/*diff*')[0],(1024,1024)); c[...,3]=load(L+'/fern_02_Alpha.png',(1024,1024),True)[...,0]; save(c,out+'/fern.png'); pack(glob.glob(D+'/fern_02/textures/*nor_gl*')[0],(glob.glob(D+'/fern_02/textures/*arm*')+glob.glob(D+'/fern_02/textures/*rough*'))[0],out+'/fern_n.jpg',(1024,1024)); print('DONE')
