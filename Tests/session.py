#!/usr/bin/env python3
# ============================================================================
#  QUE LA SESION VUELVA ENTERA.
#
#  Las otras pruebas miran la cara y el motor. Esta mira lo unico que la
#  persona no puede recuperar si se pierde: los sonidos que tenia puestos.
#
#  Existe porque habia un pad que no volvia, y no volvia SIEMPRE el mismo -el
#  primero- y no siempre: cuatro arranques de cada cinco. Ninguna prueba podia
#  verlo, porque las dos mitades del banco miran una sola corrida y este es un
#  fallo de carrera entre dos hilos. La causa era que juce::File::createDirectory
#  se da por vencido cuando el mkdir devuelve EEXIST -o sea cuando OTRO hilo
#  acaba de crear ese mismo componente del camino-, asi que el hilo de sesion
#  se iba sin crear .sesion/samples mientras el de mensajes creaba .sesion. El
#  stream se abria con ENOENT, writeSample devolvia false, y nadie mira ese
#  false.
#
#  La prueba es de repeticion y no de una vez: se arranca N veces con una casa
#  limpia y se cuenta. Una sola corrida verde no dice nada de una carrera.
#
#      python3 Tests/session.py [veces]
# ============================================================================
import json, os, shutil, subprocess, sys, tempfile

#  LA PANTALLA QUE SE COMPRUEBA ES LA QUE SE USA: `PANTALLA` vive en
#  `kits.py`, al lado de `display_alive`, y quien arranca la app la escribe
#  en su entorno. Sin esta linea la comprobacion dice que si contra :99 y el
#  arranque se va sin ventana — el veredicto entero en rojo con la app
#  perfecta, que es lo que ya costo una tarde en `cpu.py` y otra en `instr.py`.
from kits import PANTALLA                                          # noqa: E402

ROOT = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
APP  = os.path.join (ROOT, "build", "Zati_artefacts", "Release", "Zati")
TMP  = os.path.join (ROOT, "build", ".session-test")

#  SESENTA Y CUATRO, no dieciseis. Desde que la app trae sonidos de fabrica
#  (Kits.h) el arranque llena los cuatro bancos, y ZATI_DEMO se limita a
#  reescribir el primero. Mejor para esta prueba: cuatro veces mas ficheros
#  escritos a la vez es cuatro veces mas probable pillar la carrera que la
#  motivo.
EXPECTED = 64
RUNS = int (sys.argv[1]) if len (sys.argv) > 1 else 8


def display_alive():
    d = PANTALLA
    try:
        return subprocess.run (["xdpyinfo", "-display", d], stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=10).returncode == 0
    except Exception:
        return False


SALIDAS = []                                          # con que acabo cada corrida: un -1 abajo sin esto no dice por que


def one (home, extra_env):
    env = dict (os.environ, HOME=home, ZATI_AUDIT="1", ZATI_SIZE="412x915",
                DISPLAY=PANTALLA)
    env.update (extra_env)
    out = subprocess.run ([APP], env=env, capture_output=True, timeout=180)
    SALIDAS.append (out.returncode)
    return out.stdout.decode ("utf8", "replace")


def proyecto():
    """GUARDAR UN PROYECTO Y VOLVER A ABRIRLO, que es lo que hace la persona.

    El fallo de los bancos altos clonados -la mascara de pasos era de 32 bits
    con 64 pads, asi que el pad 32 escribia el bit del pad 0- se arreglo en
    captureState/applyState, y la prueba que lo cubria pasaba por el
    autoguardado de SESION, que es otro camino. Si el arreglo se hubiera caido
    solo en el del proyecto, la prueba habria seguido en verde y la persona
    habria seguido viendo su banco A clonado en el C. Se mide el camino que se
    usa: un paso en el pad 0 de cada banco, guardar, vaciar, abrir."""
    #  CON SU PROPIO HOME, que es lo que le faltaba y por lo que esta
    #  comprobacion decia una cosa sola y otra en el banco entero. Sin el, la
    #  app abre la SESION que dejara la corrida anterior -las ocho de arriba
    #  escriben en la suya, y cualquier otra prueba en la de la maquina- asi
    #  que los pads de ese proyecto se suman a los cuatro que esta prueba pone:
    #  medido, `paso0` salia [0, 2, 6, 16, 32, 48] en el banco y [0, 16, 32, 48]
    #  corriendo sola. Un veredicto que depende de lo que dejara el de antes no
    #  es un veredicto, que es exactamente lo que ya costo una tarde con el
    #  troceado de `saveProject`.
    casa = tempfile.mkdtemp (prefix="zati-proy-")
    env = dict (os.environ)
    env.update ({"HOME": casa,
                 "XDG_DATA_HOME": os.path.join (casa, ".local", "share"),
                 "ZATI_AUDIT": "1", "ZATI_SIZE": "412x915", "ZATI_LANG": "es",
                 "ZATI_PROJ": "1"})
    try:
        out = subprocess.run ([APP], env=env, capture_output=True, text=True,
                              timeout=300).stdout
    except subprocess.TimeoutExpired:
        return None
    finally:
        shutil.rmtree (casa, ignore_errors=True)
    #  DOS lineas y cada una con su clave. La segunda -lo disperso- se llamaba
    #  tambien "proyecto" y esta funcion devolvia la primera que encontrara: la
    #  del acorde, que no lleva paso0, asi que el banco anunciaba que se perdian
    #  los bancos altos mientras la app los devolvia perfectos. La prueba mintio
    #  antes de acertar, otra vez.
    filas = {}
    for linea in out.splitlines():
        linea = linea.strip()
        if not linea.startswith ('{'):
            continue
        try:
            d = json.loads (linea)
        except Exception:
            continue
        if "paso0" in d:  filas["pasos"] = d
        if "disperso" in d: filas["disperso"] = d
        if "clips" in d: filas["clips"] = d
        if "viejo" in d: filas["viejo"] = d
    return filas or None


