#pragma once

#include <JuceHeader.h>
#include "Kits.h"
#include "SampleBuffer.h"

// ============================================================================
//  Sintes — veinticuatro instrumentos de dieciseis presets, para UN pad.
//
//  UN PAD SE CONVIERTE EN UN INSTRUMENTO. Hasta aqui un pad era un golpe: una
//  muestra que suena entera cada vez que se toca, y el PIANO ROLL -que es de un
//  pad y lleva el tono en el eje vertical- escribia notas sobre ese golpe. Con
//  una caja de 200 ms eso no es tocar un instrumento, es pitchear una muestra:
//  dos octavas arriba son cuatro veces la velocidad de lectura, o sea una
//  ardilla, y la nota se acaba cuando se acaba el fichero, no cuando la
//  sueltas.
//
//  Aqui un pad lleva un instrumento de verdad, y lo que lo hace de verdad son
//  dos cosas que no se ven en una captura:
//
//  MULTIZONA. Lo sintetizado se rinde a CINCO raices, una por octava, y al
//  tocar una nota se elige la mas cercana: como mucho seis semitonos de
//  estiramiento en vez de veinticuatro. Cinco y no una porque setStepNote acota
//  en +-24 y con raices en -24,-12,0,+12,+24 el rango entero queda embaldosado
//  sin huecos ni sobras - exactamente la misma cuenta que hizo que el piano
//  pasara de veinticinco filas a trece.
//
//  DOS CAPAS DE FUERZA. La capa fuerte no es la suave mas alta: abre el filtro
//  y mete mas parciales. Una capa que solo sube el volumen es un fader con
//  pasos, y por eso la prueba mide DOS numeros -cuanto cambia el nivel y cuanto
//  cambia el centroide- y no uno. Es la misma regla que ya costo una medida en
//  QUITAR RUIDO: un silenciador saca el primero y no hacer nada saca el segundo.
//
// ----------------------------------------------------------------------------
//  QUE SE SINTETIZA Y QUE NO.
//
//  Lo que es de oscilador -bajos, subs, plucks, leads, FM y sincronia- se rinde
//  aqui. Lo que es de madera, de metal o de garganta sale de una grabacion CC0 o
//  de un modelo rendido fuera: ver `Grabados.h`. Durante un tiempo se sintetizo
//  todo, y un piano o un saxo de formula sonaban a juguete.
//
//  LA ENVOLVENTE ES DE LA VOZ, para las dos clases. La peticion fue «que
//  suenen a un teclado MIDI con muchas librerias, pero de calidad», y la medida
//  dijo donde estaba el agujero: la tabla escribia `rel` de 0.030 a 2.200 s
//  -73.3:1- y los 384 presets sonaban a **0.180 s fijos y lineales**, 129 de
//  384 a mas de un factor dos de lo que su fila pedia y 41 a mas de cuatro. Le
//  faltaban ademas la S y la D del ADSR, una ley de fuerza que no fuese la
//  misma en un organo que en un piano, y el acortarse de la suelta al subir de
//  nota, que es la firma de una libreria de verdad. Son los cuatro mandos que
//  cierran los DOCE: SOSTEN, CAE EN, SENS y ESCALA. Ninguno cuesta una muestra
//  mas: los cuatro se aplican en la VOZ.
//
//  Y SE PREPARAN AL PONERLOS EN UN PAD, no al arrancar: se rinde el que se usa,
//  en el hilo del cargador y jamas en el de audio.
//
// ----------------------------------------------------------------------------
//  EL BUCLE, Y POR QUE LLEVA FUNDIDO CRUZADO Y NO CICLOS ENTEROS.
//
//  Lo primero que sale es cerrar el bucle en un numero entero de ciclos de la
//  raiz, y para un solo oscilador es exacto y gratis. No vale aqui: la mitad de
//  estas familias llevan varios osciladores DESAFINADOS entre si -que es lo que
//  hace que unas cuerdas suenen a cuerdas y no a un zumbido- y un conjunto
//  desafinado no tiene periodo comun. Forzarlo obligaria a cuantizar cada
//  desafinacion a multiplos de la fundamental del bucle, o sea a quitar
//  exactamente lo que se estaba buscando.
//
//  Asi que se rinde material de mas por detras del final y se cruza sobre el
//  principio del bucle: en la costura las dos mitades son la MISMA muestra, asi
//  que la union es continua por construccion. Lineal y no de potencia
//  constante, que el material a los dos lados esta correlacionado y el de
//  potencia constante le meteria un bulto de +3 dB.
// ============================================================================
namespace Sintes
{
    static constexpr int kFamilias = 24;
    static constexpr int kPresets  = 16;
    static constexpr int kRaices   = 5;    // -24 -12 0 +12 +24
    //  TRES CAPAS DE FUERZA Y NO DOS, y el numero que lo decide es el salto.
    //
    //  Con dos, el motor cambia de capa a mitad de recorrido y el salto medido
    //  es de **2.0 dB y x1.12 de agudos de golpe**: una rampa de fuerza suena
    //  a escalon, que es exactamente lo que un instrumento no puede hacer. Con
    //  tres entre los MISMOS extremos el escalon se REPARTE, que es lo que la
    //  tercera capa compra.
    //
    //  Y AQUI DECIA «~1.0 dB y x1.06», que se quedo viejo y por tres. Medido
    //  despues por `Tests/instr.py:128-137`, el recorrido entero va de **5.4 dB
    //  en BAJOS a 11.0 en CUERDA PULS**, asi que con tres capas el escalon no
    //  puede bajar de **2.7 ni de 5.5** por mucho que se pida: seis capas no
    //  caben -`kMaxZonas` son dieciocho y tres por cinco raices ya son quince-.
    //  Lo que si se pudo hacer, y se hizo, es que el motor DESHAGA el escalon
    //  de nivel al disparar (`SampleBuffer::Zona::fuerza`): el volumen lo pone
    //  la velocidad, que es continua, y de la capa se queda solo el TIMBRE, que
    //  es lo que tenia que quedarse. Medido en el motor: **0.51 dB en BAJOS y
    //  1.15 en CUERDA PULS** entre dos velocidades contiguas de cuarenta.
    //
    //  Se paga en memoria y en tiempo de sintesis -x1.5- y CERO en el hilo de
    //  audio, que es el unico presupuesto que no se puede gastar. Por eso no se
    //  hace lo otro que sale: mezclar dos capas en la voz serian cuatro
    //  `hermite4` por muestra y por voz, y este motor tiene sesenta y cuatro.
    static constexpr int kCapas    = 3;    // suave / media / fuerte
    static constexpr int kZonas    = kRaices * kCapas;

