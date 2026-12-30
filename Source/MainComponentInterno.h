#pragma once

//  LO QUE COMPARTEN LAS CUATRO UNIDADES DE `MainComponent`.
//
//  `MainComponent.cpp` eran **19 290 lineas en un solo fichero** -254 funciones
//  miembro, un constructor de 2864 y un `resized()` de 4315-, asi que mover un
//  pixel de una ficha recompilaba tambien el arranque, los veintisiete pintores
//  y los catorce ganchos del banco. Se parte por AREA en cuatro unidades, y las
//  cuatro necesitan lo mismo.
//
//  Vivia en un `namespace` anonimo y en `static` sueltos, que con UNA unidad es
//  correcto y con cuatro son cuatro copias mas un aviso de «definida y no
//  usada» por cada unidad que no la llame. En `inline` hay una definicion y el
//  enlazador la une, que es lo que un ayudante compartido tiene que ser.
//
//  No se incluye desde fuera: lo incluyen las cuatro unidades y nadie mas.

#include "MainComponent.h"
#include "Kits.h"
#include "UiAudit.h"
#include "Lang.h"
#include "SystemInsets.h"
#include "Sistema.h"
#include "Denoise.h"
#include "Onsets.h"
#include "DeviceTier.h"
#include "MediaStore.h"

//  REFERENCES, ALL OF THEM.
//
//  kKey and kStepOff were copies, taken once when this translation unit
//  was initialised - so they froze the palette of whatever skin the app
//  happened to start in. Switching the chassis then repainted the body and
//  left every key wearing the old one: on GRAFITO that is a pale cap with
//  pale text on it, which is a control you can see and cannot read.
//
//  A skin token is mutable by definition. Anything that names one has to
//  keep naming it, not remember what it said.
inline const juce::Colour& kPadLoaded = ZatiColours::amber;
inline const juce::Colour& kAccent    = ZatiColours::amber;
inline const juce::Colour  kRec       = ZatiColours::red;      // semantic, never skinned
inline const juce::Colour& kStepOff   = ZatiColours::key;
inline const juce::Colour& kKey       = ZatiColours::key;

//  WHICH TOKEN A CAP WAS PAINTED WITH, remembered on the cap itself.
//
//  applySkin used to restyle about eight buttons by name and leave the
//  other sixty wearing the palette they were built with. On a chassis
//  change the body, the plates and the LCD all moved and every key stayed
//  behind - a cream cap on a petrol machine, and on GRAFITO a pale cap
//  with pale text. A colour taken from a mutable token has to be RETAKEN,
//  and the only way to retake it is to know which token it was.
enum Role { roleKey = 0, roleAccent = 1, roleRec = 2, roleFixed = 3 };

//  LA GANANCIA DE UN PAD, EN DECIBELIOS.
//
//  Era un mando lineal de 0 a 1 con paso 0.01, y eso son dos fallos en el
//  mismo control. Arriba no habia margen: una muestra grabada baja se
//  quedaba baja, porque 1.0 era el tope y no existia forma de subirla sin
//  volver a grabarla. Y abajo la escala esta al reves de como se oye: de
//  0.01 a 0.02 hay 6 dB - un salto enorme - y de 0.99 a 1.00 hay 0.09 dB,
//  que no se oye. Cien pasos, y la mitad de ellos repartidos en los ultimos
//  0.8 dB del recorrido.
//
//  En decibelios el paso es constante para el oido en todo el recorrido, y
//  hay 12 dB por encima de la unidad para levantar lo que se grabo bajo.
//  El valor guardado sigue siendo la amplitud lineal, asi que los proyectos
//  de antes cargan exactamente igual: lo que cambia es la escala del mando,
//  no lo que hay debajo.
constexpr double kGainMinDb = -60.0;   // el ultimo paso de abajo es SILENCIO
constexpr double kGainMaxDb =  12.0;

//  COMO SE LLAMA UN PAD CUANDO HAY QUE DECIRLO EN UNA FRASE.
//
//  «El pad 34» no lo encuentra nadie: la mano busca por banco y hueco, que es
//  como estan la rejilla, el selector del RACK y el menu de instrumentos. Dos
//  cifras siempre, que un «9» que pasa a «10» cambia de ancho y estas frases
//  van en el renglon de estado.
inline juce::String etiquetaPad (int pad)
{
    const int banco = pad / AudioEngine::kPadsPerBank;
    const int hueco = pad % AudioEngine::kPadsPerBank;
    return juce::String::charToString ((juce::juce_wchar) ('A' + banco))
         + (hueco + 1 < 10 ? "0" : "") + juce::String (hueco + 1);
}

inline float gainFromDb (double db) noexcept
{
    return db <= kGainMinDb ? 0.0f : (float) juce::Decibels::decibelsToGain (db);
}

inline double dbFromGain (float g) noexcept
{
    return juce::jlimit (kGainMinDb, kGainMaxDb,
                         juce::Decibels::gainToDecibels ((double) g, kGainMinDb));
}

//  Lo que lee TalkBack en una ranura de efecto vacia: con «VACIA» a secas eran seis iguales seguidas y no se sabia de que.
inline juce::String ranuraVacia (int s) { return T ("EFECTO") + " " + juce::String (s + 1) + ", " + T ("VACIA"); }

//  El rotulo del mando: "-inf dB" abajo del todo, y signo siempre, porque
//  un "3 dB" sin signo no dice si sube o baja.
//  Y EL ENVOLTORIO DE DIRECCION AQUI DENTRO, que es donde esta escrito el
//  numero. Lang::ltr estaba puesto en cuatro lecturas y faltaba en las de
//  ganancia -el mando del pad, el master y los dieciseis de la mesa, que
//  pasan todos por aqui-: en arabe, "-inf dB" se reordena y sale "dB inf-",
//  y "+3.0 dB" pone el signo al otro lado. Es exactamente el fallo que
//  Lang.h cuenta con "OUT " + "-inf".
inline juce::String gainText (double db, bool withUnit)
{
    if (db <= kGainMinDb)
        return Lang::ltr (juce::String::fromUTF8 ("-\xe2\x88\x9e") + (withUnit ? " dB" : ""));

    //  El signo, de lo que se LEE: en arm64 un pad a cero da 1e-7 y salia «+0.0 dB» (telefono).
    const double lee = withUnit ? std::round (db * 10.0) / 10.0 : std::round (db);
    const juce::String n = withUnit ? juce::String (std::abs (lee), 1) : juce::String ((int) std::abs (lee));
    return Lang::ltr ((lee > 0.0 ? "+" : lee < 0.0 ? "-" : "") + n + (withUnit ? " dB" : ""));
}

inline juce::Colour roleColour (int role)
{
    switch (role)
    {
        case roleAccent: return ZatiColours::amber;
        case roleRec:    return ZatiColours::red;
        case roleKey:
        default:         return ZatiColours::key;
    }
}

inline void styleButton (juce::TextButton& b, juce::Colour c)
{
    b.getProperties().set ("role", c == ZatiColours::amber ? (int) roleAccent
                                 : c == ZatiColours::red   ? (int) roleRec
                                 : c == ZatiColours::key   ? (int) roleKey
                                                           : (int) roleFixed);

    //  Text is chosen by MEASURING it against the cap it lands on, in
    //  both states. See ZatiColours::textOn - the old dark-cap ternary
    //  assumed which of the two inks was the dark one, and that stops
    //  being true the moment the chassis can be dark.
    const auto onCap = b.findColour (juce::TextButton::buttonOnColourId);
    b.setColour (juce::TextButton::buttonColourId, c);
    b.setColour (juce::TextButton::textColourOffId, ZatiColours::textOn (c));
    b.setColour (juce::TextButton::textColourOnId,  ZatiColours::textOn (onCap));
}

//  "THIS CAP LIGHTS IN THE ACCENT" IS A ROLE, NOT A COLOUR.
//
//  Twenty-three places wrote `setColour (buttonOnColourId, kAccent)` at
//  construction, and applySkin refreshed three of them. Every other lit cap
//  in the app - the four bank chips, the bar selector, the settings tabs,
//  REV / LOOP / AUTOCUT, MODO, the song brushes, the pattern buttons -
//  kept the accent of whatever skin the app happened to start in. You could
//  not see it until you pressed one, which is exactly why it survived: the
//  face repainted correctly and then a single button lit up amber on a
//  petrol machine.
//
//  So the fact is recorded on the button and applySkin re-applies it to
//  every cap that carries the mark. The lit-state text is MEASURED against
//  the accent for the same reason the resting text is (see textOn): on a
//  dark accent, light ink; on a bright one, dark.
inline void litAccent (juce::TextButton& b)
{
    b.getProperties().set ("lit", 1);
    b.setColour (juce::TextButton::buttonOnColourId, ZatiColours::accent);
    b.setColour (juce::TextButton::textColourOnId,   ZatiColours::textOn (ZatiColours::accent));
}

//  UN CONTADOR DE UNO NO DICE «1 PADS».
//
//  Llego en una foto del telefono: la pagina CANALES de la mesa con «01 1 PADS»
//  en tres de sus cuatro filas. Ese rotulo lo componen TRES sitios -la fila de
//  canal, la cabecera del RACK y el renglon de continuidad de la cara- y es la
//  misma frase en los tres, asi que la decision vive UNA vez y no tres.
//
//  El plural solo mueve dos columnas de cuatro: en chino va con clasificador y
//  en arabe la forma de uno ya es distinta -«باد واحد»-, que es justo por lo
//  que esto no se arregla quitandole la «S» al literal espanol. El precedente
//  es de la casa y se sigue: `Exporter.h` elige entre «%1 archivo» y «%1
//  archivos», y la sesion restaurada entre «[1 pad]» y «[%1 pads]».
//
//  No cuesta un pixel: la forma de uno es mas corta que la de muchos.
inline juce::String padsTexto (int n, bool continuidad = false)
{
    if (n == 1)
        return T (continuidad ? "1 PAD|cont" : "1 PAD");

    return T (continuidad ? "%1 PADS|cont" : "%1 PADS",
              Lang::ltr (juce::String (n)));
}

//  efectos#rutas: un canal se llama por su numero; que haga de retorno lo dice su rotulo.
inline juce::String nombreCanalMesa (int c)
{
    return T ("CANAL %1", Lang::ltr (juce::String (c + 1)));
}

