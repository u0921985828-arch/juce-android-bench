"""Los que no hay grabados en CC0: hechos por modelo fisico, fuera de linea, con todo el tiempo del mundo. Sintesis propia."""
from ins import *; from tonos import tono_,T
def hz(s,oct=0): return HZ*2**(s/12+oct)
def modos(fr,am,ta,dur,fa=None,bl=None):
    """suma de senos amortiguados; las frecuencias por encima de 21 kHz no se rinden"""
    t=np.arange(n(dur))/SR; o=np.zeros(len(t)); fa=np.zeros(len(fr)) if fa is None else fa
    for f,a,u,p in zip(fr,am,ta,fa):
        if f<21000 and abs(a)>1e-5: k=min(len(t),n(u*9)); q=t[:k]; o[:k]+=a*np.sin(2*np.pi*f*q+p)*np.exp(-q/u)
    return o
def golpeo(s,f1,f2,tau,g,sem):
    r=np.random.default_rng(sem); x=banda(r.standard_normal(n(s)),f1,f2)*np.exp(-np.arange(n(s))/SR/tau); return x/np.abs(x).max()*g
def mas(x,y,d=0):
    x=x.copy(); k=min(len(y),len(x)-d); x[d:d+k]+=y[:k]; return x
def caja(res,sem,rt=.09,g=.5):
    """cuerpo de madera: sus resonancias graves y una cola corta de modos altos"""
    r=np.random.default_rng(sem); L=n(rt*4); h=np.zeros(L); h[0]=1; t=np.arange(L)/SR
    for f,a,q in res: h+=a*2*np.pi*f/SR*np.sin(2*np.pi*f*t)*np.exp(-np.pi*f/q*t)
    fs=np.exp(r.uniform(np.log(350),np.log(7000),90))
    for f in fs: h+=g*.06*(500/f)**.35*np.sin(2*np.pi*f*t+r.uniform(0,6.28))*np.exp(-t*(18+f/55))*2*np.pi*f/SR*8
    return h
def pasa(x,h): return fftconvolve(x,h)[:len(x)]
# ---- piano electrico de lamina (pastilla magnetica) y de lengueta (pastilla electrostatica)
@tono_('lami','d',1,2)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]+.3; v=(.95,.42)[c]; t=np.arange(n(d))/SR; r=np.random.default_rng(200+s)
    ta=5.2*(130.8/f)**.55; x=modos([f,f*1.0012,f*6.27,f*17.6],[1,.35,.115*v**1.2*(130.8/f)**.25,.05*v**1.5],[ta,ta*.6,.55*(130.8/f)**.4,.09],d,[0,.3,0,0])
    x*=1-np.exp(-t/.0011); a=v*1.05*(130.8/f)**.12; off=.42; fl=1/(1+((a*x-off)/.62)**2); y=np.diff(fl,prepend=fl[0])*SR/(2*np.pi*f)     # la pastilla da la derivada del flujo
    y=mas(y,golpeo(.03,300,2600,.006,.05*v,107+s)); y=rep(pico(pb(y,7200,2),900,1.5,.8),2600,3.5); return satura(y,1.1+.7*v)
@tono_('leng','d',1,2)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]+.3; v=(.92,.4)[c]; t=np.arange(n(d))/SR; ta=2.3*(130.8/f)**.45
    x=modos([f,f*1.0007,f*6.3,f*2.004],[1,.25,.05*v,.05],[ta,ta*.5,.09,ta*.5],d); x*=1-np.exp(-t/.0016); a=.86*v
    y=x*a/(1-.93*a*x)-.0; y=pa(y,f*.6,1); y=mas(y,golpeo(.025,700,4200,.004,.10*v,117+s)); y=pico(pico(pb(y,5600,2),620,2.5,.8),2300,3,.9); return satura(y,1.3+1.3*v,.12)