    //  LO QUE UNA CAPA LLEVA HORNEADO DE NIVEL, EN UN SOLO SITIO.
    //
    //  `razon` es la sonoridad medida de la capa suave contra la fuerte dentro
    //  de una misma octava; el generador coloca las de en medio en la escalera
    //  geometrica que va de una a otra (ver `sintetiza`). Esta funcion es esa
    //  escalera, y existe aparte porque la piden DOS: el que aplica la ganancia
    //  y el que apunta en la zona cuanto aplico. Escribirla dos veces serian dos
    //  reglas, y el dia que una cambie el motor deshace un escalon que ya no es.
    //
    //  Devuelve el peso RELATIVO A LA CAPA FUERTE, que es 1.0: es exactamente
    //  lo que la ganancia por octava aplica. Quien lo quiera normalizado a otra
    //  capa -el mapa de zonas lo quiere a la de EN MEDIO, porque el motor
    //  divide por el y sin eso quitar el escalon subiria el instrumento entero-
    //  divide por el peso de esa capa. La escalera es una; el cero de la regla,
    //  de quien la lee.
    inline float pesoDeCapa (float razon, int capa) noexcept
    {
        if (kCapas < 2 || ! (razon > 0.0f)) return 1.0f;
        const float t = (float) (kCapas - 1 - capa) / (float) (kCapas - 1);
        return std::pow (razon, t);
    }

    static_assert (kZonas <= SampleBuffer::kMaxZonas, "no caben las zonas");

    //  Muestras de guarda detras de cada zona: las del principio del bucle, para
    //  que la cubica del motor no lea un hueco al dar la vuelta.
    static constexpr int kGuardas = 2;