//  UNA FILA DE RADIO DICE COMO SE LLAMA.
//
//  El id de grupo era un numero pelado repetido en dieciseis sitios y sin nada
//  que dijera de quien es, y eso costo exactamente lo que tenia que costar: los
//  cuatro chips de TOMAS y los dos del MONITOR escribian los dos `7312` y
//  colgaban los dos de `setSheet.cuerpo`, asi que para JUCE eran UNA fila de
//  seis. Nadie lo vio leyendo, porque las dos lineas estan a treinta y cinco de
//  distancia y las dos dicen lo mismo.
//
//  Con el nombre al lado del numero, el banco puede preguntar lo que ninguna de
//  sus catorce reglas de geometria puede: si dos filas DISTINTAS comparten
//  grupo -que es este fallo- y si una fila visible tiene exactamente una
//  encendida -que es el de la mesa-. Es la regla de la marca `valor` de los
//  iconos: lo dice la app, que es quien lo sabe, y no una lista en Python que
//  solo sabria medir una de las cuatro compilaciones.
//
//  `puedeVacia` es la unica excepcion que la poblacion tiene, y tambien la dice
//  la app: las seis ranuras de efecto del XY salen con CERO encendidas en las 28
//  corridas de esa ficha, y es correcto - desde que las ranuras nacen vacias, un
//  tipo que no esta puesto no tiene tapa que encender.
inline void filaDeRadio (juce::Button& b, const char* fila, int grupo,
                         bool puedeVacia = false)
{
    b.setRadioGroupId (grupo);
    b.getProperties().set ("fila", juce::String (fila));
    if (puedeVacia)
        b.getProperties().set ("filaVacia", 1);
}

//  PULSAR UNA TAPA COMO LA PULSA UN DEDO: se mudo a `UiAudit.h`.
//
//  Los ganchos del banco llamaban a `b->onClick()` a pelo, y eso estaba escrito
//  OCHO veces en `MainComponent_Audit.cpp` -la misma regla copiada ocho veces-.
//  Vivia aqui, y aqui solo la ven las cuatro unidades de MainComponent: `Main.cpp`
//  -donde vive el fuzz- NO incluye esta cabecera por contrato, asi que apretaba
//  con `triggerClick()` y no apretaba nada. Ver `pulsaTapa` en `UiAudit.h`.

// Cycle the 3 primaries across the 8 pattern banks so each has its own
// colour identity in the chain-include row.
// Pattern banks are told apart by TONE, not hue: the chassis carries no
// colour of its own, so three steps of ink stand in for what used to be
// three primaries. Re-read every call — the skin shifts the base tone.
inline juce::Colour patternRowColour (int idx)
{
    const juce::Colour tones[3] = { ZatiColours::accent,
                                    ZatiColours::accent.brighter (0.60f),
                                    ZatiColours::accent.brighter (1.25f) };
    return tones[(size_t) (idx % 3)];
}

// ============================================================================
//  EL ROTULO Y EL DIBUJO DE UNA TAPA DE TRANSPORTE VAN JUNTOS.
//
//  `X.setButtonText (on ? T("STOP") : T("PLAY"))` estaba escrito en SIETE
//  sitios. Anadir el icono al lado habria sido anadir un octavo sitio del que
//  olvidarse, y el sintoma seria una tapa que dice STOP con el triangulo de
//  PLAY dibujado: peor que no tener icono, porque los dos se contradicen.
// ============================================================================
//  UNA BANDA DE TITULO SE PARA ANTES DE LA TAPA QUE COMPARTE SU RENGLON, EN EL
//  LADO EN QUE ESTE.
//
//  Estaba escrito seis veces como `banda.setRight (jmin (derecha, tapa.getX()
//  - aire))`, y esa cuenta solo vale en tres idiomas de los cuatro: en arabe la
//  x de cerrar esta a la IZQUIERDA, asi que recortar por la derecha no recorta
//  nada y el titulo pasa por debajo de ella. Medido: 28 casos del titulo del
//  pad y 7 del de la mesa, todos en arabe, mas los de XY e INSTRUMENTOS.
//
//  El lado se decide comparando los CENTROS y no preguntando por el idioma:
//  quien sabe donde esta la tapa es la tapa.
inline juce::Rectangle<int> antesDe (juce::Rectangle<int> banda, juce::Rectangle<int> b,
                                 int aire = Metrics::xs)
{
if (b.isEmpty()) return banda;

if (b.getCentreX() >= banda.getCentreX())
    banda.setRight (juce::jmax (banda.getX(), juce::jmin (banda.getRight(), b.getX() - aire)));
else
    banda.setLeft  (juce::jmin (banda.getRight(), juce::jmax (banda.getX(), b.getRight() + aire)));
return banda;
}

//  Y LA MISMA, DANDOLE LA TAPA. Cuidado con el espacio de coordenadas: una
//  tapa devuelve sus limites relativos a SU PADRE, y la banda del titulo suele
//  venir de sheetBounds, que va en coordenadas de la cara. Los dos coinciden
//  mientras la tapa cuelgue de la ficha - y las de XY cuelgan de XyPanel, asi
//  que ahi la comparacion se hacia con 88 px de diferencia y el titulo se metia
//  diez pixeles debajo de MOMENTANEO. Para ese caso esta la version de arriba,
//  a la que se le pasa el rectangulo ya convertido.
inline juce::Rectangle<int> antesDe (juce::Rectangle<int> banda, const juce::Component& tapa,
                                 int aire = Metrics::xs)
{
if (! tapa.isVisible()) return banda;
return antesDe (banda, tapa.getBounds(), aire);
}

//  Y LA MISMA PARA VARIAS TAPAS A LA VEZ, que es la que hay que usar en cuanto
//  hay mas de una — y la razon es un fallo medido, no una comodidad.
//
//  1. ENCADENAR `antesDe (antesDe (antesDe (...)))` SE CIERRA SOBRE SI MISMO.
//     Cada llamada decide el lado comparando con el centro de la banda QUE LE
//     LLEGA, y ese centro se mueve con cada corte, asi que a partir del tercero
//     se juzga contra una referencia que ya no es la del renglon. En la
//     cabecera de SEC, a 412x915: entraba 33..379, MIDI caia a la izquierda del
//     centro ya movido (144 < 160) asi que cortaba por la IZQUIERDA y la banda
//     saltaba a 172..288 —o sea al hueco ENTRE las tapas— y las dos ultimas la
//     cerraban a 172..172.
//
//  2. Y REPARTIR POR LADOS TAMPOCO VALE, que fue el primer arreglo y se midio
//     igual de mal: las cinco tapas de SEC RODEAN el centro del renglon -MIDI y
//     1:1 a la izquierda de 206, las otras tres a la derecha- asi que cortando
//     una vez por lado la banda vuelve a quedar atrapada entre los dos grupos,
//     224..224. El hueco de verdad esta en el EXTREMO, 33..116.
//
//  Lo que se pregunta es lo unico que no depende de donde caiga el centro de
//  nada: **cual es el hueco mas ancho que queda en el renglon** una vez quitado
//  lo que ocupan las tapas. Con eso SEC sale 33..116, 83 px, que es lo que hay
//  de verdad — y sigue valiendo espejado, porque un hueco no tiene idioma.
//
//  El titulo pedia 29 px y recibia 0: se publicaba, `plano.py` decia que la
//  ficha tiene titulo, y en el telefono no habia titulo. **89 rotulos con ancho
//  cero** en cuatro tamaños y los cuatro idiomas.
inline juce::Rectangle<int> dejaSitio (juce::Rectangle<int> banda,
                                       std::initializer_list<const juce::Component*> tapas,
                                       int aire = Metrics::xs)
{
//  Sin reservas: el renglon de una cabecera no lleva mas tapas que estas.
static constexpr int kMaxTapas = 12;
std::array<std::pair<int, int>, kMaxTapas> ocupa {};
int n = 0;

for (auto* t : tapas)
{
    if (t == nullptr || ! t->isVisible() || n >= kMaxTapas) continue;
    const auto b = t->getBounds();
    if (b.isEmpty()) continue;
    //  El aire se le suma a la TAPA y no se le resta al hueco: asi el margen
    //  vale igual por los dos lados sin tener que saber por cual se corta.
    ocupa[(size_t) n++] = { b.getX() - aire, b.getRight() + aire };
}

if (n == 0) return banda;

std::sort (ocupa.begin(), ocupa.begin() + n);

//  Barrido de izquierda a derecha quedandose con el hueco mas ancho.
int mejorX = banda.getX(), mejorW = 0, libre = banda.getX();
auto mira = [&] (int hasta)
{
    if (hasta - libre > mejorW) { mejorW = hasta - libre; mejorX = libre; }
};

for (int i = 0; i < n; ++i)
{
    mira (juce::jmin (ocupa[(size_t) i].first, banda.getRight()));
    libre = juce::jmax (libre, ocupa[(size_t) i].second);
}
mira (banda.getRight());

return banda.withX (mejorX).withWidth (juce::jmax (0, mejorW));
}

//  LA CABECERA DE UNA FICHA, CENTRADA EN EL RENGLON QUE `resized()` RESERVO.
//
//  Llego mirando la foto de una ficha: «el espacio que hay entre el texto de
//  PAD 1 y el primer menu -donde pone 01, OIR y la x- esta mas abajo que la
//  parte de arriba del texto». Y no era de esa ficha.
//
//  El maquetado abre TODAS con `inner.removeFromTop (Metrics::hit)` -cuarenta
//  pixeles- y coloca sus tapas ahi con `withSizeKeepingCentre`, o sea con el
//  centro en y+20. El PINTOR se inventaba su propia banda del MISMO
//  rectangulo: `removeFromTop (16)`, centro en y+8. **DOCE PIXELES**, y no en
//  una ficha sino en VEINTIUNA - mas 18 en XY, 9 en EXPORTAR y 0 en las siete
//  que ya pasaban una banda centrada.
//
//  Cuatro numeros -16, 14, 18 y 12- para una banda que el maquetado ya habia
//  reservado: es la familia de *INSTRUMENTOS se pintaba desde la TARJETA y se
//  maquetaba desde el CUERPO*, y la regla de la casa es la misma - la banda la
//  publica quien la reserva.
//
//  Se DESPLAZA y no se agranda, que es lo que hace que esto no cueste un
//  pixel: el rectangulo que se le da al que llama sigue avanzando lo mismo,
//  asi que lo que el pintor dibuje debajo cae exactamente donde estaba. Y
//  `alto` es el de la CABECERA ENTERA cuando lleva subtitulo -diecisiete mas
//  catorce-, o el titulo se bajaria encima de el: los dos se mueven juntos y
//  la pareja queda centrada, que es lo que hace una cabecera de dos lineas en
//  cualquier aparato.
//  Y CUANTO MIDE ESA CABECERA: una linea, o dos si la segunda se va a
//  dibujar de verdad. Se pregunta ANTES de colocar el titulo y con el texto
//  puesto, que es la escalera de siempre: en 280x653 el renglon de ayuda del
//  piano no cabe ni en su forma corta, asi que ahi la cabecera es de UNA linea
//  y centrar la pareja dejaba el titulo siete pixeles alto. Veintiun hallazgos,
//  todos en la pantalla mas estrecha.
inline int altoCabecera (bool conSegunda) noexcept
{ return Metrics::bandaTitulo + (conSegunda ? Metrics::bandaSubtitulo : 0); }

