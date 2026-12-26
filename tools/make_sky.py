# sky picture -> sky, soft light (SH) and blurred reflections.  make_sky.py -- sky.hdr outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
f,out=args(); reset(); im=bpy.data.images.load(f); im.scale(2048,1024); p=px(im)[::-1,:,:3].astype(np.float64); H,W=p.shape[:2] # row 0 = up
el=(.5-(np.arange(H)+.5)/H)*np.pi; az=((np.arange(W)+.5)/W)*2*np.pi; lum=p@np.array([.2126,.7152,.0722]); up=lum[:H//2]; g=up.copy()
for k in(1,2,4,8): g=(g+np.roll(g,k,1)+np.roll(g,-k,1))/3
i=np.unravel_index(g.argmax(),g.shape); print('PR brightest az',round(math.degrees(az[i[1]]),1),'el',round(math.degrees(el[i[0]]),1),'lum',lum[:H//2].max(),'mean',up.mean())
def rgb9e5(a):
    a=np.clip(a,0,65408); m=a.max(-1); e=np.maximum(-16,np.floor(np.log2(np.maximum(m,1e-20))))+16; d=2.**(e-24); mm=np.floor(m/d+.5); e=np.where(mm==512,e+1,e); d=2.**(e-24); q=np.floor(a/d[...,None]+.5).astype(np.uint32); return q[...,0]|(q[...,1]<<9)|(q[...,2]<<18)|(e.astype(np.uint32)<<27)
rgb9e5(p[:H//2+16]).astype('<u4').tofile(out+'/sky.bin') # 2048 x 528
# below the horizon: forest and road instead of the mirror picture
q=p.copy(); hor=p[H//2-6:H//2].mean(0); q[H//2:]=np.array([.055,.060,.035])*up.mean()*2.2
q=np.minimum(q,25); e=[]; s=q.reshape(H//8,8,W//8,8,3).mean((1,3)); h,w=s.shape[:2]; E=(.5-(np.arange(h)+.5)/h)*np.pi; A=((np.arange(w)+.5)/w)*2*np.pi; E,A=np.meshgrid(E,A,indexing='ij')
D=np.stack([np.cos(E)*np.sin(A),np.sin(E),-np.cos(E)*np.cos(A)],-1).reshape(-1,3); dw=(np.cos(E)*(np.pi/h)*(2*np.pi/w)).ravel(); C=s.reshape(-1,3); x,y,z=D.T
Y=np.stack([.282095+0*x,.488603*y,.488603*z,.488603*x,1.092548*x*y,1.092548*y*z,.315392*(3*z*z-1),1.092548*x*z,.546274*(x*x-y*y)],1); c=(Y[:,:,None]*C[:,None]*dw[:,None,None]).sum(0); c*=np.array([1,2/3,2/3,2/3,.25,.25,.25,.25,.25])[:,None]; np.savetxt(out+'/sky_sh.txt',c,'%.6f'); print('PR up light',(c[0]*.282095+c[1]*.488603))
# reflections: 128 x 64, six steps from sharp to rough, all the same size
h2,w2=64,128; E2=(.5-(np.arange(h2)+.5)/h2)*np.pi; A2=((np.arange(w2)+.5)/w2)*2*np.pi; E2,A2=np.meshgrid(E2,A2,indexing='ij'); D2=np.stack([np.cos(E2)*np.sin(A2),np.sin(E2),-np.cos(E2)*np.cos(A2)],-1).reshape(-1,3); T=[]
for k,r in enumerate((.08,.22,.38,.55,.75,1.)):
    pw=2/max(r**4,1e-4)-2; o=np.zeros((h2*w2,3))
    for a in range(0,len(D2),512):
        d=np.clip(D2[a:a+512]@D.T,0,1); ww=np.exp((pw*.25+1)*np.log(np.maximum(d,1e-6)))*dw; o[a:a+512]=ww@C/ww.sum(1,keepdims=True)
    T.append(rgb9e5(o.reshape(h2,w2,3)))
np.concatenate(T).astype('<u4').tofile(out+'/sky_spec.bin'); print('DONE')
