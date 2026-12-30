#include "Sintes.h"
#include "Grabados.h"
#include "Diezmador.h"

#include <cmath>
#include <cstring>
#include <vector>
#include <thread>
#include <atomic>

// ============================================================================
//  Sintes — la parte que suena. Ver Sintes.h para el porque de las zonas.
// ============================================================================
namespace Sintes
{
    using namespace Kits::detail;
    static constexpr double kRate = Kits::kRate;

    //  LA TASA A LA QUE SE GENERA, que no es a la que se guarda.
    //
    //  Ver `Diezmador.h` para el porque entero. El resumen con su cifra: PIANO
    //  ELEC / GLASS pone el modulador de su FM en 14.65 kHz en la raiz +24, y su
    //  banda lateral de orden dos caia plegada en 18.7 kHz DENTRO de la muestra.
    //  Generando a 4x cabe, y el diezmador la tira antes de guardar.
    static constexpr int    kOs     = Diezmador::kOs;
    static constexpr double kRender = kRate * (double) kOs;

    //  DOS MUESTRAS DE GUARDA DETRAS DE CADA ZONA QUE DA VUELTAS.
    //
    //  El cuerpo del bucle tiene periodo exacto `bucleFin - bucleIni`: el
    //  fundido cruzado hace que la muestra que vendria en `bucleFin` sea la de
    //  `bucleIni`. Pero esa muestra NO ESTABA ESCRITA: lo que hay en el indice
    //  `bucleFin` es la primera muestra de la zona siguiente, o sea otra octava.
    //  Y `hermite4` lee `idx-1 .. idx+2`, asi que la ultima fraccion de muestra
    //  antes de dar la vuelta se interpolaba contra material de otra nota.
    //
    //  Medido contra **el mismo cuerpo pegado ocho veces a mano** -que es la
    //  señal que un bucle continuo tiene que dar por definicion-: con las dos
    //  guardas, el largo de vuelta arreglado en `Voice` y el tope de lectura en
    //  `winEnd`, la diferencia cae a **-96.2 dB** contra un liston de -60, y de
    //  las 240 640 muestras solo una difiere -y es de la referencia-. Sin las
    //  guardas, la ultima fraccion antes de la vuelta se interpolaba contra la
    //  octava de al lado.
    //
    //  Dos y no una porque `hermite4` mira dos por delante. No son una copia de
    //  la continuacion cruda -`tmp[zonaLen + k]`- sino de **la cabeza ya
    //  fundida** (`tmp[pre + k]`), que es la muestra que la vuelta va a leer de
    //  verdad: en `k = 0` las dos coinciden por construccion, en `k = 1` ya no.
    //  El numero vive en Sintes.h, que tambien lo usa Grabados.

    //  EL RUIDO SE SORTEA A LA TASA DE SALIDA Y SE MANTIENE.
    //
    //  Lo primero que sale es generarlo a 4x y compensar los 6.02 dB que el
    //  diezmado le quita. Se hizo, y la medida lo tumbo: el patron a 16x llama
    //  al sorteo dieciseis veces por muestra y el producto cuatro, asi que **el
    //  ruido de los dos no es el mismo ruido** y la regla del pliegue medía esa
    //  diferencia en vez del pliegue. Medido en PIANO ELEC / GLASS: mediana
    //  **+3.11 dB** de exceso con el sonido ya identico -rms 0.523070 contra
    //  0.523068-, o sea que todo el exceso era la semilla.
    //
    //  Sorteado a 48 kHz y mantenido entre medias, el flujo de la semilla es
    //  funcion pura del indice de SALIDA: el mismo ruido a cualquier factor, sin
    //  compensacion que ajustar y sin una constante que la regla pueda estar
    //  midiendo por error. El escalon del mantenedor le mete su propia caida
    //  -3.9 dB en 24 kHz- y es la MISMA a los dos factores, asi que no entra en
    //  la comparacion.
    //
    //  Y ademas es lo correcto por si solo: el ruido de un instrumento es aire y
    //  raspado, no material de banda ancha hasta 96 kHz.
    struct RuidoMantenido
    {
        //  EL AIRE DE LOS DOS CANALES NO ES EL MISMO AIRE, PERO TAMPOCO SON DOS.
        //  Ver `Kits::detail::kCorrAire` y `Kits::detail::Aire`: la correlacion
        //  se declara, no sale a cero por descuido.
        Aire  r;
        int   paso = 1, quedan = 0;
        float v = 0.0f;

        RuidoMantenido (int semilla, int canal, bool ancho, double fs)
            : r (semilla, canal, ancho), paso (juce::jmax (1, (int) std::lround (fs / kRate))) {}

        float operator()() noexcept
        {
            if (quedan <= 0) { v = r(); quedan = paso; }
            --quedan;
            return v;
        }
    };

    #include "SintesTabla.inc"
    #include "SintesMandos.inc"

    static_assert (sizeof (kMandosDeForma) / sizeof (kMandosDeForma[0]) == kFamilias,
                   "una fila de mas o de menos pone los nombres de una forma en la de al lado");

    const Familia* tabla() { return kTabla; }

    // ------------------------------------------------------------------------
    //  LOS DOCE POR INDICE. Escrito UNA vez: la ficha, el fichero de proyecto y
    //  la puerta acotada preguntan los tres por aqui, y con doce ramas en cada
    //  sitio la tercera es la que un dia se escribe con el indice cambiado.
    // ------------------------------------------------------------------------
    float valor (const Preset& r, int i)
    {
        switch (i)
        {
            case 0: return r.p1;      case 1:  return r.p2;
            case 2: return r.p3;      case 3:  return r.p4;
            case 4: return r.atk;     case 5:  return r.dec;
            case 6: return r.rel;     case 7:  return r.brillo;
            case 8: return r.sosten;  case 9:  return r.caeEn;
            case 10: return r.sens;   case 11: return r.escala;
            default: return 0.0f;
        }
    }

    void ponValor (Preset& r, int i, float v)
    {
        switch (i)
        {
            case 0: r.p1 = v; break;       case 1:  r.p2 = v; break;
            case 2: r.p3 = v; break;       case 3:  r.p4 = v; break;
            case 4: r.atk = v; break;      case 5:  r.dec = v; break;
            case 6: r.rel = v; break;      case 7:  r.brillo = v; break;
            case 8: r.sosten = v; break;   case 9:  r.caeEn = v; break;
            case 10: r.sens = v; break;    case 11: r.escala = v; break;
            default: break;
        }
    }

    bool mandosRehechos (int familia) noexcept
    {
        switch (kTabla[juce::jlimit (0, kFamilias - 1, familia)].forma)
        {
            case fBajo: case fSub: case fPluck: case fLead: case fFm: case fSync: return false;
            default: return true;
        }
    }

    const char* mando (int familia, int i)
    {
        if (! juce::isPositiveAndBelow (i, kMandos)) return "";
        if (i >= 4) return kMandosComunes[i - 4];
        const int f = juce::jlimit (0, kFamilias - 1, familia);
        return kMandosDeForma[(int) kTabla[f].forma][i];
    }

    // ------------------------------------------------------------------------
    //  EL RECORRIDO SE DERIVA DE LA TABLA, en dos poblaciones. Ver Sintes.h.
    //
    //  Se calcula una vez y se guarda: son 16 x 8 numeros y esto lo pregunta el
    //  maquetado de la ficha, o sea muchas veces por segundo.
    // ------------------------------------------------------------------------
    Rango rango (int familia, int i)
    {
        //  Y CON LA INICIALIZACION DEL LENGUAJE Y NO CON UN BOOLEANO. Esto lo
        //  pregunta el maquetado de la ficha -hilo de mensajes- y tambien
        //  `acota`, que corre dentro de `sintetiza`, o sea en el hilo del
        //  cargador: un `static bool hecha` es una carrera entre los dos, con
        //  la tabla a medio llenar durante el par de microsegundos que dura.
        //  Un `static` de funcion con inicializador SI lo garantiza el
        //  lenguaje desde C++11.
        struct Tabla { Rango r[kFamilias][kMandos]; };
        static const Tabla tablaRango = []
        {
            Tabla t {};
            //  Los OCHO comunes, de las 384: significan lo mismo en las
            //  veinticuatro formas, asi que su limite es musical y no de la forma.
            //  Eran cuatro; los otros cuatro -sosten, cae en, sens y escala-
            //  entran por la misma puerta y sin una rama que los distinga: lo
            //  unico que hace falta es que `kMandos - 4` sea el numero.
            constexpr int kComunes = kMandos - 4;
            Rango comun[kComunes];
            for (int k = 0; k < kComunes; ++k) comun[k] = { 1.0e30f, -1.0e30f };
            for (int f = 0; f < kFamilias; ++f)
                for (int pz = 0; pz < kPresets; ++pz)
                    for (int k = 0; k < kComunes; ++k)
                    {
                        const float v = valor (kTabla[f].p[pz], 4 + k);
                        comun[k].lo = juce::jmin (comun[k].lo, v);
                        comun[k].hi = juce::jmax (comun[k].hi, v);
                    }

            for (int f = 0; f < kFamilias; ++f)
            {
                //  Y los cuatro de forma, de las dieciseis filas de SU familia.
                for (int k = 0; k < 4; ++k)
                {
                    Rango r { 1.0e30f, -1.0e30f };
                    for (int pz = 0; pz < kPresets; ++pz)
                    {
                        const float v = valor (kTabla[f].p[pz], k);
                        r.lo = juce::jmin (r.lo, v);
                        r.hi = juce::jmax (r.hi, v);
                    }
                    //  UN MANDO QUE NO SE MUEVE ES PEOR QUE NO TENERLO, y una
                    //  familia cuyas dieciseis filas escriben el mismo numero
                    //  dejaria el suyo clavado. Hoy no pasa en ninguna de las
                    //  sesenta y cuatro -medido- y esto es lo que hace que una
                    //  fila nueva no pueda crearlo sin que nadie se entere.
                    if (r.hi - r.lo < 1.0e-6f) r.hi = r.lo + juce::jmax (1.0e-3f, std::abs (r.lo));
                    t.r[f][k] = r;
                }
                for (int k = 0; k < kComunes; ++k) t.r[f][4 + k] = comun[k];
            }
            return t;
        }();

        const int f = juce::jlimit (0, kFamilias - 1, familia);
        return juce::isPositiveAndBelow (i, kMandos) ? tablaRango.r[f][i] : Rango { 0.0f, 1.0f };
    }

    Preset acota (int familia, const Preset& r)
    {
        Preset out = r;
        for (int i = 0; i < kMandos; ++i)
        {
            const auto ra = rango (familia, i);
            const float v = valor (r, i);
            //  Un NaN de un fichero a medio escribir no lo tapa un jlimit:
            //  comparar con NaN siempre es falso. Es la misma barrera que ya
            //  esta en `Voice::start` y en `fastTanh`.
            ponValor (out, i, std::isfinite (v) ? juce::jlimit (ra.lo, ra.hi, v) : ra.lo);
        }
        return out;
    }

    juce::String nombreDe (int familia, int preset)
    {
        const int f = juce::jlimit (0, kFamilias - 1, familia);
        const int p = juce::jlimit (0, kPresets  - 1, preset);
        return juce::String (kTabla[f].nombre) + " " + kTabla[f].p[p].nombre;
    }

    //  LAS CUATRO CATEGORIAS Y EL ORDEN DE MENU. Ver la declaracion.
    //
    //  El reparto es por FUENTE y no por registro: donde nace el sonido, que es
    //  lo que alguien busca cuando abre el menu -«un piano», «algo de cuerda»-.
    //  Por registro saldria BAJOS con CUERDA PULS y SUBS con MAZOS, que es una
    //  lista de graves y no una familia de instrumentos.
    //
    //  ARCO Y PUA y no «CUERDAS»: CUERDAS es el nombre de UNA de las cuatro que
    //  contiene, y una categoria que se llama igual que su primera fila no se
    //  lee como categoria.
    namespace
    {
        const char* const kCatNombres[kCategorias] =
            { "SINTESIS", "TECLAS", "ARCO Y PUA", "SOPLO Y METAL" };

