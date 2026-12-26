#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <cmath>
#include "Voice.h"
#include "SampleBuffer.h"
#include "CommandFifo.h"
#include "Fdn.h"
#include "Anillo.h"
#include "Eq5.h"
#include "Analogico.h"
#include "Sampling.h"
#include "Dinamica.h"
#include "Lfo.h"
#include "Estereo.h"
#include "Sobre2x.h"
#include "MidiIo.h"

// ============================================================================
//  AudioEngine — real-time core (P1).
//
//  Features: 16-pad matrix (sample per pad), per-pad params (pitch, gain, trim
//  start/end, loop, reverse), a 16-step sequencer with BPM, and mic recording.
//
//  Threading: audio thread renders only (no alloc/lock/free); message thread
//  posts commands, edits per-pad params (atomics), edits the pattern, and does
//  all memory frees. Per-pad samples cross via a pending mailbox per slot; old
//  buffers go to a lock-free retired queue drained by a timer.
// ============================================================================
class AudioEngine
{
public:
    //  SIXTY-FOUR PADS, IN FOUR BANKS OF SIXTEEN.
    //
    //  Sixteen is one kit. A beat is three or four - a drum bank, a chop bank,
    //  a bass bank, one for the stabs - and every sampler this descends from
    //  knows it. The grid on the face stays sixteen because a thumb has not
    //  changed size; what changes is which sixteen it is pointing at.
    //
    //  Everything below is already indexed by pad, so the arrays simply grow.
    //  The one thing that could not was the step mask - see patternBank.
    static constexpr int kPadsPerBank   = 16;
    static constexpr int kNumBanks      = 4;
    static constexpr int kNumPads       = kPadsPerBank * kNumBanks;   // 64
    //  FLT, HPF, DRV, DLY, BIT, REV — el orden que enseña la cara, que es el
    //  de la tabla `fxDefs` de MainComponent.cpp y no otro. Este renglon decia
    //  «ISO ... CRSH», que son dos nombres que la app no usa desde hace tandas.
    //  Y no era este solo: la misma lista estaba mal en Lang.h, en
    //  MainComponent.h y en AudioEngine.cpp — CUATRO sitios en el codigo,
    //  ademas de los tres documentos que ya se corrigieron. Una lista escrita
    //  siete veces son siete listas, y estas cuatro son comentarios: no
    //  compilan, no fallan, y por eso duraron.
    //  SIETE TIPOS Y SEIS RANURAS, que desde el EQ ya no son el mismo numero.
    //  Aqui `kNumFx` son los TIPOS: un bus, una fila de `fxSustituye`, una columna
    //  de envios por pad. Cuantas tapas hay en la cara lo dice
    //  `MainComponent::kNumRanuras`, y no tiene por que coincidir - una ranura
    //  es donde se toca, no lo que suena.
    //  ONCE desde que entra la familia de DINAMICA -CMP, GTE, DSS, LIM-, que
    //  es la que hace falta para grabar voces encima de una produccion. Las
    //  cuatro son un INSERTO y no un envio: comprimir una copia y dejar el
    //  original al lado no comprime nada, que es el mismo argumento que ya
    //  puso el EQ en `fxSustituye`.
//  Y QUINCE desde que entra la familia de MODULACION -CHO, FLA, PHA, TRM-,
    //  que son cuatro clientes de UNA pieza: `Lfo`. Se agrupan por eso y no por
    //  contarlos de cuatro en cuatro; los seis que faltan van con la suya -tres
    //  extracciones para WID, EXC y TRN, y de cero para PIT y FRZ-.
    //
    //  Tres de los cuatro SUMAN, que es una decision y no una copia: el peine
    //  de un flanger y las muescas de un phaser SON la suma de la copia
    //  procesada con la seca, asi que restarle el seco al pad los convierte en
    //  un vibrato y en un allpass puro. TRM al reves -dejar el seco al lado
    //  CANCELA el temblor-. Ver `fxSustituye`.
    //  Y VEINTIUNO con los seis de CARACTER: RNG, PIT, WID, EXC, TRN y FRZ.
    //  Estos no comparten una pieza como los cuatro de modulacion — se agrupan
    //  por lo contrario: tres son EXTRACCIONES de codigo que ya existia
    //  escrito dos veces o privado (`Estereo::ancho` salia de dos copias en
    //  linea de `Voice.h`, y `Dinamica::cruza` y `coefDe` eran privadas) y
    //  tres se escriben de cero.
    //  Y VEINTITRES con WAH y OCT, que se pidieron juntos y entran juntos por
    //  una razon y no por contarlos de dos en dos: los dos son ALGORITMO y no
    //  numeros movidos sobre algo que ya existe, que es lo unico que separa un
    //  efecto nuevo de una copia — la leccion que ya costo rehacer METALES,
    //  CAMPANAS y LEADS en la tabla de instrumentos.
    //
    //    · WAH es lo unico de los veintitres cuyo mando lo mueve la SEÑAL. Hay
    //      un filtro con barrido (FLT), un temblor con LFO (TRM) y cuatro de
    //      modulacion, y ninguno sigue la envolvente: un auto-wah no es FLT con
    //      un LFO encima -eso es un filtro barrido, y ya esta- sino una banda
    //      resonante que se abre con lo que entra, que es por lo que suena a
    //      funk en una caja y no en un colchon.
    //    · OCT NO es PIT con el mando en -12. Un afinador granular remuestrea;
    //      un octavador de pedal rectifica -la onda entera, que sube una octava
    //      y se lleva la fundamental por delante- y DIVIDE por flanco, que es
    //      un cuadrado a la mitad de la frecuencia. Son dos algoritmos
    //      distintos y suenan a dos cosas distintas.
    //    · AMB no es REV con el tamano bajo. Una reverb es una COLA -una red
    //      realimentada que devuelve energia durante segundos- y un ambiente
    //      son las PRIMERAS reflexiones: ocho ecos sueltos, sin realimentacion
    //      ninguna, que es lo que dice de que tamano es la sala antes de que
    //      llegue la cola. Puestos uno al lado del otro se oyen como dos cosas
    //      distintas: AMB coloca y REV envuelve.
    //    · Y LOS SEIS QUE CIERRAN EL HUECO. El catalogo tenia cuatro por
    //      familia y faltaba lo primero que se busca en una maquina como esta:
    //      no habia forma de hacer un BOMBEO ni un STUTTER, que son dos de los
    //      gestos mas usados en electronica. Entran uno por familia, para que
    //      el reparto por tipos siga cuadrando, y quedan cinco por familia.
    static constexpr int kNumFx         = 39;   // analogico#: + GEQ, PRE y CIN; sampling#: + SMP CLP VIN GLU OTT STP
    //  CUANTOS PARAMETROS TIENE UN EFECTO, y aqui y no en la cara: el motor es
    //  quien los guarda. Estaba escrito como un `4` literal en el tipo de `fxP`
    //  y otra vez en el de `cebaSuavizados`, y la cara llevaba su propia
    //  `kParamsPorFx` al lado — tres sitios donde acordarse el dia que sean
    //  cinco. La cara lee esta, igual que ya lee `kNumFx`.
    //
    //  OCHO Y NO CUATRO (tanda 32). La persona pidio «tocar mas parametros»
    //  que los tres del plato, y lo que cambia el sonido de verdad estaba
    //  escrito como constante en la etapa: el centro y la amplitud del chorus
    //  (12 y 5 ms), el ataque y la caida del compresor (5 y 80 ms), la Q del
    //  wah (3.2), la base del phaser (300 Hz)... Los cuatro nuevos son:
    //    · p4 y p5, los DOS PROPIOS de cada tipo -`kFxDefExtra`, abajo-. Un
    //      tipo sin nada que sacar los deja en `kSinMando` y la cara no los
    //      ensena.
    //    · p6 GRAVES y p7 AGUDOS, un corte a la salida del efecto, los treinta
    //      menos el EQ. Es el «EQ del retorno» de una mesa: quitarle los
    //      graves a una reverb es lo primero que se hace con una reverb.
    //  El DEFECTO de cada uno es la constante que habia, y la etapa se salta
    //  el corte cuando esta en su tope, asi que un proyecto viejo suena BIT A
    //  BIT igual: 12.0f / 1000.0f es 0.012f exacto porque la division de coma
    //  flotante redondea bien, y eso es lo que se mide.
    //  NUEVE Y NO OCHO (modulacion#). La columna `caracter` del banco de
    //  Efectos -la mugre de un seno a -36 dBFS contra la de -6 dBFS- dejo
    //  medido que CHO, FLA y PHA dan **0.0 dB**: son lineales perfectos, o sea
    //  que suenan igual flojo que fuerte y solo mas altos. Un coro, un flanger
    //  y un phaser analogicos NO son eso: los dos primeros son BBD -banda
    //  corta y su propia mugre, que crece con el nivel- y el tercero lleva
    //  OTAs que ensucian. DLY ya tenia ese problema resuelto con su mando TIPO
    //  (p5, DIGITAL / CINTA / ANALOGICO) y la familia de modulacion nunca lo
    //  tuvo, porque sus OCHO estaban todos ocupados: p4 y p5 son el centro y
    //  el recorrido, y p6/p7 el corte de salida.
    //
    //  El noveno es `kParTipoMod` en esos tres, y el ESTIRON del muelle en la REV. Que la tabla
    //  crezca no cuesta nada que se note -16 canales x 39 tipos x un flotante
    //  son 2.4 KB- y el plato sigue ensenando TRES mandos elegidos de la lista,
    //  asi que la cara no cambia de forma: lo unico que cambia es que la lista
    //  de candidatos de esos tres tipos tiene un elemento mas.
    static constexpr int kNumParFx      = 9;
    //  Los dos cortes de salida, y el tope en el que se apagan.
    static constexpr int   kParGraves   = 6, kParAgudos = 7;
    //  modulacion#: el noveno, el TIPO de CHO, FLA y PHA.
    static constexpr int   kParTipoMod  = 8;
    //  muelle#: y en la REV el noveno es el ESTIRON del muelle, -1..1. De fabrica
    //  CERO: es lo que traen en esa columna los proyectos ya guardados.
    static constexpr int   kParEstiron  = 8;
    static constexpr float kGravesOff   = 20.0f, kAgudosOff = 20000.0f;
    static constexpr float kSinMando    = -1.0e9f;
    //  Y HASTA DONDE LLEGA EL CUARTO. Cero es libre en Hz; por encima es el
    //  denominador de la division —ver `pasoMod`, donde `vueltasPorNegra` sale
    //  de `4 / div`—: 1 semicorchea, 2 corchea, 4 negra, 8 blanca y 16 el
    //  compas entero. El tope vive aqui y no en la cara porque lo que decide
    //  que significa el numero es `pasoMod`, que es del motor.
    static constexpr int kEngancheMax   = 16;
    //  efectos#tempo: los chips del enganche, con el nombre que ensena la cara y el `div` que escriben.
    struct FiguraSync { float div; const char* nombre; };
    static constexpr FiguraSync kFigurasSync[] = { { 0, "LIBRE" }, { 16, "1/1" }, { 8, "1/2" }, { 4, "1/4" }, { 3, "1/8." }, { 2, "1/8" }, { 1, "1/16" } };
    //  Que indice es cada uno de los cuatro de dinamica, escrito UNA vez: los
    //  usa el bucle de la etapa, `setFxParam` y la cara para saber de cual
    //  leer la reduccion.
    static constexpr int kFxCmp = 7, kFxGte = 8, kFxDss = 9, kFxLim = 10;
    //  Y LOS OTROS SIETE, que estaban escritos como literales dentro de
    //  `setFxParam` y de las etapas. Ver `fxP`.
    static constexpr int kFxFlt = 0, kFxHpf = 1, kFxDrv = 2, kFxDly = 3,
                         kFxBit = 4, kFxRev = 5, kFxEq  = 6;
    //  Y LOS CUATRO DE MODULACION. Ver `Lfo.h`.
    static constexpr int kFxCho = 11, kFxFla = 12, kFxPha = 13, kFxTrm = 14;
    //  Y LOS SEIS DE CARACTER.
    static constexpr int kFxRng = 15, kFxPit = 16, kFxWid = 17,
                         kFxExc = 18, kFxTrn = 19, kFxFrz = 20;
    //  Y LOS DOS QUE SE PIDIERON: el wah y el octavador.
    static constexpr int kFxWah = 21, kFxOct = 22;
    //  Y EL QUE CIERRA EL REPARTO POR TIPOS: el ambiente.
    //
    //  Va AL FINAL y no al lado de REV, que es donde su sitio en la cadena
    //  diria. El indice de un efecto viaja a los proyectos y a los presets
    //  -`fxp` guarda `kNumFx` filas por canal, en orden-, asi que meterlo en el
    //  hueco 6 correria los diecisiete de detras y cambiaria el efecto de cada
    //  ranura de todo lo guardado. Donde se ENSEÑA lo decide la cara, que ya
    //  ordena por tipo; donde se GUARDA no se toca.
    static constexpr int kFxAmb = 23;
    //  Y LOS SEIS QUE LLEVAN EL CATALOGO A CINCO POR FAMILIA. Al final y por lo
    //  mismo que AMB: el indice viaja a los proyectos.
    //
    //    FRM  formante      un par de resonancias de vocal, barridas A-E-I-O-U
    //    FLD  plegador      la onda rebota contra el techo en vez de recortarse
    //    ROT  giratorio     dos bocinas a distinta velocidad, con su rampa
    //    PNG  ping-pong     el eco que rebota de un canal al otro
    //    DUC  bombeo        el sidechain al tempo de toda la electronica
    //    REP  repetidor     corta un trozo al tempo y lo repite
    static constexpr int kFxFrm = 24, kFxFld = 25, kFxRot = 26,
                         kFxPng = 27, kFxDuc = 28, kFxRep = 29;
    //  analogico#: la septima familia, ANALOGICO. Al final por lo mismo que AMB: el indice viaja a los proyectos.
    static constexpr int kFxGeq = 30, kFxPre = 31, kFxCin = 32;
    //  sampling#: la familia SAMPLING y el compresor de bus (GLU, que va con ANALOGICO). Al final por lo mismo.
    static constexpr int kFxSmp = 33, kFxClp = 34, kFxVin = 35, kFxGlu = 36, kFxOtt = 37, kFxStp = 38;

    //  DIECISEIS CANALES, que es la mesa entre los pads y los efectos.
    //
    //  Hasta aqui el envio era del PAD: 64 x 21 numeros, y su unica puerta el
    //  RACK. Eso hace dos cosas mal a la vez. Son mil trescientos cuarenta y
    //  cuatro numeros que nadie gestiona, y sobre todo la fila de la cara —las
    //  seis ranuras y sus tres mandos— era GLOBAL, asi que cambiar de pad no
    //  cambiaba nada de lo que el pad suena por dentro: «cuando pasas de un pad
    //  a otro, los huecos de los efectos sigue igual».
    //
    //  Ahora el pad elige su CANAL y el canal es el dueño del envio. Y el
    //  reparto entre canales no se inventa: sale de `fxSustituye`, que ya
    //  estaba y ya se mide. De los veintiun tipos, CINCO suman -DLY, REV, CHO,
    //  FLA, PHA- y DIECISEIS sustituyen.
    //
    //    · un INSERTO es de UN canal. Es la regla «un tipo, una ranura»
    //      generalizada y existe por lo mismo: el estado en el motor es uno
    //      solo -un filtro, un compresor, un congelador- asi que dos canales
    //      con el mismo inserto serian dos ventanas al mismo aparato con dos
    //      interruptores que se contradicen. Dieciseis insertos, dieciseis
    //      canales: el numero ya cuadraba.
    //    · un ENVIO era de TODOS -«una linea de retardo existe para que
    //      varias fuentes entren en la misma cola»- y eso cayo en la Tanda 30,
    //      cuando dos canales con reverb resultaron ser un solo aparato con dos
    //      tapas. Hoy los treinta tipos son de su canal: ver `fxPorCanal`.
    //
    //  Y CADA CANAL TIENE SUS DIECISEIS INSERTOS DE VERDAD, que es lo que
    //  costo la tanda siguiente: `struct Inserto` con su estado y un array de
    //  dieciseis, `busDe (canal, fx)` sobre un solo array de `kNumBuses`, y el
    //  indice de canal en `fxP`, en las etapas y en `EventoAuto`.
    //
    //  El precio ESTA MEDIDO y no estimado, que es lo unico que hace que la
    //  proxima tanda decida sobre lo que cuesta -`Tests/StressTest.cpp` lo
    //  imprime en su fila «los dieciseis insertos»-: **1.6 KB por canal** de
    //  parte estatica, o sea **25 KB** los dieciseis, dentro de los 653 KB que
    //  mide el motor entero. Lo que de verdad pesa se reserva en
    //  `prepareToPlay` -los buses, `frzVent`, `pitLine` y `recordBuffer`- y son
    //  **16.5 MB** para el motor ENTERO, no por canal.
    //
    //  Aqui hubo escrito «1.3 MB por canal, o sea 21 MB por dieciseis» como el
    //  precio de esta misma alternativa, y las dos mitades estaban tres ordenes
    //  de magnitud altas: la cuenta metia dentro la linea de retardo del DLY,
    //  que es un ENVIO y no se replica, y ademas la daba por de dos segundos
    //  cuando es de uno. Un numero ESTIMADO que sobrevivio al cambio que lo
    //  invalido, en un fichero cuya regla es que nada se afirma sin medirlo.
    //
    //  Y DIECISEIS MAS, que es la fila 13 de la lista de la feria y la unica
    //  que se pedia con una cifra al lado. Lo que la hace barata es lo de
    //  arriba: el canal ya es un RE-INDICE -`busDe`, `insDe`, `fxParamDe`- asi
    //  que subir el numero no anade una etapa, un bucle ni una rama. Lo que SI
    //  anade esta medido en la misma fila del banco y no estimado, que es la
    //  leccion que este parrafo lleva escrita: la parte estatica pasa de 25 KB
    //  a 50 KB, el motor entero de 653 KB a 758 KB, y lo que `prepareToPlay`
    //  reserva -los 256 buses nuevos, y `frzVent` y `pitLine` de los dieciseis
    //  canales nuevos- de 16 792 KB a 21 700 KB. Unos **4.7 MB** por dieciseis
    //  canales mas, y la fila de control sigue en «0 de 47 616 muestras
    //  cambian», que es lo que dice que no se ha movido una etapa.
    //
    //  Las dos ultimas salen de `/proc/self/status` y por tanto bailan unas
    //  decenas de KB entre corridas: se leen en la fila del banco, que es
    //  quien las imprime, y no se copian a mano aqui — dos numeros para la
    //  misma cosa es como uno se queda viejo.
    //
    //  Y el fichero de proyecto no cuesta NADA, que es lo que se comprobo
    //  antes de subirlo: `fxp`, `slots`, `csends`, `cgain`, `cmute` y `eqc` ya
    //  se leen con `if (c < filas.size())`, o sea que un proyecto de dieciseis
    //  canales deja los dieciseis nuevos en su defecto por construccion. Es la
    //  regla de siempre -*lo que no esta en el fichero vale su defecto*- que
    //  aqui ya estaba generalizada sin que nadie lo hubiera necesitado.
    static constexpr int kNumCanales = 32;
    //  efectos#rutas: donde iban ENVIO A y B, los canales 15 y 16; solo para abrir proyectos de antes.
    static constexpr int kNumRetornos = 2;
    static constexpr int kCanalRetorno[kNumRetornos] = { 14, 15 };

    //  QUE CANAL LLEVA DE VERDAD ESE PARAMETRO, escrito UNA vez y aqui.
    //
    //  Un INSERTO es de un canal y un ENVIO era de todos, asi que la fila de un
    //  envio vivia en el canal cero escribiera quien escribiera; desde la Tanda
    //  30 no hay tipo sin canal y esto devuelve siempre el canal, pero la
    //  condicion se queda en UN sitio -`fxPorCanal`-. `fxParamDe` lo usa
    //  para indexar `fxP` y la CARA para saber que casilla de `fxOn` mira y de
    //  donde recarga sus sesenta y tres deslizadores: con la condicion escrita
    //  en los dos sitios, la que se quedara vieja dejaria la fila de la cara
    //  diciendo lo que el motor no hace — y eso no lo ve ninguna regla de
    //  `expo.py`, que es la familia de los cinco fallos del compas del piano.
    //  LA FORMA DEL MOTOR, para el banco. `kNumIns` y `kNumBuses` viven abajo,
    //  al lado de `busDe` y del parrafo que explica por que el orden de las
    //  etapas se queda intacto: subirlos aqui para que `Tests/rack.py` los lea
    //  seria mover la regla de sitio por una medida, asi que se leen y no se
    //  mudan. El cuerpo de una funcion miembro se compila con la clase ya
    //  completa, asi que nombrarlos antes de declararlos es legal.
    static constexpr int numInsertos() noexcept;
    static constexpr int numBuses()    noexcept;

    //  Y LA TERCERA, QUE ANTES ERA LA PRIMERA. `numInsertos` cuenta los que
    //  RESTAN SECO —18— y esto cuenta los que tienen UNO POR CANAL —21—. Eran
    //  el mismo numero mientras una sola tabla contestaba las dos preguntas, y
    //  desde que CHO, FLA y PHA suman pero son de su canal ya no lo son. El
    //  banco publica las DOS porque la formula de los buses usa esta y la de la
    //  cara usa aquella; con una sola, `rack.py` cuadraba una cuenta falsa.
    static constexpr int numPorCanal() noexcept;

    //  Y LO QUE PESA UN CANAL, que es la cifra sobre la que se decide si algun
    //  dia hay mas: la parte estatica de un `Inserto`, sin lo que `frzVent` y
    //  `pitLine` reservan en `prepareToPlay`. La cuenta la hace el compilador,
    //  asi que no hay nada que estimar - y estimarla es justo lo que dejo en
    //  este fichero un «1.3 MB por canal» que nunca fue verdad.
    static constexpr std::size_t bytesPorCanal() noexcept;

    //  Y AQUI TAMBIEN MANDA `fxPorCanal`. Un parametro vive en el canal cuando
    //  el APARATO vive en el canal, que no es lo mismo que «resta seco»: el
    //  RATE de un coro tiene que poder ser distinto en cada tira —«que puedan
    //  funcionar a diferentes velocidades»— aunque el coro sume. Con
    //  `fxSustituye` aqui, escribirlo en el canal cuatro lo colapsaba al cero y
    //  la peticion no se podia ni expresar.
    static constexpr int canalDeParam (int canal, int fx) noexcept
    {
        if (! (fx >= 0 && fx < kNumFx)) return 0;
        return (fxPorCanal[fx] && canal > 0 && canal < kNumCanales) ? canal : 0;
    }

    //  Los valores de fabrica de los tres parametros de cada tipo, en una
    //  tabla y no en diecinueve llaves de inicializacion repartidas por esta
    //  cabecera. Tienen que decir lo mismo que `MainComponent::fxDefs[f]
    //  .spec[p].def`, que es donde arranca el MANDO: lo comprueba
    //  `Tests/ranuras.py`, porque un control y su motor contando cosas
    //  distintas es el fallo que ya costo una medida con el corte del pad. Y
    //  es publica por eso: para que el banco pueda compararlas.
    //
    //  Y en cuanto se compararon, TRES no cuadraban: DRV arrancaba con el
    //  DRIVE en 0.0 y el TONO en 20 kHz mientras su mando decia 0.55 y 8 kHz,
    //  y la FUERZA del de-esser en 0.0 con el mando en 0.5. El mando se
    //  construye con `setValue (def, dontSendNotification)` —a proposito: no
    //  hay motor al que empujar todavia— asi que nadie los igualaba nunca, y
    //  hasta que alguien tocara el mando o abriera un proyecto el motor sonaba
    //  con un numero y la cara decia otro. Manda la CARA, que es donde el
    //  numero esta razonado (0.55 de drive y 8 kHz de tono llevan su parrafo
    //  al lado en `fxDefs`), y la fuerza a cero era ademas un mando que se
    //  movia y no hacia nada, que es un fallo que esta casa ya ha pagado.
    //  LOS DOS TOPES DE LA FAMILIA DE CARACTER, publicos porque los pide el
    //  VISOR: el grano mas largo de PIT y la ventana mas larga de FRZ deciden
    //  la escala del eje que dibujan, y escribirlos alli otra vez son dos
    //  reglas -que es exactamente el fallo que `FxVisor` existe para no tener-.
    static constexpr double kPitGranoMax   = 0.120;   // segundos
    static constexpr double kFrzVentanaMax = 0.500;   // segundos

    //  LAS OCHO TOMAS DEL AMBIENTE, publicas por lo mismo que las dos de
    //  arriba: las pide el VISOR. El dibujo de AMB son sus reflexiones -es la
    //  respuesta al impulso, igual que la de DLY son sus ecos- y escribir los
    //  ocho numeros otra vez dentro de `FxVisor` seria la figura que esta casa
    //  ya ha pagado varias veces: el dibujo se quedaria en la sala de ayer el
    //  dia que alguien mueva una toma.
    //
    //  Primas entre si en milisegundos, y las del canal derecho CORRIDAS: dos
    //  juegos iguales dejarian las ocho reflexiones en el centro, o sea una
    //  sala de un solo punto. Ni un retardo entre canales, que en mono es un
    //  peine: cada canal tiene sus PROPIAS reflexiones del MISMO directo.
    //  LAS CINCO VOCALES DE FRM, publicas porque las pide el VISOR.
    //
    //  Son los dos primeros formantes medidos de A, E, I, O y U en una voz
    //  media. Dos y no tres: el tercero esta por encima de 2.5 kHz en las
    //  cinco y lo que separa una vocal de otra son estos dos. El mando barre
    //  ENTRE ellas -no salta-, que es lo que hace que suene a alguien hablando
    //  y no a cinco filtros conmutados.
    static constexpr int kFrmVocales = 5;
    static constexpr float kFrmF1[kFrmVocales] = {  730.0f,  530.0f,  270.0f,  570.0f,  300.0f };
    static constexpr float kFrmF2[kFrmVocales] = { 1090.0f, 1840.0f, 2290.0f,  840.0f,  870.0f };

    //  El par de formantes del mando, interpolado. Escrito aqui y no en la
    //  etapa porque lo dibuja el visor: dos cuentas para lo mismo es como una
    //  se queda vieja.
    static void frmHz (float vocal, float& f1, float& f2) noexcept
    {
        const float v = juce::jlimit (0.0f, 1.0f, vocal) * (float) (kFrmVocales - 1);
        const int   a = juce::jlimit (0, kFrmVocales - 1, (int) v);
        const int   b = juce::jlimit (0, kFrmVocales - 1, a + 1);
        const float t = v - (float) a;
        f1 = kFrmF1[a] + t * (kFrmF1[b] - kFrmF1[a]);
        f2 = kFrmF2[a] + t * (kFrmF2[b] - kFrmF2[a]);
    }

    //  EL CRUCE DE ROT y LO QUE DURA EL TROZO DE REP, publicos por lo mismo.
    //
    //  800 Hz es donde una Leslie parte de verdad: la bocina de arriba lleva lo
    //  que esta por encima y el tambor de abajo lo que esta por debajo, y giran
    //  a velocidades distintas. Un solo altavoz girando seria un tremolo con
    //  panoramica, que es TRM y WID juntos.
    static constexpr float kRotCruceHz = 800.0f;
    //  Y el tambor gira mas despacio que la bocina: es lo que hace que el
    //  sonido se descomponga en dos capas en vez de balancearse entero.
    static constexpr float kRotTambor  = 0.72f;
    //  250 ms de trozo: una semicorchea a 60 negras por minuto. Mas largo que
    //  eso ya es congelar, y congelar lo hace FRZ. Son 12000 muestras por canal
    //  a 48 kHz, o sea 96 KB por canal de mesa con los dos lados.
    static constexpr double kRepMaxSeg = 0.250;
    //  Y LA COSTURA DEL REPETIDOR: cuatro milisegundos de fundido en cada
    //  vuelta del trozo y al volver a lo vivo. Esto es el tope en muestras de
    //  la cola que se aparta en la vuelta del reloj (256 son 5.3 ms a 48 kHz).
    static constexpr int kRepCola = 256;

    static constexpr int kAmbTomas = 8;
    static constexpr float kAmbMsL[kAmbTomas] = { 11.3f, 19.7f, 28.1f, 37.9f,
                                                  49.3f, 61.7f, 76.1f, 92.3f };
    static constexpr float kAmbMsR[kAmbTomas] = { 13.7f, 22.3f, 31.1f, 41.7f,
                                                  53.9f, 67.3f, 82.1f, 98.7f };
    //  Y las ganancias caen con la toma y suman UNO en energia: con ocho tomas
    //  a ganancia entera el ambiente saldria nueve decibelios por encima de lo
    //  que entra, o sea un envio que hay que bajar a mano cada vez.
    static constexpr float kAmbGan[kAmbTomas] = { 0.4699f, 0.4142f, 0.3775f, 0.3502f,
                                                 0.3287f, 0.3110f, 0.2960f, 0.2831f };
    //  El tamano no va de cero: una sala de tamano cero no es una sala, son
    //  ocho ecos pegados al directo -o sea un peine-. De un cuarto a uno, que
    //  es de un armario a una nave.
    static constexpr float ambEscala (float tam) noexcept
    {
        return 0.25f + 0.75f * (tam < 0.0f ? 0.0f : (tam > 1.0f ? 1.0f : tam));
    }

    static constexpr float kFxDef[kNumFx][3] =
    {
        {     0.0f,   0.707f, 0.0f },   // FLT  barrido, reso, mix
        {   200.0f,   0.707f, 0.0f },   // HPF  freq, reso, mix
        {    0.55f,  8000.0f, 0.0f },   // DRV  drive, tono, mix
        {   250.0f,    0.35f, 0.0f },   // DLY  tiempo, realimentacion, mix
        {     8.0f,     4.0f, 0.0f },   // BIT  bits, rate, mix
        {    0.55f,    0.55f, 0.0f },   // REV  tamano, amortiguado, mix
        {     1.0f,     0.0f, 0.0f },   // EQ   ancho, salida, mix
        {   -18.0f,     4.0f, 0.0f },   // CMP  umbral, ratio, mix
        {   -40.0f,   120.0f, 0.0f },   // GTE  umbral, cierre, mix
        {  6000.0f,     0.5f, 0.0f },   // DSS  freq, fuerza, mix
        {    -1.0f,   120.0f, 0.0f },   // LIM  techo, soltar, mix
        {    0.80f,    0.55f, 0.0f },   // CHO  rate, profundidad, mix
        {    0.25f,    0.55f, 0.0f },   // FLA  rate, realimentacion, mix
        {    0.35f,    0.70f, 0.0f },   // PHA  rate, profundidad, mix
        {    4.50f,    0.80f, 0.0f },   // TRM  rate, profundidad, mix
        {   220.0f,    1.00f, 0.0f },   // RNG  frecuencia, anillo, mix
        {     7.00f,   60.0f, 0.0f },   // PIT  semitonos, grano ms, mix
        {     1.40f,  120.0f, 0.0f },   // WID  ancho, mono Hz, mix
        {  4000.0f,    0.50f, 0.0f },   // EXC  cruce, fuerza, mix
        {     0.60f,    0.00f, 0.0f },   // TRN  ataque, caida, mix
        {   180.0f,    0.35f, 0.0f },   // FRZ  ventana ms, suave, mix
        {    0.60f,   400.0f, 0.0f },   // WAH  sensibilidad, base Hz, mix
        {    0.70f,    0.50f, 0.0f },   // OCT  arriba, abajo, mix
        {    0.55f,   20.0f, 0.0f },   // AMB  tamano, previo ms, mix
        {     0.0f,    1.20f, 0.0f },   // FRM  vocal, reso, mix
        {    0.30f,  8000.0f, 0.0f },   // FLD  pliegue, tono, mix
        {    5.50f,    0.70f, 0.0f },   // ROT  rate, profundidad, mix
        {   300.0f,    0.45f, 0.0f },   // PNG  tiempo, realimentacion, mix
        {    2.00f,    0.70f, 0.0f },   // DUC  rate, profundidad, mix
        {    2.00f,    0.60f, 0.0f },   // REP  rate, cantidad, mix
        {     0.0f,     1.0f, 0.0f },   // GEQ  salida dB, ancho de las campanas, mix   analogico#
        {    0.35f,    0.50f, 0.0f },   // PRE  drive, calor, mix
        {    0.40f,    0.50f, 0.0f },   // CIN  satura, velocidad, mix
        { 26040.0f,   12.0f,  0.0f },   // SMP  frecuencia Hz, bits, mix   sampling#
        {    3.0f,    0.30f,  0.0f },   // CLP  drive dB, forma, mix
        {    0.40f,   0.30f,  0.0f },   // VIN  desgaste, wow, mix
        {  -12.0f,    4.0f,   0.0f },   // GLU  umbral dB, ratio, mix
        {    0.50f,   0.50f,  0.0f },   // OTT  cantidad, tiempo, mix
        {    0.50f,   0.25f,  0.0f },   // STP  rate, freno, mix
    };
    //  LOS DOS PROPIOS DE CADA TIPO, p4 y p5, con el valor que tenian escrito
    //  en la etapa. `kSinMando` es «este tipo no tiene»: la cara no dibuja el
    //  mando y el motor no lo lee.
    static constexpr float kFxDefExtra[kNumFx][2] =
    {
        {     0.0f, kSinMando },    // FLT  pendiente (0 = 12 dB, 1 = 24 dB)
        { kSinMando, kSinMando },   // HPF
        {     0.0f, kSinMando },    // DRV  tipo (kDrvSuave..)
        {  20000.0f,      0.0f  },   // DLY  tono de la realimentacion (Hz, 20000 apagado), tipo (kDlyDigital..)
        { kSinMando, kSinMando },   // BIT
        {     0.0f,      0.0f  },   // REV  tipo (Fdn::Tipo), previo ms
        { kSinMando, kSinMando },   // EQ
        {     5.0f,     80.0f  },   // CMP  ataque ms, caida ms   (Dinamica::kAtaqueCmp, kCaidaCmp)
        {     0.5f, kSinMando },    // GTE  ataque ms             (Dinamica::kAtaquePta)
        {     1.0f,     60.0f  },   // DSS  ataque ms, caida ms   (Dinamica::kAtaqueDss, kCaidaDss)
        { kSinMando, kSinMando },   // LIM
        {    12.0f,      5.0f  },   // CHO  centro ms, recorrido ms
        {    3.25f,     2.75f  },   // FLA  centro ms, recorrido ms
        {   300.0f,      8.0f  },   // PHA  base Hz, rango (veces)
        {     0.0f, kSinMando },    // TRM  forma (Lfo::kSeno..)
        { kSinMando, kSinMando },   // RNG
        { kSinMando, kSinMando },   // PIT
        { kSinMando, kSinMando },   // WID
        { kSinMando, kSinMando },   // EXC
        {    25.0f,    300.0f  },   // TRN  detector rapido ms, lento ms
        { kSinMando, kSinMando },   // FRZ
        {     3.2f,     80.0f  },   // WAH  Q, caida de la envolvente ms
        { kSinMando, kSinMando },   // OCT
        { kSinMando, kSinMando },   // AMB
        { kSinMando, kSinMando },   // FRM
        { kSinMando, kSinMando },   // FLD
        { kSinMando, kSinMando },   // ROT
        {  20000.0f, kSinMando },   // PNG  tono de la realimentacion (Hz, 20000 apagado)
        { kSinMando, kSinMando },   // DUC
        { kSinMando, kSinMando },   // REP
        { kSinMando, kSinMando },   // GEQ
        { kSinMando, kSinMando },   // PRE
        { kSinMando, kSinMando },   // CIN
        { kSinMando, kSinMando },   // SMP   sampling#
        { kSinMando, kSinMando },   // CLP
        { kSinMando, kSinMando },   // VIN
        {     10.0f,    300.0f },   // GLU  ataque ms, caida ms
        { kSinMando, kSinMando },   // OTT
        { kSinMando, kSinMando },   // STP
    };
    //  EL DEFECTO DE CUALQUIERA DE LOS OCHO, en un sitio: el motor al nacer,
    //  los presets y el fichero viejo que no trae la columna preguntan aqui.
    static constexpr float defectoFx (int f, int par) noexcept
    {
        return par < 3 ? kFxDef[f][par]
             : par == 3 ? 0.0f
             : par < 6  ? (juce::exactlyEqual (kFxDefExtra[f][par - 4], kSinMando) ? 0.0f : kFxDefExtra[f][par - 4])
             //  modulacion#: Y EL NOVENO ES EL COLOR ANALOGICO DE FABRICA.
             //
             //  Esta es la mitad del pedido que cambia como suena lo que ya
             //  existe, y es a proposito: un proyecto guardado antes no trae la
             //  columna, cae aqui y se abre en ANALOGICO. Quien quiera el coro
             //  de antes lo tiene en el mismo mando, en DIGITAL.
             : par == kParTipoMod ? (tieneMando (f, kParTipoMod) && f != kFxRev ? (float) kModAnalogico : 0.0f)
             : par == kParGraves ? kGravesOff : kAgudosOff;
    }
    //  Si el tipo tiene ese mando. p0..p2 siempre; p3 (enganche) solo los que
    //  modulan; p6/p7 todos menos el EQ.
    static constexpr bool tieneMando (int f, int par) noexcept
    {
        return par < 3 ? true
             : par == 3 ? (f == kFxCho || f == kFxFla || f == kFxPha || f == kFxTrm
                         || f == kFxRot || f == kFxDuc || f == kFxRep || f == kFxDly || f == kFxPng
                         || f == kFxStp)   // sampling#
             : par < 6  ? ! juce::exactlyEqual (kFxDefExtra[f][par - 4], kSinMando)
             //  modulacion#: el noveno es de los tres de la familia de modulacion, y de la REV (kParEstiron).
             : par == kParTipoMod ? (f == kFxCho || f == kFxFla || f == kFxPha || f == kFxRev)
             : f != kFxEq && f != kFxGeq;   // analogico#: el grafico trae su cara y no lleva cortes
    }

