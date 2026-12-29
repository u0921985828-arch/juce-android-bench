#pragma once

#include <cstdlib>
#include <JuceHeader.h>
#include "SampleBuffer.h"
#include "Fabrica.h"
#include <array>
#include <cmath>
#include <vector>

// ============================================================================
//  Kits — los sesenta y cuatro sonidos con los que la app abre.
//
//  ABRIR UNA CAJA DE RITMOS VACIA NO ES ABRIR UNA CAJA DE RITMOS. Lo primero
//  que hace cualquiera al abrir un sampler es GOLPEAR, y si el primer golpe no
//  suena la app ya ha perdido. Cuatro bancos de dieciseis, y cada banco una
//  maquina distinta: eso convierte "cambiar de banco" en una decision musical
//  y no en pasar de pagina.
//
//    A  ACUSTICA  la bateria de toda la vida. Donde va la mano sola.
//    B  MAQUINA   la caja de ritmos de los ochenta.
//    C  TEXTURA   lo que no es un golpe: siseos, subidas, impactos, viento.
//    D  TONOS     bajos, acordes, pinchazos y colchones.
//
//  SE SINTETIZAN, NO SE EMPAQUETAN: sesenta y cuatro WAV decentes son entre
//  ocho y quince megas dentro de un APK que pesa catorce, y cada muestra
//  grabada arrastra de quien es. Generarlos cuesta cero bytes de instalacion y
//  son nuestros.
//
// ----------------------------------------------------------------------------
//  COMO SE HACE CADA UNO esta en `Fabrica.h` (las piezas: capas, modos, unisono,
//  mesa y sala) y en `FabricaSonidos.h` (las sesenta y cuatro recetas). Aqui
//  queda lo de despues: EL NIVEL.
//
//  Normalizar al pico se oia como «mucha ganancia»: un charles dura 40 ms y un
//  bombo 400, y con el mismo PICO el bombo mete diez veces mas energia al oido.
//  Se iguala por SONORIDAD -la curva K de la norma- y el pico se limita despues,
//  asi que suenan igual de fuertes AL OIDO y queda margen para cuatro a la vez.
//
//  `detail` son las piezas sueltas con las que `Sintes.cpp` hace los instrumentos.
// ============================================================================
namespace Kits
{
    static constexpr int kNumBanks    = 4;
    static constexpr int kPadsPerBank = 16;
    static constexpr int kNumSounds   = kNumBanks * kPadsPerBank;   // 64
    static constexpr double kRate     = 48000.0;

    //  A CUARENTA Y OCHO Y NO A CUARENTA Y CUATRO. El aparato abre a 48 kHz en
    //  practicamente cualquier movil, asi que a 44.1 cada golpe pasaba por el
    //  remuestreador de Voice - interpolacion de Hermite sobre un transitorio,
    //  que es justo donde peor se porta. A la misma frecuencia que el
    //  dispositivo, delta vale 1 y la muestra se lee TAL CUAL.
    static constexpr float kTargetLufsish = 0.055f;   // energia ponderada objetivo
    static constexpr float kCeiling       = 0.80f;    // techo de pico: margen para tocar varios
    static constexpr float kKnee          = 0.55f;    // donde empieza a doblarse en vez de cortarse

    inline const char* bankName (int bank)
    {
        static const char* n[kNumBanks] = { "ACUSTICA", "MAQUINA", "TEXTURA", "TONOS" };
        return n[juce::jlimit (0, kNumBanks - 1, bank)];
    }

    namespace detail
    {
        //  Semilla fija por sonido: tienen que ser LOS MISMOS en cada arranque
        //  y en cada telefono, o un proyecto guardado suena distinto al abrirlo.
        struct Rng
        {
            juce::Random r;
            explicit Rng (int seed) : r (seed) {}
            float operator()() noexcept { return r.nextFloat() * 2.0f - 1.0f; }
        };

        //  FILTRO DE VARIABLE DE ESTADO, topologia TPT.
        //
        //  Dos polos, resonancia de verdad y estable hasta muy cerca de
        //  Nyquist - que es donde un biquad directo se va de las manos y donde
        //  viven los barridos de esta tabla. Da los tres tipos a la vez, que es
        //  justo lo que hace falta cuando un mismo sonido quiere banda para el
        //  cuerpo y alto para el aire.
        //
        //  Y LLEVA SU PROPIA TASA, que no es una comodidad sino una guarda.
        //
        //  `set` leia `kRate` directamente, y eso estaba bien mientras todo se
        //  rendia a 48 kHz. Desde que la sintesis corre a 4x, un `Svf` que no
        //  sepa a que tasa vive **filtra cuatro veces mas abajo de lo que dice**:
        //  un paso bajo pedido en 8 kHz corta en 2. El sintoma no es un ruido ni
        //  un fallo, es que TODO SUENA APAGADO, y no hay nada en la salida que
        //  lo cante. Por eso la tasa es un miembro con su defecto puesto y
        //  `prepara` la cambia: quien se olvide de llamarla se queda en 48 kHz,
        //  que es el valor con el que esta casa ha funcionado siempre.
        struct Svf
        {
            float ic1 = 0.0f, ic2 = 0.0f, g = 0.0f, k = 2.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
            double fs = kRate;

