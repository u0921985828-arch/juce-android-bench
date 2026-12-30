import numpy as np, json, subprocess, os
from scipy.signal import lfilter, resample_poly, fftconvolve, butter, sosfilt
from scipy.io import wavfile
import warnings; warnings.filterwarnings('ignore')
SR=48000
def st(x):
    x=np.asarray(x,float); return np.stack([x,x],1) if x.ndim==1 else x
def mo(x): return x if x.ndim==1 else x.mean(1)
def n(s): return int(round(s*SR))
def db(g): return 10**(g/20)
def _bq(b,a,x): return lfilter(np.array(b)/a[0],np.array(a)/a[0],x,axis=0)
def pico(x,f,g,q=1.0):
    A=10**(g/40); w=2*np.pi*f/SR; al=np.sin(w)/2/q; c=np.cos(w)
    return _bq([1+al*A,-2*c,1-al*A],[1+al/A,-2*c,1-al/A],x)
def rep(x,f,g,alto=True,q=.707):
    A=10**(g/40); w=2*np.pi*f/SR; al=np.sin(w)/2/q; c=np.cos(w); s=2*np.sqrt(A)*al
    if alto: b=[A*((A+1)+(A-1)*c+s),-2*A*((A-1)+(A+1)*c),A*((A+1)+(A-1)*c-s)]; a=[(A+1)-(A-1)*c+s,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-s]
    else: b=[A*((A+1)-(A-1)*c+s),2*A*((A-1)-(A+1)*c),A*((A+1)-(A-1)*c-s)]; a=[(A+1)+(A-1)*c+s,-2*((A-1)+(A+1)*c),(A+1)+(A-1)*c-s]
    return _bq(b,a,x)
def pa(x,f,o=2): return sosfilt(butter(o,f,'high',fs=SR,output='sos'),x,axis=0)
def pb(x,f,o=2): return sosfilt(butter(o,min(f,SR*.49),'low',fs=SR,output='sos'),x,axis=0)
def banda(x,a,b,o=2): return pb(pa(x,a,o),b,o)
def satura(x,d=1.5,asim=0.0,os=4):
    """saturacion con sobremuestreo; d = empuje, con el pico a 1"""
    p=np.abs(x).max()+1e-12; y=resample_poly(x/p,os,1,axis=0)
    y=np.tanh(d*y+asim)-np.tanh(asim); y=resample_poly(y,1,os,axis=0)[:len(x)]
    if asim: y=pa(y,12,1)
    return y/np.abs(y).max()*p
def env(x,at,re,h=32):
    m=np.abs(x) if x.ndim==1 else np.abs(x).max(1); k=len(m)//h+1
    m=np.pad(m,(0,k*h-len(m))).reshape(k,h).max(1); e=np.zeros(k); a=np.exp(-h/SR/at); r=np.exp(-h/SR/re); v=0.
    for i in range(k): c=a if m[i]>v else r; v=c*v+(1-c)*m[i]; e[i]=v
    return np.interp(np.arange(len(x)),np.arange(k)*h+h/2,e)
def comp(x,um=-18,ra=3,at=.005,re=.12,mez=1.0):
    p=np.abs(x).max()+1e-12; e=20*np.log10(env(x/p,at,re)+1e-6); g=db(-np.maximum(0,e-um)*(1-1/ra)); g=g if x.ndim==1 else g[:,None]
    y=x*g; y*=p/np.abs(y).max(); return x*(1-mez)+y*mez
def golpe(x,g,at=.001,len_=.02):
    """transitorio: +g dB al ataque"""
    r=env(x,at,.03)/(env(x,len_,.06)+1e-6); r=np.clip(r,1,3)-1; k=db(g*np.clip(r,0,1)); return x*(k if x.ndim==1 else k[:,None])
def cae(x,tau,desde=0):
    t=np.maximum(0,np.arange(len(x))/SR-desde); e=np.exp(-t/tau); return x*(e if x.ndim==1 else e[:,None])