        //  Indices de `kTabla`, en el orden en que se enseñan.
        constexpr int kOrden[kFamilias] =
        {
            0, 1, 9, 5, 16, 17,      // SINTESIS      BAJOS SUBS LEADS COLCHONES FM SYNC
            2, 3, 13, 12, 18, 19,    // TECLAS        PIANO ELEC ORGANOS CLAVES MAZOS PIANOS ACORDEON
            4, 6, 11, 15, 20, 21,    // ARCO Y PUA    CUERDAS PLUCKS CUERDA PULS ARPAS SITAR CELLOS
            14, 10, 8, 7, 22, 23     // SOPLO Y METAL VIENTOS COROS METALES CAMPANAS CANAS TUBOS
        };

        //  Y la vuelta, que es la que contesta `categoriaDe`. Se deriva de
        //  `kOrden` en vez de escribirse: dos tablas que dicen lo mismo son dos
        //  reglas, y la que se quede vieja pondria un nombre en el grupo
        //  equivocado sin que nada falle.
        int catDe (int familia)
        {
            for (int i = 0; i < kFamilias; ++i)
                if (kOrden[i] == familia) return i / (kFamilias / kCategorias);
            return 0;
        }
    }

    const char* const* categorias()      { return kCatNombres; }
    const int*         ordenDeMenu()     { return kOrden; }
    int                categoriaDe (int familia)
    {
        return catDe (juce::jlimit (0, kFamilias - 1, familia));
    }

    namespace
    {
        //  Pulso limitado en banda a partir de DOS sierras. Es el mismo truco
        //  que ya usa sqrBl para el caso ancho=0.5, generalizado: dos sierras
        //  desplazadas se restan y lo que queda es un pulso con su polyBLEP
        //  puesto en los dos flancos.
        inline float pulsoBl (double ph, double inc, double ancho) noexcept
        {
            const double h = (ph + ancho >= 1.0) ? ph + ancho - 1.0 : ph + ancho;
            return sawBl (ph, inc) - sawBl (h, inc);
        }

        //  DESAFINACIONES DESIGUALES, Y FASES DESIGUALES.
        //
        //  Cuatro osciladores separados por la MISMA cantidad de cents baten
        //  todos con el mismo periodo, asi que cada cierto tiempo se ponen en
        //  contrafase a la vez y la suma se cae a casi nada. Medido en el motor
        //  con COLCHONES PWM PAD: una nota sostenida bajaba **35.5 dB** entre su
        //  maximo y su minimo, o sea que desaparecia sola cada segundo y medio.
        //  No era el bucle - era el pad batiendo consigo mismo.
        //
        //  Con separaciones inconmensurables los batidos no coinciden nunca y el
        //  hueco mas profundo es mucho mas corto. Es lo que hace una supersaw de
        //  verdad, y por eso no basta con "repartir del -1 al +1".
        constexpr float kDesigual[8] =
            { 0.0f, -1.000f, 0.618f, -0.414f, 0.883f, -0.732f, 0.271f, -0.947f };

        //  Y CENTRADO, que es lo que faltaba y lo que el banco encontro.
        //
        //  Estos ocho numeros son inconmensurables a proposito -ver arriba- pero
        //  NO SUMAN CERO, y cada familia usa un trozo distinto: los siete
        //  primeros suman -0.374, los cuatro primeros -0.796 y los tres primeros
        //  -0.382. O sea que el conjunto entero sale desafinado EN BLOQUE, tanto
        //  mas cuanta mas dispersion tenga el preset. Medido: **CUERDAS -11
        //  cents en la raiz** y **COLCHONES +14**, con un liston de 5.
        //
        //  No se toca la tabla -los batidos son lo que son- sino que se le resta
        //  la media del TROZO QUE SE USA, que es lo unico que deja el centro del
        //  conjunto donde dice la nota. Un instrumento once cents bajo no suena
        //  mal solo: suena mal CONTRA los demas.
        inline float desigual (int k, int n) noexcept
        {
            float media = 0.0f;
            for (int i = 0; i < n; ++i) media += kDesigual[i];
            return kDesigual[juce::jlimit (0, 7, k)] - media / (float) juce::jmax (1, n);
        }

        //  CUANTO DE UNA PIEZA SUENA EN ESTE CANAL, y como se hace el ancho.
        //
        //  La regla entera es una: **lo que ya es plural se reparte; lo que es
        //  singular saca el ancho del ruido y de las envolventes**. Siete
        //  sierras desafinadas no necesitan que nadie invente nada, solo que se
        //  sienten en sitios distintos del atril.
        //
        //  Lo que NO se hace, y va escrito porque es lo primero que sale:
        //   · retardo entre canales — es un peine en cuanto alguien escucha en
        //     mono, y un groovebox se toca en el altavoz de un telefono;
        //   · todo-paso de fase aleatoria — es el coro barato, y se oye;
        //   · copiar y desafinar — eso es un chorus, no un instrumento ancho.
        //
        //  Potencia constante, y con la raiz de dos delante a proposito: una
        //  pieza CENTRADA (x = 0) sale con ganancia 1.0 en los dos canales, o
        //  sea **exactamente lo que salia en mono**, y una pieza abierta del
        //  todo reparte la misma energia en un solo lado. Sin la raiz de dos,
        //  poner ancho bajaria el volumen de todo el instrumento 3 dB.
        inline float ladoDe (int canal, double x) noexcept
        {
            const double a = juce::MathConstants<double>::pi * 0.25
                           * (1.0 + juce::jlimit (-1.0, 1.0, x));
            return (float) ((canal == 1) ? std::sin (a) : std::cos (a))
                 * juce::MathConstants<float>::sqrt2;
        }

        //  LAS DOS FORMAS QUE SE QUEDAN EN MONO, BIT A BIT, y por que.
        //
        //  Un grave descorrelado pierde hasta 3 dB al sumarse en mono -que es lo
        //  que hace el altavoz de un telefono, y un groovebox se toca ahi- y
        //  ademas mueve de sitio el unico elemento que tiene que estar clavado
        //  en el centro. No es una excepcion a la regla del ancho: es una regla
        //  con su propio liston (`r >= 0.9999` y perdida en mono 0.00 dB).
        inline bool monoDeVerdad (Forma f) noexcept { return f == fBajo || f == fSub; }

        //  A QUE VELOCIDAD VA EL LFO DE ESTA FAMILIA, escrito UNA vez.
        //
        //  Estaba metido dentro de cada rama del `switch` -`5.6 / fs` en el
        //  organo, `P.p3 / fs` en las cuerdas...- y ahora hacen falta DOS sitios
        //  mas que lo sepan: el que cuadra el largo del bucle con su periodo y
        //  el que decide si se congela. Escrito en tres sitios serian tres
        //  reglas, y la que se quedara vieja dejaria un bucle cuadrado contra
        //  una velocidad que el generador ya no usa.
        //
        //  Cero significa «esta forma no lleva LFO».
        inline double lfoHzDe (Forma forma) noexcept
        {
            return forma == fLead ? 4.2 : 0.0;              // y las grabadas llevan el suyo en `Grabados`
        }

        inline float limita (float x) noexcept
        {
            return soft (juce::jlimit (-2.5f, 2.5f, x));
        }

    }

    // ------------------------------------------------------------------------
    //  UNA ZONA: una raiz y una capa.
    //
    //  `capa` no es un volumen. La capa suave abre el filtro menos de la mitad
    //  y baja el indice de FM, asi que lo que cambia es el TIMBRE - que es lo
    //  que hace que un piano electrico responda al toque en vez de sonar igual
    //  mas bajo. La prueba lo mide con dos numeros por esto mismo.
    // ------------------------------------------------------------------------
    //  EL GENERADOR, A LA TASA QUE SE LE DIGA.
    //
    //  `fs` entra POR ARGUMENTO y no por miembro ni por constante, que es la
    //  misma razon ya escrita en `Voice::updateAntiAlias`: *un orden que hay que
    //  respetar es un fallo esperando*. Y ademas hace que la auditoria pueda
    //  pedir el MISMO generador a 16x para usarlo de patron sin una sola rama
    //  nueva — una rama aparte para el patron mediria la rama y no el producto.
    //  Y `canal` -0 izquierda, 1 derecha- porque el ANCHO SE GENERA, no se
    //  procesa. Ver `ladoDe`: cada forma reparte SUS PROPIAS piezas entre los
    //  dos lados, asi que un canal es una pasada entera del generador con otro
    //  reparto y otra semilla de ruido. Cuesta el doble de tiempo de sintesis y
    //  esa era la decision; lo que no cuesta es una sola multiplicacion en el
    //  hilo de audio, porque `Voice` ya sabia leer dos canales.
    //  Hasta donde puede desviarse la pila de FM, en Hz. Ver `indiceFm`.
    static constexpr double kDesvioFm = 26000.0;

