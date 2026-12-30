"""Multimuestras CC0 -> un ogg por tono con nueve zonas (una cada seis semitonos), afinadas y con el bucle ya cosido."""
import sys,os,glob,json,subprocess
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','fabrica'))
from dsp import *
D=os.environ.get('FUENTES','fuentes')
RAICES=list(range(-24,25,6)); HZ=130.8127827; W=n(.12)
def dec(datos,fmt='ogg',sr=None):
    a=['ffmpeg','-v','error']+(['-f','s16le','-ar',str(sr),'-ac','1'] if fmt=='pcm' else [])+['-i','-','-f','f32le','-ac','2','-ar','48000','-']
    return np.frombuffer(subprocess.run(a,input=datos,capture_output=True).stdout,np.float32).reshape(-1,2).astype(float)
_c={}
class Sf:
    """un instrumento sf3 del registro sf1 (CC0): notas() y toma(nota, fuerza)"""
    def __init__(s,ver,inst=None):
        fs=sorted(glob.glob(f'{D}/sf/{ver}/package/instruments/*.json')); f=[a for a in fs if inst is None or os.path.basename(a)[:-5]==inst][0]
        s.j=json.load(open(f)); s.b=open(f[:-5]+'.sf3','rb').read(); s.z=[z for z in s.j['zones'] if z.get('rootKey') is not None]
    def notas(s): return sorted({z['rootKey'] for z in s.z})
    def _s(s,i):
        q=s.j['samples'][i]; k=(id(s),i)
        if k not in _c: _c[k]=dec(s.b[q['offset']:q['offset']+q['length']],q['format'] if q['format']=='ogg' else 'pcm',q['sampleRate'])[:,0]
        return _c[k]
    def toma(s,nota,v=1.0,rr=0):
        c=[z for z in s.z if z['rootKey']==nota]; vs=sorted({tuple(z.get('velocityRange',[0,127])) for z in c}); w=vs[min(len(vs)-1,int(v*len(vs)))]
        c=[z for z in c if tuple(z.get('velocityRange',[0,127]))==w]; kr=sorted({tuple(z.get('keyRange',[0,127])) for z in c}); kr=[k for k in kr if k[0]<=nota<=k[1]] or kr
        c=[z for z in c if tuple(z.get('keyRange',[0,127]))==kr[0]]; ps=[(z.get('generators') or {}).get('pan',0) for z in c]
        if len(c)>=2 and min(ps)<0<max(ps):
            l=s._s([z for z,p in zip(c,ps) if p<0][0]['sample']); r=s._s([z for z,p in zip(c,ps) if p>0][0]['sample']); k=min(len(l),len(r)); return np.stack([l[:k],r[:k]],1)
        return s._s(c[rr%len(c)]['sample'])
class Ki:
    def __init__(s,inst):
        b=glob.glob(f'{D}/np-ki-{inst}/package/instruments/*/')[0]; s.z=json.load(open(glob.glob(b+'*.json')[0]))['zones']; s.x=dec(open(glob.glob(b+'*.opus')[0],'rb').read())
    def notas(s): return sorted({int(round(a.get('pitch',a['root']))) for a in s.z})
    def toma(s,nota,v=1.0,rr=0):
        c=[a for a in s.z if int(round(a.get('pitch',a['root'])))==nota]; vs=sorted({a['velocity'] for a in c}); w=vs[min(len(vs)-1,int(v*len(vs)))]; c=[a for a in c if a['velocity']==w]; a=c[rr%len(c)]
        y=s.x[a['start']:a['end']]; return y[:,0] if np.abs(y[:,0]-y[:,1]).max()<1e-3 else y
NN={'C':0,'Cs':1,'D':2,'Ds':3,'E':4,'F':5,'Fs':6,'G':7,'Gs':8,'A':9,'As':10,'B':11}
def nota_de(t):
    import re; m=re.match(r'([A-G]s?)(-?\d)$',t.replace('#','s')); return NN[m[1]]+12*(int(m[2])+1)
class Fich:
    """ficheros sueltos: {nota:[rutas por fuerza]}"""
    def __init__(s,d): s.d=d
    def notas(s): return sorted(s.d)
    def toma(s,nota,v=1.0,rr=0):
        c=s.d[nota]; p=c[min(len(c)-1,int(v*len(c)))]
        if p not in _c: x=dec(open(p,'rb').read()); _c[p]=x[:,0] if np.abs(x[:,0]-x[:,1]).max()<1e-3 else x
        return _c[p]
