# Los ciento noventa y dos: 0..63 son los cuatro bancos con los que abre la app, 64..191 los ocho kits por estilos.
# $S/one/NN.wav -> Source/kit/kit_NN_nombre.ogg, la tabla de Fabrica.h, CMakeLists y Zati.jucer
import subprocess,sys,os,re,glob; S=sys.argv[1]; REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')); os.makedirs(S+'/enc',exist_ok=True)
from estilos import R
K=REPO+'/Source/kit'; os.makedirs(K,exist_ok=True); fs=[]
for i in sorted(R):
    nom=R[i][0]; f='kit_%02d_%s.ogg'%(i,nom.lower().replace(' ','_')); fs.append(f)
    if not os.path.exists(f'{S}/one/{i:02d}.wav'): assert os.path.exists(K+'/'+f),f; continue   # no se ha vuelto a hornear: se queda el que hay
    subprocess.run(['ffmpeg','-v','error','-y','-i',f'{S}/one/{i:02d}.wav','-c:a','pcm_s24le','-f','wav',f'{S}/enc/t.wav'],check=True); subprocess.run(['oggenc','-Q','-q','8','--serial',str(i+1),'-o',f'{K}/{f}',f'{S}/enc/t.wav'],check=True,stderr=subprocess.DEVNULL)
print(sum(os.path.getsize(K+'/'+f) for f in fs),'bytes')
filas=[]
for i in range(0,len(R),2):
    filas.append('    '+' '.join('{ "%s",%s %7.2ff, %4.2ff },'%(R[j][0],' '*(8-len(R[j][0])),R[j][1],R[j][2]) for j in (i,i+1))+('\n' if i%16==14 and i<len(R)-2 else ''))
open(S+'/tabla.txt','w').write('\n'.join(filas)+'\n')
c=open(REPO+'/CMakeLists.txt').read(); c=re.sub(r'(    Source/kit/[^\n]*\n)+','',c); c=c.replace('    Source/texturas/laca.png\n','    Source/texturas/laca.png\n'+''.join('    Source/kit/%s\n'%f for f in fs),1); open(REPO+'/CMakeLists.txt','w').write(c)
j=open(REPO+'/Zati.jucer').read(); j=re.sub(r'(      <FILE id="kit\d\d+"[^\n]*\n)+','',j); m=re.search(r'      <FILE id="texLac"[^\n]*\n',j); j=j[:m.end()]+''.join('      <FILE id="kit%02d" name="%s" compile="0" resource="1" file="Source/kit/%s"/>\n'%(i,f,f) for i,f in enumerate(fs))+j[m.end():]; open(REPO+'/Zati.jucer','w').write(j)