def tono(x,semis):
    """remuestreo, como un sampler"""
    r=2**(semis/12); i=np.arange(0,len(x)-2,r); y=x if x.ndim==2 else x[:,None]
    q=y if r<=1 else pb(y,SR*.46/r,6)
    k=i.astype(int); f=(i-k)[:,None]; q=np.pad(q,((1,3),(0,0))); a,b,c,d=q[k],q[k+1],q[k+2],q[k+3]
    o=b+.5*f*(c-a+f*(2*a-5*b+4*c-d+f*(3*(b-c)+d-a))); return o if x.ndim==2 else o[:,0]
def alinea(x,um=.03,antes=.0008):
    m=np.abs(x) if x.ndim==1 else np.abs(x).max(1); i=np.nonzero(m>um*m.max())[0][0]; return x[max(0,i-n(antes)):]
def largo(x,s,f=None):
    k=n(s); x=x[:k] if len(x)>=k else np.concatenate([x,np.zeros((k-len(x),)+x.shape[1:])])
    f=n(f if f is not None else s*.3); w=np.ones(k); w[-f:]=.5+.5*np.cos(np.linspace(0,np.pi,f)); return x*(w if x.ndim==1 else w[:,None])
def suma(*c):
    """(senal, dB, retraso s) sumadas en estereo"""
    c=[q if isinstance(q,tuple) else (q,0) for q in c]; c=[(st(q[0]),db(q[1]),n(q[2]) if len(q)>2 else 0) for q in c]
    L=max(len(a)+d for a,_,d in c); o=np.zeros((L,2))
    for a,g,d in c: o[d:d+len(a)]+=a*g
    return o
def nor(x): return x/(np.abs(x).max()+1e-12)
def pan(x,p):
    x=st(x); a=(p+1)*np.pi/4; return np.stack([x[:,0]*np.cos(a),x[:,1]*np.sin(a)],1)*np.sqrt(2)
def ancho(x,w):
    m=x.mean(1); s=(x[:,0]-x[:,1])/2*w; return np.stack([m+s,m-s],1)
def ri(rt,bri=6000,pre=.0,tam=.012,sem=1,refl=10,dens=.004):
    """respuesta de sala: reflexiones primeras y cola difusa con cada banda a su ritmo"""
    r=np.random.default_rng(sem); L=n(min(rt*1.3+.05,4)); t=np.arange(L)/SR; o=np.zeros((L,2)); bs=[125,250,500,1000,2000,4000,8000,16000]
    for c in range(2):
        z=r.standard_normal(L)
        for i,b in enumerate(bs):
            rb=rt*(1.05 if b<500 else 1.0 if b<2000 else (1/(1+(b/bri)**1.2))+.12); lo=b/1.414; hi=min(b*1.414,SR*.48)
            y=sosfilt(butter(2,[lo,hi],'band',fs=SR,output='sos'),z); o[:,c]+=y*np.exp(-6.91*t/rb)*(1 if b<8000 else .7)
        o[:,c]*=1-np.exp(-t/dens)
        for k in range(refl):
            d=n(.0012+tam*(k+r.random())/2.2); 
            if d<L: o[d,c]+=(1 if r.random()>.4 else -1)*3.2*.82**k
    o=pa(o,140,2); o=np.concatenate([np.zeros((n(pre),2)),o]); return o/np.sqrt((o**2).sum()/2)
def sala(x,rt,g,bri=6000,pre=.0,tam=.012,sem=1,bajo=200,alto=11000,refl=10):
    x=st(x); w=fftconvolve(pb(pa(x,bajo),alto),ri(rt,bri,pre,tam,sem,refl),axes=0); L=len(w); o=np.zeros((L,2)); o[:len(x)]=x; return o+w*db(g)
def coro(x,prof=.0025,vel=.6,mez=.5,base=.012,voces=2):
    x=st(x); o=x.copy(); L=len(x); t=np.arange(L)
    for v in range(voces):
        for c in range(2):
            d=(base+prof*np.sin(2*np.pi*vel*(1+.13*v)*t/SR+c*np.pi/2+v*2.1))*SR; i=np.clip(t-d,0,L-1); o[:,c]+=mez/np.sqrt(voces)*np.interp(i,t,x[:,c])
    return o