inline juce::Rectangle<int> centraEnRenglon (juce::Rectangle<int> banda, int altoCabecera = 0)
{
    const int total = altoCabecera > 0 ? altoCabecera : banda.getHeight();
    return banda.translated (0, (Metrics::hit - total) / 2);
}

//  EL CROMO DE UNA FICHA, QUE ESTABA ESCRITO A MANO EN VEINTIUN SITIOS.
//
//  Marco, renglon de cabecera y frontera con el cuerpo es el prefijo de la
//  peticion de CUALQUIER ficha, y cada una lo sumaba por su cuenta. De ahi
//  salia la mitad de la dispersion que se ve al pasar de un pop-up a otro:
//
//    - el marco vertical como `Metrics::md * 2` en vez de `2 * margenFichaY`,
//      veintiuna veces. Valen lo mismo HOY y son dos reglas: el dia que el
//      marco cambie, esas veintiuna se quedan con el de ayer y nada falla.
//    - la banda de titulo como `16` a pelo y la de subtitulo como `14`, trece
//      veces, mientras el pintor de al lado las pide por su nombre.
//    - y la frontera bajo la cabecera como `md` (12) en el PRESUPUESTO donde
//      la colocacion pone `sm` (8): cuatro fichas pidiendo cuatro pixeles que
//      no colocan.
//
//  El comentario de la peticion del selector de pads lo deletreaba el solo -
//  «2*12 + 40 + 12 + 4*44 + 3*4 + 8 + 40 = 312»- y esa MISMA funcion coloca
//  ocho doce lineas mas abajo.
//
//  Que token lleva cada pieza lo dice `Tests/maqueta.md` y lo que vale lo dice
//  `Metrics`; aqui solo se suman. El subtitulo NO aparece porque no cuesta
//  alto: vive dentro del renglon de cabecera, centrado junto al titulo por
//  `centraEnRenglon`, que es lo que hace que una ficha con dos lineas y otra
//  con una midan lo mismo por arriba.
namespace Ficha
{
    //  El marco de la tarjeta, arriba y abajo.
    inline constexpr int marco = 2 * Metrics::margenFichaY;

    //  Marco + cabecera + frontera. El prefijo de toda peticion.
    inline constexpr int cromo = marco + Metrics::hit + Metrics::sm;

    //  Y con su fila de pestanas, debajo de la cabecera. `tabsH` es la fila
    //  CON su frontera -una fila o dos segun quepan los rotulos, mas el `sm`
    //  que la separa del cuerpo-, que es exactamente como la calculan las dos
    //  fichas que la tienen: se pasa medida en vez de que esto la adivine.
    inline constexpr int cromoConPestanas (int tabsH) noexcept
    { return marco + Metrics::hit + Metrics::sm + tabsH; }

    //  LA CABECERA DESNUDA. Una ficha cuyo renglon de titulo no lleva mas que
    //  la cruz no reserva renglon: la cruz baja a la fila de pestanas y el
    //  titulo ocupa lo que mide. Es AJUSTES y esta medido -veinticuatro pixeles
    //  menos de tarjeta- y no vale para las otras tres que tienen pestanas,
    //  porque en esas el renglon del titulo lleva ademas el selector de pad, el
    //  interruptor de vista o la ventana de pistas.
    inline constexpr int cromoDesnudo (int tabsH, bool subtitulo) noexcept
    {
        return marco + Metrics::bandaTitulo
             + (subtitulo ? Metrics::bandaSubtitulo : 0)
             + Metrics::sm + tabsH;
    }

    //  EL RENGLON DE AYUDA DEL FONDO: su frontera y una banda por linea. Lo
    //  reserva el MAQUETADO y no el pintor - cuando lo talla el pintor de
    //  `inner`, el presupuesto no se entera y la ficha ocupa mas de lo que
    //  pide, que es la familia de la fila de CADENA.
    inline constexpr int pie (int lineas = 1) noexcept
    { return Metrics::sm + lineas * Metrics::bandaSubtitulo; }
}


//  SI UN ROTULO PINTADO CABE ENTERO EN SU BANDA.
//
//  `drawFittedText` no dice que no: aprieta hasta el minimo que se le pasa y a
//  partir de ahi CORTA, y eso solo se ve mirando la pantalla. Los quince
//  renglones de ayuda de esta app se dibujaban asi sobre la banda que hubiera:
//  el del piano pedia 316 px con 41 en 280x653 -o sea que se veia un octavo de
//  frase- y el del navegador 273 con 181.
//
//  Se mide con el MISMO apreton con el que se dibuja, que es la trampa de
//  siempre: `apunta` medía a 1.0 mientras el dibujo iba a 0.8, o sea la misma
//  regla escrita con dos numeros.
inline bool cabeEntero (juce::Graphics& g, juce::Rectangle<int> banda,
                        const juce::String& t, float apreton = 1.0f)
{
    if (t.isEmpty() || banda.getWidth() <= 0) return false;
    const float pide = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) * apreton;
    return (int) std::ceil (pide) <= banda.getWidth();
}

//  Y LA VERSION QUE CAE POR ORDEN, para el renglon que lleva DATO y AYUDA.
//
//  El del piano es «toca el teclado para oir, la rejilla para escribir  ·
//  OCTAVA C-1 - C»: la primera mitad es ADORNO -siempre dice lo mismo, y el
//  manual lo dice entero- y la segunda es el DATO, lo unico que cambia y lo
//  unico que no se puede deducir mirando la pantalla. Donde no caben los dos se
//  cae la ayuda y queda el dato, que es la misma regla que gobierna el icono
//  contra la palabra en una tapa.
//
//  Y NO se parte en dos lineas, que es lo primero que sale: cuesta ALTO, que es
//  lo unico que no sobra en una ficha — este proyecto lleva diez parrafos
//  contando lo que costo cada fila que aparecio.
inline juce::String ayudaYDato (juce::Graphics& g, juce::Rectangle<int> banda,
                                const juce::String& ayuda, const juce::String& dato,
                                const juce::String& union_, float apreton = 1.0f)
{
    const auto todo = ayuda + union_ + dato;
    if (cabeEntero (g, banda, todo, apreton)) return todo;
    if (cabeEntero (g, banda, dato,  apreton)) return dato;
    return {};
}

//  Y LA ESCALERA DE UN TITULO DE VARIOS CAMPOS, que es la MISMA que ya usa el
//  renglon de continuidad de la cabecera —«SESION NOCTURNA · 64 PADS · HACE
//  2 D»— y por eso vive aqui y no escrita dos veces: se parte del campo que no
//  se puede deducir mirando la maquina y se van sumando los demas mientras
//  quepan enteros.
//
//  Cada campo trae SU separador delante, porque no todos usan el mismo: en el
//  titulo del piano «PAD 5» se une con un punto y el nombre del pad con tres
//  espacios. Con un separador unico habria que elegir uno de los dos y el otro
//  se leeria mal.
//
//  Lo que costo: «PIANO · PAD 64  ARP» pedia 104 px con 99, y «PASOS · PAD 64
//  ARP · P1» 139 con 128, en 280x653 y en los cuatro idiomas. El nombre de un
//  pad no tiene largo con el que contar -uno importado de Instagram es
//  «instagram_1786902180894(44.1K)»- asi que un titulo que lo lleve dentro no
//  puede prometer que cabe.
//  PINTAR UN COMPONENTE SOBRE UNA IMAGEN Y CONTAR EN QUE SE DIFERENCIAN DOS.
//
//  Es como se mide lo que se PINTA y no es un componente: un marco de modo, la
//  miniatura de un bloque, un cabezal. Vivian dentro de `auditModos` y ahi
//  estaban bien mientras hubo un solo cliente; en cuanto hubo dos salieron,
//  que es lo mismo que ya le paso a `normaliza` dentro de `render`.
inline juce::Image zatiPinta (juce::Component& c)
{
    juce::Image img (juce::Image::ARGB, juce::jmax (1, c.getWidth()),
                     juce::jmax (1, c.getHeight()), true);
    juce::Graphics gg (img);
    c.paint (gg);
    return img;
}

inline int zatiDifieren (const juce::Image& a, const juce::Image& c)
{
    if (a.getWidth() != c.getWidth() || a.getHeight() != c.getHeight()) return -1;
    int n = 0;
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x)
            if (a.getPixelAt (x, y) != c.getPixelAt (x, y)) ++n;
    return n;
}

//  LA FUENTE DEL NOMBRE DE UNA FAMILIA, escrita UNA vez. La mide `resized()`
//  para decidir si el conmutador del preset cabe en el renglon de la cabecera,
//  y la usa el pintor para dibujarlo: dos numeros aqui serian una decision
//  tomada con una letra y un dibujo hecho con otra, que es el fallo que ya
//  costo 93 apretones inexistentes en `captionOf` y la fila de CARCASA a 4 px.
inline juce::Font fuenteFamilia (int altoBanda)
{
    return ZatiColours::displayFont (juce::jmin (26.0f, (float) altoBanda * 0.46f));
}

//  LA PANTALLA DEL PRESET, escrita UNA vez: la fuente y el texto.
//
//  La MIDE `resized()` -para decidir si el conmutador cabe en el renglon de la
//  cabecera y cuanto ancho le toca al cristal- y la DIBUJA el pintor. Escritas
//  dos veces serian dos reglas, y la que se quedara vieja dejaria un cristal
//  que pide un ancho y dibuja otro: exactamente el fallo que ya costo doce
//  pixeles en las veintiuna cabeceras.
inline juce::Font fuentePreset()
{
    return ZatiColours::rotuloFont (Metrics::fLabel);
}

inline juce::String textoPreset (int fam, int pre)
{
    if (fam < 0 || pre < 0) return "-";
    return Lang::ltr (juce::String (pre + 1) + "/" + juce::String (Sintes::kPresets))
               + "   " + juce::String (Sintes::tabla()[fam].p[pre].nombre);
}