    //  CIENTO NOVENTA Y DOS PASOS, QUE ES UN COMPAS CON EL PASO MAS FINO.
    //
    //  Eran 64 y ese numero decidia, sin decirlo, que rejillas se pueden
    //  mezclar. Desde que la rejilla es una VISTA y el paso guardado se afina
    //  solo para poder decir lo que se pide (ver `remapeaPaso`), escribir un
    //  tresillo encima de un compas recto pide un paso que divida a los dos:
    //  1/48 de pulso. Un compas son cuatro pulsos, o sea 192 de esos pasos.
    //  Con 64 la cuenta no cabia y la app tenia que NEGARSE - medidas las 42
    //  parejas de rejillas saliendo de un compas limpio, 12 se negaban, y
    //  entre ellas 1/32 contra su tresillo, que es como se escribe medio trap.
    //  Con 192 se niegan CERO.
    //
    //  Y de paso el tope sube donde no estorbaba: a 1/16 un patron puede
    //  durar doce compases en vez de cuatro.
    //
    //  LO QUE CUESTA, MEDIDO: las tablas por paso son 18 bytes por pad, o sea
    //  18 x 64 x 192 x 8 = 1.7 MB frente a 0.6 MB. Lo que NO cuesta es el
    //  fichero ni la pila de deshacer, porque en la misma tanda las notas, las
    //  velocidades y los redobles pasaron a escribirse dispersos: antes eran
    //  4096 numeros por banco estuvieran o no puestos.
    static constexpr int kNumSteps      = 192;  // max steps per pattern (length is variable, see below)
    //  EL SUELO DEL LARGO ES UN PASO, NO DIECISEIS.
    //
    //  Valia 16 porque «un compas son dieciseis pasos», y eso solo es cierto
    //  con la rejilla en 1/16: a 1/8 un compas son OCHO pasos y a 1/32 son
    //  treinta y dos. Con el suelo clavado en 16, cambiar de 1/16 a 1/8
    //  dejaba el bucle en dieciseis pasos de 1/8 -o sea el DOBLE de largo, con
    //  la musica en la primera mitad- y la vuelta lo dejaba en 32. Medido con
    //  las siete rejillas contra las siete: 41 de 42 idas y vueltas no
    //  devolvian el patron. La queja fue «se deforman los patrones».
    //
    //  Quien decide que un patron sea compases enteros es el mando de LARGO,
    //  que se mueve de compas en compas y sabe cuanto vale un compas AHORA
    //  (`pasosPorCompas`). El motor solo necesita que no sea cero, porque
    //  divide por el.
    static constexpr int kMinPatLen     = 1;
    static constexpr int kMaxPatLen     = kNumSteps;   // lo que la maquina guarda
    //  Un compas a la rejilla de arranque (1/16), que es con lo que nace un
    //  patron y lo que vale un proyecto sin `len` escrito.
    static constexpr int kLargoPorDefecto = 16;
    static constexpr int kNumPatterns   = 8;    // pattern banks
    static constexpr int kMaxChain      = 16;   // chain slots (pattern indices, in play order)

    //  --- Song / playlist -------------------------------------------------
    //  The chain was one queue of banks: a track in a straight line. A song is
    //  a TIMELINE — several lanes running at once, each holding either a
    //  pattern (which occupies as many bars as its own length needs) or a
    //  single sample fired at that bar. That is what lets a break, a vocal
    //  one-shot and a drum pattern all land on bar 9 together.
    static constexpr int kSongLanes = 4;
    //  PISTAS DE AUDIO, que es lo que separa un groovebox de un DAW: hasta
    //  ahora la linea de tiempo solo admitia bloques de patron y golpes
    //  sueltos, y TODO el audio entraba por un pad. Cuatro pistas y sesenta y
    //  cuatro clips: el tope no es un numero redondo sino lo que la memoria de
    //  la gama mas baja aguanta - ver DeviceTier y `publicaClips`.
    static constexpr int kAudioTracks = 4;
    static constexpr int kMaxClips    = 64;
    static constexpr int kSongBars  = 64;
    //  AQUI HABIA UN `kBarSteps = 16` Y SE FUE, porque decia lo mismo que
    //  `pasosPorCompas()` y solo acertaba en una rejilla.
    //
    //  Un compas son cuatro pulsos SIEMPRE; cuantos PASOS GUARDADOS son eso
    //  depende del paso guardado, que desde la tanda de la rejilla puede bajar
    //  hasta 1/48 de pulso. Con el 16 a mano, afinar el paso a 1/64 dejaba el
    //  «compas» de la cancion valiendo un CUARTO de compas: `muestrasPorCompas`
    //  devolvia un cuarto de lo que debe -o sea el clip sonaba donde no se
    //  dibuja, justo el fallo que su propio comentario dice que existe para
    //  evitar-, la cuenta atras contaba un cuarto, y los carriles leian su
    //  celda cuatro veces por compas. La correccion se hizo en el mando de
    //  LARGO y no aqui, que es la mitad que se olvido. Ninguna prueba lo
    //  medía: ahora si, `Tests/cancion.py`.
    //
    //  Las dieciseis COLUMNAS de la rejilla de pasos siguen existiendo y se
    //  llaman `StepGrid::kBarSteps`: eso es lo que se MIRA, y es otra cosa.

    //  UN BLOQUE DE LA LINEA DE TIEMPO, POR PASOS Y NO POR COMPASES.
    //
    //  Hasta aqui la cancion era una CELDA POR COMPAS y carril (`songCell`,
    //  un int atomico: banco+1, -(pad+1) o «continua»), y eso tenia dos
    //  consecuencias que la peticion de «copiar medio patron» hizo visibles:
    //  un bloque siempre empezaba en el paso 0 de su patron y siempre en el
    //  filo de un compas, y dos cabezas no cabian en el mismo compas. Partir
    //  un bloque por el paso 8 -que es exactamente lo que hacen unas tijeras-
    //  no tenia donde guardarse.
    //
    //  Ahora un bloque es lo mismo que un clip de audio: un registro con
    //  compas y paso de arranque, LARGO EN PASOS GUARDADOS, y ademas el
    //  `offset`, que es el paso del patron con el que arranca -la segunda
    //  mitad de un bloque partido sigue sonando por donde iba-. Se publican
    //  por tabla inmutable como los clips (`publicaBloques`), asi que el hilo
    //  de audio no reserva, no toma cerrojos y lee una tabla coherente por
    //  bloque de audio. `bank < 0` es un golpe suelto -(pad+1) que dispara en
    //  su paso y no ocupa carril.
    struct BloqueSong
    {
        int  lane   = 0;      // 0..kSongLanes-1
        int  bank   = 0;      // 0..kNumPatterns-1, o -(pad+1) para un golpe suelto
        int  compas = 0;      // donde empieza, en compases de la cancion
        int  paso   = 0;      // ...y en que paso guardado de ese compas
        int  largo  = 0;      // cuantos pasos guardados dura
        int  offset = 0;      // paso del patron con el que arranca
        bool mudo   = false;  // silenciado sin borrarlo (antes un bit por compas)
    };
    //  Doscientos cincuenta y seis: sesenta y cuatro compases por cuatro
    //  carriles era el tope de cabezas del modelo viejo, y partir cada una
    //  por la mitad no deberia toparse con el techo.
    static constexpr int kMaxBloques = 256;
    //  LS4 marcadores de la cancion: una marca que solo nombra, INICIO (PLAY y exportar arrancan ahi),
    //  BUCLE (al acabar vuelve aqui), SALTO (al llegar salta a la marca siguiente) y PAUSA (para y reanuda ahi).
    enum TipoMarcador { kMarcaSolo = 0, kMarcaInicio, kMarcaBucle, kMarcaSalto, kMarcaPausa, kTiposMarcador };
    struct MarcadorSong
    {
        int compas = 0;
        int paso   = 0;
        int tipo   = kMarcaSolo;
    };
    static constexpr int kMaxMarcadores = 16;
    struct TablaBloques
    {
        int n = 0;
        std::array<BloqueSong, kMaxBloques> b {};
        int nm = 0;                                          // LS4 viajan con los bloques
        std::array<MarcadorSong, kMaxMarcadores> m {};
    };
    //  La construye y la publica el hilo de mensajes, como publicaClips. Sin
    //  punteros dentro, asi que la vieja solo necesita un `delete` fuera del
    //  hilo de audio.
    void publicaBloques (const BloqueSong* bloques, int cuantos) noexcept;
    void publicaMarcadores (const MarcadorSong* marcas, int cuantas) noexcept;   // LS4
    //  LS4 en el rebote no hay BUCLE ni PAUSA: la exportacion llega al final.
    void setMarcadoresEnVivo (bool v) noexcept { marcadoresEnVivo.store (v, std::memory_order_relaxed); }
    bool tomaPausaMarcador() noexcept { return pausaMarcador.exchange (false, std::memory_order_relaxed); }
    int  numBloques() const noexcept { return bloquesVivos.load (std::memory_order_relaxed); }
    //  LA SONDA DEL BANCO: que patron y que paso del patron disparo cada
    //  carril en su ultimo paso, `(bank << 16) | pasoDelPatron`, o -1 si el
    //  carril callo. Es lo unico que permite MEDIR que un bloque con offset 8
    //  suena por el paso 8 y no por el 0 -desde fuera no hay otra forma de
    //  saber que paso del patron se disparo-. Lo escribe el audio relajado y
    //  lo lee la auditoria.
    int  getUltimoDisparo (int lane) const noexcept
    {
        return (lane >= 0 && lane < kSongLanes)
                 ? ultimoDisparo[(size_t) lane].load (std::memory_order_relaxed) : -1;
    }

    AudioEngine();
    ~AudioEngine();

