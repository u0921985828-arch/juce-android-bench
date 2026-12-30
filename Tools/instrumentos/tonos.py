"""Los tonos: nombre -> (tipo, canales, capas, funcion(semitonos, capa) -> audio crudo afinado, extras)"""
from ins import *
T={}
def tono_(nom,tipo,can=2,capas=1,oct=0,**ex):
    def d(f): T[nom]=dict(tipo=tipo,can=can,capas=capas,oct=oct,f=f,**ex); return f
    return d
def de(nom,tipo,src,can=2,capas=1,oct=0,vs=(1.0,),pule=None,ks=None,hz1=None,rr=0,**ex):
    """tono sacado directamente de una coleccion"""
    box={}
    def f(s,c):
        if 's' not in box: box['s']=src()
        k={} if ks is None else dict(ks=ks); x=traida(box['s'],s,vs[min(c,len(vs)-1)],rr,oct,hz1,**k); return pule(x,s) if pule else x
    T[nom]=dict(tipo=tipo,can=can,capas=capas,oct=oct,f=f,**ex)
eti=lambda q:440*2**((q-69)/12)
def vis(x,s): return sala(x,.32,-19,5000,tam=.009,sem=3)                 # el cuarto de una toma pegada al microfono
def bri(sh,f=1800,*pk):
    def h(x,s):
        x=rep(x,f,sh)
        for a,g,q in pk: x=pico(x,a,g,q)
        return x
    return h
# --- pianos
de('gran','d',lambda:Ki('piano'),2,2,vs=(1.0,0.0))
de('vert','d',lambda:Sf('1.26.0'),2,2,vs=(1.0,0.0))
de('honk','d',lambda:Sf('1.55.0'),2)
de('fmel','d',lambda:Sf('1.64.0','fm-piano-1-v100'),1)
de('fmbr','d',lambda:Sf('1.65.0'),1)
# --- organos
de('draw','s',lambda:Sf('1.60.0'),2)
de('perc','s',lambda:Sf('1.61.0'),2)
de('rock','s',lambda:Sf('1.62.0'),2)
de('tubo','s',lambda:Sf('1.59.0'),2,pre=(.6,.95))
# --- arco
V=lambda:vsco('Strings/Violin Section/susVib',2); C=lambda:vsco('Strings/Cello Section/susvib',2)
de('viol','s',V,2,pre=(.6,1.0),largo_=(1.2,1.9))
de('chel','s',C,2,pre=(.6,1.0),largo_=(1.2,1.9))
_b={}
def fu(k,f):
    if k not in _b: _b[k]=f()
    return _b[k]
def mezcla(partes,s,v=1.0,clava=False):
    """varias secciones a la vez, cada una con su sitio y su nivel; todas a la misma sonoridad antes de sumar"""
    o=[]
    for src,g,p,ret in partes:
        x=traida(src,s,v)
        if clava: a=altura(st(x)[n(.3):n(1.8)],HZ*2**(s/12)); x=tono(x,-a/100) if 3<abs(a)<45 else x      # cada uno a la nota antes de sumarse, o el grave se corre
        x=x/(lufs_ish(st(x)[n(.2):n(1.8)])+1e-9)*.05; o.append((pan(st(x),p),g,ret))
    return suma(*o)
@tono_('orqu','s',pre=(.6,1.0),largo_=(1.2,1.9))
def _(s,c):
    ce=fu('ce',C); vi=fu('vi',V); ba=fu('ba',lambda:tiny('basses')); va=fu('va',lambda:tiny('violas'))
    if s<=-18: q=[(ba,0,.15,0),(ce,-3,-.2,.004)]
    elif s<=-6: q=[(ce,0,.2,0),(ba,-7,.35,0),(va,-5,-.25,.006)]
    elif s<=6: q=[(ce,-1,.3,0),(va,-2,-.1,.004),(vi,-3,-.35,.008)]
    else: q=[(vi,0,-.25,0),(va,-3,.25,.005)]
    return sala(mezcla(q,s),1.1,-13,4500,pre=.008,tam=.02)