//  Y EL ANCHO SE PIDE PARA EL PEOR DE LOS DIECISEIS Y NO PARA EL PUESTO.
//
//  Las flechas cambian de preset sin salir de la ficha, asi que un cristal
//  medido contra el que hay puesto cambiaria de ancho en cada toque - y una
//  fila que se recoloca al pasar de «1/16 NYLON» a «14/16 BRIGHT GT» se lee
//  como un fallo. Se mide el mas ancho de la familia y no se mueve.
inline int anchoPeorPreset (int fam)
{
    if (fam < 0) return Metrics::hit;
    const auto f = fuentePreset();
    int peor = 0;
    for (int i = 0; i < Sintes::kPresets; ++i)
        peor = juce::jmax (peor, (int) std::ceil (juce::GlyphArrangement::getStringWidth (
                                                      f, textoPreset (fam, i))));
    return peor;
}

inline juce::String campoAcampo (const juce::Font& fuente, int ancho,
                                 const juce::String& base,
                                 const juce::StringArray& campos,
                                 float apreton = 1.0f)
{
    auto cabe = [&fuente, ancho, apreton] (const juce::String& t)
    {
        return (int) std::ceil (juce::GlyphArrangement::getStringWidth (fuente, t) * apreton)
                   <= ancho;
    };

    juce::String linea = base;
    for (const auto& c : campos)
        if (c.isNotEmpty() && cabe (linea + c))
            linea += c;

    return linea;
}

//  LA TAPA DEL MODO, que dice lo que SUENA y no lo que va a pasar si la tocas.
//
//  Es la misma gramatica que `transporte`: la tapa lleva el nombre del estado
//  en el que esta -CICLO o ARREGLO- con su dibujo, asi que se lee de un
//  vistazo sin acordarse de nada. Una tapa que dijera "IR A CANCION" obligaria
//  a mirar si esta encendida para saber donde estas.
//  Y CON CLAVE PROPIA Y PALABRA PROPIA, que hicieron falta las dos y en dos
//  tandas distintas.
//
//  La tapa decia `T("CANCION")` y la pestana que abre la ficha dice `T("SONG")`,
//  cuya fila en espanol es tambien «CANCION»: en la cara en modo cancion habia
//  DOS tapas con la MISMA palabra y el MISMO dibujo, una abriendo una ficha y
//  la otra cambiando lo que toca PLAY. La clave propia lo desacoplo; el texto
//  paso a «MODO CANCION» y **se deshizo**, porque esa fila se reparte por el
//  TEXTO y pedia 70 px donde tiene 51: de 0 TRUNC a 211. Asi que la clave se
//  quedo y la palabra volvio, y con ella el homonimo — que es lo que este
//  comentario dio por arreglado una tanda entera.
//
//  Ahora la palabra tampoco es la de nadie: CICLO y ARREGLO. La segunda es la
//  que esta casa ya usa para la linea de tiempo -«grabar al arreglo», «las
//  herramientas de arreglo»- y la primera no es BUCLE porque BUCLE ya es el
//  tramo de la cancion, y volveria a chocar en la ficha donde esta tapa
//  tambien vive. Las dos son mas cortas que las que sustituyen, asi que no
//  cuestan un pixel: 3736 TOUCH a 3726.
//
//  Y lo canto una regla NUEVA -`gemelas`, en `Tests/planos.py`- porque ninguna
//  de las once de `expo.py` puede verlo: dos tapas con la misma palabra se
//  maquetan perfectas. `Tests/desglose.py`, que fue quien lo encontro la
//  primera vez, no corre en CI y ademas mide el estado APAGADO, donde las
//  cuatro dicen PATRON. Y en su primera corrida saco una SEGUNDA que no habia
//  visto nadie: en la pagina del piano, la pestana PATRON y esta.
//
//  El DIBUJO se queda: sigue significando lo mismo y la pareja ya se separa
//  por la palabra, que es lo que se lee primero.
inline void modoTapa (juce::TextButton& b, bool cancion)
{
b.setButtonText (T (cancion ? "MODO CANCION|modo" : "MODO PATRON|modo"));
b.getProperties().set ("icono", (int) (cancion ? Iconos::Id::cancion : Iconos::Id::patron));
b.repaint();
}

//  La tapa de la fuente en EXPORTAR: dice lo que se va a escribir, con las
//  palabras de la linea «fuente» de la propia ficha.
//  LA RUTA COMO LA LEE UNA PERSONA: desde su carpeta personal, «~/Music/ZATI»,
//  y no «/tmp/claude-0/…» o «/storage/emulated/0/…» enteras (feria, J1, J3 y
//  J5). Fuera de casa se queda con las dos ultimas carpetas.
inline juce::String rutaCorta (const juce::File& f)
{
    const auto casa = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    if (f == casa) return "~";
    if (f.isAChildOf (casa)) return "~/" + f.getRelativePathFrom (casa);
    const auto padre = f.getParentDirectory();
    return (padre.getFileName().isNotEmpty() ? juce::String::fromUTF8 ("…/") + padre.getFileName() + "/" : juce::String ("/"))
           + f.getFileName();
}

//  TEXTO QUE NO ES UN NUMERO NO MUEVE EL MANDO. JUCE lee «abc» como 0 y lo
//  recorta al minimo: en la feria (J4) un tempo escrito mal se quedaba en 60.
//  Sin una cifra, y si no es la palabra de uno de los dos extremos -«off»,
//  «-inf»-, el valor se queda donde estaba. Se envuelve el lector que el
//  mando ya tuviera, asi que los que leen sus propias unidades siguen igual.
inline void textoInvalidoConserva (juce::Component& raiz)
{
    for (auto* c : raiz.getChildren())
    {
        if (auto* sl = dynamic_cast<juce::Slider*> (c))
        {
            auto previo = sl->valueFromTextFunction;
            sl->valueFromTextFunction = [sl, previo] (const juce::String& t)
            {
                const auto u = t.trim();
                const bool cifra = u.containsAnyOf ("0123456789");
                const bool extremo = u.equalsIgnoreCase (sl->getTextFromValue (sl->getMinimum()).trim())
                                  || u.equalsIgnoreCase (sl->getTextFromValue (sl->getMaximum()).trim());
                if (! cifra && ! extremo)
                    return sl->getValue();
                if (previo) return previo (t);
                return u.initialSectionContainingOnly ("0123456789.,-+").replaceCharacter (',', '.').getDoubleValue();
            };
        }
        textoInvalidoConserva (*c);
    }
}

//  LO TECLEADO DEJA EL ESTADO ENCARGADO, como un dedo que se levanta. El oido
//  de toques (`OidoDeToques`) solo escucha mouseUp, y un tempo escrito en la
//  caja del mando no levanta ningun dedo: ni el teclado de pantalla -en
//  Android entra por `insertTextAtCaret`, sin evento de tecla- ni uno fisico.
//  Medido en la auditoria 2026-10 (persistencia#4): 140 + Return y un kill a
//  los 5 s volvia con el tempo de antes, que esperaba a los 20 s del
//  periodico. Se engancha donde lo tecleado se CONVIERTE en valor -el lector
//  de texto de cada mando, que ya envuelve `textoInvalidoConserva`, asi que
//  va detras- y en el Return de cada TextEditor, que es donde se confirma un
//  nombre.
inline void tecladoEncarga (juce::Component& raiz, const std::function<void()>& encarga)
{
    for (auto* c : raiz.getChildren())
    {
        if (auto* sl = dynamic_cast<juce::Slider*> (c); sl != nullptr && sl->valueFromTextFunction)
        {
            auto previo = sl->valueFromTextFunction;
            sl->valueFromTextFunction = [previo, encarga] (const juce::String& t)
            {
                encarga();
                return previo (t);
            };
        }
        else if (auto* ed = dynamic_cast<juce::TextEditor*> (c))
        {
            auto previo = ed->onReturnKey;
            ed->onReturnKey = [previo, encarga]
            {
                if (previo) previo();
                encarga();
            };
        }
        tecladoEncarga (*c, encarga);
    }
}

inline void fuenteTapa (juce::TextButton& b, bool cancion)
{
b.setButtonText (T (cancion ? "SONG" : "PATRON"));
b.getProperties().set ("icono", (int) (cancion ? Iconos::Id::cancion : Iconos::Id::patron));
b.repaint();
}

inline void transporte (juce::TextButton& b, bool rodando)
{
b.setButtonText (rodando ? T ("STOP") : T ("PLAY"));
b.getProperties().set ("icono", (int) (rodando ? Iconos::Id::stop : Iconos::Id::play));
}

//  Y la de OIR, que llevaba el triangulo METIDO EN EL ROTULO -"\u25b6 OIR"- desde
//  antes de que hubiera iconos. Un glifo dentro del texto no es un icono: no lo
//  ve reparteTapa, no se mide, y ademas cuenta como caracteres del rotulo, asi
//  que en arabe y en chino robaba ancho a la palabra.
inline void oirTapa (juce::TextButton& b, bool sonando)
{
b.setButtonText (T (sonando ? "STOP" : "OIR"));
b.getProperties().set ("icono", (int) (sonando ? Iconos::Id::stop : Iconos::Id::play));
}


// ============================================================================
//  Y CINCO BLOQUES QUE COMPARTEN DOS UNIDADES.
//
//  Estaban a medio fichero, entre las funciones que los usan, y ahi era
//  correcto mientras hubo una sola unidad. Al partirlo los saco el compilador
//  uno por uno, que es la unica forma de encontrarlos: `restyleTree` la usan
//  la piel y el maquetado; `kManual` y sus tres altos los PINTA
//  `paintManualBody` y los MIDE `resized()`; `bandAbove` las dos igual; los
//  dos mapas del arbol de proyecto los leen la apertura y el banco; y los
//  textos de `ZatiTour` los pinta el pintor y los mide la maqueta -la altura
//  del muelle sale del parrafo mas largo TRADUCIDO, que es por lo que estan
//  fuera de la funcion que los dibuja-.
// ============================================================================

// Restyle everything that captured accent-coloured values at construction —
// the rest of the UI reads ZatiColours at paint time and only needs repaint.
//  Every cap in the tree, not the eight that happened to be named here.
//
//  The buttons are children of nine different sheets and of the face itself,
//  so the walk is recursive; a cap whose colour was NOT a skin token - a
//  pattern chip wearing its own tone, a mute wearing red - is left alone,
//  which is what roleFixed means.
inline void restyleTree (juce::Component& c, const std::function<void (juce::TextButton&)>& fn)
{
    for (auto* k : c.getChildren())
    {
        if (auto* tb = dynamic_cast<juce::TextButton*> (k))
            fn (*tb);
        restyleTree (*k, fn);
    }
}

