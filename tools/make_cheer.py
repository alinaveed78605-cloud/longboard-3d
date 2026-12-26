# makes cheer.wav from real recordings (Craig Smith, CC0): three groups, 6 s each
import sys,numpy as np,librosa,soundfile as sf
src,out=sys.argv[1:3]; r=22050; N=6*r; X=int(.5*r)
G=[('675103',0.0),('480738',0.9),('479889',8.9)]; o=[]
for f,a in G:
    y,_=librosa.load(f'{src}/{f}.mp3',sr=r,offset=a,duration=6.6); F=np.fft.rfft(y); q=np.fft.rfftfreq(len(y),1/r); y=np.fft.irfft(F*np.clip((q-90)/90,0,1),len(y)) # no rumble
    e=np.sqrt(np.convolve(y*y,np.ones(r//4)/(r//4),'same'))+.01; y=y/e**.45 # even level
    z=y[:N].copy(); t=y[N:N+X]; k=np.sqrt(np.linspace(0,1,len(t))); z[:len(t)]=z[:len(t)]*k+t*k[::-1] # loops without a click
    z/=np.sqrt((z*z).mean())*6; z=np.tanh(z*1.1); o.append(z); S=np.abs(np.fft.rfft(z))**2; print('PR',f,'peak',round(float(np.abs(z).max()),2),'rms',round(float(np.sqrt((z*z).mean())),3))
sf.write(out,np.concatenate(o).astype('f'),r,subtype='PCM_16')