def tiny(k): return Fich({nota_de(os.path.basename(p)[:-4]):[p] for p in glob.glob(f'{D}/np-tiny/package/samples/{k}/*.mp3')})
def vsco(ruta,oct=1):
    import re; d={}
    for p in sorted(glob.glob(f'{D}/mc-*/package/VSCO-2-CE/{ruta}/*.wav')):
        m=re.search(r'_([A-G]#?)(-?\d)_v(\d)',p)
        if m: d.setdefault(nota_de(m[1]+m[2])+12*(oct-1)+0,[]).append((int(m[3]),p))
    return Fich({k:[q for _,q in sorted(v)] for k,v in d.items()})
def f0(x,f,ks=(1,2,3,4,5,6),ini=.12,dur=1.4,margen=90,peso=None):
    """la fundamental cerca de f: suma armonica y luego los picos"""
    m=mo(x); a=n(ini); y=m[a:a+n(dur)]; y=y if len(y)>n(.15) else m; y=y*np.hanning(len(y)); N=1<<int(np.ceil(np.log2(len(y)*6))); Y=np.abs(np.fft.rfft(y,N)); df=SR/N
    cs=np.arange(-margen,margen+1,2.); sc=np.zeros(len(cs))
    for k in ks:
        fr=f*k*2**(cs/1200)/df
        if fr.max()<len(Y)-2: sc+=np.log(np.interp(fr,np.arange(len(Y)),Y)+Y.max()*1e-3)/k**.5
    g=f*2**(cs[sc.argmax()]/1200); num=dn=0.
    for k in ks:
        i0=int(g*k*2**(-30/1200)/df); i1=int(g*k*2**(30/1200)/df)+2
        if i1>=len(Y)-2: break
        i=i0+Y[i0:i1].argmax(); al,b,c=np.log(Y[i-1:i+2]+1e-12); p=(i+.5*(al-c)/(al-2*b+c+1e-12))*df/k; w=Y[i]**2/k; num+=w*p; dn+=w
    return num/dn
