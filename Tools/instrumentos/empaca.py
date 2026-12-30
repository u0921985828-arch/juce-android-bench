"""python3 empaca.py <horneado>: los tonos que usa presets.py -> Source/inst/, GrabadosTabla.inc, SintesTabla.inc, CMakeLists.txt y Zati.jucer"""
import sys,os,re,json,shutil
from presets import P,SUELTOS
O=sys.argv[1]; REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')); I=REPO+'/Source/inst'; TB=REPO+'/Source/SintesTabla.inc'
t=open(TB).read(); fams=re.findall(r'\n    \{ "([^"]+)", f\w+,',t); usados=[]
tono={}
def usa(k):
    if k not in usados: usados.append(k)
    return usados.index(k)
F=lambda v,w=7,d=3:('%.*ff'%(d,v)).rjust(w+1)
for f in fams:
    a=t.index('\n    { "%s", f'%f); b=t.find('\n    { "',a+5); b=b if b>0 else len(t); blo=t[a:b]
    filas=list(re.finditer(r'\{ "([^"]+)",((?:\s*-?[\d.]+f,?)+)\s*\}',blo)); assert len(filas)==16,(f,len(filas)); out=blo
    for i,m in enumerate(filas):
        v=[float(x) for x in re.findall(r'(-?[\d.]+)f',m[2])]; nom=m[1]; k=SUELTOS.get((f,nom))
        if f in P: nom,k,*q=P[f][i]; v[:4]=q[:4]; v[7]=q[4]
        tono[(f,i)]=usa(k) if k else -1
        if f in P: out=out.replace(m[0],'{ %s'%('"%s",'%nom).ljust(13)+','.join(F(x) for x in v[:4])+', '+','.join(F(x,6,d) for x,d in ((v[4],4),(v[5],3),(v[6],3),(v[7],3))).strip()+',\n                        '+','.join(F(x,6) for x in v[8:]).strip()+' }',1)
    t=t[:a]+out+t[b:]
open(TB,'w').write(t)
shutil.rmtree(I,ignore_errors=True); os.makedirs(I); L=['//  La escribe Tools/instrumentos/empaca.py; no se toca a mano.\n','static constexpr ZonaOgg kZonasOgg[] =\n{\n']; T=[]; n=0
for k in usados:
    j=json.load(open(f'{O}/{k}.json')); shutil.copy(f'{O}/{k}.ogg',f'{I}/ins_{k}.ogg')
    T.append('    { "%s", %d, %d, %d, %s, kZonasOgg + %d },\n'%(k,j['can'],j['capas'],j['oct'],'true' if j['tipo']=='s' else 'false',n)); z=j['zonas']; n+=len(z)
    for i in range(0,len(z),9): L.append('    '+' '.join('{ %d, %d, %d },'%(q['off'],q['pre'],q['vuelta'] if j['tipo']=='s' else 0) for q in z[i:i+9])+('   // %s\n'%k if i==0 else '\n'))
L+=['};\n\nstatic constexpr TonoOgg kTonos[] =\n{\n']+T+['};\n\n//  De que tono sale cada preset, en el orden de `SintesTabla.inc`; -1 se sintetiza.\nstatic constexpr int kTonoDe[Sintes::kFamilias][Sintes::kPresets] =\n{\n']+['    { '+', '.join('%2d'%tono[(f,i)] for i in range(16))+' },   // %s\n'%f for f in fams]+['};\n']
open(REPO+'/Source/GrabadosTabla.inc','w').write(''.join(L))
fs=['ins_%s.ogg'%k for k in usados]
c=open(REPO+'/CMakeLists.txt').read(); c=re.sub(r'(    Source/inst/[^\n]*\n)+','',c); m=list(re.finditer(r'    Source/kit/[^\n]*\n',c))[-1]; c=c[:m.end()]+''.join('    Source/inst/%s\n'%f for f in fs)+c[m.end():]; open(REPO+'/CMakeLists.txt','w').write(c)
j=open(REPO+'/Zati.jucer').read(); j=re.sub(r'(      <FILE id="ins\w\w\w\w"[^\n]*\n)+','',j); m=list(re.finditer(r'      <FILE id="kit\d\d+"[^\n]*\n',j))[-1]; j=j[:m.end()]+''.join('      <FILE id="ins%s" name="ins_%s.ogg" compile="0" resource="1" file="Source/inst/ins_%s.ogg"/>\n'%(k,k,k) for k in usados)+j[m.end():]; open(REPO+'/Zati.jucer','w').write(j)
print(len(usados),'tonos',sum(os.path.getsize(I+'/'+f) for f in fs),'bytes; fuera:',sorted(set(x[:-5] for x in os.listdir(O) if x.endswith('.json'))-set(usados)))
