"""python3 Tools/fabrica/hornea.py <carpeta> [pad ...]   rinde los sonidos a <carpeta>/one/NN.wav e imprime como queda cada uno;
python3 Tools/fabrica/empaca.py <carpeta>             los escribe en Source/kit y en las listas de CMakeLists y Zati.jucer."""
from estilos import *
from concurrent.futures import ProcessPoolExecutor
import time
def estrecha(x,tope=.38):
    """los lados nunca se llevan mas de decibelio y medio al sumarse en un telefono"""
    m,s=(x[:,0]+x[:,1])/2,(x[:,0]-x[:,1])/2; k=min(1,np.sqrt(tope*(m**2).sum()/((s**2).sum()+1e-12))); return np.stack([m+k*s,m-k*s],1)
def uno(i):
    nom,hz,s,mono,k,f=R[i]; t=time.time()
    try:
        x=st(np.nan_to_num(f()))
        for _ in range(3 if hz and i<64 else 0): x=tono(x,-12*np.log2(pico_de(alinea(x),hz,1,.06,1.36)/hz))     # la nota, clavada
        if i>=64: x=estrecha(x)
        y=np.nan_to_num(remata(x,mono,s,k.get('f'),ini=k.get('ini',True))); wavfile.write(f'{S}/one/{i:02d}.wav',SR,y.astype(np.float32)); m=mo(st(y)); d=(y[:,0]-y[:,1]).std()/m.std() if y.ndim==2 else 0
        X=np.abs(np.fft.rfft(m))**2; fr=np.fft.rfftfreq(len(m),1/SR); L=lufs_ish(y)/(1 if mono else 2**.5); b=[X[(fr>=a)&(fr<z)].sum()/X.sum()*100 for a,z in ((0,100),(100,350),(350,2000),(2000,6000),(6000,24000))]
        c='' if not hz else ' %+4.0fc'%(1200*np.log2(pico_de(y,hz,1,.06,1.36)/hz)); pm=10*np.log10((m**2).mean()/((y if y.ndim==2 else m[:,None])**2).mean()); c+=' MONO%.1f'%pm if pm<-1.8 else ''
        return f"{i:02d} {nom:8s}{len(y)/SR:4.1f}s pk{np.abs(y).max():.2f} L{20*np.log10(L/.055):+4.1f} [{' '.join('%2.0f'%q for q in b)}] st{d:.2f}{c} {time.time()-t:.0f}s"
    except Exception as e: import traceback; return f"{i:02d} {nom} ERROR {e} "+traceback.format_exc().splitlines()[-3]
if __name__=='__main__':
    import os; os.makedirs(S+'/one',exist_ok=True)
    q=[int(a) for a in sys.argv[2:]] or sorted(R)
    with ProcessPoolExecutor(4) as e: o=list(e.map(uno,q))
    h=(len(o)+1)//2
    for i in range(h): print(f"{o[i]:76s}| {o[i+h] if i+h<len(o) else ''}")