def tremolo(x,vel,prof,est=True):
    x=st(x); t=np.arange(len(x))/SR; a=prof*np.sin(2*np.pi*vel*t); return np.stack([x[:,0]*(1-prof+a),x[:,1]*(1-prof+(-a if est else a))],1)
def cinta(x,prof=.0006,vel=.7,sem=3):
    """lloro de cinta"""
    y=st(x); t=np.arange(len(y)); d=prof*SR*(1+np.sin(2*np.pi*vel*t/SR+sem)+.35*np.sin(2*np.pi*5.3*t/SR)); i=np.clip(t-d,0,None)
    o=np.stack([np.interp(i,t,y[:,c]) for c in range(2)],1); return o if x.ndim==2 else o[:,0]
def ruido(s,sem=1,rosa=False,dos=True):
    r=np.random.default_rng(sem); z=r.standard_normal((n(s),2 if dos else 1))
    if rosa: Z=np.fft.rfft(z,axis=0); f=np.fft.rfftfreq(len(z),1/SR); Z*=(1/np.sqrt(np.maximum(f,20)))[:,None]; z=np.fft.irfft(Z,len(z),axis=0); z/=z.std()
    return z if dos else z[:,0]
def sierra(f,s,fase=0,forma='saw',ph=None):
    o=8; L=n(s)*o; f=np.broadcast_to(f,(n(s),)) if np.ndim(f)==0 else f; F=np.repeat(f,o); p=(np.cumsum(F)/SR/o+fase)%1
    y=2*p-1 if forma=='saw' else np.where(p<.5,1.,-1.) if forma=='cua' else 4*np.abs(p-.5)-1
    return resample_poly(y,1,o)[:n(s)]
def seno(f,s,fase=0): f=np.broadcast_to(f,(n(s),)); return np.sin(2*np.pi*np.cumsum(f)/SR+fase)
def escalera(x,fc,res=.3,d=1.2):
    """paso bajo de cuatro polos con el corte en movimiento (x2 de sobremuestreo)"""
    y=resample_poly(x,2,1); fc=np.repeat(np.broadcast_to(fc,(len(x),)),2); g=1-np.exp(-2*np.pi*np.minimum(fc,20000)/(2*SR)); o=np.empty(len(y)); a=b=c=e=0.; k=4*res; T=np.tanh
    import math; t=math.tanh; yl=(y*d).tolist(); gl=g.tolist()
    for i,v in enumerate(yl):
        q=gl[i]; u=t(v-k*e); a+=q*(u-a); b+=q*(a-b); c+=q*(b-c); e+=q*(c-e); o[i]=e
    return resample_poly(o,1,2)[:len(x)]
def lufs_ish(x):
    k=_bq([1.53512485958697,-2.69169618940638,1.19839281085285],[1,-1.69065929318241,.73248077421585],x); k=_bq([1,-2,1],[1,-1.99004745483398,.99007225036621],k)
    e=k**2 if x.ndim==1 else (k**2).sum(1); w=min(len(e),n(.4)); c=np.concatenate([[0],np.cumsum(e)]); return np.sqrt((c[w:]-c[:-w]).max()/w)
def remata(x,mono,s,f=None,clip=3.5,techo=.79,ini=True,obj=.055):
    x=mo(x) if mono else st(x)
    if ini: x=alinea(x)
    x=pa(x,22,2); x=largo(x,s,f); g=obj*(1 if mono else np.sqrt(2))/lufs_ish(x); pk=np.abs(x).max()
    g=min(g,techo*db(clip)/pk); y=resample_poly(x*g,4,1,axis=0); k=techo*.7; a=np.abs(y); y=np.where(a>k,np.sign(y)*(k+(techo-k)*np.tanh((a-k)/(techo-k))),y)
    y=resample_poly(y,1,4,axis=0)[:len(x)]; y*=min(1,techo/np.abs(y).max()); i=n(.0003); w=np.ones(len(y)); w[:i]=np.linspace(0,1,i); w[-n(.004):]*=np.linspace(1,0,n(.004)); return y*(w if mono else w[:,None])