    // --- Audio thread ---
    void prepareToPlay (double sampleRate, int maxBlockSize, int inputChannels = 0) noexcept;
    void releaseResources() noexcept;
    void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) noexcept;
    //  codigo#22: el bloque por fases, cronometradas solo para el banco (StressTest)
    static constexpr int kFases = 14;
    static const char* nombreFase (int f) noexcept;
    //  ========================================================================
    //  calidad#: EL PELDANO DE CALIDAD, Y LO QUE PUEDE Y NO PUEDE TOCAR
    //  ========================================================================
    //
    //  `DeviceTier` ya tiene la doctrina escrita para la sintesis: «un proyecto
    //  tiene que sonar PEOR, NO DISTINTO, en un telefono flojo». Esto la
    //  extiende a los efectos, con tres peldanos y un suelo:
    //
    //    0 PLENA  reverb de 16 lineas, saturaciones a 2x. Lo de siempre.
    //    1 MEDIA  reverb de 8 lineas. Medido: -7.1 % de instrucciones del
    //             render; densidad de cola 0.96 -> 0.92 y el nivel igual.
    //    2 BAJA   + saturaciones a 1x. El sobremuestreo cuesta 8.9 % del
    //             render y lo que se pierde es alias: DRV pasa de -35.6 a
    //             -19.8 dB de pliegue con el drive a tope.
    //
    //  Y LO QUE NINGUN PELDANO TOCA: que efectos hay, el orden de la cadena,
    //  los parametros, el mapa de zonas ni la afinacion. Un peldano que cambie
    //  cual es la nota no es calidad, es otro instrumento.
    void setCalidad (int n) noexcept { calidad.store (juce::jlimit (0, 2, n), std::memory_order_relaxed); }
    int  getCalidad() const noexcept { return calidad.load (std::memory_order_relaxed); }

    //  carga#: lo que la cara pinta en el renglon CARGA.
    int   cargaVistos()  const noexcept { return cargaBloques.load (std::memory_order_relaxed); }
    int   cargaPasadas() const noexcept { return cargaPasados.load (std::memory_order_relaxed); }
    float cargaPeor()    const noexcept { return cargaPeorPc.load (std::memory_order_relaxed); }
    float cargaMedia()   const noexcept { return cargaMediaPc.load (std::memory_order_relaxed); }
    void  reiniciaCarga() noexcept
    {
        cargaBloques.store (0, std::memory_order_relaxed);
        cargaPasados.store (0, std::memory_order_relaxed);
        cargaPeorPc.store (0.0f, std::memory_order_relaxed);
        cargaMediaPc.store (0.0f, std::memory_order_relaxed);
    }

    void midePorFases (bool si) noexcept { if (si && ! porFases) for (int f = 0; f < kFases; ++f) { tFase[f] = 0; nFase[f] = 0; } porFases = si; }
    double msDeFase (int f) const noexcept { return juce::Time::highResolutionTicksToSeconds (tFase[f]) * 1000.0; }
    int vecesDeFase (int f) const noexcept { return nFase[f]; }

    // --- Triggers (message thread) ---
    void postNoteOn  (int slot, float vel = 1.0f) noexcept;   // uses the pad's stored params
    //  Audition: same note, but read from a point in the source instead of
    //  from the pad's trim. Nothing about the pad changes.
    void postNoteOnFrom (int slot, float from01, float vel = 1.0f) noexcept;
    //  Y AUDICION EN OTRA NOTA, que es lo que pide un teclado.
    //
    //  UNA NOTA DE INSTRUMENTO NO SE ACABA SOLA, y por eso el largo tiene tres
    //  respuestas y no dos.
    //
    //  Una muestra de percusion termina cuando se acaba el fichero: se dispara
    //  y ya esta. Una zona de instrumento DA VUELTAS -es lo que hace que una
    //  nota se sostenga- asi que una voz sin largo no termina nunca. Medido con
    //  un acorde en el secuenciador: la primera vuelta sonaba y la segunda ya
    //  no, porque las notas de la primera seguian vivas ocupando el pool.
    //
    //  kGateSuelta la sostiene QUIEN LA DISPARA -un dedo en un pad, una tecla,
    //  el MIDI- y mandara su NoteOff. kGateAuto es "dispara y se va": el
    //  secuenciador sin largo escrito, la cancion, el bote salvavidas. Ahi el
    //  motor pone UN PASO, que es lo que una casilla dura.
    //  Y kGateAudicion, que es "dispara y se va" desde la INTERFAZ - tocar un
    //  preset, una tecla del piano roll, un toque en la onda -. Dura mas que un
    //  paso porque no es musica sino escuchar: 1.2 s es lo que se tiene un dedo
    //  encima de una tecla para saber como suena.
    //
    //  Las tres se resuelven en triggerPad y SOLO donde hacen falta: una zona
    //  que no da vueltas se acaba sola, asi que a una campana de dos segundos
    //  no se le pone ningun largo. Ver el bloque que las convierte.
    static constexpr int kGateSuelta   = -1;
    static constexpr int kGateAuto     = -2;
    static constexpr int kGateAudicion = -3;
    static constexpr float kAudicionSeg = 1.2f;

    //  Existe porque la unica forma que habia de oir un semitono desde la
    //  interfaz era setPadPitch seguido de postNoteOn, y eso hace DOS danos:
    //  deja el pad afinado en la ultima tecla que se toco - el mando NOTA de la
    //  pagina PASO se movia solo por pasear por el piano - y ademas suena
    //  desafinado la primera vez, porque postNoteOn lee lo que hay ALMACENADO y
    //  el orden de las dos llamadas no es el orden en que el hilo de audio las
    //  ve. El semitono viaja en el comando; el pad no se toca.
    //  Ver kGateSuelta: kSostenida la sostiene quien la dispara y mandara su
    //  NoteOff -un dedo en un pad en modo tecla, una tecla del teclado de la
    //  ficha, el MIDI-, y es lo unico que puede decir "hasta que yo diga".
    static constexpr int kSostenida = kGateSuelta;

    void postNoteOnAt (int slot, int semis, float vel = 1.0f,
                       int gate = kGateAudicion) noexcept;
    void postNoteOff (int slot) noexcept;
    void postPanic() noexcept;
    void postTestTone() noexcept;

    void noteOnByLifeboat (int slot) noexcept;   // see postNoteOn

    //  --- MIDI -----------------------------------------------------------
    //  Entrada: la llama el hilo con el que JUCE entrega el MIDI, que NO es el
    //  de mensajes. Va por su propia cola. Ver MidiIo.h.
    //  CON EL SEMITONO Y POR NOTA. `postNoteOnFromMidi (slot, vel)` no llevaba
    //  afinacion, asi que un teclado maestro no podia tocar un instrumento:
    //  cada tecla disparaba un PAD distinto -`pad = nota - 36`- y una escala
    //  de DO sonaban ocho sonidos distintos. Y el apagado soltaba TODAS las
    //  voces del pad, asi que un acorde se caia entero al levantar un dedo.
    //  `semis` en el apagado es la misma tecla, o `Command::kTodasLasNotas`.
    void postNoteOnFromMidi  (int slot, int semis, float vel) noexcept;
    void postNoteOffFromMidi (int slot, int semis) noexcept;

    //  EL PEDAL DE SOSTENIDO (CC 64). Por la cola de MIDI y no por la de
    //  comandos: lo manda el mismo hilo que las notas, y esa cola es de UN
    //  productor por contrato. Una cola por productor.
    void postPedalFromMidi (bool abajo) noexcept;

    //  Salida: el hilo de AUDIO deja aqui cada golpe y otro hilo lo envia.
    //  Encenderla no cuesta nada cuando no hay nadie escuchando - el hilo de
    //  audio comprueba un bool atomico y no escribe.
    void setMidiOutEnabled (bool on) noexcept { midiOutOn.store (on, std::memory_order_relaxed); }
    bool isMidiOutEnabled() const noexcept { return midiOutOn.load (std::memory_order_relaxed); }
    MidiIo::NoteFifo& midiOutQueue() noexcept { return midiOut; }

    //  How many triggers the command queue has refused since the last check.
    //  Reading it clears it. A non-zero answer means taps are reaching the
    //  audio thread by the lifeboat rather than by the queue, which is worth
    //  rebuilding the device over.
    int takeDroppedCommands() noexcept { return droppedCommands.exchange (0, std::memory_order_relaxed); }

    // --- Per-pad params (message thread) ---
    //  jlimit deja pasar NaN; un NaN en un pad silenciaba a los demas (estabilidad#19).
    static float acota (float lo, float hi, float v, float siNo) noexcept { return std::isfinite (v) ? juce::jlimit (lo, hi, v) : siNo; }
    void setPadPitch   (int slot, float semis) noexcept { store (padPitch,   slot, acota (-48.0f, 48.0f, semis, 0.0f)); }
    //  Existe para el banco: "oir una nota no afina el pad" es una promesa que
    //  no se puede comprobar sin leer lo que quedo guardado.
    float getPadPitch (int slot) const noexcept
    {
        return (slot >= 0 && slot < kNumPads) ? padPitch[(size_t) slot].load (std::memory_order_relaxed) : 0.0f;
    }
    //  ACOTADOS EN LA PUERTA, no en quien llama.
    //
    //  Estos seis salian de `getProperty` sobre el fichero de proyecto y
    //  entraban con un `store` a pelo: un project.xml a medio escribir -o
    //  editado a mano- metia gain=1e30 o pan=900 en el hilo de audio, y el
    //  fader de la mesa SI acota al pintarse, asi que el mando ensenaba 0 dB y
    //  el motor tenia el numero crudo. Es lo mismo que loadMasterPref lleva
    //  escrito desde el dia que se escribio: se lee acotado al rango del mando.
    //  Y aqui y no en applyState, que es la unica puerta por la que pasan
    //  todos los caminos - el fichero, el mando, el bloqueo de paso y el kit.
    void setPadGain    (int slot, float g)     noexcept { store (padGain,    slot, acota (0.0f, 4.0f, g, 1.0f)); }
    void setPadStart   (int slot, int s)       noexcept { setPadVentana (slot, s, getPadEnd (slot)); }
    void setPadEnd     (int slot, int e)       noexcept { setPadVentana (slot, getPadStart (slot), e); }
    void setPadVentana (int slot, int s, int e) noexcept   // ventana#par: inicio y fin bajo el mismo contador
    {
        if (! juce::isPositiveAndBelow (slot, kNumPads)) return;
        ventanaSeq[(size_t) slot].fetch_add (1);
        padStart[(size_t) slot].store (s);
        padEnd[(size_t) slot].store (e);
        ventanaSeq[(size_t) slot].fetch_add (1);
    }
    int  getPadStart   (int slot) const noexcept { return juce::isPositiveAndBelow (slot, kNumPads) ? padStart[(size_t) slot].load() : 0; }
    int  getPadEnd     (int slot) const noexcept { return juce::isPositiveAndBelow (slot, kNumPads) ? padEnd[(size_t) slot].load() : 0; }
    //  La ventana con la que sonaria ahora un golpe del pad, en el hilo de audio (estabilidad#31; la usa el banco).
    std::pair<int, int> ventanaQueSuena (int slot) noexcept;
    void setPadLoop    (int slot, bool b)      noexcept { store (padLoop,    slot, b); }
    void setPadReverse (int slot, bool b)      noexcept { store (padReverse, slot, b); }
    //  Whether pitch drags the length with it (tape) or not (tone).
    void setPadKeepLength (int slot, bool b)   noexcept { store (padKeepLength, slot, b); }
    bool getPadKeepLength (int slot) const noexcept
    { return slot >= 0 && slot < kNumPads && padKeepLength[(size_t) slot].load (std::memory_order_relaxed); }
    //  tempo#sincro: cuantos tiempos dura la ventana del pad; 0 = suena a su velocidad, >0 = se estira al tempo del proyecto sin desafinar.
    void  setPadTiempos (int slot, float t) noexcept { store (padTiempos, slot, juce::jlimit (0.0f, 256.0f, t)); }
    float getPadTiempos (int slot) const noexcept
    { return juce::isPositiveAndBelow (slot, kNumPads) ? padTiempos[(size_t) slot].load (std::memory_order_relaxed) : 0.0f; }
    //  tempo#sincro: los tiempos que mas se parecen a `segundos` al tempo `bpm` (1, 2, 4, 8...), en escala logaritmica.
    static float tiemposPara (double segundos, double bpm) noexcept
    {
        const double negras = segundos * bpm / 60.0;
        if (! (negras > 0.0)) return 0.0f;
        return (float) std::pow (2.0, juce::jlimit (-2.0, 8.0, std::round (std::log2 (negras))));
    }
    double estiraDe (const Voice& v, float tiempos) const noexcept;
    void setPadChoke   (int slot, int group)   noexcept { store (padChoke,   slot, group); }   // 0 = none
    //  AUTOCUT: a pad that cuts ITSELF. CHOKE settles arguments between
    //  different pads (the open hat and the closed one); this one is about a
    //  pad retriggering over its own tail, which is what a hardware sampler
    //  does by default and what makes a stab or a vocal sound like one
    //  instrument instead of a chorus of itself.
    void setPadSelfCut (int slot, bool on)     noexcept { store (padSelfCut, slot, on); }
    bool getPadSelfCut (int slot) const noexcept
    { return slot >= 0 && slot < kNumPads && padSelfCut[(size_t) slot].load (std::memory_order_relaxed); }
    void setPadPan     (int slot, float p)     noexcept { store (padPan,     slot, acota (-1.0f, 1.0f, p, 0.0f)); }
    //  ANCHO ESTEREO: 0 mono, 1 como viene, 2 el doble de lado. Ver Voice::ancho:
    //  el pan dice DONDE esta el sonido y esto CUANTO ocupa, y son dos cosas.
    void setPadAncho   (int slot, float w)     noexcept { store (padAncho,   slot, acota (0.0f, 2.0f, w, 1.0f)); }
    float getPadAncho (int slot) const noexcept
    {
        return (slot >= 0 && slot < kNumPads) ? padAncho[(size_t) slot].load (std::memory_order_relaxed) : 1.0f;
    }
    void setPadAttack  (int slot, float ms)    noexcept { store (padAttack,  slot, acota (0.0f, 10000.0f, ms, 0.0f)); }
    void setPadRelease (int slot, float ms)    noexcept { store (padRelease, slot, acota (0.0f, 20000.0f, ms, 0.0f)); }

    //  QUIEN MANDA EN LA SUELTA: el preset del instrumento o el mando CAIDA.
    //
    //  Hace falta un bit porque las dos respuestas son correctas en momentos
    //  distintos. Un instrumento recien cargado tiene que sonar con la suelta
    //  que su fila declara -la tabla escribe `rel` de 0.030 a 2.200 s, o sea
    //  73.3:1, y los 384 sonaban a 0.180 s fijos: 129 de 384 a mas de un factor
    //  dos de lo que pedian, 41 a mas de cuatro-. Pero en cuanto alguien mueve
    //  CAIDA, manda CAIDA, o el mando seria de adorno en 15 de 24 familias.
    //
    //  Y CERO POR DEFECTO, que es "manda padRelease": es lo que vale un pad
    //  normal, y es lo que vale un proyecto guardado antes de esto -la
    //  propiedad `relp` no esta en el fichero, asi que su ausencia significa el
    //  defecto ANTIGUO, que es la regla de compatibilidad de la casa-.
    void setPadSueltaPreset (int slot, bool on) noexcept { store (padSueltaPreset, slot, on ? 1 : 0); }

    //  EL FILTRO DEL PAD. Un paso bajo por pad, con corte y resonancia.
    //
    //  Va aqui y no dentro de Voice porque un filtro es del PAD y no de cada
    //  golpe: dieciseis disparos del mismo bombo comparten un filtro, igual
    //  que en cualquier sampler, y meterlo en la voz habria hecho que cada
    //  redisparo reiniciara el estado del filtro - un chasquido en cada nota
    //  cuando el corte esta bajo. Ademas el bucle interior de Voice::render
    //  se recorre hasta cuarenta y ocho veces por bloque y este no: una vez
    //  por pad que suene.
    //
    //  ABIERTO ES GRATIS, y por eso no hay interruptor: con el corte arriba y
    //  la resonancia a cero el pad no pasa por aqui - ni siquiera por el
    //  camino separado que hace falta para filtrarlo. Un mando de mas que
    //  apagar es un mando que la gente deja mal puesto.
    void setPadCutoff (int slot, float hz) noexcept
    {
        if (slot < 0 || slot >= kNumPads) return;
        padCutoff[(size_t) slot].store (juce::jlimit (20.0f, kFiltOpenHz, hz), std::memory_order_relaxed);
        //  Y EL BLOQUEO DE PASO SE RINDE: quien toca el mando manda. Sin esto,
        //  un patron con un paso bloqueado dejaria el pad sordo a su propio
        //  CORTE para siempre - el bloqueo se queda puesto hasta que otro paso
        //  diga otra cosa, que es lo que tiene que hacer mientras suena y no
        //  cuando la persona lo mueve a mano.
        pasoCutoff[(size_t) slot].store (-1.0f, std::memory_order_relaxed);
        refreshFiltMask (slot);
    }
    void setPadReso (int slot, float r) noexcept
    {
        if (slot < 0 || slot >= kNumPads) return;
        padReso[(size_t) slot].store (juce::jlimit (0.0f, 1.0f, r), std::memory_order_relaxed);
        refreshFiltMask (slot);
    }
    float getPadCutoff (int slot) const noexcept
    { return (slot >= 0 && slot < kNumPads) ? padCutoff[(size_t) slot].load (std::memory_order_relaxed) : kFiltOpenHz; }
    float getPadReso (int slot) const noexcept
    { return (slot >= 0 && slot < kNumPads) ? padReso[(size_t) slot].load (std::memory_order_relaxed) : 0.0f; }

    static constexpr float kFiltOpenHz = 20000.0f;   // corte arriba del todo = sin filtro

    //  EL FUNDIDO DE LOS BORDES DEL RECORTE. Ver Voice::fadeInSamp.
    //
    //  No es el ataque del pad: ese cuenta desde que se golpea y suena una vez.
    //  Este cuenta desde el borde de la ventana, asi que en un bucle suena en
    //  cada vuelta y en un troceado suaviza el sitio por el que se corto.
    void setPadFadeIn  (int slot, float ms) noexcept { store (padFadeIn,  slot, juce::jlimit (0.0f, 500.0f, ms)); }
    void setPadFadeOut (int slot, float ms) noexcept { store (padFadeOut, slot, juce::jlimit (0.0f, 500.0f, ms)); }
    float getPadFadeIn  (int slot) const noexcept
    { return (slot >= 0 && slot < kNumPads) ? padFadeIn[(size_t) slot].load (std::memory_order_relaxed) : 0.0f; }
    float getPadFadeOut (int slot) const noexcept
    { return (slot >= 0 && slot < kNumPads) ? padFadeOut[(size_t) slot].load (std::memory_order_relaxed) : 0.0f; }
    //  Mute and solo fold into the SAME gain the voices already follow at
    //  control rate, so they take hold on notes that are already sounding —
    //  a mute you have to wait out is not a mute.
    void setPadMute    (int slot, bool m)      noexcept { store (padMute, slot, m); refreshSolo(); }
    void setPadSolo    (int slot, bool s)      noexcept { store (padSolo, slot, s); refreshSolo(); }
    bool isPadMuted    (int slot) const noexcept { return slot >= 0 && slot < kNumPads && padMute[(size_t) slot].load (std::memory_order_relaxed); }
    bool isPadSoloed   (int slot) const noexcept { return slot >= 0 && slot < kNumPads && padSolo[(size_t) slot].load (std::memory_order_relaxed); }
    bool anySolo() const noexcept { return soloActive.load (std::memory_order_relaxed); }
    void clearSolo() noexcept { for (auto& s : padSolo) s.store (false, std::memory_order_relaxed); refreshSolo(); }

    // Audible gain for a pad = its own level, silenced by mute or by someone
    // else's solo.
    float effectiveGain (int slot) const noexcept
    {
        if (slot < 0 || slot >= kNumPads) return 0.0f;
        if (padMute[(size_t) slot].load (std::memory_order_relaxed)) return 0.0f;
        if (soloActive.load (std::memory_order_relaxed)
            && ! padSolo[(size_t) slot].load (std::memory_order_relaxed)) return 0.0f;
        return padGain[(size_t) slot].load (std::memory_order_relaxed);
    }
    int  getSampleLength (int slot) const noexcept;   // 0 if none

    //  Does the engine have a sound for this pad - adopted OR on its way?
    //
    //  getSampleLength answers only the first, because it reads the pointer
    //  the audio thread owns and adoption happens at the top of a render
    //  block. With no device open no block ever runs, so a freshly published
    //  pad reads as empty forever. That is fine for the audio thread and
    //  useless for anyone asking "did this land", which is what the bench and
    //  the interface actually want to know.
    bool hasSampleFor (int slot) const noexcept
    {
        if (! juce::isPositiveAndBelow (slot, kNumPads)) return false;
        return padSample[(size_t) slot] != nullptr
            || pendingPad[(size_t) slot].load (std::memory_order_acquire) != nullptr;
    }

    //  Polyphony, decided by the device rather than by a constant. Called once
    //  before any audio runs; both values are plain ints because nothing reads
    //  them except the audio thread, and it reads them after they are set.
    void setPolyphony (int totalVoices, int perPad) noexcept
    {
        const int lim = juce::jlimit (4, kNumVoices, totalVoices);
        limitePedido.store (lim);   // voces#limite: lo aplica el audio, que apaga lo que queda fuera
        //  EL SUELO SALE DEL ACORDE Y NO DE LA GAMA. Un acorde escrito en la
        //  rejilla suena entero o la rejilla miente, y el tope por pad estaba
        //  en 4 en la gama baja y 6 en la media: al subir el acorde a ocho
        //  notas, tres de las cuatro gamas se comian las ultimas sin que nada
        //  lo dijera - la nota se escribe, se ve y no se oye, que es el peor
        //  de los fallos porque no deja rastro. Medido en StressTest con
        //  setPolyphony(32,4): un acorde de ocho daba SIETE voces de pico y no
        //  ocho. Siete y no cuatro porque robar una voz es un fundido y no un
        //  corte: la robada sigue viva unos milisegundos y el pico la cuenta.
        //  O sea que la cifra que delata el tope es UNA voz de menos, no
        //  cuatro - la comprobacion barata no lo habria visto.
        //
        //  Salvo que el aparato no de ni para eso: con un pool de 4 voces el
        //  suelo es el pool, porque un pad no puede llevarse mas de lo que hay.
        const int piso = juce::jmin (lim, kExtraNotes + 1);
        porPadPedido.store (juce::jlimit (piso, lim, juce::jmax (perPad, piso)));
    }
    int getPolyphony() const noexcept { return limitePedido.load(); }

    //  Where this pad's read head is inside its whole source, 0..1, or -1 when
    //  nothing of it is sounding. Cosmetic: the UI draws it, nobody acts on it,
    //  so a block's worth of staleness is exactly right.
    float getPadPosition01 (int slot) const noexcept
    {
        return (slot >= 0 && slot < kNumPads)
                 ? padPos[(size_t) slot].load (std::memory_order_relaxed) : -1.0f;
    }

    //  How much of the pool is in use. Read by the UI for a polyphony readout
    //  and by the offline checks; a benign race with the audio thread is fine
    //  for both, since neither acts on the number.
    //  Lo que el hilo de audio tuvo que arreglar y nadie mas ve: bloques mas
    //  largos que el preparado, partidos, y golpes que esperaban en la cola
    //  mientras el flujo estaba parado, tirados. Se leen y se ponen a cero.
    int takeBloquesGrandes() noexcept { return bloquesGrandes.exchange (0, std::memory_order_relaxed); }
    //  Cuantos eventos tiene la ultima tabla de AUTO publicada. Banco.
    int automacionPublicada() const noexcept
    {
        const juce::SpinLock::ScopedLockType sl (autoCopiaLock);
        return autoCopia->n;
    }
    int takeGolpesViejos() noexcept   { return golpesViejos.exchange (0, std::memory_order_relaxed); }
    int getActiveVoiceCount() const noexcept
    {
        int n = 0;
        for (const auto& v : voices) if (v.active) ++n;
        return n;
    }

    // --- Samples (message thread) ---
    void publishSample (int slot, SampleBuffer::Ptr newBuffer) noexcept;

    //  TAKE THE SOUND OFF A PAD - and mean it.
    //
    //  publishSample (slot, nullptr) reads like the way to do this and is a
    //  no-op: it returns early on a null buffer. So every place that emptied a
    //  pad - cancelling an audition, opening a project with fewer pads, NUEVO -
    //  emptied only the INTERFACE. The engine kept the buffer, the sequencer
    //  kept triggering it, and the pad you had just cleared went on making the
    //  sound of whatever used to be there.
    //
    //  A pad cannot be cleared by publishing, because "nothing" is exactly the
    //  value publishing uses to mean "no change". It needs a flag of its own,
    //  which the audio thread consumes at the top of a block the same way it
    //  adopts an incoming buffer.
    void clearPad (int slot) noexcept
    {
        if (juce::isPositiveAndBelow (slot, kNumPads))
        {
            ventanaPara[(size_t) slot].store (nullptr);   // estabilidad#31: la ventana la escribe solo este hilo
            setPadVentana (slot, 0, 0);
            padSrcSr[(size_t) slot].store (0.0f, std::memory_order_relaxed);
            pendingClear[(size_t) slot].store (true, std::memory_order_release);
        }
    }
    void collectRetiredSamples() noexcept;

    //  UN CLIP ES UNA REFERENCIA, no un fichero que se abre.
    //
    //  Apunta a un `SampleBuffer` que YA esta publicado y contado, dice en que
    //  compas de la cancion empieza, que trozo de la fuente suena y con que
    //  ganancia. El hilo de audio solo lee: ni reserva, ni suelta, ni abre
    //  nada, que es el invariante que gobierna todo lo de aqui.
    //
    //  El compas se guarda en COMPASES y el largo en MUESTRAS, y esa mezcla es
    //  deliberada: un compas es tiempo musical -se mueve si cambia el tempo- y
    //  el audio de un clip mide lo que mide. Sin estirado, un clip grabado a
    //  120 deja de encajar si el proyecto se pone a 140, que es exactamente lo
    //  que hace cualquier DAW sin warp puesto.
    struct ClipAudio
    {
        SampleBuffer* fuente = nullptr;
        int   pista  = 0;         // 0..kAudioTracks-1
        int   compas = 0;         // donde empieza, en compases de la cancion
        //  Y EN QUE PASO GUARDADO DE ESE COMPAS, que es la mitad que faltaba.
        //
        //  Con solo el compas, una toma caia siempre en el filo: grabar una
        //  voz que entra a la mitad del compas 3 y colocarla donde entra era
        //  imposible -«colocarlo donde debe», textual- porque el unico sitio
        //  donde se podia soltar era el 3 o el 4, o sea medio compas de error,
        //  que a 120 son 1000 ms. El desfase va en PASOS GUARDADOS y no en
        //  muestras por lo mismo que el compas va en compases: es tiempo
        //  musical y se mueve con el tempo, mientras que el audio del clip
        //  mide lo que mide. Cuanto dura un paso lo dice `pasosPorCompas()`,
        //  que es la unica dueña de esa cuenta desde la tanda de la rejilla.
        int   paso   = 0;         // 0..pasosPorCompas()-1 dentro de ese compas
        int   desde  = 0;         // primera muestra de la fuente que suena
        int   largo  = 0;         // cuantas muestras suenan
        float gain   = 1.0f;
    };

    //  La tabla es INMUTABLE y se publica entera por intercambio de puntero,
    //  igual que un buffer de pad (ver pendingPad): el hilo de audio la adopta
    //  al principio del bloque y la vieja se va a la cola de retirados para que
    //  la suelte el hilo de mensajes. Cambiar los clips en su sitio seria una
    //  lectura rota a medio bloque, y tomar un cerrojo esta prohibido.
    struct TablaClips
    {
        int n = 0;
        std::array<ClipAudio, kMaxClips> c {};
    };

    //  La construye y la publica el hilo de mensajes. Se queda una referencia
    //  de cada fuente mientras la tabla viva: un clip cuyo buffer se suelte por
    //  otro lado dejaria al audio leyendo memoria liberada.
    void publicaClips (const ClipAudio* clips, int cuantos) noexcept;
    //  LS2 los clips publicados en `s`, a este motor (rebote): pista < 0 todos.
    void copiaClipsDe (const AudioEngine& s, int pista = -1) noexcept;
    //  Cuantos clips con fuente hay en la ultima tabla publicada (mensajes).
    int  clipsPublicados (int pista = -1) const noexcept;

    // ------------------------------------------------------------------
    //  LA AUTOMATIZACION, que es lo que separa «toco los efectos» de «el
    //  rebote suena como lo toque».
    //
    //  Hasta aqui un parametro de efecto era UN numero: el que estuviera
    //  puesto al exportar. La fila de la cara sirve para tocar en directo -es
    //  la mitad de por que existe- y todo eso se perdia en el rebote, asi que
    //  la unica forma de que un barrido de filtro saliera en el fichero era
    //  quedarse quieto y no tocarlo.
    //
    //  UN EVENTO ES UN PASO DE LA CANCION Y UN VALOR, y va en la LINEA DE
    //  TIEMPO y no en el patron: es la misma decision que ya tomaron los
    //  clips, y por lo mismo -un barrido de ocho compases no es de ningun
    //  patron-. En modo patron no se escribe ni se reproduce nada, que dos
    //  relojes para una automatizacion son dos reglas.
    struct EventoAuto
    {
        int          paso  = 0;    // paso absoluto de la cancion
        juce::uint8  fx    = 0;    // tipo de efecto, no ranura: lo que suena
        juce::uint8  par   = 0;    // 0..kNumParFx-1: los ocho, desde la tanda 32
        //  Y EL CANAL, que cabe en el hueco de alineacion que ya habia: doce
        //  bytes antes y doce despues. Un inserto es de un canal, asi que un
        //  barrido de filtro sin decir cual se aplicaria siempre al cero.
        juce::uint8  canal = 0;
        float        valor = 0.0f;
    };
    static_assert (sizeof (EventoAuto) == 12, "el canal tiene que caber en el hueco");

    //  Cuatro mil eventos son 62 compases de los 64 que la cancion admite
    //  moviendo un parametro en CADA paso, o veintiuno moviendose a la vez
    //  cada cuatro pasos. Y el tope se cuenta, que un tope que se supera en
    //  silencio no protege: esconde.
    static constexpr int kMaxAuto = 4096;
    struct TablaAuto
    {
        int n = 0;
        std::array<EventoAuto, kMaxAuto> e {};
    };

    //  UN PARAMETRO DE EFECTO, POR SU NUMERO. Esta traduccion vivia entera en
    //  `MainComponent::pushFxParam` -un switch de veintiun casos- y ahi era
    //  correcta mientras el unico que movia un parametro fuese un mando. Con
    //  la automatizacion hay un segundo cliente Y esta en el hilo de audio,
    //  asi que copiarla habria sido la misma regla escrita dos veces: la que
    //  se quedara vieja dejaria un parametro que se automatiza y no suena.
    //  Vive aqui, que es donde estan los atomicos.
    void setFxParam (int canal, int fx, int par, float v) noexcept;

    //  Y SU LECTOR, que es lo que le faltaba a esta tabla desde que existe: la
    //  cara guardaba en el fichero de proyecto lo que tuvieran sus sesenta y
    //  tres deslizadores, o sea el ALMACEN, y con dieciseis canales esos
    //  deslizadores pasan a ser una VENTANA al canal de delante. Quien tiene
    //  los 1008 numeros es el motor.
    float getFxParam (int canal, int fx, int par) const noexcept
    {
        if (! juce::isPositiveAndBelow (fx, kNumFx) || ! juce::isPositiveAndBelow (par, kNumParFx))
            return 0.0f;
        return fxParamDe (canal, fx, par).load (std::memory_order_relaxed);
    }

    void publicaAutomacion (const EventoAuto* ev, int cuantos) noexcept;
    int  numAuto() const noexcept { return autoVivos.load (std::memory_order_relaxed); }
    //  ESCRIBIR APAGA LEER, que es lo unico que separa grabar de pelearse con
    //  lo grabado: con el modo de escritura armado, los eventos de la pasada
    //  anterior no se aplican - si no, el mando se movia solo debajo del dedo.
    void setAutoEscribe (bool on) noexcept { autoEscribe.store (on, std::memory_order_relaxed); }
    bool isAutoEscribe() const noexcept { return autoEscribe.load (std::memory_order_relaxed); }
    //  En que paso de la cancion esta el transporte, para que quien graba sepa
    //  donde poner el evento. -1 si no hay cancion rodando.
    int  pasoDeCancion() const noexcept { return pasoAuto.load (std::memory_order_relaxed); }
    void renderClick (juce::AudioBuffer<float>& out, int offset, int n) noexcept;
    int  numClips() const noexcept { return clipsVivos.load (std::memory_order_relaxed); }

    void setPistaMute (int pista, bool on) noexcept
    {
        if (pista >= 0 && pista < kAudioTracks)
            pistaMute[(size_t) pista].store (on, std::memory_order_relaxed);
    }
    bool isPistaMute (int pista) const noexcept
    {
        return pista >= 0 && pista < kAudioTracks
            && pistaMute[(size_t) pista].load (std::memory_order_relaxed);
    }
    //  Punteros que la cola de retirados tuvo que tirar por estar llena, o sea
    //  buffers cuya cuenta no bajara nunca. Cero es lo unico correcto.
    int takeRetiredLost() noexcept { return retired.takePerdidos(); }

    // --- Sequencer (message thread) ---
    void setPlaying (bool p) noexcept { playing.store (p, std::memory_order_relaxed); }

    //  MASTER GAIN, for ducking under a notification.
    //
    //  A chime from another app is not a reason to tear the audio device
    //  down: it lasts a third of a second, and rebuilding the stream around
    //  it costs more than it saves and puts the instrument through the one
    //  path where it can come back silent. Turning the master down for a
    //  moment is what the system is asking for, and it costs nothing.
    //
    //  Ramped in the render, never stepped: a jump straight to a quarter is a
    //  click, and a click is what the notification was trying to avoid.
    //  EL LIMITADOR DE SEGURIDAD ES DE LA ESCUCHA, NO DE LA OBRA.
    //
    //  Existe para que dieciseis pads a tope mas un delay realimentado no
    //  lleguen al DAC por encima de 0 dBFS y salgan recortados a hacha. Eso es
    //  monitorizacion. Pero renderNextBlock es TAMBIEN lo que usa el Exporter,
    //  asi que el master exportado salia con el limitador ya impreso - y el
    //  Exporter, justo despues, medía el pico y bajaba la ganancia "para no
    //  saturar" sobre una señal que ya venia saturada. Media un pico que el
    //  limitador acababa de aplastar, no lo encontraba nunca por encima de 1.0
    //  y anunciaba que no habia hecho falta bajar nada.
    //
    //  Puesto a false, el motor entrega la suma tal cual y el Exporter mide y
    //  compensa de verdad, que es lo que su propio comentario dice que hace.
    void setSafetyLimiter (bool on) noexcept { safetyLimiter.store (on, std::memory_order_relaxed); }

    //  Y LO QUE APRIETA SE VE. El limitador aplastaba sin decirlo: en la
    //  feria (J2) +16 dB nominales salian +0,5 en el kick y nadie sabia
    //  donde se habian quedado. El hilo de audio deja el peor recorte desde
    //  la ultima lectura -cuantas veces mas grande entraba que salia- y la
    //  pantalla lo recoge y lo escribe en dB. Uno es «no ha tocado nada».
    float tomaRecorte() noexcept { return limRecorte.exchange (1.0f, std::memory_order_relaxed); }

    //  EL MASTER SON DOS COSAS Y NO UNA, y mezclarlas es un fallo con forma de
    //  simplificacion.
    //
    //  masterTarget -lo unico que lee el hilo de audio- valia para atenuar por
    //  un aviso del sistema: 0.28 al llegar la notificacion y 1.0 al volver. Si
    //  el mando de la persona escribiera ahi tambien, la primera notificacion
    //  se llevaria su nivel por delante: el aviso baja a 0.28, el aviso pasa,
    //  y el "vuelve a 1.0" pone el master AL MAXIMO aunque estuviera a la
    //  mitad. Y con el vigilante de seis segundos detras, tambien pasaria sin
    //  que llegue el GAIN de vuelta.
    //
    //  Asi que se guardan por separado y el objetivo es el PRODUCTO. Lo que se
    //  restaura al recuperar el foco es el permiso para sonar, no un numero.
    //  Y EL TOPE NO ES LA UNIDAD.
    //
    //  Estaba acotado en 1.0 con el argumento de que por encima solo se gana
    //  empujar el limitador, y ese argumento da por hecho que la senal YA esta
    //  en el techo. No lo esta: la fabrica esta igualada por SONORIDAD, no por
    //  pico, asi que un patron de verdad llega a 0.566 -medido en el banco del
    //  motor, con 0.00% de saturacion-. Son casi cinco decibelios de margen que
    //  la maquina no podia usar, porque el unico mando que sube el conjunto
    //  entero solo sabia bajar.
    //
    //  Y los dieciseis canales SI llegan a +12. O sea que para subir la maquina
    //  habia que subir dieciseis faders uno a uno - y eso no es lo mismo: cada
    //  uno entra en el bus por su lado y la mezcla se mueve. El master llega
    //  ahora al mismo sitio que ellos, que ademas es el numero que ya existe.
    static constexpr float kMasterMaxGain = 3.9810717f;   // +12 dB, el mismo tope que un canal

    void setMasterUser (float g) noexcept
    {
        masterUser.store (juce::jlimit (0.0f, kMasterMaxGain, g), std::memory_order_relaxed);
        refreshMasterTarget();
    }
    float getMasterUser() const noexcept { return masterUser.load (std::memory_order_relaxed); }

    void setDucked (bool on) noexcept
    {
        ducked.store (on, std::memory_order_relaxed);
        refreshMasterTarget();
    }
    bool isDucked() const noexcept { return ducked.load (std::memory_order_relaxed); }

    //  Cuanto se baja por un aviso. Aqui y no en quien lo llama: el numero es
    //  del motor porque la rampa que lo sigue tambien lo es.
    static constexpr float kDuckGain = 0.28f;

    //  El efectivo, que es el producto de los dos. Solo lo miran las pruebas y
    //  el hilo de audio: nadie DECIDE con este numero.
    float getMasterGain() const noexcept { return masterTarget.load (std::memory_order_relaxed); }
    bool isPlaying() const noexcept   { return playing.load (std::memory_order_relaxed); }
    // float, not double: atomic<double> is NOT lock-free on 32-bit ARM, and
    // this is read inside the audio callback (the Android armeabi-v7a build
    // would otherwise take a runtime lock there).
    void setBpm (double b) noexcept   { bpm.store ((float) b, std::memory_order_relaxed); }
    double getBpm() const noexcept    { return (double) bpm.load (std::memory_order_relaxed); }

    //  MUESTRAS POR COMPAS AL TEMPO DE AHORA, y publica porque la cara la
    //  necesita: un clip se guarda en muestras -el audio mide lo que mide- y la
    //  linea de tiempo lo dibuja en compases, asi que alguien tiene que
    //  traducir. Escrita UNA vez y aqui, que es donde viven el tempo y la
    //  frecuencia: la misma cuenta hecha en la cara con `getBpm` y una
    //  frecuencia supuesta es la regla duplicada de siempre, y el sintoma
    //  seria un clip dibujado donde no suena.
    double muestrasPorCompas() const noexcept { return samplesPerStepNow() * (double) pasosPorCompas(); }
    double getSystemSampleRate() const noexcept { return systemSampleRate; }   // LS2

    //  EL METRONOMO. Una ayuda para tocar y no parte de la cancion: ver
    //  copyStateFrom, donde deliberadamente NO viaja.
    void setClick (bool on) noexcept { clickOn.store (on, std::memory_order_relaxed); }
    bool isClick() const noexcept    { return clickOn.load (std::memory_order_relaxed); }

    //  LA CUENTA ATRAS, en compases. Mientras dura suena el clic y la cancion
    //  no avanza; al acabar, el transporte arranca solo.
    void armaCuentaAtras (int compases) noexcept
    {
        cuentaPasos.store (juce::jlimit (0, 8, compases) * pasosPorCompas(), std::memory_order_relaxed);
    }
    bool enCuentaAtras() const noexcept { return cuentaPasos.load (std::memory_order_relaxed) > 0; }

    //  Prepara la toma y la deja ARMADA: no graba todavia. El hilo de audio la
    //  arranca en el primer paso que ya no es de la cuenta, o sea en la linea
    //  de compas. Ver renderNextBlock.
    void armaGrabacionEnCuenta (int slot) noexcept
    {
        if (slot < 0 || slot >= kNumPads) return;
        recordSlot = slot;
        recordPos.store (0, std::memory_order_relaxed);
        recordFromMaster.store (false, std::memory_order_release);
        compasGrabado.store (-1, std::memory_order_relaxed);
        grabarTrasCuenta.store (true, std::memory_order_release);
    }
    //  En que compas empezo la toma. Lo apunta quien la arranca, que es el
    //  unico que sabe el instante exacto.
    int getCompasGrabado() const noexcept { return compasGrabado.load (std::memory_order_relaxed); }
    void setStep (int patternIdx, int step, int pad, bool on) noexcept;
    //  «Este paso ya lo ha tocado la persona»: su primera vuelta no lo repite.
    void yaTocado (int bank, int step, int pad) noexcept
    {
        const int clave = (bank << 16) | (step << 6) | pad;
        for (auto& t : tocados)
        {
            int libre = -1;
            if (t.compare_exchange_strong (libre, clave, std::memory_order_relaxed)) return;
        }
    }
    void clearPattern (int patternIdx) noexcept;
    int  getPlayStep() const noexcept { return playStep.load (std::memory_order_relaxed); }
    // How far through the current step we are, 0..1. The UI needs it to
    // quantise a live pad hit to the NEAREST step instead of always the one
    // that happens to be sounding — a hit landing just before the beat would
    // otherwise be written a whole 16th late.
    float getStepPhase() const noexcept { return stepPhase.load (std::memory_order_relaxed); }

    // --- Pattern length (message thread) ---
    //  How many steps (kMinPatLen..kMaxPatLen, i.e. 16..64) play before this
    //  bank loops/hands off to the next chain entry — FL-Studio-style
    //  variable pattern length.
    void setPatternLength (int patternIdx, int len) noexcept;
    int  getPatternLength (int patternIdx) const noexcept;

    // --- Pattern chain (message thread) ---
    //  editPattern is the bank the UI edits/steps; when the chain is empty,
    //  playback simply loops editPattern (legacy single-pattern behaviour).
    //  A non-empty chain plays its pattern banks in order, looping the chain.
    void setEditPattern (int p) noexcept { editPattern.store (juce::jlimit (0, kNumPatterns - 1, p), std::memory_order_relaxed); }
    int  getEditPattern() const noexcept { return editPattern.load (std::memory_order_relaxed); }
    bool addToChain (int patternIdx) noexcept;
    void clearChain() noexcept { chainLength.store (0, std::memory_order_relaxed); }
    int  getChainLength() const noexcept { return chainLength.load (std::memory_order_relaxed); }
    int  getChainSlot (int i) const noexcept { return (i >= 0 && i < kMaxChain) ? chainSlots[(size_t) i].load (std::memory_order_relaxed) : 0; }
    int  getPlayingPattern() const noexcept { return playingPattern.load (std::memory_order_relaxed); }

    // --- Song / playlist (message thread) --------------------------------
    void setSongMode (bool on) noexcept { songMode.store (on, std::memory_order_relaxed); }
    bool isSongMode() const noexcept    { return songMode.load (std::memory_order_relaxed); }
    //  La cancion en si vive en la tabla de bloques (ver BloqueSong y
    //  publicaBloques); aqui solo queda lo que no es un bloque: cuantos
    //  compases mide, que carriles callan y el tramo en bucle.
    void setSongLength (int bars) noexcept { songBars.store (juce::jlimit (1, kSongBars, bars), std::memory_order_relaxed); }
    int  getSongLength() const noexcept    { return songBars.load (std::memory_order_relaxed); }

    //  SILENCIAR UN CARRIL. Cuatro carriles suenan a la vez y hasta ahora la
    //  unica forma de oir uno solo era borrar los otros tres y volver a
    //  escribirlos - o sea, no habia forma. Se lee en el arranque de cada
    //  compas, que es donde el carril decide que patron adopta: silenciar en
    //  mitad de un compas cortaria un patron por la mitad, y lo que se
    //  silencia es una PISTA, no un sonido.
    void setSongLaneMute (int lane, bool m) noexcept
    {
        if (lane < 0 || lane >= kSongLanes) return;
        songLaneMute[(size_t) lane].store (m, std::memory_order_relaxed);
    }
    bool isSongLaneMuted (int lane) const noexcept
    {
        return lane >= 0 && lane < kSongLanes
            && songLaneMute[(size_t) lane].load (std::memory_order_relaxed);
    }

    //  El silencio de UN bloque suelto es un campo del bloque (`BloqueSong::mudo`)
    //  desde que la cancion es una lista y no una celda por compas: antes era
    //  un bit por compas en un uint64 por carril, que no puede decir «este
    //  bloque de ocho pasos si y el de al lado no».

    //  EL BUCLE DE UN TRAMO. Trabajar en el estribillo de una cancion de
    //  treinta y dos compases queria decir esperar a que diera la vuelta
    //  entera; con el bucle puesto, el transporte da la vuelta al tramo que
    //  estas mirando. Dos compases, no dos pasos: un bucle que empieza a
    //  mitad de compas no es un tramo de una cancion.
    //
    //  De cero a cero significa APAGADO, para que el estado por defecto de un
    //  proyecto viejo sea el de siempre.
    void setSongLoop (int fromBar, int toBar) noexcept
    {
        songLoopA.store (juce::jlimit (0, kSongBars - 1, fromBar), std::memory_order_relaxed);
        songLoopB.store (juce::jlimit (0, kSongBars,     toBar),   std::memory_order_relaxed);
    }
    void clearSongLoop() noexcept { songLoopA.store (0, std::memory_order_relaxed);
                                    songLoopB.store (0, std::memory_order_relaxed); }
    int  getSongLoopFrom() const noexcept { return songLoopA.load (std::memory_order_relaxed); }
    int  getSongLoopTo()   const noexcept { return songLoopB.load (std::memory_order_relaxed); }
    bool hasSongLoop() const noexcept
    { return songLoopB.load (std::memory_order_relaxed) > songLoopA.load (std::memory_order_relaxed); }
    int  getSongBar() const noexcept       { return songBar.load (std::memory_order_relaxed); }

    // --- Piano roll: per-step semitone offset from the pad's own pitch ---
    //  (message thread). Lets one pad's sample play a melody across the
    //  16-step grid instead of one fixed pitch per pad.
    void setStepNote (int patternIdx, int step, int pad, int semis) noexcept;
    //  LAS SIETE NOTAS DE MAS. Ver stepChord. La raiz es setStepNote; estas
    //  son las que la acompanan, e `indice` va de 0 a 6. Un semitono fuera de
    //  rango o `puesta = false` apagan esa voz del acorde.
    //
    //  ERAN TRES -cuatro notas por paso- y la queja fue "solo se pueden poner
    //  cuatro notas en el mismo acorde, no podemos estar tan limitados". El
    //  tope no lo habia elegido nadie: era lo que cabia en el uint32 de
    //  stepChord, tres bytes de semitono mas tres bits de presencia, 27 de 32.
    //  En un uint64 caben SIETE bytes mas siete bits de presencia -63 de 64- y
    //  ocho notas por paso son una novena con tension o dos triadas apiladas,
    //  que es donde el tope deja de estorbar. Un numero elegido sin derivar es
    //  un numero que un dia dice que no por su cuenta: este sale de la celda.
    static constexpr int kExtraNotes = 7;
    void setStepExtra (int patternIdx, int step, int pad, int indice, int semis, bool puesta) noexcept;
    int  getStepExtra (int patternIdx, int step, int pad, int indice) const noexcept;   // -128 = ninguna
    void clearStepExtras (int patternIdx, int step, int pad) noexcept;
    //  Los NUEVE campos de un paso a su defecto, sin tocar si suena o no. Ver
    //  su comentario: habia tres sitios vaciando tres subconjuntos distintos.
    void vaciaPaso (int patternIdx, int step, int pad) noexcept;

    //  UN PASO ENTERO, PARA QUIEN LO COPIA.
    //
    //  `vaciaPaso` puso la lista canonica en un sitio para los tres que la
    //  VACIABAN, y los que la COPIAN se quedaron fuera de aquel repaso: COPIAR
    //  PATRON llevaba TRES de los nueve -el "suena", la nota raiz y el largo
    //  del patron- y DESPLAZAR y DOBLAR, cuatro. La queja llego con las dos
    //  mitades: "la velocidad no se copia" y "de un acorde de tres notas solo
    //  se pega una", que es exactamente lo que pasa cuando viaja `stepNote` -la
    //  raiz- y no `stepChord`, donde viven las otras siete.
    //
    //  Y la mitad que no se ve: quien pegaba escribia ENCIMA sin vaciar lo que
    //  no copiaba, asi que el destino se quedaba con su fuerza, su acorde y sus
    //  bloqueos viejos. No es que no se pegue: es que queda MEZCLADO, la figura
    //  nueva con los parametros de la vieja.
    //
    //  Por eso `escribePaso` escribe los NUEVE, el "suena" incluido: un paso
    //  pegado tiene que ser el paso entero y no una capa encima de lo que
    //  hubiera. Y `Paso` NO vale a ceros -`vel` es 127, `roll` 1, `corte`
    //  kNoLock y `largo` kLenSuelto-, asi que solo se escribe lo que se acaba
    //  de leer.
    struct Paso
    {
        bool          on       = false;
        std::int8_t   nota     = 0;
        std::int8_t   empujon  = 0;
        std::int8_t   corte    = (std::int8_t) kNoLock;
        std::uint8_t  vel      = 127;
        std::uint8_t  roll     = 1;
        std::uint16_t largo    = (std::uint16_t) kLenSuelto;
        std::uint64_t acorde   = 0;
        std::uint32_t bloqueos = 0;
        std::uint8_t  marcas   = 0;   // LS3
    };

    Paso leePaso      (int patternIdx, int step, int pad) const noexcept;
    void escribePaso  (int patternIdx, int step, int pad, const Paso& s) noexcept;
    std::uint64_t getStepChordRaw (int patternIdx, int step, int pad) const noexcept
    {
        if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
            || pad < 0 || pad >= kNumPads) return 0;
        return stepChord[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
    }
    //  LA CELDA DE UN PROYECTO ESCRITO CON EL TOPE DE CUATRO.
    //
    //  Subir el acorde de cuatro notas a ocho movio los BITS DE PRESENCIA -los
    //  que dicen "esta nota existe", que hacen falta porque 0 es un semitono
    //  valido- del 24..26 al 56..62. El numero vuelve identico del fichero;
    //  lo que cambio es lo que SIGNIFICA. El lector nuevo miraba 56..62, en un
    //  numero viejo esos bits estan a cero, y las notas de mas se descartaban
    //  EN SILENCIO: del acorde guardado ayer cargaba solo la tonica -que vive
    //  en `stepNote` y por eso sobrevivia-. La queja llego asi: "tenia
    //  guardados unos acordes y se han cargado solo la nota tonica".
    //
    //  SE RECONOCE POR EL CONTENIDO Y NO POR UN NUMERO DE VERSION, que es la
    //  decision que hay que justificar porque la otra parece la obvia. La
    //  propiedad `version` del arbol esta clavada en 1, y la app con el fallo
    //  YA HA REESCRITO ficheros -la sesion automatica se guarda cada veinte
    //  segundos- con el formato nuevo y ese mismo 1. Un discriminador que dice
    //  1 sobre datos de los dos formatos no discrimina nada. Aqui no hay
    //  ambiguedad posible: un numero viejo NUNCA tiene un bit por encima del
    //  26, y un numero nuevo con alguna nota de mas SIEMPRE tiene uno en
    //  56..62.
    static constexpr std::uint64_t migraAcordeDeCuatro (std::uint64_t v) noexcept
    {
        constexpr std::uint64_t presenciaNueva = 0x7FULL << 56;   // bits 56..62
        constexpr std::uint64_t presenciaVieja = 0x07ULL << 24;   // bits 24..26

        if ((v & presenciaNueva) != 0) return v;                  // ya es de ocho
        if ((v & presenciaVieja) == 0) return v;                  // sin notas de mas

        std::uint64_t n = 0;
        for (unsigned e = 0; e < 3u; ++e)
            if ((v & (1ULL << (24u + e))) != 0)
            {
                n |= ((v >> (e * 8u)) & 0xFFULL) << (e * 8u);
                n |= 1ULL << (56u + e);
            }
        return n;
    }

    void setStepChordRaw (int patternIdx, int step, int pad, std::uint64_t v) noexcept
    {
        if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
            || pad < 0 || pad >= kNumPads) return;
        stepChord[(size_t) patternIdx][(size_t) step][(size_t) pad].store (v, std::memory_order_relaxed);
    }
    void setStepVel   (int patternIdx, int step, int pad, int vel)  noexcept;
    void setStepRoll  (int patternIdx, int step, int pad, int hits) noexcept;
    //  EL EMPUJON DE CADA PASO, en centesimas de paso y con signo.
    //
    //  El swing retrasa la segunda semicorchea de cada corchea y nada mas: es una regla, y una regla
    //  aplicada a los dieciseis pasos suena a maquina por definicion. Un
    //  humano no llega tarde SIEMPRE lo mismo. Esto guarda cuanto se aparta
    //  CADA paso de su sitio, que es lo que HUMANIZAR escribe y lo que se
    //  puede deshacer, guardar y volver a oir igual - un temblor sorteado en
    //  el hilo de audio suena distinto cada vuelta y no es un groove, es ruido.
    void setStepNudge (int patternIdx, int step, int pad, int centesimas) noexcept;
    int  getStepNudge (int patternIdx, int step, int pad) const noexcept;

    //  LS3 banderas por paso: flam (golpe de gracia en la rejilla, el bueno kFlamMs despues).
    static constexpr int kMarcaFlam = 1, kMarcaGlide = 2;
    static constexpr double kFlamMs = 22.0;
    static constexpr double kGlideMs = 70.0;   // LS6 lo que tarda en llegar, o el largo de la nota si es menos
    void setStepMarca (int patternIdx, int step, int pad, int marca, bool on) noexcept;
    bool getStepMarca (int patternIdx, int step, int pad, int marca) const noexcept;
    int  getStepMarcas (int patternIdx, int step, int pad) const noexcept;
    void setStepMarcas (int patternIdx, int step, int pad, int v) noexcept;

    //  LS5 arpegiador por pad: reparte las notas del paso (raiz y acorde, por octavas) a `div` por paso
    //  durante todo el largo de la nota. Un byte: modo 0..2, div-1 3..4, octavas-1 5..6.
    enum ModoArp { kArpNo = 0, kArpSube, kArpBaja, kArpVaiven, kArpAzar, kModosArp };
    static constexpr int kArpDivMax = 4, kArpOctMax = 3;
    void setPadArp (int pad, int modo, int div, int octavas) noexcept;
    int  getPadArpModo (int pad) const noexcept;
    int  getPadArpDiv  (int pad) const noexcept;
    int  getPadArpOct  (int pad) const noexcept;

    //  EL LARGO DE LA NOTA, EN CUARTOS DE PASO.
    //
    //  Un paso era un disparo y la nota duraba lo que durase la muestra: un
    //  cuadrado, siempre del mismo tamano. Eso vale para percusion y no vale
    //  para nada mas - un bajo, una cuerda, una voz - donde el largo es la
    //  mitad de lo que se escribe, y por eso un piano roll dibuja BARRAS y no
    //  casillas.
    //
    //  En CUARTOS de paso y no en pasos, que es la otra mitad del problema:
    //  medido en pasos, lo mas corto que se puede escribir es la rejilla, asi
    //  que para una nota mas corta habria que cambiar la rejilla del patron
    //  ENTERO - y entonces el sitio donde va la nota deja de estar donde
    //  estaba. Con cuartos, una nota puede durar un cuarto de casilla sin que
    //  el resto del patron se entere.
    //
    //  Cero es SUELTA: la nota dura lo que dure la muestra, que es como nace un
    //  pad y como sonaba todo hasta ahora. Un patron viejo vale cero en todas
    //  sus casillas y suena exactamente igual.
    static constexpr int kLenSuelto = 0;
    //  UN PATRON ENTERO Y NO 63 CUARTOS. El techo era 63 -«15.75 pasos, casi
    //  un compas»- y solo era casi un compas a 1/16: al afinar la rejilla
    //  `remapeaPaso` escala el largo (bien) y luego lo recortaba aqui (mal).
    //  Medido: una redonda escrita a 1/8 son 32 cuartos; a 1/16 pide 64 y se
    //  quedaba en 63; a 1/32 pide 128 y se quedaba en 63, o sea la nota
    //  duraba la MITAD y el renglon decia «1 nota se acorta». El techo es el
    //  fallo y no el remapeo: ahora cabe un patron entero de 192 pasos en
    //  cuartos, y la celda es un uint16 en vez de un uint8 (+0.1 MB).
    static constexpr int kLenMax    = 4 * kNumSteps;
    void setStepLen (int patternIdx, int step, int pad, int cuartos) noexcept;
    int  getStepLen (int patternIdx, int step, int pad) const noexcept;

    //  EL BLOQUEO DE PARAMETRO: el corte del filtro, guardado PASO A PASO.
    //
    //  Un filtro por pad es un ajuste; un filtro que cambia en cada paso es
    //  una linea de bajo que se abre y se cierra sola, y esa es la diferencia
    //  entre una caja de ritmos y un secuenciador. El paso que lleva bloqueo
    //  escribe el corte del pad al dispararse, asi que se queda puesto hasta
    //  que otro paso diga otra cosa - que es exactamente como suena en la
    //  maquina donde esto se inventó.
    //
    //  Se guarda en HERCIOS/100 y no en un indice de una tabla: una tabla es
    //  una segunda fuente de verdad que hay que mantener a los dos lados, y el
    //  numero cabe igual - 20 Hz a 20 kHz son 0 a 200 en un byte con signo si
    //  se guarda el porcentaje del recorrido, que es lo que hace el mando.
    //  -1 = este paso no toca el filtro.
    static constexpr int kNoLock = -1;
    void setStepLock (int patternIdx, int step, int pad, int porCiento) noexcept;
    int  getStepLock (int patternIdx, int step, int pad) const noexcept;

    //  Y LOS OTROS CUATRO BLOQUEOS: ataque, caida, punto de inicio y pan.
    //
    //  El bloqueo del corte se aplica escribiendo el parametro DEL PAD, y no
    //  habia otro sitio: el filtro se calcula una vez por bloque, fuera de la
    //  voz. Estos cuatro los consume `Voice::start`, asi que viajan CON el
    //  disparo y no tocan el pad. La diferencia no es de estilo - escribir el
    //  pad mueve su mando solo, que es exactamente el fallo que ya costo una
    //  medida en la audicion del piano ("oir una tecla no puede afinar el
    //  pad") - y ademas un paso sin bloqueo suena como el pad y no como el
    //  ultimo paso que lo movio.
    //
    //  Los cuatro van EMPAQUETADOS en un uint32, un byte cada uno, por lo
    //  mismo que el acorde: cuatro tablas de 16 KB son cuatro sitios que
    //  vaciar, cuatro que copiar y cuatro listas dispersas en el fichero de
    //  proyecto. Cada byte vale 0 = este paso no toca eso, 1..101 = 0..100 %
    //  del recorrido del mando, con el desplazamiento de uno por la misma
    //  razon que setStepLock: cero es lo que vale un patron viejo.
    enum PLock { plockAtaque = 0, plockCaida, plockInicio, plockPan, kNumPLocks };
    static constexpr int kNoPLock = -1;
    void setStepPLock (int patternIdx, int step, int pad, int cual, int porCiento) noexcept;
    int  getStepPLock (int patternIdx, int step, int pad, int cual) const noexcept;
    //  El paquete entero, para el fichero de proyecto y para copiar filas: sin
    //  esto habria que preguntar cuatro veces por casilla y volver a empaquetar
    //  fuera, que es la segunda fuente de verdad de siempre.
    std::uint32_t getStepPLockRaw (int patternIdx, int step, int pad) const noexcept;
    void setStepPLockRaw (int patternIdx, int step, int pad, std::uint32_t v) noexcept;

    //  De porcentaje del recorrido al valor que espera la voz. Los recorridos
    //  son los MISMOS que los mandos del pad (ATAQUE 0..200 ms, CAIDA 1..800,
    //  PAN -1..1), escritos aqui porque los usan el motor y la interfaz y dos
    //  copias se separan.
    static float plockAtaqueMs (int pct) noexcept { return (float) (juce::jlimit (0, 100, pct) * 2.0); }
    static float plockCaidaMs  (int pct) noexcept { return (float) (1.0 + juce::jlimit (0, 100, pct) * 7.99); }
    static float plockPanPos   (int pct) noexcept { return (float) (juce::jlimit (0, 100, pct) / 50.0 - 1.0); }

    //  De porcentaje del recorrido a hercios, con la MISMA curva por octavas
    //  que usa el mando: 20 Hz a kFiltOpenHz con el punto medio en 1000, que
    //  es donde el oido pone la mitad. Escrita aqui y no en la interfaz porque
    //  la usan los dos y dos copias se separan.
    static float lockToHz (int porCiento) noexcept
    {
        const double t = juce::jlimit (0.0, 1.0, (double) porCiento / 100.0);
        //  20 * (kFiltOpenHz/20)^t da las octavas repartidas por igual.
        return (float) (20.0 * std::pow ((double) kFiltOpenHz / 20.0, t));
    }
    static int hzToLock (float hz) noexcept
    {
        const double r = juce::jlimit (20.0, (double) kFiltOpenHz, (double) hz);
        return (int) std::lround (100.0 * std::log (r / 20.0) / std::log ((double) kFiltOpenHz / 20.0));
    }
    int  getStepVel   (int patternIdx, int step, int pad) const noexcept;
    int  getStepRoll  (int patternIdx, int step, int pad) const noexcept;

    //  0.5 straight .. 0.75 hard shuffle.
    //  LOS DOS EXTREMOS DEL SWING, ESCRITOS UNA VEZ. Eran el 0.5 y el 0.75 de
    //  esta linea y el 50 y el 75 del fader de la cara: cuatro numeros para dos
    //  hechos, y el dia que el maximo cambie hay que acordarse de los otros
    //  tres. Desde que el fader va de 0 a 100 la conversion los necesita, asi
    //  que se declaran donde vive la regla y la cara los lee.
    static constexpr float kSwingRecto = 0.50f;   // recto
    static constexpr float kSwingRango = 0.25f;   // lo que hay hasta el maximo

    void  setSwing (float s) noexcept
    { swing.store (juce::jlimit (kSwingRecto, kSwingRecto + kSwingRango, s),
                   std::memory_order_relaxed); }
    float getSwing() const noexcept   { return swing.load (std::memory_order_relaxed); }
    int  getStepNote  (int patternIdx, int step, int pad) const noexcept;

    // UI feedback: bitmask of pads triggered since the last call (taps + sequencer).
    //  One bit per pad, and there are sixty-four of them: a uint32 silently
    //  dropped every pad in banks C and D, and `1u << 40` is undefined
    //  behaviour rather than a lost flash.
    std::uint64_t fetchTriggered() noexcept { return triggeredMask.exchange (0, std::memory_order_relaxed); }

    // --- Master FX: filter + drive (message thread setters) ---
    //  LOS ATAJOS DEL BANCO, Y DEL CANAL CERO. Escribian la fila de la mesa,
    //  que era una para las treinta y dos tiras; desde que el delay es de cada
    //  canal escriben la del cero, que es donde `enCanalCero` pone los pads y
    //  por tanto lo mismo que hacian. Otro canal va por `setFxParam`.
    void setDlyTime  (float ms)  noexcept { fxP[0][kFxDly][0].store (ms, std::memory_order_relaxed); tocaCanal (0); }
    void setDlyFb    (float f)    noexcept { fxP[0][kFxDly][1].store (f,  std::memory_order_relaxed); tocaCanal (0); }
    void setDlyMix   (float m)    noexcept { fxP[0][kFxDly][2].store (m,  std::memory_order_relaxed); tocaCanal (0); }
    //  Para el banco: lo que la automatizacion acaba de escribir. Sin un
    //  getter, «el evento llego» solo se puede mirar por el sonido, y ahi un
    //  cambio de mezcla del delay tarda su cola en notarse.
    float getDlyMix() const noexcept { return fxP[0][kFxDly][2].load (std::memory_order_relaxed); }

    // --- The six effects -------------------------------------------------
    //  FLT, HPF, DRIVE, DELAY, CRUSH, REVERB. Six independent stages in that
    //  order, three parameters each, and the third is always MIX. MIX is the
    //  switch as well as the amount: at zero the stage is skipped outright,
    //  so an effect you are not using costs nothing and cannot colour the
    //  sound. Nothing is shared between stages, which is what lets FLT and
    //  HPF run at once as a band-pass instead of fighting over one filter.

    //  UN FILTRO SE BARRE EN LAS DOS DIRECCIONES, O NO ES UN FILTRO DE TOCAR.
    //
    //  Esto era ISO: un paso bajo con la frecuencia de corte de 20 a 20000 Hz.
    //  Un solo sentido. Puesto en el eje de un panel XY no dice nada - todo el
    //  recorrido hacia un lado abre y no pasa nada, y hacia el otro cierra
    //  hasta el silencio - cuando lo que hace cualquiera con un filtro en
    //  directo es salir del centro hacia arriba O hacia abajo y volver.
    //
    //  Asi que el parametro es un BARRIDO de -1 a +1 con el centro NEUTRO:
    //  negativo cierra por arriba (paso bajo bajando desde 20 kHz), positivo
    //  abre por abajo (paso alto subiendo desde 20 Hz), y en el centro la
    //  etapa no procesa nada. Es el filtro de una mesa de DJ, que es el gesto
    //  que esto imita, y en un eje X cada mitad significa algo.
    //
    //  La zona muerta central no es adorno: sin ella, "centro" es un valor
    //  exacto que un dedo no acierta, y el filtro nunca queda del todo fuera.
    //  CUANTIZAR EL DISPARO EN DIRECTO.
    //
    //  Un pad tocado con el transporte rodando sonaba en el instante exacto en
    //  que el dedo tocaba el cristal. La grabacion SI se cuantizaba - ver
    //  padClicked - asi que lo que oias y lo que quedaba escrito eran dos
    //  cosas distintas: tocabas fuera y al reproducir estaba dentro.
    //
    //  Con esto puesto, el disparo espera al 1/16 mas cercano, igual que hace
    //  la grabacion, y lo que suena es lo que se graba. Se cuenta en la misma
    //  cola de golpes pendientes que ya usan los redobles: nada nuevo en el
    //  hilo de audio.
    //  BOMBEO. Un pad hace agacharse a todo lo demas cada vez que suena, y se
    //  recupera solo. Es el sidechain de manual: el bombo abre hueco y el resto
    //  respira a su ritmo, que en el genero al que apunta esta caja no es un
    //  efecto sino la textura.
    //
    //  Se aplica al master ENTERO, incluido el pad que lo dispara. Excluirlo
    //  exigiria un bus aparte para el, y en la practica un bombo agachandose a
    //  si mismo un instante suena como un bombo comprimido - que es lo que
    //  todo el mundo pone despues de todas formas.
    void setDuckPad    (int pad)   noexcept { duckPad.store (pad, std::memory_order_relaxed); }
    int  getDuckPad()        const noexcept { return duckPad.load (std::memory_order_relaxed); }
    void setDuckAmount (float a)   noexcept { duckAmt.store (a, std::memory_order_relaxed); }
    float getDuckAmount()    const noexcept { return duckAmt.load (std::memory_order_relaxed); }
    void setDuckRelease (float ms) noexcept { duckRel.store (ms, std::memory_order_relaxed); }
    float getDuckRelease()   const noexcept { return duckRel.load (std::memory_order_relaxed); }

    //  LA REJILLA: cuanto dura un paso, medido en negras. 0.25 son
    //  semicorcheas, que es lo que habia y sigue siendo lo normal; 1/6 y 1/12
    //  son los tresillos, que antes no se podian escribir de ninguna manera.
    //  Es del transporte entero y no de cada patron, igual que el tempo: dos
    //  patrones encadenados con rejillas distintas no son un groove, son un
    //  fallo de sincronia esperando a que alguien encadene.
    void  setStepBeats (float b) noexcept { stepBeats.store (juce::jlimit (0.02f, 4.0f, b), std::memory_order_relaxed); }
    float getStepBeats() const noexcept   { return stepBeats.load (std::memory_order_relaxed); }

    //  CUANTOS PASOS SON UN COMPAS CON LA REJILLA DE AHORA. Un compas son
    //  cuatro pulsos SIEMPRE -eso es lo que un compas es-, y lo que cambia con
    //  la rejilla es en cuantas casillas se parten: dieciseis a 1/16, ocho a
    //  1/8, veinticuatro a 1/16T. El 16 escrito a mano decia las dos cosas a
    //  la vez y solo acertaba en una rejilla.
    //  nivel#mod: seco mas copia sube el nivel; CHO, FLA y PHA lo devuelven segun su mezcla, para
    //  que encenderlos cambie el caracter y no el volumen. El ultimo termino es lo que la copia
    //  tiene en comun con el seco, medido con ruido rosa.
    static float nivelSuma (int f, float g) noexcept
    {
        const float comun = f == kFxCho ? -0.2f : f == kFxFla ? -0.1f : f == kFxPha ? 0.1f : -1.0f;
        return comun < -0.5f ? 1.0f : 1.0f / std::sqrt (1.0f + g * g + comun * g);
    }

    //  EL COMPAS, en negras: cuatro o tres (compas#34). Es del proyecto y lo llevan el
    //  metronomo, la cuenta atras, la rejilla y la cancion, que preguntan todos aqui abajo.
    void setPulsosCompas (int n) noexcept { pulsosCompas.store (juce::jlimit (3, 4, n), std::memory_order_relaxed); }
    int  getPulsosCompas() const noexcept { return pulsosCompas.load (std::memory_order_relaxed); }
    int pasosPorCompas() const noexcept
    {
        const double b = (double) getStepBeats();
        return (b > 0.0) ? juce::jmax (1, (int) std::lround ((double) getPulsosCompas() / b)) : kLargoPorDefecto;
    }

    //  LA REJILLA QUE SE MIRA Y EL PASO QUE SE GUARDA SON DOS COSAS.
    //
    //  Eran una sola: `stepBeats` valia a la vez «lo que dura una casilla en
    //  pantalla» y «lo que dura una casilla en la tabla», asi que elegir una
    //  rejilla mas GORDA obligaba a reescribir el patron con menos casillas y
    //  lo que no cabia se perdia. Medido con las siete rejillas contra las
    //  siete: 41 de 42 idas y vueltas no devolvian el patron, y con el suelo
    //  del largo arreglado seguian fallando 21 - todas por lo mismo, todas al
    //  ENGORDAR. La queja fue «se deforman los patrones», y antes «eso que
    //  cambias es la medida del cuadradito, con lo cual no deberia cambiarse
    //  ni el tiempo, ni los BPM, ni nada del proyecto, solo lo visual».
    //
    //  Asi que `stepBeats` se queda siendo UNA sola cosa -el PASO GUARDADO, el
    //  grano de la tabla- y la rejilla que se mira vive en la cara
    //  (`MainComponent::vistaRejilla`). Una casilla de la vista son N pasos
    //  guardados, N entero, y mirar mas gordo no toca la tabla: cero golpes
    //  movidos, cero perdidos, la vuelta exacta siempre.
    //
    //  EL PASO GUARDADO SOLO SE MUEVE PARA PODER DECIR MAS, NUNCA MENOS, y es
    //  `remapeaPaso` quien lo mueve con un factor ENTERO en las dos
    //  direcciones. Afinar (1/16 -> 1/48 de pulso) multiplica los indices;
    //  engordar solo se hace cuando TODO lo escrito es multiplo del paso
    //  nuevo, o sea cuando no se pierde nada. Las dos son exactas por
    //  construccion y la funcion se niega -sin tocar nada- si alguna cuenta no
    //  saliera redonda.
    //
    //  LA MONEDA ES 1/48 DE PULSO porque es la unica en la que las siete
    //  rejillas son numeros enteros: 1/8 son 24, 1/8T son 16, 1/16 son 12,
    //  1/16T son 8, 1/32 son 6, 1/32T son 4 y 1/64 son 3. Con negras en coma
    //  flotante, «1/3 de pulso» no es divisible por nada sin un epsilon, y un
    //  epsilon en la posicion de un golpe es un golpe que se mueve solo.
    static constexpr int kUnidadesPorPulso = 48;

    int  pasoUnidades() const noexcept
    {
        return juce::jmax (1, (int) std::lround ((double) getStepBeats() * kUnidadesPorPulso));
    }
    void setPasoUnidades (int u) noexcept
    {
        setStepBeats ((float) ((double) juce::jmax (1, u) / (double) kUnidadesPorPulso));
    }

    //  EL MAXIMO COMUN DIVISOR DE TODO LO ESCRITO, en indices de paso: el mcd
    //  de los indices ocupados de los ocho patrones y de sus ocho largos. Es
    //  lo que dice hasta donde se puede ENGORDAR el paso guardado sin perder
    //  nada - si todo cae en indices pares, el paso puede valer el doble.
    int mcdOcupacion() const noexcept;

    //  EL REMAPEO, Y LO PRIMERO QUE HACE ES NO HACERLO.
    //
    //  `cabe` en falso significa que NO SE HA TOCADO NADA: o alguna cuenta no
    //  salia entera, o el patron necesitaria mas de `kNumSteps` pasos. Antes
    //  esto no existia y el caso «no cabe» se resolvia tirando los golpes que
    //  sobraban, en silencio, que es el mismo fallo que el acorde que cargaba
    //  solo la tonica. `pasosPedidos` dice cuantos harian falta, para que el
    //  renglon de estado pueda decir el numero en vez de «no se puede».
    //  `recortados` son los pasos cuyo empujon no cabia en el techo al afinar
    //  (media casilla). El largo ya no se recorta: su techo de 63 cuartos era
    //  el fallo que partia una redonda por la mitad al afinar. Se recortan y se
    //  cuentan; el golpe NO se mueve de sitio.
    struct RemapeoPaso { bool cabe = false; int pasosPedidos = 0; int recortados = 0; };

    //  Lo llama el hilo de mensajes -el mando de REJILLA- y nunca el de audio:
    //  recorre los ocho patrones enteros por los 64 pads. Sin reservas de
    //  memoria aun asi, que la columna de un pad cabe en la pila.
    RemapeoPaso remapeaPaso (int unidadesViejas, int unidadesNuevas) noexcept;

    //  LA MITAD QUE SOLO MIDE, y existe porque quien pregunta tiene que poder
    //  decidir ANTES de tocar nada: la cara apila una foto de deshacer para el
    //  cambio de rejilla, y apilarla para un cambio que luego no cabe deja la
    //  pila diciendo que paso algo que no paso.
    RemapeoPaso midePaso (int unidadesViejas, int unidadesNuevas) const noexcept;

    //  El maximo comun divisor, publico porque la cara lo necesita para elegir
    //  el paso nuevo y no hay dos maneras de calcularlo.
    static int mcd (int a, int b) noexcept
    {
        a = a < 0 ? -a : a;  b = b < 0 ? -b : b;
        while (b != 0) { const int t = a % b; a = b; b = t; }
        return a;
    }

    void setLiveQuantise (bool on) noexcept { liveQuant.store (on, std::memory_order_relaxed); }
    bool getLiveQuantise() const noexcept { return liveQuant.load (std::memory_order_relaxed); }

    void setFltSweep (int canal, float s) noexcept
    { fxParamDe (canal, kFxFlt, 0).store (s, std::memory_order_relaxed); tocaCanal (canal); }

    //  DONDE CAE EL BARRIDO, escrito UNA vez.
    //
    //  El reparto es exponencial y con zona muerta -el oido oye octavas, y el
    //  centro no procesa- y esos tres numeros vivian sueltos dentro de la etapa
    //  del hilo de audio. Desde que la fila del rack DIBUJA lo que el efecto
    //  hace, hay un segundo cliente, y una regla escrita dos veces son dos
    //  reglas: el dia que se moviera el recorrido, el dibujo seguiria contando
    //  el de ayer sin que nada fallara.
    struct Barrido { bool activo; bool alto; float hz; };
    static Barrido barridoDe (float sweep) noexcept
    {
        constexpr float kDead = 0.03f;
        const float s   = juce::jlimit (-1.0f, 1.0f, sweep);
        const float mag = std::abs (s);
        if (mag <= kDead) return { false, false, 0.0f };

        const float t = (mag - kDead) / (1.0f - kDead);            // 0..1
        return s < 0.0f
             //  Cerrando por arriba: de 20 kHz a 90 Hz.
             ? Barrido { true, false, 20000.0f * std::pow (90.0f / 20000.0f, t) }
             //  Abriendo por abajo: de 20 Hz a 6 kHz.
             : Barrido { true, true,     20.0f * std::pow (6000.0f /  20.0f, t) };
    }
    //  ------------------------------------------------------------------
    //  LO QUE EL VISOR DEL PLATO TIENE QUE PODER PREGUNTAR.
    //
    //  `barridoDe` salio de la etapa el dia que la fila del rack dibujo lo que
    //  el efecto hace, con este argumento: «una regla escrita dos veces son dos
    //  reglas». Lo que no se hizo entonces fue mirar las otras diez, y medidas
    //  salio esto: FLT y HPF se DIBUJABAN con un polo de 6 dB/oct mientras el
    //  motor es un SVF de 12 con resonancia -mas un pico gaussiano inventado en
    //  el visor-, y DRV y BIT llevaban la formula del motor COPIADA caracter
    //  por caracter, o sea funcionando hoy y dibujando la de ayer el dia que
    //  alguien moviera el 24.0f o el *0.5f. Las cuatro pasan a salir de aqui.
    //  ------------------------------------------------------------------

    //  EL tanh DE LA CASA, que vivia en un namespace anonimo del .cpp y por
    //  tanto no se podia dibujar. Importa que sea EL MISMO y no `std::tanh`:
    //  es un Pade acotado en +-5, y esa cota es la barrera que impide que una
    //  muestra de 1e30 apague la maquina entera. Un visor con `std::tanh`
    //  dibujaria una curva que el motor no hace.
    static float fastTanh (float x) noexcept
    {
        //  FUERA DE RANGO, ANTES DE ELEVAR AL CUADRADO: el cuadrado de 1e30 no
        //  cabe en un float, e inf/inf es NaN — y `jlimit` no lo tapa, porque
        //  comparar con NaN siempre es falso.
        if (! std::isfinite (x)) return 0.0f;
        if (x >  5.0f) return  1.0f;
        if (x < -5.0f) return -1.0f;

        const float x2 = x * x;
        const float a  = x  * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
        const float b  = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
        return juce::jlimit (-1.0f, 1.0f, a / b);
    }

    //  LA SATURACION DE DRV, con sus dos numeros. `mk` compensa por la
    //  ganancia que ENTRA y no por el techo del tanh: `tanh(k)` vale ~1 para
    //  cualquier k util, asi que aquel «makeup» no hacia nada y DRIVE al 70 %
    //  salia tres veces mas alto que el seco.
    struct Drive { float k, mk; int tipo; };
    static constexpr float kDrvRef = 0.1f;
    //  efectos#tipos: los cuatro tipos de DRV (p4): SUAVE tanh, VALVULA asimetrica, FUZZ de rodilla dura, ROTO rectificado (octava arriba).
    enum { kDrvSuave, kDrvValvula, kDrvFuzz, kDrvRoto, kDrvTipos };
    enum { kDlyDigital, kDlyCinta, kDlyAnalogico, kDlyTipos };   // efectos#tipos: los tres de DLY (p5)
    //  modulacion#: los dos de CHO, FLA y PHA (p8). Mismo vocabulario que DLY
    //  -DIGITAL es la cuenta limpia y ANALOGICO el aparato- para no inventar
    //  una segunda palabra para la misma idea.
    enum { kModDigital, kModAnalogico, kModTipos };
    static int drvTipoDe (float v) noexcept { return std::isfinite (v) ? juce::jlimit (0, kDrvTipos - 1, (int) std::lround (v)) : 0; }
    static float curvaDrv (float v, int tipo) noexcept
    {
        switch (tipo)
        {
            case kDrvValvula: return fastTanh (v + 1.5f) - 0.90514825f;                                  // tanh(1.5): cero en cero
            case kDrvFuzz:    { const float u = juce::jlimit (-1.0f, 1.0f, 5.0f * v); return u * (1.5f - 0.5f * u * u); }
            case kDrvRoto:    { const float t = fastTanh (v); return 0.45f * t + 0.9f * std::abs (t); }
            default:          return fastTanh (v);
        }
    }
    //  efectos#tipos: el valor eficaz sin la continua de un seno de -20 dBFS por la curva; cada tipo sale al nivel de SUAVE.
    static float rmsDrv (float k, int tipo) noexcept
    {
        constexpr int n = 32;
        float s = 0.0f, s2 = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float y = curvaDrv (k * kDrvRef * 1.41421356f * std::sin (juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / (float) n), tipo);
            s += y; s2 += y * y;
        }
        return std::sqrt (juce::jmax (1.0e-12f, s2 / n - (s / n) * (s / n)));
    }
    static Drive driveDe (float drive, int tipo = kDrvSuave) noexcept
    {
        const float d = juce::jlimit (0.0f, 1.0f, drive);
        //  efectos#nivel: `mk` deja a nivel una señal de -20 dBFS RMS (kDrvRef); compensando solo la entrada salia +13 dB.
        const float k = 1.0f + d * 24.0f;
        const float mk = std::sqrt (1.0f + k * k * kDrvRef * kDrvRef) / k;
        return { k, tipo == kDrvSuave ? mk : mk * rmsDrv (k, kDrvSuave) / rmsDrv (k, tipo), tipo };
    }
    static float saturaDe (float x, Drive dr) noexcept { return curvaDrv (dr.k * x, dr.tipo) * dr.mk; }

    //  EL PLIEGUE DE FLD, compartido con el VISOR y por la misma razon que
    //  `saturaDe`: el dibujo de una transferencia tiene que ser LA MISMA
    //  funcion que suena, o el dia que alguien la retoque el visor dibuja la de
    //  ayer y nadie lo ve.
    //
    //  Es un triangulo exacto -`x` reflejado en +-1- hecho con un `floor` y un
    //  `abs`, sin una transcendental por muestra. Con `g` a uno es la
    //  identidad dentro de +-1, que es lo que hace que el mando a cero deje la
    //  señal como estaba. Y se compensa por la raiz de `g`: a ocho pliegues la
    //  señal pasa mas tiempo cerca de cero y sin esto el efecto sonaria mas
    //  bajo que el original, o sea un mando que hay que corregir a mano.
    static float pliega (float x, float g) noexcept
    {
        const float f = x * g;
        const float u = f * 0.25f + 0.25f;
        const float y = 4.0f * (std::abs (u - std::floor (u + 0.5f)) - 0.25f);
        return y / std::sqrt (juce::jmax (1.0f, g));
    }
    //  De cero a uno del mando, de uno a ocho pliegues.
    static float fldGanancia (float pliegue) noexcept
    { return 1.0f + 7.0f * juce::jlimit (0.0f, 1.0f, pliegue); }

    //  BIT: cuantos escalones de amplitud, y el retenedor.
    static float nivelesDe (float bits) noexcept
    {
        return juce::jmax (1.0f, std::pow (2.0f, juce::jlimit (1.0f, 16.0f, bits)) * 0.5f);
    }
    //  Y EL RETENEDOR ENTERO, no solo el cuantizador. Las dos mitades de un
    //  crusher son la amplitud y el TIEMPO, y el visor dibujaba solo la
    //  primera: RATE se movia y el dibujo no decia nada. La fase es del EFECTO
    //  y no del canal -por eso viaja por referencia y el motor la guarda
    //  despues del primer canal-, que es lo que mantiene los dos canales
    //  retenidos a la vez y lo que hace que suene un crusher y no dos.
    static void crush (float* w, int n, float levels, float step,
                       float& fase, float& hold) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            fase += 1.0f;
            if (fase >= step) { fase -= step; hold = std::round (w[i] * levels) / levels; }
            w[i] = hold;
        }
    }

    //  EL MODULO DE UN SVF DE SEGUNDO ORDEN, que es lo que FLT y HPF SON.
    //
    //  `juce::dsp::StateVariableTPTFilter` con `setResonance(q)` deja
    //  `R2 = 1/q` y `g = tan(pi fc/fs)`, y su respuesta es exactamente la del
    //  prototipo analogico con la frecuencia PREDISTORSIONADA: con
    //  `x = tan(pi f/fs) / tan(pi fc/fs)`, el paso bajo es
    //  `1 / |1 - x^2 + j x/q|` y el alto ese mismo modulo por `x^2`. Doce
    //  decibelios por octava y el pico de resonancia SALE DE LA FORMULA, que
    //  es lo que el visor dibujaba con una gaussiana inventada.
    //
    //  `fs` por parametro y con defecto de 48 kHz: el visor no tiene motor al
    //  que preguntarle la ruta, y a 44.1 kHz la diferencia solo se ve pegada a
    //  Nyquist. El banco mide a 48 k, que es donde las dos cuentas coinciden.
    //  Y LOS TRES MODULOS DE UNA VEZ, que es lo que un filtro de variable de
    //  estado ES: un solo denominador y tres numeradores. Se parte asi el dia
    //  que WAH necesito la BANDA y no el bajo ni el alto — escribir el
    //  denominador otra vez al lado seria la misma regla dos veces, que es el
    //  fallo que este fichero lleva contado nueve veces con los visores.
    static void svfMods (float hz, float corte, float q, float fs,
                         float& bajo, float& alto, float& banda) noexcept
    {
        const float nyq = fs * 0.5f;
        const float f   = juce::jlimit (1.0f, nyq * 0.999f, hz);
        const float fc  = juce::jlimit (1.0f, nyq * 0.999f, corte);
        const float w   = std::tan (juce::MathConstants<float>::pi * f  / fs);
        const float wc  = std::tan (juce::MathConstants<float>::pi * fc / fs);
        const float x   = w / juce::jmax (1.0e-9f, wc);
        const float re  = 1.0f - x * x;
        const float im  = x / juce::jmax (0.05f, q);
        const float den = juce::jmax (1.0e-6f, std::sqrt (re * re + im * im));
        bajo  = 1.0f  / den;
        alto  = x * x / den;
        banda = im    / den;
    }

    static float svfDb (float hz, float corte, float q, bool alto,
                        float fs = 48000.0f) noexcept
    {
        float lo = 0.0f, hi = 0.0f, bp = 0.0f;
        svfMods (hz, corte, q, fs, lo, hi, bp);
        return juce::Decibels::gainToDecibels (juce::jmax (1.0e-5f, alto ? hi : lo));
    }

    //  LA BANDA, que es la forma de un wah: por eso su dibujo no se puede
    //  sacar de `svfDb` con un `alto` u otro.
    static float svfBandaDb (float hz, float corte, float q,
                             float fs = 48000.0f) noexcept
    {
        float lo = 0.0f, hi = 0.0f, bp = 0.0f;
        svfMods (hz, corte, q, fs, lo, hi, bp);
        return juce::Decibels::gainToDecibels (juce::jmax (1.0e-5f, bp));
    }

    //  efectos#nivel: una banda de pico uno deja pasar ~(pi/2)/(Q ln 1000) de un rosa; se devuelve, fija por Q, y el visor la dibuja.
    static constexpr float kRosaBanda = 4.4f;
    static float bandaCompensa (float q, float suma2 = 1.0f) noexcept
    { return juce::jlimit (1.0f, 4.0f, std::sqrt (juce::jmax (0.1f, q) * kRosaBanda / suma2)); }
    static constexpr float kFrmSuma2 = 1.0f + 0.62f * 0.62f;

    //  ==================================================================
    //  EL WAH Y EL OCTAVADOR, escritos UNA vez: los corre el hilo de audio y
    //  los dibuja el visor.
    //  ==================================================================
    //
    //  Es la misma extraccion que `barridoDe`, `bajaDb`, `Fdn::tauSegundos` y
    //  `FxVisor::muestrea`, hecha ANTES de pagarla: nueve de once visores
    //  dibujaban una formula parecida escrita al lado, y REV llevaba tres
    //  constantes que no existen en la reverb.

    //  EL CENTRO DEL WAH: donde cae la banda con la envolvente en `env`.
    //  400 Hz de base y hasta cinco veces arriba es el recorrido de un pedal
    //  de verdad -de unos 400 Hz a algo mas de 2 kHz-, y por eso el tope no es
    //  un numero redondo sino `base * kWahVeces` acotado a 3 kHz: por encima
    //  de ahi una banda resonante deja de sonar a «wah» y suena a silbido.
    static constexpr float kWahVeces = 5.0f;
    static constexpr float kWahQ     = 3.2f;    // la Q de un wah, no la de un filtro
    static float wahCentro (float base, float sens, float env) noexcept
    {
        const float b = juce::jlimit (200.0f, 1200.0f, base);
        const float e = juce::jlimit (0.0f, 1.0f, env);
        return juce::jlimit (200.0f, 3000.0f,
                             b * (1.0f + juce::jlimit (0.0f, 1.0f, sens) * (kWahVeces - 1.0f) * e));
    }

    //  EL OCTAVADOR. Su estado es secuencial -un biestable y dos seguidores-
    //  asi que va en un struct propio y no en tres flotantes sueltos: el visor
    //  lo corre sobre una onda sintetica y necesita el suyo.
    struct OctEstado
    {
        float flip = 1.0f;      // el biestable: cambia en cada cruce por cero
        float prev = 0.0f;      // la muestra anterior YA filtrada, para el cruce
        float lp   = 0.0f;      // el paso bajo del detector
        float env  = 0.0f;      // el seguidor que le da dinamica al cuadrado
        float dc   = 0.0f;      // el bloqueo de continua del rectificador
        //  efectos#oct: potencia lenta que normaliza el cuadrado, y la fase de la octava baja.
        float ms = 0.0f, cMs = -1.0f, msFs = 0.0f, cDc = 0.0008f;
        double n = 0.0, ultimo = -1.0;
        float periodo = 0.0f, fase = 0.0f, meta = 0.0f, paso = 0.0f;
    };

    //  UNA MUESTRA. `x` es la entrada MONO -ver la etapa: un octavador necesita
    //  UNA fundamental que seguir, y dos divisores con cruces por cero
    //  distintos dan una imagen que baila-.
    static float octava (float x, OctEstado& st, float arriba, float abajo,
                         float cLp, float aEnv, float rEnv, float fs = 48000.0f) noexcept
    {
        //  EL DETECTOR VA FILTRADO. Sin paso bajo, cualquier armonico cruza el
        //  cero y el biestable conmuta a la frecuencia del ruido en vez de a la
        //  de la nota: el divisor «octava abajo» pasa a ser un generador de
        //  basura. Es la misma razon por la que un detector de golpes lleva
        //  puerta de nivel ademas de flujo.
        st.lp += cLp * (x - st.lp);

        //  ARRIBA: la octava de encima sale de x*x, que de un seno da el doble
        //  de frecuencia y nada mas.
        //  efectos#oct: x*x sobre la potencia lenta y no |x|; la esquina del valor absoluto plegaba hasta 19.8 kHz.
        if (! juce::exactlyEqual (st.msFs, fs)) { st.msFs = fs; st.cMs = 1.0f - std::exp (-1.0f / (0.020f * fs)); st.cDc = 38.4f / fs; }
        st.ms += st.cMs * (x * x - st.ms);
        const float cuad = x * x / juce::jmax (1.0e-4f, std::sqrt (st.ms));
        st.dc += st.cDc * (cuad - st.dc);   // la esquina en Hz y no por muestra (audio-dsp#28)
        const float up = (cuad - st.dc) * 1.41421356f;

        //  ABAJO: medio ciclo de salida por cada ciclo de entrada, o sea la
        //  mitad de la frecuencia por construccion y no por una cuenta.
        //  efectos#oct: una fase que sigue los cruces y no un cuadrado; el salto del cuadrado plegaba a -21 dB.
        if (st.prev <= 0.0f && st.lp > 0.0f)
        {
            st.flip = -st.flip;
            const double t  = juce::jlimit (0.0, 1.0, (double) -st.prev / juce::jmax (1.0e-12, (double) (st.lp - st.prev)));
            const double tc = st.n - 1.0 + t;
            const float  P  = (float) (tc - st.ultimo);
            st.ultimo = tc;
            if (P > 2.0f && P < fs / 20.0f)
            {
                const float kp = 1.0f - std::exp (-P / (0.020f * fs));
                const float ke = 1.0f - std::exp (-P / (0.040f * fs));
                st.periodo = st.periodo <= 0.0f ? P : st.periodo + kp * (P - st.periodo);
                st.meta += juce::MathConstants<float>::pi;
                float e = st.meta - st.fase;
                e -= juce::MathConstants<float>::twoPi * std::floor ((e + juce::MathConstants<float>::pi) / juce::MathConstants<float>::twoPi);
                st.paso = juce::jlimit (0.0f, juce::MathConstants<float>::pi * 0.25f,
                                        (juce::MathConstants<float>::pi + ke * e) / st.periodo);
            }
        }
        st.prev = st.lp;
        st.n += 1.0;
        st.fase += st.paso;
        if (st.fase > juce::MathConstants<float>::twoPi)
        {
            st.fase -= juce::MathConstants<float>::twoPi;
            st.meta -= juce::MathConstants<float>::twoPi;
        }

        //  Y EL CUADRADO LLEVA LA DINAMICA DE LO QUE ENTRA. Sin el seguidor, un
        //  divisor suena igual de fuerte con un golpe que con la cola, o sea
        //  que deja de ser un instrumento: lo que se oye es un zumbido con la
        //  nota debajo.
        const float pico = std::abs (x);
        st.env = (pico > st.env) ? aEnv * st.env + (1.0f - aEnv) * pico
                                 : rEnv * st.env + (1.0f - rEnv) * pico;
        constexpr float kRedondo = 1.5f;
        const float down = st.env * std::tanh (kRedondo * std::sin (st.fase)) / std::tanh (kRedondo);

        return juce::jlimit (0.0f, 1.0f, arriba) * up
             + juce::jlimit (0.0f, 1.0f, abajo)  * down;
    }

    //  SIN CANAL, que es como empieza un pad y no existia.
    //
    //  Del telefono: «empezaria el proyecto default con los 64 pads sin ningun
    //  link a ningun canal... en vez de canal 1, canal 2, hasta 32, que ponga
    //  SIN CANAL y que se pueda elegir uno de esos 32».
    //
    //  Y la peticion senala un fallo de verdad y no una preferencia. Los 64
    //  pads nacian en el canal 0, o sea que la mesa arrancaba con TODO metido
    //  en una tira: mover ese fader movia los sesenta y cuatro, su mute callaba
    //  la maquina entera y poner una reverb en el canal 1 no la oia nadie.
    //  «Canal 1» decia una agrupacion que nadie habia hecho, y encima era la
    //  peor posible — la que no separa nada.
    //
    //  Un pad SIN canal va derecho al maestro: ni fader, ni mute, ni solo, ni
    //  envios de canal. Es exactamente lo que hacia un proyecto nuevo con los
    //  defectos de fabrica -ganancia 1, sin mute, envios a cero- con la unica
    //  diferencia que importa: ahora nada de la mesa lo toca hasta que alguien
    //  lo mete en una tira.
    //
    //  El centinela es 0xFF y no -1 porque `padCanal` es `uint8` y sigue
    //  siendolo: sesenta y cuatro bytes, uno por pad, leidos una vez por pad y
    //  por bloque. Cualquier valor fuera de rango cuenta como «sin canal», que
    //  es lo que hace que un proyecto viejo con un canal que ya no existe caiga
    //  del lado seguro en vez de indexar fuera.
    static constexpr int kSinCanal = 0xFF;
    static bool tieneCanal (int c) noexcept { return c >= 0 && c < kNumCanales; }

    //  QUE PADS MANDAN A ALGUN BUS, que es lo unico que el hilo de audio mira
    //  antes de repartir. Lo lee el banco: «el pad tiene canal» es el MEDIO y
    //  «el bit esta puesto» es el fin — un canal que no manda a ningun efecto
    //  cumple lo primero y no lo segundo. Ver refrescaSendMask.
    std::uint64_t getPadSendMask() const noexcept
    { return padSendMask.load (std::memory_order_relaxed); }

    //  A QUE CANAL VA ESTE PAD. Es lo unico que el pad decide del reparto: el
    //  cuanto lo dice el canal.
    void setPadCanal (int slot, int canal) noexcept
    {
        if (slot < 0 || slot >= kNumPads) return;
        //  Y NO SE CLAMPA, que es lo que hacia antes: `jlimit (0, 31, canal)`
        //  convertia «sin canal» en el canal 0, o sea justo lo que esta tanda
        //  quita. Lo que no es un canal se guarda como el centinela.
        padCanal[(size_t) slot].store ((juce::uint8) (tieneCanal (canal) ? canal : kSinCanal),
                                       std::memory_order_relaxed);
        refrescaSendMask();
    }
    //  Devuelve `kSinCanal` para un pad que no esta en ninguna tira. Quien lo
    //  llame tiene que preguntar con `tieneCanal` antes de indexar: es la unica
    //  forma de que el compilador no pueda ayudar y por eso se dice aqui.
    int getPadCanal (int slot) const noexcept
    {
        if (slot < 0 || slot >= kNumPads) return kSinCanal;
        return (int) padCanal[(size_t) slot].load (std::memory_order_relaxed);
    }

    //  CUANTO MANDA UN CANAL A UN EFECTO. Es el envio de verdad, y lo que la
    //  fila del RACK mueve.
    void setCanalSend (int canal, int fx, float v) noexcept
    {
        if (canal < 0 || canal >= kNumCanales || fx < 0 || fx >= kNumFx) return;
        //  LA MESA SE RESERVA ANTES DE ABRIR EL ENVIO, y en ese orden: con el
        //  envio abierto primero, el hilo de audio veria el eslabon en la
        //  cadena un bloque antes de que su linea exista. No pasaria nada -la
        //  etapa deja pasar el seco mientras `mesaLista` sea falso- pero ese
        //  bloque seria silencio de efecto sin motivo.
        if (v > 0.0f && fxEsEnvio[fx]) reservaMesa (canal);
        canalSend[(size_t) canal][(size_t) fx].store (juce::jlimit (0.0f, 1.0f, v),
                                                      std::memory_order_relaxed);
        cadenaTocada.store (true, std::memory_order_release);
        tocaCanal (canal);
        refrescaSendMask();
    }

    //  LA MESA DE UN CANAL: la linea del delay, la del ping-pong, la del
    //  ambiente y la sala. Ver `Inserto::mesaLista`. La llama `setCanalSend`
    //  y NUNCA el hilo de audio -reserva memoria y coge un cerrojo-. Sin
    //  dispositivo preparado solo la apunta, y `prepareToPlay` la cumple. Una
    //  vez reservada no se suelta: soltarla con el flujo en marcha seria un
    //  `delete` debajo de un hilo que puede estar leyendo.
    void reservaMesa (int canal) noexcept;
    //  Cuantos canales tienen la mesa reservada. Para el banco.
    int mesasListas() const noexcept
    {
        int n = 0;
        for (const auto& I : ins) if (I.mesaLista.load (std::memory_order_acquire)) ++n;
        return n;
    }
    //  efectos#rutas: cuanto manda un canal a otro, despues de su fader y sus efectos; lo que cerraria un circulo, o a si mismo, se niega y devuelve false.
    bool setCanalEnvio (int desde, int hacia, float v) noexcept
    {
        if (! tieneCanal (desde) || ! tieneCanal (hacia) || desde == hacia) return false;
        v = juce::jlimit (0.0f, 1.0f, v);
        if (v > 0.0f && llegaEnvio (hacia, desde)) return false;
        canalEnvio[(size_t) desde][(size_t) hacia].store (v, std::memory_order_relaxed);
        envioTocado.store (true, std::memory_order_release);
        return true;
    }
    float getCanalEnvio (int desde, int hacia) const noexcept
    {
        if (! tieneCanal (desde) || ! tieneCanal (hacia)) return 0.0f;
        return canalEnvio[(size_t) desde][(size_t) hacia].load (std::memory_order_relaxed);
    }
    //  efectos#rutas: si lo que sale de `desde` acaba entrando, por envios abiertos, en `hacia`.
    bool llegaEnvio (int desde, int hacia) const noexcept
    {
        if (! tieneCanal (desde) || ! tieneCanal (hacia)) return false;
        juce::uint32 visto = 1u << (unsigned) desde, frente = visto;
        while (frente != 0)
        {
            juce::uint32 nuevo = 0;
            for (int a = 0; a < kNumCanales; ++a)
                if ((frente >> (unsigned) a) & 1u)
                    for (int b = 0; b < kNumCanales; ++b)
                        if (canalEnvio[(size_t) a][(size_t) b].load (std::memory_order_relaxed) > 0.0f) nuevo |= 1u << (unsigned) b;
            nuevo &= ~visto;
            visto |= nuevo;
            frente = nuevo;
        }
        return ((visto >> (unsigned) hacia) & 1u) != 0;
    }
    //  efectos#rutas: un canal al que alguien manda hace de retorno.
    bool recibeEnvios (int c) const noexcept
    {
        for (int a = 0; a < kNumCanales; ++a) if (getCanalEnvio (a, c) > 0.0f) return true;
        return false;
    }
    float getCanalSend (int canal, int fx) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales || fx < 0 || fx >= kNumFx) return 0.0f;
        return canalSend[(size_t) canal][(size_t) fx].load (std::memory_order_relaxed);
    }

    //  EL FADER Y EL MUTE DEL CANAL, que es lo que lo hace un canal de mesa y
    //  no una etiqueta. Cuestan dos multiplicaciones: `dryGain[p]` y
    //  `sendGain[p][f]` ya se calculan una vez por bloque, asi que la ganancia
    //  del canal las multiplica ahi y no hay una etapa nueva en el hilo de
    //  audio.
    //
    //  Y SOLO YA NO SE QUEDA EN EL PAD, que es lo que decia esta linea.
    //
    //  Decia: «dos ambitos de solo son dos respuestas a "oye solo esto"», y era
    //  cierto el dia que se escribio y dejo de serlo cuando la mesa gano sus
    //  treinta y dos canales. Un canal es un GRUPO -la bateria, las voces, la
    //  linea de bajo- y aislar un grupo no es la misma pregunta que aislar un
    //  pad: para oir la bateria sola con el solo del pad hay que acertar los
    //  once pads que la forman y luego apagarlos uno a uno. Llego del telefono
    //  -«modo solo por canal en el Mixer de canales tambien»- y es lo que hace
    //  una mesa.
    //
    //  No son dos respuestas contradictorias porque se resuelven en el MISMO
    //  sitio y en cadena: el pad tiene que pasar su filtro -`effectiveGain`- y
    //  el canal el suyo -aqui abajo, en la ganancia que ya lleva el mute-. Cada
    //  uno contesta por su ambito y ninguno reinterpreta al otro.
    //
    //  Y se apaga solo al vaciar, como el del pad: `clearSolo` los quita los
    //  dos. Un solo que sobrevive a lo que lo hacia util es la app callada sin
    //  que nadie sepa por que.
    void setCanalSolo (int canal, bool s) noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return;
        canalSolo[(size_t) canal].store (s, std::memory_order_relaxed);
        refreshCanalSolo();
    }
    bool getCanalSolo (int canal) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return false;
        return canalSolo[(size_t) canal].load (std::memory_order_relaxed);
    }
    bool anyCanalSolo() const noexcept
    { return canalSoloActive.load (std::memory_order_relaxed); }
    void clearCanalSolo() noexcept
    {
        for (auto& s : canalSolo) s.store (false, std::memory_order_relaxed);
        refreshCanalSolo();
    }

    void setCanalGain (int canal, float g) noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return;
        canalGain[(size_t) canal].store (juce::jlimit (0.0f, 4.0f, g), std::memory_order_relaxed);
    }
    void setCanalPan (int canal, float p) noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return;
        canalPan[(size_t) canal].store (juce::jlimit (-1.0f, 1.0f, p), std::memory_order_relaxed);
    }
    float getCanalPan (int canal) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return 0.0f;
        return canalPan[(size_t) canal].load (std::memory_order_relaxed);
    }
    void setCanalAncho (int canal, float a) noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return;
        canalAncho[(size_t) canal].store (juce::jlimit (0.0f, 2.0f, a), std::memory_order_relaxed);
    }
    float getCanalAncho (int canal) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return 1.0f;
        return canalAncho[(size_t) canal].load (std::memory_order_relaxed);
    }

    float getCanalGain (int canal) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return 1.0f;
        return canalGain[(size_t) canal].load (std::memory_order_relaxed);
    }
    void setCanalMute (int canal, bool m) noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return;
        canalMute[(size_t) canal].store (m, std::memory_order_relaxed);
    }
    bool getCanalMute (int canal) const noexcept
    {
        if (canal < 0 || canal >= kNumCanales) return false;
        return canalMute[(size_t) canal].load (std::memory_order_relaxed);
    }

    //  EL RECORTE DEL PAD, que es el `padSend` de siempre con otro papel.
    //
    //  Dejo de ser EL ENVIO el dia que el canal paso a serlo, y sobrevive
    //  porque es lo unico que hace posible abrir un proyecto anterior sonando
    //  igual: un fichero con `sends` trae 64 filas distintas y no hay forma de
    //  meterlas en dieciseis canales sin cambiar como suena. Nace en UNO
    //  -neutro- y NO tiene mando: no es un control, es parte del formato viejo.
    //  Por eso `applyState` lo escribe desde `sends` y `captureState` ya no
    //  escribe esa propiedad — un fichero nuevo no la trae, y «sin la propiedad
    //  vale uno» es exactamente la respuesta que hace falta.
    void setPadRecorte (int slot, int fx, float v) noexcept
    {
        if (slot < 0 || slot >= kNumPads || fx < 0 || fx >= kNumFx) return;
        padRecorte[(size_t) slot][(size_t) fx].store (juce::jlimit (0.0f, 1.0f, v),
                                                      std::memory_order_relaxed);
        refrescaSendMask();
    }
    float getPadRecorte (int slot, int fx) const noexcept
    {
        if (slot < 0 || slot >= kNumPads || fx < 0 || fx >= kNumFx) return 1.0f;
        return padRecorte[(size_t) slot][(size_t) fx].load (std::memory_order_relaxed);
    }

    //  CUANTO DE ESTE PAD LLEGA A ESTE EFECTO, que es el producto de los dos y
    //  lo unico que el hilo de audio pregunta. Escrito UNA vez: la cara lo usa
    //  para dibujar y el motor para repartir, y las dos cuentas escritas por
    //  separado serian dos reglas.
    float sendDePad (int slot, int fx) const noexcept
    {
        return getCanalSend (getPadCanal (slot), fx) * getPadRecorte (slot, fx);
    }

    //  QUE HACE ESE FADER, PARA QUIEN LO DIBUJA.
    //
    //  De los veintiun tipos, DIECISEIS son insertos: `renderNextBlock` hace
    //  `if (fxSustituye[f]) dry *= (1.0f - g)`, o sea que subir su envio le
    //  QUITA senal seca al pad. Solo DLY y REV suman encima. Los dos caminos
    //  mandan igual -una copia escalada entra en el bus y el bus vuelve al
    //  master a nivel pleno-; la unica diferencia es esa resta.
    //
    //  El rack dibujaba las once filas identicas y las titulaba «cuanto de
    //  este pad entra en cada efecto», que describe un envio y por tanto es
    //  falso en nueve de once. Esto es la puerta por la que la cara pregunta
    //  cual de las dos cosas esta dibujando, para no escribir la tabla dos
    //  veces: una regla escrita dos veces son dos reglas.
    static bool sustituye (int fx) noexcept
    {
        return fx >= 0 && fx < kNumFx && fxSustituye[fx];
    }

    //  Del canal cero, por lo mismo que `setDlyTime`.
    void setRevSize (float s) noexcept { fxP[0][kFxRev][0].store (s, std::memory_order_relaxed); tocaCanal (0); }
    void setRevDamp (float d) noexcept { fxP[0][kFxRev][1].store (d, std::memory_order_relaxed); tocaCanal (0); }
    void setRevMix  (float m) noexcept { fxP[0][kFxRev][2].store (m, std::memory_order_relaxed); tocaCanal (0); }

    //  EL EQ. Sus diez numeros no pasan por atomicos uno a uno: `Eq5` guarda
    //  los cinco pares y una bandera `sucio`, y el hilo de audio recalcula los
    //  coeficientes en el bloque siguiente. Ver la cabecera de Eq5.h.
    //  CON CANAL, que es la queja entera de esta tanda dicha en una firma: el
    //  EQ es un INSERTO, asi que hay uno por canal y preguntar sin decir cual
    //  es preguntar por el cero. `insDe` acota y es la unica que lo hace.
    void setEqBand  (int canal, int b, float hz, float dB) noexcept { insDe (canal).eqFx.ponBanda (b, hz, dB); }
    void setEqTipo  (int canal, int b, int t)   noexcept { insDe (canal).eqFx.ponTipo (b, t); }
    void setEqQ     (int canal, int b, float q) noexcept { insDe (canal).eqFx.ponQ (b, q); }
    int   getEqTipo (int canal, int b) const noexcept { return (int) insDe (canal).eqFx.tipoDe (b); }
    float getEqQ    (int canal, int b) const noexcept { return insDe (canal).eqFx.qDe (b); }
    float getEqFreq (int canal, int b) const noexcept { return insDe (canal).eqFx.freqDe (b); }
    float getEqGain (int canal, int b) const noexcept { return insDe (canal).eqFx.gainDe (b); }
    //  analogico#: las siete bandas del grafico, por canal y aparte de fxP como las del EQ.
    void  setGeqBanda (int canal, int b, float dB) noexcept { insDe (canal).geqFx.ponBanda (b, dB); }
    float getGeqBanda (int canal, int b) const noexcept     { return insDe (canal).geqFx.banda (b); }
    void setEqMix   (int canal, float m) noexcept
    { fxParamDe (canal, kFxEq, 2).store (m, std::memory_order_relaxed); tocaCanal (canal); }
    // How much silence a bounce must keep past the last note so the tail is
    // not guillotined. Only AUDIBLE stages count — a ten-second delay with
    // its mix at zero must not pad every export.
    //
    //  CANAL A CANAL desde que cada tira tiene su delay y su reverb: la cola
    //  la pone el canal que mas dura, y cuenta solo donde el efecto suena de
    //  verdad -la mezcla Y el envio del canal-. Con la fila unica bastaba la
    //  mezcla; con treinta y dos, la mezcla de una tira sin envio es un mando
    //  encendido en un aparato al que no le llega nada.
    //
    //  Y EL PING-PONG CUENTA, que no contaba: es un eco con realimentacion
    //  como el delay y su mando llega a un segundo, asi que cuatro vueltas
    //  son cuatro segundos que el rebote cortaba a los dos.
    double getFxTailSeconds() const noexcept
    {
        double t = 0.0;
        for (int c = 0; c < kNumCanales; ++c)
        {
            const auto suena = [this, c] (int f) noexcept
            {
                return fxParamDe (c, f, 2).load (std::memory_order_relaxed) > 0.001f
                    && canalSend[(size_t) c][(size_t) f].load (std::memory_order_relaxed) > 0.0f;
            };
            if (suena (kFxDly))
                t = juce::jmax (t, 4.0 * (double) retardoDe (c, kFxDly, systemSampleRate - 1.0) / systemSampleRate);   // export#sync
            if (suena (kFxPng))
                t = juce::jmax (t, 4.0 * (double) retardoDe (c, kFxPng, systemSampleRate - 1.0) / systemSampleRate);   // export#sync
            if (suena (kFxRev))
                t = juce::jmax (t, 3.0);
        }
        return t;
    }

    //  export#cola: lo que el rebote deja sonar tras el ultimo compas.
    //  Y LAS VOCES: la muestra que el ultimo golpe deja sonando, a su afinacion, mas su suelta.
    //  export#cola: solo los pads que algun paso dispara, a la nota mas grave que se les pide.
    double getColaSeconds() const noexcept
    {
        std::uint64_t usados = 0;
        std::array<int, kNumPads> grave {};
        for (int pt = 0; pt < kNumPatterns; ++pt)
        {
            const int largoPat = juce::jlimit (0, kNumSteps, patternLength[(size_t) pt].load (std::memory_order_relaxed));
            for (int st = 0; st < largoPat; ++st)
            {
                const std::uint64_t m = patternBank[(size_t) pt][(size_t) st].load (std::memory_order_relaxed);
                for (int p = 0; p < kNumPads; ++p)
                {
                    if ((m & ((std::uint64_t) 1u << p)) == 0) continue;
                    const int n = (int) stepNote[(size_t) pt][(size_t) st][(size_t) p].load (std::memory_order_relaxed);
                    if ((usados & ((std::uint64_t) 1u << p)) == 0 || n < grave[(size_t) p]) grave[(size_t) p] = n;
                    usados |= (std::uint64_t) 1u << p;
                }
            }
        }

        double t = getFxTailSeconds();
        for (int p = 0; p < kNumPads; ++p)
        {
            if ((usados & ((std::uint64_t) 1u << p)) == 0) continue;
            const double sr = (double) padSrcSr[(size_t) p].load (std::memory_order_relaxed);
            if (sr <= 0.0 || effectiveGain (p) <= 0.0f) continue;
            const int largo = juce::jmax (0, getPadEnd (p) - getPadStart (p));
            if (largo <= 0) continue;
            const double semis = (double) getPadPitch (p) + (double) grave[(size_t) p];
            const double suena = padLoop[(size_t) p].load (std::memory_order_relaxed)
                                   ? 0.0 : (double) largo / sr * std::pow (2.0, -semis / 12.0);
            t = juce::jmax (t, suena + (double) padRelease[(size_t) p].load (std::memory_order_relaxed) * 0.001);
        }
        return juce::jmin (t, 20.0);
    }

    // --- Scope (message thread): copy the last n post-FX master samples ---
    void copyScope (float* dst, int n) noexcept;

    //  Y LOS DOS DEL EFECTO QUE LA CARA ESTA MIRANDO, del hilo de mensajes y
    //  por el mismo camino. Ver `miraFx`.
    void copyFxScope (float* pre, float* post, int n) noexcept;

    //  DINAMICA. Los tres de cada uno, y la reduccion que se lee. Los cuatro
    //  SUSTITUYEN, asi que son de un canal como el EQ.
    void setDynP0  (int canal, int i, float v) noexcept { setFxParam (canal, dynIdx (i), 0, v); }
    void setDynP1  (int canal, int i, float v) noexcept { setFxParam (canal, dynIdx (i), 1, v); }
    void setDynMix (int canal, int i, float v) noexcept { setFxParam (canal, dynIdx (i), 2, v); }
    float getDynP0 (int canal, int i) const noexcept
    { return juce::isPositiveAndBelow (i, 4) ? fxParamDe (canal, dynIdx (i), 0).load (std::memory_order_relaxed) : 0.0f; }
    float getDynP1 (int canal, int i) const noexcept
    { return juce::isPositiveAndBelow (i, 4) ? fxParamDe (canal, dynIdx (i), 1).load (std::memory_order_relaxed) : 0.0f; }
    float getDynReduccion (int canal, int i) const noexcept
    {
        return juce::isPositiveAndBelow (i, 4)
             ? insDe (canal).dynRed[(size_t) i].load (std::memory_order_relaxed) : 0.0f;
    }

    //  MODULACION. La fase de AHORA del tipo `f`, o -1 si ese tipo no lleva
    //  LFO. Es lo que hace visible el mando RATE: su eje se mide en PERIODOS,
    //  asi que la curva no puede enseñarlo -lo declara `FxVisor::mandosDe`- y
    //  quien lo enseña es el punto de trabajo viajando a la velocidad de
    //  verdad. Hermana de `getDynReduccion`, y por lo mismo.
    float getLfoFase (int canal, int f) const noexcept
    {
        //  LOS CUATRO POR CANAL, que es lo coherente desde que cada tira lleva
        //  su velocidad. TRM ya lo era; los otros tres leian UNA fase para toda
        //  la mesa, y con el reloj nuevo eso dejo el punto del visor quieto en
        //  cuanto el efecto vivia en un canal que no fuera el publicado: seis de
        //  veintidos capas vivas sin moverse con señal, que es lo que
        //  `Tests/rack.py` llama «un adorno». Publicar «la» fase cuando hay
        //  treinta y dos es publicar la de cualquiera.
        if (f == kFxTrm) return insDe (canal).trmFase.load (std::memory_order_relaxed);
        const int m = modDe (f);
        return (m >= 0 && m < kNumModEnvio)
             ? modFase[(size_t) juce::jlimit (0, kNumCanales - 1, canal)][(size_t) m]
                 .load (std::memory_order_relaxed) : -1.0f;
    }
    //  Si el bus MIRADO ha dado señal hace poco. Sin esto la cara no sabe
    //  distinguir «nada suena» de «nada pasa por aqui», y una mancha clavada en
    //  el suelo se lee como un fallo.
    bool fxScopeVivo() const noexcept { return mirHot.load (std::memory_order_relaxed) > 0; }

    //  QUE EFECTO ESTA MIRANDO LA CARA, y por tanto de cual se captura.
    //
    //  El plato enseña UN visor a la vez -el del efecto que tengas enfocado- y
    //  la curva grande del EQ es el mismo sitio con otro inquilino. Asi que
    //  capturar los once seria pagar diez anillos y diez analisis para dibujar
    //  uno: se captura el que se mira y ya. -1 es «ninguno», que es lo que vale
    //  con una ficha abierta encima o con el plato en su fila de mandos.
    //
    //  Y al cambiar de efecto se apaga el testigo: los anillos siguen llenos
    //  con las muestras del ANTERIOR durante un bloque, y dibujarlas seria
    //  enseñar el eco de un delay dentro del visor de una puerta de ruido.
    void miraFx (int f) noexcept
    {
        const int nuevo = (f >= 0 && f < kNumFx) ? f : -1;
        if (mirado.exchange (nuevo, std::memory_order_relaxed) != nuevo)
            mirHot.store (0, std::memory_order_relaxed);
    }
    int fxMirado() const noexcept { return mirado.load (std::memory_order_relaxed); }

    //  Min/max columns spanning ~0.74 s of master output, oldest first.
    //  Returns how many were written. See renderNextBlock section 5c.
    int  copyScopeColumns (float* dstMin, float* dstMax, int n) noexcept;
    static constexpr int kMaxScopeColumns = 256;

    // --- Output peak meters (message thread): max |sample| since last read ---
    //  reposo#: si hay algo que ver, SIN gastarlo: los dos de abajo y `fetchTriggered` vacian lo que leen.
    bool haySenalQueVer() const noexcept
    {
        return triggeredMask.load (std::memory_order_relaxed) != 0
            || outPeakL.load (std::memory_order_relaxed) >= 0.004f
            || outPeakR.load (std::memory_order_relaxed) >= 0.004f;
    }
    float readOutPeakL() noexcept { return outPeakL.exchange (0.0f, std::memory_order_relaxed); }
    float readOutPeakR() noexcept { return outPeakR.exchange (0.0f, std::memory_order_relaxed); }

    //  Y EL DEL CANAL QUE LA CARA ESTA MIRANDO, con la forma de `miraFx`.
    //
    //  Un medidor por canal en la cara era la ultima fila viva de la lente del
    //  productor -«hay VU de master; el nivel de un pad solo se ve en la
    //  mesa»- y desde que el canal es lo que pasa por los efectos no hay forma
    //  de ver uno trabajando sin abrir la mesa, que tapa la rejilla.
    //
    //  No hay bus por canal que medir: el canal es un RE-INDICE de las
    //  ganancias, que es justo lo que hace barato el reparto. Asi que el pico
    //  se saca de `padScratch`, que es donde un pad ya suena solo, y **solo de
    //  los pads del canal MIRADO**: la cara enseña UNO a la vez -el del pad
    //  elegido- asi que medir los dieciseis seria pagar sesenta y cuatro
    //  barridos para dibujar uno. Es la cuenta de `miraFx` con otra pieza.
    //
    //  El precio es que esos pads toman el camino LARGO aunque no manden a
    //  nadie. Son cuatro de sesenta y cuatro de media y esta medido en
    //  `Tests/Cpu.cpp` contra la fila de al lado; -1 -que es lo que vale con
    //  una ficha abierta encima o sin cara- no cuesta nada.
    void miraCanal (int c) noexcept
    {
        canalMirado.store ((c >= 0 && c < kNumCanales) ? c : -1, std::memory_order_relaxed);
    }
    int getCanalMirado() const noexcept { return canalMirado.load (std::memory_order_relaxed); }

    //  Max |muestra| del canal mirado desde la ultima lectura, como los dos de
    //  arriba: la balistica es de la cara y el motor solo dice el pico.
    float readCanalPico() noexcept { return canalPico.exchange (0.0f, std::memory_order_relaxed); }

    //  Y LOS SESENTA Y CUATRO A LA VEZ, PARA LA MESA.
    //
    //  Del telefono, con las barras ya gordas: «que se vea constante el
    //  vumetro en cada canal, como pega». La mesa ensena los dieciseis pads de
    //  una pagina -o los canales- y cada fader lleva dentro su nivel, asi que
    //  aqui si hay que medir TODOS: no es la cuenta de `miraCanal`, que mide
    //  uno porque la cara ensena uno. El precio es el de siempre, que los pads
    //  tomen el camino LARGO -`padScratch`- mientras la mesa esta a la vista,
    //  y se paga solo entonces: con la mesa cerrada la cara apaga esto como
    //  apaga `miraCanal`. Medido en Tests/Cpu.cpp contra la fila de al lado.
    //
    //  Max |muestra| de cada pad desde la ultima lectura, ya por el fader de
    //  su canal: lo que el pad PONE en el master, que es lo que la barra dice.
    void miraMesa (bool on) noexcept { mesaMirada.store (on, std::memory_order_relaxed); }
    bool getMesaMirada() const noexcept { return mesaMirada.load (std::memory_order_relaxed); }
    float readPadPico (int p) noexcept
    {
        return (p >= 0 && p < kNumPads) ? padPico[(size_t) p].exchange (0.0f, std::memory_order_relaxed)
                                        : 0.0f;
    }
    //  mesa#envio: lo que le llega a un canal por envios, ya por su fader; un canal sin pads no tenia aguja.
    float readEnvioPico (int c) noexcept
    {
        return tieneCanal (c) ? envioPico[(size_t) c].exchange (0.0f, std::memory_order_relaxed) : 0.0f;
    }

    // --- Offline bounce (message thread) --------------------------------
    //  An export does NOT render through this engine. It builds a SECOND
    //  engine, copies the whole machine into it and drives that one from a
    //  background thread as fast as the CPU allows. Two reasons: the live
    //  audio callback is never disturbed (you can keep playing while a
    //  bounce runs), and the render is not tied to real time — three minutes
    //  of music does not take three minutes to write.
    void setOffline (bool o) noexcept { offlineMode = o; }

    //  Copies every parameter, pattern, note, chain slot and song cell.
    //  Samples are NOT copied here: the caller publishes the same
    //  ref-counted buffers, so a bounce costs no extra audio memory.
    void copyStateFrom (const AudioEngine& src) noexcept;

    //  How long a bounce of the CURRENT mode would be, in 16th-note steps:
    //  the song's bars, or the chain's patterns end to end, or just the
    //  pattern being edited. Zero means there is nothing to render.
    int  lengthInSteps() const noexcept { return lengthInSteps (isSongMode()); }
    int  lengthInSteps (bool cancion) const noexcept;      // exportar#fuente: lo que se exporta no es lo que toca PLAY

    //  Is there actually a note anywhere in what would be rendered? A pattern
    //  bank always has a LENGTH, so length alone would happily export two
    //  bars of silence.
    bool hasContentToRender() const noexcept { return hasContentToRender (isSongMode()); }
    bool hasContentToRender (bool cancion) const noexcept;

    // --- Latency probe (message thread) ----------------------------------
    //  The only honest way to know what the round trip really is: emit a
    //  click at a frame we chose, record the microphone through the same
    //  callback, and measure how far apart the two ended up. Everything the
    //  device reports is a claim; this is a measurement.
    void  startLatencyProbe() noexcept;
    bool  isProbing() const noexcept { return probing.load (std::memory_order_acquire); }
    //  Milliseconds from emitting to hearing, or -1 if nothing was heard.
    float finishLatencyProbe() const noexcept;

    // --- Recording (message thread) ---
    //  How long a take can be, and how many channels it keeps. Sixty seconds
    //  stereo at 48 kHz is 23 MB, which a phone that is already holding
    //  sixteen samples will not notice, and it is the difference between
    //  sampling a phrase and sampling a hit.
    //  Sixty seconds of stereo float at 48 kHz is 23 MB, which a phone that
    //  is already holding sixteen samples will not notice - unless it is an
    //  entry-level phone, which is why the device decides (see DeviceTier).
    void setRecordLimit (double seconds, bool allowStereo) noexcept
    {
        recordSeconds = juce::jlimit (5.0, 300.0, seconds);
        recordAllowStereo = allowStereo;
    }
    float getRecordLimitSeconds() const noexcept { return (float) recordSeconds; }
    int   getRecordChannels() const noexcept { return juce::jmax (1, recordBuffer.getNumChannels()); }

    //  EL REBOTE EN VIVO: la cancion suena y lo que suena se escribe.
    //
    //  Se pidio «opcion de exportar en Live, con un count in para no perder el
    //  tiempo». MASTER y PISTAS son los dos OFFLINE -un motor clonado fuera de
    //  tiempo real, tres minutos de musica en un par de segundos- y REMUESTREAR
    //  es un rebote en vivo pero a un PAD, no a un fichero. Ningun camino de
    //  exportacion sonaba, y ninguno tenia cuenta atras.
    //
    //  Se captura DONDE EL REMUESTREO y por lo mismo: despues de los efectos y
    //  del saturador del master, y ANTES del fader y del ducking. Bajar el
    //  master para no despertar a nadie es monitorizacion y dura un segundo; el
    //  fichero que mandas no puede llevarlo impreso.
    //
    //  El hilo de audio solo EMPUJA a un anillo. Reservar, abrir un fichero o
    //  escribir en disco desde aqui es lo que esta casa no hace nunca.
    void vivoArma (int segundos) noexcept
    {
        //  El anillo se dimensiona AQUI y no en el callback. Dos segundos es
        //  mucho mas de lo que el hilo escritor puede tardar en volver, y son
        //  768 KB: la memoria del rebote sigue siendo constante y no depende de
        //  lo que dure la cancion, que es lo que este diseño existe para tener.
        const int n = juce::jmax (4096, (int) (systemSampleRate * juce::jlimit (1, 8, segundos)));
        vivoRing.setSize (2, n);
        vivoRing.clear();
        vivoFifo.setTotalSize (n);
        vivoFifo.reset();
        vivoPerdidas.store (0, std::memory_order_relaxed);
        vivoOn.store (true, std::memory_order_release);
    }

    void vivoPara() noexcept { vivoOn.store (false, std::memory_order_release); }
    bool vivoArmado() const noexcept { return vivoOn.load (std::memory_order_acquire); }
    int  vivoTiradas() const noexcept { return vivoPerdidas.load (std::memory_order_relaxed); }

    //  Lo que el hilo escritor saca. Devuelve cuantas muestras por canal ha
    //  copiado, que puede ser cero: un anillo vacio no es un fallo, es que el
    //  escritor va mas rapido que la musica.
    int vivoLee (juce::AudioBuffer<float>& dest, int max) noexcept
    {
        const int quiere = juce::jmin (max, dest.getNumSamples());
        int i1 = 0, n1 = 0, i2 = 0, n2 = 0;
        vivoFifo.prepareToRead (quiere, i1, n1, i2, n2);
        for (int ch = 0; ch < juce::jmin (2, dest.getNumChannels()); ++ch)
        {
            if (n1 > 0) dest.copyFrom (ch, 0,  vivoRing, ch, i1, n1);
            if (n2 > 0) dest.copyFrom (ch, n1, vivoRing, ch, i2, n2);
        }
        vivoFifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    //  MONITORIZACION DIRECTA: oirte por los cascos mientras grabas.
    //
    //  Se pidio «grabar voces con el micro con cascos, mientras escucho la
    //  produccion», y la mitad que faltaba es esta: la produccion se oia desde
    //  el primer dia -no hay una sola rama que atenue la salida por estar
    //  grabando- y lo que entraba por el microfono se copiaba a `recordBuffer`
    //  y MORIA en el `out.clear` de la etapa 2. O sea que se cantaba a ciegas.
    //
    //  LA SUMA VA ANTES DEL MASTER (etapa 5d-mon, justo encima de la barrera)
    //  y no despues, que es lo corto y esta mal: la ultima etapa del master es
    //  uno de los tres sitios por los que pasan TODOS los caminos, y colgar la
    //  entrada detras de ella deja que un NaN del aparato apague la maquina
    //  entera -que es exactamente lo que costo cuatro formas de enmudecer la
    //  app con un fichero-. De paso pasa por el limitador, que es lo que
    //  convierte un grito pegado al microfono en saturacion y no en desgarro.
    //
    //  Y NO ENTRA EN LA TOMA, y eso no es una comprobacion sino la forma: la
    //  toma se captura en la etapa 0, antes de que esta suma exista. Se mide
    //  igualmente, porque «no esta» es la clase de cosa que alguien anade sin
    //  querer.
    //
    //  Cero es apagado, y ademas es el defecto: un monitor encendido de
    //  fabrica sobre el altavoz de un telefono es un acople.
    void setMonitor (float gain) noexcept
    { monitorTarget.store (juce::jlimit (0.0f, 1.0f, gain), std::memory_order_relaxed); }
    float getMonitor() const noexcept { return monitorTarget.load (std::memory_order_relaxed); }

    //  RESAMPLING: record the MASTER back onto a pad.
    //
    //  The move this whole lineage is built on - play something, catch it,
    //  play the catch, catch that. It is the same recorder the microphone
    //  uses; the only difference is WHERE in the block it reads. The mic is
    //  taken at the top, before the output is cleared, because that is where
    //  the input arrives; the master is taken at the very bottom, after the
    //  voices, the effects and the master stage, because that is the sound
    //  that actually leaves the phone.
    void              startRecording (int slot, bool fromMaster = false) noexcept;
    SampleBuffer::Ptr finishRecording (bool publica = true) noexcept;   // stop + build + publish; returns the buffer
    bool isRecording() const noexcept { return recording.load (std::memory_order_relaxed); }
    float getRecordSeconds() const noexcept;
    int   getRecordPos() const noexcept { return recordPos.load (std::memory_order_acquire); }
    //  tomas#cuenta: armada y esperando a que acabe la cuenta atras
    bool  tomaEnCuenta() const noexcept { return grabarTrasCuenta.load (std::memory_order_acquire); }

    //  tomas#onda: un pico cada kPicoHop muestras de la toma en curso, para dibujarla mientras entra; lleno, el salto dobla (PP2)
    static constexpr int kPicoHop  = 512;
    static constexpr int kPicosMax = 16384;
    int   picosToma() const noexcept { return picosN.load (std::memory_order_acquire); }
    const float* picosDatos() const noexcept { return picos.data(); }

private:
    void handleCommand (const Command& c) noexcept;               // audio thread
    //  `cortaSuCola` es false para las notas de un ACORDE: el autocorte esta
    //  puesto por defecto y es lo correcto para un pad de percusion -un golpe
    //  nuevo se come el anterior- pero un acorde son cuatro golpes del MISMO
    //  pad en el MISMO instante, y con el autocorte los tres primeros mueren
    //  antes de sonar. Medido: cuatro notas daban UNA voz viva.
    //  `gate` son muestras hasta soltar la nota, -1 = suelta sola. Ver
    //  setStepLen y Voice::gate.
    //  `plock` son los cuatro bloqueos empaquetados del paso que dispara, 0 si
    //  no hay ninguno. Viajan con el disparo en vez de escribirse en el pad
    //  para que el mando no se mueva solo. Ver setStepPLock.
    void triggerPad (int slot, int extraSemis = 0, float vel = 1.0f,
                     float from01 = -1.0f, bool cortaSuCola = true,
                     int gate = kGateAuto, std::uint32_t plock = 0, bool glide = false) noexcept;   // audio thread

    template <typename Arr, typename V>
    static void store (Arr& a, int slot, V v) noexcept
    {
        if (slot >= 0 && slot < kNumPads) a[(size_t) slot].store (v, std::memory_order_relaxed);
    }

    class RetiredQueue
    {
    public:
        void push (SampleBuffer* p) noexcept
        {
            if (p == nullptr) return;
            int s1, z1, s2, z2;
            fifo.prepareToWrite (1, s1, z1, s2, z2);
            //  SI NO CABE, SE PIERDE UN BUFFER ENTERO. Para cuando esto corre,
            //  el hilo de audio ya ha soltado su puntero -pone padSample a
            //  nullptr justo despues-, asi que descartar aqui es un
            //  SampleBuffer cuyo contador no baja nunca: megabytes que no
            //  vuelven. Son 127 huecos utiles contra un temporizador de 33-60
            //  ms, y recargar la fabrica escribe 64 de golpe. Se cuenta, que es
            //  lo unico que separa "no pasa" de "no lo mira nadie".
            if (z1 + z2 < 1) { perdidos.fetch_add (1, std::memory_order_relaxed); return; }
            (z1 > 0 ? store[(size_t) s1] : store[(size_t) s2]) = p;
            fifo.finishedWrite (z1 + z2);
        }
        //  Cuantos punteros se han tirado por cola llena desde la ultima vez.
        int takePerdidos() noexcept { return perdidos.exchange (0, std::memory_order_relaxed); }

        template <typename Fn>
        void drain (Fn&& fn) noexcept
        {
            int s1, z1, s2, z2;
            fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
            for (int i = 0; i < z1; ++i) fn (store[(size_t) (s1 + i)]);
            for (int i = 0; i < z2; ++i) fn (store[(size_t) (s2 + i)]);
            fifo.finishedRead (z1 + z2);
        }
    private:
        static constexpr int cap = 128;
        juce::AbstractFifo fifo { cap };
        std::array<SampleBuffer*, cap> store {};
        std::atomic<int> perdidos { 0 };
    };

    // Two voices per pad, round-robin: a retrigger steals the previous
    // instance with a fast declick fade instead of hard-resetting it (the
    // single-voice reset produced a waveform discontinuity = audible click).
    //  One shared pool, not two voices bolted to each pad.
    //
    //  Two per pad meant a three second break cut itself off on the third hit
    //  while fifteen silent pads sat on thirty voices nobody was using. A pool
    //  spends the polyphony where it is actually being played, which is what
    //  every sampler does and what anyone reaching for a stand demo will try
    //  within about ten seconds.
    //
    //  The per-pad cap stays, just far higher: without one a single held pad
    //  could take the whole pool and starve the other fifteen.
    //  The array is the ceiling; how much of it is USED is the device's
    //  answer, set once at startup (see DeviceTier). Sized rather than
    //  allocated, so nothing about a tier decision can ever reach the audio
    //  thread as a reallocation.
    static constexpr int kNumVoices     = 64;
    //  Y CUATRO MAS QUE NO SON DEL POOL: la cola de un robo con el pool
    //  lleno. steal() es un fundido de 1.5 ms, pero con el pool entero
    //  ocupado la nota nueva caia en la misma Voice y start() lo pisaba antes
    //  de sonar una muestra: un corte seco del tamaño de la voz robada, en
    //  cada nota que entraba (auditoria 2026-10, audio-dsp#7). La robada se
    //  copia aqui, detras de voiceLimit, y se apaga en su sitio mientras la
    //  nueva arranca en el hueco. Fuera del pool a proposito: ni cuentan para
    //  la polifonia ni se pueden robar, y viven 72 muestras.
    static constexpr int kColaRobo      = 4;
    std::array<Voice, kNumVoices + kColaRobo> voices {};
    int voiceLimit      = 48;   // <= kNumVoices, solo el audio; se pide por limitePedido
    int maxVoicesOnPad  = 8;
    std::atomic<int> limitePedido { 48 }, porPadPedido { 8 };   // voces#limite

    //  Which voices belong to which pad, rebuilt once per render segment.
    //  Without it the block cost was pads x voices - sixteen scans of the
    //  whole pool to answer "does this pad have anything sounding", and
    //  sixteen more to render, so a thousand iterations of pure bookkeeping
    //  whether one voice was playing or sixty-four. One pass over the pool
    //  builds a per-pad chain and every later loop touches only its own.
    //  Audio thread only.
    std::array<int, kNumPads>    padFirstVoice {};
    std::array<int, kNumVoices + kColaRobo>  voiceNextInPad {};
    std::uint32_t                       voiceSerial = 0;   // audio-thread only, for oldest-steal

    //  EL PEDAL DE SOSTENIDO, del hilo de AUDIO y de nadie mas: lo escribe
    //  `handleCommand` y lo lee `handleCommand`. Sin atomico a proposito - un
    //  atomico aqui diria que hay otro hilo que lo toca, y no lo hay.
    bool pedalAbajo = false;

    CommandFifo commands;
    //  LA SEGUNDA COLA, y existe por una razon y no por comodidad.
    //
    //  CommandFifo es SPSC de un solo productor POR CONTRATO, y el hilo con el
    //  que JUCE entrega el MIDI no es el de mensajes. Empujar los dos ahi no
    //  degrada la cola: la atasca, para siempre, y el sintoma seria "los pads
    //  dejaron de sonar en cuanto enchufe el teclado". Una cola por productor,
    //  y el hilo de audio - que sigue siendo un solo consumidor - drena las dos.
    CommandFifo midiCommands;

    //  La salida. midiOutOn se lee una vez por disparo en el hilo de audio;
    //  apagada, triggerPad no escribe ni un byte.
    std::atomic<bool>  midiOutOn { false };
    MidiIo::NoteFifo   midiOut;
    double             relojMidi = 0.0;   // secuenciador#11: muestras hasta el proximo reloj

    //  THE LIFEBOAT. See postNoteOn / renderNextBlock.
    //
    //  One bit per pad, OR'd by the message thread, exchanged to zero by the
    //  audio thread. It carries no velocity and no start point, so it is a
    //  worse trigger than the queue in every way except the only one that
    //  matters here: a single atomic word cannot be left in a broken state,
    //  so it cannot stop working. It is what the test tone has always used,
    //  and the test tone is the thing that kept sounding when the pads did
    //  not.
    std::atomic<std::uint64_t> fallbackTriggers { 0 };

    //  How many triggers the queue has refused. Nothing in the audio path
    //  reads it; the UI does, because a queue that starts refusing is the
    //  app telling us it is wedged and wants the device rebuilt.
    std::atomic<int> droppedCommands { 0 };

    //  Two audio callbacks must never be inside the drain at once. During a
    //  route change the old stream's thread can still be in here when the new
    //  one arrives, and AbstractFifo is single-consumer BY CONTRACT: two
    //  readers move validStart and validEnd past each other and the queue is
    //  wedged for the rest of the process - every push refused, every drain
    //  empty. That is not a glitch that passes, it is permanent, and it looks
    //  exactly like "the pads stopped working but the test tone still beeps".
    std::atomic<bool> inRender { false };

    //  carga#: LO QUE TARDA UN BLOQUE, MEDIDO SIEMPRE Y NO SOLO EN EL BANCO.
    //
    //  La pantalla de AUDIO sabia decir la LATENCIA y los atascos del hilo de
    //  mensajes, y no sabia decir lo unico que define un crujido desde dentro:
    //  cuantos bloques NO cabieron en su presupuesto. Y eso no se puede medir
    //  en un contenedor -el mismo binario dio 2.4 y 3.0 ms en dos corridas
    //  seguidas- asi que se mide en el telefono, que es donde crepita.
    //
    //  Dos lecturas de reloj por bloque (unos 50 ns en Android) y cuatro
    //  atomicos que solo escribe el hilo de audio. `midePorFases` sigue siendo
    //  del banco; esto es de la app.
    std::atomic<int>   calidad { 0 };   // calidad#: 0 plena, 1 media, 2 baja
    std::atomic<int>   cargaBloques { 0 };
    std::atomic<int>   cargaPasados { 0 };
    std::atomic<float> cargaPeorPc  { 0.0f };
    std::atomic<float> cargaMediaPc { 0.0f };

    std::array<SampleBuffer*, kNumPads>              padSample {};
    std::array<std::atomic<SampleBuffer*>, kNumPads> pendingPad {};
    std::array<std::atomic<bool>, kNumPads> pendingClear {};
    std::pair<int, int> ventanaDe (int slot, const SampleBuffer* sb) noexcept;
    //  De que muestra es la ventana de `padStart/padEnd` (la escribe solo el hilo de mensajes), y la ultima buena de la que suena (solo audio).
    std::array<std::atomic<const SampleBuffer*>, kNumPads> ventanaPara {};
    std::array<std::pair<int, int>, kNumPads>              ventanaViva {};
    RetiredQueue retired;

    //  LAS TABLAS RETIRADAS SON UNA COLA Y NO UN HUECO.
    //
    //  El primer intento guardaba la tabla saliente en un solo `atomic` con un
    //  compare-exchange, y si la anterior no se habia recogido todavia la CAS
    //  fallaba y la tabla se PERDIA: con ella las referencias de sus fuentes,
    //  o sea megabytes que no vuelven. Bastaban dos publicaciones adoptadas
    //  dentro del mismo tic del temporizador. Es el mismo razonamiento que
    //  RetiredQueue, con el mismo contador de lo que se tira.
    //  Y ES UNA PLANTILLA desde que hay DOS tablas que se publican asi -los
    //  clips y la automatizacion-. Copiarla habria sido la misma pieza escrita
    //  dos veces, con el mismo contador de perdidas que arreglar en dos sitios.
    template <typename T>
    class TablaQueueDe
    {
    public:
        void push (T* t) noexcept
        {
            if (t == nullptr) return;
            int s1, z1, s2, z2;
            fifo.prepareToWrite (1, s1, z1, s2, z2);
            if (z1 + z2 < 1) { perdidas.fetch_add (1, std::memory_order_relaxed); return; }
            (z1 > 0 ? store[(size_t) s1] : store[(size_t) s2]) = t;
            fifo.finishedWrite (z1 + z2);
        }
        int takePerdidas() noexcept { return perdidas.exchange (0, std::memory_order_relaxed); }
        template <typename Fn>
        void drain (Fn&& fn) noexcept
        {
            int s1, z1, s2, z2;
            fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
            for (int i = 0; i < z1; ++i) fn (store[(size_t) (s1 + i)]);
            for (int i = 0; i < z2; ++i) fn (store[(size_t) (s2 + i)]);
            fifo.finishedRead (z1 + z2);
        }
    private:
        static constexpr int cap = 16;
        juce::AbstractFifo fifo { cap };
        std::array<T*, cap> store {};
        std::atomic<int> perdidas { 0 };
    };
    using TablaQueue = TablaQueueDe<TablaClips>;
    using AutoQueue  = TablaQueueDe<TablaAuto>;

    //  Los clips: la que suena, la que espera y las que hay que soltar.
    TablaClips*               clips        = nullptr;   // solo el hilo de audio
    std::atomic<TablaClips*>  pendingClips { nullptr };
    TablaQueue                clipsRetiradas;
    std::atomic<int>          clipsVivos   { 0 };

    //  Y LA AUTOMATIZACION, por el mismo camino. Esta tabla NO lleva punteros
    //  a nada -son cuatro POD por evento- asi que no hace falta una cola de
    //  retiradas con referencias: basta con que el `delete` caiga en el hilo
    //  de mensajes, que es la regla de la casa y no un detalle de este caso.
    TablaAuto*                autom        = nullptr;   // solo el hilo de audio
    std::atomic<TablaAuto*>   pendingAuto  { nullptr };
    //  LA ULTIMA TABLA PUBLICADA, COPIADA, para quien clona el motor. El
    //  rebote leia `s.autom` -que es del hilo de audio y que el hilo de
    //  mensajes borra al recoger las retiradas- y `s.pendingAuto` -que el
    //  siguiente `publicaAutomacion` borra-, las dos desde el hilo de exportar
    //  y sin nada que las sostuviera: exportar con AUTO armado mientras se
    //  mueve un mando podia leer memoria ya soltada (Tribunal 2026-09, 1.4).
    //  Ningun hilo de audio toca esto: lo escriben quien publica y lo lee quien
    //  copia, y el cerrojo es solo entre esos dos.
    mutable juce::SpinLock    autoCopiaLock;
    std::unique_ptr<TablaAuto> autoCopia { std::make_unique<TablaAuto>() };
    AutoQueue                 autoRetiradas;
    std::atomic<int>          autoVivos    { 0 };
    std::atomic<bool>         autoEscribe  { false };
    std::atomic<int>          pasoAuto     { -1 };
    //  Aplica los eventos que caen EXACTAMENTE en este paso. Del hilo de audio
    //  y sin bucle anidado sobre nada que reserve: es un barrido lineal de la
    //  tabla y un `store` por acierto.
    void aplicaAutomacion (int paso) noexcept;
    std::array<std::atomic<bool>, kAudioTracks> pistaMute {};

    //  Mezcla los clips que caen dentro de [pos, pos+n) de la cancion.
    void renderClips (juce::AudioBuffer<float>& out, int offset, int n,
                      double pos, double porCompas) noexcept;
    static void sueltaTabla (TablaClips* t) noexcept;

    // Per-pad params (message writes, audio reads).
    std::array<std::atomic<float>, kNumPads> padPitch {};
    //  Target and the ramped value the render actually multiplies by. The
    //  second one is audio-thread only, so it is a plain float.
    std::atomic<float> masterTarget { 1.0f };
    std::atomic<float> masterUser   { 1.0f };
    std::atomic<float> limRecorte   { 1.0f };
    void notaRecorte (float r) noexcept
    {
        if (r <= 1.0f) return;
        float v = limRecorte.load (std::memory_order_relaxed);
        while (r > v && ! limRecorte.compare_exchange_weak (v, r, std::memory_order_relaxed)) {}
    }
    std::atomic<bool>  ducked       { false };
    void refreshMasterTarget() noexcept
    {
        const float u = masterUser.load (std::memory_order_relaxed);
        masterTarget.store (ducked.load (std::memory_order_relaxed) ? u * kDuckGain : u,
                            std::memory_order_relaxed);
    }
    std::atomic<bool>  safetyLimiter { true };
    std::atomic<bool>  liveQuant     { false };
    std::atomic<int>   duckPad { -1 };        // -1 = sin bombeo
    std::atomic<float> duckAmt { 0.55f };     // cuanto se agacha, 0..1
    std::atomic<float> duckRel { 180.0f };    // ms de recuperacion
    float duckEnv = 0.0f;                     // solo hilo de audio
    bool  duckSube = false;                   // y esta: bajando, antes de recuperar
    //  Muestras por PASO GUARDADO al tempo actual -que es 1/16 mientras nadie
    //  afine la rejilla, y no siempre-. Se necesita en la seccion 3 - la
    //  cuantizacion del disparo en directo - y alli todavia no se ha calculado
    //  el transporte, que va en la 4+5.
    double samplesPerStepNow() const noexcept
    {
        const double bpmNow = juce::jmax (20.0, (double) bpm.load (std::memory_order_relaxed));
        return juce::jmax (1.0, (60.0 / bpmNow)
                                * (double) stepBeats.load (std::memory_order_relaxed)
                                * systemSampleRate);
    }
    //  Negras por paso. Ver setStepBeats.
    std::atomic<float> stepBeats { 0.25f };
    float masterGain = 1.0f;

    std::array<std::atomic<float>, kNumPads> padGain {};
    std::array<std::atomic<int>,   kNumPads> padStart {};
    std::array<std::atomic<int>,   kNumPads> padEnd {};
    std::array<std::atomic<std::uint32_t>, kNumPads> ventanaSeq {};   // ventana#par: impar mientras se escribe
    std::array<std::atomic<bool>,  kNumPads> padLoop {};
    std::array<std::atomic<bool>,  kNumPads> padReverse {};
    std::array<std::atomic<bool>,  kNumPads> padKeepLength {};   // true = pitch only, false = tape
    std::array<std::atomic<float>, kNumPads> padTiempos {};      // tempo#sincro: 0 = libre
    std::array<std::atomic<int>,   kNumPads> padChoke {};   // 0 = none, 1..8 = choke group
    std::array<std::atomic<float>, kNumPads> padPan {};      // -1 (L) .. 0 (centre) .. 1 (R)
    //  UNO por defecto y no cero, que es lo que deja un array de atomicos: cero
    //  seria "todos los pads en mono" y un proyecto anterior sonaria plano. Lo
    //  llena prepareToPlay, que es quien puede.
    std::array<std::atomic<float>, kNumPads> padAncho {};    // 0 mono .. 1 como viene .. 2 doble
    std::array<std::atomic<float>, kNumPads> padAttack {};   // ms
    std::array<std::atomic<float>, kNumPads> padRelease {};  // ms
    std::array<std::atomic<float>, kNumPads> padSrcSr {};    // export#cola: frecuencia de la muestra publicada, 0 sin muestra
    std::array<std::atomic<int>,   kNumPads> padSueltaPreset {};  // 1 = manda el preset

    //  El filtro del pad: corte, resonancia, y UN BIT por pad que dice si hay
    //  algo que filtrar. El bit existe por la misma razon que padSendMask -
    //  para que el reparto de cada bloque no pregunte 64 veces por dos floats
    //  que casi siempre significan "no" - y se recalcula en el hilo de
    //  mensajes, que es el unico que mueve los dos mandos.
    std::array<std::atomic<float>, kNumPads> padFadeIn {};   // ms, borde de entrada del recorte
    std::array<std::atomic<float>, kNumPads> padFadeOut {};  // ms, borde de salida
    std::array<std::atomic<float>, kNumPads> padCutoff {};   // Hz
    std::array<std::atomic<float>, kNumPads> padReso {};     // 0..1
    std::atomic<std::uint64_t> padFiltMask { 0 };

    //  EL CORTE QUE ESCRIBE UN PASO, APARTE DEL DEL PAD.
    //
    //  El bloqueo escribia en padCutoff, que es lo que lee el mando CORTE y lo
    //  que guarda el fichero de proyecto: dos compases con un paso bloqueado a
    //  200 Hz y el proyecto se guardaba con 200 en un pad que la persona habia
    //  dejado en 8 kHz - o sea que tocar una secuencia CAMBIABA el proyecto. Es
    //  exactamente el dano por el que los otros cuatro bloqueos se sacaron del
    //  pad y viajan con el disparo.
    //
    //  Aqui no pueden viajar con el disparo -el filtro se calcula una vez por
    //  bloque, fuera de la voz- asi que van a su propio sitio: negativo es "no
    //  hay bloqueo puesto" y entonces manda el pad. Lo escribe el hilo de audio
    //  y lo lee el hilo de audio; nadie mas lo mira.
    std::array<std::atomic<float>, kNumPads> pasoCutoff {};

    //  El corte que suena: el del paso si lo hay, y si no el del pad.
    float corteVivo (int slot) const noexcept
    {
        const float paso = pasoCutoff[(size_t) slot].load (std::memory_order_relaxed);
        return paso > 0.0f ? paso : padCutoff[(size_t) slot].load (std::memory_order_relaxed);
    }

    void refreshFiltMask (int slot) noexcept
    {
        const float hz = corteVivo (slot);
        const float rs = padReso[(size_t) slot].load (std::memory_order_relaxed);
        const bool  on = (hz < kFiltOpenHz - 1.0f) || (rs > 0.01f);
        const std::uint64_t bit = 1ull << (unsigned) slot;
        if (on) padFiltMask.fetch_or  (bit,  std::memory_order_relaxed);
        else    padFiltMask.fetch_and (~bit, std::memory_order_relaxed);
    }

    //  Filtro de variable de estado en forma TPT (Zavalishin). Dos estados por
    //  canal, y no una biquad de coeficientes directos, porque a esta le puedes
    //  mover el corte mientras suena sin que salte: los estados guardan
    //  integradores y no muestras pasadas, asi que un cambio de coeficiente no
    //  reinterpreta la historia. Barrer un corte con una biquad DF-I es el
    //  chirrido clasico.
    struct PadSvf { float ic1 = 0.0f, ic2 = 0.0f; };

    //  efectos#flt: SVF TPT de dos canales con g y k que se deslizan muestra a muestra; nunca se reinicia.
    struct SvfSuave
    {
        float ic1[2] {}, ic2[2] {};
        float g = -1.0f, k = 1.41421356f;
        void reset() noexcept { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f; g = -1.0f; }
        //  0 paso bajo, 1 paso alto.
        float tick (int ch, float x, float gs, float ks, int modo) noexcept
        {
            const float a1 = 1.0f / (1.0f + gs * (gs + ks));
            const float a2 = gs * a1, a3 = gs * a2;
            const float v3 = x - ic2[ch];
            const float v1 = a1 * ic1[ch] + a2 * v3;
            const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
            ic1[ch] = 2.0f * v1 - ic1[ch];
            ic2[ch] = 2.0f * v2 - ic2[ch];
            return modo == 0 ? v2 : x - ks * v1 - v2;
        }
    };
    //  efectos#frz: fundido en coseno; el lineal deja una esquina en cada punta.
    static float cosenoDe (float t) noexcept
    { return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, t)); }
    //  efectos#frz: acorta el bucle hasta donde su final se parece mas a su principio; asi la costura no tiene bache.
    static int frzCostura (const std::array<std::vector<float>, 2>& v, int largo, int cruce, int chans, float fs) noexcept
    {
        const int rango = juce::jmin (largo / 4, (int) (0.012f * fs));
        const int n = juce::jmin (cruce, 256);
        int mejor = largo;
        double pico = -2.0;
        for (int L = largo; L >= largo - rango && L - cruce > n; --L)
        {
            double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
            for (int ch = 0; ch < chans; ++ch)
            {
                const float* a = v[(size_t) ch].data();
                const float* b = a + (L - cruce);
                for (int j = 0; j < n; ++j) { xy += (double) a[j] * b[j]; xx += (double) a[j] * a[j]; yy += (double) b[j] * b[j]; }
            }
            const double r = xy / std::sqrt (xx * yy);
            if (r > pico + 1.0e-6) { pico = r; mejor = L; }
        }
        return mejor;
    }
    static float gDe (float hz, double fs) noexcept
    { return std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, 0.45f * (float) fs, hz) / (float) fs); }
    std::array<std::array<PadSvf, 2>, kNumPads> padFiltState {};
    std::array<std::atomic<bool>,  kNumPads> padMute {};
    std::array<std::atomic<bool>,  kNumPads> padSolo {};
    std::atomic<bool> soloActive { false };   // cached: is anything soloed
    void refreshSolo() noexcept
    {
        bool any = false;
        for (auto& s : padSolo) any = any || s.load (std::memory_order_relaxed);
        soloActive.store (any, std::memory_order_relaxed);
    }

    // Sequencer.
    std::atomic<bool>   playing { false };
    std::atomic<float>  bpm { 120.0f };   // float: lock-free on 32-bit ARM too
    //  ONE BIT PER PAD, PER STEP - and there are sixty-four pads now, so the
    //  word that holds them is sixty-four bits wide. It was a uint16, which is
    //  exactly why banks could not simply be added: the mask WAS the sixteen.
    //  std::atomic<uint64_t> is lock-free on every architecture this ships to.
    std::array<std::array<std::atomic<std::uint64_t>, kNumSteps>, kNumPatterns> patternBank {};
    std::atomic<int>    playStep { -1 };
    std::atomic<float>  stepPhase { 0.0f };   // 0..1 within the current step
    std::atomic<std::uint64_t> triggeredMask { 0 };   // pads triggered, read by UI
    std::array<std::atomic<float>, (size_t) kNumPads> padPos {};   // read head, 0..1, -1 = silent
    std::array<std::atomic<bool>,  (size_t) kNumPads> padSelfCut {};   // retrigger cuts its own tail
    double stepAccum = 0.0;      // audio-thread only
    int    currentStep = 0;      // audio-thread only
    bool   wasPlaying = false;   // audio-thread only

    // Pattern chain.
    std::array<std::atomic<int>, kNumPatterns> patternLength {};   // steps, kMinPatLen..kMaxPatLen
    std::atomic<int> editPattern { 0 };                        // bank the UI is editing
    std::array<std::atomic<int>, kMaxChain> chainSlots {};
    std::atomic<int> chainLength { 0 };
    std::atomic<int> playingPattern { 0 };                     // bank actually sounding, for UI
    int chainPos = 0;            // audio-thread only

    // Piano roll: per-(pattern, step, pad) semitone offset from the pad's own pitch.
    std::array<std::array<std::array<std::atomic<std::int8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepNote {};
    //  LAS TRES NOTAS DE MAS, para que un paso pueda ser un ACORDE.
    //
    //  stepNote guarda UNA nota por paso y por pad, que es todo lo que hace
    //  falta para percusion afinada. Para tocar un instrumento -acordes,
    //  melodias, arpegios- hace falta que un mismo pad suene varias veces a la
    //  vez en el mismo paso, y eso no cabe en un solo semitono.
    //
    //  Se guardan APARTE y no se cambia stepNote: la nota raiz sigue donde
    //  estaba, asi que todo lo que ya lee y escribe patrones -el fichero de
    //  proyecto, el secuenciador, la ficha PASO- sigue funcionando sin tocarlo
    //  y un patron viejo vuelve exactamente igual. Tres extras empaquetadas en
    //  un entero: un byte por nota y un bit por nota que dice si esta puesta,
    //  porque el cero es un semitono valido y no puede significar "ninguna".
    //
    //  UN UINT64 Y NO UN UINT32. Con 32 bits cabian tres extras -tres bytes
    //  mas tres bits de presencia, 27 de 32- y ese, y no una decision, era el
    //  tope de cuatro notas por paso del que llego la queja. Con 64 caben
    //  siete: siete bytes en los bits 0..55 y la presencia en los 56..62, 63
    //  de 64. Cuesta 256 KB de tabla en vez de 128, que es lo que vale poder
    //  escribir un acorde de ocho notas; el comentario anterior decia que "no
    //  hay dedos para escribirlas en una rejilla de telefono" y el telefono
    //  contesto que si los hay.
    //
    //  Y TIENE QUE SER SIN CERROJO: el hilo de audio lee esta celda una vez
    //  por paso. En arm64 -la unica arquitectura que compila el APK- un
    //  atomic<uint64_t> es una instruccion; el static_assert esta para que si
    //  algun dia se vuelve a compilar para 32 bits la compilacion pare aqui y
    //  no la descubra un xrun.
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free,
                   "stepChord lo lee el hilo de audio: un atomic con cerrojo dentro lo rompe");
    std::array<std::array<std::array<std::atomic<std::uint64_t>, kNumPads>, kNumSteps>, kNumPatterns> stepChord {};
    //  El empujon de cada paso. Ver setStepNudge. Cero es "en su sitio", que
    //  es lo que dice un patron escrito antes de que esto existiera.
    std::array<std::array<std::array<std::atomic<std::int8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepNudge {};
    std::array<std::array<std::array<std::atomic<std::uint8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepMarcas {};   // LS3
    //  El largo de cada paso, en cuartos de paso. Ver setStepLen y kLenMax:
    //  uint16 desde que el techo es un patron entero (768) y no 63.
    static_assert (std::atomic<std::uint16_t>::is_always_lock_free,
                   "stepLen lo lee el hilo de audio: un atomic con cerrojo dentro lo rompe");
    std::array<std::array<std::array<std::atomic<std::uint16_t>, kNumPads>, kNumSteps>, kNumPatterns> stepLen {};
    //  El bloqueo del corte, en porcentaje del recorrido. Ver setStepLock. Se
    //  inicializa a CERO y no a -1, que es lo que vale un patron viejo, asi
    //  que el cero tiene que significar "sin bloqueo" y no "20 Hz": se guarda
    //  desplazado un uno - 0 es ninguno, 1..101 es 0..100 %.
    std::array<std::array<std::array<std::atomic<std::int8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepLock {};
    //  Los otros cuatro bloqueos, empaquetados. Ver setStepPLock: un byte por
    //  bloqueo, cero es "este paso no toca eso", que es lo que vale un patron
    //  escrito antes de que esto existiera.
    std::array<std::array<std::array<std::atomic<std::uint32_t>, kNumPads>, kNumSteps>, kNumPatterns> stepPLock {};

    //  What a step DOES, beyond which pads it fires.
    //
    //  A pattern that can only say "this pad, this step" plays like a typewriter:
    //  every hit identical, every hit on the grid. These are the two things
    //  that turn a grid into a performance, and they are per pad and per step
    //  because that is the only place they mean anything.
    //
    //    stepVel   how hard, 1..127, 127 = as loud as the pad is set to.
    //    stepRoll  how MANY, 1..8 evenly spaced inside the step. A roll is not
    //              a shorter step - the grid does not get finer - it is one
    //              step that speaks more than once.
    std::array<std::array<std::array<std::atomic<std::uint8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepVel {};
    std::array<std::array<std::array<std::atomic<std::uint8_t>, kNumPads>, kNumSteps>, kNumPatterns> stepRoll {};

    //  SWING. 0.5 is straight; above it the odd sixteenths are pushed late by
    //  that fraction of a step. It is the difference between a machine playing
    //  a pattern and somebody playing it.
    std::atomic<float> swing { 0.5f };
    std::atomic<int> pulsosCompas { 4 };
    int patronSonando = -1;      // hilo de audio: el patron que rueda; el elegido entra en la barra (patron#compas)

    //  Hits waiting to speak inside the current step. Swing moves a hit off the
    //  boundary and a roll puts several between boundaries, so a step is no
    //  longer a single instant and the render loop has to be able to stop
    //  between them.
    //  `corta` distingue la nota RAIZ de las del acorde: la raiz corta la cola
    //  del pad como siempre, y las que la acompanan no, o se matarian entre
    //  ellas antes de sonar. Ver triggerPad.
    struct PendingHit { int countdown; int pad; int semis; float vel; bool corta = true; int gate = -1;
                        std::uint32_t plock = 0; bool glide = false; int cierre = 0; };
    //  DIMENSIONADA A LOS SESENTA Y CUATRO PADS, no a los dieciseis de antes.
    //
    //  Eran 96 huecos "para los dieciseis pads", y hay 64: un paso con los 64
    //  puestos y redoble de 2 pide 128, y 24 pads con acorde de cuatro ya son
    //  96. Lo que sobraba desaparecia SESGADO hacia los pads altos -el bucle va
    //  0->63- y sin que nadie lo contara. Un tope que se supera en silencio no
    //  protege, esconde.
    //
    //  El peor caso de verdad son 64 pads x (1 raiz + 3 del acorde) x 2 golpes
    //  de redoble = 512. Son 512 x 28 bytes = 14 KB de miembro, que en un
    //  motor que ya reserva megabytes de buffers no se nota. Y lo que aun asi
    //  no quepa se cuenta en droppedCommands, que es donde la interfaz ya mira
    //  lo que se pierde.
    static constexpr int kMaxPending = 512;
    std::array<PendingHit, kMaxPending> pending {};
    int numPending = 0;
    //  LO QUE YA SONO ANTES DE SU RAYA (secuenciador#5). Un paso con empujon
    //  negativo se anota en el borde del paso ANTERIOR, que es el unico sitio
    //  desde el que se puede llegar pronto; aqui queda quien ya fue, para que su
    //  propio borde no lo repita.
    struct Adelanto { int bank = -1, paso = -1; std::uint64_t pads = 0; };
    std::array<Adelanto, 64> adelantos {}, adelantosAhora {};
    int numAdelantos = 0, numAdelantosAhora = 0;
    //  LO QUE EL DEDO ACABA DE TOCAR con REC, en un paso que aun no ha sonado.
    //  La clave lleva el pad dentro -un golpe cada vez basta: dos dedos del
    //  mismo milisegundo van a la segunda casilla-.
    std::array<std::atomic<int>, 8> tocados { -1, -1, -1, -1, -1, -1, -1, -1 };
    int pasosRodados = 0;      // bordes de paso desde PLAY
    std::array<std::atomic<std::uint8_t>, kNumPads> padArp {};   // LS5
    struct ArpVivo { int quedan = 0, pos = 0, n = 0, div = 1, gate = 32, modo = 0, semilla = 0;
                     float vel = 1.0f; std::uint32_t plock = 0; std::int64_t desde = -1;
                     std::int8_t notas[(kExtraNotes + 1) * kArpOctMax] {}; };
    std::array<ArpVivo, kNumPads> arpVivo {};   // solo hilo de audio
    std::array<int, kNumPads> ultimaNota {};    // LS6 la raiz que sono la ultima vez en cada pad; -999 ninguna
    std::int64_t pasosDados = 0;

    // Song / playlist.
    std::atomic<bool> songMode { false };
    std::atomic<int> songBars { 8 };      // how many bars the song is long
    std::array<std::atomic<bool>, kSongLanes> songLaneMute {};   // ver setSongLaneMute
    //  Los bloques: la tabla que suena, la que espera y las que hay que
    //  soltar, por el mismo camino que los clips. Y UNA COPIA DEL HILO DE
    //  MENSAJES (`bloquesCara`), que es lo que leen `lengthInSteps`,
    //  `hasContentToRender` y `copyStateFrom`: preguntarle al puntero que
    //  adopta el audio desde otro hilo seria leer memoria que puede estar
    //  retirandose.
    TablaBloques*               bloques          = nullptr;   // solo el hilo de audio
    std::atomic<TablaBloques*>  pendingBloques   { nullptr };
    TablaQueueDe<TablaBloques>  bloquesRetiradas;
    std::atomic<int>            bloquesVivos     { 0 };
    TablaBloques                bloquesCara;
    std::atomic<bool>           marcadoresEnVivo { true };   // LS4
    std::atomic<bool>           pausaMarcador    { false };
    int                         reanudaEn = -1;              // solo el hilo de audio
    int  aplicaMarcadores (int previo, int paso, int total, int pc, bool& pausa, bool soloMira = false) noexcept;
    int  pasosTocados (int fin, int pc) const noexcept;
    //  LS2 copia de mensajes de la ultima tabla de clips, para el rebote.
    TablaClips                  clipsCara;
    mutable juce::SpinLock      clipsCaraLock;
    std::array<std::atomic<int>, kSongLanes> ultimoDisparo {};   // ver getUltimoDisparo
    //  El tramo en bucle, en COMPASES y medio abierto: [A, B). A >= B es
    //  apagado, que es lo que vale un proyecto que no lo conocia.
    std::atomic<int> songLoopA { 0 }, songLoopB { 0 };
    std::atomic<int> songBar  { -1 };     // live playhead bar, for the UI
    //  Ya no hay «que patron lleva cada carril»: cada paso recorre la tabla
    //  de bloques y dispara lo que caiga en el. Doscientos cincuenta y seis
    //  comparaciones por paso, que a 1/48 de pulso y 200 BPM son 160 por
    //  segundo: nada, y a cambio un bloque puede empezar en cualquier paso.
    int  songStep = 0;                    // absolute step within the song

    //  EL METRONOMO Y LA CUENTA ATRAS.
    //
    //  No habia ninguno, y sin ellos grabar al arreglo no se puede hacer: una
    //  toma que entra a ojo entra corrida, y una que empieza en el instante en
    //  que se pulsa no empieza en el compas.
    //
    //  Todo POD y del hilo de audio salvo los dos atomicos, que es lo que el
    //  contrato de este fichero exige: ni reservas, ni cerrojos, ni E/S.
    std::atomic<bool> clickOn { false };
    //  Pasos que faltan de cuenta atras. Mientras sea > 0 el clic suena y la
    //  cancion NO avanza; al llegar a cero arranca el transporte.
    //
    //  EN PASOS Y NO EN MILISEGUNDOS, que es la trampa que este fichero ya se
    //  ha comido tres veces con los ticks: un compas son dieciseis pasos pase
    //  lo que pase, y cuantos milisegundos sean lo decide el tempo.
    std::atomic<int>  cuentaPasos { 0 };
    float clickEnv   = 0.0f;      // solo hilo de audio
    float clickPhase = 0.0f;
    float clickHz    = 0.0f;
    int   clicPaso   = 0;         // pasos desde que el transporte arranco
    //  EL ARRANQUE ESPERA AL BORDE DE COMPAS. Ver el primer disparo del
    //  transporte: `if (currentStep < 0) fireStep()` corre una vez por BLOQUE
    //  mientras no haya sonado el primer paso, asi que sin esto la cancion
    //  arrancaria en el bloque siguiente a que la cuenta acabe -hasta 5500
    //  muestras antes del compas- en vez de en la linea de compas.
    bool  arranqueEnBorde = false;
    //  GRABAR AL ARREGLO: la toma empieza cuando acaba la cuenta atras, y eso
    //  lo decide el hilo de AUDIO. Hacerlo desde el temporizador de la cara le
    //  metería el latido del hilo de mensajes -60 ms- justo en el instante que
    //  decide si la toma entra a tiempo, en la app cuyo argumento entero es la
    //  latencia.
    std::atomic<bool> grabarTrasCuenta { false };
    std::atomic<int>  compasGrabado { -1 };

    // Latency probe. The click is emitted a moment AFTER the stream starts,
    // so the measurement is of a settled stream rather than of its first
    // fumbling blocks.
    std::atomic<bool> probeArm { false };
    std::atomic<bool> probing  { false };
    int probeCounter = 0;            // audio-thread only
    int probeClickAt = 0;
    int probeLength  = 0;

    // Recording.
    std::atomic<bool> recording { false };
    //  Ver prepareToPlay y renderNextBlock (Tribunal 2026-09, 1.1 y 1.2).
    std::atomic<bool> recienPreparado { false };
    std::atomic<int>  bloquesGrandes  { 0 };
    std::atomic<int>  golpesViejos    { 0 };
    std::atomic<bool> recordFromMaster { false };
    std::atomic<int>  recordPos { 0 };
    std::atomic<bool> escribiendoToma { false };   // estabilidad#9
    juce::AudioBuffer<float> recordBuffer;   // allocated in prepareToPlay, never in the callback
    std::array<float, kPicosMax> picos {};   // tomas#onda: los escribe solo el hilo de audio
    std::atomic<int> picosN { 0 };
    float picoParcial = 0.0f;                // audio-thread only
    int picoCuenta = 0, picoSalto = kPicoHop; // PP2 audio-thread only
    void apuntaPicos (int desde, int hasta) noexcept;
    int    recordChannels = 1;               // how many of the input channels we keep
    double recordSeconds  = 60.0;
    bool   recordAllowStereo = true;
    int recordSlot = 0;

    //  EL REBOTE EN VIVO: lo que suena, escrito a un fichero mientras suena.
    //
    //  Ver `vivoArma`. Un anillo y no un buffer del largo de la cancion, que es
    //  la misma leccion que ya obligo al rebote offline a escribir por bloques:
    //  `recordBuffer` mide de 20 a 120 s segun la gama del aparato y una
    //  cancion larga son 128, asi que aqui no cabe. Con un anillo la memoria es
    //  constante y el hilo de audio no reserva ni escribe en disco: empuja y
    //  sigue.
    //
    //  Un solo productor -el hilo de audio- y un solo consumidor -el hilo que
    //  escribe-, que es el contrato de todo lo demas en esta casa.
    juce::AbstractFifo vivoFifo { 1 };
    juce::AudioBuffer<float> vivoRing;
    std::atomic<bool> vivoOn { false };
    std::atomic<int>  vivoPerdidas { 0 };

    //  MONITORIZACION DIRECTA: lo que entra por el micro, saliendo por los
    //  cascos. Ver `setMonitor`. El buffer se reserva en prepareToPlay y nunca
    //  en el callback, como el de grabacion, y no existe en el motor del
    //  rebote -que no tiene entrada y no monitoriza nada-.
    std::atomic<float> monitorTarget { 0.0f };
    juce::AudioBuffer<float> monitorBuf;
    int   monitorInChans = 0;        // cuantos canales trae de verdad la entrada
    float smMonitor = 0.0f;          // solo el hilo de audio

    //  ESTADO MUERTO, QUITADO. `fxType`, `fxCutoff` y sus dos setters no
    //  tenian un solo llamante en toda la app: se copiaban de un motor a otro
    //  en `copyStateFrom` y ya. Son de cuando el FLT era un corte y un tipo, y
    //  el barrido bidireccional -`fltSweep`, que si se usa- los sustituyo. Con
    //  ellos se van `smCutoff`, `smFxMix`, `smCrMix` y `smRvMix`, que solo se
    //  asignaban ahi, y `fxDry`, que reservaba 2 x maxBlock de memoria y no lo
    //  leia nadie. Un parametro que se copia y no se usa se lee como si
    //  hiciera algo, y el dia que alguien lo mueva no pasara nada.
    //  ==================================================================
    //  LOS PARAMETROS DE TODOS LOS EFECTOS, EN UNA TABLA.
    //
    //  Estaban en diecinueve atomicos con nombre propio repartidos por esta
    //  cabecera, mas dos arrays de cuatro para la dinamica, y de ahi salian
    //  TRES sitios que hay que escribir a mano por cada tipo nuevo — y los
    //  tres fallan en SILENCIO, que es lo que los hace caros:
    //
    //    · `fxMixNow[kNumFx]` (seccion 5b) era una lista literal de once
    //      cargas atomicas: el tipo que falte se inicializa a 0.0f, o sea
    //      MUDO, sin un aviso del compilador.
    //    · `setFxParam` era un `switch (fx * 3 + par)` con TREINTA Y TRES
    //      casos escritos uno a uno — sesenta y tres con veintiun tipos — y
    //      el que falte cae en el `default`, o sea un mando que se mueve y no
    //      hace nada.
    //    · `copyStateFrom` copiaba VEINTIDOS pares de atomicos a mano, y su
    //      propio comentario dice que eso ya se olvido tres veces. El sintoma
    //      es que el rebote no suena como la escucha, y solo se descubre
    //      cuando ya lo has mandado.
    //
    //  Con la tabla, los tres son un bucle. El indice es el MISMO que usan
    //  `fxDefs` en la cara y `setFxParam (fx, par)` aqui, asi que no hay una
    //  segunda numeracion que mantener.
    //
    //  Y POR CANAL, que es la otra mitad de que un inserto sea de UN canal:
    //  su ESTADO se replica en `Inserto` y sus PARAMETROS aqui. Un corte de
    //  filtro compartido por los dieciseis seria la misma ventana al mismo
    //  aparato por la puerta de los mandos en vez de por la del estado.
    //
    //  Los CINCO ENVIOS no: una linea de retardo es de todos, asi que su fila
    //  vive en el canal cero y los quince restantes no se leen nunca. Quien
    //  escribe esa regla UNA vez es `fxParamDe`, y nadie mas indexa `fxP`.
    //  CUATRO Y NO TRES. El cuarto es el ENGANCHE del modulador -cero libre en
    //  Hz, mayor que cero la division del compas- y va aqui y no en una tabla
    //  aparte por lo que cuenta el parrafo de arriba: `fxP` existe justo para
    //  que un parametro de efecto tenga UN sitio. Una tabla paralela que el
    //  fichero de proyecto, la automatizacion y la cara tuviesen que aprender
    //  por separado es la deuda que este array salda. Son 2.9 KB.
    std::array<std::array<std::array<std::atomic<float>, kNumParFx>, kNumFx>, kNumCanales> fxP;

    //  LA PUERTA UNICA. `sustituye` decide si el canal cuenta: escrito en cada
    //  sitio de lectura serian cincuenta copias de la misma condicion y la que
    //  se quedara vieja seria un delay por canal que no existe.
    //  Y FUERA DE RANGO, UN SUMIDERO: `canalDeParam` protegia el canal pero el
    //  tipo y el parametro se indexaban tal cual, y GCC lo avisaba en pasoMod
    //  (subindice 30 sobre 30). Leer de fuera del array en el hilo de audio es
    //  comportamiento indefinido; leer cero de un sitio fijo no.
    static bool fxParamValido (int f, int par) noexcept
    {
        return f >= 0 && f < kNumFx && par >= 0 && par < kNumParFx;
    }
    std::atomic<float>& fxParamDe (int c, int f, int par) noexcept
    {
        static std::atomic<float> sumidero { 0.0f };
        if (! fxParamValido (f, par)) { jassertfalse; return sumidero; }
        return fxP[(size_t) canalDeParam (c, f)][(size_t) f][(size_t) par];
    }
    const std::atomic<float>& fxParamDe (int c, int f, int par) const noexcept
    {
        static const std::atomic<float> sumidero { 0.0f };
        if (! fxParamValido (f, par)) { jassertfalse; return sumidero; }
        return fxP[(size_t) canalDeParam (c, f)][(size_t) f][(size_t) par];
    }

    //  LOS CUATRO QUE ERAN DE LA MESA -DLY, REV, AMB y PNG- YA NO VIVEN AQUI.
    //  Eran una instancia para las treinta y dos tiras, con sus mandos atados
    //  a la fila del canal cero por diez referencias, y desde la Tanda 30 son
    //  de cada canal: su linea, su sala y sus suavizados estan en `Inserto`,
    //  y sus mandos se leen con `P (f, par)` como los de cualquier otro tipo.
    //  Una referencia no sabe de canal, asi que dejar una seria una puerta
    //  trasera al canal cero — que es exactamente el fallo que se quita.
    // ISO wet/dry, so the low-pass can be blended rather than only replacing.

    // HPF: its OWN filter, not the ISO one switched to high-pass. Two objects
    // cost a few hundred bytes and buy a band-pass you can sweep from both
    // ends — one shared filter would have made them mutually exclusive.

    // Drive tone: a one-pole low-pass after the tanh, because saturation
    // without somewhere for the harmonics to go is just harsh.

    // Crush: bit depth and sample-and-hold rate, the two halves of lo-fi.


    //  EL EQ DE CINCO BANDAS. Es un INSERTO -fxSustituye- y no un envio: lo que
    //  un pad manda aqui deja de ir por el camino seco, porque ecualizar la
    //  copia y dejar el original sonando al lado no ecualiza nada.

    //  LOS DOS ANILLOS DEL ANALIZADOR, que son lo que la cara dibuja detras de
    //  la curva: lo que ENTRA al EQ dice DONDE hay que tocar y lo que SALE
    //  confirma que la correccion hizo lo que querias. Copiados de `scope` y
    //  `copyScope`, que es la pieza que esta casa ya tiene para esto.
    //
    //  Se escriben SOLO con el bus vivo. Con el EQ sin envios no se escribe
    //  nada y el analizador cae a su suelo en vez de congelarse, que es la
    //  diferencia entre «no pasa nada por aqui» y «esto esta roto».
    //  LA FAMILIA DE DINAMICA: cuatro tipos y UNA sola pieza con cuatro
    //  configuraciones (`Source/Dinamica.h`). Cada uno tiene su propio estado
    //  -su envolvente y su ganancia suavizada- porque son cuatro buses que
    //  pueden estar abiertos a la vez, y compartir el detector haria que la
    //  puerta se cerrase cuando el limitador pegase.
    //  Sus parametros viven en `fxP` como los de cualquier otro tipo: un
    //  array de cuatro indexado por MODO era una segunda numeracion al lado
    //  de la de `fxDefs`, y traducir entre las dos es de donde salen los
    //  cruces. `dynIdx` hace la unica traduccion que queda.
    static constexpr int dynIdx (int d) noexcept { return kFxCmp + d; }
    //  Lo que esta bajando cada uno, para la casilla de lectura de CTRL 3. Lo
    //  escribe el hilo de audio y lo lee la cara: un float atomico, que es lo
    //  mismo que ya hacen `vuL` y los demas medidores.

    //  LA FAMILIA DE MODULACION: cuatro tipos y UNA pieza (`Source/Lfo.h`).
    //  Un LFO por tipo y no uno compartido, por lo mismo que la dinamica tiene
    //  cuatro detectores: son cuatro buses que pueden estar abiertos a la vez
    //  y compartir la fase haria que el coro latiera al ritmo del temblor.
    //  TRES Y NO CUATRO. TRM es el unico de la familia que SUSTITUYE, asi que
    //  su LFO vive en `Inserto` -uno por canal- y aqui se quedan los tres que
    //  SUMAN. Dejar el hueco de TRM sin escribir habria sido estado muerto, que
    //  es lo que este fichero ya llama por su nombre con `fxType` y `fxDry`.
    //  Y AHORA UNA SOLA FASE PARA TODOS, DERIVADA Y NO ACUMULADA.
    //
    //  Llego del telefono: «que el chorus, el phaser y el flanger puedan
    //  funcionar a diferentes velocidades, pero sincronizados». Lo ingenuo es
    //  un `Lfo` por canal y por tipo —noventa y seis acumuladores—, y eso es
    //  exactamente el fallo que `Lfo.h` ya tiene escrito para el ancho del
    //  coro: «con un LFO por canal las dos fases se separan con el tiempo,
    //  acumulan su propio error y arrancan donde les toque». A lo ancho de la
    //  mesa pasa lo mismo y peor, porque son treinta y dos.
    //
    //  Asi que no se acumula: se CALCULA. Un solo reloj y una relacion por
    //  canal, `fase = frac (reloj x relacion)`. Dos velocidades distintas
    //  siguen siendo dos funciones del mismo reloj, asi que cruzan el cero
    //  juntas en la muestra uno y en la del minuto cuarenta — que es lo que
    //  «sincronizados» quiere decir.
    //
    //  EN `double` Y SIN ENVOLVER. En `float`, a la hora de rodaje el producto
    //  `t x 40 Hz` vale 144000 y ahi la resolucion de un `float` es 0.0078, o
    //  sea que la fase saldria a escalones. Un `double` lleva los segundos con
    //  precision de nanosegundo durante años, y envolver el reloj para
    //  ahorrarlo romperia justo la propiedad por la que existe.
    double relojSeg = 0.0;      // audio thread only: segundos desde prepareToPlay
    double relojPaso = 0.0;     // audio thread only: negras desde que arranco el transporte

    //  LA FASE DE UN MODULADOR Y SU PASO, EN UNA SOLA PUERTA.
    //
    //  Devuelve por donde va la fase AL EMPEZAR ESTE BLOQUE y cuanto avanza por
    //  muestra, y la etapa la recorre como recorria la de `Lfo`. La diferencia
    //  es que se RE-ANCLA al reloj en cada bloque en vez de acumular para
    //  siempre: dentro de un bloque son 512 muestras de deriva -nada- y entre
    //  bloques es exacta, asi que dos canales a velocidades distintas siguen
    //  siendo dos funciones del mismo reloj.
    //
    //  El cuarto parametro de `fxP` es el ENGANCHE: cero es libre y el mando
    //  dice Hz; mayor que cero es la division del compas y entonces la fase sale
    //  de la posicion musical, asi que 1/4 y 1/16 caen juntos en cada negra.
    struct FaseMod { float fase; float paso; };

    //  efectos#fase: cuanto se corre la fase libre para que cambiar la velocidad no la haga saltar.
    struct Deriva { double hz = -1.0, corrida = 0.0; float div = -1.0f; double salto = 0.0, desde = 0.0, ultima = 0.0, tUlt = 0.0, pmUlt = 0.0; };
    mutable std::array<std::array<Deriva, kNumFx>, kNumCanales> derivaMod {};

    FaseMod pasoMod (int canal, int fx) const noexcept
    {
        const float div = fxParamDe (canal, fx, 3).load (std::memory_order_relaxed);
        double ciclos = 0.0, porMuestra = 0.0;
        auto& dv = derivaMod[(size_t) juce::jlimit (0, kNumCanales - 1, canal)][(size_t) juce::jlimit (0, kNumFx - 1, fx)];

        if (div > 0.5f)
        {
            //  AL TEMPO. `div` es el denominador: 4 son negras, 16 semicorcheas.
            //  Una vuelta del LFO por figura, o sea `4/div` vueltas por negra.
            const double vueltasPorNegra = 4.0 / (double) div;
            ciclos     = relojPaso * vueltasPorNegra;
            porMuestra = vueltasPorNegra / juce::jmax (1.0, negrasPorMuestraInv());
        }
        else
        {
            const double hz = (double) juce::jlimit (0.0f, 40.0f,
                                 fxParamDe (canal, fx, 0).load (std::memory_order_relaxed));
            //  efectos#fase: `reloj x hz` salta de fase en cuanto cambia hz; se corre lo justo para seguir donde iba.
            if (dv.hz >= 0.0 && ! juce::exactlyEqual (dv.hz, hz))
                dv.corrida += relojSeg * (dv.hz - hz);
            dv.hz      = hz;
            ciclos     = relojSeg * hz + dv.corrida;
            porMuestra = hz / juce::jmax (8000.0, systemSampleRate);
        }
        //  efectos#fase: al cambiar de figura o de libre a tempo la fase salta; se arranca donde iba y se llega a la rejilla en ~0.3 s.
        if (dv.div >= 0.0f && ! juce::exactlyEqual (dv.div, div))
        {
            double d = dv.ultima + (relojSeg - dv.tUlt) * juce::jmax (8000.0, systemSampleRate) * dv.pmUlt
                         - (ciclos - std::floor (ciclos));
            d -= std::round (d);
            dv.salto = d; dv.desde = relojSeg;
        }
        dv.div = div;
        if (! juce::exactlyEqual (dv.salto, 0.0))
        {
            const double k = std::exp (-(relojSeg - dv.desde) / 0.3);
            if (k < 1.0e-4) dv.salto = 0.0;
            else { ciclos += dv.salto * k; porMuestra -= dv.salto * k / (0.3 * juce::jmax (8000.0, systemSampleRate)); }
        }
        const double fase = ciclos - std::floor (ciclos);
        dv.ultima = fase; dv.tUlt = relojSeg; dv.pmUlt = porMuestra;
        return { (float) fase, (float) porMuestra };
    }

    //  efectos#tempo: con enganche, el eco cae en la figura; si no cabe en la linea, en la mitad, que sigue en la rejilla.
    float retardoDe (int canal, int fx, double maxMuestras) const noexcept
    {
        const float div = fxParamDe (canal, fx, 3).load (std::memory_order_relaxed);
        if (div <= 0.5f)
            return (float) (fxParamDe (canal, fx, 0).load (std::memory_order_relaxed) * systemSampleRate / 1000.0);
        double s = (double) div * 0.25 * negrasPorMuestraInv();
        while (s > maxMuestras && s > 2.0) s *= 0.5;
        return (float) s;
    }

    //  Muestras por negra, que es lo que convierte el paso musical en paso por
    //  muestra. Se deriva de `samplesPerStepNow` y no se vuelve a escribir la
    //  cuenta del tempo, que ya vive alli.
    //
    //  Y EL FACTOR ES `1 / stepBeats` Y NO UN CUATRO. El cuatro decia
    //  «un paso es 1/16 de compas», que es la misma suposicion que costo el
    //  compas de la cancion: con el paso guardado afinado a 1/48 de pulso,
    //  esto devolvia doce veces menos de lo que debe y el reloj sincronizado
    //  de los efectos corria doce veces mas rapido. `stepBeats` esta acotado
    //  por `setStepBeats` a 0.02 como minimo, asi que la division no explota.
    double negrasPorMuestraInv() const noexcept
    {
        const double b = juce::jmax (0.02, (double) stepBeats.load (std::memory_order_relaxed));
        return samplesPerStepNow() / b;
    }

    //  Y LA FASE QUE EL VISOR DIBUJA, del canal que la cara esta mirando. Antes
    //  eran tres acumuladores publicados; ahora es una funcion del reloj, asi
    //  que se publica el resultado y no el estado.
    static constexpr int modIdx (int m) noexcept { return kFxCho + m; }
    static constexpr int kNumModEnvio = 3;
    //  Cual de los cuatro es un tipo, o -1. La usan la etapa y `getLfoFase`.
    static constexpr int modDe (int f) noexcept
    { return (f >= kFxCho && f <= kFxTrm) ? f - kFxCho : -1; }

    //  LA FASE DE AHORA, para el punto de trabajo del visor. Es el hermano de
    //  `dynRed`, y por la misma razon: el eje de esta familia se mide en
    //  PERIODOS, asi que RATE no cabe en la curva -eso lo declara
    //  `FxVisor::mandosDe`- y donde se ve es en el punto viajando a la
    //  velocidad de verdad. La escribe el hilo de audio, la lee la cara.
    //  La fase que el visor dibuja, del canal que la cara mira. Sale del reloj
    //  por `pasoMod`, asi que esto publica un RESULTADO y no un estado: antes
    //  eran tres acumuladores y ahora son tres lecturas.
    std::array<std::array<std::atomic<float>, 3>, kNumCanales> modFase {};

    //  Las dos lineas de retardo de CHO y FLA. Del MISMO tipo que la de DLY
    //  -`Lagrange3rd`- porque un retardo que se barre y no interpola crepita, y
    //  este proyecto ya lo tiene medido: 5.9 dB de perdida con lineal contra
    //  0.7 con Lagrange de tercer orden. Cortas a proposito: 30 ms de coro y
    //  10 de flanger son los recorridos del sector, y reservar un segundo como
    //  DLY seria pagar 96000 muestras por canal para usar mil.
    //  Y ESTAS DOS SE MUDARON A `Inserto`, que es donde viven ahora: desde que
    //  CHO y FLA son de su canal, su linea de retardo tambien lo es. Ver
    //  `Inserto::choLine` y `Inserto::flaLine`, y la cuenta de lo que costo:
    //  11.3 KiB de coro y 3.8 de flanger por canal, o sea 468 KiB mas sobre los
    //  21.7 MiB que el motor ya reservaba — un 2.2 %.
    //
    //  EL TOPE DE LA REALIMENTACION DE FLA, medido y no elegido. A 0.95 el
    //  peine sale de 14.32 dB y el nivel MEDIO de la banda sube +5.13: eso es
    //  margen del master gastado por abrir un efecto, y el margen del master
    //  no es nuestro -es la misma regla que ya tiene HUMANIZAR con la fuerza y
    //  el tope de 0 dB del fader-.
    static constexpr float kFlaFbMax = 0.85f;
    //  Los cuatro allpass de PHA, uno por etapa y por canal. Estado de primer
    //  orden: una muestra cada uno.
    static constexpr int kPhaEtapas = 4;
    //  modulacion#: las tres constantes del color analogico. Ver `Inserto`.
    //  El acoplo en 70 Hz y la reconstruccion en 7 kHz son los de un BBD de
    //  los de siempre; el empuje de 1.9 es el que deja `caracter` en el orden
    //  de los otros aparatos del banco sin que el coro suene roto -medido-.
    static constexpr float kModHpHz   = 70.0f;
    static constexpr float kModLpHz   = 7000.0f;
    static constexpr float kModDrive  = 1.9f;
    //  UNA MUESTRA POR EL COLOR, y aqui y no copiada en las tres etapas: es la
    //  misma cuenta las tres veces y la diferencia -si lleva el paso bajo de
    //  reconstruccion- cabe en un booleano. `c` es cuanto color hay puesto, de
    //  cero -la cuenta limpia de siempre- a uno.
    //
    //  A nivel bajo `fastTanh(k x)/k` vale x, asi que esto NO es un filtro que
    //  se note con el coro flojo: lo que hace es que el mismo coro suene
    //  distinto cuando se le mete caña, que es la unica diferencia que hay
    //  entre un aparato y su formula.
    static float modColorea (float x, float c, float& zHp, float& zLp,
                             float aHp, float aLp, bool conLp) noexcept
    {
        zHp += aHp * (x - zHp);
        float v = x - zHp;                                       // el acoplo
        v = fastTanh (kModDrive * v) * (1.0f / kModDrive);        // el chip
        if (conLp) { zLp += aLp * (v - zLp); v = zLp; }           // la reconstruccion
        return x + c * (v - x);
    }

    //  LA FAMILIA DE CARACTER: RNG · PIT · WID · EXC · TRN · FRZ.
    //
    //  No comparten una pieza como los cuatro de modulacion — se agrupan por
    //  lo contrario, que es lo que hace que entren juntos: TRES son
    //  EXTRACCIONES de codigo que ya existia escrito dos veces o privado
    //  (`Estereo::ancho` salia de dos copias en linea de `Voice.h`, y
    //  `Dinamica::cruceEn` y `Dinamica::cruza` eran privadas) y tres se
    //  escriben de cero.
    //
    //  RNG: su oscilador es de AUDIO y por eso no es un `Lfo`. `Lfo::ponPaso`
    //  acota a 40 Hz A PROPOSITO -es lo que separa un temblor de un zumbido- y
    //  aqui el recorrido llega a 4 kHz. Lo que SI se reutiliza es la FORMA:
    //  `Lfo::valorEn` es la misma funcion que dibuja el visor, que es la razon
    //  por la que nacio estatica.

    //  PIT: una linea de retardo leida a otra velocidad, con DOS cabezas
    //  desfasadas medio grano y cruzadas. Una sola cabeza da un salto audible
    //  cada vez que da la vuelta -eso es un «glitch» y no un afinador-, y el
    //  cruce es lo que lo tapa. 16384 muestras son 341 ms a 48 kHz, o sea tres
    //  granos del mas largo.

    //  WID: el cruce que deja los graves en MONO. Sin el, abrir el ancho de
    //  una mezcla con bajo desplaza el bajo -que es lo unico que NO puede
    //  moverse: en un sistema grande el sub es mono por construccion-. Cuarto
    //  orden por lo mismo que el de-esser: es el unico cuyas dos mitades SUMAN
    //  planas, y con segundo orden la suma tiene un bache de 3 dB justo en el
    //  corte.

    //  EXC: el MISMO cruce, y el mismo argumento. Lo que se satura es la banda
    //  alta sola y se vuelve a sumar con la baja intacta: saturar la mezcla
    //  entera es DRV, que ya existe.

    //  TRN: dos seguidores de envolvente por canal —uno rapido y uno lento— y
    //  su DIFERENCIA es el transitorio. Enlazados como los de `Dinamica` y por
    //  lo mismo: con un detector por canal, el lado que pega baja y el otro se
    //  queda, o sea que la imagen estereo se mueve con cada golpe.

    //  FRZ: la ventana capturada y por donde va su lectura. Estereo y del
    //  largo del tope del mando -500 ms a 48 kHz son 24000- porque reservar
    //  aqui esta prohibido: se reserva en `prepareToPlay` y el mando solo
    //  mueve CUANTO se usa.

    //  El flanco de cada uno vive en `Inserto`, que es donde vive el estado
    //  que limpia. Aqui se queda solo la traduccion de tipo a indice.
    static constexpr int carDe (int f) noexcept
    { return (f >= kFxRng && f <= kFxFrz) ? f - kFxRng : -1; }

    //  LOS ANILLOS DEL EFECTO MIRADO. Eran del EQ y ahora son de quien la cara
    //  este enseñando: el analizador del EQ resulto ser un caso de la misma
    //  pregunta -«que esta pasando por este bus AHORA»- y tener dos capturas,
    //  una para el EQ y otra para los demas, habria sido la misma regla
    //  escrita dos veces. El nombre viejo decia lo que ya no es.
    static constexpr int kFxScope = 2048;   // potencia de dos
    std::array<float, kFxScope> mirPre {}, mirPost {};
    std::atomic<int> mirWrite { 0 };
    //  Bloques que el bus lleva vivo, a la baja. Un booleano se apagaria el
    //  primer bloque de silencio entre dos golpes y la mancha parpadearia.
    std::atomic<int> mirHot { 0 };
    std::atomic<int> mirado { -1 };

    // ------------------------------------------------------------------
    //  Sends. Each effect is a bus with its own input, and every pad decides
    //  how much of itself goes into each one. That is what makes an effect
    //  belong to a channel rather than to the whole instrument, and it is
    //  also what makes cutting one behave the way it does on hardware: the
    //  SEND closes, the RETURN stays open, so whatever was already inside a
    //  delay or a reverb rings out instead of being amputated.
    //
    //  The four tone effects also take the pad OFF the dry path by the same
    //  amount they take it on to theirs — a filter you can hear around is
    //  not a filter. Delay and reverb add on top, as sends do.
    // ------------------------------------------------------------------
    //  El EQ es el septimo y es de los que RESTAN SECO: un ecualizador es un
    //  inserto. Mandar una copia al EQ y dejar el original sonando al lado da
    //  la suma de los dos, o sea la mitad de la correccion y con fase de
    //  regalo - que es literalmente lo que hace un filtro peine.
    //  Y SE LLAMA POR LO QUE HACE. Se llamo `fxIsTone` mientras los que
    //  restaban seco eran los cuatro «de tono» -filtro, paso alto, saturacion,
    //  reduccion-; desde el EQ y la familia de dinamica son NUEVE de once, o
    //  sea que el nombre describia una coincidencia de aquel dia y no la
    //  regla. Un campo que ya no significa lo que dice su nombre manda a
    //  buscar, que es lo mismo que costo renombrar `uiIntervalMs` a `relojMs`.
    //  Y LOS CUATRO DE MODULACION: CHO, FLA y PHA SUMAN; TRM SUSTITUYE. El
    //  peine de un flanger y las muescas de un phaser salen de sumar la copia
    //  procesada con la seca, asi que restarle el seco al pad deja un vibrato
    //  y un allpass puro -que no suenan a nada-. Un temblor es al reves: la
    //  suma de una senal y su version modulada no tiembla, porque lo que el
    //  LFO quita de una lo tiene la otra. Lo mide `Tests/rack.py`
    //  comprobacion 1, comparando lo que la fila del rack DICE contra lo que
    //  el motor hace.
    static constexpr bool fxSustituye[kNumFx] = { true, true, true, false, true, false, true,
                                                  true, true, true, true,
                                                  false, false, false, true,
                                                  //  Los seis de caracter: los seis
                                                  //  SUSTITUYEN. Un ancho, un
                                                  //  excitador o un moldeador de
                                                  //  transitorios que deja el original
                                                  //  al lado no hace nada -la suma
                                                  //  devuelve lo que habia-, y un
                                                  //  congelador con el seco encima es
                                                  //  el seco. RNG igual: la suma de la
                                                  //  señal y su producto por una
                                                  //  portadora deja la fundamental
                                                  //  intacta, que es justo lo que un
                                                  //  ring mod existe para quitar.
                                                  true, true, true, true, true, true,
                                                  //  Y LOS DOS NUEVOS, los dos
                                                  //  INSERTOS. Un wah que deja el
                                                  //  original al lado no barre nada
                                                  //  -la suma devuelve la banda que
                                                  //  el filtro quito- y un octavador
                                                  //  con el seco encima es el seco
                                                  //  con una octava de adorno: lo que
                                                  //  decide cuanto original queda es
                                                  //  el MIX, que es para lo que esta.
                                                  true, true,
                                                  //  Y AMB SUMA, como DLY y REV: lo que
                                                  //  vuelve son las reflexiones y nada
                                                  //  mas. El directo ya llego al master
                                                  //  por su camino, y mandarlo otra vez
                                                  //  por aqui seria el mismo peine que
                                                  //  el comentario de la reverb explica.
                                                  false,
                                                  //  Y LOS SEIS NUEVOS. Cinco SUSTITUYEN
                                                  //  -una vocal, un pliegue, una bocina, un
                                                  //  bombeo y un trozo repetido con el
                                                  //  original al lado no hacen ninguna de
                                                  //  las cinco cosas- y PNG suma, porque es
                                                  //  un eco y los ecos son envios.
                                                  true, true, true, false, true, true,
                                                  //  analogico#: los tres SUSTITUYEN; el seco
                                                  //  al lado de una valvula o una cinta es la
                                                  //  mitad de la calidez. Decide el MIX.
                                                  true, true, true,
                                                  //  sampling#: los seis SUSTITUYEN; GLU a medias es la compresion en paralelo.
                                                  true, true, true, true, true, true };
    //  Y NO SE PUEDE QUEDAR CORTA EN SILENCIO. Una lista de inicializacion de
    //  agregado rellena con `false` lo que no se nombre, asi que un tipo nuevo
    //  al que se le olvide su fila aqui entraria como ENVIO —sumando encima en
    //  vez de sustituir— sin un aviso de nadie. Es lo mas barato que puede
    //  costar una regla escrita dos veces, y es lo que ya hace `MidiIo` con
    //  `kMaxPads`.
    static_assert (sizeof (fxSustituye) / sizeof (fxSustituye[0]) == kNumFx,
                   "fxSustituye tiene que tener una fila por tipo");
    static_assert (sizeof (kFxDef) / sizeof (kFxDef[0]) == kNumFx,
                   "kFxDef tiene que tener una fila por tipo");

    //  ============================================================
    //  Y LA OTRA PREGUNTA, QUE NO ES LA MISMA
    //  ============================================================
    //
    //  `fxSustituye` contestaba DOS cosas a la vez y por eso no se podia tener
    //  un coro por canal:
    //
    //    1. ¿SUSTITUYE O SUMA? — el `dry *= (1 - g)` del reparto.
    //    2. ¿UNO POR CANAL O UNO PARA LA MESA? — `busDe`, `insIdx` y el
    //       colapso al canal cero de `fxParamDe`.
    //
    //  Un coro contesta SUMA a la primera y POR CANAL a la segunda, y llego del
    //  telefono: «que el chorus, el phaser y el flanger puedan funcionar a
    //  diferentes velocidades, pero sincronizados». Con una sola tabla eso no se
    //  puede escribir: volverlos insertos les cambiaria el SONIDO —ver el
    //  parrafo de arriba, el peine y las muescas salen de sumar— y dejarlos como
    //  estaban les niega el canal.
    //
    //  Asi que la primera pregunta se queda en `fxSustituye` y la segunda vive
    //  aqui.
    //
    //  Y DESDE LA TANDA 30 CONTESTA «POR CANAL» PARA LOS TREINTA. DLY, REV, AMB
    //  y PNG eran de la mesa entera -se pidio asi: «que el reverb y el delay
    //  fuese el mismo, para que todo este en el mismo espacio»- y con dos
    //  canales usandolos eso resulto ser un solo aparato con dos tapas. Llego
    //  del telefono con el caso exacto: «si yo hago un envio al Canal 10 que
    //  tiene reverb, que ahi recojo el Skank y suena con reverb, a su vez tengo
    //  en el Canal 4 otro reverb que suena con la caja, cuando yo desactivo el
    //  del canal 10, se desactiva el otro, se cambia el otro». Era literal:
    //  `canalDeParam` colapsaba su fila y su luz al canal cero, asi que apagar
    //  la del 10 escribia la MEZCLA de todos. Como en una mesa, cada tira tiene
    //  ahora su reverb, y un canal que hace de retorno es una tira mas.
    //
    //  La tabla se QUEDA aunque diga lo mismo en las treinta filas, porque es
    //  el unico interruptor que dice si un tipo tiene una instancia por canal:
    //  la rotura a proposito de `Tests/canales.py` es poner una fila a `false`,
    //  y el dia que alguien quiera un retorno compartido de verdad es aqui.
    static constexpr bool fxPorCanal[kNumFx] = { true, true, true, true, true, true, true,
                                                 true, true, true, true,
                                                 true, true, true, true,
                                                 true, true, true, true, true, true,
                                                 true, true,
                                                 true,
                                                 true, true, true, true, true, true,
                                                 true, true, true,   // analogico#
                                                 true, true, true, true, true, true };   // sampling#
    static_assert (sizeof (fxPorCanal) / sizeof (fxPorCanal[0]) == kNumFx,
                   "fxPorCanal tiene que tener una fila por tipo");

    //  ============================================================
    //  Y LOS CUATRO QUE SE PORTAN COMO UN ENVIO, DENTRO DE SU TIRA
    //  ============================================================
    //
    //  Que DLY, REV, AMB y PNG sean de su canal no los vuelve insertos en
    //  serie, y la diferencia se oye: con los dos en la misma tira, en serie
    //  la reverb se come las repeticiones del delay —`REV(x + DLY(x))`— y lo
    //  que un proyecto guardado sonaba era `x + DLY(x) + REV(x)`, dos
    //  envios en PARALELO sacados del mismo punto. Asi que estos cuatro:
    //
    //    · van al FINAL de la cadena, que es de donde la mesa sacaba su copia
    //      -«la reverb oye el canal ya ecualizado»- y lo que ya decia la
    //      cabecera: «Reverb, last in the chain»;
    //    · toman TODOS la misma entrada, la salida de los insertos;
    //    · y devuelven solo lo HUMEDO, escalado por su mezcla y por el envio
    //      del canal, directo al master. El seco pasa una vez.
    //
    //  Con eso la suma de treinta y dos reverbs iguales es la reverb de la
    //  suma -la FDN es lineal y no modula-, o sea que un proyecto de ayer
    //  suena igual con un aparato por canal. Lo mide `Tests/StressTest.cpp`.
    static constexpr bool fxEsEnvio[kNumFx] = { false, false, false, true, false, true, false,
                                                false, false, false, false,
                                                false, false, false, false,
                                                false, false, false, false, false, false,
                                                false, false,
                                                true,
                                                false, false, false, true, false, false,
                                                false, false, false,   // analogico#
                                                false, false, false, false, false, false };   // sampling#
    static_assert (sizeof (fxEsEnvio) / sizeof (fxEsEnvio[0]) == kNumFx,
                   "fxEsEnvio tiene que tener una fila por tipo");

    //  Y LA RELACION ENTRE LAS DOS, VIGILADA POR EL COMPILADOR: un inserto no
    //  puede NO ser de su canal. Su estado en el motor es uno —un filtro, un
    //  compresor, un congelador—, asi que dos canales con el mismo inserto
    //  compartido serian dos ventanas al mismo aparato con dos interruptores que
    //  se contradicen. Al reves si se puede, y son justo los tres de arriba.
    static constexpr bool insertoImplicaCanal() noexcept
    {
        for (int f = 0; f < kNumFx; ++f)
            if (fxSustituye[f] && ! fxPorCanal[f]) return false;
        return true;
    }
    //  El `static_assert` vive fuera de la clase, al lado del de `kNumIns` y
    //  por lo mismo: aqui dentro la clase esta incompleta y no se puede llamar.

    //  ============================================================
    //  EL INDICE DEL BUS: CADA TIPO, UNO POR CANAL
    //  ============================================================
    //
    //  El titulo decia «un inserto es de un canal, un envio es de todos», y la
    //  segunda mitad es la que cayo en la Tanda 30: ver `fxPorCanal`. Lo de
    //  abajo es como se llego a la primera y se deja por eso.
    //
    //  Llego del telefono: «hay un error cuando colocas en diferentes canales
    //  ciertos efectos como un ecualizador, solo es posible que funcione y sea
    //  colocado en un canal solo». Era exacto, y no era de la cara: `fxBus`
    //  tenia UN buffer por TIPO, asi que poner el EQ en el canal 4 se lo
    //  quitaba al 0 sin decir nada.
    //
    //  EL REPARTO NO SE INVENTA: sale de `fxSustituye`, que es la unica linea
    //  que separa las dos familias y la que `Tests/rack.py` ya mide. Los
    //  DIECISEIS insertos se replican -su estado es uno solo, asi que dos
    //  canales con el mismo inserto serian dos ventanas al mismo aparato- y
    //  los CINCO envios se quedan globales, que es lo que un envio significa:
    //  una linea de retardo existe para que varias fuentes entren en la misma
    //  cola, y restringir el DLY a un canal es exactamente lo contrario.
    //
    //  Y `kIns` se DERIVA de `fxSustituye` y no se escribe: una lista literal
    //  aqui seria la tercera copia de la misma regla, y este fichero ya lleva
    //  tres fallos en silencio de esa clase -`fxIsTone`, `fxMixNow` y el
    //  `switch` de `setFxParam`-.
    //  El numero va a mano y lo VIGILA EL COMPILADOR, que es lo mas barato que
    //  puede costar una regla derivada: `contarInsertos()` recorre
    //  `fxSustituye` y el `static_assert` de debajo de la clase los contrasta.
    //  Aqui dentro no se puede llamar -la clase todavia esta incompleta en el
    //  punto en el que haria falta el valor- y ahi fuera si.
    static constexpr int kNumIns = 32;   // analogico#: + GEQ, PRE y CIN; sampling#: + 6
    static constexpr int contarInsertos() noexcept
    {
        int n = 0;
        for (int f = 0; f < kNumFx; ++f) if (fxSustituye[f]) ++n;
        return n;
    }

    //  Cual de los `kNumIns` es este tipo, o -1 si es un envio.
    static constexpr int insIdx (int f) noexcept
    {
        if (f < 0 || f >= kNumFx || ! fxSustituye[f]) return -1;
        int n = 0;
        for (int i = 0; i < f; ++i) if (fxSustituye[i]) ++n;
        return n;
    }

    //  Y LO MISMO PARA LA OTRA PREGUNTA, que es la que indexa los buses desde
    //  que CHO, FLA y PHA son de su canal. `kNumIns` sigue contando los que
    //  RESTAN SECO —lo publica el banco y lo usa el reparto— y esto cuenta los
    //  que tienen UNO POR CANAL. Eran el mismo numero y ya no lo son: 18 y 21.
    static constexpr int kNumPorCanal = 39;   // analogico#, sampling#
    static constexpr int contarPorCanal() noexcept
    {
        int n = 0;
        for (int f = 0; f < kNumFx; ++f) if (fxPorCanal[f]) ++n;
        return n;
    }

    //  rendimiento#1: tabla en vez de contar en cada llamada del render.
    static constexpr std::array<int, kNumFx> kCanalIdx = []
    {
        std::array<int, kNumFx> t {};
        int n = 0;
        for (int f = 0; f < kNumFx; ++f) t[(size_t) f] = fxPorCanal[f] ? n++ : -1;
        return t;
    }();

    static constexpr int canalIdx (int f) noexcept
    {
        return (f < 0 || f >= kNumFx) ? -1 : kCanalIdx[(size_t) f];
    }

    //  EL ORDEN DE LAS ETAPAS SE QUEDA INTACTO, y ese es el argumento fuerte y
    //  no la memoria. Los primeros `kNumFx` huecos siguen indexados POR TIPO
    //  -o sea `busDe (c, f) == f` para los cinco envios- y los insertos se
    //  apilan detras. Reordenar a canal-mayor tumbaria la fila de control BIT A
    //  BIT por construccion: hoy `returnBus` acumula en orden de etapa, y con
    //  canal-mayor los cinco envios volverian DESPUES de los dieciseis canales.
    //  La suma en coma flotante no es asociativa, asi que saldria rojo sin que
    //  nadie mueva un mando y no habria forma de distinguir «reordene la suma»
    //  de «rompi un inserto». Con este orden, `live` es falso en los quince
    //  canales vacios y la secuencia de `out.addFrom` es identica muestra a
    //  muestra.
    //  Y AQUI MANDA `fxPorCanal` Y NO `fxSustituye`, que es el cambio: quien
    //  decide si hay un bus por canal es «¿de quien es este aparato?» y no
    //  «¿resta seco?». Los tres de modulacion suman y tienen el suyo.
    static constexpr int kNumBuses = kNumFx + kNumPorCanal * kNumCanales;

    //  codigo#22: renderNextBlock por fases; esto es lo que se pasan, en la pila del bloque
    bool porFases = false;
    juce::int64 tFase[kFases] = {};
    int nFase[kFases] = {};

    struct Mezcla
    {
        std::uint32_t canalFed = 0;   // cpu#vela: los canales a los que les entra algo este bloque
        juce::AudioBuffer<float>* out = nullptr;
        int startSample = 0, numSamples = 0, busChans = 0;
        float kSend = 0.0f;
        float sendGain[kNumPads][kNumFx];
        float dryGain[kNumPads];
        float canGain[kNumPads];
        float canPan[kNumPads], canAnc[kNumPads];
        bool  busFed[kNumBuses] = {};
        int   canalDePad[kNumPads] = {};
        bool  padSplit[kNumPads];
        std::uint64_t sendMask = 0, filtMask = 0;
        int   miraCan = -1;
        float picoCan = 0.0f;
        bool  miraMesa = false;
        float picoPad[kNumPads];
    };
    void faseGanancias (Mezcla& mz) noexcept;
    void renderVoices (Mezcla& mz, int s, int nn) noexcept;
    void faseEventos() noexcept;
    void faseSecuenciador (Mezcla& mz) noexcept;
    void faseBuses (Mezcla& mz) noexcept;
    void faseMonitor (Mezcla& mz) noexcept;
    void faseLimitador (Mezcla& mz) noexcept;
    void faseBombeoYVivo (Mezcla& mz) noexcept;
    void faseToma (Mezcla& mz) noexcept;
    void faseNivelMaster (Mezcla& mz) noexcept;
    void faseSonda (Mezcla& mz) noexcept;
    void faseOsciloscopio (Mezcla& mz) noexcept;
    void faseTono (Mezcla& mz) noexcept;
    void faseCabezales() noexcept;
    void faseVu (Mezcla& mz) noexcept;

    //  ============================================================
    //  LA CADENA DE UN CANAL: QUIEN VA DESPUES DE QUIEN
    //  ============================================================
    //
    //  Las seis ranuras NO eran una cadena. Cada etapa tomaba una copia del PAD
    //  y volvia al master por su cuenta -`returnBus` hacia un `out.addFrom`-, o
    //  sea que EQ en la ranura 1 y CMP en la 2, los dos al 100 %, daban
    //  `EQ(pad) + CMP(pad)` cuando lo que un inserto significa es
    //  `CMP(EQ(pad))`. Con UN efecto es identico y por eso no se veia; con dos
    //  son seis dB de mas y la correccion a medias.
    //
    //  Llego del telefono dicho con todas las letras: «meto un EQ y los sonidos
    //  que llegan a ese canal pasan primero por ese EQ».
    //
    //  Que un tipo esta EN la cadena de un canal lo dice `canalSend` —es lo que
    //  `ponEnRanura` sube al maximo al poner un efecto— asi que no hay tabla
    //  nueva: la pertenencia ya estaba escrita y solo faltaba leerla en orden.
    //
    //  EL ORDEN ES EL CANONICO DE LAS ETAPAS y no el de las ranuras. Los
    //  veintitres cuerpos estan escritos en linea y en orden fijo dentro de
    //  `renderNextBlock`; ejecutarlos en el orden en el que la persona arrastra
    //  pide sacarlos a funciones, y eso es otra tanda. Se dice en vez de fingir
    //  que la lista ya manda.
    //
    //  Y LOS CUATRO DE `fxEsEnvio` VAN DETRAS DE TODOS, que es donde el cuerpo
    //  de sus etapas esta escrito -al final del bucle de canal- y de donde la
    //  mesa sacaba su copia. El orden de esta funcion y el del codigo tienen
    //  que ser EL MISMO: un eslabon que le pasa su salida a otro cuya etapa ya
    //  corrio este bloque la deja en un bus que nadie procesa, y el canal se
    //  queda mudo. Por eso son dos pasadas y no una tabla: primero los
    //  insertos por indice, despues los cuatro por indice.
 public:
    //  cpu#cadena: publicas para que el banco pueda comparar la tabla con el
    //  recorrido. Son de lectura; `recalculaCadenas` solo escribe la tabla.
    bool enCadena (int canal, int f) const noexcept
    {
        return fxPorCanal[f] && canalSend[(size_t) canal][(size_t) f]
                                   .load (std::memory_order_relaxed) > 0.0f;
    }

    //  cpu#cadena: EL ORDEN DE LA CADENA, RESUELTO UNA VEZ POR BLOQUE.
    //
    //  `siguienteFxDe` recorre los treinta y nueve tipos leyendo un atomico por
    //  tipo, y se llamaba una vez por PAD (el reparto de envios) y otra por
    //  ESLABON VIVO: con los 39 en los 16 canales son 624 recorridos de 39, o
    //  sea veinticuatro mil lecturas atomicas por bloque para contestar
    //  dieciseis listas que no cambian dentro del bloque.
    //
    //  Dos tablas por canal, con la MISMA regla que la funcion lenta (primero
    //  los insertos por indice y luego los envios por indice), y una barrida
    //  hacia atras de 39 para llenarlas. La funcion lenta se queda: es la que
    //  define el orden y la que llena esto.
    void recalculaCadenas() noexcept
    {
        for (int c = 0; c < kNumCanales; ++c)
        {
            auto& tIns = cadenaIns[(size_t) c];
            auto& tEnv = cadenaEnv[(size_t) c];
            int sigIns = -1, sigEnv = -1;
            for (int f = kNumFx - 1; f >= 0; --f)
            {
                tIns[(size_t) f] = (std::int8_t) sigIns;
                tEnv[(size_t) f] = (std::int8_t) sigEnv;
                if (enCadena (c, f)) { if (fxEsEnvio[f]) sigEnv = f; else sigIns = f; }
            }
            cadenaIns0[(size_t) c] = (std::int8_t) sigIns;
            cadenaEnv0[(size_t) c] = (std::int8_t) sigEnv;
        }
    }

    //  Lo mismo que `siguienteFxDe` leyendo las tablas. Vale para cualquier
    //  tipo, este en la cadena o no -un bus que suena de cola con el envio ya
    //  cerrado pregunta por un tipo que ya no es eslabon-.
    int sigCadena (int canal, int fx) const noexcept
    {
        const int c = (canal < 0 || canal >= kNumCanales) ? 0 : canal;
        if (fx >= 0 && fx < kNumFx && fxEsEnvio[fx]) return (int) cadenaEnv[(size_t) c][(size_t) fx];
        //  Y el segundo barrido de la funcion lenta empieza en CERO cuando el
        //  tipo no es un envio: tras el ultimo inserto va el PRIMER envio del
        //  canal, no el primero despues de ese indice.
        const int i = fx < 0 ? (int) cadenaIns0[(size_t) c]
                             : (int) cadenaIns[(size_t) c][(size_t) juce::jmin (fx, kNumFx - 1)];
        return i >= 0 ? i : (int) cadenaEnv0[(size_t) c];
    }

    int primerFxDe (int canal) const noexcept { return siguienteFxDe (canal, -1); }

    int siguienteFxDe (int canal, int fx) const noexcept
    {
        const bool desdeEnvio = fx >= 0 && fx < kNumFx && fxEsEnvio[fx];
        if (! desdeEnvio)
            for (int f = fx + 1; f < kNumFx; ++f)
                if (! fxEsEnvio[f] && enCadena (canal, f)) return f;
        for (int f = desdeEnvio ? fx + 1 : 0; f < kNumFx; ++f)
            if (fxEsEnvio[f] && enCadena (canal, f)) return f;
        return -1;
    }

 private:
    //  cpu#cadena: el siguiente inserto y el siguiente envio de cada canal.
    std::array<std::array<std::int8_t, kNumFx>, kNumCanales> cadenaIns {}, cadenaEnv {};
    std::array<std::int8_t, kNumCanales> cadenaIns0 {}, cadenaEnv0 {};

    static constexpr int busDe (int canal, int fx) noexcept
    {
        const int i = canalIdx (fx);
        if (i < 0) return fx;                       // un tipo sin canal: uno para todos
        const int c = (canal < 0 || canal >= kNumCanales) ? 0 : canal;
        return kNumFx + i * kNumCanales + c;
    }

    //  ============================================================
    //  EL ESTADO DE LOS DIECISEIS INSERTOS, EN UNA PIEZA
    //  ============================================================
    //
    //  Un inserto es de UN canal, asi que su estado se replica dieciseis
    //  veces. Estaba suelto por la cabecera -un filtro aqui, dos flotantes de
    //  suavizado alla, una ventana de congelador mas abajo- y multiplicarlo a
    //  mano por dieciseis multiplica por dieciseis la probabilidad de que a
    //  uno se le olvide su `prepare`, su `reset` o su cebado. Es el mismo
    //  argumento que ya vale para `copyStateFrom`, cuyo propio comentario dice
    //  que ese sitio ya se olvido tres veces.
    //
    //  Aqui decia que los ENVIOS no entraban -«su linea de retardo, su
    //  reverb y sus LFO se quedan en la clase»- y desde la Tanda 30 entran los
    //  treinta: ver `fxPorCanal` y el bloque de la mesa al final del struct.
    //
    //  Y tampoco los PARAMETROS: `fxP` es lo que la persona mueve y lo que se
    //  guarda; esto es lo que el hilo de audio se lleva de un bloque al
    //  siguiente.
    struct Inserto
    {
        //  FLT: el filtro del barrido bidireccional, paso bajo y paso alto en serie.
        SvfSuave fltLp, fltHp;
        SvfSuave fltLp2, fltHp2;      // efectos#tipos: la segunda etapa de 24 dB (p4)
        float fltW24 = -1.0f;
        float smSweep = 0.0f;        // el barrido, suavizado como el resto
        float smReso  = 0.707f;
        float fltA    = 0.0f;        // efectos#flt: cuanto filtro y cuanto seco
        float fltWl   = -1.0f;       // efectos#flt: cuanto pesa el paso bajo frente al alto

        //  HPF: su PROPIO filtro y no el de FLT conmutado, que es lo que hace
        //  que se pueda barrer una banda desde los dos extremos.
        SvfSuave hpFilter;
        float smHpFreq = 200.0f, smHpReso = 0.707f, smHpMix = 0.0f;

        //  DRV: la saturacion y el paso bajo que va detras, porque saturar sin
        //  sitio donde poner los armonicos es solo aspereza.
        float smDrive   = 0.0f;
        float smDrvTone = 20000.0f, smDrvMix = 0.0f;
        float drvLp[2] { 0.0f, 0.0f };
        float wahG = -1.0f, frmG = -1.0f;   // efectos#nivel
        bool  drvWasActive = false;   // flanco de reactivacion: ver seccion 5b/3
        int   drvTipo = 0, drvTipoViejo = 0;   // efectos#tipos: el tipo puesto y el que se va fundiendo
        float drvFunde = 1.0f, drvDc[2] {}, drvDcX[2] {};

        //  Y EL SOBREMUESTREO DE LA SATURACION, uno por canal. Ver `Sobre2x.h`:
        //  la sonda de pliegue midio DRV a tope en **-19.8 dB** de contenido no
        //  armonico contra un suelo de -55.8, o sea treinta y seis decibelios de
        //  alias metidos por evaluar un `tanh` a 1x. El paso bajo que va detras
        //  no lo evita: llega tarde, cuando lo que estaba por encima de Nyquist
        //  ya se doblo hacia dentro y quedo indistinguible de la señal.
        //  calidad#: en que carril va cada saturacion de este canal. Ver carril1x.
        bool drv1x = false, fld1x = false, clp1x = false, pre1x = false, cin1x = false;
        Sobre2x::Estado drvOs[2];

        //  BIT: la retencion y la fase del diezmado.
        float crHold[2] { 0.0f, 0.0f };
        float crPhase = 0.0f;
        bool  crWasActive = false;

        //  EQ: el de cinco bandas. Es el efecto de la queja que abrio esta
        //  tanda -«solo es posible que funcione en un canal»- y ahora hay uno
        //  por canal.
        Eq5 eqFx;

        //  analogico#: los tres de la septima familia, uno por canal.
        Analogico::Geq7    geqFx;
        Analogico::Valvula preFx;
        Analogico::Cinta   cinFx;
        bool geqWasActive = false, preWasActive = false, cinWasActive = false;
        float geqSalida = -1.0f;
        //  sampling#: los seis, uno por canal. La cinta de STP se reserva en prepareToPlay.
        Sampling::Sampler    smpFx;
        Sampling::Clipper    clpFx;
        Sampling::Vinilo     vinFx;
        Sampling::Bus        gluFx;
        Sampling::Multibanda ottFx;
        Sampling::Freno      stpFx;
        bool smpWasActive = false, clpWasActive = false, vinWasActive = false,
             gluWasActive = false, ottWasActive = false, stpWasActive = false;

        //  LA FAMILIA DE DINAMICA: CMP, GTE, DSS y LIM, una pieza con cuatro
        //  configuraciones. `dynIdx` hace la unica traduccion que queda.
        std::array<Dinamica, 4> dyn;
        //  Lo que esta bajando cada uno, para la casilla de lectura de CTRL 3.
        std::array<std::atomic<float>, 4> dynRed { { { 0.0f }, { 0.0f }, { 0.0f }, { 0.0f } } };

        //  LOS CUATRO DE MODULACION, Y AHORA LOS CUATRO AQUI.
        //
        //  La familia estaba partida 3/1: TRM vivia aqui porque SUSTITUYE y los
        //  otros tres se quedaban en la clase porque SUMAN. Eran dos preguntas
        //  contestadas por una tabla —ver `fxPorCanal`— y la que decidia esto
        //  era la equivocada: lo que manda para tener un aparato propio no es si
        //  resta seco, es de quien es. Los cuatro son de su canal.
        //
        //  Y NINGUNO TRAE SU LFO. La fase sale del reloj de la clase
        //  (`relojSeg`, `relojPaso`) por una relacion, asi que lo unico que se
        //  guarda por canal es lo que el efecto ARRASTRA de un bloque al otro:
        //  su linea, su suavizado y si estaba encendido. Cuatro acumuladores de
        //  fase por canal serian ciento veintiocho fases separandose.
        float smTrmProf = 0.0f;
        bool  trmWasActive = false;
        int   trmForma = 0, trmFormaVieja = 0;   // efectos#tipos: la forma puesta y la que se va fundiendo
        float trmFunde = 1.0f;
        std::atomic<float> trmFase { 0.0f };

        //  CHO y FLA: sus lineas de retardo, del MISMO tipo que la de DLY
        //  -`Lagrange3rd`- porque un retardo que se barre y no interpola
        //  crepita, y este proyecto ya lo tiene medido: 5.9 dB de perdida con
        //  lineal contra 0.7 con Lagrange de tercer orden. Cortas a proposito:
        //  30 ms de coro y 10 de flanger son los recorridos del sector, y
        //  reservar un segundo como DLY seria pagar 96000 muestras por canal
        //  para usar mil.
        LineaLagrange choLine { 4096 };   // rendimiento#1
        LineaLagrange flaLine { 2048 };   // rendimiento#1
        float smChoProf = 0.0f, smFlaFb = 0.0f, smPhaProf = 0.0f;
        float smChoCen = -1.0f, smChoRec = 0.0f, smFlaCen = -1.0f, smFlaRec = 0.0f;
        std::array<bool, 3> modWasActive {};
        float phaZ[2][kPhaEtapas] {};
        float flaFbZ[2] {};

        //  modulacion#: EL COLOR ANALOGICO DE LOS TRES, y su memoria.
        //
        //  Tres cosas que hace un BBD -el chip de los coros y flangers de
        //  verdad- y que juntas SON su sonido:
        //    · el condensador de acoplo le quita los graves (`kModHpHz`);
        //    · el chip tiene unos setenta decibelios de margen, asi que satura
        //      SUAVE y la mugre crece con el nivel, que es lo que la columna
        //      `caracter` mide y lo que estos tres no tenian;
        //    · el reloj va a el doble de la banda, asi que el filtro de
        //      reconstruccion deja la cola en siete kilohercios (`kModLpHz`).
        //  En PHA no hay linea ni reloj, asi que lleva las dos primeras: sus
        //  OTAs ensucian y su acoplo quita graves, pero un phaser es de banda
        //  entera y un paso bajo ahi seria un filtro que nadie pidio.
        //
        //  `modColor` es el TIPO deslizado -0 digital, 1 analogico-, y desliza
        //  por la misma razon que `dlyCinta`: cambiar de tipo con sonido dentro
        //  es un salto, y un tipo que tarda veinte milisegundos en entrar no se
        //  oye llegar.
        float modColor[3] {};
        float modHp[3][2] {}, modLp[3][2] {};

        //  RNG: su oscilador es de AUDIO -llega a 4 kHz- y por eso no es un
        //  `Lfo`, que acota a 40 Hz a proposito.
        float rngFase = 0.0f, smRngAnillo = 0.0f;

        //  PIT: la linea que se lee a otra velocidad, con sus dos cabezas.
        LineaLagrange pitLine { 16384 };   // rendimiento#1
        float pitFase = 0.0f, smPitSemis = 0.0f, smPitGran = -1.0f, pitOff[2] {};

        //  WID y EXC: el MISMO cruce Linkwitz-Riley, uno para dejar los graves
        //  en mono y otro para saturar solo la banda alta.
        Dinamica::Svf widAlta[2][2], widBaja[2][2];
        float smWidAncho = 0.0f;
        Dinamica::Svf excAlta[2][2], excBaja[2][2];
        float smExcFuerza = 0.0f;
        float excGrave[2] = {}, excEnv[2] = {};   // exc#armonicos: lo que queda bajo el cruce, y la envolvente

        //  TRN: los dos seguidores de envolvente, uno rapido y uno lento.
        float trnRapido = 0.0f, trnLento = 0.0f;
        float smTrnAtaque = 0.0f, smTrnCaida = 0.0f;

        //  FRZ: la ventana capturada y por donde va su lectura.
        std::array<std::vector<float>, 2> frzVent;
        int   frzEscritas = 0, frzLargo = 0;
        float frzLee = 0.0f;
        bool  frzLlena = false, frzOyo = false, frzPrimera = true;
        int   frzEspera = 0, frzCruce = 0, frzVuelta = 0;
        float smFrzSuave = 0.0f;

        //  EL FLANCO de los seis de caracter, para limpiar su estado al volver
        //  a abrirse: sin el, un efecto que se reabre suena con la cola de la
        //  vez anterior. Es lo mismo que `modWasActive` y por lo mismo.
        std::array<bool, 6> carWasActive {};

        //  WAH: la banda resonante y el seguidor que la mueve. El seguidor es
        //  UNO y no dos -enlazado sobre el maximo de los dos canales- por lo
        //  mismo que la deteccion de `Dinamica`: con uno por canal, el lado que
        //  pega abre su filtro y el otro no, y el barrido se oye desplazandose.
        Dinamica::Svf wahSt[2];
        //  LOS DOS CORTES DE SALIDA de la tanda 32 (p6 GRAVES y p7 AGUDOS),
        //  uno por tipo y por lado: 30 x 2 x 2 x 2 x 8 bytes = 1.9 KB por
        //  canal. Y el paso bajo de la realimentacion de DLY y PNG, un polo.
        Dinamica::Svf retGrave[kNumFx][2], retAgudo[kNumFx][2];
        float retGrMix[kNumFx] {}, retAgMix[kNumFx] {}, retGrHz[kNumFx] {}, retAgHz[kNumFx] {};   //  efectos#corte: fundido de entrada y salida de cada corte
        float dlyTonoZ[2] = { 0.0f, 0.0f }, pngTonoZ[2] = { 0.0f, 0.0f };
        float dlyCinta = 0.0f, dlyAnal = 0.0f, dlyWow = 0.0f, dlyColC[2] {}, dlyColA[2] {}, dlyColH[2] {};   // efectos#tipos: pesos de CINTA y ANALOGICO, fase del vaiven
        float wahEnv = 0.0f;
        float smWahSens = 0.0f, smWahBase = 400.0f, smWahQ = -1.0f;   //  efectos#corte: la Q de golpe chasqueaba al cambiar de preset
        bool  wahWasActive = false;
        //  Donde esta la banda AHORA, para la capa viva del visor.
        std::atomic<float> wahHz { 400.0f };

        //  OCT: el biestable, los dos seguidores y el bloqueo de continua. Uno
        //  solo, no dos: la entrada del octavador es la suma MONO.
        OctEstado oct;
        float smOctArriba = 0.0f, smOctAbajo = 0.0f;
        bool  octWasActive = false;

        //  FRM: las dos bandas de la vocal. Dos SVF por canal, uno por
        //  formante, con el mismo `Dinamica::Svf` que usan WAH y el cruce de
        //  WID: una banda mas es un filtro mas, no una pieza nueva.
        Dinamica::Svf frmUno[2], frmDos[2];
        Dinamica::Cruce frmUlt[2] {};   bool frmC0 = false;   // efectos#frm
        float smFrmVocal = 0.0f, smFrmReso = 1.20f;
        bool  frmWasActive = false;

        //  FLD: el plegador y el paso bajo que va detras, por la misma razon
        //  que DRV lo lleva -plegar sin sitio donde poner los armonicos es solo
        //  aspereza- y con el mismo polo de un solo coeficiente.
        float smFldPliegue = 0.0f, smFldTono = 20000.0f;
        float fldLp[2] { 0.0f, 0.0f };
        bool  fldWasActive = false;

        //  Lo mismo que DRV y PEOR medido: **-12.8 dB**, que es el mas sucio de
        //  los treinta. Tiene sentido que lo sea - un plegador tiene esquinas y
        //  una esquina es ancho de banda infinito, mientras que el `tanh` de DRV
        //  al menos es suave -.
        Sobre2x::Estado fldOs[2];

        //  ROT: el cruce de la bocina y el tambor. El MISMO Linkwitz-Riley que
        //  ya usan WID y EXC, que es la tercera vez que sirve.
        Dinamica::Svf rotAlta[2][2], rotBaja[2][2];
        float smRotProf = 0.0f;
        bool  rotWasActive = false;
        //  Por donde va la bocina, para la capa viva del visor.
        std::atomic<float> rotFase { 0.0f };

        //  DUC: no guarda ni un filtro. La curva del bombeo es una funcion de
        //  la FASE, y la fase sale del reloj por `pasoMod` como la de los
        //  cuatro de modulacion, asi que lo unico que se arrastra es el
        //  suavizado del mando y lo que el visor lee.
        float smDucProf = 0.0f;
        bool  ducWasActive = false;
        std::atomic<float> ducGan { 1.0f };

        //  REP: el trozo capturado y por donde va su lectura. Es la misma forma
        //  que `frzVent` y a proposito: los dos guardan una ventana y la
        //  repiten. Lo que los separa es QUIEN decide cuando se captura -aqui
        //  el reloj, alli el dedo- y por eso no se comparte el buffer: dos
        //  efectos en la misma ranura no pueden ser, pero en dos ranuras
        //  distintas del mismo canal si.
        std::array<std::vector<float>, 2> repVent;
        int   repLargo = 0, repEscritas = 0;
        float repLee = 0.0f;
        float smRepCantidad = 0.0f;
        bool  repWasActive = false;
        float repFaseAnt = 0.0f;
        //  La cola de la vuelta: lo que el trozo iba a seguir sonando cuando
        //  el reloj vuelve a cero, apartado antes de que la grabacion nueva
        //  lo pise, y fundido con lo vivo. Y si en la muestra anterior se
        //  estaba repitiendo, que es lo que decide si hay cola que apartar.
        std::array<std::array<float, kRepCola>, 2> repCola {};
        int   repColaN = 0, repColaI = 0;
        bool  repRepite = false;
        bool  repTrunca = false;   // efectos#rep: la vuelta no cupo y el trozo es su principio

        //  ============================================================
        //  Y LA MESA DE LA TIRA: DLY, REV, AMB y PNG
        //  ============================================================
        //
        //  Vivian en la clase, UNO para las treinta y dos tiras. Ver
        //  `fxPorCanal`: la queja fue apagar la reverb del canal 10 y que se
        //  callara la del 4.
        //
        //  Y ESTOS SI PESAN, que es lo que los separa de todo lo de arriba: una
        //  linea de un segundo en estereo son 375 KiB a 48 kHz. Los treinta y
        //  dos canales con los cuatro reservados serian unos 28 MiB en una app
        //  cuya gama baja tiene 64 de techo. Asi que NO se reservan en
        //  `prepareToPlay`: los reserva `reservaMesa` el dia que un canal
        //  enciende uno de los cuatro, fuera del hilo de audio, y el hilo de
        //  audio no los toca hasta que `mesaLista` lo publica. Un canal que
        //  nunca los usa no paga nada.
        //
        //  NACEN SIN MEMORIA: el constructor de `DelayLine` con cero muestras y
        //  sin canales no reserva nada, y la FDN tampoco hasta su `prepare`.

        //  LAGRANGE, NO LINEAL, PORQUE HAY REALIMENTACION.
        //
        //  Interpolar linealmente un retardo fraccionario no es aproximar: es un
        //  paso bajo cuya frecuencia de corte depende de la PARTE FRACCIONARIA
        //  del retardo. Con una sola pasada eso se perdona; aqui la linea se
        //  realimenta hasta 0.95, asi que el error se COMPONE en cada repeticion.
        //  Medido en el banco -8 kHz, 1600.5 muestras de retardo y 0.9 de
        //  realimentacion-: la octava repeticion salia 5.9 dB por debajo de lo
        //  que la realimentacion sola predice. Con Lagrange, 0.7 dB.
        LineaLagrange dlyLine { 0 };   // rendimiento#1
        //  Los suavizados del delay, de ~20 ms: un salto por bloque a traves de
        //  una linea interpolada es un chasquido en cada movimiento de TIME.
        float smDlyFb   = 0.35f;
        float smDlySamp = 0.0f;      // el retardo en muestras, suavizado por muestra
        float dlyObj = -1.0f, dlyViejo = 0.0f, dlyXf = 0.0f; bool dlyPend = false;

        //  EL AMBIENTE: una linea y ocho tomas, sin realimentacion. SIN
        //  INTERPOLAR, porque las tomas son fijas: un Lagrange por toma serian
        //  ocho filtros por muestra para leer la misma muestra entera.
        Anillo ambLine;   // rendimiento#1
        float ambToma[2][kAmbTomas] {};   // efectos#amb: donde leyo cada toma el bloque anterior
        float smAmbTam = -1.0f, smAmbPre = 0.0f;

        //  EL PING-PONG: una linea de dos canales con la realimentacion
        //  CRUZADA -lo que sale por la izquierda vuelve por la derecha-, y
        //  Lagrange por lo mismo que el delay.
        LineaLagrange pngLine { 0 };   // rendimiento#1
        float smPngSamp = 0.0f, smPngFb = 0.0f;
        float pngObj = -1.0f, pngViejo = 0.0f, pngXf = 0.0f; bool pngPend = false;

        //  LA SALA. Ver Fdn.h: cuatro lineas primas entre si y dos difusores.
        Fdn reverb;

        //  efectos#mezcla: la mezcla de cada ranura, suavizada; -1 es «sin pasado» y salta al destino.
        float mixSm[kNumFx];
        //  efectos#mezcla: la puerta de entrada de los cuatro envios, que tambien se abre en rampa.
        float entSm[kNumFx];
        Inserto() noexcept
        {
            std::fill (std::begin (mixSm), std::end (mixSm), -1.0f);
            std::fill (std::begin (entSm), std::end (entSm), -1.0f);
        }

        //  QUE LA MESA DE ESTA TIRA ESTA RESERVADA, publicado con `release`
        //  por quien la reserva y leido con `acquire` por el hilo de audio: es
        //  lo que garantiza que cuando el audio ve `true` ve tambien las lineas
        //  enteras. Nunca vuelve a `false` con el flujo en marcha.
        std::atomic<bool> mesaLista { false };

        //  Y SUS SUAVIZADOS ARRANCAN EN SU DESTINO, por lo mismo que
        //  `cebaSuavizados`: un delay recien reservado o un rebote que desliza
        //  desde el defecto mete un barrido de TIME en el primer compas.
        void cebaMesa (const std::array<std::array<std::atomic<float>, kNumParFx>, kNumFx>& fila,
                       double fs) noexcept
        {
            const auto v = [&fila] (int f, int par) noexcept
            { return fila[(size_t) f][(size_t) par].load (std::memory_order_relaxed); };
            smDlyFb   = v (kFxDly, 1);
            smDlySamp = (float) (v (kFxDly, 0) * 0.001 * fs);
            smPngFb   = v (kFxPng, 1);
            smPngSamp = (float) (v (kFxPng, 0) * 0.001 * fs);
        }

        //  LOS SUAVIZADOS ARRANCAN YA EN SU DESTINO, y esto vive AQUI y no
        //  suelto en `copyStateFrom` por la razon que ese sitio ya lleva
        //  escrita: es la lista que se ha olvidado TRES veces. Con dieciseis
        //  insertos, escribirla a mano multiplica por dieciseis esa
        //  probabilidad — asi que la escribe quien es dueño de los campos.
        //
        //  Un motor vivo desliza en ~20 ms porque un mando acaba de moverse; un
        //  rebote no tiene ese pasado, y deslizar desde los defectos meteria el
        //  filtro en el primer compas de cada exportacion.
        void cebaSuavizados (const std::array<std::array<std::atomic<float>, kNumParFx>, kNumFx>& fila) noexcept
        {
            const auto v = [&fila] (int f, int par) noexcept
            { return fila[(size_t) f][(size_t) par].load (std::memory_order_relaxed); };

            std::fill (std::begin (mixSm), std::end (mixSm), -1.0f);
            std::fill (std::begin (entSm), std::end (entSm), -1.0f);
            smSweep   = v (kFxFlt, 0);
            smReso    = v (kFxFlt, 1);
            smHpFreq  = v (kFxHpf, 0);
            smHpReso  = v (kFxHpf, 1);
            smHpMix   = v (kFxHpf, 2);
            smDrive   = v (kFxDrv, 0);
            smDrvTone = v (kFxDrv, 1);
            smDrvMix  = v (kFxDrv, 2);
            smTrmProf = v (kFxTrm, 1);
        }
    };

    //  Y TREINTA Y DOS, uno por canal. `Inserto` no tiene punteros y reserva
    //  en dos sitios: `frzVent`, `pitLine` y compania en `prepareToPlay`, como
    //  siempre, y la mesa -ver `reservaMesa`- cuando un canal la pide.
    std::array<Inserto, kNumCanales> ins;

    //  LA RESERVA DE LA MESA, y su cerrojo, que NO toca el hilo de audio: lo
    //  cogen `reservaMesa` -el hilo de mensajes o el del rebote- y
    //  `prepareToPlay` -con el flujo parado-, y lo unico que el audio lee es
    //  `Inserto::mesaLista`. `mesaPedida` es «este canal la quiere», y existe
    //  porque un proyecto se abre ANTES de que haya dispositivo: sin ella, lo
    //  que se pidio sin tasa de muestreo se perderia al preparar.
    std::mutex mesaCerrojo;
    std::array<bool, kNumCanales> mesaPedida {};
    double mesaFs = 0.0;          // la tasa con la que se reserva; cero = sin preparar
    int    mesaBloque = 0;
    bool   preparaMesa (int canal) noexcept;

