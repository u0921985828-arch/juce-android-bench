from fuentes import *; from afin import *
N=nota_hz
R={}
def r(i,nom,hz,s,mono=False,**k):
    def d(f): R[i]=(nom,hz,s,mono,k,f); return f
    return d
def piano(m,v=1.0): q=min([22+0]+list(range(24,105,4)),key=lambda z:abs(z-m)); return tono(ki('piano',m,v),m-q)
def vertical(m): k=int(round((m-21)/2)); x=vs('VSCO-2-CE/Keys/Upright Piano/Player_dyn2_rr1_%03d.wav'%k); return afina(x[:n(7)],N(m),N(21+2*k))
def cuerdas(m,vn=1.0,vc=1.0):
    vl={55:'G2',57:'A2',59:'B2',62:'D3',66:'F#3',69:'A3',72:'C4',76:'E4',79:'G4',83:'B4',86:'D5'}; ce={36:'C1',40:'E1',43:'G1',47:'B1',50:'D2',53:'F2',57:'A2',60:'C3',64:'E3',67:'G3',71:'B3',74:'D4',77:'F4'}
    o=[]
    if vn: q=min(vl,key=lambda z:abs(z-m)); o.append((nor(afina(vs('VSCO-2-CE/Strings/Violin Section/susVib/VlnEns_susVib_%s_v2.wav'%vl[q])[:n(7)],N(m),N(q))),20*np.log10(vn)))
    if vc: q=min(ce,key=lambda z:abs(z-m)); o.append((nor(afina(vs('VSCO-2-CE/Strings/Cello Section/susvib/susvib_%s_v3_1.wav'%ce[q])[:n(7)],N(m),N(q))),20*np.log10(vc)))
    return suma(*o)
def sube(x,s,p=1.0): w=np.ones(len(x)); k=n(s); w[:k]=np.linspace(0,1,k)**p; return x*(w[:,None] if x.ndim==2 else w)
def metro(ms,s,**k): return None
def lamina(m,v=1.0,s=5.0,sem=0):
    """piano electrico: la lamina vibra delante de la pastilla, y de ahi salen sus armonicos"""
    f=N(m); t=np.arange(n(s))/SR; ta=1.9*(60/m)**1.6; e=np.exp(-t/ta)*(.72+.28*np.exp(-t/.18)); at=1-np.exp(-t/.0009)
    A=(.30+.62*v)*(.9 if m<52 else 1.0)*(1-.10*max(0,(m-64)/12)); x=A*e*at*np.sin(2*np.pi*f*t)+.05*v*np.exp(-t/.35)*np.sin(2*np.pi*f*1.003*t+.7)
    x=x+.045*v*np.exp(-t/.055)*at*np.sin(2*np.pi*f*6.27*t)+.018*v*np.exp(-t/.022)*np.sin(2*np.pi*f*17.5*t)*(f*17.5<16000)
    fl=1/(.52**2+(x+.30)**2)**1.5; y=np.diff(fl,prepend=fl[0])*SR/f; r=np.random.default_rng(m+sem); go=pb(r.standard_normal(len(t)),900)*np.exp(-t/.012)*.9*v; y=y/np.abs(y).max()*(.35+.65*v)
    return pa(y+go*.10,40)
def electrico(ms,emp=1.5,trem=.16,vel=5.0,s=4.6):
    """las laminas, su previo y su altavoz; el vaiven va de un lado al otro"""
    x=suma(*[(pan(lamina(m,v,s),p*.35),0) for m,v,p in ms]); x=nor(x); x=pico(x,230,-2.0,.7); x=pico(x,1700,3.5,.7); x=satura(x,emp,.14); x=pb(rep(x,3500,2.5),9000,1); x=coro(x,.0016,.7,.26)
    return tremolo(x,vel,trem)