    static void rindeCrudo (float* d, int len, const Familia& F, const Preset& P,
                            double hz, int capa, int semilla, float congelaEn,
                            double fs, double lfoHz = -1.0, int canal = 0)
    {
        //  DOS SEMILLAS DE RUIDO, que es la descorrelacion mas honesta que hay:
        //  el aire de los dos canales no es el mismo aire. En las nueve formas
        //  con ruido esto es TODO el ancho que hace falta, y no cuesta nada.
        //
        //  BAJOS y SUBS se quedan con la misma: ver `monoDeVerdad`.
        const bool  anchoOk = ! monoDeVerdad (F.forma);
        RuidoMantenido rnd (semilla, canal, anchoOk, fs);

        //  EL LFO, CUADRADO O CONGELADO. Ver `largoBucle` para el porque.
        //
        //  Quien llama puede pasar la velocidad ya CUADRADA con el largo del
        //  bucle -de modo que el cuerpo sea periodico tambien para el LFO- y un
        //  cero significa CONGELADO. Sin argumento se usa la de la tabla, que es
        //  lo que quieren las siete formas que no sostienen.
        const double lfoUsa = (lfoHz >= 0.0) ? lfoHz : lfoHzDe (F.forma);
        const double incLfo = lfoUsa / fs;
        Svf f1, f2, f3;
        //  SIN ESTO EL FILTRO CORTA CUATRO VECES MAS ABAJO de lo que se le pide
        //  y todo suena apagado sin que nada lo cante. Ver `Kits::detail::Svf`.
        f1.prepara (fs); f2.prepara (fs); f3.prepara (fs);

        //  LA CAPA ES UNA FRACCION Y NO UNA BANDERA.
        //
        //  Con `duro = (capa == 1)` la tercera capa habria salido identica a la
        //  segunda -y el banco lo habria cantado como dos zonas iguales-. Los
        //  cuatro numeros se interpolan entre los MISMOS extremos que tenian:
        //  `cap = 0` da exactamente la suave de antes y `cap = 1` la fuerte, asi
        //  que las dos puntas del recorrido no se mueven y lo unico que aparece
        //  es el escalon del medio.
        const float cap    = (kCapas > 1) ? (float) capa / (float) (kCapas - 1) : 1.0f;
        //  LA FUERZA INTERPOLA EN GEOMETRICO Y NO EN LINEAL, y la razon es que
        //  el oido cuenta en decibelios. Lineal, 0.52 -> 0.76 -> 1.00 son
        //  **+3.3 dB y luego +2.4**: el primer escalon se lleva el 57 % del
        //  recorrido y el segundo el 43, o sea que la tercera capa reparte peor
        //  de lo que podria. Geometrico, 0.52 -> 0.721 -> 1.00 son +2.85 y
        //  +2.85, clavados.
        const float fuerza = 0.52f * std::pow (1.0f / 0.52f, cap);
        //  Y LOS TRES DE TIMBRE, EN GEOMETRICO TAMBIEN. Con la fuerza
        //  geometrica y estos lineales seguian saliendo escalones de 82 y 85 %
        //  del recorrido en CLAVES y CUERDA PULS, que son las dos familias donde
        //  el nivel lo pone el CONTENIDO -cuanta cuerda se excita, cuanto pulso
        //  pasa el paso banda- y no la ganancia. El oido cuenta en razones para
        //  todo, no solo para el volumen.
        const float brillo = P.brillo * (0.45f * std::pow (1.0f / 0.45f, cap));
        const float indice = 0.42f * std::pow (1.0f / 0.42f, cap);
        //  Y EL TERCER MANDO DE LA CAPA, que hizo falta despues de medir: en
        //  media familia el filtro no puede cambiar el timbre porque no hay
        //  nada que filtrar -un seno, tres parciales, ocho barras- y con la
        //  capa metida solo en el corte, seis familias median centroide x1.00.
        //  Esto escala el CONTENIDO: armonicos de mas, ruido de mas, parciales
        //  de mas. Ver Tests/instr.py, que mide las dos cosas a la vez.
        const float capaMix = 0.30f * std::pow (1.0f / 0.30f, cap);

        //  LA PILA DE FM BAJA EL INDICE ARRIBA DEL TECLADO, como todo sinte de FM.
        //  Con dos moduladores en cadena la frecuencia instantanea se va a
        //  `I*(p1 + 0.55*I*p3)` veces la nota: en CLANG son 357, y dos octavas
        //  arriba eso son 373 kHz contra los 192 a los que se rinde. Lo que no
        //  cabe se dobla: +33 dB de mas en 1,6 kHz, medido contra 16x. El techo
        //  se cuenta con la tasa del PRODUCTO y no con la de este rendido, que
        //  si no el patron de la prueba seria otro sonido.
        const float indiceFm = [&]
        {
            const double I = (double) (P.p2 * indice);
            const double q = 0.55 * I * I * (double) P.p3, l = I * (double) P.p1;
            const double cabe = kDesvioFm / hz;
            if (F.forma != fFm || q + l <= cabe) return (float) I;
            const double k = q > 1.0e-9 ? (std::sqrt (l * l + 4.0 * q * cabe) - l) / (2.0 * q) : cabe / l;
            return (float) (I * k);
        }();

        const double inc  = hz / fs;

        //  El estado del quita-continua. Ver abajo, donde se aplica.
        const float dcR = (float) (1.0 - juce::MathConstants<double>::twoPi * 5.0 / fs);
        float dcX = 0.0f, dcY = 0.0f;

        //  EL TECHO DE PARCIALES NO SUBE CON LA TASA, y eso es una decision.
        //
        //  `nyq` valia `kRate * 0.48` y lo primero que sale es ponerlo en
        //  `fs * 0.48`. No vale: un parcial por encima de la banda util es CPU
        //  tirada -el diezmador lo va a borrar- y uno que caiga DENTRO de la
        //  transicion del filtro saldria a medio volumen segun el numero de
        //  taps, o sea que el timbre dependeria del largo del filtro. El limite
        //  lo pone un numero con razon -la banda de paso, que es el Nyquist del
        //  render entre el orden de `soft()`- y no la pared de un filtro.
        const double nyq  = Diezmador::bandaHz (kRate);

        double ph = 0.0, ph2 = 0.0, ph3 = 0.0, ph4 = 0.0, phm = 0.0, lfo = 0.0;

        //  LA SEGUNDA VOZ DE UN LEAD: la octava, y la quinta solo en FIFTHS. Una quinta puesta en los dieciseis
        //  convertia cualquier melodia en organo de feria. El preset se lee de la semilla, que es su identidad.
        const double voz3 = (F.forma == fLead && (semilla - 1) / 91 % 97 == 4) ? 1.498307 : 2.0;
        double phU[2] { 0.37, 0.71 };                                       // y las dos sierras de al lado de un pluck

        //  LA MUESTRA ANTERIOR DEL PORTADOR DE FM. De las veinticuatro formas es
        //  la unica que necesita su propia salida de vuelta: un operador que se
        //  modula a si mismo pasa de seno a sierra de forma continua, y eso no
        //  hay indice ni filtro que lo imite. Vive aqui y no dentro del `case`
        //  porque el `switch` se ejecuta una vez por muestra.
        float fbFm = 0.0f;
        //  La vuelta tarda lo mismo a cualquier tasa: una muestra del producto,
        //  que a 16x son cuatro. Contada en muestras, el patron de la prueba era
        //  OTRO operador y cuatro decibelios de timbre pasaban por pliegue.
        const int   fbTarda = juce::jlimit (1, 8, (int) std::lround (fs / kRender));
        const float fbPolo  = (float) (1.0 - std::pow (0.5, juce::jmin (1.0, kRender / fs)));
        float fbCola[8] {}; int fbPos = 0;

        for (int n = 0; n < len; ++n)
        {
            const float t = (float) n / (float) fs;

            //  LO QUE SOSTIENE, SOSTIENE DE VERDAD.
            //
            //  Cuadrar el bucle en ciclos enteros arreglo la FASE y dejo un
            //  bache de 9.5 dB en el bajo. El resto no era la fase: era que la
            //  envolvente del FILTRO seguia cayendo dentro del bucle, asi que
            //  cada vuelta reiniciaba el barrido - un "wah" a la velocidad del
            //  bucle, que es exactamente lo que se oye como "hace cosas raras".
            //
            //  Desde el punto de bucle las envolventes se CONGELAN: de ahi en
            //  adelante el sonido es estacionario y la vuelta no cambia nada.
            //  El ataque suena una vez, que es lo que un ataque es.
            //
            //  Los LFO siguen con el tiempo de verdad: un colchon que deja de
            //  moverse deja de ser un colchon, y para su desfase esta el
            //  fundido cruzado - que ahora si puede hacer su trabajo, porque ya
            //  no tiene que tapar una contrafase.
            const float te = (congelaEn > 0.0f) ? juce::jmin (t, congelaEn) : t;
            float v = 0.0f;

            //  La envolvente de amplitud. Lo que SOSTIENE sube y se queda: el
            //  final lo pone la nota (Voice::gate) y no la muestra, que es
            //  justo lo que separa un instrumento de un golpe.
            const float amp = F.sostiene
                ? ((P.atk <= 0.0f) ? 1.0f : juce::jmin (1.0f, t / P.atk))
                : ad (te, P.atk, P.dec);

            switch (F.forma)
            {
                case fBajo:
                {
                    //  p1 desafinacion de la 2a sierra (cents), p2 cuanto abre
                    //  el filtro la envolvente, p3 resonancia, p4 sub seno.
                    const double i2 = inc * std::pow (2.0, (double) P.p1 / 1200.0);
                    ph  += inc; if (ph  >= 1.0) ph  -= 1.0;
                    ph2 += i2;  if (ph2 >= 1.0) ph2 -= 1.0;
                    ph3 += inc * 0.5; if (ph3 >= 1.0) ph3 -= 1.0;
                    const float mezcla = 0.5f * (sawBl (ph, inc) + sawBl (ph2, i2))
                                       + P.p4 * (float) std::sin (juce::MathConstants<double>::twoPi * ph3);
                    const float ef = env (te, juce::jmax (0.02f, P.dec));
                    //  Y UN SUELO FIJO, que es lo que se oye del bajo en un telefono: sin el, 2 kHz quedaba a -26 dB y 4 a -59.
                    f1.set (juce::jlimit (40.0, nyq, (hz + 230.0) * brillo * (1.0 + (double) (P.p2 * ef))), P.p3);
                    v = limita (1.3f * f1.lp (mezcla));
                    break;
                }

                case fSub:
                {
                    //  p1 2o armonico, p2 saturacion, p3 caida de afinacion
                    //  (semitonos al arrancar), p4 aire.
                    const double caida = std::pow (2.0, (double) P.p3 * (double) env (te, 0.045f) / 12.0);
                    const double i1 = inc * caida;
                    ph  += i1;       if (ph  >= 1.0) ph  -= 1.0;
                    ph2 += i1 * 2.0; if (ph2 >= 1.0) ph2 -= 1.0;
                    ph3 += i1 * 3.0; if (ph3 >= 1.0) ph3 -= 1.0;
                    //  LA CAPA SE OYE EN LOS ARMONICOS Y NO EN EL FILTRO. Un
                    //  seno no tiene nada que filtrar: con la capa metida solo
                    //  en el corte, las dos median el MISMO centroide -x1.00- y
                    //  eso es un fader con pasos. Ver Tests/instr.py.
                    const float s = (float) std::sin (juce::MathConstants<double>::twoPi * ph)
                                  + P.p1 * (0.4f + 1.2f * capaMix)
                                        * (float) std::sin (juce::MathConstants<double>::twoPi * ph2)
                                  + (P.p1 * 0.5f + 0.09f) * capaMix
                                        * (float) std::sin (juce::MathConstants<double>::twoPi * ph3);
                    f1.set (juce::jlimit (60.0, nyq, hz * 12.0 * (double) brillo), 0.7f);
                    v = limita (s * (1.0f + P.p2 * (0.6f + 2.4f * capaMix)))
                      + P.p4 * f1.hp (rnd()) * 0.25f * fuerza;
                    break;
                }

                case fPluck:
                {
                    //  p1 sierra contra cuadrada, p2 caida del filtro, p3
                    //  resonancia, p4 cuerpo una octava abajo.
                    ph  += inc;       if (ph  >= 1.0) ph  -= 1.0;
                    ph2 += inc * 0.5; if (ph2 >= 1.0) ph2 -= 1.0;
                    float osc = (1.0f - P.p1) * sawBl (ph, inc) + P.p1 * sqrBl (ph, inc);
                    //  TRES Y NO UNO: dos mas a siete y nueve cents, una a cada lado. Es lo que hace que un golpe corto
                    //  suene a sintetizador y no a timbre de reloj.
                    for (int u = 0; u < 2; ++u)
                    {
                        const double iu = inc * (u == 0 ? 0.995965 : 1.005212);
                        phU[u] += iu; if (phU[u] >= 1.0) phU[u] -= 1.0;
                        osc += 0.55f * ladoDe (canal, u == 0 ? -0.8 : 0.8) * ((1.0f - P.p1) * sawBl (phU[u], iu) + P.p1 * sqrBl (phU[u], iu));
                    }
                    osc = 0.66f * osc + P.p4 * sawBl (ph2, inc * 0.5) * 0.6f;
                    //  DOS PASTILLAS: la envolvente del filtro cae un 3%
                    //  distinta en cada lado. Un solo oscilador no se puede
                    //  repartir, asi que el ancho sale de lo unico que se mueve.
                    //  Un 22% y no un 3%: con el 3% los dieciseis PLUCKS median
                    //  r = 0.99 -dos canales iguales- y con el 12% cuatro se
                    //  quedaban en 0.984, justo por encima del liston. Dos
                    //  pastillas de verdad no se parecen tanto.
                    const float ef = env (te, juce::jmax (0.01f, P.p2 * ((canal == 1) ? 1.22f : 0.78f)));
                    f1.set (juce::jlimit (60.0, nyq, hz * brillo * (1.0 + 14.0 * (double) ef) + 420.0 * brillo * (0.3 + 3.0 * (double) ef)), P.p3);
                    v = limita (1.2f * f1.lp (osc));
                    break;
                }

                case fLead:
                {
                    //  p1 ancho del pulso, p2 su modulacion, p3 resonancia,
                    //  p4 sub cuadrada.
                    lfo += incLfo; if (lfo >= 1.0) lfo -= 1.0;
                    const double ancho = juce::jlimit (0.04, 0.96, (double) P.p1
                        + (double) P.p2 * 0.4 * std::sin (juce::MathConstants<double>::twoPi * lfo));
                    //  Y UNA QUINTA ENCIMA, fija. Un pulso con filtro es lo
                    //  mismo que un bajo con filtro con otros numeros -SAW BS
                    //  contra FAT LEAD, 2.62 dB- y lo que hace que un lead
                    //  corte por encima de una mezcla es que no es una sola
                    //  nota. La quinta es consonante con cualquier acorde.
                    const double i3 = inc * voz3;
                    ph  += inc;       if (ph  >= 1.0) ph  -= 1.0;
                    ph2 += inc * 0.5; if (ph2 >= 1.0) ph2 -= 1.0;
                    ph3 += i3;        if (ph3 >= 1.0) ph3 -= 1.0;
                    //  LA QUINTA A UN LADO y la nota en el centro. El sub se
                    //  queda centrado a proposito: es grave, y lo grave no se
                    //  abre (ver `monoDeVerdad`).
                    const float osc = pulsoBl (ph, inc, ancho)
                                    + 0.42f * ladoDe (canal, -0.60) * pulsoBl (ph3, i3, ancho * 0.7)
                                    + P.p4 * sqrBl (ph2, inc * 0.5) * 0.5f;
                    //  EL FILTRO SIGUE AL TECLADO A MEDIAS. Siguiendolo entero, en DO3 un lead cortaba a 700 Hz y cuatro
                    //  octavas de brillo se quedaban dentro: medido, 4 kHz a -52 dB de la nota. Eso es un lead debajo de una manta.
                    f1.set (juce::jlimit (120.0, nyq, hz * brillo * 2.0 + 1800.0 * brillo), P.p3);
                    v = limita (0.62f * f1.lp (osc));
                    break;
                }

                case fFm:
                {
                    //  FM DE TRES OPERADORES EN CADENA, CON REALIMENTACION.
                    //  p1 razon del modulador A, p2 indice, p3 razon del B -que
                    //  modula al A, no al portador-, p4 realimentacion.
                    //
                    //  NO ES PIANO ELEC CON OTROS NUMEROS, y las dos diferencias
                    //  son de algoritmo: alli el indice CAE -por eso empieza en
                    //  campana y acaba en seno- y aqui SOSTIENE, que es lo que
                    //  hace que una pila de FM suene a metal y no a martillo; y
                    //  alli hay UN modulador y aqui hay dos en cadena mas la
                    //  realimentacion, que es lo unico que mueve un espectro de
                    //  FM sin tocar el indice.
                    ph4 += inc * (double) P.p3; if (ph4 >= 1.0) ph4 -= 1.0;
                    const double modB = (double) indiceFm * 0.55
                                      * std::sin (juce::MathConstants<double>::twoPi * ph4);
                    phm += inc * (double) P.p1; if (phm >= 1.0) phm -= 1.0;
                    const double modA = (double) indiceFm
                                      * std::sin (juce::MathConstants<double>::twoPi * phm + modB);
                    ph += inc; if (ph >= 1.0) ph -= 1.0;
                    //  EL ANCHO SALE DE LA PILA Y NO DE UN DESAFINE. Los dos
                    //  moduladores arrancan con otra fase en el canal derecho y
                    //  la realimentacion vale un 25 % menos: las bandas
                    //  laterales caen en las MISMAS frecuencias con otra fase y
                    //  otro peso, o sea otra forma de onda sin mover un cent.
                    //  Un desafine aqui seria un chorus, y ademas partiria el
                    //  bucle, que en esta forma sostiene.
                    //  Y EL DESFASE SE ESCALA CON EL INDICE, que es la misma
                    //  cuenta que ya esta escrita en PIANO ELEC y por la misma
                    //  razon medida: con un cuarto de ciclo fijo, los catorce
                    //  presets de indice alto se iban al otro lado del intervalo
                    //  -hasta **-4.03 dB** al sumarse en mono, contra un liston
                    //  de -1.5-. Cuantas mas bandas laterales hay, menos hay que
                    //  moverlas. 0.06/indice deja SOFT FM (0.6) en 0.10 y HARSH
                    //  (8.0) en 0.0075. El numero de arriba salio de tres
                    //  medidas seguidas del mismo preset: HARSH -indice 8, el
                    //  mas alto de los dieciseis- iba **-2.78 dB** con 0.02 de
                    //  desfase, **-2.02** con 0.0125 y entra con 0.0075. La
                    //  relacion es lineal en el desfase, no en el indice.
                    if (n == 0 && canal == 1)
                    {
                        const double sep = juce::jlimit (0.006, 0.15,
                                               0.06 / (double) juce::jmax (0.2f, P.p2));
                        phm += sep; ph4 += sep * 1.4;
                    }
                    const float rea = P.p4 * 0.5f * ((canal == 1) ? 0.94f : 1.0f);
                    const float y = (float) std::sin (juce::MathConstants<double>::twoPi * ph
                                                      + modA + (double) (rea * fbCola[(fbPos + 8 - fbTarda) & 7]));
                    //  Y LA REALIMENTACION SE PROMEDIA CON LA ANTERIOR. Sin
                    //  esto, un operador realimentado por encima de ~0.6 entra
                    //  en caos y deja de tener tono; el promedio es el paso bajo
                    //  de un polo que todos los motores de FM le ponen, y lo que
                    //  hace es que el tope de 0.5 sea de verdad un tope.
                    fbFm += fbPolo * (y - fbFm);
                    fbCola[fbPos] = fbFm; fbPos = (fbPos + 1) & 7;
                    //  Y UN PASO BAJO A LA SALIDA, que no esta por gusto: sin
                    //  el, BRILLO -que es uno de los cuatro mandos comunes a las
                    //  veinticuatro- no tendria nada que mover en esta forma,
                    //  porque una pila de FM no lleva filtro. Un mando que no se
                    //  mueve es peor que no tenerlo, y esa regla ya esta escrita
                    //  arriba para los rangos de la tabla.
                    f1.set (juce::jlimit (300.0, nyq, hz * 10.0 * (double) brillo + 400.0), 0.7f);
                    v = f1.lp (y);
                    break;
                }

                case fSync:
                {
                    //  EL FORMANTE QUE BARRE: un grano de seno dentro de una
                    //  ventana que dura una fraccion del periodo. p1 la razon
                    //  del formante, p2 cuanto la barre la envolvente, p3 el
                    //  ancho de la ventana, p4 el sub.
                    //
                    //  ESTO ES UN SYNC SIN DOBLEZ, y esa es toda la decision.
                    //  Un oscilador esclavo reiniciado por el maestro tiene un
                    //  salto vertical en cada reinicio, o sea armonicos hasta el
                    //  infinito que ni el 4x ni los 513 taps del diezmador
                    //  pueden quitar, porque no estan por encima de Nyquist:
                    //  vuelven doblados y caen inarmonicos. La ventana de Hann
                    //  vale cero en los dos extremos del grano, asi que la
                    //  costura es continua POR CONSTRUCCION y el pico del
                    //  espectro se coloca donde diga la razon - que es lo que un
                    //  sync hace y lo que el oido oye de el.
                    //
                    //  Y el tono lo pone el periodo del grano, no el seno: la
                    //  razon puede barrer del 1 al 12 sin desafinar ni un cent.
                    //  Por eso BRILLO multiplica la RAZON y no un corte: en una
                    //  forma sin filtro, subir el formante ES subir el brillo, y
                    //  un mando comun que no mueva nada seria peor que no estar.
                    const float ef = env (te, juce::jmax (0.02f, P.dec * 0.6f));
                    //  El barrido va con el INDICE y no plano: es el mando de
                    //  capa que le toca -un sync pulsado fuerte barre mas- y sin
                    //  el las tres capas medirian el mismo centroide.
                    const double razonBase = juce::jlimit (1.0, 24.0,
                        (double) P.p1 * (double) brillo * (1.0 + (double) (P.p2 * indice * ef)));
                    //  EL ANCHO SE PONE DESPUES DEL ACOTADO Y ES INVERSO A LA
                    //  RAZON, y las dos mitades salieron de medir.
                    //
                    //  Dentro del `jlimit`, CHIRP -razon 11 por brillo 3.4- caia
                    //  en el tope de 24 por los dos canales y media **r = 0.9808**:
                    //  un ancho que el limite se comia, que es exactamente lo que
                    //  ya le paso a CLAVES. Y con un 1.5 % fijo, los de razon
                    //  baja -SUB S, WIDE, SOFT S- se quedaban en 0.98 y pico
                    //  mientras SIREN se caia **-1.50 dB** en mono: un formante
                    //  bajo casi no tiene bandas que mover y uno alto las tiene
                    //  todas, asi que el mismo porcentaje no vale para los dos.
                    const double sep = juce::jlimit (0.010, 0.090, 0.09 / razonBase);
                    const double razon = razonBase * (1.0 + (canal == 1 ? sep : -sep));
                    const double anchoV = juce::jlimit (0.08, 1.0, (double) P.p3)
                                            * ((canal == 1) ? 0.90 : 1.10);
                    ph  += inc;       if (ph  >= 1.0) ph  -= 1.0;
                    ph2 += inc * 0.5; if (ph2 >= 1.0) ph2 -= 1.0;
                    float grano = 0.0f;
                    if (ph < anchoV)
                    {
                        const double g = ph / anchoV;
                        const float ven = 0.5f * (1.0f - (float) std::cos (
                                              juce::MathConstants<double>::twoPi * g));
                        grano = ven * (float) std::sin (
                                    juce::MathConstants<double>::twoPi * razon * ph);
                    }
                    //  El sub centrado, que es grave y lo grave no se abre.
                    v = limita (1.4f * grano + P.p4 * 0.45f * sqrBl (ph2, inc * 0.5));
                    break;
                }


                //  Las demas formas son grabaciones y no pasan por aqui: ver `Grabados`.
                case fEp:     case fOrgano:   case fCuerdas: case fColchon:  case fCampana: case fMetales:
                case fCoro:   case fGuitarra: case fMazo:    case fClav:     case fFlauta:  case fArpa:
                case fPiano:  case fAcordeon: case fSitar:   case fCello:    case fCana:    case fTubo:
                    break;
            }

            //  La forma ya trae su propia caida cuando no sostiene (arm/env
            //  por parcial); `amp` es el ataque y el sobre general.
            //
            //  Y EL QUITA-CONTINUA, que hizo falta despues de medir.
            //
            //  Una suma de senos no tiene continua, y `soft()` es un polinomio
            //  IMPAR, asi que tampoco deberia crearla. La crea igual: un
            //  polinomio impar sobre una onda ASIMETRICA de media cero devuelve
            //  media distinta de cero, porque comprime mas el lado que llega mas
            //  lejos. Medido en ORGANOS -ocho barras aditivas con las fases de la
            //  proporcion aurea, que es asimetrico por construccion-: **VOX sale
            //  a -20.5 dBFS de continua contra un liston de -60**, y ROCK ORG a
            //  -22.3. Con un pico de 0.0657, esos 0.0062 son el **9 %** del
            //  margen, tirado en un desplazamiento que no se oye.
            //
            //  Un polo a 5 Hz: a 32.7 Hz -la raiz mas grave- eso son 0.1 dB de
            //  atenuacion y 8.7 grados de fase, y a los 130 Hz de la raiz
            //  central ni eso. Y se asienta en 32 ms, o sea mucho antes del
            //  punto de bucle, asi que el cuerpo sigue siendo estacionario y la
            //  vuelta sigue siendo continua.
            const float x = v * amp * fuerza;
            dcY = x - dcX + dcR * dcY;
            dcX = x;
            d[n] = dcY;
        }

        juce::ignoreUnused (ph4);
    }

