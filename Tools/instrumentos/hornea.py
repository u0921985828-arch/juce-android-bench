"""python3 hornea.py [tono ...]: con las colecciones en $FUENTES, rinde cada tono, lo escribe en ogg en $SALIDA y dice como queda"""
import sys,os; from concurrent.futures import ProcessPoolExecutor
from ins import *; from tonos import T
import modelos
O=os.environ.get('SALIDA','horneado'); os.makedirs(O,exist_ok=True); Q=os.environ.get('Q','5')
AFINA=set('secc barr frot cine corp nuev voca vocu voce viol vila chel cont clar reco ocar beix'.split())   # los organos no: sus tiradores enganan a la medida
NOTA={'koto'}   # sus armonicos se van treinta centesimas arriba en lo agudo: se deja a medias entre ellos y el fundamental
def zona(a):
    nom,i,c=a; t=T[nom]; s=RAICES[i]; f=HZ*2**(s/12+t['oct'])
    try:
        x=np.nan_to_num(np.asarray(t['f'](s,c),float)); x=st(x) if t['can']==2 else mo(x)[:,None]; x=pa(x,max(18,min(f*.55,90)),2)
        if t['tipo']=='s':
            for _ in range(3):                                             # lo que sostiene se afina por la vuelta, que es lo que se queda sonando
                y,p,L,r=bucle(x,f,t.get('pre',(.35,.7)),t.get('largo_',(1.0,1.5)),t.get('plano',True)); y=y if t['can']==2 else y[:,:1]
                a=altura(y[p:],f) if nom in AFINA else 0.
                if abs(a)<3 or abs(a)>45: break
                x=tono(x,-a/100)
        else:
            if nom in NOTA: x=tono(x,-nota(x[n(.12):n(.9)],f)*.007)
            d=t.get('dur',DUR)[i]; y=largo(x,min(d,len(x)/SR),min(d*.45,len(x)/SR*.35)); p,L,r=len(y),0,1
        i0=n(.0015); y[:i0]*=np.linspace(0,1,i0)[:,None]
        g=.055*(2**.5 if t['can']==2 else 1)/(lufs_ish(y if t['can']==2 else y[:,0])+1e-9); y=y*g; pk=np.abs(y).max()
        X=np.abs(np.fft.rfft(mo(y)))**2; fr=np.fft.rfftfreq(len(y),1/SR); cen=np.exp((X*np.log(np.maximum(fr,20))).sum()/X.sum())
        return y,p,L,dict(r=r,pk=pk,cen=cen,c=1200*np.log2(f0(y,f,ks=(1,2,3))/f))
    except Exception as e: import traceback; return None,0,0,traceback.format_exc()[-300:]
def main():
    q=sys.argv[1:] or list(T)
    tareas=[(k,i,c) for k in q for c in range(T[k]['capas']) for i in range(9)]
    with ProcessPoolExecutor(4) as e: R=dict(zip(tareas,e.map(zona,tareas,chunksize=9)))
    tab={}
    for k in q:
        t=T[k]; zs=[]; fs=[]; off=0; inf=[]
        for c in range(t['capas']):
            for i in range(9):
                y,p,L,d=R[(k,i,c)]
                if y is None: print(k,i,c,d); break
                g=min(1,.9/d['pk']); y=y*g; zs.append(dict(off=off,pre=int(p),vuelta=int(L))); fs+= [y,np.zeros((96,y.shape[1]))]; off+=len(y)+96; inf.append(d)
        if len(zs)<9*t['capas']: continue
        x=np.concatenate(fs); wavfile.write(f'{O}/{k}.wav',SR,x.astype(np.float32)); subprocess.run(['ffmpeg','-v','error','-y','-i',f'{O}/{k}.wav','-c:a','pcm_s24le',f'{O}/{k}.24.wav'],check=True)
        subprocess.run(['oggenc','-Q','-q',str(t.get('q',Q)),'--serial',str(1+sum(map(ord,k))),'-o',f'{O}/{k}.ogg',f'{O}/{k}.24.wav'],check=True,stderr=subprocess.DEVNULL); os.remove(f'{O}/{k}.24.wav')
        json.dump(dict(can=t['can'],capas=t['capas'],oct=t['oct'],tipo=t['tipo'],zonas=zs,total=len(x)),open(f'{O}/{k}.json','w'))
        print(f"{k} {t['tipo']} {os.path.getsize(f'{O}/{k}.ogg')//1024:4d}K {len(x)/SR:5.1f}s "+' '.join('%.0f/%+.0f'%(a['cen'],a['c'])+('/%.2f'%a['r'] if t['tipo']=='s' else '') for a in inf),flush=True)
if __name__=='__main__': main()