def tb(k,m,cerca=None): return nor(afina(ti(k),N(m),N(cerca or m)))
def bat(p,v=1.0,rr=0,w=.45): return nor(ancho(ki('acoustic-drums',p,v,rr),w))
#  ---------------------------------------------------------------- A, la bateria de verdad
@r(0,'KICK',0,.55,True)
def _():
    a=nor(mo(bat(36,1.0,0))); k=nor(sp('drum_heavy_kick')); s=.5; t=np.arange(n(s))/SR
    sub=seno(50+85*np.exp(-t/.013)+16*np.exp(-t/.06),s)*np.exp(-t/.15)*(1-np.exp(-t/.0012)); x=mo(suma((a,0),(k,-3),(sub,-5)))
    x=pico(x,330,-4,1.0); x=pico(x,190,5,.9); x=golpe(x,3); x=satura(x,2.6,.18); mz=banda(nor(mo(a)),1100,5500)*np.exp(-np.arange(len(a))/SR/.012)[:len(a)]; x=mo(suma((x,0),(nor(mz),-9)))
    return comp(x,-14,3,.012,.09,.5)
@r(1,'SNARE',0,.6)
def _():
    a=bat(38,1.0,1); b=nor(sp('drum_snare_hard')); c=nor(mo(st(sp('sn_dub')))); x=suma((a,0),(b,-4),(pa(c,1800),-9)); x=pico(x,210,1.5,1.2); x=pico(x,500,-4.5,1.1); x=pico(x,3200,2.5); x=rep(x,7000,5)
    x=golpe(x,3); x=satura(x,1.6); x=x+comp(x,-30,8,.001,.12)*.45; return sala(x,.42,-14,7000,.004,.014,5,260)
@r(2,'HAT',0,.2)
def _(): x=suma((bat(42,1.0,1),0),(nor(sp('drum_cymbal_closed')),-3)); x=pa(x,480); x=rep(pico(x,900,-3),9500,3); return golpe(cae(x,.09,.05),2)
@r(3,'OPEN',0,.9,f=.5)
def _(): x=suma((bat(46,1.0,0),0),(nor(sp('drum_cymbal_open')),-3)); x=pa(x,480); x=rep(pico(x,900,-3),9500,3); return comp(cae(x,.5,.15),-24,2.5,.004,.2)
@r(4,'RIM',0,.45)
def _(): x=bat(37,1.0,0); x=pico(x,1700,3); x=satura(golpe(x,2),1.3); return sala(x,.35,-16,6000,.003,.012,8,250)
def tom(p,k,hz,sem):
    x=nor(bat(p,1.0,0)); y=nor(sp(k)); f=pico_de(mo(x),hz,8,.06,1.2); g=pico_de(mo(st(y)),hz,8,.06,.8); x=tono(x,12*np.log2(hz/f)); y=tono(y,12*np.log2(hz/g)); x=suma((x,0),(y,-8)); x=pico(x,420,-4,.9) if hz<150 else pico(x,520,-4,.9)
    x=pico(x,hz,2,1); x=pico(x,4200,4); x=satura(golpe(x,2.5),1.4,.05); return sala(comp(x,-20,3,.01,.15,.6),.5,-17,5000,.004,.016,sem,220)
@r(5,'TOM LO',86,1.2)
def _(): return tom(41,'drum_tom_lo_hard',86,11)
@r(6,'TOM MI',126,1.1)
def _(): return tom(45,'drum_tom_mid_hard',126,12)
@r(7,'TOM HI',178,.9)
def _(): return tom(48,'drum_tom_hi_hard',178,13)
@r(8,'CLAP',0,.6)
def _():
    a,b,c=nor(mo(st(sp('perc_snap2')))),nor(fm('click-clap-firm')),nor(fm('click-clap-medium')); z=pa(ruido(.3,9,False,False),900); z=pico(z,1300,6,1.2); t=np.arange(len(z))/SR; e=np.exp(-t/.05)*(t>.027)+sum(np.exp(-np.maximum(0,t-d)/.004)*(t>=d) for d in (0,.009,.018))
    x=suma((pan(b,-.5),-3),(pan(c,.6),-3,.009),(pan(tono(b,-1.5),.35),-3,.018),(pan(tono(c,1.2),-.4),-2,.027),(a,-9,.027),(nor(z*e),-6)); x=pa(x,480); x=pico(x,1150,3.5,1.1); x=rep(x,7000,3); x=satura(x,1.6); return sala(x,.5,-10,7000,.004,.018,15,500)