    // ------------------------------------------------------------------------
    //  LA PUERTA: se genera a 4x y se baja. Es la unica que el resto llama.
    //
    //  El retardo del filtro se compensa RINDIENDO DE MAS por delante y tirando
    //  esa cabecera, que es lo unico que deja el punto de bucle donde `pre` dice
    //  que esta. Rellenar con ceros seria meter un flanco, y un flanco es
    //  exactamente lo que este filtro esta aqui para no dejar pasar.
    //
    //  La memoria: para una zona de 1.3 s el intermedio son 1.3 * 192000 * 4 B =
    //  un mega. Se reserva por zona y se suelta al salir, en el hilo del
    //  cargador y jamas en el de audio.
    // ------------------------------------------------------------------------
    static void rinde (float* dL, float* dR, int len, const Familia& F, const Preset& P,
                       double hz, int capa, int semilla, float congelaEn = -1.0f,
                       double lfoHz = -1.0)
    {
        const int crudoLen = Diezmador::largoDeRender (len);
        std::vector<float> crudo ((size_t) crudoLen, 0.0f);

        //  LA CABECERA ES SILENCIO DE VERDAD Y NO SEÑAL ADELANTADA.
        //
        //  El centro del filtro cae en `kMitad`, asi que la muestra 0 de la
        //  salida se forma alrededor de la muestra `kMitad` del render. Si la
        //  generacion empezara en la muestra 0 del buffer intermedio, TODAS las
        //  envolventes saldrian 1.33 ms adelantadas y -peor- `congelaEn`
        //  congelaria en un sitio distinto del que el punto de bucle dice.
        //
        //  Asi que la generacion empieza en `kMitad` y lo de delante se queda a
        //  cero. Y eso no es un apaño: antes de que la nota arranque **no hay
        //  sonido**, o sea que los ceros son la verdad y no un relleno. Lo que
        //  el filtro hace con ellos es darle al ataque su subida natural.
        const int mitad = Diezmador::mitadDe (Diezmador::kOs);
        rindeCrudo (crudo.data() + mitad, crudoLen - mitad,
                    F, P, hz, capa, semilla, congelaEn, kRender, lfoHz, 0);
        Diezmador::diezma (crudo.data(), dL, len);

        //  Y EL DERECHO. Las dos formas que se quedan en mono se COPIAN y no se
        //  vuelven a generar: ademas de ahorrar la mitad del tiempo, es lo unico
        //  que garantiza `L == R` **bit a bit**, que es lo que su regla pide.
        //  Generar dos veces con la misma semilla tambien daria lo mismo hoy, y
        //  dejaria de darlo el dia que alguien meta un sorteo mas en medio: una
        //  regla que depende de que nadie toque nada no protege nada.
        //  `dR` nulo es «la gama de este aparato rinde en mono»: ni se genera
        //  ni se copia. Ver `Sintes::Gama`.
        if (dR == nullptr) return;

        if (monoDeVerdad (F.forma))
        {
            std::memcpy (dR, dL, sizeof (float) * (size_t) len);
            return;
        }

        std::fill (crudo.begin(), crudo.end(), 0.0f);
        rindeCrudo (crudo.data() + mitad, crudoLen - mitad,
                    F, P, hz, capa, semilla, congelaEn, kRender, lfoHz, 1);
        Diezmador::diezma (crudo.data(), dR, len);
    }