    //  DO3 = 130.81 Hz como raiz central. Con +-24 semitonos el instrumento va
    //  de DO1 (32.7) a DO5 (523.2): de un sub a una linea de lead, que es lo
    //  que un pad tiene que cubrir sin cambiar de preset.
    static constexpr double kHzRaiz = 130.8127827;
    static constexpr int    kRaiz[kRaices] = { -24, -12, 0, 12, 24 };
    static constexpr int    kZonaRef = 2 * kCapas + (kCapas - 1);   // raiz 0, capa fuerte

    //  Las veinticuatro formas. No son veinticuatro juegos de parametros sobre
    //  el mismo oscilador: son veinticuatro ALGORITMOS. Con un solo motor y los
    //  numeros movidos pasaria lo que ya paso con los bancos A y B de la
    //  fabrica -seis sonidos que eran literalmente el mismo generador- y la
    //  prueba de pares lo cazaria igual que lo cazo alli.
    //
    //  LAS OCHO ULTIMAS VAN AL FINAL Y NO EN SU SITIO «LOGICO», y esa es la
    //  unica decision de esta lista: el pad guarda `familiaSintes`, que es el
    //  INDICE de la tabla, asi que meter `fPiano` al lado de `fEp` correria
    //  trece familias una posicion y todo proyecto guardado sonaria con otro
    //  instrumento sin que nada fallara. Lo que se ordena es `kOrden`, que es
    //  como se ENSEÑA; la tabla es identidad y no se toca nunca.
    enum Forma
    {
        fBajo, fSub, fEp, fOrgano, fCuerdas, fColchon, fPluck, fCampana,
        fMetales, fLead, fCoro, fGuitarra, fMazo, fClav, fFlauta, fArpa,
        fFm, fSync, fPiano, fAcordeon, fSitar, fCello, fCana, fTubo
    };

    struct Preset
    {
        const char* nombre;
        float p1, p2, p3, p4;   // lo que significan lo dice cada forma
        float atk, dec, rel;    // segundos
        float brillo;           // multiplica el corte del filtro

        //  Y LOS CUATRO DE TOCAR, que no describen como se SINTETIZA sino como
        //  se TOCA. Ver `SampleBuffer::Toque`, que es donde acaban: ninguno de
        //  los cuatro entra en `rindeCrudo`, y por eso ninguno cuesta ni un
        //  byte de muestra ni un milisegundo de sintesis. La regla de admision
        //  de un mando comun nuevo es exactamente esa - si hay que aplicarlo
        //  al rendir son veinticuatro ramas de switch y re-sintesis por
        //  arrastre; si se aplica en la voz cuesta cero y ademas es por nota.
        float sosten;           // 0..1, el nivel que aguanta la tecla
        float caeEn;            // segundos hasta el sosten
        float sens;             // 0..1, cuanto responde al toque
        float escala;           // cuanto acorta la suelta al subir de nota
    };

    struct Familia
    {
        const char* nombre;
        Forma       forma;
        //  SOSTIENE o no. Un organo dura lo que aguantes la nota y un
        //  marimbeo se apaga solo: el primero lleva bucle y el segundo no, y
        //  ponerle bucle a lo segundo seria una nota que no acaba nunca.
        bool        sostiene;
        Preset      p[kPresets];
    };

    const Familia* tabla();          // 24 familias
    juce::String   nombreDe (int familia, int preset);

    // ------------------------------------------------------------------------
    //  LAS VEINTICUATRO, POR TIPO.
    //
    //  La tabla esta en el orden en que se fueron escribiendo las formas, que
    //  es el orden de quien las hizo y no el de quien las busca: BAJOS, SUBS,
    //  PIANO ELEC, ORGANOS, CUERDAS... Un menu de veinticuatro nombres sin
    //  agrupar se lee entero cada vez, porque no hay forma de saltarse la mitad.
    //
    //  CUATRO GRUPOS DE SEIS, y el reparto sale redondo sin inventarse nada:
    //  las veinticuatro familias se reparten seis y seis por como SUENAN -por
    //  la fuente, no por el registro-, asi que ningun grupo hay que rellenarlo
    //  y ninguno sobra. Si hubiera salido 7-6-6-5 la respuesta seria escribir
    //  la familia que falta, no apretar el reparto hasta que cuadre.
    //
    //  Eran cuatro grupos de CUATRO y ahora son de seis: las ocho nuevas
    //  entraron dos por grupo a proposito, que es lo unico que mantiene el
    //  reparto redondo y la rejilla del menu sin un hueco.
    //
    //  El orden de la TABLA no se toca: la familia se guarda por su indice en
    //  proyectos y sesiones, y reordenarla cambiaria el sonido de todo lo
    //  guardado. Lo que se ordena es como se ENSEÑA.
    static constexpr int kCategorias = 4;
    const char* const* categorias();                 // 4 nombres, para T()
    int         categoriaDe (int familia);           // 0..3
    //  Las veinticuatro en orden de menu: primero las seis de la categoria 0,
    //  etc. Devuelve indices de la tabla.
    const int*  ordenDeMenu();                       // 24