@r(9,'RIDE',0,2.4,f=1.4)
def _(): x=pa(bat(51,1.0,0),350); y=pa(nor(sp('drum_cymbal_hard')),900); return rep(suma((x,0),(pan(y,.2),-9)),9000,2)
@r(10,'CRASH',0,3.0,f=2.2)
def _(): a,b=bat(49,1.0,0,.75),nor(ti('cymbal/crash1.mp3')); x=pa(suma((a,0),(ancho(st(b),1),-7),(pan(tono(nor(sp('drum_splash_hard')),-3),-.4),-10)),320); return rep(comp(x,-20,2,.004,.2),8500,3)
@r(11,'SHAKE',0,.26)
def _(): return pa(bat(82,1.0,0),1800)
@r(12,'CONGA',220,.6)
def _(): x=nor(sp('tabla_tun1')); y=nor(sp('tabla_ghe1')); x=tono(x,12*np.log2(220/pico_de(x,310))); y=tono(y,12*np.log2(110/pico_de(y,110))); x=mo(suma((cae(x,.16),0),(cae(y,.08),-5),(cae(pa(nor(mo(bat(48,1.0,1))),1200),.03),-5))); x=satura(golpe(x,2),1.4); return sala(x,.4,-15,5500,.003,.014,23,250)
@r(13,'COWBELL',0,.4)
def _(): x=nor(sp('drum_cowbell')); return sala(satura(x,1.3),.35,-16,6000,.003,.012,25,400)
@r(14,'TAMB',0,.4)
def _(): return pa(bat(54,1.0,0),1200)
@r(15,'SPLASH',0,1.5,f=1.0)
def _(): x=pa(nor(sp('drum_splash_hard')),400); y=pa(tono(bat(49,.5,1),5),600); return cae(rep(suma((pan(x,-.15),0),(y,-5)),9000,2),.5,.04)
#  ---------------------------------------------------------------- B, la caja de ritmos: nuestra, hecha con osciladores
@r(16,'BD',0,1.5,True,f=.7)
def _():
    s=1.5; t=np.arange(n(s))/SR; x=seno(46.2+95*np.exp(-t/.011)+14*np.exp(-t/.05),s)*np.exp(-t/.52)*(1-np.exp(-t/.001)); x=satura(x,2.4,.10)
    c=nor(pa(cae(mo(st(sp('bd_haus'))),.018),900)); return mo(suma((x,0),(c,-10)))
@r(17,'SD',0,.5)
def _():
    s=.5; t=np.arange(n(s))/SR; q=(seno(186*(1+.5*np.exp(-t/.008)),s)+.6*seno(331*(1+.3*np.exp(-t/.006)),s))*np.exp(-t/.085); z=pa(ruido(s,17),1100)*np.exp(-t/.12)[:,None]*.32; b=nor(mo(st(sp('sn_dub'))))
    x=suma((q,-3),(ancho(z,.6),0),(b,-5)); x=rep(x,7000,2); return sala(satura(golpe(x,2.5),1.8),.28,-15,7000,.002,.01,31,350)
def chapa(s,k=1.0):
    x=sum(sierra(f*k,s,i*.37,'cua') for i,f in enumerate((205.3,304.4,369.6,522.7,540.,800.))); a=banda(x,7100*k**.3,11000,2); b=banda(x,3000,5200,2); return pa(a+.35*b,5500 if k>=1 else 3500,3)
