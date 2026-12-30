#!/usr/bin/env python3
# ============================================================================
#  LOS DOSCIENTOS CINCUENTA Y SEIS INSTRUMENTOS.
#
#  Un pad con un instrumento no se juzga como un pad con un golpe. Un golpe se
#  toca y se acaba; un instrumento tiene que aguantar dos octavas arriba y dos
#  abajo, responder al toque y sostener mientras la nota dure. Eso son cuatro
#  cosas que ninguna prueba anterior de esta casa mira, y tres de ellas no se
#  ven en una sola muestra: se ven COMPARANDO zonas.
#
#  Lo que se mide, y por que cada una:
#
#  EL MAPA. Cinco raices por dos capas, las raices embaldosando -24..+24 sin
#  huecos ni sobras, y las ventanas seguidas y sin solaparse. Un mapa mal
#  escrito no suena mal: suena a otra octava, y eso no lo caza ninguna medida
#  de nivel.
#
#  QUE NINGUNO ESTE MUDO, QUE LOS 384 ESTEN IGUALADOS Y QUE HAYA MARGEN. Las
#  mismas tres que la fabrica, con la misma ponderacion K de BS.1770 y la misma
#  ventana de 400 ms - importadas de Tests/kits.py, no reescritas: el liston de
#  una prueba no se reinventa en la de al lado.
#
#  QUE NO HAYA DOS QUE SEAN EL MISMO SONIDO. Es la unica que no se puede hacer
#  mirandolos de uno en uno, y es la que caza el fallo gordo: dieciseis familias
#  que en realidad son la misma sierra con los numeros movidos sacan
#  sobresaliente en todas las demas. Es literalmente lo que le paso a los bancos
#  A y B de la fabrica.
#
#  Con DOS listones y no uno, que es la diferencia con kits.py: dos presets de
#  la misma familia SON parecidos a proposito -son variaciones-, y dos familias
#  distintas no tienen excusa. Cuatro decibelios entre familias, dos dentro.
#
#  LAS DOS CAPAS, EN DOS NUMEROS. Cuanto cambia el nivel y cuanto cambia el
#  centroide. Solo el primero lo saca un fader con pasos, que es exactamente lo
#  que esta funcion no puede ser. Es la misma regla de QUITAR RUIDO, donde solo
#  bajar el suelo lo hace un silenciador y solo respetar el tono lo hace no
#  hacer nada.
#
#  LAS OCTAVAS. La zona de +12 tiene que ser la de 0 DESPLAZADA, no otra cosa:
#  se compara el espectro en bandas logaritmicas, donde una octava son tres
#  bandas exactas, y el desplazamiento correcto tiene que ganarle al no
#  desplazamiento. Una zona rendida a la frecuencia equivocada da un salto al
#  cruzar la costura y nada mas lo ve.
#
#  LA COSTURA DEL BUCLE. El salto entre la ultima muestra del bucle y la
#  primera, contra el pico de pendiente de los cinco milisegundos de al lado -
#  la misma regla que kits.py acabo usando despues de mentir con la mediana.
#
#  Y LO QUE NO SE MIDE AQUI, QUE ES LA MITAD QUE LLEGO DESPUES.
#
#  Todo lo de arriba mira ZONAS RENDIDAS: muestras dentro de un buffer, sin
#  motor. La envolvente de una nota no vive ahi. La suelta del preset, el
#  sosten, la caida hacia el sosten, la sensibilidad al toque, el acortarse de
#  la suelta al subir de nota, el pedal de sostenido, el NoteOff que suelta UNA
#  tecla y el barrido de fuerza sin escalones pasan TODOS por `AudioEngine` y
#  `Voice`, y medirlos aqui obligaria a meter el motor en una prueba de
#  generador. Viven en `Tests/StressTest.cpp`, en el bloque que empieza por «la
#  suelta es la del preset», y se corren con el resto del motor.
#
#  La division no es de comodidad: esta prueba tiene que seguir dando lo MISMO
#  cuando la envolvente cambia -el generador no escribio una muestra distinta-
#  y eso solo vale si aqui no hay motor.
#
#      python3 Tests/instr.py
# ============================================================================
import json, math, operator, os, re, shutil, subprocess, sys, tempfile
import concurrent.futures as cf

#  Lo que puede pasar el hilo de mensajes soltando un mando: el de pedir una
#  apertura en atasco.py. Rendir en ese hilo eran 473 ms de mediana.
TOPE_RESINTESIS_MS = 250

#  Y CARGAR UN INSTRUMENTO, que es el gesto que llego del telefono: con un ritmo
#  ya montado, el GRAND tardo 7 s y saco el cuadro de «no responde». El mismo
#  tope, porque es el mismo hilo y el mismo dedo esperando.
TOPE_CARGAR_MS = 250

#  Y EL TOPE DE TOQUES A LA REJILLA, que es la cifra que dice POR QUE. Sin ella,
#  cualquier cosa que baje los milisegundos por casualidad pasaria por arreglo.
#  `refreshPad` llamaba a `refreshModoNota`, que recorre los 64, asi que
#  `selectPad` -que llama a `refreshPad` 64 veces- costaba 4096 `setModoNota`, y
#  cargar un instrumento, que ademas hace `selectBank` y otros 16 refrescos,
#  pasaba de 9000. Cuadratico. El tope es generoso a proposito -tres pasadas por
#  la rejilla y algo de margen- porque lo que caza no es un numero fino sino un
#  orden de magnitud.
TOPE_TINTES = 256

#  Y CUANTAS VECES SE REFRESCA UN PAD, que es la otra mitad del por que y la que
#  sobrevive al arreglo del modo tecla. Cargar un instrumento hacia `selectBank`
#  -que lleva un `selectPad` dentro, o sea 64 refrescos-, luego los 16 del banco
#  a mano, y luego otro `selectPad`: 144 medidos, para cambiar un pad. Una sola
#  pasada por la rejilla es 64; el tope deja margen y caza la segunda.
TOPE_REFRESCOS = 80

sys.path.insert (0, os.path.dirname (os.path.abspath (__file__)))
from kits import (APP, ROOT, BANDS, ENVBINS, FLOOR, NFFT, MAX_LOUD_SPREAD_DB,
                  MAX_EDGE, MAX_PEAK, MAX_START, MIN_LOUD, MIN_PEAK, PANTALLA,
                  biquad, descriptor, display_alive, distancia, fft, load, loudness)

#  MAX_START Y MAX_EDGE LLEVABAN AQUI SIN IMPORTARSE.
#
#  `kits.py` los declara desde que existe -0.02, la primera y la ultima muestra
#  de un golpe tienen que valer casi cero o se oye un chasquido al empezar y al
#  acabar- y se los aplica a sus 64. Esta prueba importaba CUATRO de los ocho
#  listones de ese fichero y estos dos no. O sea que de los 64 golpes se sabia
#  que no chascan y de los **384 instrumentos no lo sabia nadie**: lo unico que
#  se miraba era la costura INTERNA del bucle (`SALTO_MAX`), que es otra cosa —
#  esa es la vuelta, y estos son los dos extremos.

#  DOS CLASES DE INSTRUMENTO Y DOS MAPAS. Lo que se sintetiza (Sintes.h) trae
#  cinco raices y tres capas; lo que sale de una grabacion (Grabados.h), nueve
#  raices -una cada seis semitonos, la mitad de estiramiento- y dos capas. El
#  binario dice de que clase es cada preset y aqui se le pide lo suyo.
RAICES   = {0: [-24, -12, 0, 12, 24], 1: list (range (-24, 25, 6))}
CAPAS    = {0: 3, 1: 2}
#  LO GRABADO SE JUZGA CON LO SUYO, Y NO CON MENOS. Tres reglas de las de abajo
#  comprueban propiedades de la SINTESIS -que el bucle mide un numero entero de
#  ciclos, que el parcial cae en su multiplo, que los tres escalones se
#  reparten- y a una grabacion no se le pueden pedir: su bucle se cose por donde
#  la onda se parece a si misma, y un arco vibra. En su sitio van:
#    ALTURA_CENTS  las NUEVE raices en su nota, por autocorrelacion y mediana de
#                  tramas, que un vibrato o un coro no enganan.
#    BACHE_DB      lo que el trozo cosido puede hundirse contra lo peor del
#                  resto de la vuelta: es la averia de los 13.8 dB que la regla
#                  de los ciclos cazaba, medida en el sonido.
#    CAPA_HZ       igual, salvo en lo que es casi un seno: donde no hay nada por
#                  encima del fundamental no hay brillo que repartir.
ALTURA_CENTS = 15.0
BACHE_DB     = 3.0
CASI_SENO    = 1.25
GRABADOS_MIN = 270     # por debajo de esto es que las grabaciones no se abrieron
RAIZ_HZ  = 130.8127827      # DO3, la raiz central. Ver Sintes.h
SR       = 48000.0

#  LOS DOS LISTONES, Y DE DONDE SALEN.
#
#  kits.py usa 4.0 dB para sesenta y cuatro golpes de percusion, y su mediana de
#  pares es 28 dB. Aqui la poblacion es otra -384 sonidos TONALES, todos
#  armonicos y todos sostenidos- y la mediana se queda en 19.0: la escala esta
#  comprimida porque todo se parece mas de partida. El liston equivalente es el
#  mismo numero en proporcion, 4.0 x 19.0/28 = 2.7, y de ahi los 3.0.
#
#  Y LA MEDIANA CASI NO SE MOVIO AL PASAR DE 256 A 384 -19.6 a 19.0, con ocho
#  familias nuevas y 73 536 pares en vez de 32 640-, que es la unica prueba de
#  que las ocho son familias y no rellenos: si hubieran sido variantes de las
#  que ya habia, la mediana se habria caido y el liston habria dejado de
#  separar nada.
#
#  No es bajar el liston para que pase: es medirlo en la misma escala. Un liston
#  copiado de otra poblacion dice que si o que no por la poblacion, no por el
#  sonido.
PAR_FAM  = 3.0     # dos FAMILIAS por debajo de esto son el mismo algoritmo
#  PAR_PRE SUBE DE 1.5 A 2.5 PORQUE 1.5 DEJABA PASAR GEMELOS.
#
#  Medido con el liston en 1.5: de las veinticuatro familias, TRECE tenian su
#  par mas cercano por debajo de 2.5 dB -CLAVES 1.63, METALES 1.83, COLCHONES
#  1.84, CELLOS 1.89- o sea trece familias donde dos de las dieciseis tapas
#  son practicamente la misma. La queja fue "que tengan mas personalidad, mas
#  cuerpo, mas diferencias, y no diferencias por diferencias sino notorias".
#  Un liston es la unica forma de que eso sea una medida y no una opinion.
#
#  Y NO SUBE HASTA PAR_FAM (3.0), que es la otra tentacion: dos presets de una
#  familia SON el mismo algoritmo con otros numeros, y pedirles lo mismo que a
#  dos algoritmos distintos seria borrar la diferencia entre "variacion" y
#  "familia". 2.5 es audible y deja sitio a la familia.
PAR_PRE  = 2.5     # dos presets de una familia son variaciones: menos exige

#  Las dos capas. Los dos numeros a la vez o no vale.
CAPA_DB  = 2.0     # decibelios entre la PRIMERA capa y la ULTIMA
CAPA_HZ  = 1.12    # y los agudos, en RAZON: 12% de energia alta de mas
#  Y EL SALTO ENTRE DOS CAPAS CONTIGUAS, que es la razon de que haya tres.
#
#  LA PRIMERA VERSION DE ESTE LISTON ESTABA MAL DERIVADA, y se vio midiendo:
#  decia `CAPA_DB / 2 + 0.3` = 1.3 dB, dando por hecho que el recorrido entero
#  eran los 2.0 dB de `CAPA_DB`. `CAPA_DB` es el MINIMO que el recorrido tiene
#  que tener, no lo que mide: el recorrido real va de **5.4 dB en BAJOS a 11.0
#  en CUERDA PULS**, asi que con tres capas el escalon no puede bajar de 2.7 ni
#  de 5.5 por mucho que se pida. Pedirle 1.3 era pedirle seis capas, y no caben:
#  `kMaxZonas` son dieciseis y tres por cinco raices ya son quince.
#
#  Lo que la tercera capa compra de verdad, y es lo que esto mide, es que los
#  escalones esten REPARTIDOS: de un salto unico de 5.4 dB a dos de 3.1 y 2.4.
#  Asi que el liston es RELATIVO al recorrido de cada familia: ningun escalon
#  puede llevarse mas del 60 % de lo que hay.
#
#  Y NO HAY TECHO ABSOLUTO, que fue el segundo intento y tambien estaba mal:
#  con 4.0 dB -dos veces `CAPA_DB`- CUERDA PULS suspendia por tener **11.0 dB de
#  recorrido**, que no es un defecto sino lo contrario. Un instrumento de verdad
#  tiene veinte o treinta decibelios entre el toque mas flojo y el mas fuerte;
#  once repartidos en tres capas son 5.5 por escalon y no hay forma de bajarlos
#  sin quitarle respuesta al toque o sin una cuarta capa, y no cabe: `kMaxZonas`
#  son dieciseis y tres por cinco raices ya son quince. Un techo absoluto
#  confunde «responde al toque» -que es lo que se quiere- con «da un salto».
CAPA_REPARTO = 0.60
#  Y LO MISMO PARA EL TIMBRE. Ver el cuarto numero del bloque de capas: mismo
#  valor y misma derivacion que la de arriba, sobre `agudos()` en vez de sobre
#  `loudness()`. No es un liston nuevo: es el mismo aplicado a la magnitud que
#  la capa NO deshace al disparar. Lleva SUELO, y el porque esta en la regla.
CAPA_REPARTO_HZ = 0.60
#  Y ENTRE OCTAVAS DE UN MISMO PRESET. Este si puede fallar: la ganancia se
#  saca de UNA zona -la raiz 0, capa fuerte- y se aplica a las diez, asi que si
#  una octava sale mucho mas sonora que otra, el instrumento pega un salto al
#  cruzar la costura y nadie mas lo ve. Ocho decibelios: un instrumento de
#  verdad tampoco suena igual de fuerte en todo su registro.
#  Tres decibelios desde que cada octava lleva su propia ganancia: lo que queda
#  es lo que la capa fuerte y la suave se llevan de diferencia dentro de su
#  octava, y eso tiene que ser poco. Con una sola ganancia para las diez zonas
#  esto media 9.9 dB.
OCTAVA_DB = 3.0
#  El salto del bucle contra el pico de pendiente de al lado. Dos es la
#  pendiente maxima que una senal limitada en banda puede tener, y es el mismo
#  numero que kits.py usa para los chasquidos.
SALTO_MAX = 2.0

#  ============================ EL ANCHO =====================================
#
#  DOS NUMEROS Y NO UNO, y los dos se derivan el uno del otro, que es lo que
#  hace que juntos acoten el intervalo entero de «ancho de verdad sin fase».
#
#  Para dos canales del mismo nivel con correlacion r, la suma en mono conserva
#  (1+r)/2 de la energia. O sea:
#
#    · perdida >= -1.5 dB   ES   r >= 0.416   -- el limite de abajo: por debajo
#      de ahi el instrumento se cae al sumarse, y un groovebox se toca en el
#      altavoz de un telefono.
#    · r <= 0.98            ES   perdida <= -0.04 dB -- el limite de arriba: por
#      encima de 0.98 los dos canales son el mismo canal y el mando ANCHO no
#      tiene nada que abrir. Es el lado a -20 dB del medio.
#
#  Las dos juntas dejan r en [0.42, 0.98].
ANCHO_R_MAX  = 0.98
ANCHO_MONO   = -1.5
#  Y BAJOS Y SUBS AL REVES, con su propio liston y no con una excepcion: tienen
#  que ser MONO BIT A BIT. Un grave descorrelado pierde hasta 3 dB en la suma y
#  mueve de sitio lo unico que tiene que estar clavado en el centro. Ver
#  `Sintes::monoDeVerdad`.
MONO_FAMS    = (0, 1)
MONO_R_MIN   = 0.9999

#  ============================ LO QUE FALTABA ================================
#
#  De pureza espectral, afinacion fina, ruido y coste la cobertura era
#  literalmente nula. Cada liston de aqui esta heredado y se dice de donde.