    //  LO QUE LA GAMA DEL APARATO SE PUEDE PERMITIR, y lo que NO puede cambiar.
    //
    //  Un proyecto tiene que sonar **peor, no distinto**, en un telefono flojo:
    //  el mapa de zonas, las raices, las capas y la afinacion en cents son
    //  identicos en las cuatro gamas. Lo unico que esto mueve son los canales y
    //  el largo del cuerpo del bucle, que es memoria y no musica. Si moviera una
    //  zona, la misma cancion abierta en otro aparato tocaria otras notas.
    //
    //  Va POR ARGUMENTO y con su valor puesto, no por un ajuste global que haya
    //  que acordarse de poner antes: quien no diga nada se lleva la calidad
    //  entera, que es el fallo seguro de los dos. `DeviceTier` es del lado de la
    //  app y `Sintes` no lo conoce -el banco no enlaza ese fichero-, asi que el
    //  que sabe en que aparato esta es quien llama.
    struct Gama
    {
        bool   estereo   = true;
        double cuerpoSeg = 1.00;
    };

    //  Sintetiza un preset entero -quince zonas- en un solo buffer con su tabla.
    //  HILO DE FONDO: reserva memoria y tarda. Nunca desde el de audio.
    SampleBuffer::Ptr sintetiza (int familia, int preset, Gama g = {});

    // ------------------------------------------------------------------------
    //  Y UNA RECETA SE PUEDE MOVER, que es lo que separa «elegir un sonido» de
    //  «tener un instrumento».
    //
    //  Los dieciseis por dieciseis eran una tabla de SOLO LECTURA: la ficha del
    //  pad podia pasar de un preset al siguiente y no habia una sola forma de
    //  tocar ninguno. Un instrumento que no se toca es un sample con nombre.
    //
    //  Los doce numeros son los de un `Preset`: los CUATRO de la forma -que
    //  significan cosas distintas en cada una de las dieciseis, y eso es justo
    //  lo que las hace dieciseis instrumentos y no uno con los numeros
    //  movidos- mas OCHO comunes, que significan lo mismo en todas: ataque,
    //  caida, suelta, brillo, y los cuatro de tocar -sosten, cae en, sens y
    //  escala-.
    //
    //  ERAN OCHO. Los cuatro nuevos son lo que separa «elegir un sonido» de
    //  «tocar un instrumento»: sin la S ni la D del ADSR la nota se quedaba
    //  clavada a tope mientras la aguantas -`amp = F.sostiene ? jmin(1, t/atk)
    //  : ad(...)`, o sea ataque y mantener a 1.0-, sin SENS los 384 respondian
    //  al toque con la MISMA ley, y sin ESCALA la nota aguda de un piano se
    //  apagaba tardando lo mismo que la grave.
    //
    //  DOCE Y NO DIEZ, y no es estetica: la maqueta reparte en cuatro columnas
    //  y `filasM = kMandos / colsM` es division entera, asi que con diez dos
    //  mandos se quedan sin colocar.
    static constexpr int kMandos = 12;

    //  EL RECORRIDO SALE DE LA TABLA Y NO SE ESCRIBE.
    //
    //  Escrito a mano serian dos reglas -la tabla y el rango- y la que se
    //  quedara vieja dejaria un mando que llega donde la forma no admite, o
    //  uno que no llega a un preset que si existe. Derivado, un preset nuevo
    //  que se salga ensancha su mando solo.
    //
    //  Y en DOS poblaciones y no una, que es una decision y no un descuido:
    //
    //   · los cuatro de FORMA, del rango de las dieciseis filas de SU familia.
    //     Su significado es de la forma -«razon del modulador» no es «mas» de
    //     nada fuera de lo que esa forma admite- asi que la poblacion que lo
    //     define son sus propios presets.
    //   · los OCHO comunes -ataque, caida, suelta, brillo, sosten, cae en,
    //     sens y escala-, del rango de las 384. Ahi el limite
    //     es MUSICAL y no de la forma: un bajo con dos segundos de ataque es un
    //     bajo con dos segundos de ataque, y negarselo seria inventarse una
    //     regla que la tabla no dice.
    struct Rango { float lo, hi; };
    Rango rango (int familia, int i);