@r(18,'CH',0,.09,True)
def _(): x=chapa(.12)+.0; t=np.arange(len(x))/SR; z=pa(ruido(.12,3,False,False),7000,3); return (nor(x)+.25*nor(z))*np.exp(-t/.021)
@r(19,'OH',0,.55,True,f=.3)
def _(): x=chapa(.6); t=np.arange(len(x))/SR; z=pa(ruido(.6,4,False,False),7000,3); return (nor(x)+.22*nor(z))*(np.exp(-t/.17)*.8+.2*np.exp(-t/.02))
@r(20,'RS',0,.09,True)
def _(): s=.1; t=np.arange(n(s))/SR; x=(seno(1667,s)+.8*seno(455,s))*np.exp(-t/.011)+pa(ruido(s,8,False,False),2500)*np.exp(-t/.002)*.25; return satura(x,3.0)
def tomb(hz,s,tau): t=np.arange(n(s))/SR; x=seno(hz*(1+.55*np.exp(-t/.013)+.045*np.exp(-t/.07)),s)*np.exp(-t/tau)*(1-np.exp(-t/.0008)); z=pb(ruido(s,int(hz),False,False),1800)*np.exp(-t/.03)*.12; return satura(x+z,1.8,.06)
@r(21,'LT',73,1.0,True)
def _(): return tomb(73,1.0,.26)
@r(22,'MT',108,.8,True)
def _(): return tomb(108,.8,.21)
@r(23,'HT',158,.65,True)
def _(): return tomb(158,.65,.17)
@r(24,'CP',0,.5)
def _():
    s=.5; t=np.arange(n(s))/SR; z=ruido(s,24); z=pico(banda(z,700,6500),1150,7,1.4); e=sum(np.exp(-np.maximum(0,t-d)/.0045)*(t>=d) for d in (0,.0105,.0205))+1.1*np.exp(-np.maximum(0,t-.031)/.062)*(t>=.031); return sala(satura(ancho(z*e[:,None],.55),1.8),.4,-15,7000,.002,.014,33,600)
@r(25,'CY',0,1.8,f=1.3)
def _(): a,b=chapa(1.9),chapa(1.9,.83); t=np.arange(len(a))/SR; z=pa(ruido(1.9,6),6000); e=(np.exp(-t/.55)*.7+.3*np.exp(-t/.05))[:,None]; return suma((pan(a,-.5)*e,0),(pan(b,.5)*e,-1),(nor(z)*e,-16),(pa(nor(mo(st(sp('elec_cymbal')))),2500),-18))
@r(26,'CB',540,.4,True)
def _(): s=.4; t=np.arange(n(s))/SR; x=banda(sierra(540,s,0,'cua')+.9*sierra(800,s,.3,'cua'),480,3400,1)*(np.exp(-t/.10)*.6+.5*np.exp(-t/.012)); return satura(x,1.5)
@r(27,'CLAVE',2490,.16)
def _(): s=.2; t=np.arange(n(s))/SR; x=seno(2490,s)*np.exp(-t/.030)+.30*seno(2490*1.58,s,.6)*np.exp(-t/.009)+.10*pa(ruido(s,27,False,False),4000)*np.exp(-t/.0012); return sala(satura(x*(1-np.exp(-t/.00025)),1.5),.25,-19,8000,.004,.01,37,600)
@r(28,'MARACA',0,.09,True)
def _(): s=.1; t=np.arange(n(s))/SR; z=banda(ruido(s,28,False,False),3400,8200,2); return pico(z,5200,7,1.6)*(np.exp(-((t-.009)/.0055)**2)*.55+np.exp(-np.maximum(0,t-.026)/.012)*(1-np.exp(-np.maximum(0,t-.024)/.0022)))
def congab(hz,s,tau): t=np.arange(n(s))/SR; x=seno(hz*(1+.12*np.exp(-t/.006)),s)*np.exp(-t/tau)*(1-np.exp(-t/.0006))+.25*seno(hz*2.4,s)*np.exp(-t/.018)+.12*pa(ruido(s,int(hz),False,False),1500)*np.exp(-t/.0035); return satura(x,1.7,.05)
@r(29,'LC',171,.6,True)
def _(): return congab(171,.6,.15)
@r(30,'MC',257,.5,True)
def _(): return congab(257,.5,.12)
@r(31,'HC',389,.4,True)
def _(): return congab(389,.4,.09)
#  ---------------------------------------------------------------- C, las texturas
@r(32,'VINYL',0,3.0,f=.35,ini=False)
def _(): x=ancho(sp('vinyl_hiss')[n(1.0):n(4.4)],.45); x=pa(x,140); x=rep(x,3500,5); return sube(x,.12)
@r(33,'HISS',0,3.0,f=.4,ini=False)
def _(): z=ruido(3.1,5,True); x=ancho(rep(pa(z,500),5000,5),.55); return sube(pb(x,14000),.2)
@r(34,'RISER',0,4.0,f=.02,ini=False)
def _():
    a=nor(fm('riser-4s-strong')); s=4.18; t=np.arange(n(s))/SR; f=110*2**(2*(t/4)**1.6); z=sum(pan(sierra(f*2**(c/1200),s,q),p) for c,q,p in [(-9,.1,-.7),(7,.4,.7),(0,.7,0)])
    fc=300+7000*(t/4)**2.4; z=np.stack([escalera(z[:,c]/3,fc,.25,1.2) for c in range(2)],1)*((t/4)**1.8)[:,None]*(t<3.99)[:,None]; w=nor(fm('reverse-whoosh-long-strong'))
    return sala(suma((a,0),(nor(z),-8),(w,-6,3.98-1.19)),.7,-16,8000,.0,.02,41,400)