// ============================================================================
//  EL MANUAL, en capitulos de cuatro o cinco lineas.
//
//  De consulta y no de lectura: esto se mira con el telefono en la mano y en
//  mitad de algo, asi que cada linea tiene que valerse sola. El manual largo -
//  el que explica POR QUE la ganancia va en decibelios o por que cuatro de los
//  seis efectos restan el seco - es otra cosa y vive fuera.
//
//  Todo pasa por T(): un manual en castellano dentro de una compilacion en
//  chino no es un manual.
// ============================================================================
namespace
{
    //  LA TABLA DE GESTOS, fuera del pintor porque la leen DOS: la pagina AYUDA
    //  y el ultimo capitulo de la GUIA. Dos copias son dos verdades.
    //
    //  Sin «GOLPEA ARRIBA O ABAJO / toca mas fuerte o mas flojo»: desde el
    //  tapeo plano la fuerza no sale de donde se toca el pad, y la fila
    //  seguia prometiendolo. Tests/tour.py la tiene en su lista de frases
    //  que ya no son verdad.
    struct GestoFila { const char* how; const char* what; };
    const GestoFila kGestos[] =
    {
        { "MANTEN UN PAD",      "suena y abre su ficha" },
        { "MANTEN UN EFECTO",   "coge los mandos sin apagarlo" },
        { "MANTEN CARGAR",      "abre la biblioteca en el pad elegido" },
        { "MANTEN PLAY",        "para y corta todos los pads" },
        { "MANTEN SOLO",        "quita todos los solos" },
        { "MANTEN AUTO",        "vacia la automatizacion" },
        { "ARRASTRA LA PANTALLA", "cambia de patron" },
        { "MANTEN UNA RANURA DEL RACK", "abre los presets de ese efecto" },
        //  El atajo de la playlist, que no deja marca en la cara -ni tapa, ni
        //  herramienta armada- y por eso tiene que estar aqui: sin fila, la
        //  unica forma de encontrarlo es tropezarse con el.
        { "DOBLE TOQUE EN UN CLIP", "abre CORTAR con su sonido" },
        //  Y LA LUPA, que es un modo armado y SI deja marca en la tapa: esta
        //  aqui porque lo que hace al soltar -y sobre todo lo que hace un toque
        //  sin arrastre- no se adivina mirando el icono.
        { "ARRASTRA CON LA LUPA", "acerca ese tramo; un toque vuelve" },
        //  Entro con el estirado a tempo y se quedo sin fila: mantener abre el
        //  menu de doblar o partir los tiempos del bucle y nada lo decia.
        { "MANTEN AL TEMPO",    "dobla o parte sus tiempos" },
    };

    //  UN CAPITULO SE LEE O SE ENSENA. `desde` y `hasta` son los pasos del
    //  recorrido que lo ensenan: la guia es UNA tabla, y el tour de antes y
    //  el manual de antes son sus dos formas de leerla. Antes eran dos textos
    //  -quince pasos en un sitio, diez capitulos en otro- y cubrian la app a
    //  medias entre los dos: el EQ, AUTO, REMUESTREAR y COMPARTIR no los
    //  explicaba ninguno. Un capitulo sin pasos o un paso sin capitulo lo
    //  canta Tests/tour.py.
    //
    //  `gestos` pinta la tabla de GESTOS en vez de las lineas: es la misma que
    //  la pagina AYUDA, y no una copia.
    struct ManualChapter { const char* title; const char* lines[9]; int desde, hasta; bool gestos = false; };

    constexpr int kManualChapterCount = 18;
    const ManualChapter kManual[kManualChapterCount] =
    {
        { "EMPEZAR", {
            "CARGAR y luego un pad abre la biblioteca en ese pad",
            "Un toque toca; una pulsacion larga configura",
            "Manten un pad para abrir su ficha: el golpe suena igual",
            //  Y la excepcion, aqui y no en otro capitulo: el gesto se aprende
            //  en el primero, asi que su excepcion va al lado o no se lee.
            "En un pad con instrumento, mantener suena hasta que levantas el dedo",
            nullptr }, 0, 1 },
        { "PADS Y BANCOS", {
            "Cuatro bancos de dieciseis pads: los otros 48 siguen sonando",
            "Toca A, B, C o D para cambiar de banco",
            "El color de un pad lo acompana en la onda y en la rejilla",
            "CARGAR KIT reparte una carpeta entera por los pads",
            nullptr }, 2, 2 },
        { "GRABAR Y REMUESTREAR", {
            "REC graba lo que oye el microfono en el pad elegido",
            //  DONDE CAE LO QUE GRABAS: la toma iba «al primero libre» y en
            //  una maquina de fabrica no hay ninguno.
            "Lo que grabes cae en el banco de tomas, que eliges en AJUSTES",
            "REMUESTREAR, en la ficha del pad, graba a un pad lo que suena la maquina",
            "GRABAR MIC hace lo mismo con el microfono desde la ficha",
            nullptr }, 3, 3 },
        { "EFECTOS", {
            "Tocar un efecto lo enciende y le da los tres mandos",
            "Mantenlo pulsado para cogerle los mandos sin encenderlo",
            "%1 efectos por canal; el menu de la ranura los ordena por familias",
            "PRESETS trae los de fabrica y guarda los tuyos",
            "El EQ tiene cinco bandas: arrastra un nodo, o mantenlo para abrir su banda",
            "Manten un mando del plato: salen todos, con SYNC y PRESETS, y el que toques se queda",
            "Toca el nombre del efecto en el plato y los tres mandos pasan al pad elegido",
            "TIPO cambia el caracter: REV cinco salas, DRV SUAVE, VALVULA, FUZZ o ROTO, DLY DIGITAL, CINTA o ANALOGICO, y CHO, FLA y PHA DIGITAL o ANALOGICO",   // efectos#tipos, modulacion#
            "TRM tiene FORMA y FLT PENDIENTE de 12 o 24 dB; cada preset tambien pone los mandos de mas" }, 4, 6 },
        //  Este capitulo prometia una pestana que ya no existe -"la pestana
        //  PASO"- desde que sus mandos bajaron a la tira que hay debajo de la
        //  rejilla y la pagina paso a llamarse PATRON. Un manual que nombra un
        //  sitio que no esta es peor que no tener manual: manda a buscar.
        { "SECUENCIADOR", {
            "Toca una celda para poner un paso; arrastra para pintar varios",
            "Toca un paso y sus mandos salen debajo de la rejilla",
            "PIANO escribe por tono; arrastra por la fila para alargar la nota",
            "REJILLA es lo que dura un paso, tresillos incluidos",
            "Ocho patrones; la cadena decide en que orden suenan y QUITAR CADENA la vacia",
            "ATRAS y ADELANTE corren el patron un paso; COPIAR FILA y PEGAR FILA llevan un pad a otro",
            "SEL marca un tramo; en el PIANO, LAPIZ escribe, GOMA borra y PAD - y PAD + cambian de pad",
            "Con notas marcadas en el PIANO: LEGATO las une, FLAM y GLIDE las marcan y VEL da forma a su fuerza",   // PP4
            "ARP, en el PIANO, arpegia el acorde de cada paso: SUBE, BAJA, VAIVEN o AZAR" }, 7, 10 },
        { "TEMPO", {
            "TAP: toca al ritmo y el tempo lo sigue",
            "CLIC, en la vista de audio de la CANCION, es el metronomo",
            "Los efectos con SYNC enganchan su ritmo al tempo; LIBRE lo suelta",
            "AL TEMPO, en RECORTE, estira el pad a sus tiempos sin cambiarle el tono",
            "Manten AL TEMPO para doblar o partir sus tiempos",
            nullptr }, 11, 11 },
        { "RECORTE", {
            "Arrastra las asas para mover el inicio y el fin",
            "Toca la onda en medio y suena desde ahi",
            "Pellizca para ampliar hasta x128; arrastra para mover la vista",
            "El zoom se centra en el recorte, no en donde estas mirando",
            "RECORTAR tira lo que queda fuera de las asas, y no se deshace solo",
            "OIR toca el pad tal y como esta, desde cualquier pagina de su ficha",
            "CORTAR lo parte en trozos IGUALES o por GOLPES; RESPETAR PADS CON SONIDO no pisa los llenos" }, 12, 12 },
        { "SONIDO DEL PAD", {
            "CINTA afina cambiando la duracion; TONO la mantiene",
            "La ganancia va en decibelios, de -60 a +12",
            "NORMALIZAR deja el pico del recorte en -0.3 dBFS",
            "QUITAR RUIDO saca el siseo y devuelve el nivel que se llevo",
            "REV lo toca al reves; AUTOCUT corta su golpe anterior",
            "BOMBEO agacha a los demas pads cuando este suena; CHOKE hace que uno calle a otro",
            "Doble toque en un mando: vuelve a su valor de siempre" }, 13, 13 },
        { "INSTRUMENTOS", {
            "INSTRUMENTOS pone un sintetizador en el pad que elijas",
            "Su ficha trae los dieciseis presets y un teclado para probarlos",
            "En esos pads el dedo es una tecla: la nota dura lo que la aguantes",
            "INICIO y FIN recortan lo que da vueltas dentro de la nota",
            "Con el plato en PAD, sus tres mandos mueven los del instrumento",
            "PACK - y PACK + pasan de un paquete de sonidos a otro; OCT - y OCT + mueven el teclado" }, 14, 14 },
        { "MEZCLA Y CANALES", {
            "La mesa: PADS y CANALES. EL PAD elige el suyo y el RACK es de un canal",
            "%2 canales, y cada uno lleva sus %1 efectos, la reverb incluida",
            "El XY deja los pads tocables debajo, para las dos manos",
            "Verde hasta -12 dB, amarillo hasta -3, y el rojo se queda puesto",
            "SIN CANAL saca el pad de la mesa: va derecho al maestro, sin fader ni efectos",
            "En CANALES, ENVIOS cambia M y S por un knob: lo que el canal elegido le manda a esa fila",   // efectos#rutas
            "Toca el rotulo de un canal para ver sus cables; el que recibe hace de RETORNO, con sus efectos",
            nullptr }, 15, 15 },
        { "CANCION", {
            "Los patrones se colocan en el tiempo, en cuatro carriles",
            "CORTAR parte un bloque, MUDO lo calla y la LUPA acerca un tramo",
            "IZQ y DER mueven el bloque elegido; CORTO y LARGO le quitan o le dan un compas",
            "CICLO, en la cara, repite el patron; tocala y pasa a ARREGLO, que toca la cancion",
            "GRABAR, en la vista de audio, graba lo que suena encima del arreglo",
            "Con un tramo marcado, A AUDIO convierte sus patrones en un clip de audio",   // PP4
            "MARCA pone una marca; tocandola pasa por INICIO, BUCLE, SALTO y PAUSA",
            "Dos clips de audio que se pisan se funden sin hacer nada",
            nullptr }, 16, 16 },
        { "AUTOMATIZACION", {
            "Arma AUTO y pon la cancion en marcha: lo que muevas se escribe en su paso",
            "Un evento por paso y por mando, y el ultimo gana",
            "Parar desarma, para no borrar una buena pasada sin querer",
            "Manten AUTO para vaciar la automatizacion",
            "Con un tramo marcado, AUTO SUBE o AUTO BAJA escribe una rampa del ultimo mando tocado",   // PP4
            "LAPIZ AUTO la dibuja con el dedo dentro del tramo",
            "La linea fuerte es la del ultimo mando tocado",
            nullptr }, 17, 17 },
        { "GUARDAR Y EXPORTAR", {
            "Un proyecto lleva sus muestras dentro y se puede mover entero",
            "La sesion se recupera sola al abrir la app",
            "MASTER es lo que oyes; PISTAS son los stems que suman a el",
            "EN VIVO graba lo que suena mientras suena, con su cuenta atras",
            "Deshacer y rehacer, dieciseis pasos",
            nullptr }, 18, 18 },
        { "PROYECTOS", {
            "GUARDAR mete el proyecto con sus muestras en la biblioteca",
            "ABRIR y NUEVO avisan antes de tirar lo que no esta guardado",
            "NUEVO empieza VACIO o CON KIT; el nombre de arriba abre PROYECTOS",
            "GUARDAR KIT guarda solo los sonidos en la carpeta KITS, para otro proyecto",
            "BORRAR quita un proyecto de la lista; DEMO no se borra ni se pisa",   // producto#1
            "ZIP copia la biblioteca a un fichero; IMPORTAR la devuelve sin pisar nada",   // android#2
            "COMPARTIR, en EXPORTAR, manda el ultimo rebote a otra app",
            nullptr }, 19, 19 },
        { "MIDI", {
            "MANDAR, en AJUSTES > MIDI, envia las notas de lo que suena a otro aparato",
            "El pad 1 es la nota 36, y de ahi hacia arriba",
            "RECIBIR deja que un teclado dispare los pads",
            "El secuenciador manda tambien, no solo tus dedos",
            nullptr }, 20, 20 },
        { "SI ALGO NO SUENA", {
            "Mira la ganancia del pad y si hay un SOLO puesto en otro",
            "Mira el envio de su CANAL al efecto que estas oyendo",
            "Si la onda no reacciona estas ampliado: toca la tapa del medio",
            "AJUSTES > AUDIO ensena la latencia y el tamano de bloque",
            "MEDIR la mide de verdad; CUADRAR pone tus golpes en la rejilla",
            "TEST da un tono de prueba; la cuenta atras antes de grabar va de OFF a dos compases",
            nullptr }, 21, 21 },
        { "IDIOMA Y CARCASA", {
            "Cuatro idiomas y cuatro carcasas, en AJUSTES > ASPECTO",
            "ENSENAMELO, en cada capitulo de esta guia, lo vuelve a senalar",
            "Esta GUIA y los GESTOS viven en AJUSTES > AYUDA",
            nullptr }, 22, 22 },
        { "GESTOS", { nullptr }, 23, 23, true },
    };

