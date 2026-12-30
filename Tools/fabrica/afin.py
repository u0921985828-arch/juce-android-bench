from dsp import *
def f0(x,hz,sem=3.0,a=.15,b=1.2):
    """frecuencia cerca de hz (suma de armonicos con los picos interpolados)"""
    m=mo(st(x)); m=m[n(a):n(a+b)] if len(m)>n(a+.25) else m; L=2**19; X=np.abs(np.fft.rfft(m*np.hanning(len(m)),L)); f=np.fft.rfftfreq(L,1/SR)
    c=hz*2**(np.arange(-sem*100,sem*100+1)/1200); s=np.zeros(len(c))
    for h in range(1,7):
        if hz*h<9000: s+=np.log(np.interp(c*h,f,X)+X.max()*1e-4)/h**.5
    return c[np.argmax(s)]
def nota_hz(m): return 440*2**((m-69)/12)
def afina(x,hz,cerca=None):
    f=f0(x,cerca or hz); return tono(x,12*np.log2(hz/f))
def busca(x):
    """nota midi sin saber cual"""
    m=mo(st(x))[n(.1):n(.9)]; L=2**18; X=np.abs(np.fft.rfft(m*np.hanning(len(m)),L)); f=np.fft.rfftfreq(L,1/SR); X/=X.max(); b=(0,-1)
    for k in np.arange(24,97,.25):
        h=nota_hz(k)*np.arange(1,9); h=h[h<8000]; v=np.sum([X[(f>q*.99)&(f<q*1.01)].max()/(i+1)**.3 for i,q in enumerate(h)]); s=sum(X[(f>q*.985)&(f<q*1.015)].max() for q in nota_hz(k)*np.array([.5,1.5,2.5]) )
        if v-1.2*s>b[1]: b=(k,v-1.2*s)
    return b[0]
def pico_de(x,hz,sem=8,a=.06,b=.5):
    """la nota de un parche: el pico mas alto del espectro cerca de hz"""
    m=mo(st(x))[n(a):n(a+b)]; L=2**18; X=np.abs(np.fft.rfft(m*np.hanning(len(m)),L)); f=np.fft.rfftfreq(L,1/SR); q=(f>hz*2**(-sem/12))&(f<hz*2**(sem/12)); return f[q][np.argmax(X[q])]