@r(35,'FALL',0,2.6,f=1.2)
def _(): a=nor(fm('faller-2s-strong')); b=nor(fm('digital-power-down')); return sala(suma((a,0),(b,-9)),1.2,-13,6000,.01,.02,43,300)
@r(36,'IMPACT',0,3.0,f=1.8)
def _(): a,b,c,d=nor(fm('cinematic-slam-massive')),nor(fm('cinematic-metal-massive')),bat(49,1.0,1),nor(fm('impact-deep-hard')); x=suma((a,0),(b,-4),(pa(c,1200),-10),(d,-3)); x=pico(x,2500,3); return sala(satura(x,1.6),1.6,-13,5000,.01,.025,45,250)
@r(37,'CLICK',0,.12)
def _(): return sala(nor(fm('click-snap-firm')),.15,-20,9000,.0,.006,47,600)
@r(38,'STATIC',0,.6)
def _(): return suma((pan(nor(fm('digital-static')),-.4),0),(pan(nor(fm('digital-static')),.4),0,.013))
@r(39,'WIND',0,3.0,f=1.0,ini=False)
def _():
    z=ruido(3.2,39,True); t=np.arange(len(z))/SR; o=0
    for c,b,v,q in ((420,.0,.31,.0),(900,1.1,.47,.8),(1900,2.3,.38,1.7)): o=o+banda(z,c*.75,c*1.35,2)*(.55+.45*np.sin(2*np.pi*v*t+b)[:,None]*np.array([1,.6]))*(c/420)**-.25
    return sube(suma((ancho(nor(o),.55),0),(nor(fm('whoosh-slow-hard')),-9,.7)),.5)
@r(40,'THUMP',0,.7,True)
def _(): g=nor(mo(alinea(lee(glob.glob(D+'mc-*/package/VSCO-2-CE/VSCO 1 Percussion/drums/bass/bdrum_fff_1.wav')[0])))); return satura(mo(suma((nor(fm('impact-deep-hard')),0),(g,-3))),1.7,.05)
@r(41,'GLITCH',0,.5)
def _(): a,b=nor(fm('digital-corrupt')),nor(fm('digital-glitch-clear')); x=suma((pan(b,-.5),0),(pan(tono(b,-7),.5),-1,.115),(a[:n(.42)],-3,.03),(pan(tono(b,12),.2),-5,.26)); q=np.round(x*24)/24; return pa(rep(q*.4+x*.6,3000,4),150)
@r(42,'SCRAPE',0,.3)
def _(): return sala(pa(nor(sp('vinyl_scratch')),160),.25,-17,7000,.0,.01,49,400)
@r(43,'BOOM',0,3.0,True,f=1.6)
def _(): x=mo(suma((nor(mo(st(fm('cinematic-drum-massive')))),0),(nor(mo(st(fm('bass-sub-drop-long')))),-5))); return satura(x,1.8,.06)
@r(44,'TICK',0,.05,True)
def _(): return nor(mo(st(fm('click-tap-firm'))))
@r(45,'SWELL',0,2.45,f=.03,ini=False)
def _(): a=pa(bat(49,1.0,0,.7),350)[:n(2.45)][::-1]; b=pa(bat(49,1.0,2,.7),500)[:n(2.45)][::-1]; w=nor(fm('reverse-whoosh-long-strong')); x=suma((nor(a),0),(pan(nor(b),.3),-4),(w,-9,2.45-1.19)); return comp(x,-18,2,.01,.2)
@r(46,'CRACKL',0,2.0,f=.3,ini=False)
def _(): x=pa(ancho(sp('vinyl_hiss')[n(4.6):n(6.9)],.5),1500); return sube(golpe(x,4),.05)
@r(47,'DRONE',0,3.0,f=1.0,ini=False)
def _(): a=nor(st(sp('ambi_drone'))); b=nor(st(sp('ambi_haunted_hum')))[n(1):n(4.6)]; x=suma((ancho(a,.6),0),(ancho(b,.7),-5)); return sube(sala(x,2.0,-10,4000,.02,.03,51,150),.35)
#  ---------------------------------------------------------------- D, los tonos
@r(48,'BASS',N(33),2.4,True,f=1.2)
def _():
    a=nor(afina(mo(st(ki('electric-bass',34,1,0))),55.,N(34))); s=2.6; t=np.arange(n(s))/SR; sub=seno(55.,s)*np.exp(-t/1.1)*(1-np.exp(-t/.012)); x=mo(suma((pa(a,45),0),(sub,-8)))
    x=pico(x,230,-2.5,.9); x=pico(x,850,3.5,.8); x=x+pb(pa(satura(x,5,.2),350),3400)*.28; x=satura(x,1.5,.1); return comp(x,-22,4,.01,.18)
