# makes shouts.wav: 9 lines of 4 s, 3 for every group of friends. One friend shouts, another one answers.
# The takes are made with Chatterbox (MIT); only clearly understood ones are used. python make_shouts.py takesDir out.wav
import sys,json,numpy as np,librosa,soundfile as sf
T,out=sys.argv[1:3]; r=22050; SL=4*r; rng=np.random.default_rng(5); O=[]; S=json.load(open(T+'/score.json'))
def clean(f):
    y,_=librosa.load(f'{T}/{f}',sr=r); y,_=librosa.effects.trim(y,top_db=30); F=np.fft.rfft(y); q=np.fft.rfftfreq(len(y),1/r); y=np.fft.irfft(F*np.interp(q,[0,110,200,900,2000,4500,8000,11025],[0,.3,.8,1,1.45,1.45,1.1,.9]),len(y)) # outdoors: less deep, clearer words
    e=np.sqrt(np.convolve(y*y,np.ones(1500)/1500,'same'))+.02; y=y/e**.35; y/=np.sqrt((y[np.abs(y)>.05*np.abs(y).max()]**2).mean())*4.6; n=200; y[:n]*=np.linspace(0,1,n); y[-900:]*=np.linspace(1,0,900); return np.tanh(y)
for g in range(3):
    for l in range(3):
        best={}
        for s in S:
            if s['g']!=g or s['l']!=l or s['ok']<1 or s['dur']>2.5: continue
            v=min(s['pitch'],420)/300+s['spread']+s['bright']*.05; # lively, high and bright
            if s['v'] not in best or v>best[s['v']][0]: best[s['v']]=(v,s)
        c=[b[1] for b in sorted(best.values(),key=lambda b:-b[0])]; o=np.zeros(SL+r); a=0; used=[]
        for k,s in enumerate(c*2 if len(c)==1 else c):
            y=clean(s['f']); 
            if k and a+len(y)>SL-1500: continue
            o[a:a+len(y)]+=y*(1 if k==0 else .85); a+=len(y)+int(rng.uniform(.10,.2)*r); used.append(s['f'])
        o=o[:SL]
        for dl,h in((.09,.10),(.17,.05)): d=int(dl*r); o[d:]+=o[:-d].copy()*h # the cliff answers
        o[-1500:]*=np.linspace(1,0,1500); O.append(o*.95/np.abs(o).max()); print('PR',g,l,used,round(a/r,2))
sf.write(out,np.concatenate(O).astype('f'),r,subtype='PCM_16')
