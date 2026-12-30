"""Los ficheros CC0 de los que sale la fabrica. Donde se bajan lo dice PROCEDENCIA.md; aqui van en <carpeta>/deb/."""
from dsp import *
import sys,glob
S=sys.argv[1]; D=S+'/deb/'
def lee(p): return np.frombuffer(subprocess.run(['ffmpeg','-v','error','-i',p,'-f','f32le','-ac','2','-ar','48000','-'],capture_output=True).stdout,np.float32).reshape(-1,2).astype(float)
_sp=glob.glob(D+'x-sonic/**/bd_haus.flac',recursive=True)[0].rsplit('/',1)[0]
def sp(k): x=lee(f'{_sp}/{k}.flac'); return alinea(mo(x) if np.abs(x[:,0]-x[:,1]).max()<1e-5 else x)
def fm(k): x=lee(glob.glob(D+f'np-fm/package/sounds/*/{k}.flac')[0]); return alinea(mo(x) if np.abs(x[:,0]-x[:,1]).max()<1e-5 else x)
def vs(p): return alinea(lee(glob.glob(D+'mc-*/package/'+p)[0]))
_k={}
def ki(inst,nota,vel=1.0,rr=0,tol=.02):
    """toma de los paquetes CC0 de Karoryfer/Versilian/FreePats"""
    if inst not in _k:
        b=glob.glob(D+f'np-ki-{inst}/package/instruments/*/')[0]; j=json.load(open(glob.glob(b+'*.json')[0])); _k[inst]=(lee(glob.glob(b+'*.opus')[0]),j['zones'])
    x,z=_k[inst]; q=min(z,key=lambda a:abs(a.get('pitch',a['root'])-nota)); p=q.get('pitch',q['root']); c=[a for a in z if a.get('pitch',a['root'])==p]; v=min((a['velocity'] for a in c),key=lambda a:abs(a-vel)); c=[a for a in c if a['velocity']==v]; a=c[rr%len(c)]
    y=x[a['start']:a['end']]; return y[:,0] if np.abs(y[:,0]-y[:,1]).max()<1e-4 else y
def ti(p): return alinea(mo(lee(glob.glob(D+'np-tiny/package/samples/'+p)[0])))