@r(49,'SAW BS',N(38),2.0,False,f=.8)
def _():
    s=2.2; t=np.arange(n(s))/SR; f=N(38); fc=160+3400*np.exp(-t/.16)+500*np.exp(-t/.8); c=(sierra(f*2**(-3/1200),s,.2)+sierra(f*2**(3/1200),s,.55)+.5*sierra(f/2,s,0,'cua'))/2.5; m=escalera(c,fc,.42,1.7)
    l=escalera(sierra(f*2**(-11/1200),s,.1),fc*.9,.3,1.3); q=escalera(sierra(f*2**(12/1200),s,.8),fc*.9,.3,1.3); x=suma((m,0),(pa(pan(l,-.9),220),-7),(pa(pan(q,.9),220),-7)); e=np.exp(-t/1.6)*(1-np.exp(-t/.0015)); return satura(x*e[:,None],1.8,.12)
@r(50,'SUB BS',N(26),2.4,True,f=1.2)
def _(): s=2.4; t=np.arange(n(s))/SR; f=N(26); x=seno(f*(1+.9*np.exp(-t/.016)),s)*np.exp(-t/1.3)*(1-np.exp(-t/.002)); x=satura(x,2.6,.22); return mo(suma((x,0),(pb(pa(satura(x,8,.3),150),2200),-13)))
def corte(x,s,c=.07): t=np.arange(len(x))/SR; e=np.where(t<s,1.,np.exp(-(t-s)/c)); return x*(e if x.ndim==1 else e[:,None])
@r(51,'STAB',N(57),1.1,f=.6)
def _():
    T=lambda m,c: tb('trumpet/%s.mp3'%c[0],m,c[1]); B=lambda m,c: tb('trombone/%s.mp3'%c[0],m,c[1]); H=lambda m,c: tb('horn/%s.mp3'%c[0],m,c[1])
    x=suma((pan(T(81,('A5',81)),.25),-5),(pan(T(76,('D5',74)),.4),-2),(pan(T(72,('D5',74)),-.05),-2),(pan(B(57,('F3',53)),-.45),0),(pan(B(64,('F4',65)),-.25),-2),(pan(B(69,('F4',65)),-.6),-4),(pan(H(60,('C4',60)),.6),-3),(B(45,('As2',46)),-4))
    x=corte(x,.17,.05); x=pa(x,95); x=pico(x,2600,3); x=rep(x,6000,3); x=comp(satura(golpe(x,2),1.8),-20,3,.004,.1); return sala(x,.8,-11,6500,.008,.022,53,250)