    constexpr int kManualLineH  = Metrics::bandaParrafo;  // una linea de texto y su aire
    //  EL TITULO DEL CAPITULO LLEVA SU TAPA ENSENAMELO, asi que mide lo que
    //  un dedo: con los 26 de antes la tapa no cabia en su propio renglon.
    constexpr int kManualTitleH = Metrics::btn;
    constexpr int kManualGap    = 14;
}

//  THE BAND A LABEL LIVES IN.
//
//  Every caption on this face names the thing directly under it, and the
//  layout always reserves a strip for it - placeKnobRow takes 16, the SEC
//  rows take 14 + kTextPad, and so on. What kept going wrong is that the
//  PAINTING then ignored that strip and used its own offset instead: draw
//  twelve pixels of text fifteen above the control and you get three
//  pixels of air over the word and one under it, every time, everywhere.
//
//  So the band is stated once, as a rectangle, and the text is centred in
//  it. Symmetric by construction rather than by arithmetic that has to be
//  redone correctly at each of the places that needs it.
inline juce::Rectangle<int> bandAbove (juce::Rectangle<int> r, int bandH,
                                       int gapToTop, int sideBleed = 0)
{
    return { r.getX() - sideBleed,
             r.getY() - gapToTop - bandH,
             r.getWidth() + 2 * sideBleed,
             bandH };
}

//  Y LA MISMA SOBRE UN RECTANGULO Y NO SOBRE UN COMPONENTE, porque hay rotulos
//  que nombran a DOS. «MODO» manda CINTA y NORMALIZAR y se pintaba centrado
//  sobre `modeButton` a secas: medido en 412x915, su tinta caia en 202..222
//  -centro 212, que es el centro de CINTA- cuando la pareja va de 175 a 372 y
//  su centro es 273. Sesenta y un pixeles. Leido, «MODO» nombraba a CINTA y
//  NORMALIZAR se quedaba sin nombre: «no se donde esta, o sea que indica».
inline juce::Rectangle<int> bandAbove (const juce::Component& c, int bandH,
                                       int gapToTop, int sideBleed = 0)
{
    return bandAbove (c.getBounds(), bandH, gapToTop, sideBleed);
}

//  El mapa de fuentes del arbol, leido de una vez antes de cargar nada.
//  Ver PadLoadJob::source y captureState: sin esto un troceado vuelve como
//  dieciseis sonidos sueltos que casualmente suenan igual.
//  Los mismos dos bucles y el mismo arbol: quien es trozo de quien, y quien es
//  un instrumento. Leidos ANTES de empezar a cargar por lo mismo que el primero
//  - el trabajo va en tandas de 25 ms y applyState no corre hasta el final.
// ----------------------------------------------------------------------------
//  LA RECETA DE UN INSTRUMENTO, DE IDA Y DE VUELTA.
//
//  Ocho numeros separados por espacio, y ESCRITO UNA VEZ: lo leen el fichero de
//  proyecto, la sesion -que es el mismo `state.xml`- y el banco. Con la cuenta
//  en dos sitios, el dia que `kMandos` cambie uno de los dos se queda leyendo
//  siete y el octavo vuelve a su defecto sin que nada falle.
//
//  Y DISPERSA: solo se escribe si la receta esta MOVIDA. Casi ningun pad lo
//  esta, y sin la propiedad vale la de la TABLA -que es exactamente como sonaba
//  el dia que se guardo un proyecto anterior a que esto existiera-, que es la
//  misma decision que ya tomaron el acorde, el empujon y los clips.
static constexpr const char* kEdicionMandos = "m2";

inline juce::String recetaATexto (const Sintes::Preset& r)
{
    juce::String out;
    for (int i = 0; i < Sintes::kMandos; ++i)
        out << (i ? " " : "") << juce::String (Sintes::valor (r, i), 6);
    //  LA EDICION DE LOS MANDOS, al final: una version anterior de la app lee
    //  doce numeros y no llega hasta aqui. Ver `Sintes::mandosRehechos`.
    return out + " " + kEdicionMandos;
}

//  De vuelta: se parte de la fila de la TABLA y se sobreescribe lo que venga.
//  Asi un texto a medio escribir -un proceso muerto guardando- deja los que
//  faltan en su valor de fabrica en vez de en cero, que en la mitad de los
//  mandos es un sonido mudo. Y acotado en la puerta, como los seis parametros
//  de un pad: el numero sale de un `project.xml` que puede ser de otra epoca.
inline Sintes::Preset recetaDeTexto (int familia, int preset, const juce::String& txt)
{
    const int f = juce::jlimit (0, Sintes::kFamilias - 1, familia);
    const int p = juce::jlimit (0, Sintes::kPresets  - 1, preset);
    Sintes::Preset r = Sintes::tabla()[f].p[p];
    auto toks = juce::StringArray::fromTokens (txt, " ", "");
    toks.removeEmptyStrings();

    //  LOS CUATRO PRIMEROS SON DE LA FAMILIA, Y EN DIECIOCHO YA NO SON LOS
    //  MISMOS. Un piano guardado antes de las grabaciones trae INARMONICO,
    //  GEMELA, MARTILLO y CAJA, y esos sitios hoy son MARTILLO, CAJA, GEMELA y
    //  SALA: leidos tal cual, el pad volvia con la sala al maximo porque ahi
    //  ponia 1.0 de otra cosa. Sin la marca de edicion se quedan en la fila de
    //  la tabla y los ocho comunes -que no han cambiado- si se leen.
    const bool vieja = ! toks.contains (kEdicionMandos) && Sintes::mandosRehechos (f);
    for (int i = vieja ? 4 : 0; i < juce::jmin (toks.size(), Sintes::kMandos); ++i)
        Sintes::ponValor (r, i, toks[i].getFloatValue());
    return Sintes::acota (f, r);
}

inline void readInstMap (const juce::ValueTree& tree, std::array<int, AudioEngine::kNumPads>& out)
{
    out.fill (-1);
    auto padsTree = tree.getChildWithName ("PADS");
    if (! padsTree.isValid()) return;

    for (const auto& p : padsTree)
    {
        const int i = (int) p.getProperty ("i", -1);
        if (! juce::isPositiveAndBelow (i, AudioEngine::kNumPads)) continue;
        const int k = (int) p.getProperty ("inst", -1);
        out[(size_t) i] = (k >= 0 && k < Sintes::kFamilias * Sintes::kPresets) ? k : -1;
    }
}