    // ------------------------------------------------------------------------
    //  EL BUCLE MIDE UN NUMERO ENTERO DE CICLOS DE LA RAIZ.
    //
    //  Sin esto el bucle duraba 0.42 s clavados, y 0.42 s de un bajo de 32.7 Hz
    //  son **13.735 ciclos**: al dar la vuelta la onda salta 265 grados de fase,
    //  y el fundido cruzado -que mezcla el final con el principio- suma dos
    //  trozos casi en CONTRAFASE. Medido en el bajo: un bache de **13.8 dB**
    //  veintiun milisegundos despues de cada vuelta. Eso es lo que se oye como
    //  "el bucle hace cosas raras", y no la costura, que estaba continua.
    //
    //  Se busca el numero de ciclos cuyo largo en MUESTRAS cae mas cerca de un
    //  entero, dentro de un margen alrededor del objetivo. No se puede
    //  desafinar el oscilador para que cuadre -a 32.7 Hz y catorce ciclos, el
    //  ajuste serian sesenta centesimas de tono- asi que lo que se mueve es el
    //  LARGO, que no se oye: cuatro centesimas de segundo arriba o abajo en un
    //  bucle es exactamente nada.
    //
    //  Y con la fase cuadrada el fundido cruzado deja de cancelar y pasa a ser
    //  lo que era: un seguro para las familias desafinadas, que no tienen
    //  periodo comun y por eso no se pueden arreglar solo con esto.
    static int largoBucle (double hz, double lfoHz, double segundos, double* lfoCuadrado)
    {
        const double P = kRate / juce::jmax (1.0, hz);        // muestras por ciclo
        const double objetivo = kRate * segundos;

        //  EL LFO TAMBIEN ES FASE, y por eso pesa lo mismo que la raiz.
        //
        //  El cuerpo ya cerraba en un numero entero de ciclos de la fundamental
        //  y aun asi la vuelta se oia: el LFO seguia corriendo con el tiempo de
        //  verdad y su fase NO cuadraba con el largo. Un leslie de 5.6 Hz en un
        //  cuerpo de 1.0091 s da **5.65 vueltas**, o sea que en cada vuelta del
        //  bucle el timbre salta de golpe a un sitio distinto del barrido. Siete
        //  grados de la raiz son un salto de fase; siete grados de un LFO son un
        //  salto de TIMBRE, y eso se oye mucho antes.
        //
        //  Asi que se busca un largo que sea a la vez numero entero de ciclos de
        //  la raiz Y del LFO, con el segundo termino pesando lo mismo que el
        //  primero — la filosofia de esta funcion no cambia: *la fase pesa mil
        //  veces mas que la duracion*, y el LFO es fase.
        const double Q = (lfoHz > 1.0e-6) ? kRate / lfoHz : 0.0;   // muestras por vuelta

        int mejor = (int) std::lround (objetivo);
        double coste = 1.0e30;
        const int nMin = juce::jmax (1, (int) std::floor (objetivo * 0.55 / P));
        const int nMax = juce::jmax (nMin + 1, (int) std::ceil (objetivo * 1.45 / P));

        for (int n = nMin; n <= nMax; ++n)
        {
            const double L = (double) n * P;
            double c = std::abs (L - (double) std::lround (L)) * 1000.0
                     + std::abs (L - objetivo) / kRate;
            if (Q > 0.0)
            {
                const double m = std::round (L / Q);
                //  Si el LFO no llega a dar una vuelta entera dentro del cuerpo
                //  no hay nada que cuadrar: se congela, y de eso se encarga
                //  quien llama. Aqui solo se evita pedirle lo imposible.
                if (m >= 1.0) c += std::abs (L - m * Q) / Q * 1000.0;
            }
            if (c < coste) { coste = c; mejor = (int) std::lround (L); }
        }

        const int largo = juce::jmax (256, mejor);

        //  Y SE DEVUELVE LA VELOCIDAD QUE EL BUCLE ADMITE, no la de la tabla.
        //
        //  Cero quiere decir CONGELADO, y le toca a catorce de los dieciseis
        //  COLCHONES: su `p2*0.7` va de 0.028 a 0.70 Hz, o sea que en un cuerpo
        //  de un segundo no dan ni una vuelta. Un LFO que no cierra no es deriva,
        //  es una RAMPA, y una rampa en bucle es un diente de sierra a la
        //  cadencia del bucle — exactamente el defecto que ya se arreglo para la
        //  envolvente del filtro («un wah a la velocidad del bucle»).
        //
        //  El precio esta dicho: DRIFT deja de moverse dentro del cuerpo. Pero
        //  con 0.028 Hz -un ciclo de treinta y seis segundos- hoy tampoco deriva;
        //  hoy reinicia un trozo de rampa en cada vuelta, que es peor.
        if (lfoCuadrado != nullptr)
        {
            if (Q <= 0.0) { *lfoCuadrado = 0.0; }
            else
            {
                const double m = std::round ((double) largo / Q);
                *lfoCuadrado = (m >= 1.0) ? m * kRate / (double) largo : 0.0;
            }
        }
        return largo;
    }

    // ------------------------------------------------------------------------
    //  EL PRESET ENTERO: cinco raices por dos capas en un solo buffer.
    // ------------------------------------------------------------------------
    //  LA RECETA ES UN ARGUMENTO, que es lo que hace editable un instrumento.
    //
    //  Hasta aqui esta funcion leia `kTabla[familia].p[preset]` y no habia
    //  forma de rendir otra cosa: los dieciseis por dieciseis eran una tabla
    //  de solo lectura, asi que la ficha del pad podia ELEGIR un sonido y no
    //  TOCARLO. La receta pasa a entrar por la puerta y el `preset` se queda
    //  para decir de que FILA salio -que es lo que el fichero de proyecto
    //  guarda y lo que el interruptor de presets mueve-.
    //
    //  Y las dos, con la de la tabla como el CASO en que nadie la ha movido:
    //  es la misma forma que `cargaFabricaEnBanco` contra `loadFactoryKits`, y
    //  por lo mismo - dos caminos que rinden por su cuenta se separan, y el
    //  sintoma seria «el preset y el editado no suenan igual» sin poder decir
    //  por que.
    SampleBuffer::Ptr sintetiza (int familia, int preset, Gama g)
    {
        const int fi = juce::jlimit (0, kFamilias - 1, familia);
        const int pi = juce::jlimit (0, kPresets  - 1, preset);
        return sintetiza (fi, pi, kTabla[fi].p[pi], g);
    }