def altura(y,f):
    """centesimas respecto de f: mediana por tramas de la autocorrelacion, que un vibrato o un coro no enganan"""
    y=mo(y); N=int(SR*max(.12,14/f)); w=np.hanning(N); v=np.fft.irfft(np.abs(np.fft.rfft(w,2*N))**2)[:N]; o=[]
    for a in range(0,len(y)-N,N//2):
        s=y[a:a+N]*w
        if (s**2).mean()<1e-10: continue
        r=np.fft.irfft(np.abs(np.fft.rfft(s,2*N))**2)[:N]/np.maximum(v,v[0]*1e-3); p0=SR/f; p=p0
        for m in (1,2,4):
            c=p*m; i0=max(1,int(c*(1-.03/m))-1); i1=int(c*(1+.03/m))+3
            if i1>=N-1: break
            j=i0+r[i0:i1].argmax(); d=.5*(r[j-1]-r[j+1])/(r[j-1]-2*r[j]+r[j+1]+1e-15); p=(j+(d if abs(d)<1 else 0))/m
        o.append(1200*np.log2(p0/p))
    return float(np.median(o)) if o else 0.
def nota(y,f):
    """lo mismo mirando solo sus cuatro primeros parciales, que son los que dicen la nota: ni un tirador de organo ni una cuerda gorda la mueven"""
    y=pb(pb(mo(y),min(4.5*f,.45*SR)),min(4.5*f,.45*SR)); per=SR/f; N=int(max(2048,6*per)); o=[]
    if len(y)<2*N: return 0.
    for q in range(7):
        a=(len(y)-2*N)*q//6; s=y[a:a+N]; p=per
        for m,w in ((2,.025),(4,.008)):
            i0,i1=max(1,int(p*m*(1-w))-1),int(p*m*(1+w))+3
            if i1>=N: break
            r=np.array([(s*(z:=y[a+l:a+l+N])).sum()/(np.sqrt((z*z).sum())+1e-12) for l in range(i0,i1)]); j=1+r[1:-1].argmax(); d=.5*(r[j-1]-r[j+1])/(r[j-1]-2*r[j]+r[j+1]+1e-15); p=(i0+j+(d if abs(d)<1 else 0))/m
        o.append(1200*np.log2(per/p))
    return float(np.median(o))
def cerca(notas,m,sube=8):
    """la grabacion mas cercana, y mejor una de abajo estirada poco que una de arriba bajada mucho"""
    return min(notas,key=lambda q:abs(q-m)+(.3 if q>m else 0))
def traida(src,semis,v=1.0,rr=0,oct=0,hz1=None,**k):
    m=48+semis+oct*12; q=cerca(src.notas(),m); x=src.toma(q,v,rr); f=440*2**((q-69)/12); f=f0(x,f,**k) if hz1 is None else hz1(q)
    return alinea(tono(x,12*np.log2(HZ*2**(semis/12+oct)/f)),.02,.002)
def afina(x,semis,oct=0,**k):
    f=HZ*2**(semis/12+oct); return tono(x,12*np.log2(f/f0(x,f,**k)))
def rms(x,w=.08):
    e=(st(x)**2).mean(1); k=n(w); c=np.concatenate([[0],np.cumsum(e)]); i=np.arange(len(e)); a=np.clip(i-k//2,0,len(e)); b=np.clip(i+k//2,0,len(e)); return np.sqrt((c[b]-c[a])/np.maximum(1,b-a)+1e-14)
def plancha(x,cortes=(500,1500,4500),desde=.35):
    """lo que se va apagando por arriba mientras el resto sigue, quieto banda a banda: si no, cada vuelta lo vuelve a encender"""
    x=st(x); r=x; o=0; a,b=n(desde*.5),n(desde); t=np.clip((np.arange(len(x))-a)/(b-a),0,1); t=t*t*(3-2*t)
    for c in cortes+(None,):
        l=r if c is None else pb(pb(r[::-1],c)[::-1],c); r=r-l; e=rms(l,.25); g=np.clip(np.median(e[n(desde):-n(.3)])/e,.3,3.5); o=o+l*(g**t)[:,None]
    return o
def bucle(x,hz,pre=(.35,.75),largo_=(1.05,1.55),plano=True):
    """[ataque][vuelta], con el final de la vuelta fundido en lo que hay antes de su principio"""
    x=st(x); need=n(pre[1]+largo_[1])+W
    if len(x)<need:                                              # corta: se acorta el margen antes que dejar un hueco
        k=(len(x)-W)/(n(pre[1]+largo_[1])); pre=(min(pre[0],pre[0]*k+.02),pre[1]*k); largo_=(largo_[0]*k*.9,largo_[1]*k)
    if plano:
        e=rms(x,.12); r=e[n(pre[0]):n(pre[1]+largo_[1])]; ref=np.median(r); g=np.clip(ref/e,.35,3.); a=n(pre[0]*.5); b=n(pre[0]); t=np.clip((np.arange(len(x))-a)/(b-a),0,1); t=t*t*(3-2*t); x=x*(g**t)[:,None]
    m=pa(mo(x),hz*.5,2); best=(-2,)
    for s in range(max(W,n(pre[0])),n(pre[1])+1,n(.02)):
        a=m[s-W:s]; lo=s+n(largo_[0])-W; hi=min(len(m),s+n(largo_[1])); b=m[lo:hi]
        if len(b)<=W+8: continue
        c=fftconvolve(b,a[::-1],'valid'); E=np.concatenate([[0],np.cumsum(b**2)]); eb=np.sqrt(E[W:]-E[:-W]); ea=np.sqrt((a**2).sum()); r=c/(ea*eb+1e-9)-.15*np.abs(np.log(eb/ea+1e-9)); i=r.argmax()
        if r[i]>best[0]: best=(r[i],s,lo+i+W-s)
    r,s,L=best; r=max(0.,min(1.,r)); y=x[:s+L].copy(); t=np.linspace(0,1,W); a=np.cos(t*np.pi/2)**2 if r>.9 else np.cos(t*np.pi/2); b=1-a if r>.9 else np.sin(t*np.pi/2); g=1/np.sqrt(a*a+b*b+2*a*b*r)
    y[s+L-W:s+L]=y[s+L-W:s+L]*(a*g)[:,None]+x[s-W:s]*(b*g)[:,None]
    return y,s,L,best[0]
DUR=[4.6,4.3,4.0,3.6,3.2,2.8,2.4,2.1,1.8]