//  Y LA RECETA MOVIDA DE CADA PAD, leida del mismo sitio y en el mismo
//  momento que `readInstMap`: el trabajo troceado la necesita para sintetizar
//  con los doce mandos que la persona movio, y `applyState` no ha corrido
//  todavia cuando eso pasa. Vacia = ese pad no la movio.
inline void readRecetaMap (const juce::ValueTree& tree,
                           std::array<juce::String, AudioEngine::kNumPads>& out)
{
    for (auto& s : out) s = {};
    auto padsTree = tree.getChildWithName ("PADS");
    if (! padsTree.isValid()) return;

    for (const auto& p : padsTree)
    {
        const int i = (int) p.getProperty ("i", -1);
        if (! juce::isPositiveAndBelow (i, AudioEngine::kNumPads)) continue;
        out[(size_t) i] = p.getProperty ("receta", juce::String()).toString();
    }
}

//  El WAV de cada pad segun la cabecera. Ver ProjectStore::sampleFileDe.
inline void readWavMap (const juce::ValueTree& tree,
                        std::array<juce::String, AudioEngine::kNumPads>& out)
{
    for (auto& s : out) s = {};
    for (const auto& p : tree.getChildWithName ("PADS"))
    {
        const int i = (int) p.getProperty ("i", -1);
        if (! juce::isPositiveAndBelow (i, AudioEngine::kNumPads)) continue;
        out[(size_t) i] = p.getProperty ("wav", juce::String()).toString();
    }
}

inline void readSourceMap (const juce::ValueTree& tree, std::array<int, AudioEngine::kNumPads>& out)
{
    out.fill (-1);
    auto padsTree = tree.getChildWithName ("PADS");
    if (! padsTree.isValid()) return;

    for (const auto& p : padsTree)
    {
        const int i = (int) p.getProperty ("i", -1);
        if (! juce::isPositiveAndBelow (i, AudioEngine::kNumPads)) continue;
        const int f = (int) p.getProperty ("fuente", i);
        //  Solo hacia atras y solo a otro: un proyecto viejo no trae la
        //  propiedad y cada pad se queda con su fichero, que es como se
        //  guardo. Y una fuente que apunte hacia delante o a si misma seria un
        //  bucle en el cargador.
        out[(size_t) i] = (f >= 0 && f < i) ? f : -1;
    }
}

//  EL DIBUJO DE CADA TIPO DE EFECTO, en una sola tabla. Estaba escrito dentro
//  del bloque que reparte los iconos del constructor, que valia mientras solo
//  lo pidiera el constructor; desde que la fila de la cara son RANURAS hay que
//  volver a preguntarlo cada vez que una cambia de contenido, y una tabla
//  copiada en dos sitios son dos tablas. Es la misma razon por la que
//  `filaDeIconos` salio de dentro de `layoutModuleBar` en cuanto tuvo dos
//  clientes.
//
//  Un indice fuera de la tabla devuelve `ninguno` y no una entrada al azar:
//  una ranura VACIA vale -1 y pasa por aqui.
inline Iconos::Id iconoDeFx (int f) noexcept
{
    static const Iconos::Id kFx[] = { Iconos::Id::flt, Iconos::Id::hpf, Iconos::Id::drv,
                                      Iconos::Id::dly, Iconos::Id::bit, Iconos::Id::rev,
                                      Iconos::Id::eq,  Iconos::Id::cmp, Iconos::Id::gte,
                                      Iconos::Id::dss, Iconos::Id::lim,
                                      Iconos::Id::cho, Iconos::Id::fla,
                                      Iconos::Id::pha, Iconos::Id::trm,
                                      Iconos::Id::rng, Iconos::Id::pit,
                                      Iconos::Id::wid, Iconos::Id::exc,
                                      Iconos::Id::trn, Iconos::Id::frz,
                                      Iconos::Id::wah, Iconos::Id::oct,
                                      Iconos::Id::amb, Iconos::Id::frm,
                                      Iconos::Id::fld, Iconos::Id::rot,
                                      Iconos::Id::png, Iconos::Id::duc,
                                      Iconos::Id::rep,
                                      Iconos::Id::geq, Iconos::Id::pre,   // analogico#
                                      Iconos::Id::cin,
                                      Iconos::Id::smp, Iconos::Id::clp,   // sampling#
                                      Iconos::Id::vin, Iconos::Id::glu,
                                      Iconos::Id::ott, Iconos::Id::stp };
    //  UNA FILA POR TIPO, y que lo diga el compilador. Es la misma lista corta
    //  en silencio que ya costo `fxSustituye` y `fxMixNow`: aqui el sintoma seria
    //  una fila con un hueco -o sea lo que `Tests/planos.py` existe para cazar-
    //  y el efecto nuevo llegando sin dibujo. Un tope que se supera en silencio
    //  no protege, esconde.
    static_assert (sizeof (kFx) / sizeof (kFx[0]) == (size_t) AudioEngine::kNumFx,
                   "iconoDeFx tiene que tener una fila por tipo");
    if (! juce::isPositiveAndBelow (f, (int) (sizeof (kFx) / sizeof (kFx[0]))))
        return Iconos::Id::ninguno;
    return kFx[f];
}

//  ==========================================================================
//  LA REJILLA DEL MENU DE RANURA SE PIDE, NO SE ESCRIBE.
//
//  `cols` estaba clavado en 3 con un comentario que prometia lo contrario -«el
//  numero de columnas y el de filas salen de la TABLA»- y solo lo cumplia la
//  mitad: las filas si, las columnas no. Con once tipos daba igual; con
//  veintiuno son SIETE filas, y siete filas piden 460 px con VACIAR contra los
//  **370** que da una tarjeta apaisada (915x412, tope del 0.90). Medido con el
//  clavado puesto, las filas reales salen 40,40,40,40,40,22,0: la sexta por
//  debajo del dedo y la septima de 0x0, o sea `TOUCH` y `CERO` en `expo.py`.
//  Y esta ficha NO se desplaza -es la regla de la casa, y aqui ademas la
//  tarjeta se dibuja encima de la rejilla de pads- asi que lo que no cabe no
//  se alcanza arrastrando.
//
//  Se pregunta con las DOS cosas y no con una: que las filas quepan de ALTO y
//  que la celda se pueda tocar de ANCHO. Con una sola, siete columnas cabrian
//  de pie en el Fold a 32 px de celda.
//
//  Y se prefiere el reparto que NO deja fila corta —«una celda del doble de
//  ancho que sus hermanas se lee como otra cosa», que ya estaba escrito ahi—:
//  se prueban antes los divisores. Con 21 eso da **3 columnas x 7 filas de
//  pie** y **7 x 3 apaisado**, que es la misma rejilla transpuesta; girado
//  sobra ancho y falta alto, que es la regla de siempre.
//  Y EL ALTO DE FILA SE PIDE, que es la tercera cosa que estaba clavada.
//
//  Lo pidio la ficha de presets: una celda que solo dice «CIERRA» no informa de
//  nada -del telefono, «el tema de los presets no esta muy accesible ni legible
//  que digamos»- asi que cada celda pasa a ser DOS renglones, el nombre y su
//  curva dibujada. La curva toma el alto del nombre y no un numero nuevo:
//  `Metrics::btn` es el renglon de esta casa y por debajo del dedo minimo una
//  curva deja de ser una curva y es una raya.
//
//  Y CON `bandas`, que son los rotulos de familia del menu de efectos. Van en
//  el mismo sitio que todo lo demas porque el tope de la tarjeta se decide
//  AQUI: cederles alto en `resized` sin contarlos aqui daria una tarjeta que
//  cree que caben seis filas y pinta seis filas mas seis rotulos, o sea la
//  ultima fila fuera. Es la misma figura que `altoFila` con las curvas de los
//  presets.
inline int menuRanuraPide (int filas, bool conVaciar,
                           int altoFila = Metrics::btn, int bandas = 0) noexcept
{
    return Ficha::cromo
           + filas * altoFila + (filas - 1) * Metrics::xs
           + bandas * (Metrics::bandaTitulo + Metrics::xs)
           + (conVaciar ? Metrics::sm + Metrics::btn : 0);
}

//  analogico#: EL MENU EN DOS COLUMNAS, cuantas filas. Las mas que quepan, de `cats` (una familia por fila) hacia
//  abajo: con menos filas las familias y los efectos se parten en sub-columnas. Nunca menos que `minimo`.
inline int navegadorFilas (int cats, int porFamilia, int tope, bool conVaciar, int minimo = 2) noexcept
{
    const int alto = juce::jmax (cats, porFamilia);
    for (int r = alto; r > minimo; --r)
        if (menuRanuraPide (r, conVaciar, Metrics::hit, 0) <= tope) return r;
    return minimo;
}

//  Y CON UN NUMERO DE COLUMNAS PEDIDO, que es de quien llama y no de aqui.
//
//  El menu de efectos los enseña POR TIPO -seis familias de cuatro, ver
//  `MainComponent::ordenFx`- y eso solo se lee si cada fila ES una familia, o
//  sea con cuatro columnas. Con las tres que esta funcion prefiere, las seis
//  familias se parten por la mitad y la lista vuelve a leerse como veinticuatro
//  nombres sueltos. No es una excepcion a la regla de «menos columnas es
//  mejor»: es que aqui el reparto lo decide el CONTENIDO y no solo la pantalla,
//  y ademas sale mas corto -seis filas contra ocho-, asi que cabe donde cabia.
//  Si no cabe, se cae a la busqueda de siempre.
inline int menuRanuraColumnas (int n, int topeAlto, int anchoDentro, bool conVaciar,
                               int pedido = 0, int altoFila = Metrics::btn) noexcept
{
    if (n <= 0) return 1;

    //  Un candidato vale si cabe de ALTO y se puede tocar de ANCHO, y ademas
    //  si deja mas de una fila: **una rejilla de una sola fila no es una
    //  rejilla, es la fila** — la de la cara, de seis ranuras, que es
    //  exactamente lo que este menu existe para no ser. Sin ese tercer
    //  requisito, once tipos salen a 11x1 en tableta y apaisado, que es donde
    //  once celdas de 64 px caben a lo ancho: la regla contestaria «cabe» a lo
    //  que esta casa ya decidio que no se lee, cuando el selector de dieciseis
    //  del RACK dejo de ser una fila.
    auto vale = [&] (int c)
    {
        if (c < 1 || c > n) return false;
        const int filas = (n + c - 1) / c;
        //  Y los rotulos de familia solo existen cuando cada fila ES una
        //  familia -o sea con el numero de columnas pedido-, asi que solo ese
        //  candidato paga su alto. Cobrarselo a todos dejaria fuera rejillas
        //  que caben y que no van a llevar rotulo ninguno.
        const int bandas = (pedido > 0 && c == pedido) ? filas : 0;
        return filas >= 2
                 && menuRanuraPide (filas, conVaciar, altoFila, bandas) <= topeAlto
                 && anchoDentro / c >= Metrics::hit;
    };

    //  MENOS COLUMNAS ES MEJOR: la rejilla mas alta que quepa es la que se
    //  recorre con el pulgar sin cruzar la pantalla, y es la forma que el
    //  telefono pide.
    if (pedido > 0 && vale (pedido)) return pedido;

    int elegido = 0;
    for (int c = 3; c <= n && elegido == 0; ++c)
        if (vale (c)) elegido = c;

    //  Y SOLO SI ESA DEJA LA ULTIMA FILA CORTA se cambia por una que reparta
    //  exacto — «una celda del doble de ancho que sus hermanas se lee como
    //  otra cosa», que ya estaba escrito abajo—. Con 21 apaisado eso es lo que
    //  separa 5x5 (una huerfana, y cabiendo por SEIS pixeles) de **7x3**, que
    //  es la misma rejilla transpuesta y sobra de largo: girado sobra ancho y
    //  falta alto.
    if (elegido > 0 && n % elegido != 0)
        for (int c = elegido + 1; c <= n; ++c)
            if (n % c == 0 && vale (c)) { elegido = c; break; }

    //  Y si no cabe ninguno, tres: lo que hay se reparte y la escalera de
    //  `sheetFromBottom` recorta, que es lo que pasaba antes de esta funcion.
    return elegido > 0 ? elegido : 3;
}

