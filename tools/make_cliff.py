# cliff pictures from Poly Haven scans and the leaf cut-out: make_cliff.py -- texDir leafDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
T,LD,out=args(); reset(); H=[]
for i,n in enumerate(('marble_cliff_06','marble_cliff_03')):
    S=2048; c=load(f'{T}/{n}_col.jpg',(S,S))[...,:3]; a=load(f'{T}/{n}_ao.jpg',(S,S),True)[...,:1]; save(c*(.45+.55*a),f'{out}/cliff{i}.jpg',90)
    m=load(f'{T}/{n}_nor.jpg',(S,S),True); d=load(f'{T}/{n}_disp.jpg',(S,S),True)[...,0]; lo,hi=np.percentile(d,1),np.percentile(d,99); d=np.clip((d-lo)/(hi-lo),0,1); m[...,2]=d; save(m[...,:3],f'{out}/cliff{i}_n.jpg',92)
    H.append(d.reshape(64,32,64,32).mean((1,3))); print('PR',n,'colour',c.mean((0,1)).round(3),'height',d.mean().round(3),H[-1].std().round(3))
np.stack(H).astype('<f4').tofile(out+'/cliff_h.bin')
f=[LD+'/'+x for x in os.listdir(LD)]; g=lambda k:[x for x in f if x.endswith(k+'.jpg')][0]; c=load(g('_Color'),(1024,1024)); c[...,3]=load(g('_Opacity'),(1024,1024),True)[...,0]; c[...,3]=np.where(c[...,3]<.35,0,c[...,3]); b=c[...,3]<.6; c[b,:3]=c[~b][:,:3].mean(0); save(c,out+'/leaf.png'); pack(g('_NormalGL'),g('_Roughness'),out+'/leaf_n.jpg',(512,512))
A=c[...,3]>.5; cols=np.where(A.any(0))[0]; rows=np.where(A.any(1))[0]; print('PR leaf box x',cols.min(),cols.max(),'y',rows.min(),rows.max(),'gaps x',[int(x) for x in np.where(~A.any(0))[0] if 0<x][::40],'gaps y',[int(x) for x in np.where(~A.any(1))[0]][::25])