#  CUANTOS COMPASES CON ALGO TRAE CADA FICHERO CONGELADO, Y QUE BLOQUES.
#
#  Sin <song> la cancion queda VACIA -con el fallo, abrir un proyecto sin linea
#  de tiempo dejaba sonando el arreglo del que estuviera abierto-, asi que los
#  cinco que no la traen piden 0. El `02` trae una cabeza suelta y el `07` es
#  el unico que ejercita la conversion entera.
CANCION = {"02": 1, "07": 5}


def bloquesDe(nombre, pc):
    """LOS BLOQUES QUE TIENE QUE DEVOLVER CADA FICHERO, en pasos.

    Derivados de `pc` -los pasos que mide un compas- y no escritos a mano: el
    modelo viejo contaba COMPASES y el de hoy cuenta PASOS, asi que la
    traduccion es `compas * pc` y repetir aqui un 16 la ataria al paso guardado
    que tuviera la app el dia que se escribio esto.

    El formato es el de `auditArrange`: [carril, banco, desdePaso, largo,
    offset, mudo].

    Del `07-cancion-vieja.xml`, que es el que trae las tres cosas:
      - `lane0` compas 0 vale 1 y los compases 1 y 2 valen `-1000` (la cola del
        modelo viejo), o sea el patron 0 ocupando TRES compases: un solo bloque
        de `3*pc` pasos y no tres de uno.
      - `lane0` compas 5 vale 2 -patron 1, un compas- y `bmudos` del carril 0
        es 32, o sea el bit 5: vuelve MUDO. El bit es del COMPAS y no del
        bloque, que es la traduccion que se puede equivocar de carril sin que
        nada falle.
      - `lane2` compas 4 vale -6, que es el golpe suelto del pad 5 -se guarda
        como -(pad+1)- y en el modelo de hoy sigue siendo un banco negativo.
    Y el `offset` es 0 en los tres: el modelo de celdas no podia empezar un
    bloque por la mitad de su patron, asi que nada de lo que venga de ayer
    puede volver con desfase.
    """
    if nombre.startswith ("02"):
        return [[0, 0, 0, pc, 0, 0]]
    if nombre.startswith ("07"):
        return [[0,  0, 0 * pc, 3 * pc, 0, 0],
                [0,  1, 5 * pc, 1 * pc, 0, 1],
                [2, -6, 4 * pc, 1 * pc, 0, 0]]
    return []


def viejos():
    """PROYECTOS DE OTRA EPOCA, abiertos con el binario de hoy.

    La regla esta escrita ocho veces en applyState -"lo que no esta en el
    fichero vale su defecto ANTIGUO y no el de hoy"- y no la comprobaba nadie:
    todos los caminos del banco guardan y leen con el mismo binario, asi que un
    defecto que cambie hoy se lleva por delante los proyectos de ayer sin que
    nada falle.

    Los cuatro ficheros viven en Tests/proyectos y son texto plano a proposito:
    congelados, no generados, porque generarlos con la app de hoy seria volver
    a medir la app de hoy contra si misma.

    Y la app pone ANTES un proyecto "de ayer" con todo movido -ganancia 0.2,
    pan 0.9, corte 300, reves, envios 0.75 y una cancion escrita- que es lo
    unico que separa "puso el defecto" de "no habia nada que heredar".
    """
    casa = tempfile.mkdtemp (prefix="zati-viejo-")
    try:
        env = dict (os.environ)
        env.update ({"HOME": casa, "XDG_DATA_HOME": os.path.join (casa, ".local", "share"),
                     "ZATI_AUDIT": "1", "ZATI_SIZE": "412x915", "ZATI_LANG": "es",
                     "ZATI_VIEJO": os.path.join (ROOT, "Tests", "proyectos")})
        out = subprocess.run ([APP], env=env, capture_output=True, text=True,
                              timeout=300).stdout
    except subprocess.TimeoutExpired:
        return None
    finally:
        shutil.rmtree (casa, ignore_errors=True)

    filas = {}
    for linea in out.splitlines():
        linea = linea.strip()
        if not linea.startswith ('{'):
            continue
        try:
            d = json.loads (linea)
        except Exception:
            continue
        if "viejo" in d:
            filas[d["viejo"]] = d
        #  Y LOS PADS DE INSTRUMENTO, en su propia lista. Van por fichero y no
        #  por pad porque el dia que otro congelado traiga uno la regla no
        #  tiene que cambiar.
        if "instviejo" in d:
            filas.setdefault ("@inst", []).append (d)
    return filas or None