@tono_('vila','s',pre=(.6,1.0),largo_=(1.2,1.9))
def _(s,c): return vis(traida(fu('va',lambda:tiny('violas')) if s>=-2 else fu('cl',lambda:tiny('celli')),s),s)
@tono_('cont','s',pre=(.6,1.0),largo_=(1.2,1.9))
def _(s,c): return vis(traida(fu('ba',lambda:tiny('basses')) if s<=8 else fu('cl',lambda:tiny('celli')),s),s)
@tono_('pizz','d')
def _(s,c): return sala(traida(fu('pb',lambda:tiny('celliPizz')) if s<=6 else fu('pv',lambda:tiny('violinsPizz')),s),.9,-15,4800,pre=.008,tam=.018)
de('sint','s',lambda:Sf('1.72.0'),2,pre=(.6,1.0),largo_=(1.2,1.9))
# --- metales
de('trom','s',lambda:tiny('trumpet'),1)
de('hoor','s',lambda:vsco('Brass/F Horn/sus',2),2)
de('tbon','s',lambda:vsco('Brass/Tenor Trombone/sus',2),2)
@tono_('secc','s')
def _(s,c):
    tp=fu('tp',lambda:tiny('trumpet')); tb=fu('tb',lambda:vsco('Brass/Tenor Trombone/sus',2)); ho=fu('ho',lambda:vsco('Brass/F Horn/sus',2)); tu=fu('tu',lambda:vsco('Brass/Tuba/sus',2))
    if s<=-12: q=[(tu,-2,.1,0),(tb,0,-.2,.003)]
    elif s<=0: q=[(tb,0,.3,0),(ho,-3,-.4,.006),(tu,-8,0,0)]
    else: q=[(tp,0,-.3,0),(tb,-3,.35,.004),(ho,-6,0,.008)]
    return sala(mezcla(q,s,clava=True),.6,-17,5500,pre=.006,tam=.015)
de('mets','s',lambda:Sf('1.70.0'),2)
# --- soplo
de('flau','s',lambda:Ki('flute'),1)
de('reco','s',lambda:Sf('1.46.0','recorder-n1'),1)
de('ocar','s',lambda:Sf('1.52.0'),1)
de('beix','s',lambda:Sf('1.20261229.2811'),1)
de('clar','s',lambda:Sf('1.42.0'),1)
de('saxo','s',lambda:Sf('1.43.0'),1)
de('oboe','s',lambda:tiny('oboe'),1)
de('fago','s',lambda:tiny('bassoon'),1)
de('gait','s',lambda:Sf('1.53.0'),1)
# --- pulsada
de('nylo','d',lambda:Sf('1.40.0'),1,pule=bri(5,1300,(2600,3,.9),(220,-2,.8)))
class Rec:                                                                 # unas notas si y otras no, o rotuladas una octava aparte
    def __init__(s,o,ok=lambda q:True,sub=0): s.o=o; s.ok=ok; s.sub=sub
    def notas(s): return [q+s.sub for q in s.o.notas() if s.ok(q)]
    def toma(s,q,v=1.,rr=0): return s.o.toma(q-s.sub,v,rr)
de('ukel','d',lambda:Rec(Sf('1.47.0'),lambda q:q>=60),1,pule=bri(4,1800))
de('koto','d',lambda:Sf('1.20261229.2802'),1)
de('bajo','d',lambda:Sf('1.44.0'),1,pule=bri(5,900,(2400,4,.9)))
de('arpa','d',lambda:Sf('1.41.0'),1,pule=bri(3,2200))
de('cita','d',lambda:Ki('zither'),2)
de('khim','d',lambda:Sf('1.20261229.2750'),1)
# --- laminas y campanas
de('mari','d',lambda:tiny('marimba'),1,ks=(1,))
de('xilo','d',lambda:Rec(Sf('1.49.0'),sub=12),1,oct=1,ks=(1,))
de('kali','d',lambda:Sf('1.48.0'),1,ks=(1,),pule=bri(4,1500))
de('hang','d',lambda:Sf('1.54.0'),2,ks=(1,2))
de('tubu','d',lambda:Sf('1.51.0'),1,ks=(2,3,4),hz1=eti)
de('gloc','d',lambda:tiny('glockenspiel'),1,oct=2,ks=(1,))
de('vaso','d',lambda:Sf('1.57.0'),1,oct=1,ks=(1,))
de('cris','d',lambda:Sf('1.82.0'),2)
# --- colchones, voces y solistas de sintetizador
P=dict(pre=(.65,1.1),largo_=(1.3,2.0))
de('barr','s',lambda:Sf('1.80.0'),2,**P)
de('frot','s',lambda:Sf('1.79.0'),2,**P)
de('nuev','s',lambda:Sf('1.77.0'),2,**P)
_nuev=T['nuev']['f']; T['nuev']['f']=lambda s,c:plancha(_nuev(s,c))   # el cristal de encima se apagaba bajo el colchon
de('cine','s',lambda:Sf('1.81.0'),2,**P)
de('corp','s',lambda:Sf('1.78.0'),2,**P)
de('cuad','s',lambda:Sf('1.74.0'),2)
de('cali','s',lambda:Sf('1.75.0'),2)
de('quin','s',lambda:Sf('1.76.0'),2)
# --- bajos
de('late','s',lambda:Sf('1.66.0'),1)
de('bsin','s',lambda:Sf('1.67.0'),1)
de('bfme','s',lambda:Sf('1.68.0'),1)
de('puab','d',lambda:Sf('1.45.0'),1,pule=bri(3,1500))