//  Los textos, fuera de la funcion que los pinta porque los mide TAMBIEN la
//  maqueta: la altura del muelle sale del parrafo mas largo traducido al idioma
//  que este puesto, y pedir un numero fijo es como se llega a un muelle con
//  hueco de sobra en una lengua y con el texto cortado en otra.
namespace ZatiTour
{
    //  VEINTICUATRO PASOS, cada uno sobre un control DE VERDAD y en el orden en
    //  que se aprende el instrumento: primero lo que suena, luego como se
    //  escribe, luego que se le hace al sonido, y al final como sale de aqui.
    //  Eran quince y la guia no explicaba REMUESTREAR, el EQ, AUTO, TAP, la
    //  CANCION ni los proyectos: cada capitulo del manual (`kManual`) es ahora
    //  un tramo de esta lista, y ENSENAMELO lo recorre.
    //
    //  Cortos a proposito. El proyecto anterior tiene veintisiete y aprendio lo
    //  mismo por el camino - "pasos mas cortos" es una de sus versiones -: un
    //  parrafo largo encima de una maquina oscurecida no se lee, se salta.
    [[maybe_unused]] static const char* titulos[MainComponent::kTourPasos] =
        { "ZATI",
          "LOS PADS",
          "CUATRO BANCOS",
          "CARGAR, GRABAR, TOCAR",
          "LOS EFECTOS",
          "LOS TRES MANDOS",
          "LA FICHA DE MANDOS",
          "LA REJILLA DE PASOS",
          "LO QUE HACE UN PASO",
          "EL PIANO",
          "EL PATRON ENTERO",
          "EL TEMPO",
          "DENTRO DE UN PAD",
          "EL SONIDO DEL PAD",
          "INSTRUMENTOS",
          "LA MESA Y EL RACK",
          "LA CANCION",
          "AUTOMATIZACION",
          "SACARLO DE AQUI",
          "PROYECTOS",
          "MIDI",
          "SI ALGO NO SUENA",
          "Y LO DEMAS",
          "GESTOS" };

    //  LAS CIFRAS NO SE ESCRIBEN: `%1` son los efectos de un canal y `%2` los
    //  canales, y los pone `MainComponent::guiaTexto`. El paso de la mesa
    //  decia «dieciseis CANALES» desde que la maquina tiene treinta y dos, y
    //  una cifra dentro de una frase traducida es la unica constante que no
    //  se puede contrastar leyendo el codigo de al lado. Ver Tests/tour.py.
    [[maybe_unused]] static const char* cuerpos[MainComponent::kTourPasos] =
        { "Un sampler entero en el telefono. Este recorrido senala cada pieza en su "
          "sitio; se salta cuando quieras y se vuelve a abrir desde AJUSTES.",

          "Dieciseis a la vista. Toca uno y suena; mantenlo pulsado y se abre todo "
          "lo que se le puede hacer.",

          "A, B, C y D: sesenta y cuatro pads en total. La rejilla ensena uno y "
          "los otros tres siguen sonando.",

          "CARGAR trae un fichero a un pad. REC graba lo que oiga el microfono. "
          "PLAY pone en marcha el patron. Con esto ya se toca: EMPEZAR cierra "
          "esto y VER MAS sigue con el secuenciador, los efectos y lo demas.",

          "Seis ranuras de efectos. Toca un «+» para elegir uno; tocar un efecto "
          "puesto lo enciende o lo apaga. Son del CANAL del pad elegido: cambiar "
          "de pad cambia la fila.",

          "Estos tres mandos mueven el efecto que tengas abierto, y debajo pone "
          "lo que hace cada uno. Toca el nombre del efecto y pasan a mover el pad "
          "elegido.",

          "Manten un mando del plato y salen todos los del efecto, con su SYNC y "
          "sus PRESETS. Toca uno y se queda en ese mando del plato. En REV, "
          "DRV, DLY, CHO, FLA y PHA, TIPO cambia el caracter.",   // efectos#tipos, modulacion#

          "Dieciseis pasos por dieciseis pads. Toca una casilla y ese pad suena "
          "ahi; arrastra el dedo para escribir varias seguidas.",

          "Con un paso tocado salen debajo sus mandos: NOTA, GOLPE, REPETIR y "
          "CORTE. ATAQUE, SUELTA, INICIO y PAN van con ellos o en PATRON. No "
          "tocan los otros pasos.",

          "La misma musica por tono en vez de por pasos. Varias notas en una "
          "columna son un acorde, y arrastrando se estira lo que dura cada una. "
          "La regla de arriba coge un tramo entero y un toque en ella marca donde "
          "pega; pellizca para ver de medio compas a cuatro.",

          "Aqui vive lo que le pasa al patron entero: cadena, desplazar, doblar, "
          "humanizar, copiar y pegar, swing y rejilla.",

          "TAP marca el tempo tocando al ritmo. En la vista de audio de la "
          "CANCION, CLIC pone el metronomo mientras grabas.",

          "La onda del pad suena de INICIO a FIN, con SUAVE IN y SUAVE OUT en "
          "los bordes, y BUCLE la repite. AUTO CHOP parte un break por sus golpes "
          "y lo reparte por los pads.",

          "AFINAR, GANANCIA, PAN, ATAQUE, SUELTA y el filtro. CINTA cambia tono "
          "y duracion a la vez; TONO, solo el tono. En las otras paginas, REV lo "
          "toca al reves, AUTOCUT corta su golpe anterior y BOMBEO agacha a los "
          "demas.",

          "Un sintetizador en un pad: eliges familia y preset, y el pad se toca "
          "como una tecla. Su ficha trae doce mandos.",

          "La mesa tiene los PADS y %2 CANALES: cada pad entra en uno, y cada "
          "canal lleva sus %1 efectos, la reverb incluida. El RACK dice cuanto "
          "de cada canal pasa por cada uno. En CANALES, ENVIOS manda un canal a otros "
          "con un knob y un cable: el que recibe hace de RETORNO, con sus efectos.",

          "Los patrones colocados en el tiempo, en cuatro carriles. Un bloque "
          "dura los PASOS que ocupa: se parte con las tijeras y se copia medio.",

          "Arma AUTO, pon la cancion en marcha y mueve un mando: queda escrito "
          "en su paso. Parar desarma, y mantener AUTO la vacia.",

          "La mezcla entera o una pista por pad, en WAV o en OGG, y a la carpeta "
          "que tu elijas.",

          "Se abre tocando su nombre, arriba. GUARDAR lo mete con sus muestras; "
          "ABRIR y NUEVO avisan antes de tirar lo que no esta guardado.",

          "Un teclado por cable toca los pads, y lo que suena sale como notas "
          "hacia otro aparato.",

          "La latencia, el bloque y MEDIR, que la mide de verdad. CUADRAR pone "
          "tus golpes en la rejilla.",

          "El idioma y las cuatro carcasas. Y la GUIA, que cuenta todo esto con "
          "calma y lo vuelve a ensenar capitulo a capitulo.",

          "Lo que se hace manteniendo o arrastrando, que no tiene tapa. Ya puedes "
          "empezar." };
}

//  LAS CUATRO HERRAMIENTAS DE LA LINEA DE TIEMPO, en una tabla.
//
//  El orden en PANTALLA no es el del enum -alli el lapiz es el cero, porque es
//  el defecto y lo que la rejilla hacia siempre- asi que la tapa y el valor
//  tienen que viajar juntos. Escribirlos en dos sitios ya costo una medida: la
//  tapa de MOVER armaba el LAPIZ y el banco saco `estirado [7,2]`, que es
//  exactamente lo que pinta un lapiz arrastrado.
struct HerramientaCancion { const char* nombre; Iconos::Id ico; int id; const char* pie; };   // el pie: su nombre corto, debajo del dibujo

inline constexpr HerramientaCancion kHerramientas[] = {
    { "MOVER",     Iconos::Id::mano,   Playlist::hMano, "MOVER" },
    { "LAPIZ",     Iconos::Id::lapiz,  Playlist::hLapiz, "LAPIZ" },
    { "GOMA",      Iconos::Id::goma,   Playlist::hGoma, "GOMA" },
    { "SILENCIAR", Iconos::Id::apagar, Playlist::hMute, "MUDO|pie" },
    { "TIJERAS",   Iconos::Id::tijeras, Playlist::hTijeras, "CORTAR|pie" },
    //  Y LAS DOS DE LA TANDA DE LA SELECCION. SEL marca una banda de carriles
    //  por pasos -es lo que hace que copiar medio patron no pida virguerias- y
    //  LUPA acerca el tramo que se arrastra. Las dos son MODOS ARMADOS y no
    //  gestos nuevos, que es la regla de esta casa para un lienzo: un gesto sin
    //  tapa no se puede medir por la tapa, y por eso el pellizco se descarto.
    { "SEL",       Iconos::Id::seleccion, Playlist::hSel, "ELEGIR|pie" },
    { "LUPA",      Iconos::Id::lupa,      Playlist::hLupa, "LUPA" },
};
inline constexpr int kNumHerramientas = (int) (sizeof (kHerramientas) / sizeof (kHerramientas[0]));