    //  COMO SE LLAMA EL MANDO i DE ESA FAMILIA. La CLAVE, sin traducir: quien
    //  traduce es `T()` en la cara, igual que los `param[]` de un efecto. Los
    //  cuatro primeros los dice la forma; los cuatro de atras son los mismos en
    //  las dieciseis.
    const char* mando (int familia, int i);

    //  LOS OCHO POR INDICE, que es lo que hace que la ficha no tenga que
    //  escribir ocho ramas -y que el fichero de proyecto los guarde en un
    //  bucle-.
    float valor    (const Preset& r, int i);
    void  ponValor (Preset& r, int i, float v);

    //  LA PUERTA ACOTADA. La receta llega de la cara y del `project.xml`, que
    //  puede estar corrupto o ser de otra epoca, asi que se acota DONDE SE
    //  ENTRA y no en quien llama - la misma regla que los seis parametros de un
    //  pad y que `setSongCell`.
    Preset acota (int familia, const Preset& r);

    //  Las dieciocho familias que pasaron a grabacion cambiaron de sitio y de
    //  sentido sus cuatro mandos propios; las otras seis los tienen como
    //  siempre. Lo pregunta `recetaDeTexto` al leer una receta de antes.
    bool mandosRehechos (int familia) noexcept;

    //  Y la puerta de verdad: rinde LA RECETA QUE SE LE DE. `preset` se queda
    //  para decir de que fila salio, que es lo que el fichero guarda y lo que
    //  el interruptor de presets mueve.
    SampleBuffer::Ptr sintetiza (int familia, int preset, const Preset& receta, Gama g = {});

    // ------------------------------------------------------------------------
    //  PARA EL BANCO: una zona suelta, al factor de sobremuestreo que se pida.
    //
    //  Existe para que la regla del pliegue pueda comparar **el producto contra
    //  si mismo**: la misma zona rendida a 4x -lo que se entrega- y a 16x -el
    //  patron-, y lo que el primero tiene de mas en una banda es lo que se
    //  plego. Sin esto habria que medir «energia que no esta en k*f0», y eso
    //  marcaria a CAMPANAS, MAZOS y ARPAS, que son inarmonicos A PROPOSITO:
    //  obligaria a repetir en Python una lista de familias armonicas que ya vive
    //  en la tabla, y *una regla duplicada que no se contrasta son dos reglas*.
    //
    //  Y es la MISMA funcion generadora con otro numero, no una rama aparte: una
    //  rama para el patron mediria la rama y no el producto.
    //
    //  Rinde el REGIMEN -se salta el ataque- para que lo que se compare sea el
    //  cuerpo y no la subida. HILO DE FONDO: reserva y tarda.
    void rindeZona (int familia, int preset, const Preset& receta,
                    int raiz, int capa, float* destino, int len, int os);

    //  PARA EL BANCO: a que velocidad va el LFO de esta zona DESPUES de cuadrarlo
    //  con el largo del bucle, y cuanto dura ese bucle en segundos.
    //
    //  Existe porque el cuadre del LFO no se puede deducir del audio sin volver a
    //  estimar la velocidad -y estimarla es otra regla, con su propio error-. Lo
    //  que la regla quiere comprobar es exactamente lo que el generador decidio:
    //  `lfoHz * bucleSeg` entero, o cero si se congelo.
    //
    //  Cero en `lfoHz` significa CONGELADO, que es una respuesta y no un fallo:
    //  un LFO que no da ni una vuelta dentro del cuerpo no es deriva, es una
    //  rampa, y una rampa en bucle es un diente de sierra a la cadencia del
    //  bucle. Ver `largoBucle`.
    void lfoDeZona (int familia, int preset, const Preset& receta, int raiz,
                    double cuerpoSeg, double* lfoHz, double* bucleSeg);
}