def main():
    if not os.path.exists (APP):
        sys.exit ("no hay binario: compila primero (cmake --build build)")
    if not display_alive():
        sys.exit ("la pantalla virtual no responde:  Xvfb :99 -screen 0 1920x1080x24 &")

    bad = 0
    for r in range (RUNS):
        home = os.path.join (TMP, "run%d" % r)
        shutil.rmtree (home, ignore_errors=True)
        os.makedirs (home, exist_ok=True)

        #  Primera corrida: se monta el kit y se cierra. Escribir la sesion es
        #  cosa del hilo de sesion, y el destructor le da hasta tres segundos.
        one (home, {"ZATI_DEMO": "1"})

        samples = os.path.join (home, "Music", "ZATI", ".sesion", "samples")
        wavs = sorted (f for f in os.listdir (samples)) if os.path.isdir (samples) else []
        #  Y que no quede ningun temporal a medias: si queda, un guardado se
        #  fue por el camino de error sin limpiar.
        leftovers = [f for f in wavs if not f.endswith (".wav")]
        wavs = [f for f in wavs if f.endswith (".wav")]
        estado = os.path.exists (os.path.join (home, "Music", "ZATI", ".sesion", "state.xml"))

        #  Segunda corrida sobre la misma casa: la que de verdad importa, que
        #  es si la app se encuentra a si misma al volver.
        back = one (home, {})
        #  DE LA CIFRA Y NO DE LA FRASE.
        #
        #  Esto buscaba un digito dentro de la linea de ESTADO, con tres ramas
        #  de idioma -«recuperada», «restored», «已恢复»- porque la frase esta
        #  traducida. El dia que a la frase se le quito la cifra -sobraba, la
        #  dice la banda de continuidad, y a 280 px no cabia- las ocho corridas
        #  pasaron a `recuperados=-1` sin que la sesion hubiera perdido nada.
        #
        #  Una medida que depende de como esta REDACTADO lo que mide no mide
        #  eso: mide la redaccion. La app publica ahora la cifra aparte.
        restored = -1
        for line in back.splitlines():
            if line.startswith ("sesion recuperados "):
                restored = int (line.split()[2])

        ok = (len (wavs) == EXPECTED and not leftovers and restored == EXPECTED)
        if not ok:
            bad += 1
            missing = sorted (set ("pad%02d.wav" % (i + 1) for i in range (EXPECTED)) - set (wavs))
            print ("FALLA corrida %d: %d/%d WAV%s%s  recuperados=%d  state.xml al cerrar: %s  salidas %s"
                   % (r + 1, len (wavs), EXPECTED,
                      "  faltan " + ",".join (missing) if missing else "",
                      "  sobran " + ",".join (leftovers) if leftovers else "",
                      restored, "si" if estado else "NO", SALIDAS[-2:]))
        else:
            print ("corrida %d: %d WAV, %d recuperados" % (r + 1, len (wavs), restored))

    #  ------------------------------------------------------------------
    #  Y QUE UN TROCEADO VUELVA SIENDO UN TROCEADO.
    #
    #  Lo de arriba cuenta ficheros y pads, y con eso un AUTO CHOP pasaba: los
    #  dieciseis trozos volvian y sonaban bien. Lo que no volvia era la
    #  RELACION. Un troceado son N pads apuntando al MISMO buffer, y el disco no
    #  guarda punteros: se escribia un WAV por pad, asi que al volver eran N
    #  buffers distintos con el mismo contenido. Seguia sonando igual y habia
    #  dejado de ser un troceado - la onda sin hermanos que ensenar, N copias
    #  del break en memoria y N en disco.
    #
    #  Se mide con las dos cifras que lo delatan: cuantos WAV deja en disco un
    #  troceado de ocho (ocho menos, no ocho mas) y de que pad dice la app que
    #  sale cada uno al volver.
    home = os.path.join (TMP, "chop")
    shutil.rmtree (home, ignore_errors=True)
    os.makedirs (home, exist_ok=True)

    SLICES = 8
    one (home, {"ZATI_DEMO": "1", "ZATI_CHOPGO": str (SLICES)})

    samples = os.path.join (home, "Music", "ZATI", ".sesion", "samples")
    wavs = [f for f in os.listdir (samples) if f.endswith (".wav")] if os.path.isdir (samples) else []

    back = one (home, {})
    fuentes = []
    for line in back.splitlines():
        if line.startswith ('{"fuentes"'):
            fuentes = json.loads (line)["fuentes"]

    #  Los ocho primeros del banco salen del pad 0; el resto de si mismos.
    esperado_wavs = EXPECTED - (SLICES - 1)
    compartidos = [i for i in range (1, SLICES)] if len (fuentes) == 64 else []
    bien_compartidos = all (fuentes[i] == 0 for i in compartidos) if compartidos else False
    bien_propios     = all (fuentes[i] == i for i in range (SLICES, EXPECTED)) if len (fuentes) == 64 else False

    chop_ok = (len (wavs) == esperado_wavs and bien_compartidos and bien_propios)
    print()
    print ("troceado en %d: %d WAV (esperados %d)   fuentes %s"
           % (SLICES, len (wavs), esperado_wavs,
              "correctas" if (bien_compartidos and bien_propios) else "PERDIDAS"))
    if not chop_ok:
        print ("   fuentes leidas:", fuentes[:SLICES + 2] if fuentes else "ninguna")

    #  ------------------------------------------------------------------
    #  Y QUE EL PATRON NO SE COPIE SOLO DE UN BANCO A OTRO.
    #
    #  Una secuencia escrita en el banco A volvia TAMBIEN en el banco C al
    #  reabrir el proyecto. No era una copia: el fichero guardaba la mascara de
    #  pasos en un int de 32 bits con `1 << p`, y con sesenta y cuatro pads
    #  desplazar mas de 32 se toma modulo 32 - o sea que el pad 32 escribia el
    #  bit del pad 0. Los pads 0..15 son el banco A y los 32..47 el banco C:
    #  compartian los mismos dieciseis bits.
    #
    #  Se mide con un paso en el pad 0 y otro en el 32 - uno de A y uno de C -
    #  y se comprueba que al volver estan ESOS DOS y ningun otro. Con el fallo
    #  puesto, los dos pads salen encendidos en los cuatro sitios.
    home = os.path.join (TMP, "pat")
    shutil.rmtree (home, ignore_errors=True)
    os.makedirs (home, exist_ok=True)

    one (home, {"ZATI_DEMO": "1", "ZATI_STEPS": "0,32"})
    back = one (home, {})
    puestos = []
    for line in back.splitlines():
        if line.startswith ('{"pasos"'):
            puestos = json.loads (line)["pasos"]

    pat_ok = sorted (puestos) == [0, 32]
    print()
    print ("patron entre bancos: pads con paso %s   %s"
           % (sorted (puestos) if puestos else "ninguno",
              "correcto" if pat_ok else "SE COPIA SOLO"))

    #  Y EL CAMINO DEL PROYECTO, que es otro. Lo de arriba pasa por el
    #  autoguardado de sesion; guardar un proyecto y volver a abrirlo es una
    #  llamada distinta, y el fallo de los bancos clonados vivia justo ahi.
    pr = proyecto() or {}
    pasos = pr.get ("pasos", {})
    proj_ok = pasos.get ("paso0") == [0, 16, 32, 48] and pasos.get ("paso5") == [48]
    print()
    print ("guardar proyecto y abrirlo: paso 0 en %s, paso 5 en %s   %s"
           % (pasos.get ("paso0", "?"), pasos.get ("paso5", "?"),
              "correcto" if proj_ok else "SE PIERDEN O SE CLONAN LOS BANCOS ALTOS"))

    #  Y LO QUE NO SE GUARDABA: acorde, empujon, bloqueo y largo. Cuatro cosas
    #  que la app sabia escribir y no sabia recordar - un acorde de cuatro notas
    #  volvia siendo una - y que hasta ahora solo se comprobaban a mano.
    d = pr.get ("disperso", {})
    #  La cuarta cifra es la SEPTIMA extra, la que vive en los bits altos de la
    #  celda de 64: con solo las dos bajas, un lector que recorte a 32 bits sale
    #  verde. Ver el volcado.
    disp_ok = (d.get ("nota") == 7 and d.get ("acorde") == [4, 12, -128, -5]
               and d.get ("empujon") == -25 and d.get ("bloqueo") == 33
               and d.get ("largo") == 9
               #  Y los otros cuatro bloqueos, que viven EMPAQUETADOS en un
               #  uint32: cuatro valores distintos entre si, porque con cuatro
               #  iguales un cruce de bytes pasaria desapercibido.
               and d.get ("plock") == [11, 22, 44, 88]
               #  Y LAS SEIS RANURAS DE LA FILA DE EFECTOS, que es lo ultimo
               #  que ha entrado en el fichero. El mapa que se escribe no es ni
               #  la identidad ni el vacio a proposito: con la fila en orden,
               #  «volvio» lo cumple igual un lector que no lee nada y deja el
               #  defecto puesto.
               and d.get ("ranuras") == [5, -1, 1, -1, -1, 2])
    print ("acorde, empujon, bloqueo y largo: nota %s acorde %s empujon %s bloqueo %s largo %s"
           " bloqueos %s ranuras %s   %s"
           % (d.get ("nota", "?"), d.get ("acorde", "?"), d.get ("empujon", "?"),
              d.get ("bloqueo", "?"), d.get ("largo", "?"), d.get ("plock", "?"),
              d.get ("ranuras", "?"),
              "correcto" if disp_ok else "NO VUELVEN"))

    #  ============ UN PROYECTO ESCRITO CON EL TOPE DE CUATRO ============
    #
    #  La de arriba mide una ida y vuelta CON LA MISMA COMPILACION: escribe con
    #  el formato de hoy y lo lee con el formato de hoy. Eso no mide
    #  compatibilidad, mide que el codigo es consistente consigo mismo, y le
    #  cuadra cualquier cambio de empaquetado. Le cuadro uno: subir el acorde de
    #  cuatro notas a ocho mudo los bits de presencia del 24..26 al 56..62, y
    #  los proyectos guardados con la version anterior pasaron a cargar SOLO LA
    #  TONICA -"tenia guardados unos acordes y se han cargado solo la nota
    #  tonica"- con estas 44 comprobaciones y el banco entero en verde.
    #
    #  Aqui la entrada la escribio la version VIEJA: la celda 0x070c0704, tres
    #  semitonos en los bytes bajos y su presencia en el 24, 25 y 26.
    #
    #  Los tres numeros van LITERALES y no leidos de ninguna constante del
    #  codigo: una prueba que lee la constante que juzga cambia de opinion a la
    #  vez que el fallo.
    #  `acorde4_ok` y no `viejo_ok`: ese nombre ya lo usa la regla de los
    #  proyectos de otra epoca, unas lineas mas abajo, y reusarlo lo habria
    #  pisado. El veredicto habria contestado por esta y no por aquella -o al
    #  reves- sin que nada fallara.
    v = pr.get ("viejo", {})
    acorde4_ok = v.get ("acorde") == [4, 7, 12]
    print ("un acorde guardado con el tope de cuatro: %s   %s"
           % (v.get ("acorde", "?"),
              "vuelve entero" if acorde4_ok else "SE PIERDEN LAS NOTAS DE MAS"))

    #  Y LOS CLIPS DE AUDIO DE LA LINEA DE TIEMPO, que es lo ultimo que ha
    #  entrado en el fichero de proyecto. Se escriben dos con valores distintos
    #  entre si -un cruce de campos dentro de la fila se lee en el numero-, se
    #  guarda, se BORRAN A MANO y se abre: si al volver siguen puestos no es
    #  que se hayan guardado, es que nadie los quito.
    #
    #  Con DOS cifras y no una, que es lo que separa las dos formas de
    #  escribirlo mal: las filas que vuelven al espejo Y las que tiene el
    #  MOTOR. Solo lo primero lo cumple una lista que se lee del XML y no se
    #  publica nunca -la linea de tiempo volveria dibujada y muda-, y solo lo
    #  segundo lo cumple un motor que se quedo con la tabla de antes de vaciar.
    c = pr.get ("clips", {})
    #  El septimo campo es el PASO dentro del compas, que se guarda al final de
    #  la fila para no correr los seis de antes: un proyecto escrito antes de
    #  que existiera trae seis y vuelve con el paso en cero. Los dos valen algo
    #  distinto de cero a proposito - con cero, un lector que lo ignorase
    #  entero pasaria igual.
    ESPERADAS = [[0, 1, 3, 100, 4800, 0.75, 5], [16, 2, 7, 250, 9600, 0.50, 11]]
    clip_ok = c.get ("filas") == ESPERADAS and c.get ("motor") == 2
    print ("clips de audio: %s   motor %s   %s"
           % (c.get ("filas", "?"), c.get ("motor", "?"),
              "correcto" if clip_ok else "NO VUELVEN"))

    shutil.rmtree (TMP, ignore_errors=True)

    #  --- Y LOS PROYECTOS DE OTRA EPOCA ------------------------------------
    vj = viejos()
    #  OCHO y no siete: el `08-instrumento-viejo.xml` es el unico congelado que
    #  trae pads de INSTRUMENTO, y sin el todo lo que el fichero de proyecto
    #  sabe de uno -a que preset apunta y con que numeros se movio- se media
    #  escribiendo y leyendo con el mismo binario.
    #  La clave `@inst` no es un fichero: es la lista de pads de instrumento de
    #  todos ellos, y se cuenta aparte.
    #  Y NUEVE y no ocho: el `09-mesa-vieja.xml` es el unico guardado cuando la
    #  reverb y el delay eran UNO para toda la mesa, y se juzga aparte -abajo-
    #  porque no trae nada de lo que los ocho comparten.
    ficheros = {k: v for k, v in (vj or {}).items() if not k.startswith ("@")}
    #  Y DIEZ: el `10-treinta-tipos.xml` lo guardo la version de 30 efectos (filas de `fxp` de 240) y con 33 tipos
    #  la app se caia al abrirlo (analogico#). Con que abra y vuelva su fila basta: se cuenta y no se juzga aparte.
    #  Y ONCE: el `11-treintaitres-tipos.xml` es la fila de 264 (33 x 8) abierta con 39 tipos (sampling#): el PRE del
    #  canal 0 vuelve con el 0.77 que trae y SMP y GLU, que no trae, con su defecto. Esa si se juzga: ver `tipos33`.
    #  Y DOCE: el `12-ocho-mandos.xml` es la fila de 312 (39 x 8) abierta con
    #  nueve parametros por tipo (modulacion#). Cada numero DICE SU SITIO
    #  -(fx*8+par)/1000-, asi que si el lector se equivoca de anchura las tres
    #  cifras que ya se miran cantan a la vez: ver `ocho8`.
    viejo_ok = vj is not None and len (ficheros) == 12
    t33 = (vj or {}).get ("11-treintaitres-tipos", {})
    tipos33 = (abs (t33.get ("pre0", -1) - 0.77) < 1e-3 and abs (t33.get ("smp0", -1) - 26040.0) < 0.5
               and abs (t33.get ("glu4", -1) - 10.0) < 1e-3)
    print ("tipos33: PRE %.3f (0.77)  SMP %.1f (26040)  GLU ataque %.2f (10)  %s"
           % (t33.get ("pre0", -1), t33.get ("smp0", -1), t33.get ("glu4", -1), "correcto" if tipos33 else "CORRIDO"))
    viejo_ok = viejo_ok and tipos33

    #  modulacion#: LA FILA DE OCHO LEIDA CON NUEVE. Los tres sitios que ya se
    #  miran, con los valores que el fichero DICE que tienen. A nueve de ancho
    #  el PRE saldria 0.279 -el p7 del tipo 34- en vez de 0.248.
    t8 = (vj or {}).get ("12-ocho-mandos", {})
    ocho8 = (abs (t8.get ("pre0", -1) - 0.248) < 1e-4 and abs (t8.get ("smp0", -1) - 0.264) < 1e-4
             and abs (t8.get ("glu4", -1) - 0.292) < 1e-4)
    print ("ocho8:   PRE %.4f (0.2480)  SMP %.4f (0.2640)  GLU ataque %.4f (0.2920)  %s"
           % (t8.get ("pre0", -1), t8.get ("smp0", -1), t8.get ("glu4", -1), "correcto" if ocho8 else "CORRIDO"))
    viejo_ok = viejo_ok and ocho8
    print()
    if vj:
        for nombre, d in sorted (ficheros.items()):
            if (nombre.startswith ("09") or nombre.startswith ("10") or nombre.startswith ("11")
                    or nombre.startswith ("12")):
                continue
            #  Lo que el fichero NO trae vale su defecto ANTIGUO: un proyecto
            #  sin `sends` es anterior a que los envios existieran -cada pad iba
            #  entero a los seis- asi que vuelve con UNO y no con el cero de
            #  hoy. Igual el autocorte: sin la propiedad, puesto.
            #  LOS ENVIOS SON DOS RESPUESTAS Y NO UNA, y la del medio es la
            #  que hacia falta: la lista `sends` es POSICIONAL, asi que un
            #  proyecto guardado con seis efectos trae SEIS numeros. Sin la
            #  propiedad -los tres primeros ficheros- el proyecto es anterior a
            #  que los envios existieran y cada pad iba entero: vuelve con UNO.
            #  Con la propiedad y menos tokens -el cuarto-, los tipos que no
            #  existian el dia que se guardo NO SONABAN: valen CERO, y el
            #  primero vuelve con el 0.30 que trae escrito. Con la rama del 1.0
            #  puesta otra vez, los 64 pads abren con los cinco efectos nuevos
            #  a tope y `padSendMask` a sesenta y cuatro bits.
            #
            #  Y EL QUINTO ES LA OTRA RAMA, la unica que los cuatro anteriores
            #  no pueden tocar: TRAE MESA. Los cuatro se guardaron antes de que
            #  los canales existieran, asi que los cuatro entran por «este
            #  fichero no trae mesa» y de ahi salen el recorte y el
            #  `canalSend[0]` deducidos — o sea que esa rama se probaba cuatro
            #  veces y la otra ninguna. El quinto pone el pad 0 en el CANAL 2,
            #  con el canal mandando 0.60 al tipo 0 y el pad con un recorte de
            #  0.50: lo que llega al efecto es el PRODUCTO, 0.30. Con la rama
            #  de la mesa quitada, el pad vuelve al canal 0, el canal 0 se
            #  rellena desde los `sends` del pad y sale 0.50.
            #
            #  Y EL SEXTO es la rama de los EFECTOS POR CANAL. Los cinco de al
            #  lado se guardaron antes de que un inserto fuera de un canal, asi
            #  que los cinco entran por «este fichero no trae `fxp`» -donde los
            #  sesenta y tres que el mando resuelve van a los dieciseis- y esa
            #  rama se probaba cinco veces y la otra ninguna. Sus envios entran
            #  por la MISMA rama vieja que los tres primeros: lo que trae de
            #  suyo son los efectos, y se leen en un canal que NO es el cero
            #  —con el cero, «volvio» lo cumple igual un lector que coge la
            #  primera fila y la reparte a los dieciseis—.
            trae  = nombre.startswith ("04")
            mesa  = nombre.startswith ("05")
            porfx = nombre.startswith ("06")
            flt3 = 0.42  if porfx else 0.0
            cmp3 = -24.0 if porfx else -18.0
            eq5  = 7.50  if porfx else 0.0
            e0 = 0.30 if (trae or mesa) else 1.0
            en = 0.00 if (trae or mesa) else 1.0
            bien = (abs (d["envio0"] - e0) < 0.01
                    and abs (d["envio_nuevo"] - en) < 0.01
                    #  Las DOS mitades del producto por separado, que es lo
                    #  unico que separa «suena igual» de «suena igual por
                    #  casualidad»: el recorte es lo que el fichero traia y el
                    #  envio del canal lo que `applyState` dedujo o leyo.
                    and abs (d["recorte0"] - (0.50 if mesa else (0.30 if trae else 1.0))) < 0.01
                    and abs (d["csend0"] - (0.0 if mesa else 1.0)) < 0.01
                    and d["autocorte0"] == 1
                    and d["vel0"] == 127 and d["roll0"] == 1
                    #  Y lo que el fichero no menciona no se HEREDA del proyecto
                    #  anterior: el pad 20 no esta en ninguno de los tres, asi
                    #  que vuelve como nace -0.85, centrado, sin filtrar, del
                    #  derecho y sin envios- y no con el 0.2, el 0.9 y el 300
                    #  que la corrida anterior le dejo puestos.
                    and abs (d["gain20"] - 0.85) < 0.01 and abs (d["pan20"]) < 0.01
                    and d["corte20"] >= 19999 and d["reves20"] == 0
                    #  El pad 20 no esta en NINGUNO de los cinco ficheros, y lo
                    #  que se mira de el es su RECORTE y no lo que le llega al
                    #  efecto: desde que los envios son del canal, lo que llega
                    #  es `canalSend[canal] x padRecorte[pad]` y el primero es
                    #  de la MAQUINA — un fichero de la epoca de «cada pad va
                    #  entero a todos» deja el canal 0 en uno y eso alcanza a
                    #  los sesenta y cuatro, que es exactamente como sonaba ese
                    #  dia. Lo que no puede pasar es que el pad vuelva con el
                    #  0.75 que el proyecto ANTERIOR le dejo, ni en el canal 5
                    #  donde lo dejo.
                    and abs (d["recorte20"] - 1.0) < 0.01
                    #  Y SU CANAL ES «NINGUNO» Y NO EL CERO. Esta linea pedia
                    #  el 0 desde que se escribio y era exacta mientras un pad
                    #  naciera en el canal 0; desde que se pidio que el
                    #  proyecto empiece con los sesenta y cuatro SIN tira, el
                    #  que NACE nace sin ella. El parrafo de arriba ya lo dice
                    #  -«vuelve como nace»- y lo que cambio es como se nace.
                    #
                    #  Y no cambia como suena ninguno de los seis: el pad 20 no
                    #  esta en ningun fichero, o sea que no tiene muestra que
                    #  sonar. Lo que SI importaba —los pads que el fichero SI
                    #  trae y que no llevan `canal` escrito— es otra cosa y se
                    #  arreglo en el lector, no aqui: volvian sin tira y por
                    #  tanto con los envios a cero, y es lo que esta misma
                    #  corrida cazo como `envio0 0.00` donde el fichero pedia
                    #  1.00.
                    and d["canal20"] == 255
                    #  Y la cancion: sin <song> tiene que quedar VACIA. Con el
                    #  fallo, abrir un proyecto sin linea de tiempo dejaba
                    #  sonando el arreglo del que estuviera abierto.
                    and d["cancion"] == CANCION.get (nombre[:2], 0)
                    #  Y LA CANCION CONVERTIDA, BLOQUE A BLOQUE.
                    #
                    #  `cancion` es un CONTEO de compases con algo, y eso es
                    #  todo lo que fijaba la rama que traduce `lane0..lane3` +
                    #  `bmudos` a la lista de bloques: un lector que convirtiera
                    #  al carril equivocado, con el largo equivocado o sin el
                    #  bit de mudo da exactamente el mismo numero. El septimo
                    #  fichero existe para esto y trae las tres cosas que los
                    #  seis de al lado no tienen -colas `-1000`, golpe suelto y
                    #  un compas silenciado- y aqui se piden los bloques
                    #  EXACTOS, derivados de `pc` y no escritos a mano.
                    and d.get ("bloques") == bloquesDe (nombre, d["pc"])
                    #  Y LA FILA DE EFECTOS. Ninguno de los tres lleva la
                    #  propiedad `slots`, asi que los seis vuelven EN ORDEN -la
                    #  fila de siempre- y no vacios, que es el defecto de hoy.
                    #  Lo que manda no es cual es el defecto de hoy sino como
                    #  sonaba el dia que se guardo. La corrida los vacia justo
                    #  antes de abrir, o «volvio en orden» lo cumple tambien no
                    #  haber tocado nada.
                    and d.get ("ranuras") == [0, 1, 2, 3, 4, 5]
                    #  Y LOS EFECTOS DEL CANAL 3 Y LA CURVA DEL 5. La corrida
                    #  los deja MOVIDOS antes de abrir -−0.90, −55 y −9 dB- asi
                    #  que «volvio» no lo puede cumplir no haber tocado nada; y
                    #  los tres numeros del fichero estan elegidos para no
                    #  poder salir de un defecto: 0.42 contra 0.00, −24 contra
                    #  −18 y +7.50 contra plano.
                    and abs (d["flt3"] - flt3) < 0.01
                    and abs (d["cmp3"] - cmp3) < 0.01
                    and abs (d["eq5"]  - eq5)  < 0.01)
            viejo_ok = viejo_ok and bien
            print ("  %-20s envio0 %.2f (%.2f x %.2f)  ultimo %.2f  pad20 g%.2f "
                   "p%.2f c%.0f r%d e%.2f canal%d  cancion %d  ranuras %s  %s"
                   % (nombre, d["envio0"], d["csend0"], d["recorte0"],
                      d["envio_nuevo"], d["gain20"], d["pan20"],
                      d["corte20"], d["reves20"], d["envio20"], d["canal20"],
                      d["cancion"], d.get ("ranuras", "?"),
                      "correcto" if bien else "HEREDA DEL ANTERIOR"))
            print ("  %-20s canal 3: FLT %.2f  CMP %.0f dB   canal 5: EQ %+.2f dB"
                   % ("", d["flt3"], d["cmp3"], d["eq5"]))

        #  --- LA MESA DE ANTES: una reverb que ahora son dos ---------------
        #
        #  Hasta la Tanda 29 DLY, REV, AMB y PNG eran UN aparato y el fichero
        #  trae sus mandos repetidos en las treinta y dos filas. Desde la 30
        #  cada canal tiene el suyo, y el proyecto tiene que abrir con la
        #  reverb del 4 -la caja- y la del 10 -el Skank- IGUALES entre si, con
        #  los numeros que eran de la unica, ENCENDIDAS las dos y con su envio;
        #  y el delay del 9 igual. La reverb es lineal: dos instancias iguales,
        #  cada una con su canal, suman lo que la de la mesa con la suma, y por
        #  eso esto basta para que suene igual.
        #
        #  Los numeros van LITERALES porque el fichero es texto congelado. Y
        #  estan elegidos lejos del defecto -0.82/0.31/0.47 contra
        #  0.55/0.45/0- para que «volvio» no lo pueda cumplir un lector que no
        #  leyera la fila.
        m = ficheros.get ("09-mesa-vieja")
        #  damp#recto: el fichero viejo guardaba 0.31 con el mando al reves; abierto hoy es 0.69 y suena igual.
        REV = [0.82, 0.69, 0.47]
        DLY = [375.0, 0.62, 0.38]
        cerca = lambda a, b, t=0.01: (isinstance (a, list) and len (a) == len (b)
                                      and all (abs (x - y) < t for x, y in zip (a, b)))
        mesa_ok = (m is not None
                   and cerca (m.get ("rev4"), REV) and cerca (m.get ("rev10"), REV)
                   and cerca (m.get ("dly9"), DLY, 0.5)
                   and m.get ("on_rev4") == 1 and m.get ("on_rev10") == 1
                   and m.get ("on_dly9") == 1
                   and abs (m.get ("cs_rev4", -1) - 0.60) < 0.01
                   and abs (m.get ("cs_rev10", -1) - 1.00) < 0.01
                   and abs (m.get ("cs_dly9", -1) - 0.30) < 0.01)
        viejo_ok = viejo_ok and mesa_ok
        if m is not None:
            print ("  %-20s REV 4 %s on%d env%.2f   REV 10 %s on%d env%.2f   DLY 9 %s on%d env%.2f  %s"
                   % ("09-mesa-vieja", m.get ("rev4"), m.get ("on_rev4", -1), m.get ("cs_rev4", -1),
                      m.get ("rev10"), m.get ("on_rev10", -1), m.get ("cs_rev10", -1),
                      m.get ("dly9"), m.get ("on_dly9", -1), m.get ("cs_dly9", -1),
                      "correcto" if mesa_ok else "LA MESA NO VUELVE"))
        else:
            print ("  09-mesa-vieja        no volvio")
    else:
        print ("  los proyectos congelados no volvieron")

    #  --- S12 · UN INSTRUMENTO GUARDADO VUELVE SIENDO EL MISMO --------------
    #
    #  Tres respuestas y no una, porque hay tres maneras distintas de romperlo:
    #
    #   1. IDENTIDAD de los ocho de siempre, a seis decimales. El pad 1 del 08
    #      lleva la receta MOVIDA -los ocho numeros de HALL P sobre PIANOS
    #      GRAND- y tiene que volver con esos ocho y no con los de GRAND. Seis
    #      decimales y no una tolerancia: `recetaATexto` escribe seis, asi que
    #      cualquier diferencia real es mayor que eso.
    #   2. LOS MANDOS QUE NO ESTABAN EN EL FICHERO VALEN LA FILA DE TABLA. Una
    #      receta guardada trae OCHO tokens; el dia que la receta tenga doce,
    #      `recetaDeTexto` arranca de la fila y sobreescribe `jmin(8, 12) = 8`,
    #      asi que los indices 8.. se quedan con el valor de fabrica. Es la
    #      unica linea que hace que subir `kMandos` sea compatible hacia
    #      delante y hacia atras, y no la comprobaba nadie.
    #   3. LA SUELTA LA MANDA EL FICHERO. Los dos pads traen `release="180"`
    #      escrito, que es lo que un proyecto guardado trae. Sea cual sea el
    #      defecto de hoy, un proyecto de ayer tiene que volver sonando a 180.
    #
    #   4. LOS MANDOS QUE CAMBIARON DE SENTIDO NO SE LEEN. Los pianos pasaron a
    #      grabacion y sus cuatro mandos propios son otros: el 1.0 que era CAJA
    #      cae hoy en SALA, y el pad volvia con la sala al maximo. Un fichero
    #      sin marca de edicion trae de fabrica los cuatro primeros y suyos los
    #      comunes; el pad 3 es LEADS, que no ha cambiado, y vuelve entero.
    #
    #  Y el pad 2 es la otra mitad: SIN receta, o sea que los DOCE tienen que
    #  ser la fila de tabla. Sin el, un lector que arrancara de `Preset{}` en
    #  vez de la fila -la rotura a proposito de esta regla- pasaria la primera
    #  comprobacion entera, porque el pad movido trae los ocho escritos.
    #
    #  Los ocho numeros van LITERALES aqui: el fichero es texto congelado, asi
    #  que repetirlos es repetir el mismo artefacto y no leer la constante que
    #  se juzga. La fila de tabla NO va literal -la trae el volcado- porque esa
    #  si cambia cuando la tanda mejora un preset, y clavarla aqui pondria la
    #  prueba en rojo con la app perfecta.
    MOVIDA = [0.000480, 2.600000, 0.120000, 1.000000,
              0.003000, 3.600000, 0.560000, 1.080000]
    LEAD = [0.160000, 0.020000, 4.000000, 0.100000,
            0.001000, 0.100000, 0.050000, 4.500000]
    #  inst, movida, los ocho del fichero y desde cual se leen.
    ESPERADO = {1: (288, 1, MOVIDA, 4), 2: (291, 0, None, 0), 3: (144, 1, LEAD, 0)}
    inst = [d for d in (vj or {}).get ("@inst", []) if d["instviejo"].startswith ("08")]
    inst_ok = len (inst) == len (ESPERADO)
    print()
    for d in sorted (inst, key=lambda x: x["pad"]):
        quiere = ESPERADO.get (d["pad"])
        rec, tab = d["receta"], d["tabla"]
        if quiere is None:
            inst_ok = False
            print ("  pad %d no tendria que traer instrumento" % d["pad"])
            continue
        k, movida, ocho, desde = quiere
        #  Los que el fichero traia: los ocho escritos, o la fila de tabla si
        #  el pad no movio nada.
        delfichero = tab[:desde] + ocho[desde:] if ocho is not None else tab[:8]
        bien = (d["inst"] == k
                and d["movida"] == movida
                and abs (d["release"] - 180.0) < 0.01
                and len (rec) == len (tab)
                and all (abs (a - b) < 1e-6 for a, b in zip (rec[:8], delfichero))
                and all (abs (a - b) < 1e-6 for a, b in zip (rec[8:], tab[8:])))
        inst_ok = inst_ok and bien
        print ("  instrumento pad %d: inst %d movida %d release %.1f  receta %s   %s"
               % (d["pad"], d["inst"], d["movida"], d["release"],
                  " ".join ("%.6f" % v for v in rec),
                  "vuelve igual" if bien else "NO VUELVE IGUAL"))
    if not inst:
        inst_ok = False
        print ("  el 08 no devolvio ningun pad de instrumento")
    viejo_ok = viejo_ok and inst_ok

    print()
    print ("las %d corridas devuelven la sesion entera" % RUNS if bad == 0
           else "%d de %d corridas pierden algo" % (bad, RUNS))
    #  Y LO DISPERSO CUENTA. Estaba calculado, impreso -"NO VUELVEN"- y FUERA
    #  del veredicto, asi que las nueve propiedades de paso que mas tarde se
    #  anadieron al fichero de proyecto -acorde, empujon, bloqueo de corte,
    #  largo y los cuatro empaquetados- podian dejar de volver sin que el banco
    #  dijera nada. Una comprobacion que no puede suspender es una linea que
    #  imprime OK.
    return 1 if (bad or not chop_ok or not pat_ok or not proj_ok or not disp_ok
                 or not clip_ok or not viejo_ok or not acorde4_ok) else 0


if __name__ == "__main__":
    sys.exit (main())
