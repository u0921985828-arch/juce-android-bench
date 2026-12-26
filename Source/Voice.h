#pragma once

#include <JuceHeader.h>
#include "Estereo.h"
#include <algorithm>
#include <cmath>
#include "SampleBuffer.h"

// ============================================================================
//  Voice — one playing sample. Phase accumulator + Hermite interpolation,
//  with a playback window (trim start/end), optional reverse and loop, and a
//  short anti-click gain envelope. POD-ish, header-only.
// ============================================================================
struct Voice
{
    bool   active    = false;
    bool   releasing = false;
    bool   loop      = false;
    bool   reverse   = false;
    double pos       = 0.0;
    double delta     = 0.0;

    //  ANTI-ALIAS AL SUBIR EL TONO.
    //
    //  Leer mas rapido que la fuente (delta > 1) sube el espectro entero, y lo
    //  que pasa de Nyquist no se pierde: vuelve PLEGADO como parciales que no
    //  son armonicos de nada. En un chop de break eso es el silbido metalico
    //  que no estaba en el disco, y a +12 semitonos se lleva por delante todo
    //  lo que la fuente tenia por encima de 11 kHz.
    //
    //  Un polo, no un banco: el filtro va DESPUES de la interpolacion, en el
    //  camino de la voz, y tiene que costar dos multiplicaciones porque hay
    //  hasta cuarenta y ocho voces. Corta en Nyquist/delta, que es exactamente
    //  la frecuencia por encima de la cual el material se pliega. Con delta<=1
    //  el coeficiente es 1 y el filtro es la identidad: una voz que no sube de
    //  tono no paga nada y suena EXACTAMENTE igual que antes.
    float aaCoef = 1.0f;      // 1 = sin filtrar
    float aaL = 0.0f, aaR = 0.0f;