@r(52,'CHORD',N(48),3.4,f=1.6)
def _(): return sala(electrico([(36,.62,0),(48,.6,0),(55,.72,-.6),(59,.78,.5),(62,.8,-.9),(64,.88,.9)],1.7),1.2,-16,5000,.012,.02,55,250)
@r(53,'MINOR',N(45),3.4,f=1.6)
def _():
    x=afina(st(sp('guit_em9')),N(45),N(40)); x=pa(x,75); x=pico(x,300,-2.5,.8); x=rep(x,3000,5); x=comp(x,-22,2.5,.01,.2); y=suma(*[(pan(nor(afina(ki('guitar',m),N(m))),p),g,d) for m,p,g,d in ((45,0,0,0),(52,-.3,-3,.012),(55,.3,-4,.022),(59,-.4,-4,.03),(64,.4,-3,.038))])
    return sala(suma((nor(x),0),(nor(y),-6)),1.3,-14,5500,.012,.02,57,250)
@r(54,'PAD',N(57),3.8,f=1.5)
def _():
    v=nor(cuerdas(57,.7,1.0))[:n(4.5)]; s=4.2; t=np.arange(n(s))/SR; z=sum(pan(sierra(N(57)*2**(d/1200),s,q),p) for d,q,p in [(-13,.1,-.9),(-5,.33,-.4),(4,.6,.4),(12,.85,.9)])/4
    z=np.stack([escalera(z[:,k]+.35*seno(N(45),s),500+1100*(1-np.exp(-t/.9)),.15,1.1) for k in range(2)],1); c=nor(st(afina(sp('ambi_choir'),N(69),N(75.5)))); x=suma((nor(z),0),(v,-4),(sube(cae(c,.9),.25),-13)); x=pico(pa(x,90),320,-2); return sala(sube(coro(x,.003,.35,.4),.18,.7),2.6,-8,5000,.02,.03,59,200)
@r(55,'BELL',N(76),3.0,f=1.8)
def _():
    s=3.6; t=np.arange(n(s))/SR; f=N(76); a=seno(f,s)*np.exp(-t/1.15)+.32*seno(f*3.99,s,.4)*np.exp(-t/.22)+.10*seno(f*9.9,s,1.)*np.exp(-t/.05); a*=1-np.exp(-t/.0007); g=tb('glockenspiel/G6.mp3',88,91); m=tb('marimba/C5.mp3',76,72)
    x=suma((nor(a),0),(g,-17),(cae(m,.12),-10)); x=tremolo(x,4.6,.2); return sala(coro(x,.0012,.5,.2),2.0,-11,6000,.015,.025,61,300)
@r(56,'PLUCK',N(69),1.8,f=1.0)
def _(): a=nor(afina(st(ki('guitar',69)),440.)); x=pico(a,240,1.5); x=pico(x,2600,3); x=rep(x,6000,3); x=satura(golpe(x,2),1.4,.06); x=cinta(x,.00022,.6); return sala(coro(x,.0010,.6,.2),1.1,-13,5500,.012,.02,63,300)
@r(57,'KEY',N(64),3.0,f=1.4)
def _(): e=electrico([(64,.85,0)],1.6,.15,5.0); p=nor(ancho(st(vertical(64)),.7)); p=pico(pa(p,180),2500,3); return sala(suma((nor(e),0),(p,-9)),1.0,-16,5000,.01,.02,65,300)
@r(58,'ORGAN',N(57),1.8,f=.3)
def _():
    s=2.0; t=np.arange(n(s))/SR; f=N(57); d=sum(g*seno(f*h*(1+.0004*np.sin(h*9)),s,h) for h,g in [(.5,.7),(1.5,.6),(1,1),(2,.8),(3,.5),(4,.35),(5,.12),(6,.2),(8,.22)]); d=d+.5*seno(f*3,s)*np.exp(-t/.16); cl=pa(ruido(.008,3,False,False),1500); d[:len(cl)]+=cl*.35
    x=satura(nor(d),1.9,.12); v=6.4; ag=pa(x,800,2); gr=x-ag; L=[]
    for q in (0,np.pi*.8):
        i=np.arange(len(x)); dl=(.0009+.00075*np.sin(2*np.pi*v*i/SR+q))*SR; h=np.interp(np.clip(i-dl,0,None),i,ag)*(1+.32*np.sin(2*np.pi*v*i/SR+q+1)); L.append(h+gr*(1+.12*np.sin(2*np.pi*v*.87*i/SR+q)))
    return sala(np.stack(L,1),.7,-15,5000,.008,.02,67,250)