    SampleBuffer::Ptr sintetiza (int familia, int preset, const Preset& receta, Gama g)
    {
        //  LA GAMA SE ACOTA DONDE SE ENTRA, igual que la receta: llega de
        //  `DeviceTier` pero tambien podria llegar de un banco o de un fichero.
        const double cuerpoSeg = juce::jlimit (0.30, 2.00, g.cuerpoSeg);
        const bool   est       = g.estereo && ! monoDeVerdad (kTabla[juce::jlimit (0, kFamilias - 1, familia)].forma);   // rendimiento#10: L == R no se guarda dos veces
        const int fi = juce::jlimit (0, kFamilias - 1, familia);
        const int pi = juce::jlimit (0, kPresets  - 1, preset);
        const auto& F = kTabla[fi];
        const Preset P = acota (fi, receta);

        //  LOS QUE SALEN DE UNA GRABACION SE ACABAN EN OTRO SITIO. Ver Grabados.h.
        if (Grabados::grabada (fi, pi)) return Grabados::compone (fi, pi, P, g);

        //  CUANTO DURA UNA ZONA.
        //
        //  Lo que sostiene se rinde ataque + bucle + una cola que se cruza
        //  sobre el principio del bucle; lo que no sostiene se rinde entero
        //  hasta que se apaga, con tope. El tope no es timidez: diez zonas de
        //  tres segundos son 5.7 MB por pad, y este buffer se queda en memoria
        //  mientras el pad exista.
        //  LA SALA TIENE QUE ESTAR LLENA cuando empieza la vuelta, o cada vuelta la vaciaria y la volveria a llenar.
        const bool conSala = est && F.forma != fBajo && F.forma != fSub;
        const int pre  = F.sostiene ? (int) (kRate * juce::jlimit (conSala ? 0.40f : 0.06f, 0.70f, P.atk + 0.10f)) : 0;

        //  EL FUNDIDO CRUZADO. Cuarenta y cinco milisegundos LINEALES: con el
        //  cuerpo periodico el fundido es solo un seguro, y su material a los
        //  dos lados esta correlacionado -es la misma muestra-, que es el
        //  argumento ya escrito en `Sintes.h`.
        const int cruce = F.sostiene ? (int) (kRate * 0.045) : 0;

        //  EL LARGO ES DE CADA RAIZ, no de todas. El bucle mide un numero
        //  entero de ciclos y un ciclo dura lo que dura, asi que la zona de
        //  DO1 y la de DO5 no pueden medir lo mismo. Ver largoBucle.
        int cuerpoDe[kRaices] {}, zonaDe[kRaices] {};
        //  La velocidad que el bucle de CADA raiz admite para el LFO. Cero es
        //  congelado. Es por raiz porque el largo del cuerpo es por raiz.
        double lfoDe[kRaices] {};
        int total = 0;
        for (int r = 0; r < kRaices; ++r)
        {
            const double hz = kHzRaiz * std::pow (2.0, (double) kRaiz[r] / 12.0);
            //  UN SEGUNDO DE CUERPO, Y NO 0.42.
            //
            //  Con 0.42 s el cuerpo daba **2.4 vueltas por segundo**, y eso se
            //  oye como lo que es: una repeticion. El oido perdona mucho peor un
            //  periodo corto que uno largo, y a un segundo la vuelta deja de ser
            //  un ritmo y pasa a ser una textura. Cuesta memoria -ver la cuenta
            //  en la cabecera- y esa era la decision a tomar.
            cuerpoDe[r] = F.sostiene
                ? largoBucle (hz, lfoHzDe (F.forma), cuerpoSeg, &lfoDe[r])
                : (int) (kRate * (juce::jlimit (0.25f, 1.80f, P.atk + P.dec * 2.2f + P.rel) + (conSala ? 0.35f : 0.0f)));
            zonaDe[r] = pre + cuerpoDe[r];
            total += (zonaDe[r] + kGuardas) * kCapas;
        }

        auto sb = new SampleBuffer();
        sb->sourceSampleRate = kRate;
        //  DE DONDE SALIO, para que el fichero de proyecto pueda guardar la
        //  receta en vez del audio. Ver MainComponent::captureState.
        sb->familia = fi;
        sb->preset  = pi;

        //  Y COMO SE TOCA, que hasta ahora no viajaba con la muestra.
        //
        //  `P.rel` se leia en UN solo sitio -para dimensionar la cola de las
        //  nueve familias que no sostienen- y el motor soltaba los 384 presets
        //  a 0.180 s fijos. La tabla escribe `rel` de 0.030 a 2.200 s, o sea
        //  73.3:1: 129 de 384 sonaban a mas de un factor dos de lo que su fila
        //  pedia y 41 a mas de cuatro, y el mando SUELTA de la ficha no hacia
        //  nada en 15 de 24 familias.
        //
        //  Va en el buffer y no en una tabla por pad por lo mismo que las
        //  zonas: re-sintetizar por mover un mando publica un buffer nuevo, y
        //  lo que viaje aparte se quedaria con el valor anterior.
        sb->toque.sueltaS = P.rel;
        sb->toque.sosten  = P.sosten;
        sb->toque.caeEn   = P.caeEn;
        sb->toque.sens    = P.sens;
        sb->toque.escala  = P.escala;
        //  DOS CANALES. Ver `ladoDe`: el ancho se genera, no se procesa. Uno
        //  solo en la gama baja, donde el presupuesto de muestra son 64 MB y la
        //  fabrica ya se lleva cuarenta: ver `DeviceTier::instrumentoEstereo`.
        sb->buffer.setSize (est ? 2 : 1, total);
        sb->buffer.clear();
        float* dstL = sb->buffer.getWritePointer (0);
        float* dstR = est ? sb->buffer.getWritePointer (1) : dstL;

        int maxRinde = 0;
        for (int r = 0; r < kRaices; ++r) maxRinde = juce::jmax (maxRinde, zonaDe[r] + cruce);

        //  EL MAPA SE ESCRIBE ANTES DE RENDIR, y las quince zonas se rinden en
        //  PARALELO. Son independientes -cada una lleva su propia semilla, su
        //  propio buffer y su propio sitio en el destino- asi que repartirlas no
        //  cambia ni una muestra: el determinismo sale de la semilla y no del
        //  orden. Lo que cambia es el reloj.
        //
        //  Hacia falta, medido: un preset costaba **x104.6 un golpe de fabrica**
        //  de mediana y **x343.2 el peor**, o sea 1.7 s y 5.6 s. Quince zonas
        //  por dos canales a 4x son treinta veces el trabajo que habia, y eso no
        //  se negocia -es lo que compra la calidad-; lo que si se puede es no
        //  hacerlo en un solo nucleo.
        {
            int z0 = 0, off0 = 0;
            for (int r = 0; r < kRaices; ++r)
                for (int c = 0; c < kCapas; ++c, ++z0)
                {
                    auto& Z = sb->zonas[(size_t) z0];
                    Z.raiz     = kRaiz[r];
                    Z.capa     = c;
                    Z.ini      = off0;
                    Z.fin      = off0 + zonaDe[r];
                    Z.bucleIni = F.sostiene ? (off0 + pre) : 0;
                    Z.bucleFin = F.sostiene ? (off0 + zonaDe[r]) : 0;
                    off0 += zonaDe[r] + kGuardas;
                }
        }
        sb->nZonas = kZonas;

        const int hilos = juce::jlimit (1, 4, juce::SystemStats::getNumCpus());
        std::atomic<int> siguiente { 0 };
        auto unaZona = [&] (int z)
        {
            const int r = z / kCapas, c = z % kCapas;
            const double hz = kHzRaiz * std::pow (2.0, (double) kRaiz[r] / 12.0);
            const int zonaLen  = zonaDe[r];
            const int rindeLen = zonaLen + cruce;
            const int off      = sb->zonas[(size_t) z].ini;
            std::vector<float> tmpL ((size_t) maxRinde), tmpR ((size_t) maxRinde);
            {
                //  SEMILLA FIJA por familia, preset, raiz y capa: dos arranques
                //  tienen que dar el MISMO instrumento, o un proyecto guardado
                //  suena distinto al abrirlo. Es la misma razon por la que
                //  HUMANIZAR se escribe en vez de sortearse.
                const int semilla = ((fi * 97 + pi) * 13 + r) * 7 + c + 1;
                std::fill (tmpL.begin(), tmpL.end(), 0.0f);
                std::fill (tmpR.begin(), tmpR.end(), 0.0f);
                //  Se congela EN EL PUNTO DE BUCLE: de ahi en adelante el
                //  sonido tiene que ser estacionario o cada vuelta reinicia lo
                //  que se estuviera moviendo. Lo que no sostiene no se congela.
                rinde (tmpL.data(), est ? tmpR.data() : nullptr, rindeLen, F, P, hz, c, semilla,
                       F.sostiene ? (float) pre / (float) kRate : -1.0f,
                       F.sostiene ? lfoDe[r] : -1.0);
                Grabados::acaba (F.forma, tmpL.data(), est ? tmpR.data() : nullptr, rindeLen, pre,
                                 F.sostiene ? zonaLen - pre : 0, hz, semilla);

                //  EL FUNDIDO CRUZADO DEL BUCLE. Ver Sintes.h: en la costura
                //  las dos mitades son la misma muestra, asi que la union es
                //  continua por construccion y no por un fundido que la tape.
                if (cruce > 0)
                    for (int i = 0; i < cruce; ++i)
                    {
                        //  Los dos canales con LA MISMA curva: dos curvas
                        //  distintas serian un panoramico moviendose en cada
                        //  vuelta del bucle.
                        const float a = (float) i / (float) cruce, b = 1.0f - a;
                        tmpL[(size_t) (pre + i)] = tmpL[(size_t) (pre + i)] * a
                                                 + tmpL[(size_t) (zonaLen + i)] * b;
                        if (est)
                            tmpR[(size_t) (pre + i)] = tmpR[(size_t) (pre + i)] * a
                                                     + tmpR[(size_t) (zonaLen + i)] * b;
                    }

                std::memcpy (dstL + off, tmpL.data(), sizeof (float) * (size_t) zonaLen);
                if (est)
                    std::memcpy (dstR + off, tmpR.data(), sizeof (float) * (size_t) zonaLen);
            }
        };

        if (hilos <= 1)
        {
            for (int z = 0; z < kZonas; ++z) unaZona (z);
        }
        else
        {
            std::vector<std::thread> hebras;
            hebras.reserve ((size_t) hilos);
            for (int h = 0; h < hilos; ++h)
                hebras.emplace_back ([&]
                {
                    for (int z = siguiente.fetch_add (1); z < kZonas; z = siguiente.fetch_add (1))
                        unaZona (z);
                });
            for (auto& x : hebras) x.join();
        }

        //  Y LA CONTINUA QUE QUEDA SE RESTA, que es exacto y sale gratis.
        //
        //  El quita-continua de `rindeCrudo` baja el grueso -de -20.5 dBFS a
        //  -52- y no llega al liston de -60 en cinco presets: un polo a 5 Hz
        //  tarda 32 ms en asentarse y lo que el saturador mete no es constante,
        //  es una media que se mueve despacio. Aqui la muestra ya esta escrita y
        //  es finita, asi que la media del CUERPO se puede medir y restar sin
        //  filtro, sin fase y sin margen de error. Solo en lo que da vueltas:
        //  restarle una constante a una campana que decae a cero dejaria un
        //  escalon al final, que es un chasquido.
        if (F.sostiene)
            for (int q = 0; q < kZonas; ++q)
            {
                const auto& Z = sb->zonas[(size_t) q];
                const int n = Z.bucleFin - Z.bucleIni;
                if (n <= 0) continue;
                for (int ch = 0; ch < (est ? 2 : 1); ++ch)
                {
                    float* d = (ch == 0) ? dstL : dstR;
                    double suma = 0.0;
                    for (int i = Z.bucleIni; i < Z.bucleFin; ++i) suma += d[i];
                    const float media = (float) (suma / (double) n);
                    for (int i = Z.ini; i < Z.fin; ++i) d[i] -= media;
                }
            }

        //  Y EL ESCALON DE TIMBRE TAMBIEN SE REPARTE, que era la otra mitad.
        //
        //  Veinte lineas mas abajo se reparte el escalon de NIVEL entre capas
        //  -«lo que se corrige es el resultado medido, que es lo unico que las
        //  dos formas comparten»- y el de BRILLO se quedaba como saliera. Con
        //  el banco juzgando un preset de cada familia eso no se veia; juzgando
        //  los 384 (`Tests/instr.py`, regla CAPA_REPARTO_HZ) salen **139 de 384
        //  con un escalon de timbre por encima del 60 % del recorrido**: BAJOS
        //  SOFT BS se lleva el **85 %** con 1.27 dB, SUBS SINE el **75 %** con
        //  2.00 y SUBS THICK el **61 %** con **4.57 dB de golpe**. Cruzar de
        //  capa suena a que alguien ha movido el filtro, que es exactamente lo
        //  que la tercera capa vino a quitar.
        //
        //  Y NO SE ARREGLA MOVIENDO `cap`, que es lo primero que sale. Los
        //  cuatro escalares ya son geometricos; lo que no es geometrico es lo
        //  que la FORMA hace con ellos, y es distinto en cada una -y en
        //  sentidos contrarios, igual que pasaba con el nivel-. Moverlo en el
        //  parametro tambien moveria `fuerza`, que hoy reparte el nivel clavado
        //  al 50/51 %, y romperia una regla verde para arreglar otra.
        //
        //  Se corrige EL RESULTADO, como su hermana: se mide el brillo de las
        //  tres capas ya rendidas -`agudos`, la misma medida que el banco y que
        //  `Tests/StressTest.cpp`-, se calcula donde tendria que caer la de en
        //  medio para que los dos escalones sean iguales -la media GEOMETRICA
        //  de las otras dos, porque el oido cuenta en razones- y se la lleva
        //  ahi con una inclinacion de primer orden. Los EXTREMOS no se tocan:
        //  el recorrido de timbre del toque sigue siendo el que la receta puso.
        //
        //  Cuesta cero renders: es una pasada de memoria sobre las cinco zonas
        //  de la capa de en medio, con doce evaluaciones de biseccion sobre el
        //  mismo buffer. Re-rendirla -que es lo otro que sale- serian cinco
        //  zonas de quince, o sea **+33 % de sintesis**, y la mediana de un
        //  preset ya son 417 ms.
        if (kCapas >= 3)
        {
            const int cMed = kCapas / 2;
            //  EL POLO A 1 kHz. Es donde esta la frontera de `agudos` en la
            //  practica -un paso alto de primer orden pesa cada frecuencia por
            //  f, asi que el grueso de la medida vive por encima del kilo- y
            //  ademas es donde la curva K de la sonoridad tiene su realce, o
            //  sea que inclinar aqui mueve el brillo sin mover el cuerpo.
            auto poloDe = [] (double hz)
            {
                return (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * hz / kRate));
            };
            const float aMedio = poloDe (1000.0);

            //  El brillo de una zona, con la inclinacion `k` aplicada de
            //  mentira: con k = 1 no toca nada y devuelve el brillo tal cual.
            auto agudosCon = [&] (int z, float k, float aPolo)
            {
                const auto& Z = sb->zonas[(size_t) z];
                double alta = 0.0, todo = 0.0;
                for (int ch = 0; ch < (est ? 2 : 1); ++ch)
                {
                    const float* d = (ch == 0) ? dstL : dstR;
                    float lp = 0.0f, prev = 0.0f;
                    for (int i = Z.ini; i < Z.fin; ++i)
                    {
                        lp += aPolo * (d[i] - lp);
                        const float y = lp + k * (d[i] - lp);
                        const double e = (double) y - (double) prev;
                        alta += e * e; todo += (double) y * (double) y;
                        prev = y;
                    }
                }
                return todo > 1.0e-12 ? std::sqrt (alta / todo) : 0.0;
            };

            //  LA BISECCION Y LA PASADA, cada una escrita una vez: desde que
            //  hay DOS correcciones -el recorrido y el reparto- copiarlas seria
            //  tener dos sitios donde equivocarse con el mismo polo.
            //
            //  BISECCION EN LOG DE k, catorce vueltas sobre x0.016 a x64.
            //  `agudos` crece con k de forma monotona -k pesa el agudo contra
            //  el grave- asi que converge sin derivadas.
            //
            //  Y TIENE TOPE, que es lo que no es obvio: con k enorme la salida
            //  tiende a `k * agudo` y `agudos` es una RAZON, o sea que se
            //  satura en el brillo del agudo solo. Si el objetivo cae fuera de
            //  lo alcanzable la biseccion se queda en el extremo, que sigue
            //  siendo la mejor inclinacion posible y acerca aunque no llegue.
            //  Pasa en las de formantes fijos.
            //
            //  SEIS OCTAVAS Y NO TRES, Y EL QUE LO PIDIO FUE SYNC.
            //
            //  Se abrio creyendo que lo pedia SITAR -once de los 34 escalones
            //  de timbre mal repartidos eran suyos, con SITAR OPEN al 181 %-.
            //  Medido, SITAR NO SE MOVIO UNA CENTESIMA: las once cifras salen
            //  identicas con x0.125..x8 y con x0.016..x64, porque aquello no
            //  era una biseccion clavada en el extremo sino la PRUEBA midiendo
            //  un solo canal de un sonido estereo (ver `Tests/instr.py`,
            //  `carga2`). Un rango no arregla una medida equivocada.
            //
            //  Lo que SI movio, y por eso se queda, fue la familia donde
            //  `agudos` de verdad se satura: **SYNC**, que es sincronia dura y
            //  tiene casi toda su energia en el formante de sync. GLASS S paso
            //  de llevarse el **65 %** del recorrido a estar dentro del liston,
            //  ZAP de **3.85 dB al 70 %** a 3.75 al 68 %, y SCREAM subio su
            //  recorrido de capa de x1.04 a x1.05. Subir satura -`agudos` es
            //  una razon y con k grande tiende al agudo solo-, asi que ahi el
            //  rango es lo unico que ata la solucion; bajar no satura, que con
            //  k -> 0 queda el grave solo. Catorce vueltas sobre doce octavas
            //  siguen cerrando a 0.0044 dB.
            auto resuelveK = [&] (int z, double obj, float aPolo)
            {
                double lo = -6.0, hi = 6.0;
                for (int it = 0; it < 14; ++it)
                {
                    const double mid = 0.5 * (lo + hi);
                    if (agudosCon (z, (float) std::pow (2.0, mid), aPolo) < obj) lo = mid;
                    else                                                  hi = mid;
                }
                return (float) std::pow (2.0, 0.5 * (lo + hi));
            };

            auto inclina = [&] (int capa, float k, float aPolo)
            {
                for (int r = 0; r < kRaices; ++r)
                {
                    const auto& Z = sb->zonas[(size_t) (r * kCapas + capa)];
                    for (int ch = 0; ch < (est ? 2 : 1); ++ch)
                    {
                        float* d = (ch == 0) ? dstL : dstR;
                        float lp = 0.0f;
                        for (int i = Z.ini; i < Z.fin; ++i)
                        {
                            lp += aPolo * (d[i] - lp);
                            d[i] = lp + k * (d[i] - lp);
                        }
                    }
                }
            };

            //  Y SI EL POLO DE 1 kHz NO LLEGA, SE MUEVE EL POLO, NO LA `k`.
            //
            //  Con la biseccion en el extremo la inclinacion ya es un paso alto
            //  -o bajo- entero: se come el cuerpo y aun asi se queda corta.
            //  Medido: CUERDA PULS MUTED GT a 0.37 dB de su objetivo y JAZZ GT
            //  a 0.62, SITAR SHORT SIT a 0.72, SYNC ZAP a 0.92 y SCREAM sin
            //  recorrido. Se prueban dos polos mas sobre la muestra original
            //  -250 Hz y 4 kHz- y se queda el que mas acerca, asi que lo que ya
            //  llegaba con el de 1 kHz no cambia ni una muestra: de los 384 se
            //  mueven siete.
            //
            //  Y HASTA DOS PASADAS: SYNC ZAP tiene la energia en el formante y
            //  un paso bajo de un polo, entero, no la cierra bastante.
            auto lleva = [&] (int capa, int z, double obj)
            {
                auto falta = [&] (float kk, float pp)
                { return std::abs (20.0 * std::log10 (juce::jmax (agudosCon (z, kk, pp), 1.0e-9) / obj)); };
                for (int pasada = 0; pasada < 2; ++pasada)
                {
                    float  polo = aMedio, k = resuelveK (z, obj, aMedio);
                    double err  = falta (k, polo);
                    if (err >= 0.10)
                        for (const double hz : { 250.0, 4000.0 })
                        {
                            const float  p2 = poloDe (hz), k2 = resuelveK (z, obj, p2);
                            const double e2 = falta (k2, p2);
                            if (e2 < err) { polo = p2; k = k2; err = e2; }
                        }
                    inclina (capa, k, polo);
                    if (err < 0.10) break;
                }
            };

            //  UNA SOLA INCLINACION PARA LAS CINCO OCTAVAS, Y SALE DE LA
            //  RAIZ DE REFERENCIA.
            //
            //  La primera version la resolvia por octava, y arreglo 106 de los
            //  139 pero **subio de 5 a 7 los presets donde la octava de arriba
            //  ya no es la de abajo desplazada** — todos COROS. Normal: con una
            //  `k` distinta por raiz, la capa de en medio deja de ser el mismo
            //  timbre en las cinco, que es justo lo que esa regla comprueba.
            //
            //  Y ademas es lo correcto: la escalera de capas es una propiedad
            //  de la RECETA -cuanto abre el toque este sonido- y no de la
            //  octava en que se toque. Se mide en la raiz de referencia
            //  (`kZonaRef` vive en la raiz de indice 2, que es el DO3 central)
            //  y se aplica igual a las cinco.
            {
                const int rRef = kZonaRef / kCapas;
                const int z0 = rRef * kCapas, zM = z0 + cMed, z2 = z0 + kCapas - 1;
                double b0 = agudosCon (z0, 1.0f, aMedio);
                double b2 = agudosCon (z2, 1.0f, aMedio);
                if (b0 > 1.0e-9 && b2 > 1.0e-9)
                {

                //  PRIMERO QUE HAYA RECORRIDO, Y DESPUES QUE ESTE REPARTIDO.
                //
                //  Repartir el escalon de brillo entre tres capas no sirve de
                //  nada si el recorrido entero es cero, y en **24 de los 384**
                //  lo era o iba AL REVES: COROS BASS CH mide **x0.86** -la capa
                //  fuerte sale mas OSCURA que la suave-, CUERDA PULS MUTED GT
                //  x1.08, SUBS PURE x1.04, CAMPANAS SOFT BELL x1.09, contra el
                //  x1.12 que `CAPA_HZ` pide. En esos el tercer estrato no es
                //  una capa: es un fader, que es justo lo que la tercera capa
                //  vino a quitar.
                //
                //  No se arregla en la receta porque no es de la receta: son
                //  las formas de formantes fijos y las de espectro cerrado, que
                //  hacen con `brillo` cosas distintas y en sentidos contrarios
                //  -el mismo argumento que ya obligo a corregir EL RESULTADO en
                //  el nivel y en el reparto-. Aqui se mide el recorrido y, si
                //  falta, se inclina la capa FUERTE hasta el liston. La suave
                //  no se toca: es la que el toque flojo tiene que dar.
                //
                //  UN 5 % POR ENCIMA DEL LISTON y no clavado en el: la
                //  biseccion cierra a 0.10 dB -un 1.2 %-, asi que el margen es
                //  cuatro veces el error de la solucion. Y ni un punto mas: las
                //  veinticuatro que hoy pasan miden de x1.16 a x2.98, o sea que
                //  subir el objetivo moveria muestra que nadie ha acusado.
                constexpr double kCapaHzObj = 1.12 * 1.05;
                if (b2 < b0 * kCapaHzObj)
                {
                    lleva (kCapas - 1, z2, b0 * kCapaHzObj);
                    b2 = agudosCon (z2, 1.0f, aMedio);

                    //  Y SI LA FUERTE NO LLEGA, SE OSCURECE LA SUAVE.
                    //
                    //  Subir tiene tope y bajar no: `agudos` es una razon, asi
                    //  que con `k` grande la salida tiende al agudo solo y la
                    //  medida se satura -esta escrito arriba, en `resuelveK`-.
                    //  Con la capa fuerte sola quedaban **cinco de 384** sin
                    //  recorrido: SYNC SCREAM en **x1.00** -o sea el escalon
                    //  entero perdido-, TUBOS GEDACKT x1.02, TUBOS SMOOTH
                    //  x1.03, CUERDA PULS BASS GT x1.08 y COROS BASS CH x1.11,
                    //  que venia de x0.86 y se quedo a dos centesimas.
                    //
                    //  Bajar no se satura: con k -> 0 queda el grave solo. Y
                    //  ademas es lo que el toque flojo pide: un toque suave de
                    //  cualquier instrumento de verdad sale mas OSCURO, no solo
                    //  mas bajo. Se oscurece solo lo que falte, medido contra
                    //  la fuerte ya inclinada.
                    if (b2 < b0 * kCapaHzObj)
                    {
                        lleva (0, z0, b2 / kCapaHzObj);
                        b0 = agudosCon (z0, 1.0f, aMedio);
                    }
                }

                //  LA MEDIA GEOMETRICA, que es lo que hace los dos escalones
                //  iguales en dB. Y vale igual cuando la fuerte sale MAS OSCURA
                //  que la suave -pasa, y el banco lo caza aparte con CAPA_HZ-:
                //  la media sigue cayendo entre las dos.
                const double obj = std::sqrt (b0 * b2);
                const double bM  = agudosCon (zM, 1.0f, aMedio);
                //  Y si ya esta donde tiene que estar no se toca: inclinar por
                //  un 1 % seria gastar una pasada y mover una muestra que no lo
                //  necesita.
                if (bM > 1.0e-9 && std::abs (20.0 * std::log10 (bM / obj)) >= 0.10)
                {
                lleva (cMed, zM, obj);
                }
                }
            }
        }