            void prepara (double tasa) noexcept { fs = juce::jmax (1000.0, tasa); }

            void set (double hz, float q) noexcept
            {
                const double f = juce::jlimit (20.0, fs * 0.49, hz);
                g  = (float) std::tan (juce::MathConstants<double>::pi * f / fs);
                k  = 1.0f / juce::jmax (0.05f, q);
                a1 = 1.0f / (1.0f + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
            }

            //  Devuelve los tres a la vez: paso bajo, banda y alto.
            void process (float x, float& lo, float& bp, float& hi) noexcept
            {
                const float v3 = x - ic2;
                const float v1 = a1 * ic1 + a2 * v3;
                const float v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1;
                ic2 = 2.0f * v2 - ic2;
                lo = v2; bp = v1; hi = x - k * v1 - v2;
                if (! std::isfinite (ic1) || ! std::isfinite (ic2)) { ic1 = ic2 = 0.0f; lo = bp = hi = 0.0f; }
            }
            float lp (float x) noexcept { float a,b,c; process (x,a,b,c); return a; }
            float bpf (float x) noexcept { float a,b,c; process (x,a,b,c); return b; }
            float hp (float x) noexcept { float a,b,c; process (x,a,b,c); return c; }
        };

        //  POLYBLEP: la correccion de un flanco.
        //
        //  Un salto vertical entre dos muestras trae armonicos hasta el
        //  infinito, y todo lo que pasa de Nyquist vuelve doblado y cae
        //  inarmonico. Sumar este polinomio en las dos muestras que rodean el
        //  salto redondea el flanco justo lo que hace falta: quita la mayor
        //  parte del doblez por tres multiplicaciones y una rama.
        inline float polyBlep (double t, double dt) noexcept
        {
            if (t < dt)            { const double x = t / dt;        return (float) (x + x - x * x - 1.0); }
            if (t > 1.0 - dt)      { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
            return 0.0f;
        }

        //  Diente de sierra y cuadrada, las dos limitadas en banda.
        inline float sawBl (double phase01, double inc) noexcept
        {
            return (float) (2.0 * phase01 - 1.0) - polyBlep (phase01, inc);
        }
        inline float sqrBl (double phase01, double inc) noexcept
        {
            float s = (phase01 < 0.5) ? 1.0f : -1.0f;
            s += polyBlep (phase01, inc);
            const double h = phase01 + 0.5 >= 1.0 ? phase01 - 0.5 : phase01 + 0.5;
            s -= polyBlep (h, inc);
            return s;
        }

        inline float env (float t, float tau) noexcept { return std::exp (-t / juce::jmax (0.0005f, tau)); }

        inline float ad (float t, float atk, float tau) noexcept
        {
            const float a = (atk <= 0.0f) ? 1.0f : juce::jmin (1.0f, t / atk);
            return a * env (juce::jmax (0.0f, t - atk), tau);
        }

        //  Saturacion SUAVE. tanh(x) con x pequeno es casi x; el problema era
        //  llamarlo con 2.2x, que ya es un distorsionador. Aqui redondea picos
        //  y no cambia el timbre.
        inline float soft (float x) noexcept
        {
            if (! std::isfinite (x)) return 0.0f;
            return x - (x * x * x) * 0.16666667f + (x * x * x * x * x) * 0.008f;
        }

        //  CUANTA APERTURA LLEVA UN REPARTO, y por que no es 1.0.
        //
        //  Repartir del -1 al +1 pone las piezas de las puntas EN UN SOLO
        //  CANAL, y como esas piezas no estan correlacionadas entre si, la suma
        //  en mono se cae 3 dB. Se midio: METALES MUTED BR daba **-3.05 dB**
        //  contra un liston de -1.5. Con 0.85 el ancho sigue siendo ancho -la
        //  correlacion de CUERDAS queda en 0.73, muy por debajo del 0.98 que
        //  exige la regla- y la perdida en mono baja a **-0.66 dB**.
        //
        //  Con 0.85 todavia quedaban tres por debajo del liston -COROS BASS CH
        //  a -2.15 dB, COLCHONES VOICES a -1.78 y METALES BRASS a -1.47-, asi
        //  que baja a 0.72; y con 0.72 aun quedaba METALES MUTED BR -que lleva
        //  la desafinacion al maximo, o sea tres pulsos sin nada en comun- a
        //  -1.78 dB. 0.62.
        static constexpr double kApertura = 0.62;

        //  Y LA CORRELACION DEL AIRE, que es la otra mitad del mismo numero.
        //
        //  Dos sorteos independientes dan correlacion CERO y eso son -3.01 dB
        //  exactos al sumarse en mono, por muy bien repartidos que esten los
        //  osciladores: en las nueve formas con soplo mandaba el ruido. Lo que
        //  se hace es lo que hace una sala: una parte COMUN y una parte propia,
        //  con la correlacion escrita. Y sube a 0.80 por lo medido: en las
        //  familias donde el soplo manda -COROS BASS CH, VIENTOS- era el ruido y
        //  no el reparto lo que se llevaba la perdida en mono por delante. Con
        //  0.80 el aire puro pierde 0.46 dB al sumarse y sigue sonando a dos
        //  microfonos y no a uno.
        static constexpr float kCorrAire = 0.80f;

        //  CUANTO DE UNA PIEZA SUENA EN ESTE CANAL, y como se hace el ancho.
        //
        //  La regla entera es una: **lo que ya es plural se reparte; lo que es
        //  singular saca el ancho del ruido y de las envolventes**. Seis
        //  parciales de un platillo no necesitan que nadie invente nada, solo
        //  que salgan de sitios distintos del disco.
        //
        //  Lo que NO se hace, y va escrito porque es lo primero que sale:
        //   · retardo entre canales — es un peine en cuanto alguien escucha en
        //     mono, y un groovebox se toca en el altavoz de un telefono;
        //   · todo-paso de fase aleatoria — es el coro barato, y se oye;
        //   · copiar y desafinar — eso es un chorus, no un sonido ancho.
        //
        //  Potencia constante, y con la raiz de dos delante a proposito: una
        //  pieza CENTRADA (x = 0) sale con ganancia 1.0 en los dos canales, o
        //  sea exactamente lo que salia en mono, y una pieza abierta del todo
        //  reparte la misma energia en un solo lado.
        //
        //  Vive aqui y no en `Sintes` porque los dos lo usan y `Sintes` ya hace
        //  `using namespace Kits::detail`: *una regla duplicada que no se
        //  contrasta son dos reglas*.
        inline float ladoDe (int canal, double x) noexcept
        {
            const double a = juce::MathConstants<double>::pi * 0.25
                           * (1.0 + juce::jlimit (-1.0, 1.0, x));
            return (float) ((canal == 1) ? std::sin (a) : std::cos (a))
                 * juce::MathConstants<float>::sqrt2;
        }

        //  EL AIRE DE UN CANAL: una parte comun y una propia. Ver `kCorrAire`.
        //
        //  `comun()` aparte, para lo que NO es señal: la cadencia de un crujido
        //  de vinilo o el instante de un grano son SUCESOS, no ruido, y tienen
        //  que caer en el mismo sitio en los dos canales -es el mismo surco y es
        //  la misma bolita-. Lo que cambia es el ruido de debajo. Sorteandolos
        //  del flujo mezclado, ademas, la distribucion dejaria de ser uniforme y
        //  la densidad de la maraca cambiaria sin que nadie lo pidiera.
        struct Aire
        {
            Rng   comun, propio;
            float k = 1.0f, s = 0.0f;

            Aire (int semilla, int canal, bool ancho)
                : comun (semilla), propio (semilla ^ (canal == 1 ? 0x5F3A : 0x2D19))
            {
                if (ancho) { k = std::sqrt (kCorrAire); s = std::sqrt (1.0f - kCorrAire); }
            }

            float operator()() noexcept
            {
                const float a = comun(), b = propio();
                return (s > 0.0f) ? (k * a + s * b) : a;
            }
            //  El sorteo COMUN, sin mezclar: mismo valor en los dos canales.
            float suceso() noexcept { const float a = comun(); propio(); return a; }
        };
    }