#  DC del cuerpo contra su pico. `FLOOR = -60.0` de `kits.py` -«por debajo de
#  esto ya es silencio y no forma»-, heredado literal. Una continua no se oye:
#  se come margen de pico y descuadra el limitador del master.
DC_DBFS   = -60.0

#  AFINACION. 2-3 cents es el JND de dos notas SIMULTANEAS -y cruzar la costura
#  entre dos zonas en un pasaje ligado es exactamente ese caso-; 5 el de notas
#  sucesivas. El relativo es el que no depende del estimador, porque el sesgo se
#  cancela al dividir; el absoluto solo se juzga donde el pico cae cerca del
#  fundamental, que es donde «el pico» y «la nota» son la misma cosa.
CENTS_REL = 3.0
CENTS_ABS = 5.0

#  DERIVA dentro del cuerpo: primer cuarto contra ultimo cuarto, en tercios de
#  octava. Heredado del 1.0 dB de la regla del pliegue, que a su vez es el JND
#  de una banda critica. Un cuerpo que deriva es un cuerpo que al dar la vuelta
#  pega un salto.
#  DERIVA: el liston se escribe DESPUES de la primera corrida de la medida
#  nueva -sonoridad de banda ancha, no maximo por bandas-, que es lo que manda
#  esta casa. Ver el bloque de la regla.
DERIVA_DB = 1.0
#  Y la mitad para la mediana por parcial, que confirma y no acusa sola.
DERIVA_PARCIAL_DB = 0.5

#  LAS QUE NO SE JUZGAN CON EL LISTON DE AFINACION, Y YA NO POR SU NOMBRE.
#
#  Aqui habia una lista escrita a mano —`INARMONICAS = ("CAMPANAS",
#  "ACORDEON")`— y en `Tests/StressTest.cpp:1784` otra que decia *«CAMPANAS,
#  MAZOS y ARPAS»*. Las dos se contradecian y ninguna se habia contrastado
#  nunca contra el audio, porque nadie medía la inarmonicidad.
#
#  Medido ya (mediana de los 16 presets de cada familia, parciales 2..6, ver
#  `inarmonico`), las DOS listas estaban mal y en las dos direcciones:
#
#      CAMPANAS   64.8 cents   declarada en la lista     -> correcto
#      MAZOS      64.0 cents   NO declarada              -> se perdonaba sola
#      PIANO ELEC 58.4 cents   NO declarada              -> tampoco estaba
#      ARPAS      24.8 cents   declarada en StressTest   -> es armonica
#      ACORDEON   11.2 cents   declarada aqui            -> es armonica
#
#  El acordeon eran «dos lengüetas desafinadas por nota» en la prosa, y eso
#  es un batido de unos pocos cents entre dos copias del MISMO parcial: no
#  mueve los parciales de su multiplo, que es lo que esta regla mide. La
#  prosa describia el instrumento bien y la regla mal.
#
#  Asi que la lista desaparece y el perdon lo da la MEDIDA. Ver
#  `inarmMedida`, que se llena en la pasada de las 384 zonas de referencia y
#  se consulta en la regla de afinacion, que va detras.
CENTS_INARM = 20.0
#  Y LA LISTA DE ARRIBA PASA A TENER JUEZ. Ver `inarmonico`.
#
#  CINCUENTA CENTS y no un numero a ojo: es un cuarto de tono, la mitad de la
#  distancia entre dos notas. Un parcial que cae a menos de eso de su multiplo
#  entero esta en la serie armonica —el oido lo oye como el mismo sonido—; uno
#  que cae a mas, no. Es el mismo argumento con el que `CAPA_DB` se justifica
#  como «dos veces el JND»: el liston sale de lo que se distingue, no de lo que
#  la medida da hoy.
#
#  Se juzga en las DOS direcciones, que es lo que convierte una excepcion en
#  una regla: una familia declarada inarmonica que mide como armonica tiene un
#  perdon que no le hace falta, y una que no esta declarada y mide inarmonica
#  esta pasando el liston de afinacion por casualidad.
INARM_CENTS = 50.0

#  CUADRE DEL LFO: `lfoHz * bucleSeg` entero, o exactamente 0 si se congelo.
#  Cuatro veces mas estricto que el 0.02 de ciclos de la raiz, y se dice por
#  que: siete grados de la raiz son un salto de FASE y siete grados de un LFO
#  son un salto de TIMBRE.
LFO_SOBRA = 0.005

#  Lo que caen los impares al subir una octava de verdad. Doce es cuatro veces
#  menos energia de la que deja pasar el ruido de WHISPER, el peor caso.
PEINE_DB  = 12.0

#  COSTE, en proporcion y no en milisegundos: la doctrina de `Cpu.cpp` citada,
#  *el valor absoluto no dice si va a ir; la proporcion si viaja*.
#
#  Y EL LISTON SE DERIVA DEL TRABAJO, no de lo que habia. Antes de esta tanda la
#  razon era 3.3. Lo que el trabajo ha crecido se cuenta: quince zonas en vez de
#  diez y dos canales en vez de uno (x3), cuatro veces la tasa de generacion mas
#  el diezmador (x4 largo), y un cuerpo de 1.00 s en vez de 0.42 (x2.4) — o sea
#  **x29**, que sobre 3.3 son 96. Medido salio **x104.6 de mediana**, un 9 % por
#  encima de la cuenta, que es el diezmador. Liston 130 y techo 400, con el 25 %
#  de margen de siempre.
#
#  Y se publica ADEMAS el numero absoluto, porque es el que decide si poner un
#  instrumento puede seguir bloqueando el hilo de mensajes: 600 ms de silencio
#  despues de tocar una tapa se leen como un boton roto.
COSTE_MED = 130.0
#  Y 500 desde que el diezmador va de ocho en ocho: el golpe de fabrica, que
#  es la vara, bajo de 15.2 a 9.0 ms y los presets de 2.0 a 1.5 s la familia.
#  Los dos cuestan menos, pero la vara encogio 1.25 veces mas.
#
#  La vara ya no es un golpe de fabrica: hoy abre una grabacion y cuesta 0.7 ms,
#  asi que la proporcion subia doce veces sin que nada se encareciera. Es una
#  cuenta fija, ajustada para dar lo mismo que daba el golpe (x30 de mediana).
COSTE_PEOR = 500.0


def carga2 (path):
    """LOS DOS CANALES. `kits.load` devuelve el izquierdo -se salta el resto de
    cada trama-.

    ESTE COMENTARIO DECIA QUE EL IZQUIERDO VALE PARA TODO LO QUE MIDE TIMBRE
    «porque el timbre es el mismo en los dos», Y ESO ES FALSO Y ESTA MEDIDO.
    SITAR OPEN, misma nota, mismos tres estratos: por el izquierdo la escalera
    de brillo va **+3.07 y -1.37 dB** -o sea el segundo escalon vuelve hacia
    atras- y por el derecho **+0.29 y +2.72**. Dos escaleras contrarias del
    mismo sonido. Con los dos canales juntos, que es como se oye y como lo
    corrige `Sintes::agudosCon`, sale **+1.38 y +1.20**.

    La razon es que el estereo de esta casa es de canales DECORRELACIONADOS
    -detune y desfase por canal, tanda 10 fase 4- y la correccion de brillo del
    motor es UNA inclinacion para los dos, resuelta sobre la suma de las dos
    energias. Medir un canal es medir medio sonido: lo que se ve no es un
    escalon mal repartido, es el reparto del estereo.

    Para el ANCHO tampoco vale, y por lo de siempre: mediria su propia eleccion
    de canal."""
    import wave
    w = wave.open (path, "rb")
    n, sw, ch = w.getnframes(), w.getsampwidth(), w.getnchannels()
    raw = w.readframes (n); w.close()
    esc = float (1 << (8 * sw - 1))
    izq, der = [], []
    paso = sw * ch
    for i in range (0, len (raw) - paso + 1, paso):
        izq.append (int.from_bytes (raw[i:i + sw], "little", signed=True) / esc)
        j = i + sw if ch > 1 else i
        der.append (int.from_bytes (raw[j:j + sw], "little", signed=True) / esc)
    return izq, der


def goertzel (x, f, sr=48000.0):
    """Potencia de UNA frecuencia. Dos multiplicaciones por muestra, que es lo
    que permite barrer una rejilla de un cent sin pagar una FFT por punto."""
    w = 2.0 * math.pi * f / sr
    c = 2.0 * math.cos (w)
    s1 = s2 = 0.0
    for v in x:
        s0 = v + c * s1 - s2
        s2 = s1; s1 = s0
    return s1 * s1 + s2 * s2 - c * s1 * s2


def afina (x, esperada, n=4096):
    """LA FRECUENCIA DEL FUNDAMENTAL, en Hz, con rejilla de un cent, y cuanto se
    abren entre si sus tres primeros parciales (medio ancho, en cents).

    DEL FUNDAMENTAL Y NO DEL PARCIAL MAS FUERTE, que es lo que media la primera
    version y lo que la hizo mentir: en CUERDAS -siete sierras desafinadas a
    proposito- el pico cae en una de las siete y no en el centro, y la regla
    acuso a la familia de **+41 cents en la raiz y -32 en la octava** cuando lo
    que estaba midiendo era su propia eleccion de pico. Lo mismo pasaria en
    CAMPANAS, MAZOS y ARPAS, que son inarmonicos a proposito.

    Se puntua cada candidato por la SUMA de las potencias en f, 2f y 3f. Un
    parcial suelto gana en uno de los tres y pierde en los otros dos; el
    fundamental de verdad gana en los tres a la vez. Es la cuenta de un
    detector de tono de toda la vida, y aqui ademas es barata porque el barrido
    es de solo 161 puntos."""
    if len (x) < n: return 0.0, 0.0
    #  Desde un cuarto del cuerpo, que es donde el ataque ya no manda.
    ini = len (x) // 4

    def pico (seg, centro, radio):
        #  Y donde gana CADA UNO de los tres por su cuenta: si no coinciden, lo
        #  que suena no es una nota sino un conjunto, y su dispersion lo dice.
        mejor, mejorP = centro, -1.0
        solo = [(-1.0, 0)] * 3
        for c in range (-radio, radio + 1):
            f = centro * (2.0 ** (c / 1200.0))
            tres = [goertzel (seg, k * f) for k in (1.0, 2.0, 3.0)]
            for k in range (3):
                if tres[k] > solo[k][0]: solo[k] = (tres[k], c)
            p = sum (tres)
            if p > mejorP: mejorP, mejor = p, f
        tope = max (v for v, _ in solo)
        vivos = [c for v, c in solo if v > tope * 1e-3]     # -30 dB: lo que pesa en la suma
        return mejor, (max (vivos) - min (vivos)) / 2.0

    #  DOS PASADAS, Y LA SEGUNDA CON VENTANA LARGA. AQUI ESTABAN 53 FALLOS.
    #
    #  Con una sola pasada de 4096 muestras -85 ms- la regla de afinacion sacaba
    #  **53 de los 384 fuera de liston**, y agrupados por FAMILIA y no por
    #  preset: los cuatro CELLOS a +6 cents, los seis LEADS de -3 a -8, los seis
    #  COROS de vocal clavados en +2/-4. Un desafine que sale igual en los
    #  dieciseis presets de una forma no es de la receta.
    #
    #  No lo era: la misma zona rendida, medida con ventanas mas largas, da
    #  **+0.0 cents en las diez** que se probaron -CELLOS SOLO +6.0 a 4096 y
    #  +0.0 a 65536; LEADS PWM -7.0 y +0.0; BAJOS REESE +6.0 y +0.0-. La sintesis
    #  esta clavada por construccion -el oscilador avanza `hz/fs` exacto- y lo
    #  que se estaba midiendo era el sesgo del estimador: a 85 ms el lobulo de
    #  un armonico rico y con ruido mide 155 cents de ancho a 130 Hz, o sea que
    #  el pico de la puntuacion lo arrastra la FORMA del espectro y no la nota.
    #
    #  Primero se duda de la prueba, y van dieciseis veces.
    #
    #  Se hace en dos pasadas para no pagarlo: el barrido de +-80 cents sigue
    #  con la ventana corta -0.1 s por llamada- y solo los +-20 cents de
    #  alrededor se repiten con 65536 muestras -1.37 s de audio, 0.27 s de
    #  cuenta-. Una sola pasada larga serian 1.1 s por llamada y son 768
    #  llamadas: catorce minutos contra cinco.
    disp = len (x) - ini
    corto = x[ini:ini + n] if disp >= n else x[:n]
    fino  = min (65536, disp)
    largo = x[ini:ini + fino] if fino >= n else corto
    return pico (largo, pico (corto, esperada, 80)[0], 20)


def grave (x, hz):
    """Paso bajo de dos polos, el de siempre."""
    w  = 2.0 * math.pi * hz / SR
    al = math.sin (w) / 1.4142
    c  = math.cos (w)
    a0 = 1.0 + al
    b0, b1, a1, a2 = (1.0 - c) / 2.0 / a0, (1.0 - c) / a0, -2.0 * c / a0, (1.0 - al) / a0
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for v in x:
        o = b0 * (v + x2) + b1 * x1 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y.append (o)
    return y


