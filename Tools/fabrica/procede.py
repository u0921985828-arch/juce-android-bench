"""python3 Tools/fabrica/procede.py <carpeta>: apunta que ficheros abre cada receta y escribe PROCEDENCIA.md."""
import re,sys; sys.dont_write_bytecode=True; import fuentes; from estilos import *; import estilos
S=sys.argv[1]; doc=open(S+'/deb/x-sonic/usr/share/doc/sonic-pi-samples/copyright').read()
autor={}
for par in doc.split('\n\n'):
    for f in re.findall(r'(\w+)\.flac',par): autor[f]=par
usa=[]
def esp(nom,fn):
    g=getattr(fuentes,nom)
    def w(*a,**k):
        usa.append((nom,)+tuple(str(z) for z in a[:3])); return g(*a,**k)
    return w
for q in ('sp','fm','vs','ki','ti','lee'):
    w=esp(q,None)
    for m in list(sys.modules.values()):
        if getattr(m,'__name__','') in ('afin','recetas','estilos') and hasattr(m,q): setattr(m,q,w)
#  Y las tres puertas de los kits por estilos: un tono de los instrumentos, la percusion del mundo y la de sintetizador.
def puerta(nom):
    g=getattr(estilos,nom)
    def w(*a,**k):
        v=len(usa); y=g(*a,**k); del usa[v:]; usa.append((nom,str(a[0]))); return y
    setattr(estilos,nom,w)
for q in ('gr','mu','sy'): puerta(q)
o={}
for i in sorted(R): usa.clear(); R[i][5](); o[i]=(R[i][0],sorted(set(usa)))

import os
PAQ={'ki:acoustic-drums':'V','ki:electric-bass':'K','ki:guitar':'F','fm':'W','ti':'T','vs':'S','lee':'S'}
PERC={48:'bongo alto',49:'bongo, palma',50:'bongo bajo',51:'conga seca',52:'conga',53:'tumba',59:'claves',60:'castanuela',68:'pandereta',69:'darbuka, dum',70:'darbuka, tak',71:'darbuka, pa'}
def corto(u):
    q,a=u[0],u[1:]
    if q=='gr': return 'tono `ins_%s` (I)'%a[0]
    if q=='mu': k=int(a[0]); return '%s (M)'%PERC.get(k,'huevo y maracas' if k<59 else 'cajon')
    if q=='sy': return 'nota %s (P)'%a[0]
    if q=='sp':
        p=autor[a[0]]; c=re.search(r'Copyright: *\d* *(.*)',p)[1]; s=re.search(r'Source: *(\S+)',p)[1]; assert 'CC0' in p,a
        return '[%s](%s) de %s'%(a[0],s,c)
    k=PAQ.get(q+':'+a[0]) or PAQ[q]; n=a[0]
    if q=='ki': n='nota %s'%a[1]
    if q in ('vs','lee','ti'): n=a[0].split('/package/')[-1].replace('VSCO-2-CE/','')
    return '%s (%s)'%(n,k)
f=['# De donde sale cada sonido de fabrica','',
'Los %d sonidos de `Source/kit` son **grabaciones en dominio publico (CC0 1.0)** y **sintesis propia**, mezcladas y'%len(o),
'acabadas con las recetas de esta carpeta (`recetas.py` y `estilos.py`). Ninguna otra licencia entra aqui, ni las que solo piden',
'citar al autor. El texto de la CC0 esta en `LICENSES/CC0-1.0.txt`. Citar no es obligatorio; se cita igual.','',
'| clave | coleccion | autores | de donde se bajo | licencia |','|---|---|---|---|---|',
'| **V** | Virtuosity Drums, github.com/sfzinstruments/virtuosity_drums | Versilian Studios y Karoryfer Samples | npm `@kition/resource-instruments-acoustic-drums` 1.0.0 | CC0 1.0 |',
'| **K** | Black And Blue Basses | Karoryfer Samples | npm `@kition/resource-instruments-electric-bass` 1.0.0 | CC0 1.0 |',
'| **F** | Spanish Classical Guitar | FreePats | npm `@kition/resource-instruments-guitar` 1.0.0 | CC0 1.0 |',
'| **S** | VSCO 2 Community Edition y VCSL | Versilian Studios, Sam Gossner | npm `@minicut/music-samples-1` y `-2` 1.0.0 | CC0 1.0 |',
'| **T** | Tiny Orchestra, extractos de VSCO 2 CE | Versilian Studios | npm `tiny-orchestra` 0.2.0 | CC0 1.0 |',
'| **W** | SFX Kit, github.com/wyzowl/sfx-kit | Wyzowl | npm `@fastmotion/sfx` 0.7.0 | CC0 1.0 |',
'| **M** | World Percussion | FreePats: Xavimart, Gonzalo, Roberto; y Versilian Studios | npm `@sf1/soundfonts` 1.56.0 | CC0 1.0 |',
'| **P** | Synthesizer Percussion | FreePats: Roberto | npm `@sf1/soundfonts` 1.63.0 | CC0 1.0 |',
'| **I** | los tonos de los instrumentos de la app | el que se nombra alli | `Tools/instrumentos/PROCEDENCIA.md` | CC0 1.0 y sintesis propia |',
'| enlace | freesound.org, uno a uno | el que se nombra | Debian/Ubuntu `sonic-pi-samples` 3.2.2, con la ficha de cada fichero en su `copyright` | CC0 1.0 |','',
'| pad | sonido | grabaciones que lleva | lo demas |','|---|---|---|---|']
BANCOS=['A','B','C','D','TRAP','HOUSE','TECHNO','LOFI','BOOM BAP','DRUM AND BASS','DEMBOW','MUNDO']
for i,(nom,u) in o.items(): f.append('| %s %d | %s | %s | %s |'%(BANCOS[i//16],i%16+1,nom,'; '.join(dict.fromkeys(corto(x) for x in u)) or 'ninguna','sintesis y sala propias' if not u else 'sala y mezcla propias'))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'PROCEDENCIA.md'),'w',encoding='utf-8').write('\n'.join(f)+'\n')