    //  LAS SESENTA Y CUATRO RECETAS viven en `FabricaSonidos.h`. Aqui solo el nombre.
    inline const char* nombre (int index) { return Fabrica::kSonidos[juce::jlimit (0, kNumSounds - 1, index)].nombre; }

    //  CUANTO HAY QUE SUBIR ESTO PARA QUE SUENE COMO LOS DEMAS.
    //
    //  Separada de aplicarla porque hay dos clientes que la necesitan por
    //  distinto: un sonido de fabrica se mide y se corrige a si mismo, y un
    //  instrumento de Sintes son DIEZ zonas que tienen que compartir una sola
    //  ganancia -sacada de la zona de referencia- o la capa suave saldria tan
    //  alta como la fuerte y el instrumento dejaria de responder al toque.
    //  Dos caminos que se igualan por su cuenta se separan; este es el unico.
    //
    // ------------------------------------------------------------------
    //  IGUALAR POR SONORIDAD, NO POR PICO, Y CON LA CURVA DE LA NORMA.
    //
    //  Al mismo PICO un charles de 40 ms y un bombo de 400 suenan a
    //  volumenes completamente distintos, porque el oido integra energia y
    //  no mira el maximo. Y con los sesenta y cuatro a 0.89 de pico, dos
    //  pads a la vez ya estaban en 0 dBFS: de ahi el "suena con mucha
    //  ganancia".
    //
    //  Se pondera con la curva K de BS.1770 - repisa de agudos de segundo
    //  orden mas paso alto de segundo orden - y los coeficientes son los
    //  publicados PARA 48 kHz, que es exactamente a lo que se genera aqui:
    //  a otra frecuencia habria que recalcularlos y dejarian de ser exactos.
    //
    //  Y se mide sobre la VENTANA DE 400 ms MAS SONORA, no sobre el fichero
    //  entero. Un vinilo de tres segundos con cuatro chasquidos sueltos
    //  tiene una energia media ridicula y cada chasquido revienta: medido
    //  entero salia "flojo" y se le subia el volumen hasta que los
    //  chasquidos pegaban. Lo que se compara es como suena EL GOLPE, que es
    //  lo que se oye al tocar el pad.
    inline float gananciaSonoridad (const float* d, int len)
    {
        if (d == nullptr || len <= 0) return 1.0f;

        struct Biquad
        {
            double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            double operator() (double x) noexcept
            {
                const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                return std::isfinite (y) ? y : 0.0;
            }
        };
        //  Los dos de la norma, a 48 kHz.
        Biquad shelf { 1.53512485958697, -2.69169618940638, 1.19839281085285,
                      -1.69065929318241,  0.73248077421585 };
        Biquad hpf   { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };

        const int win = juce::jmin (len, (int) (kRate * 0.400));
        double run = 0.0, best = 0.0;
        std::vector<double> sq ((size_t) len);
        for (int n = 0; n < len; ++n)
        {
            const double k = hpf (shelf ((double) d[n]));
            sq[(size_t) n] = k * k;
            run += sq[(size_t) n];
            if (n >= win) run -= sq[(size_t) (n - win)];
            if (n >= win - 1) best = juce::jmax (best, run);
        }
        if (win >= len) best = juce::jmax (best, run);

        const float loud = (float) std::sqrt (best / juce::jmax (1, win));
        return (loud > 1.0e-7f) ? kTargetLufsish / loud : 1.0f;
    }