# ---- cuerda: pulsada en p, oida en q, dos polarizaciones
def cuerda(f,d,p=.13,q=None,B=6e-5,b1=.35,b2=.0011,pend=1.0,sem=1,des=.35,exp_=1.0,mano=0.):
    K=int(min(110,20000/f)); k=np.arange(1,K+1); r=np.random.default_rng(sem); a=np.sin(k*np.pi*p)/k**pend
    if q: a=a*np.sin(k*np.pi*q)
    fr=f*k*np.sqrt(1+B*k*k); ta=1/(b1*(f/130.8)**.6+b2*k**2*(f/130.8)**.55*exp_+mano); g=2**(des/1200)
    return modos(np.r_[fr,fr*g],np.r_[a*.72,a*.28],np.r_[ta,ta*1.7],d,np.r_[np.zeros(K),r.uniform(0,.6,K)])
@tono_('elec','d',2)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]+.3; x=cuerda(f,d,.16,.27,b1=.42,b2=.0016,sem=s+90); x=mas(x/np.abs(x).max(),golpeo(.012,1500,6000,.0025,.10,30+s))
    y=pb(pico(x,3100,6,1.6),5200,2); y=satura(y,1.5,.08); y=pico(pico(pa(pb(y,5200,3),85),115,2.5,.9),2400,3,1.2); return sala(y,.55,-15,4200,pre=.004,tam=.014,sem=9)
@tono_('acer','d',2)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]+.3; x=cuerda(f,d,.11,None,B=9e-5,b1=.5,b2=.0010,pend=.86,sem=s+190,des=.8); x=mas(x/np.abs(x).max(),golpeo(.014,2200,9000,.003,.16,60+s))
    h=caja([(98,.9,14),(196,1.1,18),(392,.5,22)],5); y=pasa(x,h); y=rep(rep(y,3200,2.5),160,-2.5,False); return sala(y,.42,-14,7000,pre=.002,tam=.010,sem=11)
# ---- laminas de vibrafono
@tono_('vibr','d',1)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]+.6; ta=4.6*(130.8/f)**.35; x=modos([f,f*3.984,f*10.07,f*18.2],[1,.16,.045,.012],[ta,.75,.16,.05],d); x*=1-np.exp(-np.arange(len(x))/SR/.0014); return mas(x,golpeo(.02,250,1800,.004,.06,41+s))
# ---- teclas de cuerda golpeada con pastilla, y de pua con tapa armonica
@tono_('clav','d',1)
def _(s,c):
    f=hz(s); d=min(2.6,DUR[RAICES.index(s)]); x=cuerda(f,d,.09,.21,B=1.3e-4,b1=.9,b2=.0016,pend=.72,sem=s+300,des=.2); x=mas(x/np.abs(x).max(),golpeo(.01,900,5200,.002,.22,80+s))
    y=pico(pico(pa(x,110,1),1150,5,.9),2900,4,1.); return satura(pb(y,7600,2),1.6,.1)
@tono_('clvc','d',2)
def _(s,c):
    f=hz(s); d=DUR[RAICES.index(s)]; a=cuerda(f,d,.10,None,B=3e-5,b1=.75,b2=.00042,pend=.62,sem=s+400,des=.5); b=cuerda(f*2**(1.8/1200),d,.15,None,B=3e-5,b1=.8,b2=.00045,pend=.66,sem=s+430,des=.5); e=cuerda(2*f*2**(-1.2/1200),d,.12,None,B=4e-5,b1=1.1,b2=.0005,pend=.7,sem=s+460)
    N=lambda x:x/np.abs(x).max(); h=caja([(110,.35,10),(230,.6,14),(430,.6,16),(780,.5,18)],21,.12,.8); pu=golpeo(.012,2500,12000,.0022,.35,90+s)
    y=suma((pan(pasa(mas(N(a),pu),h),-.25),0),(pan(pasa(mas(N(b),pu),h),.3),-2,.0021),(pan(pasa(N(e),h),0),-11,.001)); return sala(rep(pa(y,90,1),5200,-2),.7,-15,7500,pre=.004,sem=12)
