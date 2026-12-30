"""python3 Tools/instrumentos/procede.py: con las colecciones en $FUENTES, apunta de cual abre cada tono y escribe PROCEDENCIA.md."""
import html,os,re,sys; sys.dont_write_bytecode=True
import ins; usa=[]
_sf,_ki=ins.Sf.__init__,ins.Ki.__init__
def sf(s,ver,inst=None): usa.append(('sf',ver)); _sf(s,ver,inst)
def ki(s,inst): usa.append(('ki',inst)); _ki(s,inst)
ins.Sf.__init__,ins.Ki.__init__=sf,ki; _t,_v=ins.tiny,ins.vsco
def tiny(k): usa.append(('ti',k)); return _t(k)
def vsco(r,oct=1): usa.append(('vs',r)); return _v(r,oct)
ins.tiny,ins.vsco=tiny,vsco
import tonos,modelos
AQ=os.path.dirname(os.path.abspath(__file__)); D=ins.D
tab=open(AQ+'/../../Source/GrabadosTabla.inc').read(); van=re.findall(r'\{ "(\w+)", \d',tab)
def ficha(ver):
    t=open(f'{D}/sf/{ver}/package/README.md').read(); t=html.unescape(t); m=re.search(r'\n\n(.+?) by (.+?): ',t); assert 'CC0 1.0 Universal' in open(f'{D}/sf/{ver}/package/LICENSE').read() and re.search(r'## License\s+CC0-1\.0',t),ver
    return m[1],m[2]
f=[]
for k in van:
    for c in (tonos._b,): c.clear()
    usa.clear(); propio=k not in tonos.T or tonos.T[k]['f'].__module__=='modelos'
    if not propio: [tonos.T[k]['f'](s,0) for s in ins.RAICES]
    q=[]
    for a,b in sorted(set(usa)):
        if a=='sf': n,au=ficha(b); q.append(f'{n}, de {au} (sf1 {b})')
        else: q.append({'ki':f'{b} (Q)','ti':f'{b} (T)','vs':f'{b} (S)'}[a])
    f.append(f"| `ins_{k}.ogg` | {'; '.join(q) or 'ninguna'} | {'sala, afinado y mezcla propios' if q else 'modelo propio: `modelos.py`'} |")
open(AQ+'/PROCEDENCIA.md','w',encoding='utf-8').write('''# De donde sale cada tono de los instrumentos

Los %d tonos de `Source/inst` son **grabaciones en dominio publico (CC0 1.0)** y **sintesis propia**. Ninguna otra
licencia entra aqui, ni las que solo piden citar al autor. El texto de la CC0 esta en `LICENSES/CC0-1.0.txt`. Citar no
es obligatorio; se cita igual. Lo escribe `procede.py` mirando que abre cada receta.

| clave | coleccion | autores | de donde se bajo | licencia |
|---|---|---|---|---|
| **sf1** | registro sf1, github.com/sf1-registry/soundfonts | el que se nombra en cada fila | npm `@sf1/soundfonts`, la version de cada fila | CC0 1.0, en el `LICENSE` de cada una |
| **Q** | VCSL y VSCO 2 CE | Versilian Studios, Sam Gossner y quienes aportan a VCSL | npm `@kition/resource-instruments-piano`, `-flute` y `-zither` 1.0.0 | CC0 1.0 |
| **S** | VSCO 2 Community Edition | Versilian Studios, Sam Gossner | npm `@minicut/music-samples-1` y `-2` 1.0.0 | CC0 1.0 |
| **T** | Tiny Orchestra, extractos de VSCO 2 CE | Versilian Studios | npm `tiny-orchestra` 0.2.0 | CC0 1.0 |

| tono | grabaciones que lleva | lo demas |
|---|---|---|
'''%len(van)+'\n'.join(f)+'\n')