        //  UNA GANANCIA POR OCTAVA, Y LAS DOS CAPAS DE ESA OCTAVA LA COMPARTEN.
        //
        //  Ni una sola para las diez ni una por zona. Con una sola -que fue la
        //  primera version- la sonoridad bailaba hasta **9.9 dB entre las cinco
        //  octavas** de un mismo preset: la curva K realza los 1-4 kHz, asi que
        //  la misma receta rendida dos octavas arriba mide mas fuerte, y el
        //  instrumento subia de volumen solo al subir de registro. Con una por
        //  zona -que es lo corto- la capa suave saldria tan alta como la fuerte
        //  y el instrumento dejaria de responder al toque, que es la mitad de la
        //  funcion.
        //
        //  Por octava y compartida: se quita la deriva -que es un artefacto de
        //  la ponderacion, no musica- y se conserva la unica diferencia de nivel
        //  que tiene que existir, que es la del golpe.
        for (int r = 0; r < kRaices; ++r)
        {
            //  Y LA MISMA GANANCIA A LOS DOS CANALES, medida sumando sus
            //  energias como manda BS.1770. Ver `Kits::gananciaSonoridad`.
            //  En mono la de un canal da EL MISMO numero: la estereo suma las
            //  dos energias y sube el objetivo la raiz de dos, asi que con
            //  `L == R` las dos cuentas coinciden. Se llama a la que toca en vez
            //  de duplicar el buffer para que la de dos canales sirva.
            float gCapa[kCapas] = {};
            for (int c = 0; c < kCapas; ++c)
            {
                const auto& Z = sb->zonas[(size_t) (r * kCapas + c)];
                gCapa[c] = est
                    ? Kits::gananciaSonoridad (dstL + Z.ini, dstR + Z.ini, Z.fin - Z.ini)
                    : Kits::gananciaSonoridad (dstL + Z.ini, Z.fin - Z.ini);
            }
            const float gz = gCapa[kCapas - 1];                 // la capa fuerte manda

            //  EL ESCALON DE UNA CAPA A OTRA SE REPARTE, y no se deja al azar
            //  de la forma.
            //
            //  Los escalares de capa -`fuerza`, `brillo`, `indice`, `capaMix`-
            //  son geometricos, o sea parejos en decibelios, pero lo que la
            //  forma HACE con ellos no lo es: medido en la raiz 0, CUERDA PULS
            //  subia **+3.71 dB y luego +1.02** -el primer escalon se llevaba el
            //  78 % del recorrido- porque el brillo abre el filtro de la cuerda
            //  y ahi satura, y CLAVES **+1.73 y luego +3.41** -66 %- porque su
            //  paso de banda se lleva el centro con el brillo y ahi arranca
            //  tarde. Los dos torcidos, y en sentidos contrarios: no hay un
            //  escalar comun que los enderece a la vez.
            //
            //  Lo que se corrige es el resultado medido, que es lo unico que las
            //  dos formas comparten. Los EXTREMOS no se tocan -la capa suave y
            //  la fuerte se quedan donde la receta las puso, o sea el recorrido
            //  entero del toque es el que era- y las de en medio se colocan en
            //  la escalera geometrica que va de una a otra. Con tres capas eso
            //  es UNA ganancia que se mueve, y CUERDA PULS pasa a +2.36 +2.36.
            const bool  medible = (gCapa[0] > 0.0f && gz > 0.0f);
            const float razon   = medible ? (gz / gCapa[0]) : 1.0f;   // sonoridad suave/fuerte

            //  Y LA CAPA DE EN MEDIO ES EL CERO DE LA REGLA QUE SE APUNTA.
            //  Ver `Sintes::pesoDeCapa` y `SampleBuffer::Zona::fuerza`.
            const float pesoMedio = pesoDeCapa (razon, kCapas / 2);

            for (int c = 0; c < kCapas; ++c)
            {
                auto& Z = sb->zonas[(size_t) (r * kCapas + c)];
                float gAplica = gz;
                float peso    = 1.0f;
                if (medible && gCapa[c] > 0.0f && kCapas > 1)
                {
                    peso     = pesoDeCapa (razon, c);
                    gAplica  = gCapa[c] * peso;
                }

                //  LO QUE ESTA CAPA LLEVA HORNEADO, APUNTADO PARA QUE EL MOTOR
                //  LO DESHAGA. El nivel ya lo pone la velocidad de la nota, que
                //  es continua; este escalon se le sumaba encima y la rampa
                //  sonaba a escalera. Medido por `Tests/instr.py:128-137`: 2.7
                //  dB en BAJOS y 5.5 en CUERDA PULS entre capas contiguas.
                //  Cuando no se pudo medir la sonoridad -`medible` falso- no
                //  hay escalon que deshacer y vale 1.0, que es "nada".
                Z.fuerza = (medible && pesoMedio > 0.0f) ? (peso / pesoMedio) : 1.0f;

                Kits::aplicaGanancia (dstL + Z.ini, Z.fin - Z.ini, gAplica, false);
                if (est) Kits::aplicaGanancia (dstR + Z.ini, Z.fin - Z.ini, gAplica, false);
            }
        }