# ---- voces: doce gargantas, cada una con su afinacion, su vibrato y su sitio
FORM={'a':{'b':((600,60,0),(1040,70,-7),(2250,110,-9),(2450,120,-9),(2750,130,-20)),'t':((650,80,0),(1080,90,-6),(2650,120,-7),(2900,130,-8),(3250,140,-22)),'c':((800,80,0),(1150,90,-4),(2800,120,-20),(3500,130,-28),(4950,140,-40)),'s':((800,80,0),(1150,90,-6),(2900,120,-26),(3900,130,-18),(4950,140,-38))},
 'u':{'b':((350,40,0),(600,80,-20),(2400,100,-32),(2675,120,-28),(2950,120,-36)),'t':((350,40,0),(600,60,-16),(2700,100,-17),(2900,120,-14),(3300,120,-26)),'c':((325,50,0),(700,60,-12),(2700,170,-30),(3500,180,-35),(4950,200,-46)),'s':((325,50,0),(700,60,-14),(2700,170,-28),(3900,180,-34),(4950,200,-44))},
 'e':{'b':((400,40,0),(1620,80,-10),(2400,100,-9),(2800,120,-12),(3100,120,-18)),'t':((400,70,0),(1700,80,-12),(2600,100,-10),(3200,120,-12),(3580,120,-20)),'c':((400,60,0),(1600,80,-18),(2700,120,-22),(3300,150,-28),(4950,200,-42)),'s':((400,60,0),(1900,100,-14),(2800,120,-19),(3700,150,-24),(4950,200,-42))}}
def voz(f,d,fm,sem,vib=1.):
    r=np.random.default_rng(sem); L=n(d)//8+2; t8=np.arange(L)*8/SR; de=pb(r.standard_normal(L*1),SR*.49*.9 if False else 23000,1); s=np.interp(t8,np.linspace(0,d,int(d*3)+3),r.standard_normal(int(d*3)+3))
    ent=np.clip((t8-.25)/.5,0,1); v=r.uniform(4.7,5.9); cen=r.normal(0,9)+5*s+vib*r.uniform(14,26)*ent*np.sin(2*np.pi*v*t8+r.uniform(0,6.28))-40*np.exp(-t8/.05); fi=f*2**(cen/1200); ph=np.cumsum(fi)*8/SR+r.uniform(); t=np.arange(n(d)); P=2*np.pi*np.interp(t,np.arange(L)*8,ph); F=np.interp(t,np.arange(L)*8,fi)
    o=np.zeros(n(d)); K=int(min(70,9500/f)); es=r.uniform(.96,1.05); fr=np.arange(0,12000.,10.); H=sum(db(g)/np.sqrt((1-(fr/(a*es))**2)**2+(fr*b/(a*es)**2)**2)*b/a*2.2 for a,b,g in fm); sh=1+.1*np.interp(t,np.linspace(0,len(t),int(d*6)+3),r.standard_normal(int(d*6)+3))
    for k in range(1,K+1): o+=np.interp(F*k,fr,H)*k**-1.05*np.sin(k*P+r.uniform(0,.8))
    a=ruido(d,sem+5,dos=False); A=np.fft.rfft(a); A*=np.interp(np.fft.rfftfreq(len(a),1/SR),fr,H); a=np.fft.irfft(A,len(a)); a/=a.std(); return o*sh+a*o.std()*.05
def coral(vo,s,sem):
    f=hz(s); g=lambda q:FORM[vo][q]; tip=('b',) if s<=-12 else ('b','t') if s<=0 else ('t','c') if s<=12 else ('c','s'); o=np.zeros((n(3.6),2)); r=np.random.default_rng(sem+s+50)
    for i in range(10):
        x=voz(f,3.6,g(tip[i%len(tip)]),sem*50+s*13+i+400); p=-.85+1.7*i/9; k=n(r.uniform(0,.035)); y=pan(x/x.std()*np.clip(np.arange(len(x))/SR/r.uniform(.09,.2),0,1)**1.5,p); o[k:]+=y[:len(o)-k]
    return sala(o,1.5,-10,4200,pre=.012,tam=.022,sem=14)
for k,v,q in (('voca','a',1),('vocu','u',2),('voce','e',3)):
    T[k]=dict(tipo='s',can=2,capas=1,oct=0,f=(lambda v,q:lambda s,c:coral(v,s,q))(v,q),pre=(.7,1.1),largo_=(1.3,1.9))
