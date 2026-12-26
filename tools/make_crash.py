# makes crash.wav, the rider's voice in a fall, from the "Hurt Sound Effects" clips. python make_crash.py clipsDir out.wav
import sys,numpy as np,librosa,soundfile as sf
src,out=sys.argv[1:3]; r=44100; o=[]
for i,g in ((1,.05),(3,.25),(5,.45),(2,.5),(6,.6)):
    y,_=librosa.load(f'{src}/hurt_0{i}.mp3',sr=r); y,_=librosa.effects.trim(y,top_db=30); y=y/np.abs(y).max()*(.9 if i==1 else .7); y[-800:]*=np.linspace(1,0,800); o+=[y,np.zeros(int(g*r))]; print('PR',i,round(len(y)/r,2))
o=np.concatenate(o)[:7*r]; o[-4000:]*=np.linspace(1,0,4000); sf.write(out,o.astype('f'),r,subtype='PCM_16'); print('PR all',round(len(o)/r,2))