    //  LA MISMA, PARA DOS CANALES, y no es la media de dos llamadas.
    //
    //  BS.1770 suma las ENERGIAS de los canales y saca UNA raiz: promediar dos
    //  sonoridades daria otro numero en cuanto los dos canales no midan lo
    //  mismo, que es justo el caso en cuanto hay ancho. Y devuelve **una sola
    //  ganancia para los dos**: dos ganancias distintas moverian la imagen de
    //  sitio, o sea que la igualacion por sonoridad se convertiria en un
    //  panoramico que nadie pidio.
    //
    //  Y sale +3.01 dB mas alta que la mono para la misma señal duplicada, que
    //  es la cuenta de la norma y no un error: dos canales con lo mismo suenan
    //  el doble de energia. Por eso lo que se compara entre zonas es la
    //  ganancia estereo contra la estereo, nunca una contra la otra.
    inline float gananciaSonoridad (const float* l, const float* r, int len)
    {
        if (l == nullptr || r == nullptr || len <= 0) return 1.0f;

        struct Biquad
        {
            double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            double operator() (double x) noexcept
            {
                const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                return std::isfinite (y) ? y : 0.0;
            }
        };
        Biquad shelfL { 1.53512485958697, -2.69169618940638, 1.19839281085285,
                       -1.69065929318241,  0.73248077421585 };
        Biquad hpfL   { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
        Biquad shelfR = shelfL, hpfR = hpfL;

        const int win = juce::jmin (len, (int) (kRate * 0.400));
        double run = 0.0, best = 0.0;
        std::vector<double> sq ((size_t) len);
        for (int n = 0; n < len; ++n)
        {
            const double a = hpfL (shelfL ((double) l[n]));
            const double b = hpfR (shelfR ((double) r[n]));
            sq[(size_t) n] = a * a + b * b;
            run += sq[(size_t) n];
            if (n >= win) run -= sq[(size_t) (n - win)];
            if (n >= win - 1) best = juce::jmax (best, run);
        }
        if (win >= len) best = juce::jmax (best, run);

        const float loud = (float) std::sqrt (best / juce::jmax (1, win));
        //  El objetivo se sube 3.01 dB -la raiz de dos- para que una señal
        //  duplicada en los dos canales salga al MISMO nivel que salia en mono.
        //  Sin esto los 384 instrumentos bajarian de golpe 3 dB respecto a la
        //  fabrica, que sigue siendo mono.
        const float objetivo = kTargetLufsish * juce::MathConstants<float>::sqrt2;
        return (loud > 1.0e-7f) ? objetivo / loud : 1.0f;
    }

    //  El techo, DESPUES de la sonoridad: al reves, el limitador decidiria
    //  cuanto suena cada cosa. 0.80 deja margen para tocar cuatro pads a la vez
    //  sin llegar al limitador del master, y lo que se pase se dobla en vez de
    //  cortarse.
    //
    //  `rampas` es false cuando esto son varias zonas pegadas: la rampa de
    //  entrada y la de salida son de los BORDES del sonido, y en un buffer de
    //  diez zonas los bordes de las ocho de en medio no son bordes de nada.
    inline void aplicaGanancia (float* d, int len, float g, bool rampas = true)
    {
        if (d == nullptr || len <= 0) return;

        //  Un cuarto de milesima: quita el escalon y deja entero el golpe del palo.
        const int aIn  = rampas ? juce::jmin (len / 8, (int) (kRate * 0.00025)) : 0;
        const int aOut = rampas ? juce::jmin (len / 4, (int) (kRate * 0.004)) : 0;
        for (int n = 0; n < len; ++n)
        {
            float x = d[n] * g;
            //  Doblar, no cortar: un transitorio que se pasa del techo se
            //  redondea y conserva su sonoridad, en vez de arrastrar al
            //  sonido entero seis decibelios hacia abajo.
            if (std::abs (x) > kKnee)
            {
                const float sgn = (x < 0.0f) ? -1.0f : 1.0f;
                const float over = (std::abs (x) - kKnee) / (1.0f - kKnee);
                x = sgn * (kKnee + (kCeiling - kKnee) * std::tanh (over));
            }
            if (aIn  > 0 && n < aIn)         x *= (float) n / (float) aIn;
            if (aOut > 0 && n >= len - aOut) x *= (float) (len - n) / (float) aOut;
            d[n] = juce::jlimit (-0.99f, 0.99f, x);
        }
    }

    //  LA PUERTA: `Fabrica::rinde` da el sonido hecho y aqui se le pone el nivel.
    //
    //  Es una funcion PURA de su indice: se llama desde cuatro hebras a la vez.
    //  `estereo` lo decide la gama del aparato, que la conoce la app. Lo que nace
    //  en un canal -bombos, bajos, el sub- se guarda en uno: un grave que no esta
    //  clavado en el centro se pierde al sumarse en el altavoz de un telefono.
    inline SampleBuffer::Ptr render (int index, bool estereo = true)
    {
        Fabrica::Tira l, r;
        Fabrica::rinde (index, estereo, l, r);
        const int  len = (int) l.size();
        const bool dos = ! r.empty();

        SampleBuffer::Ptr sb = new SampleBuffer();
        sb->sourceSampleRate = kRate;
        sb->buffer.setSize (dos ? 2 : 1, len);
        float* dL = sb->buffer.getWritePointer (0);
        std::copy (l.begin(), l.end(), dL);
        float* dR = dL;
        if (dos) { dR = sb->buffer.getWritePointer (1); std::copy (r.begin(), r.end(), dR); }

        //  Y LA MISMA GANANCIA A LOS DOS, medida sumando energias como manda
        //  BS.1770. Ver `gananciaSonoridad` de dos canales.
        const float g = dos ? gananciaSonoridad (dL, dR, len) : gananciaSonoridad (dL, len);
        aplicaGanancia (dL, len, g);
        if (dos) aplicaGanancia (dR, len, g);
        return sb;
    }
}