public:
    //  LA PUERTA ACOTADA, que es la hermana de `fxParamDe` para el ESTADO: el
    //  canal llega de la cara, del fichero de proyecto y de la automatizacion,
    //  y ninguno de los tres esta obligado a traerlo dentro del rango.
    Inserto&       insDe (int c) noexcept
    { return ins[(size_t) juce::jlimit (0, kNumCanales - 1, c)]; }
    const Inserto& insDe (int c) const noexcept
    { return ins[(size_t) juce::jlimit (0, kNumCanales - 1, c)]; }
private:

    //  EL RECORTE DEL PAD -uno por defecto- y EL ENVIO DEL CANAL. El producto
    //  de los dos es lo que llega al bus. Ver `setPadRecorte` y `setCanalSend`.
    std::array<std::array<std::atomic<float>, kNumFx>, kNumPads> padRecorte {};
    std::array<std::atomic<juce::uint8>, kNumPads> padCanal {};
    std::array<std::array<std::atomic<float>, kNumFx>, kNumCanales> canalSend {};
    std::array<std::array<std::atomic<float>, kNumCanales>, kNumCanales> canalEnvio {};
    //  efectos#rutas: del hilo de audio. El nivel suavizado de cada envio, las rutas vivas del bloque con su rampa, la pasada de cada canal y el fader de cada retorno.
    std::array<std::array<float, kNumCanales>, kNumCanales> smEnv {};
    struct Ruta { int desde = 0, hacia = 0; float g0 = 0.0f, g1 = 0.0f; };
    std::array<Ruta, (size_t) (kNumCanales * kNumCanales)> rutas {};
    int numRutas = 0, profMax = 0;
    bool rutasVivas = false;   // cpu#vela
    std::array<int, kNumCanales> profCanal {};
    std::array<float, kNumCanales> smRetCan {};
    std::array<bool, kNumCanales> retVivo {};
    std::array<bool, kNumCanales> enviaCanal {};
    bool hayEnvios = false;
    std::array<juce::AudioBuffer<float>, kNumCanales> salidaDeCanal;
    juce::AudioBuffer<float> entradaRet;
    std::array<std::atomic<float>, kNumCanales> canalGain {};
    //  Y EL CANAL SE PANEA Y SE ABRE, que era lo que le faltaba a la tira.
    //
    //  Llego del telefono: «en el mixer de canales deberia haber la opcion de
    //  panear tambien, ¿no?». Medido: un canal tenia ganancia, mute y solo y
    //  nada mas, asi que para mover de sitio un grupo entero habia que panear
    //  sus pads uno a uno — y entonces ya no se mueven juntos, que es justo lo
    //  que un canal existe para hacer.
    //
    //  Se SUMAN al del pad en vez de sustituirlo, y por la misma razon por la
    //  que `canalGain` multiplica al del pad: el pad dice donde esta DENTRO del
    //  grupo y el canal mueve el grupo. Son 128 B cada uno.
    std::array<std::atomic<float>, kNumCanales> canalPan {};
    std::array<std::atomic<float>, kNumCanales> canalAncho {};
    std::array<std::atomic<bool>,  kNumCanales> canalMute {};
    std::array<std::atomic<bool>,  kNumCanales> canalSolo {};
    //  Cacheado igual que `soloActive`: el hilo de audio pregunta «¿hay algun
    //  solo?» una vez por pad y por bloque, y recorrer treinta y dos atomicos
    //  ahi seria treinta y dos lecturas para contestar un bit.
    std::atomic<bool> canalSoloActive { false };
    //  La ganancia a la que va el canal de un pad: fader, mute y solo.
    float destinoCanal (int canal) const noexcept
    {
        const bool en    = tieneCanal (canal);
        const bool calla = en && (canalMute[(size_t) canal].load (std::memory_order_relaxed)
                                   || (canalSoloActive.load (std::memory_order_relaxed)
                                        && ! canalSolo[(size_t) canal].load (std::memory_order_relaxed)));
        return calla ? 0.0f : en ? canalGain[(size_t) canal].load (std::memory_order_relaxed) : 1.0f;
    }
    void refreshCanalSolo() noexcept
    {
        bool any = false;
        for (auto& s : canalSolo) any = any || s.load (std::memory_order_relaxed);
        canalSoloActive.store (any, std::memory_order_relaxed);
    }
    //  Ver `miraCanal`: cual se mide y cuanto ha dado desde que se leyo.
    std::atomic<int>   canalMirado { -1 };
    std::atomic<float> canalPico   { 0.0f };
    //  Ver `miraMesa`: si la mesa esta a la vista, y el pico de cada pad.
    std::atomic<bool>  mesaMirada  { false };
    std::array<std::atomic<float>, (size_t) kNumPads> padPico {};
    std::array<std::atomic<float>, (size_t) kNumCanales> envioPico {};
    //  Bit i puesto = el pad i manda a algun efecto. Ver refrescaSendMask.
    std::atomic<std::uint64_t> padSendMask { 0 };
    static_assert (kNumPads <= 64, "padSendMask es de 64 bits");

    //  UN BIT POR PAD, para que el hilo de audio no tenga que preguntar 1344
    //  veces por bloque si alguien manda algo a algun sitio.
    //
    //  El reparto de envios recorria kNumPads x kNumFx entero en CADA bloque
    //  -1344 cargas atomicas y 1344 pasos de suavizado- hiciera lo que hiciera
    //  la maquina. Con los efectos apagados y ni un pad sonando el trabajo era
    //  exactamente el mismo que con dieciseis pads sonando.
    //
    //  Y SE RECALCULA ENTERA y no un pad cada vez, que es lo que cambia al
    //  entrar el canal: el envio ya no es del pad, asi que mover UN numero del
    //  canal 3 cambia el bit de todos los pads que viven en el canal 3. Un
    //  recorrido de 64 x 21 en el hilo de mensajes cuando alguien mueve un
    //  fader es gratis; el fallo que evita es un pad que manda y al que el
    //  bloque se salta.
    void refrescaSendMask() noexcept
    {
        std::uint64_t m = 0;
        for (int p = 0; p < kNumPads; ++p)
        {
            const int c = (int) padCanal[(size_t) p].load (std::memory_order_relaxed);
            //  Un pad SIN canal no manda a ningun bus: el envio es del canal y
            //  no tiene. Sin esta guarda ademas se indexaria `canalSend[255]`.
            if (! tieneCanal (c)) continue;
            for (int f = 0; f < kNumFx; ++f)
                if (canalSend[(size_t) c][(size_t) f].load (std::memory_order_relaxed) > 0.0f
                    && padRecorte[(size_t) p][(size_t) f].load (std::memory_order_relaxed) > 0.0f)
                    { m |= 1ull << (unsigned) p; break; }
        }
        padSendMask.store (m, std::memory_order_relaxed);
    }
    std::array<std::array<float, kNumFx>, kNumPads> smSend {};    // audio thread only
    //  El fader del canal, suavizado POR PAD y no por canal: el pad es quien lo
    //  aplica -es su seco y sus envios los que se escalan- y guardarlo por
    //  canal obligaria a leer dos suavizados en el mismo bucle para saber si
    //  este pad ya termino de moverse. Nace en uno, como el fader.
    std::array<float, kNumPads> smCanalDePad {};
    //  Que pads siguen moviendose. Sin esto, saltarse un pad congelaba su
    //  envio a medio cerrar. Solo del hilo de audio, como smSend.
    std::array<bool, kNumPads> smSendHot {};
    //  Un buffer por BUS y no por tipo. Ver `busDe`: los primeros `kNumFx`
    //  son los del tipo sin canal -ninguno desde la Tanda 30, y los usaria una
    //  fila de `fxPorCanal` puesta a `false`- y detras van los treinta tipos
    //  por los treinta y dos canales.
    std::array<juce::AudioBuffer<float>, kNumBuses> fxBus;

    //  EL SECO DE CADA ESLABON, uno por canal. Es lo que hace que el MIX de una
    //  ranura signifique lo que dice cuando hay una cadena: la salida de un
    //  eslabon es `mix x humedo + (1 - mix) x seco`, y el seco es lo que ENTRO
    //  en ese eslabon, no lo que el pad tenia.
    //
    //  Antes no hacia falta porque no habia cadena: el MIX se implementaba
    //  mandando una fraccion del pad al bus y restandosela al camino seco, que
    //  es correcto para UN efecto y falso para dos. Son 32 x 2 x 512 x 4 = 128
    //  KiB, y se reserva en `prepareToPlay` como todo lo demas.
    std::array<juce::AudioBuffer<float>, kNumCanales> secoDeCanal;
    std::array<bool, kNumBuses> busRinging {};

    //  ============================================================
    //  cpu#vela: UN CANAL CALLADO SE DUERME
    //  ============================================================
    //
    //  Medido con callgrind sobre la fila «silencio»: 154 000 instrucciones por
    //  bloque sin una sola voz viva, y el nueve por ciento de la sesion de verdad.
    //  Los treinta y dos canales corrian cada bloque las treinta y nueve cabeceras
    //  de etapa -suavizar mandos que nadie mueve, dos tangentes por filtro- y la
    //  cadena y la tabla de rutas se recalculaban enteras sin que nadie las tocara.
    //
    //  Un canal sin nada que entre ni que suene solo hace una cosa: acercar sus
    //  suavizados al mando. A los 333 ms ese acercamiento es menor que un bit y ya
    //  no cambia nada, asi que correrlo o no correrlo da LO MISMO, bit a bit. Se
    //  le da un segundo de vela y se deja de correr hasta que le entre senal o
    //  alguien le mueva un mando. El tempo, el tamano del bloque y la calidad
    //  despiertan a todos, que es lo unico que comparten.
    static constexpr double kVelaSeg = 1.0;
    std::array<std::atomic<bool>, kNumCanales> canalTocado {};
    std::atomic<bool> cadenaTocada { true }, envioTocado { true };
    std::array<int, kNumCanales> canalVela {};
    std::uint32_t canalSuena = 0;                 // con algun bus sonando de cola
    int    velaBloque = 0, velaCalidad = -1;
    double velaNegra = 0.0;
    void tocaCanal (int c) noexcept
    {
        if (tieneCanal (c)) canalTocado[(size_t) c].store (true, std::memory_order_release);
        else for (auto& t : canalTocado) t.store (true, std::memory_order_release);
    }
    void despiertaTodo() noexcept
    {
        tocaCanal (-1);
        cadenaTocada.store (true, std::memory_order_release);
        envioTocado.store (true, std::memory_order_release);
    }
    juce::AudioBuffer<float> padScratch;

    // Scope ring (post-FX mono), written by the audio thread.
    static constexpr int kScopeSize = 2048;   // power of two
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    //  The decimated silhouette ring: one min/max column per scopeColLen
    //  frames. Audio thread writes, message thread copies.
    static constexpr int kScopeCols = kMaxScopeColumns;   // power of two
    std::array<float, kScopeCols> scopeColMin {};
    std::array<float, kScopeCols> scopeColMax {};
    std::atomic<int> scopeColWrite { 0 };
    int   scopeColLen = 740;              // set from the rate in prepareToPlay
    float colMin =  1.0e9f, colMax = -1.0e9f;   // audio-thread accumulators
    int   colCount = 0;

    // Running output peak per channel; UI consumes-and-resets via readOutPeak*.
    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };

    // Diagnostic test tone.
    std::atomic<int> testToneRemaining { 0 };
    double           testPhase = 0.0;

    double systemSampleRate = 44100.0;
    int    maxBlock         = 512;
    bool   offlineMode      = false;   // a bounce clone: no record buffer, no meters

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

//  Y sus dos cuerpos, aqui: dentro de la clase `kNumIns` todavia no esta
//  declarado en el punto en el que hace falta su VALOR para un constexpr.
constexpr int AudioEngine::numInsertos() noexcept { return kNumIns; }
constexpr int AudioEngine::numPorCanal() noexcept { return kNumPorCanal; }
constexpr int AudioEngine::numBuses()    noexcept { return kNumBuses; }
constexpr std::size_t AudioEngine::bytesPorCanal() noexcept { return sizeof (Inserto); }

//  EL 64 ESTA ESCRITO DOS VECES Y LAS DOS COPIAS SE INDEXAN ENTRE SI.
//
//  `MidiIo::Bridge::gate[kMaxPads]` se indexa con el slot del motor, asi que un
//  quinto banco seria una escritura fuera de rango en el hilo de envio MIDI y
//  no habria nada que avisara. Esto deja de compilar el dia que dejen de
//  coincidir, que es lo mas barato que puede costar una regla duplicada.
static_assert (MidiIo::kMaxPads >= AudioEngine::kNumPads,
               "MidiIo::kMaxPads se ha quedado por debajo de los pads del motor");