def altura (x, f0, tramas=7):
    """Cents respecto de `f0`, por autocorrelacion y mediana de tramas.

    `afina` puntua tres parciales en una trama larga, que es exacto con lo
    sintetizado y se equivoca con lo tocado: medido en un violonchelo con
    vibrato, -17 cents donde la mediana de tramas da 0. Se afina primero en dos
    vueltas y luego en cuatro, que es mas fino.

    EN DOS Y NO EN UNA. Un organo lleva tiradores de dieciseis y de cinco y un
    tercio, que son media y una vez y media la nota: a UNA vuelta estan justo en
    contra, alli hay un valle y no un pico, y el maximo se iba al borde de la
    ventana. Salian +42 y +57 cents clavados en treinta presets que estaban en
    su sitio.

    Y CON SUS CUATRO PRIMEROS PARCIALES, que son los que dicen la nota: una
    cuerda gorda de piano o de clavinet es rigida y sus armonicos altos van
    veinte o treinta cents arriba, como en el instrumento."""
    if 4.5 * f0 < 0.45 * SR:
        for _ in range (2): x = grave (x, 4.5 * f0)
    per = SR / f0
    n   = int (max (2048, 6 * per))
    if len (x) < 2 * n: return 0.0
    sal = []
    for q in range (tramas):
        a = (len (x) - 2 * n) * q // max (1, tramas - 1)
        s = x[a:a + n]
        if sum (map (operator.mul, s, s)) < 1e-6 * n: continue
        p = per
        for m, ancho_ in ((2, 0.025), (4, 0.008)):
            c = p * m
            i0, i1 = int (c * (1.0 - ancho_)) - 1, int (c * (1.0 + ancho_)) + 3
            if i1 >= n: break
            r = []
            for l in range (max (1, i0), i1):
                y = x[a + l:a + l + n]
                e = math.sqrt (sum (map (operator.mul, y, y))) + 1e-12
                r.append (sum (map (operator.mul, s, y)) / e)
            j = max (range (1, len (r) - 1), key=lambda k: r[k])
            den = r[j - 1] - 2.0 * r[j] + r[j + 1]
            d = 0.5 * (r[j - 1] - r[j + 1]) / den if abs (den) > 1e-15 else 0.0
            p = (max (1, i0) + j + (d if abs (d) < 1.0 else 0.0)) / m
        sal.append (1200.0 * math.log (per / p, 2.0))
    sal.sort()
    return sal[len (sal) // 2] if sal else 0.0


def cents (a, b):
    if a <= 0.0 or b <= 0.0: return 0.0
    return 1200.0 * math.log (a / b, 2.0)


def inarmonico (x, f0, n=2048):
    """CUANTO SE SALE DEL PEINE ARMONICO, en cents de media.

    Para cada parcial k=2..6 se busca el maximo alrededor de k*f0 y se apunta
    a cuantos cents del multiplo exacto cayo. Un sonido armonico -una sierra,
    un organo, una lengueta- los tiene clavados; una campana, una barra o una
    cuerda gruesa los tiene estirados hacia arriba, y eso es lo que significa
    «inarmonico a proposito».

    ESTO EXISTE PORQUE HABIA DOS LISTAS ESCRITAS A MANO Y NO COINCIDEN:
    `INARMONICAS = ("CAMPANAS", "ACORDEON")` aqui abajo, y
    *«marcaria a CAMPANAS, MAZOS y ARPAS, que son inarmonicos A PROPOSITO»* en
    `Tests/StressTest.cpp:1784`. Nadie medía la inarmonicidad, asi que nadie
    habia visto que las dos se contradicen. Una lista de nombres que nadie
    contrasta no es una regla: es una excepcion.

    Medido, las dos estaban mal: CAMPANAS 64.8 y MAZOS 64.0 lo son, PIANO
    ELEC 58.4 lo es y no estaba en ninguna, y ARPAS 24.8 y ACORDEON 11.2 no
    lo son. La lista ya no existe; el perdon lo da esta funcion.

    CON GOERTZEL Y NO CON LA FFT, por lo mismo que `afina`: a 130 Hz un bin de
    16384 puntos son 38 cents, o sea que la FFT no puede ni ver el liston. Y la
    rejilla es de CUATRO cents y no de uno porque el liston son cincuenta:
    medir doce veces mas fino de lo que la regla distingue es tiempo tirado.
    Medido: 19 ms por preset, 7 s los 384."""
    if len (x) < n or f0 <= 0.0: return 0.0
    ini = len (x) // 4
    seg = x[ini:ini + n]
    if len (seg) < n: seg = x[:n]
    desv = []
    for k in (2, 3, 4, 5, 6):
        base = k * f0
        if base > 0.45 * SR: break
        mejor, mejorP = 0.0, -1.0
        for c in range (-100, 101, 4):
            p = goertzel (seg, base * (2.0 ** (c / 1200.0)))
            if p > mejorP: mejorP, mejor = p, float (c)
        desv.append (abs (mejor))
    return (sum (desv) / len (desv)) if desv else 0.0


def espectro (x, n):
    """Potencia de `x`, con Hann, en n puntos (potencia de dos)."""
    y = list (x[:n]); y += [0.0] * (n - len (y))
    re = [y[i] * (0.5 - 0.5 * math.cos (2.0 * math.pi * i / (n - 1))) for i in range (n)]
    im = [0.0] * n
    fft (re, im)
    return [re[k] * re[k] + im[k] * im[k] for k in range (n // 2)]


def impares (izq, der, z, base=RAIZ_HZ, n=32768):
    """Energia de los armonicos impares de DO3 contra los pares, en dB, 1..16 y
    a +-45 cents, con los dos canales. Ver la regla de las octavas."""
    e = [1e-20, 1e-20]
    for y in (izq, der):
        c = y[z[2]:z[3]]
        p = espectro (c[len (c) // 4:], n)
        for k in range (1, 17):
            a = int (k * base * 2.0 ** (-45.0 / 1200.0) * n / SR)
            b = int (k * base * 2.0 ** (45.0 / 1200.0) * n / SR) + 1
            e[k % 2] += sum (p[a:b])
    return 10.0 * math.log10 (e[1] / e[0])


def derivaParciales (izq, der, zonas, n=8192):
    """La MEDIANA de lo que sube o baja cada parcial dentro del bucle, en dB de
    punta a punta: raices x canales x parciales. Ver la regla de la deriva."""
    tend = []
    for z in zonas:
        f0 = RAIZ_HZ * 2.0 ** (z[0] / 12.0)
        for y in (izq, der):
            c  = y[z[4]:z[5]]
            ps = [espectro (c[a:], n) for a in range (int (0.150 * SR), len (c) - n + 1, n // 2)]
            if len (ps) < 3: continue
            m   = (len (ps) - 1) / 2.0
            sxx = sum ((i - m) ** 2 for i in range (len (ps)))
            parc = []
            for k in range (1, 25):
                if k * f0 * 1.03 > 20000.0: break
                a = int (k * f0 * 0.97 * n / SR); b = max (a + 2, int (k * f0 * 1.03 * n / SR) + 2)
                parc.append ([sum (p[a:b]) + 1e-20 for p in ps])
            tope = max (sum (v) for v in parc)
            for v in parc:
                if sum (v) > tope * 1e-4:
                    db = [10.0 * math.log10 (q) for q in v]
                    tend.append (sum ((i - m) * q for i, q in enumerate (db)) / sxx * (len (db) - 1))
    tend.sort()
    return tend[len (tend) // 2] if tend else 0.0


def ancho (izq, der):
    """La correlacion de los dos canales y lo que se pierde al sumarlos."""
    n = min (len (izq), len (der))
    if n < 16: return 1.0, 0.0
    sa = sb = sab = 0.0
    for i in range (n):
        a, b = izq[i], der[i]
        sa += a * a; sb += b * b; sab += a * b
    if sa < 1e-20 or sb < 1e-20: return 1.0, 0.0
    r = sab / math.sqrt (sa * sb)
    #  La energia de la suma en mono contra la media de las dos, que es lo que
    #  vale `10*log10((1+r)/2)` cuando los dos canales miden lo mismo — y esto
    #  lo mide sin suponerlo.
    sm = 0.0
    for i in range (n):
        m = 0.5 * (izq[i] + der[i]); sm += m * m
    ref = 0.5 * (sa + sb)
    return r, 10.0 * math.log10 (max (1e-30, sm) / max (1e-30, ref))


def agudos (x):
    """ENERGIA ALTA CONTRA ENERGIA TOTAL: la diferencia entre muestras es un
    paso alto de primer orden, asi que esto pesa cada frecuencia por f.

    Y no el centroide, que fue la primera version y midio mal. Casi todo lo que
    hay aqui tiene espectro 1/f -una sierra, un pulso, ocho barras-, y en un
    espectro 1/f el centroide se lo lleva la fundamental: METALES abriendo el
    filtro de 500 a 1100 Hz movia el centroide de 185 a 186 Hz. Con esta medida
    el mismo cambio se ve. Es ademas la que usa el banco del motor
    (Tests/StressTest.cpp) para lo mismo, asi que los dos lados dicen lo mismo."""
    alta = total = 0.0
    prev = 0.0
    for v in x:
        d = v - prev
        alta += d * d; total += v * v
        prev = v
    return math.sqrt (alta / total) if total > 1e-12 else 0.0


def agudos2 (a, b):
    """LA MISMA CUENTA QUE `agudos` PERO DEL SONIDO ENTERO, que es lo que el
    motor corrige y lo que se oye.

    Es letra por letra `Sintes::agudosCon (z, 1.0f)`: las dos energias se suman
    ANTES de dividir, no se promedian dos razones. Y la diferencia no es
    cosmetica -esta medida en `carga2`-: con `agudos` del canal izquierdo las
    384 daban **33 escalones de timbre mal repartidos**, once de ellos SITAR y
    cuatro por encima del 100 %; con esta, COROS, CLAVES y TUBOS enteras -48
    presets- caen por debajo del liston, y las tres reglas de capa que
    acusaban a sesenta y cinco de las 384 -CAPA_HZ, CAPA_REPARTO y
    CAPA_REPARTO_HZ- acusaban al estereo."""
    alta = total = 0.0
    for xs in (a, b):
        prev = 0.0
        for v in xs:
            d = v - prev
            alta += d * d; total += v * v
            prev = v
    return math.sqrt (alta / total) if total > 1e-12 else 0.0


#  Los cuatro de la curva K de BS.1770 a 48 kHz, los mismos que `kits.loudness`
#  y que `Kits::gananciaSonoridad`. Viven aqui porque `loudness2` los necesita
#  sueltos: la version de dos canales no puede llamar dos veces a la de uno.
_SHELF_B = (1.53512485958697, -2.69169618940638, 1.19839281085285)
_SHELF_A = (-1.69065929318241, 0.73248077421585)
_HP_B    = (1.0, -2.0, 1.0)
_HP_A    = (-1.99004745483398, 0.99007225036621)


def loudness2 (a, b):
    """LA SONORIDAD DEL PAR, y no la media de dos sonoridades.

    `Kits::gananciaSonoridad (l, r, len)` suma las dos energias MUESTRA A
    MUESTRA y luego busca la ventana de 400 ms mas sonora de esa suma. Llamar
    dos veces a la de un canal y promediar daria otro numero -cada canal tiene
    su propia ventana mas sonora- y entonces la prueba y el motor discreparian
    por su aritmetica y no por el audio, que es el fallo que ya cometio la
    segunda version de `kits.loudness` con sus filtros a mano."""
    ka = biquad (biquad (a, _SHELF_B, _SHELF_A), _HP_B, _HP_A)
    kb = biquad (biquad (b, _SHELF_B, _SHELF_A), _HP_B, _HP_A)
    sq = [x * x + y * y for x, y in zip (ka, kb)]
    win = min (len (sq), int (48000 * 0.400))
    if win <= 0: return 0.0
    run = sum (sq[:win]); best = run
    for n in range (win, len (sq)):
        run += sq[n] - sq[n - win]
        if run > best: best = run
    return math.sqrt (best / win)


def centroide (x, n=8192):
    """Centro de gravedad del espectro, en Hz. Es el numero que dice si algo
    suena MAS BRILLANTE, que es lo que tiene que separar las dos capas."""
    y = list (x[:n]); y += [0.0] * (n - len (y))
    re = [y[i] * (0.5 - 0.5 * math.cos (2.0 * math.pi * i / (n - 1))) for i in range (n)]
    im = [0.0] * n
    fft (re, im)
    num = den = 0.0
    for k in range (1, n // 2):
        p = re[k] * re[k] + im[k] * im[k]
        num += k * SR / n * p
        den += p
    return num / den if den > 0.0 else 0.0


def bandas (x, n=8192):
    """Espectro en las mismas bandas logaritmicas que el descriptor, para poder
    preguntar si una octava es la de abajo DESPLAZADA."""
    y = list (x[:n]); y += [0.0] * (n - len (y))
    re = [y[i] * (0.5 - 0.5 * math.cos (2.0 * math.pi * i / (n - 1))) for i in range (n)]
    im = [0.0] * n
    fft (re, im)
    lo, hi = 30.0, 20000.0
    pot = [1e-20] * BANDS
    for k in range (1, n // 2):
        f = k * SR / n
        if f < lo or f >= hi: continue
        b = min (BANDS - 1, max (0, int (BANDS * math.log (f / lo) / math.log (hi / lo))))
        pot[b] += re[k] * re[k] + im[k] * im[k]
    sp = [10.0 * math.log10 (v) for v in pot]
    top = max (sp)
    return [max (FLOOR, v - top) for v in sp]


def pendiente_local (x, i, radio):
    """El pico de |x[n]-x[n-1]| en los `radio` datos de al lado. Contra la
    mediana del sonido entero esta medida MINTIO en kits.py: un sonido con
    silencio de sobra tiene mediana casi cero y cualquier ciclo normal sale
    culpable."""
    a = max (1, i - radio); b = min (len (x), i + radio)
    return max ((abs (x[k] - x[k - 1]) for k in range (a, b)), default=0.0)


def corre (dirtemp, fam=None):
    """Una corrida del binario. Con `fam` puesta rinde SOLO esa familia y
    vuelca los dieciseis buffers enteros; sin ella hace la pasada de siempre -las
    384 zonas de referencia y los gestos de interfaz-. Ver `estructura`."""
    casa = tempfile.mkdtemp (prefix="zati-instr-")
    try:
        env = dict (os.environ)
        if fam is not None: env["ZATI_INSTR_FAM"] = str (fam)
        #  DISPLAY va PUESTA: `display_alive` cae a ":99" cuando el entorno no
        #  la trae, asi que sin esta linea la comprobacion decia que si contra
        #  una pantalla y la app arrancaba sin ninguna — `salieron 0 presets y
        #  son 384` con el binario bueno. Ver `PANTALLA` en `kits.py`.
        env.update ({"DISPLAY": PANTALLA,
                     "HOME": casa, "XDG_DATA_HOME": os.path.join (casa, ".local", "share"),
                     "ZATI_AUDIT": "1", "ZATI_SIZE": "412x915", "ZATI_LANG": "es",
                     "ZATI_OPEN": "pads", "ZATI_INSTR": dirtemp})
        out = subprocess.run ([APP], env=env, capture_output=True, text=True,
                              timeout=1800).stdout
    finally:
        shutil.rmtree (casa, ignore_errors=True)

    filas, extra = [], {}
    for linea in out.splitlines():
        linea = linea.strip()
        if not linea.startswith ('{'): continue
        try:    d = json.loads (linea)
        except Exception: continue
        if d.get ("instr") == "preset": filas.append (d)
        elif d.get ("instr") == "bancoD":
            extra["bancoD"] = d["ms"]
            extra["cuales"] = d.get ("cuales", "")
        elif d.get ("instr") == "ref":    extra["msVara"] = d["msVara"]
        elif d.get ("instr") == "vuelta": extra["vuelta"] = d
        elif d.get ("instr") == "resintesis": extra["resintesis"] = d
        elif d.get ("instr") == "cargar":
            extra.setdefault ("cargar", {})[d["gesto"]] = d
        elif d.get ("instr") == "destino": extra["destino"] = d
        elif d.get ("instr") == "receta":  extra["receta"] = d
        elif d.get ("instr") == "pestana": extra["pestana"] = d
        elif d.get ("instr") == "mantener": extra["mantener"] = d
        elif d.get ("instr") == "puertas":  extra["puertas"] = d
        elif d.get ("instr") == "abre":     extra["abre"] = d
        elif d.get ("instr") == "teclado":  extra["teclado"] = d
        elif d.get ("instr") == "piano":    extra["piano"] = d
        elif d.get ("instr") == "error":  extra["error"] = d.get ("que", "")
    return filas, extra


def estructura (dirtemp, fam, inarmMedida):
    """LAS REGLAS DE ESTRUCTURA DE UNA FAMILIA, las dieciseis: capas, reparto,
    afinacion, deriva, octavas, la octava desplazada y el click de la costura.

    Juzgaban 24 de 384 -solo el preset 0 de cada familia- hasta que el binario
    aprendio a volcar una familia entera (`ZATI_INSTR_FAM`). Las 384 de golpe
    son 4.4 GB; una familia, 184 MB, y se borra al acabar."""
    filas, _ = corre (dirtemp, fam)
    filas = [d for d in filas if d["fam"] == fam]
    fallos, dichos, juzgados = [], [], 0
    for d in filas:
        etiq = "%s %s" % (d["familia"], d["nombre"])
        di = dichos.append if d["pre"] == 0 else (lambda *a, **k: None)
        #  LOS DOS CANALES, y `x` es el izquierdo para lo que mide altura
        #  y forma de onda -afinacion, la octava desplazada, el salto de la
        #  costura-, donde sumar dos canales desfasados solo borraria lo
        #  que se busca. Lo que mide ENERGIA -las tres reglas de capa y la
        #  de octavas- va con los dos, porque es lo que el motor corrige.
        izq, der = carga2 (os.path.join (dirtemp, "todo-%02d-%02d.wav" % (d["fam"], d["pre"])))
        x = izq
        if not x:
            fallos.append ("%s: no escribio el preset entero" % etiq); continue
        juzgados += 1
        mapa = d["mapa"]
        grab  = d.get ("grabado", 0)
        CAPAS_ = CAPAS[grab]
        nota  = RAIZ_HZ * 2.0 ** d.get ("octava", 0)      # la que suena en la raiz 0

        #  LAS DOS CAPAS DE LA RAIZ CENTRAL, en dos numeros.
        zs = [z for z in mapa if z[0] == 0]
        suave = [z for z in zs if z[1] == 0][0]
        duro  = [z for z in zs if z[1] == CAPAS_ - 1][0]
        la = loudness2 (izq[suave[2]:suave[3]], der[suave[2]:suave[3]])
        lb = loudness2 (izq[duro[2]:duro[3]],  der[duro[2]:duro[3]])
        ca = agudos2   (izq[suave[2]:suave[3]], der[suave[2]:suave[3]])
        cb = agudos2   (izq[duro[2]:duro[3]],  der[duro[2]:duro[3]])
        db = 20.0 * math.log10 (lb / la) if la > 1e-9 and lb > 1e-9 else 0.0
        raz = cb / ca if ca > 1e-6 else 1.0
        di ("%-22s capas: %+5.1f dB   agudos x%.2f  (%.4f -> %.4f)"
               % (etiq, db, raz, ca, cb))
        if db < CAPA_DB:
            fallos.append ("%s: la capa fuerte solo sube %.1f dB" % (etiq, db))
        seno = 2.0 * math.sin (math.pi * nota / SR)
        if raz < CAPA_HZ and not (grab and ca < CASI_SENO * seno):
            fallos.append ("%s: las dos capas suenan igual de brillantes (x%.2f): "
                           "es un fader, no una capa" % (etiq, raz))

        #  LA AFINACION, EN CENTS Y NO EN BANDAS.
        #
        #  La regla de octavas compara bandas logaritmicas y CATORCE CENTS
        #  CABEN DENTRO DE UNA: el desafine del Karplus-Strong -que valia
        #  -14.4 cents en toda la octava alta de CUERDA PULS- paso por
        #  delante de ella sin que se moviera. Se mide la frecuencia del
        #  parcial dominante con rejilla de un cent.
        #
        #  El RELATIVO es el que manda -el sesgo del estimador se cancela al
        #  dividir- y el ABSOLUTO solo se juzga donde el pico cae cerca del
        #  fundamental: en CAMPANAS, MAZOS y ARPAS el parcial que mas suena
        #  no es la nota a proposito, y exigirselo seria inventarse una regla
        #  que la tabla no dice.
        zc = [z for z in mapa if z[1] == CAPAS_ - 1]
        z0  = [z for z in zc if z[0] == 0]
        z12 = [z for z in zc if z[0] == 12]
        if grab:
            #  Las nueve raices, en su nota. Lo que no tiene fundamental -una
            #  campana, un vaso- se perdona por MEDIDA y preset a preset.
            z = z0[0]
            ia = inarmonico (x[z[2]:z[3]], nota)
            if d["familia"] not in inarmMedida and ia <= INARM_CENTS / 2.0:
                alt = []
                for z in zc:
                    a, b = (z[4], z[5]) if d["sostiene"] else (z[2] + int (0.12 * SR), min (z[3], z[2] + int (0.9 * SR)))
                    alt.append (altura ([0.5 * (l + r) for l, r in zip (izq[a:b], der[a:b])], nota * 2.0 ** (z[0] / 12.0)))
                peorA = max (alt, key=abs)
                di ("%-22s altura: %s cents" % (etiq, " ".join ("%+.0f" % v for v in alt)))
                if abs (peorA) > ALTURA_CENTS:
                    fallos.append ("%s: la raiz %+d suena a %+.0f cents de su nota (tope %.0f)"
                                   % (etiq, zc[alt.index (peorA)][0], peorA, ALTURA_CENTS))
        elif z0 and z12:
            #  LOS DOS CANALES. Con el izquierdo solo salian cinco falsos: el
            #  ancho de CUERDAS y COLCHONES es un desafine en ESPEJO -COLCHONES
            #  DRIFT, -9 a un lado y +9 al otro- y medir un lado es medir el
            #  estereo. La nota es la media de los dos; y la media de un
            #  conjunto se conoce con la mitad de lo que se abre, que es lo que
            #  se suma al liston. Con los dos lados iguales no se suma nada.
            #
            #  Y LAS CUERDAS DE UN MISMO LADO TAMBIEN SON UN CONJUNTO. HONKY, OLD
            #  y HALL P llevan sus unisonos desafinados -eso es un piano de
            #  taberna- y cantaban +3 y +4 cents de octava: medidos uno a uno,
            #  el fundamental de la raiz cae en 0.0 y los parciales van de -2 a
            #  +11, o sea que la suma de los tres elige cuerda y no nota. Un
            #  sonido limpio (GRAND) los tiene a 1.5 cents y no gana holgura; un
            #  desafine de verdad los mueve a los tres juntos y tampoco.
            m0  = [afina (y[z0[0][2]:z0[0][3]],  RAIZ_HZ) for y in (izq, der)]
            m12 = [afina (y[z12[0][2]:z12[0][3]], RAIZ_HZ * 2.0) for y in (izq, der)]
            c0  = [cents (f, RAIZ_HZ) for f, _ in m0]
            c12 = [cents (f, RAIZ_HZ * 2.0) for f, _ in m12]
            suelto = max (a for _, a in m0 + m12)
            abs0, abs12 = sum (c0) / 2.0, sum (c12) / 2.0
            rel  = abs12 - abs0
            abre = max (abs (c0[0] - c0[1]), abs (c12[0] - c12[1])) / 2.0
            #  La holgura del conjunto tiene techo: mas de CENTS_ABS no es un unisono.
            abre += min (max (0.0, suelto - 1.0), CENTS_ABS)
            #  EL RELATIVO TAMBIEN NECESITA EL GUARDIA, y esa fue la segunda
            #  correccion. El sesgo del estimador se cancela al dividir SOLO
            #  si las dos octavas se han enganchado a la misma cosa; en un
            #  conjunto desafinado -siete sierras- o en un inarmonico a
            #  proposito -CAMPANAS- cada una se engancha a un parcial
            #  distinto, y entonces la resta no mide afinacion sino cual de
            #  los dos parciales gano. Salieron -32 cents en CUERDAS con la
            #  sintesis intacta.
            #  DIEZ CENTS Y NO VEINTICINCO: con veinticinco, CAMPANAS
            #  -inarmonica a proposito- colaba el guardia y la regla juzgaba
            #  la resta de dos parciales distintos, +6 cents con la sintesis
            #  intacta. Si el pico esta a mas de diez cents del fundamental es
            #  que el pico NO es el fundamental.
            cerca = max (map (abs, c0 + c12)) < 10.0
            di ("%-22s afina: raiz 0 %+.1f cents   la octava %+.1f cents%s"
                   % (etiq, abs0, rel, "" if cerca else "  (el pico no es el fundamental)"))
            #  YA JUZGA, y lo que faltaba para poder hacerlo no era un
            #  metodo mejor sino DECIR QUIEN NO CUENTA. La regla llevaba tres
            #  tandas imprimiendo sin veredicto porque dos familias la hacian
            #  cantar y ninguna de las dos es un fallo:
            #
            #    · **CAMPANAS +6.0 cents** en la octava, con la raiz clavada
            #      en -4.0. Una campana es INARMONICA A PROPOSITO: su
            #      segundo parcial no esta en el doble, esta por encima. El
            #      numero es correcto y describe una campana.
            #    · **ACORDEON -12.0 cents**, con la raiz en +5.0. Es un
            #      conjunto desafinado de dos lengüetas por nota -eso es un
            #      acordeon- y en la octava el estimador se engancha a la
            #      otra de la pareja.
            #
            #  Escribirlas por su nombre no es aflojar la regla: es lo unico
            #  que la convierte en regla para las OTRAS VEINTIDOS. Y se
            #  escriben con su cifra medida para que si alguna se mueve de
            #  verdad -CAMPANAS a +30 cents- la lista no la tape: por eso el
            #  perdon tiene tope propio.
            #
            #  ROTURA A PROPOSITO, HECHA: `hz * 1.004f` en la llamada a
            #  `rinde` de `Sintes.cpp` -+6.9 cents a todo-. Salen **CUATRO
            #  FALLA de afinacion** -BAJOS +6, SUBS +8, PIANO ELEC +8,
            #  ORGANOS +8 cents de raiz contra el tope de 5- y la octava se
            #  queda en +-1, que es lo que tiene que pasar: un desafinado
            #  global mueve las dos octavas por igual, asi que lo coge el
            #  liston ABSOLUTO y no el relativo. Las que no cantan son las
            #  que el guardia `cerca` deja fuera por no tener el pico en el
            #  fundamental, y eso es la regla funcionando y no un agujero.
            if not cerca:
                pass
            elif d["familia"] in inarmMedida:
                if abs (rel) > CENTS_INARM or abs (abs0) > CENTS_INARM:
                    fallos.append ("%s: afinacion %+.0f/%+.0f cents, y mide por encima "
                                   "de los %.0f cents de inarmonicidad pero se pasa "
                                   "hasta de su tope propio de %.0f"
                                   % (etiq, abs0, rel, INARM_CENTS, CENTS_INARM))
            elif abs (rel) > CENTS_REL + abre or abs (abs0) > CENTS_ABS + abre:
                fallos.append ("%s: afinacion fuera de liston, raiz %+.0f cents "
                               "(tope %.0f) y octava %+.0f cents (tope %.0f)"
                               % (etiq, abs0, CENTS_ABS + abre, rel, CENTS_REL + abre))

        #  LA DERIVA DENTRO DEL CUERPO: primer cuarto contra ultimo cuarto.
        #
        #  Lo que se congela en el punto de bucle son las envolventes, y esta
        #  es la regla que lo comprueba desde fuera: si algo sigue cayendo
        #  ahi dentro, cada vuelta lo reinicia y eso es un «wah» a la
        #  velocidad del bucle.
        #  Y SE MIDEN LAS CINCO RAICES, NO SOLO LA CENTRAL. Ver el bloque
        #  de abajo: el SIGNO por raiz es lo unico que separa una envolvente
        #  que cae de un batido lento, y con una sola raiz no hay signos que
        #  comparar.
        tendencias = []
        for zr in (zc if d["sostiene"] else []):
            cb = x[zr[4]:zr[5]]
            #  LA VENTANA ES UNA VUELTA ENTERA DEL LFO, no un cuarto del
            #  cuerpo. Con el cuarto, ORGANOS salia a **1.00 dB clavado en
            #  el liston** y no era deriva: su leslie cuadra en seis vueltas
            #  por bucle, asi que un cuarto contiene 1.5 y el primero y el
            #  ultimo ven el LFO en fases distintas. Lo que esta regla busca
            #  es una TENDENCIA -una envolvente que sigue cayendo dentro del
            #  bucle- y un LFO no es una tendencia, es una oscilacion: con
            #  una vuelta entera a cada lado se cancela sola.
            q = len (cb) // 4
            if len (zr) >= 8 and zr[6] > 0.0 and zr[7] > 0.0:
                vueltas = max (1, int (round (zr[6] * zr[7])))
                q = len (cb) // vueltas
            #  Y LA PRIMERA VENTANA NO EMPIEZA EN EL PRINCIPIO DEL CUERPO,
            #  que es donde vive el FUNDIDO CRUZADO: hasta 150 ms en las
            #  cuatro familias de conjunto desafinado, y ahi la señal es la
            #  suma de dos trozos y no el regimen. Con la ventana corta de
            #  una vuelta de LFO caia casi entera dentro y la regla acusaba
            #  de **11 a 20 dB de deriva** a CUERDAS, COLCHONES, METALES,
            #  LEADS, COROS y VIENTOS, que es justo el grupo que lleva
            #  fundido largo. Medía el fundido, no la deriva.
            #  Y LAS DOS VENTANAS SON UNA VUELTA ENTERA CADA UNA, colocadas
            #  en un MULTIPLO de la vuelta. Recortar «un poco despues» no
            #  vale: si las ventanas no caen en fase con el LFO, lo que se
            #  mide es el LFO -salieron de 8 a 18 dB en las seis familias que
            #  lo llevan, con la sintesis intacta-.
            #  Y LAS DOS VENTANAS ALINEADAS AL MISMO MULTIPLO de la vuelta:
            #  con la ultima pegada al final del cuerpo, el resto de la
            #  division la dejaba en otra fase del LFO y la regla volvia a
            #  medir el LFO -de 8 a 15 dB en las seis familias que lo llevan-.
            salta = q * max (1, int (math.ceil (0.150 * SR / q)))
            fin   = (len (cb) // q) * q
            if q > 2048 and fin - salta >= 2 * q:
                ba, bb = bandas (cb[salta:salta + q]), bandas (cb[fin - q:fin])
                #  Y SOLO LAS BANDAS QUE SUENAN. `bandas` devuelve dB
                #  relativos al pico y con suelo en FLOOR, asi que una banda
                #  cuarenta decibelios por debajo es un hueco entre parciales:
                #  ahi la razon entre dos ventanas es enorme y no significa
                #  nada. Sin este suelo la regla acusaba de 8 a 15 dB a las
                #  familias con LFO, que son las que mueven un filtro y por lo
                #  tanto las que tienen huecos que se mueven.
                #  EL MAXIMO POR BANDAS SE RETIRA, y no por afinarlo mal.
                #
                #  Era `max` sobre las bandas que suenan, y daba nueve de
                #  veinticuatro familias por encima del liston -ACORDEON
                #  13.48, LEADS 12.55, CUERDAS 12.46, METALES 10.15,
                #  COLCHONES 8.08, COROS 7.53, VIENTOS 3.78, CANAS 2.15,
                #  CELLOS 1.56- con la sintesis INTACTA y ninguna de las
                #  nueve es un fallo. El diagnostico que estaba escrito aqui
                #  -«bandas trunca a 8192 y las dos ventanas ven fases
                #  distintas del LFO»- ES FALSO: `salta` y `fin - q` son los
                #  dos multiplos de `q`, o sea que las dos ventanas empiezan
                #  en la MISMA fase del LFO, y el truncado les quita el mismo
                #  trozo a las dos.
                #
                #  Lo que de verdad mueve esas cifras es el BATIMIENTO: las
                #  nueve son familias de conjunto desafinado, sus parciales
                #  laten con periodo de segundos -que no es multiplo de la
                #  vuelta del LFO- y un valle de batido hunde UNA banda
                #  treinta decibelios sin que el sonido cambie de nivel. O
                #  sea que es la regla del MAXIMO otra vez, la misma que
                #  `paneles.py` retiro con 124 hallazgos y ninguno real.
                #
                #  Y LO QUE LA REGLA QUERIA PREGUNTAR se puede preguntar sin
                #  el maximo: «una envolvente que sigue cayendo dentro del
                #  bucle» es una caida de NIVEL, no de una banda. La
                #  sonoridad de banda ancha es inmune al valle de batido
                #  -mueve el reparto entre bandas, no la suma- y es
                #  exactamente la magnitud que el oido llama «se apaga».
                #  Y NO DOS VENTANAS SINO TODAS, POR MINIMOS CUADRADOS.
                #
                #  Con las dos puntas la regla bajo de nueve hallazgos a dos
                #  -CUERDAS 2.05 dB y COLCHONES 1.61-, y esos dos seguian sin
                #  ser un fallo: siete sierras desafinadas BATEN tambien en
                #  potencia total -es lo que hace que un colchon respire- con
                #  periodo de segundos, o sea que dos puntas cualesquiera del
                #  cuerpo caen en fases distintas del batido y su diferencia
                #  es el batido, no la caida.
                #
                #  Una TENDENCIA se separa de una OSCILACION con la recta de
                #  minimos cuadrados sobre TODAS las vueltas: el batido, que
                #  da varias vueltas enteras dentro del cuerpo, se promedia a
                #  cero en el ajuste, y lo que queda en la pendiente es lo
                #  unico que de verdad «sigue cayendo». Se imprimen las dos
                #  cifras -la pendiente y el VAIVEN, que es el recorrido
                #  entre la vuelta mas fuerte y la mas floja- porque la
                #  segunda es la que explica la primera cuando alguien mire
                #  esto dentro de seis meses.
                #  LA VENTANA CORRE DE OCTAVO EN OCTAVO Y NO DE VUELTA EN
                #  VUELTA. Sigue durando una vuelta entera -que es lo que
                #  cancela el LFO, y eso no se toca- pero se solapa: con el
                #  salto de una vuelta salian TRES puntos en un cuerpo de un
                #  segundo, y una recta por tres puntos no promedia nada. Con
                #  el octavo salen del orden de treinta, y entonces el ajuste
                #  tiene con que separar la tendencia del vaiven.
                ls = []
                for a in range (salta, fin - q + 1, max (1, q // 8)):
                    v = loudness (cb[a:a + q])
                    if v > 1e-9: ls.append (20.0 * math.log10 (v))
                if len (ls) < 3: continue
                m  = (len (ls) - 1) / 2.0
                sxx = sum ((i - m) ** 2 for i in range (len (ls)))
                my  = sum (ls) / len (ls)
                sxy = sum ((i - m) * (v - my) for i, v in enumerate (ls))
                #  La pendiente se dice en dB DE PUNTA A PUNTA del cuerpo, que
                #  es la magnitud que alguien puede oir, y no en dB por vuelta.
                tendencias.append (((sxy / sxx if sxx > 0 else 0.0) * (len (ls) - 1),
                                    max (ls) - min (ls), zr[0]))

        #  EL VEREDICTO ES EL SIGNO, Y ESO ES LO QUE HACIA FALTA.
        #
        #  Llegado aqui la medida ya va por su tercera forma. Las dos
        #  primeras se retiraron con su cifra:
        #
        #    1. MAXIMO POR BANDAS: nueve de veinticuatro familias por encima
        #       del liston con la sintesis intacta -ACORDEON 13.48, LEADS
        #       12.55, CUERDAS 12.46, METALES 10.15...- y ninguna un fallo.
        #       Un valle de batido hunde UNA banda treinta decibelios sin
        #       mover el nivel. Es la regla del maximo de `paneles.py`, que
        #       se retiro con 124 hallazgos y ninguno real.
        #    2. SONORIDAD DE BANDA ANCHA ENTRE DOS PUNTAS: bajo a dos
        #       -CUERDAS 2.05, COLCHONES 1.61- pero dos puntas cualesquiera
        #       caen en fases distintas del batido lento, asi que su resta
        #       sigue siendo el batido.
        #    3. RECTA DE MINIMOS CUADRADOS sobre una ventana de una vuelta
        #       de LFO corriendo de octavo en octavo: **veintidos familias
        #       por debajo de 0.38 dB** y dos arriba, CUERDAS 2.63 y
        #       COLCHONES 2.32. Un orden de magnitud de separacion, que es
        #       justo lo que `limites.py` NO encontro y por lo que alli no
        #       hay veredicto.
        #
        #  Pero una recta sobre un cuerpo de un segundo tampoco distingue una
        #  envolvente que cae de MEDIO PERIODO de un batido de dos segundos
        #  -siete sierras a cinco cents de 220 Hz baten a 0.6 Hz-. Lo que si
        #  los distingue es el SIGNO EN LAS CINCO RAICES: el batido va con la
        #  frecuencia, asi que cada raiz lo coge en una fase distinta y los
        #  signos salen mezclados; una envolvente que no se congelo cae en
        #  las cinco, siempre hacia abajo. Por eso la regla pide las dos
        #  cosas -tamaño Y unanimidad- y no solo el tamaño.
        if tendencias:
            peor = max (abs (t) for t, _, _ in tendencias)
            vv   = max (v for _, v, _ in tendencias)
            baja = all (t < 0.0 for t, _, _ in tendencias)
            sube = all (t > 0.0 for t, _, _ in tendencias)
            di ("%-22s deriva: %.2f dB de tendencia (vaiven %.2f) en %d raices, "
                   "signos %s" % (etiq, peor, vv, len (tendencias),
                                  "".join ("-" if t < 0 else "+" for t, _, _ in tendencias)))
            #  ROTURA A PROPOSITO, HECHA, y con DOS intentos que se cuentan
            #  porque el primero enseña algo:
            #
            #    · Quitar la congelacion -pasarle `-1.0f` a `rinde` en vez
            #      del punto de bucle- NO la hace cantar: cero FALLA. No es
            #      que la regla no sirva, es que en el punto de bucle las
            #      envolventes YA estan asentadas, asi que congelarlas o no
            #      da casi la misma cola. Buen dato: dice que la congelacion
            #      no es lo unico que sostiene ese contrato.
            #    · La rampa explicita -bajar el cuerpo 3 dB de principio a
            #      fin- que ES el fenomeno que la regla busca: canta en
            #      **DOCE familias**, todas las que sostienen, con **1.33 a
            #      2.09 dB** y los cinco signos unanimes en todas. Sale por
            #      debajo de los 3 porque las ventanas no cubren el cuerpo
            #      entero -se salta el fundido de delante-, y lo que prueba
            #      la rotura no es el tamaño sino la UNANIMIDAD: con la
            #      sintesis intacta no hay una sola familia con los cinco
            #      signos iguales.
            #
            #  Y QUE BAJEN LOS PARCIALES, que es lo que el signo no aseguraba:
            #  con 384 presets y cinco raices, cinco signos iguales por azar
            #  salen uno de cada dieciseis. CUERDAS CELLO ENS lo hacia con 2.26
            #  dB de batido lento. Una envolvente mueve TODOS los parciales a la
            #  vez; un batido, cada uno por su lado. Mediana de la tendencia por
            #  parcial: CELLO ENS -0.02 dB, y -1.84 con una rampa de -3 encima.
            if (peor > DERIVA_DB and (baja or sube)
                and abs (derivaParciales (izq, der, zc)) > DERIVA_PARCIAL_DB):
                fallos.append ("%s: el cuerpo deriva %.2f dB de sonoridad dentro del "
                               "bucle en las %d raices y SIEMPRE en el mismo sentido "
                               "(liston %.1f): algo sigue moviendose ahi dentro y cada "
                               "vuelta lo reinicia"
                               % (etiq, peor, len (tendencias), DERIVA_DB))

        #  Y EL TERCER NUMERO: NINGUN ESCALON ENTRE CAPAS CONTIGUAS.
        #
        #  Los dos de arriba miden el RECORRIDO entero y saldrian iguales
        #  con dos capas que con tres: lo que la tercera capa arregla no es
        #  cuanto se abre el instrumento, es que no se abra de golpe.
        sons = []
        for c in range (CAPAS_):
            zc = [z for z in zs if z[1] == c]
            if not zc: continue
            sons.append (loudness2 (izq[zc[0][2]:zc[0][3]], der[zc[0][2]:zc[0][3]]))
        pasos = []
        for i in range (1, len (sons)):
            if sons[i - 1] > 1e-9 and sons[i] > 1e-9:
                pasos.append (20.0 * math.log10 (sons[i] / sons[i - 1]))
        if len (pasos) > 1:
            total = sum (pasos)
            peor  = max (abs (v) for v in pasos)
            cuota = (peor / total) if total > 1e-6 else 1.0
            di ("%-22s escalones: %s dB   (recorrido %.1f, el mayor se lleva %.0f%%)"
                   % (etiq, " ".join ("%+.2f" % v for v in pasos), total, 100.0 * cuota))
            if cuota > CAPA_REPARTO:
                fallos.append ("%s: un escalon se lleva el %.0f%% del recorrido de fuerza "
                               "(liston %.0f%%): las capas no estan repartidas"
                               % (etiq, 100.0 * cuota, 100.0 * CAPA_REPARTO))

        #  Y EL CUARTO: EL ESCALON DE TIMBRE TAMPOCO.
        #
        #  `CAPA_HZ` EXIGE que las capas suenen distinto de brillo -si no,
        #  es un fader con pasos- y `CAPA_REPARTO` exige que el salto de
        #  NIVEL este repartido. Que el salto de BRILLO lo este no lo pedia
        #  nadie: se exigia el escalon y no se medía su continuidad, que es
        #  media regla. Y el timbre es justo lo que NO se deshace al
        #  disparar -`Zona::fuerza` devuelve el volumen, y el filtro mas
        #  abierto se queda (`SampleBuffer.h:70-73`)-, asi que si hay un
        #  escalon audible al cruzar de capa, hoy sale por aqui y no por la
        #  regla de nivel.
        #
        #  MISMO NUMERO Y MISMA DERIVACION QUE SU HERMANA, y por la misma
        #  razon: un techo absoluto en «razon de agudos» confundiria una
        #  familia con mucho recorrido de timbre -que es lo que se quiere-
        #  con una que da un salto. Lo que se mide es el REPARTO.
        brillos = []
        for c in range (CAPAS_):
            zc2 = [z for z in zs if z[1] == c]
            if not zc2: continue
            brillos.append (agudos2 (izq[zc2[0][2]:zc2[0][3]], der[zc2[0][2]:zc2[0][3]]))
        pasosHz = []
        for i in range (1, len (brillos)):
            if brillos[i - 1] > 1e-6 and brillos[i] > 1e-6:
                pasosHz.append (20.0 * math.log10 (brillos[i] / brillos[i - 1]))
        if len (pasosHz) > 1:
            totalHz = sum (pasosHz)
            peorHz  = max (abs (v) for v in pasosHz)
            cuotaHz = (peorHz / totalHz) if abs (totalHz) > 1e-6 else 1.0
            di ("%-22s timbre:    %s dB   (recorrido %.1f, el mayor se lleva %.0f%%)"
                % (etiq, " ".join ("%+.2f" % v for v in pasosHz), totalHz,
                   100.0 * cuotaHz))
            #  Y CON SUELO, que es lo que la hermana de nivel no necesita
            #  y esta si. El recorrido de NIVEL va de 5.4 a 11.0 dB en las
            #  24 familias: ahi un escalon desigual siempre es audible. El
            #  de TIMBRE va de **1.3 dB en TUBOS BOURDON a 7.4 en PIANO
            #  ELEC**, y con 1.3 de recorrido el peor escalon posible son
            #  **0.86 dB**: la regla acusaba a TUBOS de llevarse el 67 %
            #  del recorrido y lo que describia era un cambio de brillo que
            #  no se oye. Un porcentaje de una cantidad inaudible no es un
            #  defecto.
            #
            #  El suelo NO es un numero nuevo: son los **0.98 dB** que ya
            #  vale `CAPA_HZ = 1.12`, el liston con el que esta casa
            #  declara que dos capas «suenan distinto de brillo». Por
            #  debajo de eso la propia regla de al lado dice que no hay
            #  diferencia; por encima, el reparto manda.
            if peorHz > 20.0 * math.log10 (CAPA_HZ) and cuotaHz > CAPA_REPARTO_HZ:
                fallos.append ("%s: un escalon de %.2f dB se lleva el %.0f%% del "
                               "recorrido de TIMBRE (liston %.0f%%, suelo %.2f dB): el "
                               "brillo cambia de golpe al cruzar de capa"
                               % (etiq, peorHz, 100.0 * cuotaHz, 100.0 * CAPA_REPARTO_HZ,
                                  20.0 * math.log10 (CAPA_HZ)))

        #  LAS CINCO OCTAVAS, EN SONORIDAD. La ganancia sale de una sola
        #  zona, asi que esto SI puede desmadrarse - y es lo que la linea de
        #  arriba no puede ver, porque los 384 salen clavados por
        #  construccion.
        porOctava = []
        #  LA CAPA DE LA QUE SALE LA GANANCIA, y no la numero 1.
        #
        #  Con dos capas eran la misma cosa; con tres, `q[1] == 1` es la del
        #  MEDIO y la ganancia se mide en la de arriba. La regla acusaba a
        #  CUERDA PULS de **12.4 dB entre sus octavas** y lo que comparaba era
        #  una capa que nadie habia igualado: medidas las de arriba, las cinco
        #  raices caen dentro de 1.4 dB. Que el escalon de una capa a otra sea
        #  parejo ya lo mira `CAPA_REPARTO`, que es su sitio.
        for z in [q for q in mapa if q[1] == CAPAS_ - 1]:
            porOctava.append ((z[0], loudness2 (izq[z[2]:z[3]], der[z[2]:z[3]])))
        vivos = [v for _, v in porOctava if v > 1e-9]
        if len (vivos) == len (porOctava) and vivos:
            salto = 20.0 * math.log10 (max (vivos) / min (vivos))
            di ("%-22s octavas: baila %.1f dB   (%s)"
                   % ("", salto, "  ".join ("%+d:%.3f" % (r, v) for r, v in porOctava)))
            if salto > OCTAVA_DB:
                fallos.append ("%s: la sonoridad baila %.1f dB entre sus octavas"
                               % (etiq, salto))
        else:
            fallos.append ("%s: alguna octava esta muda (%s)"
                           % (etiq, ["%.4f" % v for _, v in porOctava]))

        #  LAS OCTAVAS: +12 tiene que ser 0 DESPLAZADA.
        #  Una octava son BANDAS*ln2/ln(20000/30) bandas exactas.
        paso = int (round (BANDS * math.log (2.0) / math.log (20000.0 / 30.0)))
        z0 = [z for z in mapa if z[0] == 0  and z[1] == 1][0]
        z1 = [z for z in mapa if z[0] == 12 and z[1] == 1][0]
        s0 = bandas (x[z0[2]:z0[3]])
        s1 = bandas (x[z1[2]:z1[3]])
        #  Solo donde las dos tienen banda que comparar.
        recto  = sum ((s0[k] - s1[k]) ** 2 for k in range (BANDS - paso))
        movido = sum ((s0[k] - s1[k + paso]) ** 2 for k in range (BANDS - paso))
        #  Y SI LAS BANDAS DICEN QUE NO, DECIDE EL PEINE. Una vocal tiene los
        #  formantes QUIETOS -COROS BOYS, SOPRANO, WHISPER, E, I-: al subir una
        #  octava la nota sube y el espectro no, y comparar bandas acusa a la
        #  voz de ser una voz. La octava de arriba no tiene los armonicos
        #  impares de la de abajo: caen 19 dB en WHISPER y mas de 28 en las
        #  otras cuatro; la misma zona contra si misma, cero.
        if (movido >= recto and not (grab and d["familia"] in inarmMedida)
            and (impares (izq, der, z0, nota) - impares (izq, der, z1, nota)) < PEINE_DB):
            fallos.append ("%s: la octava de arriba no es la de abajo desplazada "
                           "(desplazada %.0f, sin desplazar %.0f)" % (etiq, movido, recto))

        #  LA COSTURA DEL BUCLE.
        if d["sostiene"]:
            for z in mapa:
                salto = abs (x[z[4]] - x[z[5] - 1])
                cerca = max (pendiente_local (x, z[4], 240),
                             pendiente_local (x, z[5] - 1, 240))
                if cerca > 1e-6 and salto > SALTO_MAX * cerca:
                    fallos.append ("%s: la vuelta del bucle de la raiz %+d capa %d salta "
                                   "%.4f contra %.4f de al lado: CLICK"
                                   % (etiq, z[0], z[1], salto, cerca))
                    break
        if d["sostiene"] and grab:
            v = int (0.030 * SR)
            for z in zc:
                e = [sum (map (operator.mul, izq[a:a + v], izq[a:a + v])) + sum (map (operator.mul, der[a:a + v], der[a:a + v]))
                     for a in range (z[4], z[5] - v + 1, v // 2)]
                k = int (0.110 * SR) // (v // 2)
                hondo = 10.0 * math.log10 ((min (e[-k:]) + 1e-20) / (min (e[:-k]) + 1e-20))
                if hondo < -BACHE_DB:
                    fallos.append ("%s: el bucle de la raiz %+d se hunde %.1f dB donde esta cosido "
                                   "(tope %.0f)" % (etiq, z[0], -hondo, BACHE_DB))
                    break
    return {"di": dichos, "fallos": fallos, "juzgados": juzgados}


def main():
    if not os.path.exists (APP):
        print ("FALLA  no hay binario: %s" % APP); return 1
    if not display_alive():
        print ("FALLA  no hay DISPLAY: arranca Xvfb :99"); return 1

    dirtemp = tempfile.mkdtemp (prefix="zati-instr-wav-")
    try:
        filas, extra = corre (dirtemp)
        if "error" in extra:
            print ("FALLA  la app no pudo escribir: %s" % extra["error"]); return 1
        if len (filas) != 384:
            print ("FALLA  salieron %d presets y son 384" % len (filas)); return 1

        fallos, medidas = [], []

        # ---- EL MAPA -----------------------------------------------------
        for d in filas:
            etiq = "%s %s" % (d["familia"], d["nombre"])
            grab = d.get ("grabado", 0)
            son_ = len (RAICES[grab]) * CAPAS[grab]
            if d["zonas"] != son_:
                fallos.append ("%s: %d zonas y son %d" % (etiq, d["zonas"], son_)); continue
            mapa = d["mapa"]
            raices = sorted (set (z[0] for z in mapa))
            if raices != RAICES[grab]:
                fallos.append ("%s: las raices son %s y tenian que ser %s" % (etiq, raices, RAICES[grab]))
            if sorted (set (z[1] for z in mapa)) != list (range (CAPAS[grab])):
                fallos.append ("%s: las capas son %s" % (etiq, sorted (set (z[1] for z in mapa))))
            #  Ventanas seguidas, sin solapes y dentro del buffer: un mapa que
            #  se sale no suena mal, suena a la zona de al lado.
            #
            #  Y CON LAS DOS MUESTRAS DE GUARDA EN MEDIO. Detras del final de una
            #  zona que da vueltas van escritas las dos primeras muestras de su
            #  cuerpo: `hermite4` mira una por delante y dos por detras, asi que
            #  sin ellas la ultima fraccion antes de dar la vuelta se interpolaba
            #  contra la octava de al lado. Ver `Sintes::kGuardas`. O sea que
            #  `ini` de la siguiente NO es `fin` de la anterior: son dos mas.
            #  Se comprueba que la separacion sea EXACTAMENTE esa, que es lo que
            #  distingue una guarda de un hueco.
            GUARDAS = 2
            prev = 0
            for z in mapa:
                if z[2] != prev or z[3] <= z[2] or z[3] > d["muestras"]:
                    fallos.append ("%s: ventana [%d,%d) rota (venia de %d, hay %d)"
                                   % (etiq, z[2], z[3], prev, d["muestras"]))
                    break
                if d["sostiene"] and not (z[2] <= z[4] < z[5] <= z[3]):
                    fallos.append ("%s: bucle [%d,%d) fuera de su ventana [%d,%d)"
                                   % (etiq, z[4], z[5], z[2], z[3]))
                    break
                if not d["sostiene"] and z[5] > z[4]:
                    fallos.append ("%s: no sostiene y trae bucle" % etiq); break

                #  Y EL BUCLE MIDE UN NUMERO ENTERO DE CICLOS DE SU RAIZ.
                #
                #  Es la comprobacion que faltaba y la que caza lo que se OIA.
                #  La costura ya se medi­a -y salia continua, porque el fundido
                #  cruzado la tapa- pero el fundido mezcla el final con el
                #  principio, y si el bucle no cae en un numero entero de ciclos
                #  esos dos trozos estan DESFASADOS: a 0.42 s clavados, un bajo
                #  de 32.7 Hz daba 13.735 ciclos, o sea 265 grados, y el
                #  fundamental se cancelaba. Medido: 13.8 dB de bache 21 ms
                #  despues de cada vuelta.
                if d["sostiene"] and not grab:
                    hz = 130.8127827 * (2.0 ** (z[0] / 12.0))
                    ciclos = (z[5] - z[4]) * hz / SR
                    sobra = abs (ciclos - round (ciclos))
                    if sobra > 0.02:
                        fallos.append ("%s: el bucle de la raiz %+d mide %.3f ciclos "
                                       "(%.0f grados de desfase al dar la vuelta)"
                                       % (etiq, z[0], ciclos, 360.0 * sobra))
                        break
                #  Y EL LFO CUADRA CON EL BUCLE, o esta congelado.
                #
                #  El LFO solo existe mientras se rinde: una vez la zona es un
                #  buffer, su movimiento esta horneado y dar vueltas lo repite
                #  igual. Si no cae en un numero entero de vueltas, la costura
                #  parte el movimiento por la mitad y eso se oye como un salto
                #  de TIMBRE una vez por vuelta. Ver `Sintes::largoBucle`.
                #
                #  Cero significa CONGELADO y es una respuesta: un LFO que no da
                #  ni una vuelta dentro del cuerpo no es deriva, es una rampa, y
                #  una rampa en bucle es un diente de sierra.
                if d["sostiene"] and len (z) >= 8:
                    lfoHz, bucleSeg = z[6], z[7]
                    if lfoHz > 0.0 and bucleSeg > 0.0:
                        vueltas = lfoHz * bucleSeg
                        sobra = abs (vueltas - round (vueltas))
                        if sobra > LFO_SOBRA:
                            fallos.append ("%s: el LFO de la raiz %+d da %.4f vueltas por bucle "
                                           "(sobra %.4f, liston %.3f)"
                                           % (etiq, z[0], vueltas, sobra, LFO_SOBRA))
                            break

                prev = z[3] + GUARDAS

        # ---- LOS 384, UNO A UNO ------------------------------------------
        grabados = sum (1 for d in filas if d.get ("grabado", 0))
        print ("grabados: %d de %d   (minimo %d)" % (grabados, len (filas), GRABADOS_MIN))
        if grabados < GRABADOS_MIN:
            fallos.append ("solo %d presets salen de una grabacion y son %d como poco: "
                           "o la tabla se rompio, o los ogg no estan" % (grabados, GRABADOS_MIN))

        descs = []
        peorDC = (-999.0, "")
        peorArr, peorFilo = (0.0, ""), (0.0, "")
        filos = 0
        inarms = {}
        for d in filas:
            f, p = d["fam"], d["pre"]
            etiq = "%s %s" % (d["familia"], d["nombre"])
            x = load (os.path.join (dirtemp, "ref-%02d-%02d.wav" % (f, p)))
            if not x:
                fallos.append ("%s: no escribio audio" % etiq); continue
            pico = max (abs (v) for v in x)
            son  = loudness (x)
            descs.append ((f, etiq, descriptor (x)))
            medidas.append ((etiq, pico, son))
            if pico < MIN_PEAK: fallos.append ("%s mudo (pico %.4f)" % (etiq, pico))
            if son  < MIN_LOUD: fallos.append ("%s no suena (sonoridad %.4f)" % (etiq, son))
            if pico > MAX_PEAK: fallos.append ("%s sin margen (pico %.3f)" % (etiq, pico))

            #  DC DEL CUERPO, contra su propio pico. Se mide DESDE el punto de
            #  bucle: el ataque de una campana tiene un desplazamiento legitimo
            #  mientras el filtro se asienta, y medirlo entero seria acusar a la
            #  fisica. Ver DC_DBFS.
            zref = [z for z in d["mapa"] if z[1] == CAPAS[d.get ("grabado", 0)] - 1 and z[0] == 0]
            ini  = (zref[0][4] - zref[0][2]) if (zref and d["sostiene"]) else 0
            cuerpo = x[ini:] if ini < len (x) - 16 else x
            media = sum (cuerpo) / float (len (cuerpo))
            dc = 20.0 * math.log10 (max (1e-12, abs (media)) / max (1e-12, pico))
            if dc > DC_DBFS:
                fallos.append ("%s: %.1f dBFS de continua (liston %.0f)" % (etiq, dc, DC_DBFS))
            if dc > peorDC[0]: peorDC = (dc, etiq)

            #  EL CHASQUIDO DE ENTRADA Y EL DE SALIDA. Ver MAX_START/MAX_EDGE.
            #
            #  EL ARRANQUE SE JUZGA SIEMPRE y el FILO solo en lo que NO
            #  sostiene, y esto es la prueba corregida antes de creerla.
            #
            #  La primera version juzgaba los dos en los 384 y salio con
            #  **461 fallos, de los que 40 impresos eran TODOS de filo**: el
            #  peor 0.1239 en CUERDAS MARCATO contra un liston de 0.02, y
            #  BAJOS, SUBS, ORGANOS y CUERDAS enteras dentro. Cuatro familias
            #  que sostienen no pueden estar las cuatro rotas de la misma
            #  forma: primero se duda de la prueba.
            #
            #  Y la prueba estaba mal. El WAV que se mide aqui es la zona de
            #  referencia RECORTADA de `Z.ini` a `Z.fin`, y en una familia que
            #  sostiene ese final no es un final: es el `bucleFin` de
            #  `Sintes.cpp:1930-1931`, el punto por el que el motor vuelve al
            #  `bucleIni`. Exigirle que acabe en cero es exigir que una onda
            #  sostenida no se pueda buclar. Esa costura YA tiene juez —el
            #  salto `bucleFin`→`bucleIni` contra `SALTO_MAX`— y es el juez
            #  correcto porque mide el ESCALON entre los dos extremos y no el
            #  valor de uno.
            #
            #  Lo que no sostiene se rinde entero (`Sintes.cpp:1822-1827`,
            #  `bucleIni = bucleFin = 0`): ahi la voz llega al ultimo sample y
            #  para, asi que el ultimo valor SI es un flanco y SI se oye.
            arr, filo = abs (x[0]), abs (x[-1])
            if arr  > peorArr[0]:  peorArr  = (arr, etiq)
            if arr > MAX_START:
                fallos.append ("%s: arranca en %.4f y eso es un chasquido (liston %.2f)"
                               % (etiq, arr, MAX_START))
            if not d["sostiene"]:
                filos += 1
                if filo > peorFilo[0]: peorFilo = (filo, etiq)
                if filo > MAX_EDGE:
                    fallos.append ("%s: acaba en %.4f y eso es un chasquido (liston %.2f)"
                                   % (etiq, filo, MAX_EDGE))

            #  LA INARMONICIDAD, Y EL CAMPO `forma` QUE NADIE LEIA.
            #
            #  `forma` viaja en las 384 lineas del volcado desde que existe
            #  (`MainComponent_Audit.cpp`) y no tenia un solo lector en todo
            #  `Tests/` — la misma figura que `cuerpoLetra` en la tanda 33. Se
            #  lee aqui porque es lo que permite ver de un vistazo si la que se
            #  sale es una TECNICA entera y no un preset suelto.
            nota = RAIZ_HZ * 2.0 ** d.get ("octava", 0)
            ia = inarmonico (x, nota if d.get ("grabado", 0) else afina (x, nota)[0])
            inarms.setdefault (d["familia"], []).append ((ia, d.get ("forma", -1)))

        print ("continua: la peor %.1f dBFS (%s)" % (peorDC[0], peorDC[1]))
        print ("filos: el peor arranque %.4f (%s) en %d   el peor final %.4f (%s) "
               "en los %d que no sostienen   (liston %.2f)"
               % (peorArr[0], peorArr[1], len (filas),
                  peorFilo[0], peorFilo[1], filos, MAX_START))
        if filos == 0:
            fallos.append ("la regla del filo no juzgo ni un preset: o no queda una "
                           "familia que no sostenga, o `sostiene` dejo de venir")

        # ---- LA LISTA DE INARMONICAS, CONTRASTADA -------------------------
        #
        #  Se juzga por FAMILIA y con la mediana de sus dieciseis, que es lo que
        #  la lista declara: la lista dice «CAMPANAS», no «CAMPANAS preset 7».
        inarmMedida = set()
        for fam, vs in sorted (inarms.items()):
            ms = sorted (v for v, _ in vs)
            med = ms[len (ms) // 2]
            forma = vs[0][1]
            if med > INARM_CENTS: inarmMedida.add (fam)
            print ("%-12s inarmonico: %5.1f cents de media en los parciales 2..6   "
                   "(forma %2d, %s)"
                   % (fam, med, forma, "INARMONICA" if med > INARM_CENTS else "armonica"))
        print ("inarmonicas por medida: %s  (liston %.0f cents)"
               % (", ".join (sorted (inarmMedida)) or "ninguna", INARM_CENTS))
        if not inarmMedida:
            fallos.append ("ni una familia pasa de %.0f cents: o la sintesis perdio las "
                           "inarmonicas, o `inarmonico` dejo de medir" % INARM_CENTS)

        # ---- EL COSTE, EN PROPORCION -------------------------------------
        msRef = extra.get ("msVara", 0.0)
        mss = sorted (d["ms"] for d in filas)
        if msRef > 0.01 and mss:
            med  = mss[len (mss) // 2] / msRef
            peor = mss[-1] / msRef
            print ("coste: mediana x%.1f (%.0f ms)   peor x%.1f (%.0f ms)   "
                   "(la vara %.1f ms)"
                   % (med, mss[len (mss) // 2], peor, mss[-1], msRef))
            if med > COSTE_MED:
                fallos.append ("sintetizar cuesta x%.1f la mediana (liston x%.0f)" % (med, COSTE_MED))
            if peor > COSTE_PEOR:
                fallos.append ("el preset mas caro cuesta x%.1f (liston x%.0f)" % (peor, COSTE_PEOR))

        # ---- EL ANCHO DE LOS 384 -----------------------------------------
        peorR, peorMono, quienR, quienMono = -1.0, 99.0, "", ""
        for d in filas:
            f, p = d["fam"], d["pre"]
            etiq = "%s %s" % (d["familia"], d["nombre"])
            #  BAJOS y SUBS son el mismo canal dos veces: se guardan en uno solo
            #  (rendimiento#10), y todo lo demas va en dos.
            hay, toca = d.get ("canales", 1), 1 if f in MONO_FAMS else 2
            if hay != toca:
                fallos.append ("%s: la muestra sale con %d canal y son %d" % (etiq, hay, toca))
                continue
            izq, der = carga2 (os.path.join (dirtemp, "ref-%02d-%02d.wav" % (f, p)))
            r, mono = ancho (izq, der)
            if f in MONO_FAMS:
                if r < MONO_R_MIN:
                    fallos.append ("%s tenia que ser mono bit a bit y mide r=%.6f" % (etiq, r))
                if mono < -0.001:
                    fallos.append ("%s pierde %.3f dB al sumarse en mono" % (etiq, mono))
                continue
            #  Y EL LISTON DE ARRIBA NO SE LE PIDE A LO QUE ES UN SENO.
            #
            #  `r <= 0.98` dice «los dos canales no pueden ser el mismo canal», y
            #  eso solo tiene sentido donde hay ALGO PLURAL que repartir. MAZOS
            #  SOFT MAL es un seno con dos inarmonicos al 28 % y un golpe de
            #  baqueta del 5 %: los inarmonicos ya salen uno a cada lado del todo
            #  y aun asi mide **r = 0.9804**, porque lo que manda es el
            #  fundamental, que esta centrado. Un seno no se puede ensanchar sin
            #  moverle la fase, y moverle la fase es justo lo que esta casa no
            #  hace -se cancela al sumar en mono-.
            #
            #  El guardia se MIDE, no se escribe una lista de familias: si una
            #  sola banda de tercio de octava se lleva mas del 80 % de la energia,
            #  el preset es un tono y no tiene nada que repartir.
            esp = bandas (izq)
            top = max (esp)
            conc = sum (1.0 for v in esp if v > top - 7.0) <= 1
            if r > ANCHO_R_MAX and not conc:
                fallos.append ("%s no tiene ancho: r=%.4f (liston %.2f)" % (etiq, r, ANCHO_R_MAX))
            if mono < ANCHO_MONO:
                fallos.append ("%s se cae %.2f dB al sumarse en mono (liston %.1f)"
                               % (etiq, mono, ANCHO_MONO))
            if r > peorR:       peorR, quienR = r, etiq
            if mono < peorMono: peorMono, quienMono = mono, etiq
        print ("ancho: r peor %.4f (%s)   mono peor %+.2f dB (%s)"
               % (peorR, quienR, peorMono, quienMono))

        #  LOS 384 ENTRE SI. Sale clavado a cero casi siempre porque la
        #  ganancia se calcula para dejarlo asi: lo que esta linea caza no es un
        #  desajuste de mezcla sino que el limitador de aplicaGanancia MUERDA -
        #  un preset que necesita mucha ganancia se dobla en el codo y se queda
        #  corto, y entonces si baila. La que mide de verdad es la de octavas,
        #  mas abajo.
        sons = [m[2] for m in medidas if m[2] > 1e-9]
        if sons:
            spread = 20.0 * math.log10 (max (sons) / min (sons))
            print ("sonoridad: baila %.1f dB entre los 384" % spread)
            if spread > MAX_LOUD_SPREAD_DB:
                fallos.append ("la sonoridad baila %.1f dB entre el mas y el menos sonoro" % spread)

        # ---- QUE NO HAYA DOS IGUALES -------------------------------------
        pares = []
        for i in range (len (descs)):
            for j in range (i + 1, len (descs)):
                #  El indice de familia viaja con el par: la etiqueta es
                #  "FAMILIA NOMBRE" y hay familias de dos palabras -CUERDA
                #  PULS, PIANO ELEC-, asi que deducir la familia partiendo el
                #  rotulo por el primer espacio las parte por la mitad.
                pares.append ((distancia (descs[i][2], descs[j][2]),
                               descs[i][0] == descs[j][0], descs[i][1], descs[j][1],
                               descs[i][0]))
        pares.sort (key=lambda t: t[0])
        for dist, misma, a, b, _fam in pares:
            liston = PAR_PRE if misma else PAR_FAM
            if dist < liston:
                fallos.append ("%s y %s son el mismo sonido (%.2f dB, liston %.1f)"
                               % (a, b, dist, liston))
        print ("pares: %d, el mas cercano %.2f dB (%s / %s), mediana %.2f"
               % (len (pares), pares[0][0], pares[0][2], pares[0][3],
                  pares[len (pares) // 2][0]))
        for dist, misma, a, b, _fam in pares[:5]:
            print ("   %6.2f dB  %-24s %-24s %s" % (dist, a, b, "misma familia" if misma else ""))

        #  Y EL CARACTER DE CADA FAMILIA POR SEPARADO, que es lo que la cifra
        #  global esconde: "el par mas cercano de las 384" es UNA familia, y
        #  las otras veintitres pueden estar planas sin que se note. Aqui sale
        #  el par mas cercano DENTRO de cada una, ordenado, y la de arriba es
        #  la que hay que reescribir cuando la queja sea "los presets suenan
        #  todos igual". Se publica siempre, como el histograma de aire: un
        #  numero que sube es lo unico que convierte "mas personalidad" en algo
        #  que se puede comprobar.
        porFamilia = {}
        for dist, misma, a2, b2, fam in pares:
            if not misma: continue
            if fam not in porFamilia: porFamilia[fam] = (dist, a2, b2)
        orden = sorted (porFamilia.items(), key=lambda kv: kv[1][0])
        print ("caracter dentro de cada familia, de la mas plana a la mas variada:")
        for fam, (dist, a2, b2) in orden:
            print ("   %6.2f dB  %s / %s" % (dist, a2, b2))

        # ---- ESTRUCTURA: capas, octavas y bucle --------------------------
        #
        #  LAS 384 Y NO LAS 24. Ver `estructura` para el porque y para el troceado.
        #  Lo que se imprime sigue siendo el preset 0 de cada familia -la misma
        #  tabla de veinticuatro filas que se lleva mirando desde la tanda 10- y
        #  lo que se JUZGA son las 384. Imprimir las 384 serian dos mil renglones
        #  por corrida y la tabla dejaria de leerse; un fallo se imprime siempre,
        #  venga del preset que venga, porque `fallos` no pasa por este filtro.
        #
        #  Y CADA FAMILIA EN SU PROCESO (`--estructura`), tantas a la vez como
        #  nucleos: render y juicio van juntos y no comparten nada. En serie
        #  eran quince minutos.
        juzgados = 0
        fams = sorted (set (d["fam"] for d in filas))
        def una (f):
            dd = os.path.join (dirtemp, "fam-%02d" % f)
            os.mkdir (dd)
            try:
                r = subprocess.run ([sys.executable, os.path.abspath (__file__),
                                     "--estructura", str (f), dd] + sorted (inarmMedida),
                                    capture_output=True, text=True, timeout=1800)
                try:    return json.loads (r.stdout)
                except Exception:
                    return {"di": [], "juzgados": 0,
                            "fallos": ["familia %d: el juez se cayo: %s" % (f, r.stderr[-300:])]}
            finally: shutil.rmtree (dd, ignore_errors=True)
        with cf.ThreadPoolExecutor (max_workers=os.cpu_count() or 2) as ex:
            for r in ex.map (una, fams):
                for l in r["di"]: print (l)
                fallos += r["fallos"]
                juzgados += r["juzgados"]

        #  LA COBERTURA SE IMPRIME, que es lo que permite que una rotura la
        #  mueva. Reponer el `if d["pre"] != 0: continue` deja este numero en 24
        #  y la prueba sigue diciendo OK: sin el renglon, esa rotura no la ve
        #  nadie —es el mismo agujero que la tanda 33 encontro con las bandas—.
        print ("estructura: %d presets juzgados de %d  (capas, reparto, afinacion, "
               "deriva, octavas y costura)" % (juzgados, len (filas)))
        if juzgados < len (filas):
            fallos.append ("las reglas de estructura solo juzgaron %d de %d presets"
                           % (juzgados, len (filas)))

        # ---- QUE VUELVA SIENDO UN INSTRUMENTO --------------------------
        v = extra.get ("vuelta")
        if v is None:
            fallos.append ("no hay linea de vuelta: el proyecto no se probo")
        else:
            esperado = 3 * 16 + 5
            print ("vuelta: receta %d (esperada %d)  familia %d preset %d  %d zonas  "
                   "escribe wav %d" % (v["receta"], esperado, v["fam"], v["pre"],
                                       v["zonas"], v["escribeWav"]))
            if v["receta"] != esperado:
                fallos.append ("el proyecto guardo la receta %d y era la %d"
                               % (v["receta"], esperado))
            if v["fam"] != 3 or v["pre"] != 5:
                fallos.append ("volvio como familia %d preset %d y era 3/5" % (v["fam"], v["pre"]))
            if v["zonas"] not in [len (RAICES[g]) * CAPAS[g] for g in (0, 1)]:
                fallos.append ("volvio con %d zonas: ya no es un instrumento" % v["zonas"])
            if v["escribeWav"]:
                fallos.append ("el pad escribiria su audio a disco: son 2 MB por pad "
                               "para devolver algo que ya no seria un instrumento")

        # ---- MOVER UN MANDO NO PARA LA INTERFAZ (Tribunal 2026-09, 4.2) --
        #
        #  Soltar un mando de la ficha re-sintetizaba en el hilo de mensajes:
        #  473 ms de mediana y 1610 el peor. Ahora va a la hebra de sintesis y
        #  la llamada vuelve en nada; el pad acaba con un buffer NUEVO de la
        #  misma familia y conserva su recorte.
        rs = extra.get ("resintesis")
        if rs is None:
            fallos.append ("no hay linea de resintesis: el mando no se probo")
        else:
            print ("resintesis: %d ms del hilo de mensajes (tope %d)  nuevo %d  familia %d  inicio %.2f"
                   % (rs["ms"], TOPE_RESINTESIS_MS, rs["nuevo"], rs["fam"], rs["inicio"]))
            if rs["ms"] > TOPE_RESINTESIS_MS:
                fallos.append ("resintesis: %d ms del hilo de mensajes al soltar un mando, tope %d"
                               % (rs["ms"], TOPE_RESINTESIS_MS))
            if rs["nuevo"] != 1 or rs["fam"] != 3:
                fallos.append ("resintesis: el pad no acabo con un buffer nuevo de la familia 3")
            if abs (rs["inicio"] - 0.25) > 1e-3:
                fallos.append ("resintesis: el recorte se perdio (inicio %.2f y era 0.25)" % rs["inicio"])

        # ---- Y CARGAR UN INSTRUMENTO TAMPOCO PARA LA INTERFAZ --------------
        #
        #  Llego del telefono: con un ritmo montado, cargar el GRAND tardo SIETE
        #  SEGUNDOS y saco el cuadro de «no responde» de Android. No era el
        #  render -eso corre en la hebra de sintesis desde antes de la Tanda
        #  27-: era lo que el gesto hace despues de pedirlo, en el hilo de
        #  mensajes, y sobre todo `refreshPad` llamando a la vuelta entera de la
        #  rejilla.
        #
        #  CON TRES CIFRAS Y NO UNA, y la del medio es la que importa: «ms» dice
        #  que tarda, `tintes` dice por que. Y con la app LLENA, que es como lo
        #  sufrio la persona.
        cg = extra.get ("cargar") or {}
        if not cg:
            fallos.append ("no hay lineas de cargar: el gesto no se probo")
        for gesto in ("navegador", "ficha"):
            d = cg.get (gesto)
            if d is None:
                fallos.append ("cargar: falta el gesto «%s»" % gesto)
                continue
            print ("cargar %-10s %4d ms del hilo de mensajes (tope %d)   "
                   "%d refrescos (tope %d), %d tintes (tope %d)   deshacer %d ms   %d pads llenos"
                   % (gesto, d["ms"], TOPE_CARGAR_MS, d["refrescos"], TOPE_REFRESCOS,
                      d["tintes"], TOPE_TINTES, d["undo_ms"], d["llenos"]))
            if d["llenos"] < 16:
                fallos.append ("cargar %s: se midio con %d pads llenos, y la queja"
                               " llego con la app llena" % (gesto, d["llenos"]))
            if d["ms"] > TOPE_CARGAR_MS:
                fallos.append ("cargar %s: %d ms del hilo de mensajes, tope %d"
                               % (gesto, d["ms"], TOPE_CARGAR_MS))
            if d["refrescos"] > TOPE_REFRESCOS:
                fallos.append ("cargar %s: %d refrescos de pad, tope %d - mas de una"
                               " pasada por la rejilla para cambiar un pad"
                               % (gesto, d["refrescos"], TOPE_REFRESCOS))
            if d["tintes"] > TOPE_TINTES:
                fallos.append ("cargar %s: %d toques al modo tecla de la rejilla, tope %d"
                               " - la vuelta entera desde cada pad"
                               % (gesto, d["tintes"], TOPE_TINTES))

        # ---- EL CIERRE CON UNA SINTESIS EN VUELO (Tribunal 2026-09, 3.2) --
        #
        #  Los miembros se destruyen al reves de como se declaran: con el pool
        #  delante del buzon, cerrar la app con una sintesis en vuelo destruia
        #  `sintesHechos` y `sintesLock` y DESPUES esperaba a la hebra, que al
        #  acabar escribia en los dos. Sin ASan en este banco eso no se ve
        #  correr, asi que se mide donde vive: el orden en la cabecera.
        cab = open (os.path.join (os.path.dirname (os.path.abspath (__file__)),
                                  "..", "Source", "MainComponent.h")).read()
        pos = {k: cab.find (k) for k in ("juce::ThreadPool sintesPool",
                                         "juce::CriticalSection  sintesLock",
                                         "std::vector<Rendido>   sintesHechos")}
        print ("cierre: sintesPool en %d, sintesLock en %d, sintesHechos en %d"
               % (pos["juce::ThreadPool sintesPool"], pos["juce::CriticalSection  sintesLock"],
                  pos["std::vector<Rendido>   sintesHechos"]))
        if min (pos.values()) < 0 or pos["juce::ThreadPool sintesPool"] < max (
                pos["juce::CriticalSection  sintesLock"], pos["std::vector<Rendido>   sintesHechos"]):
            fallos.append ("cierre: sintesPool se declara antes que su buzon - al cerrar con una "
                           "sintesis en vuelo, la hebra escribe en memoria ya soltada")

        # ---- EL DESTINO SE ELIGE ---------------------------------------
        #
        #  Era el pad del mismo numero que la familia dentro del banco D, asi
        #  que todo lo demas sale verde con el destino clavado: el instrumento
        #  carga, suena, vuelve del proyecto y ocupa un pad. Lo unico que lo
        #  separa es pedir un pad que NO sea el suyo.
        de = extra.get ("destino")
        if de is None:
            fallos.append ("no hay linea de destino: no se probo elegir el pad")
        else:
            print ("destino: pedido %d, fue al %d (clavado daria %d)"
                   % (de["pedido"], de["fue"], de["clavado"]))
            if de["fue"] != de["pedido"]:
                fallos.append ("se pidio el pad %d y el instrumento fue al %d"
                               % (de["pedido"], de["fue"]))
            #  Y la otra mitad: que el pedido no coincida con el clavado, o la
            #  comprobacion de arriba pasaria tambien con el destino fijo.
            if de["pedido"] == de["clavado"]:
                fallos.append ("la prueba pide justo el pad clavado (%d): no mide nada"
                               % de["pedido"])

        # ---- LA RECETA ES DEL PAD --------------------------------------
        #
        #  Los dieciseis por dieciseis eran una tabla de SOLO LECTURA: la ficha
        #  podia pasar de un preset al siguiente y no habia una sola forma de
        #  tocar ninguno. Un instrumento que no se toca es un sample con
        #  nombre.
        #
        #  CON DOS CIFRAS Y NO UNA. «Mover un mando cambia el audio» lo cumple
        #  tambien un codigo que rinde algo distinto cada vez -y entonces
        #  VOLVER no devolveria nada-, y «volver deja el mismo audio» lo cumple
        #  un mando que no esta conectado. Bit a bit y no por nivel: la
        #  sintesis iguala la sonoridad por octava, asi que «casi el mismo
        #  pico» es justo lo que dejaria pasar una receta que no llega al
        #  oscilador.
        rc = extra.get ("receta")
        if rc is None:
            fallos.append ("no hay linea de receta: nadie mide si los doce mandos hacen algo")
        else:
            print ("\nreceta movida: %d muestras cambian al mover el mando, "
                   "%d al volver a la fila" % (rc["suena"], rc["vuelve"]))
            print ("y del fichero vuelven %s mandos, audio %d muestras de diferencia"
                   % (rc["mandos"], rc["audio"]))
            if rc["suena"] <= 0:
                fallos.append ("mover un mando de la receta no cambia una sola muestra: "
                               "los ocho no llegan al oscilador")
            if rc["vuelve"] != 0:
                fallos.append ("VOLVER no devuelve la fila de la tabla: %d muestras "
                               "de diferencia" % rc["vuelve"])
            #  Y LA IDA Y VUELTA POR EL FICHERO, por el camino de verdad -el
            #  trabajo troceado, que es quien rinde los pads al abrir-. Las dos
            #  mitades: los ocho numeros y el AUDIO. Solo los numeros lo cumple
            #  un lector que los guarda y sintetiza la fila igualmente, que es
            #  exactamente lo que pasaba mientras la receta se leia en
            #  `applyState` -o sea DESPUES de rendir los pads-.
            a, b = rc["mandos"].split ("/")
            if a != b:
                fallos.append ("del fichero vuelven %s mandos de la receta" % rc["mandos"])
            if not rc["movida"]:
                fallos.append ("la receta vuelve del fichero y el pad no se sabe movido: "
                               "VOLVER no aparecera y el proyecto siguiente no la guardara")
            if rc["audio"] != 0:
                fallos.append ("el pad vuelve del fichero sonando distinto: %d muestras "
                               "-se rindio la fila de la tabla y no la receta-" % rc["audio"])

        # ---- LA PESTAÑA PAD ABRE LO QUE EL PAD ES ----------------------
        #
        #  Ninguna de las catorce reglas de expo.py puede verlo: una pestaña
        #  que abre la ficha equivocada se maqueta perfecta. Y con DOS cifras,
        #  que una se engaña: QUE ficha queda abierta *y* si la pestaña se
        #  queda ENCENDIDA - «abre la del instrumento» lo cumple igual un
        #  camino que se salta `openSheet`, y entonces la fila de la cara dice
        #  que no hay ninguna ficha abierta con una delante.
        pe = extra.get ("pestana")
        if pe is None:
            fallos.append ("no hay linea de pestana: nadie mide que abre PAD")
        else:
            print ("\nla pestana PAD: con una muestra abre %s (tapa %d), con un "
                   "instrumento %s (tapa %d), y la puerta vuelve a %s"
                   % (pe["normal"], pe["tapaN"], pe["instrumento"], pe["tapaI"], pe["vuelta"]))
            if pe["normal"] != "pad":
                fallos.append ("con una muestra la pestana PAD abre %s" % pe["normal"])
            if pe["instrumento"] != "vst":
                fallos.append ("con un instrumento la pestana PAD abre %s y no su ficha"
                               % pe["instrumento"])
            if not pe["tapaN"] or not pe["tapaI"]:
                fallos.append ("la pestana se queda apagada con su ficha delante: "
                               "la cara dice que no hay ninguna abierta")
            if pe["vuelta"] != "pad":
                fallos.append ("la puerta de la ficha del instrumento no lleva a EL PAD: "
                               "la ganancia, el pan y el filtro se quedan sin camino")

        # ---- Y MANTENER ABRE LA MISMA FICHA -----------------------------
        #
        #  «Cuando mantienes el pad para entrar en ajustes, como en pad cuando
        #  es un sonido, pero cuando es un instrumento, no funciona»: quince
        #  pads hacian una cosa y el del instrumento otra. Ninguna de las
        #  quince reglas de expo.py puede verlo — un pad al que le falta un
        #  gesto se maqueta perfecto.
        #
        #  CUATRO cifras, que una sola se engaña por los dos lados: que el pad
        #  este en modo TECLA -o sea que se mide el caso que fallaba-, que el
        #  reloj se ARME -y no que alguien llame a onHold, que es donde el
        #  fallo no existe-, que abra la ficha del instrumento, y que la NOTA
        #  no se pague por ello: suena con la ficha delante y se suelta al
        #  levantar el dedo.
        ma = extra.get ("mantener")
        if ma is None:
            fallos.append ("no hay linea de mantener: nadie mide el gesto en un instrumento")
        else:
            print ("\nmantener un pad de instrumento: tecla %d, reloj armado %d, abre %s, "
                   "suena %d voces con la ficha delante y %d al soltar"
                   % (ma["tecla"], ma["armado"], ma["ficha"], ma["sonando"], ma["al_soltar"]))
            if not ma["tecla"]:
                fallos.append ("el pad del instrumento no esta en modo tecla: "
                               "esta prueba no mide el caso que fallaba")
            if not ma["armado"]:
                fallos.append ("mantener un pad de instrumento no arma el reloj: "
                               "el gesto no existe ahi")
            if ma["ficha"] != "vst":
                fallos.append ("mantener un pad de instrumento abre %s y no su ficha"
                               % ma["ficha"])
            if ma["sonando"] < 1:
                fallos.append ("abrir la ficha corta la nota: %d voces con el dedo encima"
                               % ma["sonando"])
            if ma.get ("lector", 0) < 1:
                fallos.append ("el toque del lector en un pad de instrumento no suena (accesibilidad#25)")
            if ma["al_soltar"] != 0:
                fallos.append ("al soltar quedan %d voces: la ficha se comio el suelta"
                               % ma["al_soltar"])

        # ---- Y LAS TRES PUERTAS DEL REPARTO -----------------------------
        #
        #  «La mayoria de opciones y botones de envios o cosas que hay en pad
        #  settings y no hay en la pantalla del plugin instrumento». Son
        #  PUERTAS y no copias: los nueve deslizadores siguen teniendo un dueño
        #  -EL PAD- y su puerta en la cabecera. Lo que no tenia camino es el
        #  reparto, que estaba a TRES toques.
        pu = extra.get ("puertas")
        if pu is None:
            fallos.append ("no hay linea de puertas: nadie mide el reparto desde el instrumento")
        else:
            print ("las tres puertas: %s, RACK -> %s, PIANO -> %s, y el canal abre su rejilla %d"
                   % (pu["canal"], pu["rack"], pu["piano"], pu["picker"]))
            if not pu["hay"]:
                fallos.append ("la ficha del instrumento no trae las tres puertas del reparto")
            if pu["rack"] != "rack":
                fallos.append ("la puerta RACK de la ficha del instrumento abre %s" % pu["rack"])
            if pu["piano"] != "piano":
                fallos.append ("la puerta PIANO de la ficha del instrumento abre %s" % pu["piano"])
            if not pu["picker"]:
                fallos.append ("la puerta CANAL no abre la rejilla de canales")
            #  Y LAS DOS DICEN LO MISMO, que es lo que separa dos puertas de dos
            #  reglas: el rotulo del canal se escribe en un sitio o un dia una
            #  de las dos se queda vieja.
            if pu["canal"] != pu["canalPad"]:
                fallos.append ("las dos tapas de canal no dicen lo mismo: «%s» en el "
                               "instrumento y «%s» en EL PAD" % (pu["canal"], pu["canalPad"]))

        # ---- LA FICHA ABRE EN EL PAD DEL QUE VIENES ---------------------
        #
        #  Llego del telefono: «seleccionas el pad seis y le das a CARGAR; se
        #  abre la pestaña, le das INSTRUMENTO y se te abre automaticamente en
        #  el cuarenta y nueve». Era exacto y de una linea: `openInstSheet` no
        #  leia `selectedPad` en ninguna, asi que la ficha abria con lo que
        #  `instDestPad` llevara dentro, y su unico valor de arranque era el
        #  literal 48 -que se pinta «PAD 49»-.
        #
        #  CON CUATRO CIFRAS, que cada una sola se engaña:
        #   - `destino == vengoDe` es lo que se pidio;
        #   - `vengoDe != 48` porque pedir justo el pad clavado sale verde con
        #     el fallo puesto;
        #   - `lleno == 1` porque la frase dice *este libre o no*: con un pad
        #     vacio, sembrar con `firstEmptyPad` pasaria igual;
        #   - y `banco == destino / 16`, que es la invariante que `instg`
        #     rompia cuando el banco se guardaba aparte.
        ab = extra.get ("abre")
        if ab is None:
            fallos.append ("no hay linea de abre: nadie mide con que pad abre la ficha")
        else:
            print ("\nvengo del pad %d (lleno %d) y la ficha abre en el %d, banco %d (ficha %d)"
                   % (ab["vengoDe"], ab["lleno"], ab["destino"], ab["banco"], ab["abierta"]))
            if not ab["abierta"]:
                fallos.append ("el gesto no dejo abierta la ficha de instrumentos: no mide nada")
            if ab["destino"] != ab["vengoDe"]:
                fallos.append ("vengo del pad %d y la ficha abre en el %d"
                               % (ab["vengoDe"] + 1, ab["destino"] + 1))
            if ab["vengoDe"] == 48:
                fallos.append ("la prueba viene justo del pad clavado: no mide nada")
            if not ab["lleno"]:
                fallos.append ("el pad del que se viene esta vacio: «este libre o no» "
                               "no se estaria midiendo")
            if ab["banco"] != ab["destino"] // 16:
                fallos.append ("banco %d con destino %d: el banco no se deriva del pad"
                               % (ab["banco"], ab["destino"]))

        # ---- OIR UNA TECLA SUENA EL PAD COMO ESTA AFINADO ---------------
        #
        #  `abreVst` ponia la base del teclado en la octava de `padPitch` con
        #  este argumento: «abrir siempre en el cero dejaria un bajo afinado dos
        #  octavas abajo sonando en un sitio que no es el suyo». Leido el camino
        #  entero, la frase esta del reves:
        #
        #     Teclado::notaEn   ->  base + blancas[i]
        #     vstTeclado.onNota ->  postNoteOnAt (vstPad, semis, …)
        #     AudioEngine       ->  semis = padPitch[slot] + extraSemis
        #
        #  `postNoteOnAt` es RELATIVO al pad por diseño medido -es la puerta que
        #  existe para que oir una tecla no AFINE el pad- asi que la base se
        #  SUMABA al pitch que el motor ya aplica: con el pad a +12 la tecla C
        #  sonaba +24, y con el pad a −24, −48.
        #
        #  SE MIDE POR IDENTIDAD Y BIT A BIT, que es lo unico que hay: no existe
        #  un accesor al semitono que una voz acabo usando. La tecla cero tiene
        #  que sonar EXACTAMENTE igual que `postNoteOnAt (pad, 0)`, y con OCTAVA
        #  subida una vez, igual que `postNoteOnAt (pad, 12)` — o sea que la tapa
        #  sigue haciendo su trabajo, que es la mitad que una sola cifra no ve.
        #  Y con el pad a +12 y no en cero, que ahi las dos formas dan lo mismo.
        #
        #  Con una cifra de CONTROL: las dos referencias tienen que DIFERIR
        #  entre si, o «bit a bit igual» lo cumpliria tambien un motor que
        #  ignora el semitono del comando.
        te = extra.get ("teclado")
        if te is None:
            fallos.append ("no hay linea de teclado: nadie mide lo que suena una tecla")
        else:
            print ("teclado: base %d, tras OCTAVA + %d; la tecla cero difiere de "
                   "postNoteOnAt en %d muestras y tras subir en %d (control %d)"
                   % (te["base"], te["baseArriba"], te["difA"], te["difB"], te["control"]))
            if te["control"] == 0:
                fallos.append ("las dos referencias del teclado son identicas: "
                               "el semitono del comando no llega, no se mide nada")
            if te["base"] != 0:
                fallos.append ("la ficha abre el teclado en la base %d: con el pad afinado "
                               "eso se SUMA al pitch y la tecla suena el doble" % te["base"])
            if te["difA"] != 0:
                fallos.append ("la tecla cero no suena el pad como esta afinado: "
                               "%d muestras de diferencia" % te["difA"])
            if te["baseArriba"] != 12:
                fallos.append ("la tapa OCTAVA + deja la base en %d y no en 12"
                               % te["baseArriba"])
            if te["difB"] != 0:
                fallos.append ("con OCTAVA subida la tecla cero no suena +12: "
                               "%d muestras de diferencia" % te["difB"])

        # ---- LA PUERTA AL PIANO ES EL PIANO Y NO UN CLON ----------------
        #
        #  La otra mitad de lo que se pidio: *«mejor no clonar esa pestaña —
        #  que sea el piano roll, conectado y sincronizado, en los pads que
        #  selecciones»*. Medido, ya lo era: hay UNA sola `pianoGrid` y
        #  `abrePianoDelPad` es una PUERTA. Lo que no habia era una cifra —se
        #  podia romper para que abriera el piano de otro pad y las 1428
        #  corridas seguian en verde.
        #
        #  Se mide POR EL GESTO -`pianoGrid.gesto` en pixeles- y no llamando a
        #  `pianoCellToggled`, que es justo donde ninguno de los cinco fallos
        #  del compas existia. Y con un TESTIGO en el pad 0 en la MISMA
        #  columna: es lo unico que separa «escribio» de «escribio donde
        #  tocaba», porque un piano apuntando al pad de por defecto borraria la
        #  nota del testigo en vez de dejar de escribir.
        pi = extra.get ("piano")
        if pi is None:
            fallos.append ("no hay linea de piano: nadie mide que pad edita la puerta")
        else:
            print ("la puerta al piano: la ficha edita el pad %d y el piano el %d; "
                   "la nota cayo en el patron (%d, nota %d) y el testigo sigue en %d"
                   % (pi["vstPad"], pi["pianoPad"], pi["puesto"], pi["nota"], pi["testigo"]))
            if pi["vstPad"] == 0:
                fallos.append ("la ficha edita el pad 0: el piano por defecto daria "
                               "verde sin haber medido nada")
            if pi["pianoPad"] != pi["vstPad"]:
                fallos.append ("la ficha del instrumento edita el pad %d y el piano el %d"
                               % (pi["vstPad"], pi["pianoPad"]))
            if not pi["puesto"]:
                fallos.append ("la nota escrita desde esa puerta no esta en el patron "
                               "del pad del instrumento")
            if pi["testigo"] != 9:
                fallos.append ("el testigo del pad 0 quedo en %d y se escribio con 9: "
                               "el piano escribio en el pad equivocado" % pi["testigo"])

        #  R9 · EL CUERPO DE CADA GAMA CONTRA SU PRESUPUESTO.
        #
        #  `DeviceTier` es lo unico que puede cambiar entre dos telefonos, y lo
        #  que cambia es cuanto dura el cuerpo del bucle y si va en estereo. Un
        #  cuerpo mas largo aleja la vuelta -que es de lo que salio esta tanda-
        #  y cuesta memoria EXACTAMENTE en proporcion: el doble de cuerpo es el
        #  doble de muestras por zona, y las zonas no cambian entre gamas.
        #
        #  Asi que la pregunta se contesta con una RAZON y no con megas: cuanto
        #  cuerpo pide cada gama por cada mega que se ha dado. Ninguna puede
        #  pedir mas que la media, que es la que esta medida -los 16 del banco
        #  ocupan lo que esta linea de arriba dice, con su cuerpo y sus
        #  canales-. Una gama que suba el cuerpo sin subir el presupuesto se
        #  queda con menos pads que la media, que es al reves de lo que su
        #  nombre promete.
        #
        #  Se lee del fuente y no del binario a proposito: esto se rompe
        #  ESCRIBIENDO un numero, no ejecutando nada, y la corrida de hoy solo
        #  pasa por la gama de esta maquina.
        gamas = {}
        try:
            dt = open (os.path.join (ROOT, "Source", "DeviceTier.cpp"),
                       encoding="utf-8").read()
            for m in re.finditer (r"case Tier::(\w+):(.*?)break;", dt, re.S):
                cuerpo = re.search (r"p\.cuerpoSeg\s*=\s*([0-9.]+)", m.group (2))
                pres   = re.search (r"p\.sampleBudgetMB\s*=\s*([0-9]+)", m.group (2))
                est    = re.search (r"p\.instrumentoEstereo\s*=\s*(true|false)", m.group (2))
                gamas[m.group (1)] = (float (cuerpo.group (1)) if cuerpo else 1.00,
                                      int (pres.group (1)) if pres else 0,
                                      2 if (est is None or est.group (1) == "true") else 1)
        except OSError:
            gamas = {}

        if len (gamas) != 4:
            fallos.append ("no se pueden leer las cuatro gamas de DeviceTier.cpp: "
                           "nadie mide el cuerpo contra el presupuesto")
        else:
            razones = {}
            for g, (cuerpo, pres, canales) in gamas.items():
                razones[g] = (cuerpo * canales) / float (max (1, pres))
            print ("\ngamas: " + "   ".join (
                "%s cuerpo %.2f x%d en %d MB (razon %.5f)"
                % (g, gamas[g][0], gamas[g][2], gamas[g][1], razones[g])
                for g in ("low", "mid", "high", "ultra") if g in gamas))
            for g in ("low", "high", "ultra"):
                if g in razones and razones[g] > razones.get ("mid", 0.0) + 1e-9:
                    fallos.append ("la gama %s pide %.5f de cuerpo por mega y la media "
                                   "%.5f: el cuerpo subio y el presupuesto no"
                                   % (g, razones[g], razones["mid"]))

        if "bancoD" in extra:
            print ("\nllenar el banco D con los que caben: %.0f ms" % extra["bancoD"])
        #  LOS QUE CABEN EN EL BANCO Y NO LAS VEINTICUATRO FAMILIAS. Desde que
        #  hay 24 y un banco tiene 16 casillas, sumar un preset 0 por familia
        #  daba los megas de un banco y medio y lo seguia llamando «los 16».
        #  La lista la dice la app -`cuales`- porque es la que sabe en que orden
        #  se ensenan.
        cuales = [int (x) for x in extra.get ("cuales", "").split (",") if x != ""]
        mega = sum (d["muestras"] for d in filas
                    if d["pre"] == 0 and (not cuales or d["fam"] in cuales)) * 4 / 1048576.0
        print ("los %d del banco D ocupan %.1f MB" % (len (cuales) or 16, mega))

        print()
        if fallos:
            #  EL RECUENTO POR REGLA ANTES DE LA LISTA, que con 384 presets
            #  juzgados en vez de 24 es la diferencia entre ver el banco y no
            #  verlo. La primera pasada de la tanda 34 salio con **461 fallos
            #  y los 40 impresos eran los 40 primeros de UNA sola regla**: las
            #  otras cinco no aparecian por ningun lado. Una lista truncada
            #  por orden de insercion no dice cuantas reglas estan rojas.
            cuenta = {}
            for f in fallos:
                cuenta.setdefault (re.sub (r"[-+]?\d[\d.]*", "N",
                                           f.split (": ", 1)[-1]), []).append (f)
            #  Y LOS EJEMPLOS POR REGLA Y NO LOS 40 PRIMEROS DE LA LISTA.
            #  Con el recuento solo se sabe CUANTOS; para saber si una regla
            #  esta rota por una familia o por las veinticuatro hace falta ver
            #  a quien acusa, y los 40 primeros de una lista ordenada por
            #  insercion son siempre los de la primera familia.
            print ("por regla:")
            for k in sorted (cuenta, key=lambda k: -len (cuenta[k])):
                print ("  %4d  %s" % (len (cuenta[k]), k))
                for f in cuenta[k][:6]: print ("        FALLA  " + f)
                if len (cuenta[k]) > 6:
                    print ("        ...y %d mas de esta" % (len (cuenta[k]) - 6))
            return 1
        print ("384 instrumentos: ninguno mudo, ninguno repetido, y las octavas cuadran")
        return 0
    finally:
        shutil.rmtree (dirtemp, ignore_errors=True)


if __name__ == "__main__":
    if len (sys.argv) > 3 and sys.argv[1] == "--estructura":
        print (json.dumps (estructura (sys.argv[3], int (sys.argv[2]), set (sys.argv[4:]))))
        sys.exit (0)
    sys.exit (main())