@r(59,'BRASS',N(52),1.6,f=.5)
def _():
    t=nor(afina(vs('VSCO-2-CE/Brass/Tenor Trombone/sus/tenortbn_sus_F2_v3_1.wav')[:n(3)],N(52),N(53))); h=nor(afina(vs('VSCO-2-CE/Brass/F Horn/sus/MOHorn_sus_D2_v4_1.wav')[:n(3)],N(52),N(50))); u=nor(tono(t,0)); g=tb('trumpet/Ds4.mp3',64,63); b=nor(afina(vs('VSCO-2-CE/Brass/Tuba/sus/Tuba3_sus_F1_v3_rr1_Mid.wav')[:n(3)],N(40),N(41)))
    x=suma((pan(t,-.4),0),(pan(h,.45),-2),(pan(tono(t,.09),.2),-4,.011),(pan(g,.1),-7),(b,-7)); x=pico(pa(x,75),2200,3.5); x=rep(x,5500,3); return sala(comp(satura(x,1.6),-20,2.5,.01,.12),1.1,-12,5500,.012,.024,69,250)
@r(60,'STRING',N(60),3.8,f=1.4)
def _(): x=suma((cuerdas(60,.8,1.0),0),(cuerdas(72,1.0,0),-4)); v=nor(afina(ti('violas/C5.mp3'),N(60),N(72))); x=suma((x,0),(pan(v,.3),-10)); x=pa(x,150); x=rep(pico(x,350,-2),5000,4); return sala(sube(ancho(x,.8),.05),1.9,-11,6000,.018,.03,71,250)
@r(61,'FIFTH',N(45),2.4,f=1.2)
def _(): x=afina(st(sp('guit_e_fifths')),N(45),N(40)); y=satura(pa(mo(x),90),7,.1); y=pb(pico(y,700,-3),4800,4); y=suma((pan(y,-.7),0),(pan(tono(y,.06),.7),0,.011)); t=np.arange(len(x))/SR; b=seno(N(45),len(x)/SR)[:len(x)]*np.exp(-t/1.3)*(1-np.exp(-t/.004)); x=suma((nor(ancho(x,.8)),-3),(nor(y),0),(b,-5)); x=pico(pa(x,80),2400,3); return sala(comp(x,-18,3,.005,.15),.8,-15,5000,.01,.02,73,250)
@r(62,'LEAD',N(72),2.4,f=.7)
def _():
    s=2.6; t=np.arange(n(s))/SR; vb=1+.0055*np.sin(2*np.pi*5.2*t)*np.clip((t-.25)/.4,0,1); f=N(72)*vb*(1-.03*np.exp(-t/.012)); m=escalera((sierra(f*2**(-3/1200),s,.1)+.7*sierra(f*2**(4/1200),s,.5,'cua'))/1.7,1800+4200*np.exp(-t/.5),.28,1.5)
    a=[escalera(sierra(f*2**(d/1200),s,q),3800,.1,1.0) for d,q in ((-12,.3),(13,.8))]; x=suma((m,0),(pan(a[0],-.8),-8),(pan(a[1],.8),-8),(seno(f/2,s),-9)); e=(1-np.exp(-t/.004))*(.75+.25*np.exp(-t/.3)); x=satura(x*e[:,None],1.7,.12); return sala(coro(x,.0015,.5,.25),1.3,-14,5500,.015,.022,75,350)
@r(63,'ARP',N(67),1.0,f=.5)
def _():
    a=tb('harp/A4.mp3',67,69); b=tb('violinsPizz/Fs4.mp3',67,66); g=nor(ki('guitar',67)); s=1.0; t=np.arange(n(s))/SR; z=escalera((sierra(N(67),s,.2)+sierra(N(67)*2**(8/1200),s,.6))/2,300+4200*np.exp(-t/.06),.3,1.3)*np.exp(-t/.16)
    x=suma((a,0),(pan(b,.35),-6),(g,-5),(z,-6)); x=pico(pa(x,220),2400,3); return sala(coro(satura(golpe(x,2),1.4),.0012,.8,.25),.9,-13,6000,.01,.02,77,350)