# ---- lengueta libre de acordeon: dos hojas y su octava, con el fuelle detras
def lengueta(s,hojas,par,b1,b2,cae,sem,caj=-17):
    """hojas: (octava, cents, sitio, dB); par: cuanto pesan los pares; b1 y b2: los dos picos de la caja"""
    f=hz(s); d=2.9; t=np.arange(n(d))/SR; o=[]
    for i,(oc,ce,p,g) in enumerate(hojas):
        r=np.random.default_rng(s+i+sem); F=f*2**(oc+ce/1200); K=int(min(60,14000/F)); P=2*np.pi*(F*t+.0006*np.cumsum(np.interp(t,np.linspace(0,d,12),r.standard_normal(12)))/SR*F); x=np.zeros(len(t))
        for k in range(1,K+1): fk=F*k; a=k**-cae*(1.25 if k%2 else par)*(1+b1[1]*np.exp(-((np.log2(fk/b1[0]))/.55)**2)+b2[1]*np.exp(-((np.log2(fk/b2[0]))/.4)**2))/(1+(fk/5200)**2); x+=a*(1-np.exp(-t/(.012+.02/k)))*np.sin(k*P+k*k*.13)
        o.append((pan(x,p),g))
    y=suma(*o)*(1+.03*np.sin(2*np.pi*.9*t+1))[:,None]; y=mas(y,np.stack([banda(ruido(d,s+sem+20,dos=False),900,6000)]*2,1)*.006*np.abs(y).max()); return sala(y,.45,caj,5200,tam=.012,sem=16)
R_=dict(pre=(.3,.6),largo_=(1.0,1.6))
T['acor']=dict(tipo='s',can=2,capas=1,oct=0,f=lambda s,c:lengueta(s,((0,0,-.25,0),(0,3.2,.3,-1)),.8,(1250,1.1),(2900,.8),.82,700),**R_)
T['band']=dict(tipo='s',can=2,capas=1,oct=0,f=lambda s,c:lengueta(s,((0,0,-.35,0),(1,.8,.35,-3)),1.1,(820,1.9),(2300,.5),.72,900),**R_)
T['arin']=dict(tipo='s',can=2,capas=1,oct=0,f=lambda s,c:lengueta(s,((0,0,.05,0),),.22,(640,.7),(2000,.25),1.25,1100,-15),**R_)
# ---- sitar: el puente ancho que va recorriendo los armonicos, y las cuerdas de simpatia
def puente(s,pul,brz,des,cola,cu,sem):
    f=hz(s); d=DUR[RAICES.index(s)]+.4; K=int(min(70,17000/f)); t=np.arange(n(d))/SR; g=f*2**((-14*np.exp(-t/.05))/1200); P=2*np.pi*np.cumsum(g)/SR; x=np.zeros(len(t)); r=np.random.default_rng(s+sem); kc=4+K*brz*np.exp(-t/des)
    for k in range(1,K+1): x+=(np.sin(k*np.pi*pul)/k**.85*np.exp(-t*(cola+.0035*k*k*(f/130.8)**.4))+.62/k**.45*np.exp(-((k-kc)/(2.2+.16*kc))**2)*np.exp(-t/1.5)*(1-np.exp(-t/.02)))*np.sin(P*k*np.sqrt(1+2e-5*k*k)+r.uniform(0,.5))
    x=mas(x/np.abs(x).max(),golpeo(.012,1800,9000,.0025,.25,sem+10+s)); si=np.zeros((len(t),2))
    for i,q in enumerate(cu):
        F=HZ*2*2**(q/12); L=SR/F; h=np.zeros(n(2.2)); m=np.arange(1,int(2.2*F)); ix=(m*L).astype(int); ix=ix[ix<len(h)]; h[ix]=np.exp(-ix/SR/.7); si+=pan(fftconvolve(x,h)[:len(t)],-.8+1.6*i/(len(cu)-1))
    si=banda(si,500,5200); si*=.16*x.std()/(si.std()+1e-9); y=st(pasa(x,caja([(130,.6,9),(290,.8,12),(560,.6,14)],31,.1,.7))); y=y/np.abs(y).max()+si/np.abs(x).max()*1.; return sala(pa(y,80,1),.6,-17,6000,sem=17)
@tono_('sita','d',2)
def _(s,c): return puente(s,.12,.62,.55,.55,(0,2,4,5,7,9,11,12,14,16,19,24),800)
@tono_('tamp','d',2)
def _(s,c): return puente(s,.31,.95,1.5,.28,(0,7,12,19,24),840)
