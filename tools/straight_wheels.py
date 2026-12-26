# run after make_cars.py: straight_wheels.py <data folder>
# Some cars were modelled with the front wheels steered or leaning. Every wheel is turned straight and put exactly on its axle, so it does not wobble when it rolls.
import sys,struct,math,array
d=sys.argv[1]
def rot(p,a,b): # turn by a around the upright axis, then by b around the long axis
    x,y,z=p; ca,sa,cb,sb=math.cos(a),math.sin(a),math.cos(b),math.sin(b); x,z=ca*x+sa*z,-sa*x+ca*z; return (cb*x-sb*y,sb*x+cb*y,z)
def middle(P):
    n=len(P); return [(min(p[i] for p in P)+max(p[i] for p in P))/2 for i in range(3)]
def width(P,a,b):
    X=[rot(p,a,b)[0] for p in P]; return max(X)-min(X)
def circle(P): # middle and radius of the tyre seen from the side
    c=middle(P); return c[1:],(max(p[1] for p in P)-min(p[1] for p in P)+max(p[2] for p in P)-min(p[2] for p in P))/4
lines=[]
for l in open(d+'/cars.txt'):
    a=l.split()
    if not a: continue
    q=bytearray(open(d+'/'+a[0]+'.lbm','rb').read()); ns,sk=struct.unpack_from('<II',q,4); o=12; S=[]
    for _ in range(ns):
        s=bytes(q[o:o+32]).split(b'\0')[0].decode(); nv,ni=struct.unpack_from('<II',q,o+32); o+=40
        if s.startswith('cw'): S.append((o,array.array('f',bytes(q[o:o+nv*32]))))
        o+=nv*32+(nv*8 if sk else 0)+ni*4
    W={}
    for m,(_,v) in enumerate(S):
        for i in range(0,len(v),8): W.setdefault((v[i+2]>0,v[i]>0),[]).append((m,i))
    axle={}; msg=[]
    for key,I in W.items():
        P=[tuple(S[m][1][i:i+3]) for m,i in I]; c=middle(P); Q=[tuple(p[k]-c[k] for k in range(3)) for p in P]; R=max(math.hypot(p[1],p[2]) for p in Q); O=[p for p in Q if math.sqrt(sum(t*t for t in p))>.80*R]
        best=(9,0,0); st=math.radians(4)
        for i in range(-15,16):
            w=width(O,i*st,0); best=min(best,(w,i*st,0.))
        while st>math.radians(.02):
            st/=2; _,a0,b0=best
            for i in(-2,-1,0,1,2):
                for j in(-2,-1,0,1,2):
                    if abs(b0+j*st)<=math.radians(1): best=min(best,(width(O,a0+i*st,b0+j*st),a0+i*st,b0+j*st))
        _,al,be=best; be=0. if abs(be)>math.radians(.9) else be # a big lean is a part that sticks out, not the wheel
        T=[rot(p,al,be) for p in Q]; cc,r=circle(T); msg.append('%s%s %.1f/%.1f'%('back ' if key[0] else 'front ','R' if key[1] else 'L',math.degrees(al),math.degrees(be))); axle[key]=(c,al,be,cc,r)
    for back in(True,False):
        k=[axle[back,x] for x in(True,False)]; y=sum(e[0][1]+e[3][0] for e in k)/2; z=sum(e[0][2]+e[3][1] for e in k)/2; r=sum(e[4] for e in k)/2; y=r if abs(y-r)<.03 else y # the tyre touches the road
        for x in(True,False):
            c,al,be,cc,_=axle[back,x]
            for m,i in W[back,x]:
                v=S[m][1]; p=rot((v[i]-c[0],v[i+1]-c[1],v[i+2]-c[2]),al,be); v[i],v[i+1],v[i+2]=p[0]+c[0],p[1]-cc[0]+y,p[2]-cc[1]+z; v[i+3],v[i+4],v[i+5]=rot(tuple(v[i+3:i+6]),al,be)
        if back: a[3],a[4]='%.4f'%y,'%.4f'%z
        else: a[6],a[5]='%.4f'%y,'%.4f'%z
    for o,v in S: b=v.tobytes(); q[o:o+len(b)]=b
    open(d+'/'+a[0]+'.lbm','wb').write(q); lines.append(' '.join(a)); print(a[0].ljust(9),' '.join(msg))
open(d+'/cars.txt','w').write('\n'.join(lines)+'\n')