    //  Se recalcula en cada start(), junto a delta, porque depende de el.
    //
    //  Y DE LA FUERZA DEL GOLPE, que es la otra mitad y la que faltaba.
    //
    //  `velocity` solo multiplicaba la ganancia -`target = padGain * velocity`,
    //  nada mas-, o sea que un golpe flojo era un golpe fuerte bajado de
    //  volumen. En un parche de verdad no pasa eso: al pegar mas flojo los
    //  armonicos altos caen mucho mas rapido que el fundamental, y por eso un
    //  golpe fantasma suena APAGADO y no solo bajo. Un sampler sin capas por
    //  fuerza lo resuelve asi desde siempre.
    //
    //  Sale gratis porque la celula ya estaba: es el mismo polo del antialias.
    //  Los dos quieren lo mismo -quitar de arriba- asi que manda el coeficiente
    //  MAS PEQUENO y no hay un filtro nuevo ni una multiplicacion mas por
    //  muestra. Poner uno aparte habria sido dieciseis polos de mas por lo
    //  mismo.
    //
    //  A fuerza PLENA no se filtra nada. `stepVel` a cero significa "nunca se
    //  toco" y se lee como 1.0, asi que todo patron escrito antes de esto suena
    //  bit a bit igual: lo unico que cambia es donde alguien bajo la fuerza a
    //  proposito o donde la escribio HUMANIZAR, que es justo donde se quiere.
    //  Se le pasan la tasa y la fuerza en vez de leerlas de los miembros: en
    //  start(), `velocity` se asigna DESPUES de esta llamada, asi que leer el
    //  miembro habria usado la fuerza de la nota ANTERIOR - un golpe flojo
    //  detras de uno fuerte habria salido brillante y al reves. Un orden que
    //  hay que respetar es un fallo esperando; un argumento no se puede
    //  equivocar de orden.
    void updateAntiAlias (double fSys, float vel) noexcept
    {
        //  fc normalizada del antialias: 0.5/delta, y 1 (sin filtrar) mientras
        //  no se lea mas rapido que la fuente.
        const double fcAlias = (delta > 1.0) ? 0.5 / delta : 1.0;

        //  Y la del golpe. El exponente 1.5 y no 1: lineal deja el medio camino
        //  demasiado oscuro -un golpe al 50% no suena a la mitad de brillante,
        //  suena a otro instrumento- y cuadratico casi no se oye hasta el final
        //  del recorrido. El suelo son 1200 Hz porque por debajo deja de ser un
        //  golpe flojo y pasa a ser un golpe tapado.
        double fcVel = 1.0;
        if (vel < 0.999f)
        {
            const double hz = juce::jmax (1200.0, 18000.0 * std::pow ((double) vel, 1.5));
            fcVel = juce::jmin (0.5, hz / juce::jmax (8000.0, fSys));
        }

        const double fc = juce::jmin (fcAlias, fcVel);
        if (fc >= 1.0) { aaCoef = 1.0f; aaL = aaR = 0.0f; return; }

        //  Coeficiente de un polo: a = 1 - exp(-2*pi*fc). Acotado para que a
        //  delta enormes siga dejando pasar algo en vez de cerrar del todo.
        aaCoef = (float) juce::jlimit (0.05, 1.0, 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * fc));
        aaL = aaR = 0.0f;
    }

    //  TAPE vs TONE. Tape is what a sampler does by nature: read faster and
    //  the sound goes up AND gets shorter, because pitch and time are the
    //  same knob. Tone keeps the length: the read head still travels at real
    //  speed, and the pitch comes from two overlapping grains resampled
    //  against it and crossfaded, so a vocal can go up a fifth without
    //  turning into a chipmunk in half the time.
    bool   pitchMode = false;   // false = tape (varispeed), true = pitch only
    double timeStep  = 0.0;     // source samples per output sample at unity pitch, signed
    double ratio     = 1.0;     // 2^(semitones/12)
    //  LS6 GLIDE: la nota arranca en el tono de la anterior y llega al suyo en `glideQuedan` muestras.
    double glideMul = 1.0, glidePaso = 1.0, deltaBase = 0.0, ratioBase = 1.0;
    int    glideQuedan = 0;
    void glide (double desdeSemis, int muestras) noexcept
    {
        if (muestras <= 0 || std::abs (desdeSemis) < 1.0e-3) { glideQuedan = 0; glideMul = 1.0; return; }
        glideMul    = std::pow (2.0, desdeSemis / 12.0);
        glidePaso   = std::pow (1.0 / glideMul, 1.0 / (double) muestras);
        glideQuedan = muestras;
        deltaBase   = delta;
        ratioBase   = ratio;
        if (pitchMode) ratio = ratioBase * glideMul; else delta = deltaBase * glideMul;
    }
    void avanzaGlide (int n) noexcept
    {
        if (glideQuedan <= 0) return;
        n = juce::jmin (n, glideQuedan);
        glideMul *= std::pow (glidePaso, (double) n);
        glideQuedan -= n;
        if (glideQuedan <= 0) glideMul = 1.0;
        if (pitchMode) ratio = ratioBase * glideMul; else delta = deltaBase * glideMul;
    }
    //  tempo#sincro: la ventana dura los tiempos del pad AL TEMPO del proyecto; la posicion camina a timeStep * estira y el tono lo siguen poniendo los granos.
    double estira    = 1.0;
    bool   sincro    = false;
    int    largoTempo = 0;   // tempo#sincro: muestras de la ventana del pad que duran los tiempos
    void ponTempo (bool si, double e) noexcept
    {
        sincro = si;
        if (! si || ! std::isfinite (e) || e <= 0.0) { estira = 1.0; sincro = false; return; }
        pitchMode = true;   // tempo#sincro: el largo lo manda el tempo, no el tono
        estira    = juce::jlimit (0.25, 4.0, e);
    }
    double gLen      = 2048.0;  // grain length, output samples
    double gPhase    = 0.0;
    double gOffA     = 0.0, gOffB = 0.0;
    int    slot      = -1;
    std::uint32_t serial = 0;   // when this voice was started; lowest = oldest

    //  QUE TECLA LA DISPARO, en semitonos relativos al pad y ANTES de que el
    //  mapa de zonas le reste su raiz. Lo escribe `triggerPad` despues de
    //  `start`, por lo mismo que `gate`: es del DISPARO y no de la voz.
    //
    //  Existe porque un NoteOff soltaba todas las voces del pad: con un
    //  teclado tocando un acorde sobre un pad de instrumento, levantar un dedo
    //  apagaba las tres notas. Medido con cuatro notas y un dedo: quedaban 0
    //  de 4 donde tienen que quedar 3.
    int    nota      = 0;

    //  Y SI EL PEDAL LA ESTA AGUANTANDO. El NoteOff llego, pero el pedal de
    //  sostenido estaba pisado: la voz no se suelta y se marca, y al levantar
    //  el pedal se sueltan todas las marcadas de golpe.
    bool   retenida  = false;

    //  How hard this note was struck, kept for the life of the voice. It has
    //  to live here rather than being folded into the start gain, because the
    //  mixer retargets a sounding voice whenever a fader moves - and that
    //  would otherwise reset every note to full strength mid-flight.
    float  velocity  = 1.0f;

    //  EL ESCALON DE CAPA, DESHECHO. Ver `SampleBuffer::Zona::fuerza`. 1.0 es
    //  "no hay nada que deshacer", que es lo que vale toda voz que no toque un
    //  instrumento de `Sintes` - y por eso multiplicar por el es bit-identico.
    float  compensa  = 1.0f;
    int    winStart  = 1;      // playback window [winStart, winEnd) in samples
    int    winEnd    = 2;

    //  A DONDE VUELVE EL BUCLE, que no tiene por que ser el principio.
    //
    //  Hasta aqui un bucle daba la vuelta al inicio de la ventana, que es lo
    //  correcto para un trozo de break: lo que se repite es el trozo entero.
    //  Un INSTRUMENTO no: tiene un ataque que suena UNA vez -la pua, el
    //  martillo, el soplo- y un regimen que se repite mientras la nota dure.
    //  Volver al principio repetiria el ataque en cada vuelta, que es
    //  exactamente el sonido de un sampler mal hecho.
    //
    //  -1 = al principio de la ventana, o sea lo de siempre.
    int    loopFrom  = -1;

    //  EL FUNDIDO DE LOS BORDES DEL RECORTE, que no es la envolvente del pad.
    //
    //  ATAQUE y CAIDA son de la NOTA: cuentan desde que se golpea y desde que
    //  se suelta. Esto es del RECORTE: cuenta desde el borde de la ventana,
    //  este donde este dentro de la muestra. La diferencia se ve en un bucle,
    //  donde el ataque suena una vez y esto suena en cada vuelta, y en un
    //  troceado, donde lo que hay que suavizar es el sitio por el que se
    //  corto y no el momento en que se toco.
    //
    //  En MUESTRAS y no en fraccion del recorte: el chasquido de un corte dura
    //  lo que dura, y no mas porque el trozo sea largo. Cinco milisegundos
    //  quitan un corte en medio de un grave; en fraccion, esos mismos cinco
    //  milisegundos serian el 1% de un trozo y el 50% de otro.
    int    fadeInSamp  = 0;
    int    fadeOutSamp = 0;

    //  LA COSTURA DE UN BUCLE QUE NADIE FUNDIO (audio-dsp#23). Eran tres
    //  milisegundos de fundido a cada lado: sin chasquido, pero con un hueco de
    //  -7.4 dB por vuelta y con el golpe del primer tiempo entrando blando. Lo
    //  que chasquea no es la senal, es el ESCALON: al dar la vuelta se mide
    //  cuanto salta y se devuelve a cero en `kCoseMs`. La onda no baja de nivel.
    static constexpr double kCoseMs = 3.0;
    bool   cose     = false;
    int    coseLen  = 1, coseN = 0;
    float  coseInv  = 1.0f, coseL = 0.0f, coseR = 0.0f;
    void ponCostura (float dl, float dr, int hueco) noexcept
    {
        coseN   = juce::jlimit (1, coseLen, hueco);
        coseInv = 1.0f / (float) coseN;
        coseL   = dl;
        coseR   = dr;
    }
    float pesoCostura() const noexcept
    {
        const float x = (float) coseN * coseInv;
        return x * x * (3.0f - 2.0f * x);
    }

    float  gain      = 0.0f;
    float  target    = 0.0f;
    float  stepUp    = 0.0f;
    float  stepDown  = 0.0f;
    float  stepCtl   = 0.0f;   // volume-cut rate: fixed ~10 ms, not the attack

    //  LA SUELTA MUSICAL, QUE ES EXPONENCIAL Y VIVE APARTE DE `gain`.
    //
    //  Son dos cosas distintas que estaban en el mismo numero. `gain` es el
    //  NIVEL: la rampa anti-chasquido, el robo de voz y el corte de volumen, y
    //  los tres son lineales a proposito porque lo que hacen es llegar a un
    //  sitio en un tiempo fijo. La suelta de una NOTA no es eso: una cuerda, un
    //  martillo o un altavoz se apagan multiplicando, no restando, y una suelta
    //  lineal se oye como un corte al final -el ultimo tramo baja 20 dB en el
    //  mismo tiempo en que el primero bajo 1-.
    //
    //  Separarlo es lo que deja `steal()` y el corte de volumen BIT A BIT
    //  IGUALES: siguen restando sobre `gain` y este multiplicador se queda en
    //  1.0f exacto, que es neutro por construccion y no por aproximacion.
    //
    //  `sueltaMul` == 0 significa "suelta lineal de siempre", y es lo que pone
    //  `steal()` para recuperar su fundido fijo de 1.5 ms.
    float  envS      = 1.0f;
    float  sueltaMul = 0.0f;

    //  -80 dB y no cero: multiplicando no se llega nunca a cero, asi que hace
    //  falta un suelo por el que la voz se declare terminada y libere su hueco.
    //  A -80 dB no queda nada audible ni siquiera con 16 voces sumando.
    static constexpr float kSueltaSuelo = 1.0e-4f;

    //  LA S Y LA D QUE FALTABAN, sobre el mismo `envS`.
    //
    //  El generador escribia `amp = F.sostiene ? jmin(1, t/atk) : ad(...)`, o
    //  sea ataque y despues MANTENER A 1.0 clavado: las quince familias que
    //  sostienen no tenian ni caida ni sosten, y eso es lo que separa un
    //  organo -que se queda en 1.00- de un piano electrico -que cae a 0.32 en
    //  poco mas de un segundo y se queda ahi mientras aguantes-.
    //
    //  Y VA EN LA VOZ Y NO HORNEADO, que es una decision con dos cifras
    //  detras. Hornearla obligaria a rendir `pre >= atk + dec`, o sea hasta x5
    //  de memoria por pad -R9 lo cantaria-, y ademas seria falsa: dentro de un
    //  bucle se REINICIARIA en cada vuelta, que es exactamente el fallo que
    //  `congelaEn` existe para no tener.
    //
    //  `envD` es el EXCESO sobre el sosten, de 1 a 0, y `envS` se recompone de
    //  los dos. Con `caeMul` a cero -que es lo que vale toda muestra que no
    //  sea de `Sintes`- no se toca nada y `envS` se queda en 1.0f exacto.
    float  envD      = 1.0f;
    float  caeMul    = 0.0f;
    float  sostenN   = 1.0f;

    float  panL      = 0.7071f;   // equal-power pan gains, precomputed in start()
    float  panR      = 0.7071f;
    float  panTL     = 0.7071f;   // pan targets — retarget() moves these, render() slews
    float  panTR     = 0.7071f;

    //  EL ANCHO NO ES EL PAN, y por eso son dos numeros y no uno.
    //
    //  El pan dice DONDE esta el sonido y el ancho CUANTO ocupa. Se hacen en
    //  medio/lado -M=(L+R)/2, S=(L-R)/2, se escala S y se rehace- que es la
    //  unica forma de estrechar sin mover el centro: bajar un canal y subir el
    //  otro estrecharia y ademas desplazaria.
    //
    //  Y va ANTES del pan, no despues. Al reves, el pan ya ha metido señal en
    //  el lado -es lo que hace un pan- y el ancho la amplificaria: abrir el
    //  ancho de un pad panorámico se oiria como moverlo mas a la izquierda.
    //
    //  Uno es "como viene". Una muestra MONO tiene S = 0, asi que escalar el
    //  lado no puede hacer nada con ella: a esa se le fabrica el lado, ver
    //  `lado` y `Estereo::abre`.
    float  ancho     = 1.0f;
    float  anchoT    = 1.0f;

    //  Y LA LINEA DEL LADO FABRICADO, para la muestra de UN canal. Ver
    //  `Estereo::abre`: el lado es el propio sonido con `kAbreMs` de
    //  retardo, en muestras del APARATO y despues del antialias, asi que
    //  mide lo mismo suene la nota al tono que suene o venga la fuente a la
    //  frecuencia que venga. Mil veinticuatro son diez milisegundos hasta
    //  102.4 kHz; por encima el retardo se queda corto y se dice aqui. Se
    //  vacia en `start`, que una voz reciclada guarda la cola de la nota
    //  anterior, y solo el tramo que se usa.
    static constexpr int kAbreCap = 1024;
    float  abreBuf[kAbreCap] {};
    int    abreIdx   = 0;
    int    abreLen   = 1;
    //  Paso alto de dos polos a 300 Hz en el lado fabricado: el grave mono no se peina (audio-dsp#3).
    float  abreHpA = 0.0f, abreX1 = 0.0f, abreY1 = 0.0f, abreX2 = 0.0f, abreY2 = 0.0f;

    //  ESTEREO SE ESCALA, MONO SE ABRE. Es la unica rama del lado: con dos
    //  canales en la fuente `Estereo::ancho`; con uno, la linea y
    //  `Estereo::abre`. En las dos, DESPUES del antialias y ANTES del pan.
    inline void lado (float& l, float& r, bool fuenteEstereo) noexcept
    {
        if (fuenteEstereo) { Estereo::ancho (l, r, ancho); return; }
        const float d = abreBuf[abreIdx];
        abreBuf[abreIdx] = l;
        if (++abreIdx >= abreLen) abreIdx = 0;
        abreY1 = abreHpA * (abreY1 + d - abreX1);           abreX1 = d;
        abreY2 = abreHpA * (abreY2 + abreY1 - abreX2);      abreX2 = abreY1;
        const float retardada = abreY2;
        Estereo::abre (l, r, ancho, retardada);
    }

    //  EL PAN DE UN FICHERO ESTEREO ES UN GIRO Y NO UN BALANCE (pan#estereo): en el centro sale
    //  como esta grabado, y hacia un lado el canal que se va se SUMA al otro en vez de perderse.
    //  Mono sigue con su seno y coseno. Un instrumento es estereo y conserva su nivel de siempre.
    float nivelPan = 1.0f;
    inline void reparte (float* dL, float* dR, int i, float ge, float l, float r, bool fuenteEstereo) const noexcept
    {
        if (! fuenteEstereo || dR == nullptr)
        {
            dL[i] += ge * panL * l;
            if (dR != nullptr) dR[i] += ge * panR * r;
            return;
        }
        const float c = juce::jmin (1.0f, 2.0f * panL * panR);          // cos del giro
        const float s = panR * panR - panL * panL;                      // y su seno, con signo
        const float g = ge * nivelPan;
        dL[i] += g * (s >= 0.0f ? l * c : l - r * s);
        dR[i] += g * (s >= 0.0f ? r + l * s : r * c);
    }

    //  padGain is the pad's level (volume knob, mute, solo); vel is how hard
    //  this particular note was struck. They were one number, which is why
    //  every hit came out the same: there was nowhere to put the difference.
    void start (int slotIndex, float semitones, float padGain,
                double fSrc, double fSys,
                int startSamp, int endSamp, bool loopOn, bool rev, int srcLen,
                float pan = 0.0f, float attackMs = 2.0f, float releaseMs = 3.0f,
                bool keepLength = false, float vel = 1.0f,
                float fadeInMs = 0.0f, float fadeOutMs = 0.0f,
                int loopFromSamp = -1, float anchoPad = 1.0f,
                float sosten = 1.0f, float caeEnS = 0.0f,
                float compCapa = 1.0f) noexcept
    {
        slot     = slotIndex;
        winStart = juce::jlimit (1, juce::jmax (1, srcLen - 3), startSamp);
        winEnd   = juce::jlimit (winStart + 1, juce::jmax (winStart + 1, srcLen - 2), endSamp);
        loop     = loopOn;
        loopFrom = (loopFromSamp >= 0) ? juce::jlimit (winStart, winEnd - 1, loopFromSamp) : -1;
        reverse  = rev;

        ratio    = std::pow (2.0, (double) semitones / 12.0);
        estira   = 1.0; sincro = false;   // tempo#sincro: lo pone ponTempo despues de start
        glideQuedan = 0; glideMul = 1.0;   // LS6
        //  En MAGNITUD: quien decide el sentido es rev, no el signo de una
        //  frecuencia que ha salido de una cabecera. Con fSrc negativa la
        //  posicion caminaba HACIA ATRAS desde el principio de la ventana, y
        //  leer por debajo de winStart es leer fuera del buffer.
        timeStep = (rev ? -1.0 : 1.0) * (std::abs (fSrc) / juce::jmax (1.0, fSys));
        delta    = timeStep * ratio;

        //  UNA VOZ QUE NO AVANZA NO TERMINA NUNCA.
        //
        //  delta sale de la frecuencia que declara el fichero, y un fichero
        //  puede declarar cero - o algo que no es un numero -. Con delta = 0
        //  la posicion no se mueve, nunca llega al final de la ventana y la
        //  voz se queda sonando para siempre: ocupa su hueco, y a la octava
        //  vez el pad deja de responder. Con una frecuencia negativa sale un
        //  NaN que ademas envenena la salida.
        //
        //  Medido en Tests/StressTest: "frecuencia 0" dejaba una voz colgada
        //  y "frecuencia negativa" sacaba NaN. Ninguna de las dos puede pasar
        //  de aqui - y este es el sitio, porque es el unico por el que pasan
        //  TODOS los caminos: cargar, cortar, grabar y remuestrear.
        if (! std::isfinite (delta) || std::abs (delta) < 1.0e-9)
        {
            active = false;
            return;
        }
        //  delta puede ser negativa en reverso: lo que decide el plegado es su
        //  MAGNITUD, y updateAntiAlias mira delta directamente, asi que se le
        //  pasa ya en positivo por la unica via que hay - recalcular con el
        //  valor absoluto. Un pad al reves a +12 st se pliega igual que uno
        //  del derecho.
        { const double keep = delta; delta = std::abs (delta);
          updateAntiAlias (fSys, juce::jlimit (0.10f, 1.0f, vel)); delta = keep; }
        pos      = rev ? (double) (winEnd - 1) : (double) winStart;

        //  Los fundidos, en muestras de la FUENTE y no de la salida: se miden
        //  contra pos, que camina por el buffer de origen. A 44.1 kHz de fuente
        //  sonando en un aparato de 48, cinco milisegundos son 220 muestras de
        //  fuente y no 240 - y el borde que hay que suavizar esta en la fuente.
        //
        //  Y los dos se reparten la ventana, que es la regla de `Fundido` y ya
        //  no un tercio para cada uno escrito aqui. Ver alli el fallo con su
        //  cifra: 500 ms pedidos contra 21.7 aplicados.
        const double fSrcAbs = std::abs (fSrc) > 1.0 ? std::abs (fSrc) : juce::jmax (1.0, fSys);
        const double ventana = (double) juce::jmax (0, winEnd - winStart);
        double entra = 0.0, sale = 0.0;
        Fundido::reparte (fadeInMs  * 0.001 * fSrcAbs,
                          fadeOutMs * 0.001 * fSrcAbs, ventana, entra, sale);
        fadeInSamp  = (int) entra;
        fadeOutSamp = (int) sale;

        //  UN BUCLE SIN FUNDIDO CHASQUEA EN CADA VUELTA.
        //
        //  Al dar la vuelta, la senal salta del ultimo dato de la ventana al
        //  primero, y salvo que los dos valgan lo mismo -que no pasa nunca- eso
        //  es un escalon: un chasquido por vuelta, y a 120 BPM con un bucle de
        //  un compas son dos por segundo. Es el mismo problema que el corte de
        //  un trozo, que ya se arreglo con fundido, y por eso la solucion es la
        //  misma y no una nueva: si el pad esta en BUCLE y quien lo puso no
        //  eligio fundido, se cose el escalon. Ver `ponCostura`.
        //
        //  Tres milisegundos, que es lo que dura medio ciclo de 160 Hz: por
        //  debajo de eso ya no se tapa el salto de un grave.
        //  Y NO cuando la vuelta es a un punto interior: eso solo lo pide un
        //  instrumento de Sintes, y esos traen el fundido cruzado YA HORNEADO
        //  en la muestra - en la costura las dos mitades son la misma senal-.
        //  Ponerle encima el fundido de bordes bajaria el volumen en cada
        //  vuelta, que se oye como un temblor a la velocidad del bucle.
        cose    = loopOn && loopFrom < 0 && fadeInSamp == 0 && fadeOutSamp == 0;
        coseLen = juce::jmax (1, (int) (kCoseMs * 0.001 * fSys));
        coseN   = 0;

        //  45 ms grains: long enough that the crossfade does not buzz at the
        //  grain rate, short enough that the smearing stays inside a drum hit.
        pitchMode = keepLength;
        gLen      = juce::jmax (64.0, 0.045 * fSys);
        gPhase    = 0.0;
        gOffA     = 0.0;
        gOffB     = 0.0;

        // Equal-power pan law: pan in [-1, 1], 0 = centre.
        const float panAngle = (juce::jlimit (-1.0f, 1.0f, pan) * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
        panL = panTL = std::cos (panAngle);
        panR = panTR = std::sin (panAngle);

        //  Floored rather than allowed to reach zero: the softest playable
        //  tap has to make a sound, or the pad reads as broken.
        velocity  = juce::jlimit (0.10f, 1.0f, vel);

        //  Y LO QUE LA CAPA TRAIA HORNEADO SE DESHACE AQUI, en un factor
        //  aparte y NO dentro de `velocity`.
        //
        //  Dentro no cabe: `velocity` esta acotada a 1.0 -el suelo de 0.10
        //  existe para que el toque mas flojo suene- asi que subir la capa
        //  suave por ahi lo comeria el tope. Y ademas `velocity` decide el
        //  brillo (`updateAntiAlias`), que es la parte del toque que SI tiene
        //  que seguir siendo la de la nota. Son dos cosas y van en dos sitios.
        //
        //  A 1.0 -toda muestra que no salga de `Sintes`- no multiplica nada.
        compensa  = (compCapa > 0.0f) ? compCapa : 1.0f;

        target    = padGain * velocity * compensa;
        gain      = 0.0f;
        releasing = false;
        const double fadeIn  = juce::jmax (1.0, 0.001 * (double) juce::jmax (0.1f, attackMs)  * fSys);
        const double fadeOut = juce::jmax (1.0, 0.001 * (double) juce::jmax (0.1f, releaseMs) * fSys);
        stepUp    = (float) (target / fadeIn);
        stepDown  = (float) (target / fadeOut);
        stepCtl   = (float) (1.0 / juce::jmax (1.0, 0.010 * fSys));

        //  Y LA MISMA SUELTA, EXPONENCIAL. `releaseMs` es el t60 -el tiempo
        //  hasta -60 dB- y no el tiempo hasta cero, que multiplicando no
        //  existe: ln(1000) repartido entre las muestras que dura. Se calcula
        //  aqui, una vez por nota, y no por muestra.
        envS      = 1.0f;
        sueltaMul = (float) std::exp (-6.907755278982137 / fadeOut);

        //  Y la caida hacia el sosten, con la misma cuenta: el EXCESO sobre el
        //  sosten cae a la milesima en `caeEnS`. Un sosten a 1.0 no tiene
        //  exceso que bajar, asi que `caeMul` se queda en cero y esto no toca
        //  ni una muestra - que es lo que hace que todo lo que no sea un
        //  instrumento salga bit a bit igual.
        sostenN   = juce::jlimit (0.0f, 1.0f, sosten);
        envD      = 1.0f;
        caeMul    = (caeEnS > 0.0f && sostenN < 0.9995f)
                      ? (float) std::exp (-6.907755278982137
                                          / juce::jmax (1.0, (double) caeEnS * fSys))
                      : 0.0f;
        //  El ancho lo trae el disparo Y ademas se pone el destino, las dos
        //  cosas: una voz reciclada guarda el anchoT de la nota anterior, y sin
        //  esto el primer bloque de la nueva sonaria con el ancho de la vieja.
        ancho = anchoT = juce::jlimit (0.0f, 2.0f, anchoPad);
        abreLen = juce::jlimit (1, kAbreCap,
                                (int) std::lround (Estereo::kAbreMs * 0.001 * juce::jmax (1.0, fSys)));
        abreIdx = 0;
        std::fill (abreBuf, abreBuf + abreLen, 0.0f);
        abreHpA = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / juce::jmax (8000.0, (double) fSys));
        abreX1 = abreY1 = abreX2 = abreY2 = 0.0f;
        gate      = -1;          // el que dispara la pone si el paso lleva largo
        panPropio = false;       // idem: solo si el paso trae bloqueo de pan
        nota      = 0;           // idem: lo escribe triggerPad tras start
        //  Y SIN RETENER: una voz reciclada guarda la marca de la nota
        //  anterior, y sin esta linea la nota nueva se quedaria pisada al
        //  levantar un pedal que nunca la aguanto.
        retenida  = false;
        active    = true;
    }

    //  EL LARGO DE LA NOTA. Ver AudioEngine::setStepLen.
    //
    //  Un pad es un disparo: suena hasta que se acaba la muestra. Eso vale para
    //  percusion y no vale para lo demas - un bajo, un pad de cuerda, una voz -
    //  donde el largo de la nota es la mitad de lo que se escribe. La cuenta
    //  atras se pone al disparar y suelta la nota cuando llega a cero; -1 es
    //  "sin largo", que es como nace un pad y como sonaba todo hasta ahora.
    int gate = -1;              // muestras hasta soltar, -1 = suelta sola

    //  EL PAN DE ESTA VOZ ES SUYO, y no del pad.
    //
    //  `retarget` vuelve a leer el pan del pad UNA VEZ POR BLOQUE, para que un
    //  fader de la mesa mueva lo que ya esta sonando. Con el bloqueo de pan
    //  del paso eso lo deshace en el bloque siguiente: la voz nace a la
    //  izquierda y a los 2.7 ms esta donde diga el pad. Medido asi la primera
    //  vez - el bloqueo "no hacia nada" y hacia 128 muestras de algo.
    bool panPropio = false;

    void release() noexcept { releasing = true; }
    void kill()    noexcept { active = false; releasing = false; gain = 0.0f; gate = -1;
                              panPropio = false; loopFrom = -1;
                              envS = 1.0f; sueltaMul = 0.0f;
                              envD = 1.0f; caeMul = 0.0f; sostenN = 1.0f;
                              compensa = 1.0f; }

    // Voice steal: fast fixed declick fade (~1.5 ms) regardless of the pad's
    // musical release — used when the same pad retriggers and this instance
    // must get out of the way without a click.
    void steal (double fSys) noexcept
    {
        if (! active) return;
        releasing = true;
        stepDown  = (float) (juce::jmax (gain, 0.05f) / juce::jmax (1.0, 0.0015 * fSys));
        //  Y VUELVE A LA RESTA. Un robo de voz tiene que terminar en 1.5 ms
        //  exactos porque hay otra nota esperando su hueco; multiplicando no
        //  termina nunca y ademas heredaria el t60 del preset -hasta 2.2 s-,
        //  que es justo el hueco que el robo existe para liberar.
        sueltaMul = 0.0f;
    }

    // Control-rate update (once per block, audio thread): a looping/long voice
    // keeps following its pad's VOLUME and PAN instead of freezing the values
    // captured at start(). Gain ramps in render(); pan slews there too.
    void retarget (float g, float pan, float anchoPad = 1.0f) noexcept
    {
        if (! active || releasing) return;
        //  CON LA COMPENSACION DE CAPA, como en `start`. Sin ella el primer
        //  `retarget` -uno por bloque en toda voz que da vueltas- devolvia el
        //  escalon a los 5.8 ms de haberlo quitado.
        target = g * velocity * compensa;
        //  UNA VOZ QUE NACIO EN CERO TIENE QUE PODER SUBIR. `stepUp` sale de
        //  `target / ataque` en `start`, asi que un pad disparado muteado, con
        //  solo en otro o con el volumen a cero salia con paso CERO y se quedaba
        //  muda para siempre aunque luego se subiera (auditoria 2026-10,
        //  audio-dsp#1). Sube con la rampa de control de 10 ms, la misma que
        //  usa para bajar.
        if (stepUp <= 0.0f && target > 0.0f) stepUp = stepCtl;
        //  El ancho lo sigue SIEMPRE, como el volumen y a diferencia del pan
        //  bloqueado: un mando de la mesa tiene que mover lo que ya suena, y
        //  sin esto duraria 128 muestras - que es exactamente lo que le paso al
        //  bloqueo de pan antes de que Voice::panPropio existiera.
        anchoT = juce::jlimit (0.0f, 2.0f, anchoPad);
        //  El volumen SI lo sigue: un bloqueo de pan no puede dejar la voz
        //  sorda a la mesa de mezclas, que es otra cosa.
        if (panPropio) return;
        const float panAngle = (juce::jlimit (-1.0f, 1.0f, pan) * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
        panTL = std::cos (panAngle);
        panTR = std::sin (panAngle);
    }

    void render (juce::AudioBuffer<float>& out, int start, int num,
                 const SampleBuffer* sb) noexcept
    {
        if (! active || sb == nullptr || num <= 0)
            return;

        //  La cuenta atras del largo, A LA MUESTRA: si la nota acaba dentro del
        //  bloque, el bloque se parte ahi. Mirado por bloque soltaba al
        //  PRINCIPIO del bloque en que tocaba, y con 1024 una nota de 1500
        //  muestras duraba 1024 (audio-dsp#21).
        if (gate >= 0)
        {
            if (gate < num)
            {
                const int antes = gate;
                gate = -1;
                if (antes > 0) render (out, start, antes, sb);
                release();
                start += antes;
                num   -= antes;
                if (! active) return;
            }
            else
                gate -= num;
        }

        const int srcLen = sb->buffer.getNumSamples();
        const int srcCh  = sb->buffer.getNumChannels();
        if (srcLen < 4 || srcCh < 1) { active = false; return; }

        //  Clamp the window against THIS buffer once per block. The pad's
        //  sample can be swapped underneath a sounding voice, so the window
        //  captured at start() may no longer fit. Doing it here means the
        //  inner loop needs no per-sample safety test at all: inside
        //  [winStart, winEnd) the Hermite taps idx-1 .. idx+2 are provably in
        //  range, and that test used to run on every single sample.
        if (winStart < 1)          winStart = 1;
        if (winEnd   > srcLen - 2) winEnd   = srcLen - 2;
        if (winStart >= winEnd)    { active = false; return; }

        //  HASTA DONDE SE LEE ANTES DE DAR LA VUELTA, y por que no es lo mismo
        //  que el final de la ventana.
        //
        //  Sin bucle, la ultima posicion que existe es `winEnd - 1`: pasado eso
        //  no hay mas sonido. CON bucle hacia delante la muestra del indice
        //  `winEnd` SI existe -es, por definicion del bucle, la del punto de
        //  vuelta- asi que el tramo `[winEnd-1, winEnd)` es senal y no sobra.
        //  Pararse en `winEnd - 1` se saltaba ese tramo entero **una vez por
        //  vuelta**, que es un hueco de hasta una muestra a la cadencia del
        //  bucle: exactamente el defecto que esta tanda venia a quitar.
        //
        //  Quien escribe la muestra de `winEnd` -y la de `winEnd + 1`, que
        //  `hermite4` tambien mira- es `Sintes::kGuardas`. Y para todo lo demas
        //  el recorte global de arriba ya garantiza `winEnd <= srcLen - 2`, o
        //  sea que los dos indices caen dentro del buffer pase lo que pase.
        const bool   vueltaAdelante = loop && ! reverse;
        const double tope = (double) winEnd - (vueltaAdelante ? 0.0 : 1.0);

        if (pos < (double) winStart)   pos = (double) winStart;
        if (pos >= tope)               pos = (double) (winEnd - 1);

        const float* srcL = sb->buffer.getReadPointer (0);
        const float* srcR = (srcCh > 1) ? sb->buffer.getReadPointer (1) : nullptr;
        const int    outCh = out.getNumChannels();
        const bool   stereoOut = outCh > 1;
        float* dstL = out.getWritePointer (0, start);
        float* dstR = stereoOut ? out.getWritePointer (1, start) : nullptr;

        //  Pan glides to its target across exactly one block. The old version
        //  used a fixed per-sample coefficient, which made the glide twice as
        //  slow at 96 kHz as at 48 — a control whose speed depended on the
        //  sound card.
        nivelPan = sb->nZonas > 0 ? juce::MathConstants<float>::sqrt2 * 0.5f : 1.0f;
        const float panIncL = (panTL - panL) / (float) num;
        const float panIncR = (panTR - panR) / (float) num;
        const float anchoInc = (anchoT - ancho) / (float) num;

        //  CUANTO DEJA PASAR EL BORDE, para la posicion en la que se esta.
        //
        //  Coseno alzado y no una rampa recta: una rampa recta tiene un codo en
        //  cada punta -la pendiente salta de cero a su valor de golpe- y ese
        //  codo es una discontinuidad de la DERIVADA, que se oye como un
        //  chasquido mas suave pero se oye. El coseno alzado entra y sale con
        //  pendiente cero por los dos lados, que es lo que hace que un corte
        //  suene a que la nota empieza y no a que alguien la enchufo.
        //  Y EN EL ORDEN EN QUE SUENA: al reves, ENTRA es lo primero que se
        //  oye, que es el final de la ventana (audio-dsp#22).
        const bool hayFundido = (fadeInSamp > 0 || fadeOutSamp > 0);
        auto bordeGain = [this] (double p) noexcept -> float
        {
            float g = 1.0f;
            if (fadeInSamp > 0)
            {
                const double d = reverse ? (double) (winEnd - 1) - p : p - (double) winStart;
                if (d < (double) fadeInSamp)
                {
                    const float x = (float) juce::jlimit (0.0, 1.0, d / (double) fadeInSamp);
                    g *= 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x);
                }
            }
            if (fadeOutSamp > 0)
            {
                const double d = reverse ? p - (double) winStart : (double) (winEnd - 1) - p;
                if (d < (double) fadeOutSamp)
                {
                    const float x = (float) juce::jlimit (0.0, 1.0, d / (double) fadeOutSamp);
                    g *= 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x);
                }
            }
            return g;
        };

        //  Gain envelope and pan slew, identical in both modes.
        auto advanceEnvelope = [this] () noexcept -> bool
        {
            if (releasing)
            {
                //  DOS SUELTAS Y NO UNA. La musical multiplica -una cuerda o un
                //  altavoz se apagan asi- y la de servicio resta, porque lo que
                //  hace es llegar a cero en un tiempo fijo sin chasquear. Con
                //  `sueltaMul` a cero esto es, linea por linea, lo de antes.
                if (sueltaMul > 0.0f)
                {
                    envS *= sueltaMul;
                    if (envS <= kSueltaSuelo) { active = false; gain = 0.0f; envS = 0.0f; return false; }
                }
                else
                {
                    gain -= stepDown;
                    if (gain <= 0.0f) { active = false; gain = 0.0f; return false; }
                }
            }
            else
            {
                //  LA CAIDA HACIA EL SOSTEN, que es de la NOTA y por eso no
                //  cuelga de la rampa de `gain`: una nota puede estar cayendo
                //  hacia su sosten mientras un fader de la mesa la sube.
                if (caeMul > 0.0f && envD > 0.0f)
                {
                    envD *= caeMul;
                    if (envD < 1.0e-4f) envD = 0.0f;
                    envS = sostenN + (1.0f - sostenN) * envD;
                }

                if (gain < target)
                {
                    gain += stepUp;
                    //  Acabado el ataque, subir el volumen va con la rampa de
                    //  control: con la del ataque, un pad de dos segundos de
                    //  entrada tardaba dos segundos en obedecer al fader (audio-dsp#2).
                    if (gain >= target) { gain = target; stepUp = juce::jmax (stepUp, stepCtl); }
                }
                else if (gain > target)
                {
                    // A volume CUT is not a musical release: it used to fall
                    // at the pad's attack rate, so a pad with a one-second
                    // attack took a second to get quieter.
                    gain -= stepCtl;
                    if (gain < target) gain = target;
                }
            }
            return true;
        };

        //  TONE mode: the position still walks at real speed, and the pitch
        //  comes from two grains reading against it at the pitch ratio, half a
        //  grain apart, under triangular windows that sum to exactly one. Each
        //  head is re-anchored to the position when its own window is at zero,
        //  so the splice happens where it cannot be heard.
        if (pitchMode && std::abs (ratio - estira) > 1.0e-9)
        {
            const double lo = (double) winStart, hi = (double) (winEnd - 1);
            const double paso     = timeStep * estira;   // tempo#sincro
            const double drift    = timeStep * (ratio - estira);
            const double phaseInc = 1.0 / gLen;

            //  Which side of the playing position a grain reads from. Shifting
            //  UP the head runs ahead of the position, so it starts on it;
            //  shifting DOWN it runs behind, and starting on the position
            //  would send it looking for material BEFORE the sample begins -
            //  where it found the clamp instead and held one value for most of
            //  every grain. Starting a grain-span ahead and letting it fall
            //  back onto the position puts the ragged edge at the end of a
            //  sound instead of at its attack.
            const double gStart = (drift < 0.0) ? -drift * gLen : 0.0;
            if (juce::exactlyEqual (gPhase, 0.0) && juce::exactlyEqual (gOffA, 0.0) && juce::exactlyEqual (gOffB, 0.0))
                gOffA = gOffB = gStart;

            //  Where exactly the incoming grain starts. Restarting it at the
            //  nominal offset splices two copies of the same sound at an
            //  arbitrary phase, and when that phase lands near opposite the
            //  crossfade CANCELS: a sine dropped 33 dB an octave down while
            //  the same shift upwards came through untouched, purely because
            //  of where the numbers happened to fall.
            //
            //  So the start is chosen rather than assumed. Around the nominal
            //  point, take the offset whose material correlates best with what
            //  the outgoing grain is about to play - which is a plain
            //  autocorrelation of the source at that moment. The two grains
            //  then add instead of fighting, and the crossfade stops being a
            //  gamble. (This is WSOLA; the search is ~120 candidates twice per
            //  grain, a few hundred thousand multiplies a second per voice.)
            auto alignedStart = [&] (double outgoingOff) noexcept -> double
            {
                constexpr int N = 192;      // correlation window
                constexpr int S = 240;      // search radius, samples
                const int ref = (int) (pos + outgoingOff);
                if (ref < winStart || ref + N >= winEnd) return gStart;

                const int base = (int) (pos + gStart);
                const float* r = srcL + ref;

                //  The correlation itself. Four independent accumulators
                //  rather than one: floating-point addition is not
                //  associative, so a single running sum is a dependency chain
                //  the compiler is not allowed to vectorise or pipeline. Four
                //  chains it can do both to, and over 192 samples the
                //  precision difference is far below anything an argmax cares
                //  about. Float, not double, for the same reason - twice the
                //  lanes per register, and we are comparing candidates, not
                //  measuring anything.
                auto correlate = [r] (const float* c) noexcept
                {
                    float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
                    for (int k = 0; k < N; k += 4)
                    {
                        a0 += r[k]     * c[k];
                        a1 += r[k + 1] * c[k + 1];
                        a2 += r[k + 2] * c[k + 2];
                        a3 += r[k + 3] * c[k + 3];
                    }
                    return (a0 + a1) + (a2 + a3);
                };

                const auto usable = [&] (int d) noexcept
                {
                    const int a = base + d;
                    return a >= winStart && a + N < winEnd;
                };

                //  ...and the search, coarse then fine. Sweeping all 481
                //  offsets two at a time was 241 correlations for a surface
                //  whose peak is a period wide - far broader than the step. A
                //  pass at sixteen finds which period we are on and a pass at
                //  one lands on it: forty correlations instead of two hundred
                //  and forty, and the same answer.
                float best = -1.0e30f;
                int   bestD = 0;

                for (int d = -S; d <= S; d += 16)
                {
                    if (! usable (d)) continue;
                    const float acc = correlate (srcL + base + d);
                    if (acc > best) { best = acc; bestD = d; }
                }

                const int lo2 = juce::jmax (-S, bestD - 8);
                const int hi2 = juce::jmin ( S, bestD + 8);

                for (int d = lo2; d <= hi2; ++d)
                {
                    if (d % 16 == 0 || ! usable (d)) continue;   // the coarse pass had these
                    const float acc = correlate (srcL + base + d);
                    if (acc > best) { best = acc; bestD = d; }
                }

                return gStart + (double) bestD;
            };

            for (int i = 0; i < num; ++i)
            {
                if (! advanceEnvelope()) break;
                panL += panIncL;
                panR += panIncR;

                const double pA = juce::jlimit (lo, hi, pos + gOffA);
                const double pB = juce::jlimit (lo, hi, pos + gOffB);
                const double phB = (gPhase < 0.5) ? gPhase + 0.5 : gPhase - 0.5;
                const float  wA = grainWindow (gPhase);
                const float  wB = grainWindow (phB);

                const int   ia = (int) pA; const float fa = (float) (pA - (double) ia);
                const int   ib = (int) pB; const float fb = (float) (pB - (double) ib);

                float l = wA * hermite4 (fa, srcL, ia) + wB * hermite4 (fb, srcL, ib);
                float r = (srcR != nullptr)
                              ? wA * hermite4 (fa, srcR, ia) + wB * hermite4 (fb, srcR, ib)
                              : l;
                if (coseN > 0) { const float w = pesoCostura(); l += coseL * w; r += coseR * w; --coseN; }
                const float finL = l, finR = r;
                ancho += anchoInc;
                lado (l, r, srcR != nullptr);
                const float ge = (hayFundido ? gain * bordeGain (pos) : gain) * envS;
                reparte (dstL, dstR, i, ge, l, r, srcR != nullptr);

                pos   += paso;
                gOffA += drift;
                gOffB += drift;

                const double prevPhase = gPhase;
                gPhase += phaseInc;
                if (gPhase >= 1.0)                          { gPhase -= 1.0; gOffA = alignedStart (gOffB); }
                else if (gPhase >= 0.5 && prevPhase < 0.5)  { gOffB = alignedStart (gOffA); }

                if (reverse ? (pos < lo) : (pos > hi))
                {
                    if (! loop) { active = false; break; }
                    pos   = reverse ? hi : (loopFrom >= 0 ? (double) loopFrom : lo);
                    gOffA = gOffB = gStart;
                    if (cose)
                    {
                        const double p0 = juce::jlimit (lo, hi, pos + gStart);
                        const int    i0 = (int) p0;
                        const float  f0 = (float) (p0 - (double) i0);
                        const float  nl = hermite4 (f0, srcL, i0);
                        const float  nr = (srcR != nullptr) ? hermite4 (f0, srcR, i0) : nl;
                        ponCostura (finL - nl, finR - nr,
                                    (int) ((hi - lo) * 0.5 / juce::jmax (1.0e-6, std::abs (paso))));
                    }
                }
            }

            panL = juce::jlimit (0.0f, 1.0f, panL);
            panR = juce::jlimit (0.0f, 1.0f, panR);
            avanzaGlide (num);   // LS6 en TONO, por bloque
            return;
        }

        int i = 0;

        while (i < num && active)
        {
            const double step = reverse ? -delta : delta;   // always positive magnitude
            // How far to the edge of the window, and therefore how many
            // samples can run before anything needs deciding again.
            const double dist = reverse ? (pos - (double) winStart)
                                        : (tope - pos);
            if (dist <= 0.0)
            {
                if (! loop) { active = false; break; }

                //  A LOOP NEEDS SOMEWHERE TO GO.
                //
                //  When the window is a single sample - winEnd == winStart + 1,
                //  which a four-frame file or a trim dragged shut both produce -
                //  dist is zero at the wrap point too, so resetting pos and
                //  continuing arrives back here with nothing changed. That is
                //  not a glitch, it is an infinite loop INSIDE THE AUDIO
                //  CALLBACK: the block never returns, the stream never feeds,
                //  and the app is silent and then killed for not responding.
                //
                //  Two samples is the floor for anything that can advance. Below
                //  it the voice stops, which is the honest answer to "loop this
                //  one sample forever".
                if (winEnd - winStart < 2) { active = false; break; }

                //  Y LA VUELTA CONSERVA LA PARTE FRACCIONARIA.
                //
                //  Esto era `pos = (double) loopFrom`, un ENTERO, y con ello se
                //  tiraba la fraccion que la lectura traia. Con cualquier nota
                //  que no caiga clavada en una raiz -o sea casi todas- cada
                //  vuelta metia un salto de fase de hasta una muestra entera.
                //
                //  Lo que costaba, con su cifra: en la raiz +24 el periodo son
                //  91.7 muestras, asi que una muestra de salto es un indice de
                //  modulacion de 2*pi/91.7 = 0.0685 rad. La primera banda lateral
                //  vale J1(0.0685)/J0(0.0685) = 0.0343, o sea **-29.3 dB por
                //  debajo del fundamental, a la cadencia del bucle**. Eso es
                //  literalmente «se oye la vuelta».
                //
                //  Restar el largo en vez de asignar el principio conserva la
                //  fraccion y la fase sigue siendo continua. El `while` cubre el
                //  caso de un `delta` mayor que el cuerpo entero.
                const double salia = pos;   // donde iba a leer si la onda siguiera
                auto cosido = [&] () noexcept
                {
                    if (! cose) return;
                    auto lee = [srcLen] (const float* y, double p) noexcept
                    {
                        p = juce::jlimit (1.0, (double) (srcLen - 3), p);
                        const int k = (int) p;
                        return hermite4 ((float) (p - (double) k), y, k);
                    };
                    const float w  = coseN > 0 ? pesoCostura() : 0.0f;
                    const float dl = lee (srcL, salia) - lee (srcL, pos) + w * coseL;
                    const float dr = srcR != nullptr ? lee (srcR, salia) - lee (srcR, pos) + w * coseR : dl;
                    ponCostura (dl, dr, (int) ((double) (winEnd - winStart) * 0.5 / juce::jmax (1.0e-6, std::abs (delta))));
                };

                if (reverse)
                {
                    //  Y con la fraccion, como hacia delante.
                    const double vuelta = (double) (winEnd - 1 - winStart);
                    while (pos <= (double) winStart) pos += vuelta;
                    cosido();
                    continue;
                }

                //  Y EL LARGO ES `winEnd - destino` Y NO UNO MENOS.
                //
                //  El cuerpo tiene EXACTAMENTE ese numero de muestras: la que
                //  vendria en `winEnd` es la de `destino` -eso es lo que el
                //  fundido cruzado construye, y lo que `Sintes::kGuardas`
                //  escribe-. Restar una menos adelanta la lectura **una muestra
                //  por vuelta**, que no mueve el nivel ni un decibelio y por eso
                //  la regla del rizo no lo veia: a las cinco vueltas el bucle ya
                //  iba cinco muestras por delante del cuerpo pegado a mano. Lo
                //  caza la regla «la vuelta no salta de fase», que compara las
                //  dos señales muestra a muestra y pide **-60 dB**.
                const double destino = (loopFrom >= 0) ? (double) loopFrom : (double) winStart;
                const double largo   = (double) winEnd - destino;
                if (largo <= 0.0) { pos = destino; continue; }
                while (pos >= (double) winEnd) pos -= largo;
                //  Y NUNCA POR DEBAJO DEL DESTINO: `hermite4` lee `y[idx-1]`, asi
                //  que un `pos` por delante del principio del cuerpo saldria del
                //  buffer. Es la misma guarda que ya protege el arranque.
                if (pos < destino) pos = destino;
                cosido();
                continue;
            }

            //  CUANTAS MUESTRAS CABEN SIN VOLVER A DECIDIR, y el techo es
            //  ESTRICTO: `ceil` y no `+1`. Con el `+1` la ultima muestra del
            //  tramo podia caer JUSTO en `tope`, y con bucle hacia delante eso
            //  es `pos == winEnd`: `hermite4` leeria `winEnd + 2` y ahi solo hay
            //  dos guardas. Con `ceil`, `(run-1)*step < dist` siempre, o sea
            //  `pos < tope` siempre, y los cuatro puntos caen dentro.
            int run = (int) std::ceil (dist / step);
            if (run > num - i) run = num - i;
            if (glideQuedan > 0) run = juce::jmin (run, 16);   // LS6 el tono se mueve cada 16 muestras
            if (run < 1)       run = 1;
            const int i0 = i;

            for (int k = 0; k < run; ++k, ++i)
            {
                if (! advanceEnvelope()) break;

                panL += panIncL;
                panR += panIncR;

                const int   idx  = (int) pos;
                const float frac = (float) (pos - (double) idx);

                //  A mono sample is the normal case for a drum hit, and the
                //  old code ran the four-point interpolation twice over the
                //  identical data to fill two identical channels.
                float l = hermite4 (frac, srcL, idx);
                float r = (srcR != nullptr) ? hermite4 (frac, srcR, idx) : l;
                if (coseN > 0) { const float w = pesoCostura(); l += coseL * w; r += coseR * w; --coseN; }
                if (aaCoef < 1.0f)
                {
                    aaL += aaCoef * (l - aaL);   l = aaL;
                    aaR += aaCoef * (r - aaR);   r = aaR;
                }
                //  DESPUES del antialias y ANTES del pan. Ver `ancho`.
                ancho += anchoInc;
                lado (l, r, srcR != nullptr);
                const float ge = (hayFundido ? gain * bordeGain (pos) : gain) * envS;
                reparte (dstL, dstR, i, ge, l, r, srcR != nullptr);

                pos += delta;
            }
            avanzaGlide (i - i0);
        }

        panL = juce::jlimit (0.0f, 1.0f, panL);
        panR = juce::jlimit (0.0f, 1.0f, panR);
        ancho = juce::jlimit (0.0f, 2.0f, ancho);
    }

private:
    //  Trapezoid, not triangle. Two heads reading the same source a fixed
    //  distance apart comb-filter each other wherever they overlap, and a
    //  triangular pair overlaps ALL the time - on a held note the two copies
    //  can land half a period out and cancel, which is heard as the pitch
    //  wandering rather than as a shift. This holds one head alone at full
    //  gain for most of its turn and crosses over in a tenth of a grain, so
    //  the interference exists only in that sliver. The pair still sums to
    //  exactly one everywhere.
    static constexpr double kXFade = 0.03;
    static inline float grainWindow (double p) noexcept
    {
        if (p < kXFade)         return (float) (p / kXFade);
        if (p < 0.5)            return 1.0f;
        if (p < 0.5 + kXFade)   return (float) (1.0 - (p - 0.5) / kXFade);
        return 0.0f;
    }

    static inline float hermite4 (float frac, const float* y, int idx) noexcept
    {
        const float ym1 = y[idx - 1];
        const float y0  = y[idx];
        const float y1  = y[idx + 1];
        const float y2  = y[idx + 2];
        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }
};