        //  Y LO QUE NO SOSTIENE SE APAGA EN EL FILO, que es un chasquido.
        //
        //  Una familia que no sostiene se rinde entera y la voz llega al ultimo
        //  sample y para: ahi el ultimo valor SI se oye. Medido sobre las 144
        //  de las 384 que no sostienen (`Tests/instr.py`, regla del filo):
        //  **15 acaban por encima de 0.02**, la peor SITAR DRONE en **0.0451**,
        //  y PIANOS entera -GRAND 0.0272, SOFT P 0.0349, WARM P 0.0352- porque
        //  su cola natural es mas larga que el tope de 1.80 s que
        //  `zonaDe[r]` le da.
        //
        //  Alargar la muestra es lo que NO se hace: el cuerpo ya son 1.00 s por
        //  zona y las 384 juntas 4.4 GB. Lo que se hace es lo que hace
        //  cualquier fabrica de muestras con una cola recortada: cinco
        //  milisegundos de apagado en coseno alzado. A un sonido que ya esta
        //  decayendo eso no se oye -son 240 muestras de las 86 400 de la zona
        //  mas corta-, y lo que quita si se oye.
        if (! F.sostiene)
        {
            const int nFade = conSala ? (int) (kRate * 0.12) : juce::jmin (240, 1 + (int) (kRate * 0.005));   // la sala se apaga, no se corta
            for (int q = 0; q < kZonas; ++q)
            {
                const auto& Z = sb->zonas[(size_t) q];
                const int n = juce::jmin (nFade, (Z.fin - Z.ini) / 4);
                if (n <= 1) continue;
                for (int ch = 0; ch < (est ? 2 : 1); ++ch)
                {
                    float* d = (ch == 0) ? dstL : dstR;
                    for (int i = 0; i < n; ++i)
                    {
                        const float t = (float) i / (float) (n - 1);
                        const float gan = 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * t));
                        d[Z.fin - n + i] *= gan;
                    }
                }
            }
        }

        //  Y LAS GUARDAS SE ESCRIBEN AL FINAL, DESPUES DE LA GANANCIA.
        //
        //  Ver `kGuardas` para que son. Escribirlas dentro del bucle de arriba
        //  -que fue la primera version- las dejaba **sin la ganancia por
        //  octava**, porque `aplicaGanancia` corre sobre `Z.fin - Z.ini` y las
        //  guardas viven justo detras de `Z.fin`. El resultado medido: en la
        //  vuelta, dos muestras crudas contra un cuerpo escalado por 0.09, o sea
        //  un pico de **-0.549 donde la señal valia -0.045**. Un chasquido de
        //  libro, una vez por vuelta, puesto por el arreglo que venia a quitar
        //  los chasquidos. Copiando despues, la guarda es por construccion la
        //  misma muestra que el cuerpo ya publicado.
        //
        //  Lo que no da vueltas las deja a cero -el buffer ya viene limpio-, que
        //  es la verdad: detras del final de una campana no hay campana.
        if (F.sostiene)
            for (int q = 0; q < kZonas; ++q)
            {
                const auto& Z = sb->zonas[(size_t) q];
                std::memcpy (dstL + Z.fin, dstL + Z.bucleIni,
                             sizeof (float) * (size_t) kGuardas);
                if (est)
                    std::memcpy (dstR + Z.fin, dstR + Z.bucleIni,
                                 sizeof (float) * (size_t) kGuardas);
            }

        return SampleBuffer::Ptr (sb);
    }

    void lfoDeZona (int familia, int preset, const Preset& receta, int raiz,
                    double cuerpoSeg, double* lfoHz, double* bucleSeg)
    {
        const int fi = juce::jlimit (0, kFamilias - 1, familia);
        const int ri = juce::jlimit (0, kRaices   - 1, raiz);
        juce::ignoreUnused (preset, receta);
        const auto& F = kTabla[fi];

        if (! F.sostiene) { if (lfoHz) *lfoHz = -1.0; if (bucleSeg) *bucleSeg = 0.0; return; }

        const double hz = kHzRaiz * std::pow (2.0, (double) kRaiz[ri] / 12.0);
        double lfo = 0.0;
        const int cuerpo = largoBucle (hz, lfoHzDe (F.forma),
                                       juce::jlimit (0.30, 2.00, cuerpoSeg), &lfo);
        if (lfoHz)    *lfoHz = lfo;
        if (bucleSeg) *bucleSeg = (double) cuerpo / kRate;
    }

    // ------------------------------------------------------------------------
    //  UNA ZONA SUELTA, AL FACTOR QUE SE PIDA. Ver Sintes.h.
    // ------------------------------------------------------------------------
    void rindeZona (int familia, int preset, const Preset& receta,
                    int raiz, int capa, float* destino, int len, int os)
    {
        if (destino == nullptr || len <= 0) return;

        const int fi = juce::jlimit (0, kFamilias - 1, familia);
        const int pi = juce::jlimit (0, kPresets  - 1, preset);
        const int ri = juce::jlimit (0, kRaices   - 1, raiz);
        const int ci = juce::jlimit (0, kCapas    - 1, capa);
        const auto& F = kTabla[fi];
        const Preset P = acota (fi, receta);

        const double hz = kHzRaiz * std::pow (2.0, (double) kRaiz[ri] / 12.0);
        const double fs = kRate * (double) os;

        //  LA MISMA SEMILLA QUE EL PRODUCTO, o el patron mediria otro ruido y la
        //  diferencia entre los dos seria el ruido y no el pliegue.
        const int semilla = ((fi * 97 + pi) * 13 + ri) * 7 + ci + 1;

        //  SE SALTA EL ATAQUE: lo que se compara es el cuerpo. El salto es el
        //  mismo `pre` que usa `sintetiza`, para que las dos miren el mismo
        //  trozo del mismo sonido.
        const int pre = F.sostiene
            ? (int) (kRate * juce::jlimit (0.06f, 0.70f, P.atk + 0.10f))
            : (int) (kRate * juce::jmin (0.30f, P.atk + 0.02f));

        const int salida   = pre + len;
        const int crudoLen = Diezmador::largoDeRender (salida, os);
        const int mitad    = Diezmador::mitadDe (os);

        std::vector<float> crudo ((size_t) crudoLen, 0.0f);
        std::vector<float> baja  ((size_t) salida,   0.0f);

        rindeCrudo (crudo.data() + mitad, crudoLen - mitad, F, P, hz, ci, semilla,
                    F.sostiene ? (float) pre / (float) kRate : -1.0f, fs);
        Diezmador::diezma (crudo.data(), baja.data(), salida, os);

        std::memcpy (destino, baja.data() + pre, sizeof (float) * (size_t) len);
    }
}
