#include "MainComponentInterno.h"

// ==========================================================================
//  DONDE VA CADA COSA.
//
//  `resized()` y sus dos ayudantes de fila: **4315 lineas**, casi una cuarta
//  parte de lo que era `MainComponent.cpp`. Aqui vive la escalera de esta casa
//  -lo que no cabe se cae, y se cae por orden- y las tres reglas que mas veces
//  se han pagado midiendo: un `jlimit` es un clamp HACIA ARRIBA disfrazado de
//  suelo, un tope que se supera en silencio esconde en vez de proteger, y lo
//  que no puede encoger se aparta primero.
// ==========================================================================

void MainComponent::layoutModuleBar (juce::Rectangle<int> row, juce::TextButton** mb, int vInset, int count)
{
    //  Vale para cualquier fila de tapas, no solo para la barra de modulos: la
    //  fila REV / LOOP / AUTOCUT / BOMBEO tiene el mismo problema y peor, que
    //  "AUTOCUT" pide 52 px y a cuartos le tocaban 42, y el arabe de AUTO CHOP
    //  pide 85.
    //  DOCE, no ocho. Esto recortaba a ocho EN SILENCIO, asi que una fila de
    //  nueve dejaba la novena tapa sin colocar - con las coordenadas de la
    //  ultima vez que se maqueto, encima de sus hermanas. El banco lo saco en
    //  tableta: LOOP a 368,476 solapando once veces. Un tope que se pasa sin
    //  decir nada no protege, esconde; el que hay ahora es el tamano real del
    //  array y ninguna fila de esta app se acerca.
    const int kMods = juce::jlimit (1, 12, count);
    //  Y EL AIRE DE ARRIBA Y ABAJO NO PUEDE COMERSE EL DEDO. Casi todos los
    //  que llaman le pasan 4 a una fila de Metrics::btn -44 px- y la tapa sale
    //  a 36: cuatro por debajo del minimo de 40, en toda la app a la vez. El
    //  banco lo saco en veintiseis sitios de golpe -MASTER, PISTAS, WAV,
    //  CUADRAR, RACK...- y son un solo fallo, contado veintiseis veces. Se
    //  acota aqui y no en cada llamada porque aqui es donde se sabe cuanto
    //  alto hay; el que llama solo sabe cuanto aire querria.
    vInset = juce::jlimit (0, juce::jmax (0, (row.getHeight() - Metrics::hit) / 2), vInset);
    //  La MISMA fuente con la que drawButtonText va a dibujar la tapa. Medir
    //  con otra es como se responde "cabe" a una pregunta que no se ha hecho:
    //  ya paso una vez en este proyecto, con getTextButtonFont.
    const auto capFont = ZatiLookAndFeel::letraDeFila();

    //  EL REPARTO PROPORCIONAL VA CON EL AIRE CORTO, y no es un descuido.
    //
    //  El aire que la cadena de dibujo se come de verdad son kChrome -treinta
    //  px: el reduced de la tapa y lo que drawButtonText quita por lado- y
    //  parecia obvio reservar eso aqui tambien, para que la pregunta de
    //  moduleBarFits y este reparto contasen lo mismo. Se probo y sale PEOR, y
    //  la razon es que este numero no decide cuanto mide una tapa: decide su
    //  PESO frente a las demas. Con treinta, "XY" pesa 40 y "AJUSTES" 66;
    //  con dieciseis, 26 y 52. El aire fijo comprime la proporcion y le quita
    //  a los rotulos largos para darselo a los cortos, que no lo necesitan.
    //  Medido en las 644 corridas: los apretones bajaron de 73 a 6 y
    //  aparecieron 126 rotulos CORTADOS; repartiendo ademas la escasez,
    //  "CANCION" pasaba de apretada por tres a cortada por seis. Un numero que
    //  pondera no se elige por ser el que mide.
    //
    //  Donde SI hace falta el aire completo es donde se DECIDE - moduleBarFits
    //  y el suelo del dedo de abajo - porque alli la pregunta es "¿cabe?" y no
    //  "¿cuanto le toca?".
    constexpr int kChrome = 2 * Metrics::sm + 2 * Metrics::aireTapa + 2 * Metrics::margenTapa;
    int need[12] {}; int total = 0;
    for (int i = 0; i < kMods; ++i)
    {
        need[i] = (int) std::ceil (juce::GlyphArrangement::getStringWidth (capFont, mb[i]->getButtonText()))
                + 2 * Metrics::sm;
        total += need[i];
    }

    //  Y UN SUELO DE DEDO POR TAPA, cuando la fila da para el.
    //
    //  Repartir por el texto es lo correcto -"VACIAR" pide mas que "TAP"- pero
    //  el reparto no sabe nada del dedo: en 280x653 la fila del transporte le
    //  daba a TAP 36 px de ancho, cuatro por debajo del minimo, mientras
    //  VACIAR se llevaba 60 de sobra. Se sube el suelo solo si las tapas caben
    //  todas a Metrics::hit y si al subirlo la fila sigue cabiendo: forzarlo
    //  cuando no cabe convierte un ancho corto en la ULTIMA tapa -que se lleva
    //  lo que queda- en un ancho negativo, que es peor que el problema.
    //  Y CON EL AIRE COMPLETO en la cuenta, no con los 2*Metrics::sm del
    //  reparto: la cadena de dibujo se come ademas el reduced de la tapa y lo
    //  que drawButtonText quita por lado - los mismos kChrome que cuenta
    //  moduleBarFits. Subir el suelo con la cuenta corta le robaba esos catorce
    //  pixeles a las tapas largas, y "AJUSTES", "MEZCLA" y "CANCION" de la cara
    //  salian apretadas por uno, dos y tres pixeles en las siete pantallas.
    //  Un arreglo que cambia un hallazgo por otro no es un arreglo.
    if (row.getWidth() >= kMods * Metrics::hit)
    {
        int nec[12] {}; int conSuelo = 0;
        for (int i = 0; i < kMods; ++i)
        {
            nec[i] = juce::jmax (Metrics::hit, need[i] - 2 * Metrics::sm + kChrome);
            conSuelo += nec[i];
        }

        //  Y SI NO CABE CON EL SUELO PUESTO, NO SE PONE. Ni se le quita a nadie.
        //
        //  El intento de repartir el exceso -quitarselo a la tapa mas ancha,
        //  que tiene letra de sobra, hasta que la fila cupiera- suena razonable
        //  y esta mal: empuja los rotulos largos hasta el suelo del dedo y ahi
        //  ya no caben, asi que se CORTAN. Medido en las 644 corridas: los
        //  apretones bajaron de 73 a 30 y aparecieron 173 rotulos cortados -
        //  "AJUSTES" pedia 52 px de letra y tenia 30, y "CANCION" igual, en las
        //  siete pantallas y los cuatro idiomas.
        //
        //  Entre un rotulo apretado y uno cortado no hay duda: drawFittedText
        //  aprieta hasta el 0.9 y se sigue leyendo, y una tapa de 36 px se
        //  sigue tocando. Cambiar un apreton por un corte no es un arreglo.
        if (conSuelo <= row.getWidth())
        {
            for (int i = 0; i < kMods; ++i) need[i] = nec[i];
            total = conSuelo;
        }
    }

    //  EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA.
    //
    //  Cada tapa se recorta `halfGap / 2` por lado, y ese recorte es correcto
    //  ENTRE hermanas -es el hueco que las separa- y sobra en los DOS extremos:
    //  dejaba la fila entera dos pixeles dentro del rectangulo que se le dio.
    //  Medido en la cara a 412x915: el cristal, los cuatro bancos y los
    //  dieciseis pads van de 14 a 398 y las pestanas de modulo, el transporte y
    //  la fila de efectos de 16 a 396. Tres filos izquierdos en la pantalla que
    //  no se puede evitar, que es lo que se ve como que la cara «esta un poco
    //  descolocada» sin que ninguna de las once reglas del banco pueda decirlo:
    //  dos pixeles de margen no solapan, no se salen y no cortan un rotulo.
    //
    //  Se arregla como ya se arreglo la paleta de CANCION y las tres pestanas
    //  del secuenciador -*el aire se lo come la FILA una sola vez*- y aqui
    //  ademas gratis, porque arregla de golpe TODAS las filas de la app: esta
    //  funcion es la que las coloca.
    //
    //  Y se expande DESPUES de las preguntas de reparto y no antes: `need`,
    //  `total` y el suelo del dedo se deciden con el ancho que el que llama
    //  dio, asi que ninguna fila cambia de opinion sobre si cabe entera o se
    //  parte en dos. Lo unico que cambia es que los cuatro pixeles se reparten
    //  entre las tapas en vez de tirarse por los bordes.
    const auto dada = row;
    row = row.expanded (Metrics::aireTapa, 0);

    //  Y EL REPARTO ES PROPORCIONAL EN LAS DOS DIRECCIONES.
    //
    //  Era `need[i] + sobra * need[i] / total`, con `sobra = jmax (0, ancho -
    //  total)`: reparte de sobra cuando la fila da de si y NO HACE NADA cuando
    //  no da. Ahi cada tapa se llevaba su `need` entero por orden y la ULTIMA
    //  se quedaba con lo que quedase, que podia ser nada. Medido en
    //  640x360/ar/sec: la fila de PLAY / TAP / VACIAR recibe 85 px, PLAY se
    //  lleva 58..105, TAP 109..140 y VACIAR sale en **144..144** — una tapa de
    //  ANCHO CERO, que el banco caza dos veces a la vez: `CERO` por medir cero
    //  y `FILA` porque la fila entonces ocupa 58..140 de los 58..143 que se le
    //  dieron. Cuarenta y nueve casos.
    //
    //  Y el `jmax (24, w)` era el que remataba: subir a 24 a las primeras es
    //  quitarselo a la ultima, que es la que no tiene a quien quitarselo. Es
    //  EXACTAMENTE el fallo que el suelo del dedo de mas arriba ya se cuida de
    //  no cometer -«forzarlo cuando no cabe convierte un ancho corto en la
    //  ULTIMA tapa en un ancho negativo»- escrito dos parrafos mas abajo en la
    //  misma funcion. Un suelo que se paga con el ancho del vecino no es un
    //  suelo: es un traslado.
    //
    //  Con el corte proporcional los dos casos son la misma cuenta -cada tapa
    //  ocupa hasta `ancho * (lo que piden ella y las de su izquierda) / total`-
    //  y la ultima llega al filo por construccion, que es lo que la regla FILA
    //  pide. Cuando no cabe, todas encogen a la vez y drawFittedText aprieta,
    //  que es lo que esta casa ya decidio que prefiere a un rotulo cortado.
    //  EN ARABE LA FILA EMPIEZA POR LA DERECHA, como el resto de la ficha
    //  (visual#43). Menos el par «-» «+» y las dos flechas: su orden es el del
    //  eje que mueven y no el de lectura, asi que se cruzan antes de espejar.
    const bool alReves = Lang::isRightToLeft (Lang::current());
    int orden[12] {};
    for (int i = 0; i < kMods; ++i) orden[i] = i;
    if (alReves)
        for (int i = 0; i + 1 < kMods; ++i)
        {
            auto icono = [&] (int k) { return (Iconos::Id) (int) mb[k]->getProperties().getWithDefault ("icono", 0); };
            if ((mb[i]->getButtonText() == "-" && mb[i + 1]->getButtonText() == "+")
                || (icono (i) == Iconos::Id::atras && icono (i + 1) == Iconos::Id::adelante))
                std::swap (orden[i], orden[i + 1]);
        }

    const int ancho = row.getWidth();
    int pedidoHasta = 0, x0 = 0;
    for (int n = 0; n < kMods; ++n)
    {
        const int i = orden[n];
        pedidoHasta += need[i];
        const int x1 = (n == kMods - 1)
                         ? ancho
                         : (int) ((juce::int64) ancho * pedidoHasta / juce::jmax (1, total));
        mb[i]->setBounds (row.withX (row.getX() + (alReves ? ancho - juce::jmax (x1, x0 + 1) : x0))
                             .withWidth (juce::jmax (1, x1 - x0))
                             .reduced (Metrics::aireTapa, vInset));
        x0 = x1;
    }

    {
        juce::Rectangle<int> puesta;
        for (int i = 0; i < kMods; ++i)
            if (mb[i]->isVisible() && ! mb[i]->getBounds().isEmpty())
                puesta = puesta.isEmpty() ? mb[i]->getBounds()
                                          : puesta.getUnion (mb[i]->getBounds());
        UiAudit::fila (dada, puesta);
    }

    //  UNA FILA, UN TRATO: los iconos de una fila salen todos o no sale
    //  ninguno.
    //
    //  reparteTapa decide tapa por tapa -donde el rotulo no cabe entero, el
    //  dibujo no sale- y esa regla es correcta y sale MAL en una fila. Medido
    //  en la cara: PADS, SEC, MEZCLA, XY y AJUSTES tenian sitio y CANCION no,
    //  asi que la barra salia con cinco iconos y un hueco. Eso no se lee como
    //  "aqui no cabia", se lee como una tapa a la que le falta algo.
    //
    //  Se pregunta AQUI porque aqui es donde existe la fila: reparteTapa solo
    //  ve una tapa, y quien sabe cuales son hermanas es quien las coloca.
    filaDeIconos (mb, kMods);
}

//  A PARTES IGUALES, y a la palabra larga lo que le falte para llevar su dibujo: con la letra a 11 sp
//  CARGAR pedia dos pixeles mas que su quinto y salia sola, sin icono, entre cuatro que lo tenian.
static void reparteSinPerderDibujo (juce::Rectangle<int> fila, const std::vector<juce::TextButton*>& tapas)
{
    const int igual = fila.getWidth() / juce::jmax (1, (int) tapas.size());
    std::vector<int> pide;
    int libres = 0, mayorLibre = 0, resto = fila.getWidth();
    for (auto* b : tapas)
    {
        b->getProperties().remove ("sinIcono");      // la marca de la pasada anterior no contesta por esta: ver filaDeIconos
        pide.push_back (ZatiLookAndFeel::anchoJusto (*b, fila.getHeight()) - 2 * Metrics::sm + 2 * Metrics::aireTapa + 2);
        if (pide.back() > igual) resto -= pide.back();
        else { ++libres; mayorLibre = juce::jmax (mayorLibre, pide.back()); }
    }
    //  Si las cortas no pueden ceder sin perder el suyo, partes iguales y ya decide la fila.
    const int  suelto = libres > 0 ? resto / libres : 0;
    const bool caben  = libres > 0 && suelto >= mayorLibre;

    for (size_t i = 0; i < tapas.size(); ++i)
        tapas[i]->setBounds ((i + 1 == tapas.size() ? fila
                                : Lang::takeStart (fila, ! caben ? igual : pide[i] > igual ? pide[i] : suelto))
                               .reduced (Metrics::aireTapa, 0));
}

//  LA FILA ENTERA CON SU DIBUJO: baja la letra lo justo -nunca por debajo de kLetraMin- hasta que caben los dibujos al
//  lado de sus palabras, y el aire que sobra va a partes iguales. Del telefono: «si tienen iconos mejor». Con la letra
//  a 18 la fila de PAD, SEC, CANCION... se habia quedado sin ellos a 412. false si ni asi caben, y la coloca quien llama.
static bool filaConDibujo (juce::Rectangle<int> fila, const std::vector<juce::TextButton*>& tapas)
{
    for (auto* b : tapas) { b->getProperties().remove ("letraFila"); b->getProperties().remove ("sinAire"); }

    const auto caja  = juce::Rectangle<float> (0.0f, 0.0f, 400.0f, (float) fila.getHeight());
    const auto capa  = ZatiLookAndFeel::capaDe (caja);
    const auto llena = ZatiLookAndFeel::letraDeTapa (capa.getHeight());
    const float suelo = juce::jmin (1.0f, ZatiColours::displayFont (ZatiColours::kLetraMin, false).getHeight() / llena.getHeight());
    const int chrome = (int) std::ceil (caja.getWidth() - capa.getWidth()) + 2 * Metrics::margenTapa + 2 * Metrics::aireTapa
                     + ZatiLookAndFeel::iconoLado() + Metrics::halfGap;
    const auto dada = fila;
    fila = fila.expanded (Metrics::aireTapa, 0);

    //  Primero cede la letra; ya en su suelo, el espaciado, que es adorno, y al final un diez por ciento de anchura.
    struct Paso { float de; bool sinAire; float ancho; int holgura; };
    std::vector<Paso> pasos;
    for (float de = 1.0f; de > suelo; de -= 0.03f) pasos.push_back ({ de, false, 1.0f, 2 });
    for (const auto& p : { Paso { suelo, false, 1.0f, 2 }, Paso { suelo, true, 1.0f, 2 }, Paso { suelo, true, 1.0f, 0 },
                           Paso { suelo, true, 0.95f, 0 }, Paso { suelo, true, 0.9f, 0 } })
        pasos.push_back (p);

    const int n = (int) tapas.size();
    for (const auto& p : pasos)
    {
        auto f = llena.withHeight (llena.getHeight() * p.de);
        if (p.sinAire) f = f.withExtraKerningFactor (0.0f).withHorizontalScale (p.ancho);
        std::vector<int> pide;
        int total = 0;
        for (auto* b : tapas)
        {
            pide.push_back (juce::jmax (Metrics::hit + 2 * Metrics::aireTapa, chrome + p.holgura
                                          + (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, b->getButtonText()))));
            total += pide.back();
        }
        const int sobra = fila.getWidth() - total;
        if (sobra < 0) continue;

        for (int i = 0; i < n; ++i)
        {
            auto& q = tapas[(size_t) i]->getProperties();
            q.remove ("sinIcono");
            if (p.de < 1.0f || p.sinAire) q.set ("letraFila", p.de);
            if (p.sinAire) q.set ("sinAire", p.ancho);
            const int w = pide[(size_t) i] + sobra * (i + 1) / n - sobra * i / n;
            tapas[(size_t) i]->setBounds (Lang::takeStart (fila, w).reduced (Metrics::aireTapa, 0));
        }
        UiAudit::fila (dada, tapas.front()->getBounds().getUnion (tapas.back()->getBounds()));
        return true;
    }
    return false;
}

//  EL ANCHO DE LA COLUMNA DE NOMBRE de la mesa, en un sitio y no en tres.
//
//  Lo usan el rotulo MASTER, la fila de cada canal y la cabecera, y tiene que
//  valer lo mismo en los tres o el fader del master no empieza donde empiezan
//  los otros dieciseis: una mesa se lee por donde estan los pomos, y uno
//  desalineado se lee como otra cosa.
//
//  SESENTA Y OCHO DE SUELO -con 58 SNARE salia «SNA...»-, y antes 48. El 48 se eligio contra la palabra corta:
//  «الماستر» mide 42.2 px con la fuente con la que se dibuja y una Label se
//  cobra diez de borde, asi que en 280x653 el rotulo tenia 40 utiles para 42.2
//  de palabra. Tres corridas de SQUEEZE que nadie veia porque el banco media
//  los rotulos de Label con el sans de 15 que JUCE deja puesto y no con el
//  mono de 13 con el que `drawLabel` escribe. Ver ZatiLookAndFeel::kRotuloMargen.
static int anchoNombreCanal (int anchoFila)
{
    return juce::jlimit (68, 92, anchoFila * 24 / 100);
}

// Flat-style overlay rings (drawn over the step buttons' plain fill, never
// blended into it): yellow marks the step selected for NOTE editing, red
// marks the live playhead — only when viewing the pattern that's actually
// sounding, so a chain playing a different bank doesn't ring the wrong grid.
void MainComponent::layoutPadGrid (juce::Rectangle<int> area, int cols, int rows, int gap)
{
    // The pads are the instrument, so they take the room rather than leaving
    // it. They were true squares, centred, which on a tall phone left a band
    // of dead chassis above and below while the targets stayed small. Now the
    // cell fills the height it is given and is allowed to run up to a fifth
    // taller than it is wide — past that they stop reading as pads.
    //  Never taller than wide. The ceiling used to be a fifth over square,
    //  which is where the "the pads change shape while the app is opening"
    //  came from: the first pass had the room to hit that ceiling and the
    //  second did not. A pad is a square, and resized() now books it as one.
    //  A SQUARE THAT FITS BOTH WAYS.
    //
    //  The cell used to be jlimit (cellW * 3/4, cellW, roomPerRow), and jlimit
    //  clamps UP as readily as down: when the room per row fell below three
    //  quarters of the width - a short phone, a rotated one, a small window -
    //  the cell was clamped back UP to a size the area did not have, and
    //  withSizeKeepingCentre then centred a grid taller than its own box. The
    //  overflow went out both ends. Measured: at 360x640 the pads sat 7 px
    //  over the effects row, and rotated to 915x412 four of them were laid out
    //  past the bottom of the window entirely, on top of the transport keys.
    //
    //  A missing pixel has to come out of the pad, not out of the section
    //  next to it. One number derived from BOTH constraints can never exceed
    //  either, and it keeps the pad square - which is what it is for.
    //  Width still decides the cell - a pad grid that does not reach the sides
    //  of the face reads as a widget dropped on it, and shrinking to a small
    //  centred square was the first fix and the wrong one. Height only ever
    //  takes away: square while there is room for square, flatter than square
    //  when there is not, and never one pixel taller than the box it was
    //  handed.
    //  ...Y EL SUELO ERA LA MISMA TRAMPA OTRA VEZ.
    //
    //  Todo el parrafo de arriba explica que jlimit clampa HACIA ARRIBA y que
    //  por eso la rejilla se salia por los dos extremos - y luego la linea de
    //  abajo ponia jmax (24, ...), que es un clamp hacia arriba escrito con
    //  otro nombre. Con menos de 24 px por fila la celda volvia a subir a 24 y
    //  withSizeKeepingCentre centraba una rejilla mas alta que su caja.
    //
    //  Medido por el simulador de sesiones sorteadas, no por las siete
    //  pantallas fijas del banco: en 412x480 -un movil en pantalla partida- los
    //  pads 9 a 16 se dibujaban 15 px DENTRO de la fila de efectos y 8 dentro
    //  de la de bancos. Dieciseis solapes que ninguna de las siete medidas
    //  podia ver, porque ninguna es estrecha y baja a la vez.
    //
    //  El suelo se queda, pero acotado a lo que la caja tiene: una celda de
    //  menos de 24 px es un pad incomodo y el banco lo dice como TOUCH, que es
    //  una queja. Una celda de 24 en una caja de 18 es un pad ENCIMA de otra
    //  cosa, que es un fallo.
    const int cellW = (area.getWidth() - (cols - 1) * gap) / cols;
    const int room  = (area.getHeight() - (rows - 1) * gap) / rows;
    const int cellH = juce::jmin (juce::jmax (24, juce::jmin (cellW, room)), juce::jmax (1, room));

    auto grid = area.withSizeKeepingCentre (cols * cellW + (cols - 1) * gap,
                                            rows * cellH + (rows - 1) * gap);

    //  The plate the pads are bolted to. Remembered rather than recomputed in
    //  paint(), because the grid is centred inside whatever room is left and
    //  only this function knows where that landed.
    //  Five, not eight: the eight were the room four screw heads needed at
    //  the corners. Without them the plate can hug the pads, and the three
    //  pixels it gives back become distance to the section above it.
    padPlateArea = grid.expanded (ZatiLookAndFeel::kPlateLip, ZatiLookAndFeel::kPlateLip);

    // SP-style numbering: pad 01 sits BOTTOM-left, 16 top-right — logical row
    // r of the pad index maps to visual row (rows-1-r).
    //  Only the bank on screen is laid out; the other forty-eight are hidden.
    //  They still exist, still hold their sample and their settings, and still
    //  sound when the sequencer asks for them - a bank you cannot see is not a
    //  bank that stopped playing.
    const int base = currentBank * kPadsPerBank;

    for (int i = 0; i < kNumPads; ++i)
        if (auto* p = pads[i])
            p->setVisible (i >= base && i < base + kPadsPerBank);

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
        {
            const int idx = base + r * cols + c;
            const int vr  = rows - 1 - r;
            if (auto* p = pads[idx])
                p->setBounds (grid.getX() + c * (cellW + gap),
                             grid.getY() + vr * (cellH + gap),
                             cellW, cellH);
        }
}

void MainComponent::resized()
{
    //  GIRAR CAMBIA LOS MARGENES y Android los contesta un poco despues: se
    //  vuelve a preguntar en cada tick y no a los dos segundos (android#6).
    if (const auto apaisado = getWidth() > getHeight(); apaisado != estabaApaisado)
    {
        estabaApaisado = apaisado;
        insetSettleMs  = 0.0;
    }

    Cara c;   // codigo#20
    maquetaPresupuesto (c);
    maquetaCromo (c);
    maquetaMaquina (c);

    // --- Floating sheets (each sized by its own content, capped at 86%) ---
    const auto full = safeArea();
    maquetaPadPick();

    maquetaCanalPick();

    maquetaMidi();

    maquetaRanura();

    maquetaPreset();

    maquetaCanal();

    maquetaEqBanda();


    maquetaMandos();

    maquetaPad (full);

    maquetaManual();

    maquetaBrowse (full);

    maquetaSet (full);

    maquetaExport();

    maquetaRack();

    maquetaInst();

    maquetaVst (full);

    maquetaChop();

    maquetaSong (full);

    maquetaMix();

    maquetaXy();

    maquetaSeq (full);
    maquetaTour();
    rotulaRanuras();

    excluyeGestosDeAtras();       // accesibilidad#29
}

void MainComponent::maquetaPresupuesto (Cara& c)
{
    //  Lo que cada tarjeta pide se apunta en esta pasada y no en la anterior:
    //  sin vaciarla, un maquetado deja el suyo encima del de antes y el banco
    //  juzgaria una ficha que ya no esta abierta.
    UiAudit::tarjetas.clear();
    UiAudit::filas.clear();
    //  Y las celdas AQUI y no en `paint()`, que es donde estaban un rato: las
    //  escribe esta funcion, asi que vaciarlas en la pasada de pintado -que
    //  corre DESPUES- borraba lo que se acababa de apuntar y el volcado salia
    //  sin una sola fila. Una medida que no llega al volcado es una regla que
    //  no falla nunca. `vuRotulos` si se vacia alli porque alli se escribe.
    UiAudit::celdas.clear();

    editInfoArea = {};
    //  Both plates are only laid out on the main face; clearing them here
    //  stops a stale rectangle from being painted under another view.
    padPlateArea = ctrlPlateArea = {};

    //  Margin. Everything used to start 8 px from the glass, which on a phone
    //  reads as the app being too big for the screen rather than as a machine
    //  sitting on it. The extra costs the LCD height, not the controls, since
    //  the screen is what absorbs whatever is left.
    //  ...and inside that, whatever the system is painting on top of us.
    //  From Android 15 the window is the whole screen and the status bar and
    //  the gesture pill sit over it, so the header was under the clock and the
    //  status line under the pill. safeArea is zero everywhere else.
    //  The margin to the glass is a HORIZONTAL idea: it is what stops the pad
    //  grid touching the sides. Vertically the system bars already hold the
    //  face off the clock and the gesture pill, so the same fourteen applied
    //  top and bottom - and then ten more on each - was margin stacked behind
    //  margin, and the instrument ended up floating in the middle of its own
    //  screen with dead paper above and below it.
    auto& area = c.area;
    area = safeArea().reduced (ZatiLookAndFeel::kFaceMargin,
                                    ZatiLookAndFeel::kEdgeV);
    //  guia#dieciseis: el paso que ensena LOS PADS los ensena todos. La botonera de la guia no se mueve de abajo y tapaba
    //  la fila 01-04, asi que en ese paso la cara acaba encima de ella y lo que cede es la pantalla.
    tourSubeCara = tourPaso == 1 && tourSheet.isVisible() && area.getHeight() > area.getWidth();
    if (tourSubeCara) area.removeFromBottom (Metrics::hit);

    //  TWO COLUMNS WHEN THE SCREEN IS WIDER THAN IT IS TALL.
    //
    //  Every band of this face is stacked, which is the right answer on a
    //  phone held upright and a hopeless one on anything else: rotated to
    //  915x412 there are 412 pixels of height to hold a header, a screen, a
    //  module bar, transport keys, a knob plate, six effects AND four rows of
    //  pads. The face did not fail gracefully, it overflowed - the pads were
    //  laid out below the bottom of the window, on top of the transport.
    //
    //  Rotating is not an error state to survive, it is the second layout an
    //  instrument gets for free: what you WATCH and what you SET on the left,
    //  what you PLAY on the right, which is how a groovebox is arranged on a
    //  desk anyway. Same components, same code below - only the rectangle the
    //  pads are given changes.
    //
    //  The pad column is booked as tall as it is wide, because the grid inside
    //  it is square; the left column keeps a floor so the screen and the knobs
    //  never get squeezed into a strip.
    faceColumn = {};
    auto& padCol = c.padCol;

    //  EL UMBRAL SALE DE LO QUE LA CARA APAISADA COLOCA, y no de un 560.
    //
    //  Era el UNICO numero del apaisado sin una medida al lado -a diferencia de
    //  `kSueloCristal`, `kTopeCristal`, `moduleH` o `kBankSeamWant`- y lo que
    //  hay debajo de el no es un tamaño de telefono sino una suma: la columna
    //  de pads no baja de `kPadColMin` porque la rejilla de dentro es cuadrada,
    //  la de la cara no baja de `kFaceColMin` porque si no el cristal y los
    //  mandos se quedan en una tira, y entre las dos va el aire. Los dos
    //  numeros YA estaban escritos tres lineas mas abajo, en el `jlimit`: el
    //  560 era una tercera copia de la misma regla redondeada hacia arriba.
    //
    //  Importa porque el que se pasa de largo cae en la rama VERTICAL, y ahi
    //  un apaisado tiene 360 px de alto: deficit de 691 px y pads dibujados
    //  fuera de la ventana, que es el fallo que `layoutPadGrid:190-192` ya
    //  documenta como ocurrido. Un telefono de 640 dp girado con barra lateral
    //  se queda en ~562, o sea a dos pixeles del 560.
    static constexpr int kPadColMin  = 220;
    static constexpr int kFaceColMin = 320;
    wideFace = area.getWidth() >= area.getHeight() * 5 / 4
            && area.getWidth() >= kPadColMin + kFaceColMin + ZatiLookAndFeel::kAir * 2;

    if (wideFace)
    {
        const int want = juce::jlimit (kPadColMin,
                                       juce::jmax (kPadColMin, area.getWidth() - kFaceColMin),
                                       area.getHeight());
        padCol = area.removeFromRight (want);
        area.removeFromRight (ZatiLookAndFeel::kAir * 2);
        faceColumn = area;
    }

    // The LCD grows to absorb whatever the face doesn't need (the pads are
    // width-bound squares) — the screen is the protagonist.
    auto& screenH = c.screenH;
    //  ...except for the one seam that carries controls. See the block after
    //  the budget: `padSeamExtra` is what the PADS seam borrows so the four
    //  bank chips are a finger tall with air over and under, and
    //  `padBottomGive` is the part of it that comes out of the band under the
    //  grid rather than out of the screen.
    auto& padSeamExtra = c.padSeamExtra;
    auto& padBottomGive = c.padBottomGive;
    //  Y LO QUE EL PRESUPUESTO LE RESERVA A LA REJILLA, que es el TESTIGO de
    //  que la cuenta entera cuadra.
    //
    //  Los pads son el elastico de esta columna: todo lo demas tiene un alto
    //  fijo y ellos se llevan lo que quede, asi que un termino de mas o de
    //  menos en CUALQUIER banda del presupuesto aterriza aqui y en ningun otro
    //  sitio. Una cifra en vez de catorce, y exacta.
    auto& padsNeed = c.padsNeed;
    //  Y si el cristal se quedo clavado en su suelo — o sea si la cara va
    //  sobre-suscrita. Ahi los pads absorben el deficit A PROPOSITO y la
    //  diferencia es la escalera y no un fallo.
    auto& cristalApretado = c.cristalApretado;
    //  Y CUANTO MIDE LA FILA DE MODULOS, que hasta ahora era una constante de
    //  26 px. Son las seis tapas que abren las fichas -PADS SEC CANCION MEZCLA
    //  XY AJUSTES-, o sea lo que mas se toca de la cara despues de los pads, y
    //  estaban catorce pixeles por debajo del dedo en las siete pantallas. Es
    //  el mismo fallo que kFxRow contado una fila mas arriba.
    //
    //  Pero a diferencia de aquel, este NO se puede subir siempre: catorce
    //  pixeles no los tiene una cara que ya va sobre-suscrita en las dos
    //  pantallas cortas, y forzarlo se los quitaria a los pads, que ya estan en
    //  su suelo. Se pide lo que hay - la misma pregunta que ya deciden BANCO,
    //  PADS y la tira del paso: sube a cuarenta donde el cristal puede pagarlo
    //  sin bajar de SU suelo, y se queda en veintiseis donde no.
    auto& moduleH = c.moduleH;
    moduleH = ZatiLookAndFeel::kModule;
    auto& transportH = c.transportH;
    transportH = ZatiLookAndFeel::kTransport;   // visual#5: sube a 44 de pie donde el cristal lo paga
    statusH = ZatiLookAndFeel::kStatus;
    //  Y SI APAISADO LAS DOS BANDAS CABEN EN UN RENGLON, que hasta ahora se
    //  daba por hecho.
    //
    //  El comentario de la rama decia «girado, las dos bandas se hacen una:
    //  las ocho tapas tienen ancho para ello», y era cierto para el UNICO
    //  apaisado que el banco medía: en 915x412 la columna de la cara son
    //  595 px y el 60 % que se llevan las seis pestañas, 357. En 640x360 esa
    //  columna son 306 px y el 60 %, 184: a las seis les tocan 30 px cada una,
    //  asi que AJUSTES salia a CERO de ancho y XY a ocho. Un boton de 0x40 no
    //  se ve, no se toca y no dice que falte - solo desaparece.
    //
    //  La pregunta ya la sabia contestar `moduleBarFits`, que existe justo para
    //  esto: «reparte lo que hay y no se niega nunca; el que llama es el unico
    //  que sabe si tiene una segunda fila que ofrecer». Aqui la hay - medido,
    //  en 640x360 la cara termina con 70 px libres y una banda de modulos vale
    //  26 - asi que se ofrece.
    auto& caraUnaFila = c.caraUnaFila;
    if (wideFace)
    {
        juce::TextButton* mbCabe[6] = { &padsButton, &secButton, &songButton,
                                        &mixButton, &xyButton, &setButton };
        caraUnaFila = moduleBarFits (faceColumn.getWidth() * 6 / 10, mbCabe, 6);
    }
    {
        //  Spelled out term by term and in layout order, because this used to
        //  be two hand-totalled constants that had drifted: the header was
        //  counted as 30 when it is Metrics::tab, and the FX row as 32 when it
        //  is Metrics::hit. Fourteen pixels the pads were assumed to have and
        //  did not - and since layoutPadGrid clamps its cell to a MINIMUM
        //  height, missing room becomes overflow rather than smaller pads.
        //  The VU and the step LEDs live inside the screen now, so the face
        //  no longer spends two strips and four gaps on them - all of it goes
        //  back to the panel that shows them.
        const int aboveScreen = ZatiLookAndFeel::kHeader + ZatiLookAndFeel::kAir;
        //  Rotated there is width to spare and no height at all, so the five
        //  module tabs and the three transport keys share one row instead of
        //  taking two. Thirty pixels back, and the row that gets them is the
        //  effects row, which was coming out 22 tall - a key you PLAY with,
        //  squeezed so a menu could keep its own line.
        //  Y ESTE PRESUPUESTO SE HABIA QUEDADO VIEJO POR LOS DOS LADOS.
        //
        //  Contaba un Metrics::xs entre las pestanas y el transporte que la
        //  maqueta ya NO coloca -se quito cuando la tapa paso a pintarse tres
        //  cuartos, porque cada fila trae cinco px vacios por lado-, asi que
        //  reservaba cuatro pixeles que nadie usa. La misma regla escrita dos
        //  veces con una copia sin actualizar.
        //
        //  Y los dos kAir de los extremos dan a cosas que NO son tapa -el
        //  cristal arriba, la costura de CONTROL abajo-, asi que ahi el hueco
        //  que se VE es el reservado MAS los cinco de la tapa. Se descuentan,
        //  que es lo que iguala el ritmo: quince, diez y quince pasan a diez,
        //  diez y diez.
        auto belowScreenCon = [this, caraUnaFila] (int mh, int th = ZatiLookAndFeel::kTransport)
        {
            const int tapa = ZatiLookAndFeel::aireTapaVertical (th);
            //  Y LA BANDA DE MODULOS CUESTA ALTO TAMBIEN APAISADO cuando no
            //  cabe en el renglon del transporte. El `wideFace` pelado daba
            //  por hecho que girado son SIEMPRE una sola banda, y en 640x360
            //  no lo son: el presupuesto reservaba un renglon y la cara
            //  colocaba dos, o sea 26 px que la rejilla de pads pagaba sin que
            //  nadie los hubiera pedido. Ver caraUnaFila.
            const bool unaBanda = wideFace && caraUnaFila;
            const int arriba = unaBanda ? tapa : ZatiLookAndFeel::aireTapaVertical (mh);
            return juce::jmax (0, ZatiLookAndFeel::kAir - arriba)
                 + (unaBanda ? th : mh + th)
                 + juce::jmax (0, ZatiLookAndFeel::kAir - tapa);
        };
        int belowScreen = belowScreenCon (moduleH);
        const int bottomStrip = ZatiLookAndFeel::kStatus
                              + ZatiLookAndFeel::kAir + Metrics::sm;

        //  A pad is a SQUARE, and the budget says so.
        //
        //  It used to reserve room for pads a fifth taller than they are wide,
        //  and then layoutPadGrid clamped them back down and centred what was
        //  left - so the difference between what was booked and what was used
        //  turned into two bands of dead chassis, one above the grid and one
        //  below. On this phone that was the pads arriving at 1.19 x wide on
        //  the first layout pass and settling at 1.03 x once the safe area
        //  came through: a fifth of a pad row, reserved and then thrown away.
        //
        //  Booking them square recovers all of it at once, and it also means
        //  the pads no longer change SHAPE between the first pass and the
        //  second - they only move.
        //  ...and in two columns the pads are not in this budget at all: they
        //  are in the other one, together with the seam that names them.
        const int cellW    = (area.getWidth() - 3 * ZatiLookAndFeel::kPadGap) / 4;
        padsNeed = wideFace ? 0 : 4 * cellW + 3 * ZatiLookAndFeel::kPadGap;
        //  Y SIN EL `Metrics::sm` QUE YA NADIE COLOCA.
        //
        //  La costura de EFECTOS se reservaba `kAir + layoutAir + kSeamLabelH +
        //  Metrics::sm` y el `sm` se quito de donde se COLOCA -su parrafo esta
        //  ochenta lineas mas abajo: «LA MISMA COSTURA QUE CONTROL, sin el
        //  Metrics::sm de mas»- y se quedo aqui. La misma regla escrita dos
        //  veces con una copia sin actualizar, que es el mismo fallo que este
        //  presupuesto ya se comio con el `Metrics::xs` entre las pestañas y el
        //  transporte y con la costura de EFECTOS.
        //
        //  Ocho pixeles que se restan de `freeH`, o sea que se le quitan al
        //  CRISTAL — la unica banda de esta columna que puede dar — y acaban en
        //  la rejilla de pads, que se lleva lo que sobre. Medido con el testigo
        //  de abajo antes de tocarlo: la rejilla recibia `padsNeed + 8` en las
        //  cinco pantallas de pie.
        //  Y APAISADO SON DOS COSTURAS Y NO TRES, tambien en el kAir.
        //
        //  Los dos `kAir` de aqui son CONTROL->EFECTOS y EFECTOS->PADS, y el
        //  segundo vive en `padCol` cuando la cara va en dos columnas: se
        //  reservaba en ESTA columna y lo colocaba la otra. El `kSeamLabelH`
        //  de al lado ya llevaba su `wideFace ? 2 : 3` y el `kAir` se quedo
        //  sin el — la misma regla escrita dos veces con una mitad puesta al
        //  dia. Es el tercer termino de este mismo presupuesto que se queda
        //  viejo, y el primero que no ha hecho falta encontrar leyendo: lo
        //  saco el testigo en su primera corrida, `la cara reserva 10 px de
        //  mas`, diez que son `kAir` clavado, en las 200 corridas apaisadas.
        const int bodyNeed = ZatiLookAndFeel::kCtrlPlate + ZatiLookAndFeel::kFxRow
                           + padsNeed
                           + (wideFace ? 1 : 2) * ZatiLookAndFeel::kAir
                           + (wideFace ? 2 : 3) * kSeamLabelH;

        //  ...and what it recovers goes into the SEAMS, not into one pool.
        //
        //  Height left over is worth more spread along the six places where
        //  one section meets the next than added to any single box: it is what
        //  makes a face read as laid out rather than as packed. The LCD keeps
        //  whatever the seams do not take, so on a short screen the seams stay
        //  at their base and the screen is the one that gives.
        //  Two of the six seams carry an engraved name (CONTROL over the knob
        //  plate, PADS over the pad plate; EFECTOS already had room in its
        //  own). Reserving the lettering here rather than hoping the seam is
        //  fat enough is what makes those two labels safe on a short screen:
        //  they are laid out, not squeezed in.
        //  SEIS DE PIE Y CINCO GIRADO, contadas y no supuestas. De pie son
        //  cabecera-cristal, cristal-pestañas, transporte-CONTROL, la banda de
        //  debajo de la rejilla, CONTROL-EFECTOS y EFECTOS-PADS. Girado la
        //  ultima no existe en esta columna: los pads viven en `padCol` y su
        //  costura se paga alli, asi que la sexta se reservaba y no la colocaba
        //  nadie — once pixeles muertos debajo de la fila de efectos, que es
        //  exactamente el mismo fallo que el `Metrics::sm` de arriba con otro
        //  numero. Medido con el testigo: la columna izquierda salia con
        //  `sm + layoutAir` de sobra apaisado.
        const int kSeams       = wideFace ? 5 : 6;
        constexpr int kAirMax  = 11;   // past this the face reads as loose
        //  The screen is the protagonist and it is also the ONLY band that may
        //  give: everything else on this column is a target a finger has to
        //  land on. Ninety-six is what it takes to read a waveform and two
        //  meters; rotated, where the panel is wide and short, the same
        //  information fits in less height and the pixels are worth more to
        //  the effects row than to the wave.
        //  EL CRISTAL ES LA BANDA QUE DA, y su suelo de pie eran 96 px que
        //  nadie habia contrastado con lo que hay debajo. En 360x640 el
        //  cristal se quedaba clavado en ese suelo, asi que no le quedaba nada
        //  que prestarle a la costura de los bancos: los chips A B C D salian
        //  a 37x20 -la MITAD del dedo- y en 393x851 a 36. Un espectro se MIRA;
        //  un chip se toca.
        //
        //  PERO SE BAJA LO QUE HAGA FALTA Y NO MAS. El primer arreglo puso el
        //  suelo plano en 64 y eso le quitaba treinta y dos pixeles al espectro
        //  TAMBIEN en las pantallas donde los chips llegaban al dedo sin
        //  tocarlo - se nota, y con razon: es la unica banda de esta cara que
        //  esta para mirarla. El suelo sigue siendo 96 y solo cede lo que la
        //  costura no consigue por otro lado, con 64 como tope duro: por
        //  debajo de ahi no caben la onda y los dos medidores, y 56 es lo que
        //  el mismo cristal mide apaisado, donde la informacion es la misma en
        //  menos alto.
        constexpr int kSueloCristal = 96;   // de pie, lo que pide una onda con sus dos medidores
        constexpr int kTopeCristal  = 64;   // hasta donde puede ceder antes de dejar de decir nada
        const int kMinScreen = wideFace ? 56 : kSueloCristal;

        //  Ver moduleH: la fila de las seis fichas sube al dedo solo donde el
        //  cristal puede pagar los catorce pixeles quedandose en su suelo, y en
        //  360x640 y en el Fold cerrado no puede.
        //
        //  Y ESTO SE INTENTO DESHACER, MEDIDO, Y NO SE PUDO - que es la parte
        //  que faltaba escrita. Son 1296 incumplimientos del dedo, el grupo mas
        //  grande que le queda a la app, asi que la sospecha razonable era que
        //  esta condicion preguntase contra el suelo del cristal (96) teniendo
        //  el tope duro (64) disponible, como ya hace la costura de los bancos.
        //  Se cambio y la condicion SIGUE fallando, porque el problema no era
        //  el cristal:
        //
        //      360x640  libre con las pestanas a 40: -66 px   pad 77x41
        //      280x653  libre con las pestanas a 40:  27 px   pad 57x44
        //
        //  En la primera la cara ya va sobre-suscrita en 66 px con las pestanas
        //  a 26, y en la segunda lo que quedaria para el cristal son 27 de los
        //  64 que necesita para decir algo. Quien absorbe la diferencia es la
        //  rejilla de pads, y los pads NO tienen de donde: estan en 41 y en 44
        //  px de alto, uno y cuatro por encima del dedo. Darle los catorce a
        //  las pestanas los deja en 27 y en 30.
        //
        //  Un pad de 27 es peor negocio que una pestana de 26: el pad es con lo
        //  que se toca. Se queda como esta, y ahora con la cifra al lado para
        //  que el siguiente que lo vea no repita la medida.
        //  Y LA MISMA PREGUNTA APAISADO CUANDO LA BANDA ES SUYA: en una sola
        //  banda `moduleH` no se usa -las pestañas van en el renglon del
        //  transporte y miden lo que mide el- pero en dos si, y ahi la fila de
        //  modulos merece el dedo por la misma razon que de pie.
        if ((! wideFace || ! caraUnaFila)
            && area.getHeight() - aboveScreen - belowScreenCon (Metrics::hit)
                 - bottomStrip - bodyNeed >= kMinScreen)
        {
            moduleH = Metrics::hit;
            belowScreen = belowScreenCon (moduleH);
        }

        //  visual#5: pestanas y transporte a 44 de pie, solo si el cristal sigue en su suelo.
        if (! wideFace && moduleH == Metrics::hit
            && area.getHeight() - aboveScreen - belowScreenCon (Metrics::dedoPrincipal, Metrics::dedoPrincipal)
                 - bottomStrip - bodyNeed >= kMinScreen)
        {
            moduleH = transportH = Metrics::dedoPrincipal;
            belowScreen = belowScreenCon (moduleH, transportH);
        }

        //  Y LA LINEA DE ESTADO AL DEDO, con la misma pregunta. DESHACER y
        //  REHACER viven en ella y median 96x16: en la feria (J3) eran los
        //  toques mas pequeños de la cara y los que se fallaban -de seis
        //  DESHACER se recupero uno-. De pie y solo si el cristal sigue en su
        //  suelo despues de pagarlo; donde no, se queda en dieciseis.
        statusH = ZatiLookAndFeel::kStatus;
        if (! wideFace
            && area.getHeight() - aboveScreen - belowScreen - bottomStrip - bodyNeed
                 - (Metrics::hit - ZatiLookAndFeel::kStatus) >= kMinScreen)
            statusH = Metrics::hit;

        const int freeH = area.getHeight() - aboveScreen - belowScreen - bottomStrip - bodyNeed
                        - (statusH - ZatiLookAndFeel::kStatus);

        layoutAir = (freeH > kMinScreen)
                      ? juce::jlimit (0, kAirMax, (freeH - kMinScreen) / (kSeams + 2))
                      : 0;

        screenH = juce::jmax (kMinScreen, freeH - layoutAir * kSeams);
        //  Y SI EL CRISTAL SE QUEDO CLAVADO EN SU SUELO, la cara va
        //  sobre-suscrita y quien absorbe el deficit es la rejilla. Ahi el
        //  testigo de abajo mide la ESCALERA y no un descuadre.
        cristalApretado = (freeH - layoutAir * kSeams) < kMinScreen;

        //  AIRE PARA LOS CHIPS DE BANCO.
        //
        //  They ride in the PADS seam so they cost the face no height, and the
        //  seam is kAir + layoutAir + kSeamLabelH = 22..33. Take the eight the
        //  cap needs off that and the chips came out 22 px tall - a hair over
        //  half the forty every other target on this machine is held to, on
        //  the control that decides WHICH SIXTEEN PADS you are playing.
        //
        //  The height is there, it was just parked where nothing uses it. Two
        //  places, in this order, and neither of them is a control:
        //
        //    1. The band under the grid. It removes kAir + layoutAir - up to
        //       twenty-one pixels - purely so the pads do not sit on the status
        //       sentence, and Metrics::sm is plenty for that.
        //    2. Whatever the LCD holds over its floor. The screen is the
        //       protagonist and it is also the band that gives, which is the
        //       rule already written above; this is the same rule with one more
        //       claimant.
        //
        //  Rotated, the pad column is its own rectangle and the grid inside it
        //  is width-bound, so the seam simply takes what it wants - there is
        //  nothing below it to give and nothing above it to lose.
        //  A finger, its air over and under, AND the lip of the plate below -
        //  which is painted five pixels above the grid and is therefore five
        //  pixels of the seam that the chips cannot have.
        const int bankSeamWant = kBankSeamWant;
        const int padSeamHave  = ZatiLookAndFeel::kAir + (wideFace ? 0 : layoutAir)
                               + kSeamLabelH;
        int want = juce::jmax (0, bankSeamWant - padSeamHave);

        if (! wideFace)
        {
            //  Down to Metrics::xs, not Metrics::sm. Four pixels between the
            //  last pad row and the status sentence is still four pixels; the
            //  chips are the ones with nothing to spare.
            padBottomGive = juce::jmin (want, juce::jmax (0, ZatiLookAndFeel::kAir
                                                            + layoutAir - Metrics::xs));
            want -= padBottomGive;

            //  Primero lo que el cristal puede dar por encima de su suelo...
            int fromScreen = juce::jmin (want, juce::jmax (0, screenH - kMinScreen));
            want -= fromScreen;

            //  ...y solo si la costura SIGUE sin llegar, lo que le falte de los
            //  pixeles que van del suelo al tope. Ver kSueloCristal: se cede lo
            //  que haga falta y ni uno mas, que es la diferencia entre repartir
            //  la escasez y quitarle altura al espectro por si acaso.
            if (want > 0)
            {
                const int extra = juce::jmin (want, juce::jmax (0, screenH - fromScreen - kTopeCristal));
                fromScreen += extra;
                want -= extra;
            }

            screenH -= fromScreen;
            padSeamExtra = padBottomGive + fromScreen;
        }
        else
        {
            padSeamExtra = want;
        }
    }

}

void MainComponent::maquetaCromo (Cara& c)
{
    auto& area = c.area;
    const int screenH = c.screenH, padBottomGive = c.padBottomGive;
    const int moduleH = c.moduleH, transportH = c.transportH;
    const bool caraUnaFila = c.caraUnaFila;
    // --- Top chrome ---
    c.faceTop = area.getY();          // donde empieza la cara, para el panel XY
    headerArea = area.removeFromTop (ZatiLookAndFeel::kHeader);
    area.removeFromTop (ZatiLookAndFeel::kAir + layoutAir);

    //  VU above the screen and the step strip below it, so the two readouts
    //  frame the LCD instead of sitting among the controls. Both are watched,
    //  not touched, so they belong together up here.
    screenBezel = area.removeFromTop (screenH);
    //  La puerta de PROYECTOS: la mitad del nombre, y de alto lo que pide un dedo.
    proyCabBtn.setBounds (juce::Rectangle<int> (headerArea.getCentreX(), screenBezel.getY() - Metrics::hit,
                                                headerArea.getRight() - headerArea.getCentreX(), Metrics::hit));
    //  La barra de trabajo, al pie del cristal y por dentro: es donde la
    //  maquina ya cuenta las cosas, y asi no le quita alto a nada.
    busyArea = screenBezel.reduced (Metrics::sm, Metrics::xs)
                          .removeFromBottom (Metrics::hit - 6);
    if (cargandoPads) ponTapaCarga (true);   // proyecto#carga: girar el movil a medio abrir
    if (busyJobs > 0) busyBar.toFront (false);
    cristal.setBounds (screenBezel);
    //  El bisel se dibuja 5 px sobresalido, y la fila que viene debajo deja su
    //  propio hueco: la tapa se pinta tres cuartos de alta y centrada. Se
    //  descuenta ese hueco o la separacion que se VE es la reservada mas cinco,
    //  que es lo que hacia que del cristal a las pestanas hubiera quince y de
    //  las pestanas al transporte diez. Ver ZatiLookAndFeel::aireTapaVertical.
    area.removeFromTop (juce::jmax (0, ZatiLookAndFeel::kAir
                                         - ZatiLookAndFeel::aireTapaVertical (
                                               wideFace ? transportH : moduleH))
                        + layoutAir);

    //  Six modules and three transport keys will not fit across a phone in one
    //  row: LOAD came out as "LO...". They split again, but the module bar
    //  stays slim at 32 while the transport keeps its full 44 — the original
    //  complaint was that the menu was as heavy as PLAY, and that still holds.
    //  Rotated, the two bands become one: the eight caps have the width for it
    //  and the column has no height to spare. The module tabs still read as
    //  lighter than the transport - they are narrower, not just shorter.
    if (wideFace)
    {
        juce::TextButton* mb[6] = { &padsButton, &secButton, &songButton, &mixButton, &xyButton, &setButton };
        juce::Rectangle<int> row;
        if (caraUnaFila)
        {
            row = area.removeFromTop (ZatiLookAndFeel::kTransport);
            tabBarArea = row;
            //  Mismo reparto proporcional que en vertical, y por la misma razon:
            //  a partes iguales entre seis, CANCION pedia 36 px y tenia 32 en el
            //  unico sitio donde la barra comparte fila con el transporte.
            auto tabs = row.removeFromLeft (row.getWidth() * 6 / 10);
            if (! filaConDibujo (tabs, { mb, mb + 6 })) layoutModuleBar (tabs, mb, ZatiLookAndFeel::kAir / 2);
        }
        else
        {
            //  DOS BANDAS, COMO DE PIE, porque el renglon compartido no da.
            //  Ver caraUnaFila: en 640x360 el 60 % de la columna son 184 px
            //  para seis rotulos y AJUSTES salia a 0x40.
            tabBarArea = area.removeFromTop (moduleH);
            if (! filaConDibujo (tabBarArea, { mb, mb + 6 })) layoutModuleBar (tabBarArea, mb, 0);
            row = area.removeFromTop (ZatiLookAndFeel::kTransport);
        }

        //  CUATRO DONDE CABEN: el interruptor de modo entra a la IZQUIERDA de
        //  PLAY y se lleva la mitad de su ancho, que es de donde sale. Ver
        //  ponModoCancion: la pregunta que contesta -que toca PLAY- se hace
        //  justo antes de pulsarlo, asi que su sitio es este y no otra ficha.
        //
        //  Y girado no caben: aqui el transporte comparte renglon con las seis
        //  pestañas y se queda con 190 px, o sea 42 por tapa - "PATTERN" pide
        //  41 px de letra y tenia 36. Se cae, como se cae SEGUIR, y el
        //  interruptor sigue estando en las otras dos filas de transporte.
        //  CINCO DONDE CABEN, Y LA ESCALERA DICE EN QUE ORDEN SE CAEN.
        //
        //  SOLO entra aqui porque es lo mismo que REC —una tapa armada que
        //  cambia lo que hace tocar un pad— y no cabe siempre: cinco por
        //  cuarenta son 200 px y esta fila mide 190 girada.
        //
        //  Y cae DESPUES de MODO, que es al reves de como se leen: el
        //  interruptor de modo esta ademas en las filas de transporte de SEC y
        //  de CANCION, asi que perderlo aqui lo deja a un toque; SOLO desde la
        //  cara no esta en ningun otro sitio y perderlo es perderlo. «Cada
        //  mando en UN sitio en cada pantalla, nunca en dos, y nunca en
        //  ninguno.»
        juce::TextButton* tr5[5] = { &loadButton, &recButton, &soloButton, &modoBtn, &playButton };
        juce::TextButton* tr4[4] = { &loadButton, &recButton, &soloButton, &playButton };
        const bool cabeModo = moduleBarFits (row.getWidth(), tr5, 5);
        const bool cabeSolo = cabeModo || moduleBarFits (row.getWidth(), tr4, 4);

        modoBtn.setVisible (cabeModo);
        if (! cabeModo) modoBtn.setBounds ({});
        soloButton.setVisible (cabeSolo);
        if (! cabeSolo) soloButton.setBounds ({});

        //  EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA — lo mismo que hace
        //  `layoutModuleBar` y por lo mismo: el `reduced (aireTapa, 0)` de cada
        //  tapa es el hueco ENTRE hermanas y sobra en los dos extremos, asi que
        //  esta fila salia dos pixeles dentro de los pads que tiene debajo. Se
        //  expande DESPUES de las dos preguntas de `moduleBarFits`, que se
        //  hacen con el ancho que se dio: ninguna tapa cambia de opinion sobre
        //  si cabe.
        const auto dada = row;
        row = row.expanded (Metrics::aireTapa, 0);

        std::vector<juce::TextButton*> puestas { &loadButton, &recButton };
        if (cabeSolo) puestas.push_back (&soloButton);
        if (cabeModo) puestas.push_back (&modoBtn);
        puestas.push_back (&playButton);
        for (auto* b : puestas) { b->getProperties().remove ("letraFila"); b->getProperties().remove ("sinAire"); }
        reparteSinPerderDibujo (row, puestas);
        filaDeIconos (puestas.data(), (int) puestas.size());
        if ((int) loadButton.getProperties().getWithDefault ("sinIcono", 0) != 0 && ! filaConDibujo (dada, puestas))
        {
            reparteSinPerderDibujo (row, puestas);
            filaDeIconos (puestas.data(), (int) puestas.size());
        }
        UiAudit::fila (dada, loadButton.getBounds().getUnion (playButton.getBounds()));
    }
    else
    {
    tabBarArea = area.removeFromTop (moduleH);
    {
        auto row = tabBarArea;
        juce::TextButton* mb[6] = { &padsButton, &secButton, &songButton, &mixButton, &xyButton, &setButton };
        if (! filaConDibujo (row, { mb, mb + 6 })) layoutModuleBar (row, mb, 0);
    }
    //  SIN AIRE DE MAQUETA ENTRE ESTAS DOS FILAS, porque ya lo traen puesto:
    //  cada tapa se pinta tres cuartos de alta y centrada, o sea con cinco px
    //  vacios por arriba y otros cinco por abajo. Los cuatro que habia aqui se
    //  sumaban a esos diez y las dos filas quedaban a catorce - mas separadas
    //  que antes de aligerarlas, que es lo contrario de lo que se buscaba.
    //  Ver ZatiLookAndFeel::capaDe.

    {
        auto row = area.removeFromTop (transportH);
        //  PLAY se lleva dos cuartos y el modo se queda con uno de ellos: es
        //  literalmente la mitad de PLAY, que era el ancho que sobraba en esta
        //  fila. Las cuatro tapas quedan iguales, y donde no quepan se cae el
        //  modo - la misma pregunta que se hace girado.
        //  CINCO DONDE CABEN, Y LA ESCALERA DICE EN QUE ORDEN SE CAEN.
        //
        //  SOLO entra aqui porque es lo mismo que REC —una tapa armada que
        //  cambia lo que hace tocar un pad— y no cabe siempre: cinco por
        //  cuarenta son 200 px y esta fila mide 190 girada.
        //
        //  Y cae DESPUES de MODO, que es al reves de como se leen: el
        //  interruptor de modo esta ademas en las filas de transporte de SEC y
        //  de CANCION, asi que perderlo aqui lo deja a un toque; SOLO desde la
        //  cara no esta en ningun otro sitio y perderlo es perderlo. «Cada
        //  mando en UN sitio en cada pantalla, nunca en dos, y nunca en
        //  ninguno.»
        juce::TextButton* tr5[5] = { &loadButton, &recButton, &soloButton, &modoBtn, &playButton };
        juce::TextButton* tr4[4] = { &loadButton, &recButton, &soloButton, &playButton };
        const bool cabeModo = moduleBarFits (row.getWidth(), tr5, 5);
        const bool cabeSolo = cabeModo || moduleBarFits (row.getWidth(), tr4, 4);

        modoBtn.setVisible (cabeModo);
        if (! cabeModo) modoBtn.setBounds ({});
        soloButton.setVisible (cabeSolo);
        if (! cabeSolo) soloButton.setBounds ({});

        //  EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA — lo mismo que hace
        //  `layoutModuleBar` y por lo mismo: el `reduced (aireTapa, 0)` de cada
        //  tapa es el hueco ENTRE hermanas y sobra en los dos extremos, asi que
        //  esta fila salia dos pixeles dentro de los pads que tiene debajo. Se
        //  expande DESPUES de las dos preguntas de `moduleBarFits`, que se
        //  hacen con el ancho que se dio: ninguna tapa cambia de opinion sobre
        //  si cabe.
        const auto dada = row;
        row = row.expanded (Metrics::aireTapa, 0);

        std::vector<juce::TextButton*> puestas { &loadButton, &recButton };
        if (cabeSolo) puestas.push_back (&soloButton);
        if (cabeModo) puestas.push_back (&modoBtn);
        puestas.push_back (&playButton);
        for (auto* b : puestas) { b->getProperties().remove ("letraFila"); b->getProperties().remove ("sinAire"); }
        reparteSinPerderDibujo (row, puestas);
        filaDeIconos (puestas.data(), (int) puestas.size());
        if ((int) loadButton.getProperties().getWithDefault ("sinIcono", 0) != 0 && ! filaConDibujo (dada, puestas))
        {
            reparteSinPerderDibujo (row, puestas);
            filaDeIconos (puestas.data(), (int) puestas.size());
        }
        UiAudit::fila (dada, loadButton.getBounds().getUnion (playButton.getBounds()));
    }
    }
    //  Y ESTA COSTURA EMPIEZA DONDE ACABA LA TAPA, no donde acaba su fila.
    //
    //  El transporte deja cinco px vacios por debajo -la tapa se pinta tres
    //  cuartos-, asi que reservar kAir entero aqui daba quince de separacion
    //  vista contra los diez de arriba. engraveIn centra la palabra en la
    //  costura, o sea que ese desajuste se llevaba tambien la mitad del aire
    //  que queda sobre los mandos.
    ctrlSeamTop = area.getY() - ZatiLookAndFeel::aireTapaVertical (transportH);
    area.removeFromTop (juce::jmax (0, ZatiLookAndFeel::kAir
                                         - ZatiLookAndFeel::aireTapaVertical (transportH))
                        + layoutAir + kSeamLabelH);   // CONTROL rides here

    // Status pinned to the bottom; DESHACER sits on its right when armed, so
    // an undoable action announces itself where the result was reported.
    {
        auto strip = area.removeFromBottom (statusH);
        //  ...and the pads do not sit on the sentence. Metrics::sm is the floor
        //  that guarantees it; anything this band was holding above that floor
        //  has gone to the PADS seam, where four controls were living in 22 px.
        area.removeFromBottom (juce::jmax (Metrics::xs,
                                           ZatiLookAndFeel::kAir + layoutAir - padBottomGive));
        //  CADA UNO EN SU SITIO. Se colocaban los visibles desde la derecha, y
        //  al aparecer REHACER el DESHACER saltaba un hueco: en la feria (J4) de
        //  seis toques en DESHACER se recupero uno, el resto cayo en REHACER.
        //  Con cualquiera de los dos a la vista se reservan los dos huecos.
        //  Y AL PRINCIPIO DE LA FILA, no al final: reservar los dos a la
        //  derecha dejaba la frase en 163 px en 393x851 y en 50 en 280x653, y
        //  «RETARDO en CANAL 01: entran los 64 pads» salia cortada (expo.py,
        //  TRUNC). Con DESHACER clavado al principio y REHACER detras, el que
        //  no se mueve es el que mas se toca, y la frase solo pierde el hueco
        //  de REHACER cuando REHACER existe.
        if (undoButton.isVisible() || redoButton.isVisible())
        {
            undoButton.setBounds (Lang::takeStart (strip, 96).reduced (Metrics::aireTapa, 0));
            if (redoButton.isVisible())
                redoButton.setBounds (Lang::takeStart (strip, 96).reduced (Metrics::aireTapa, 0));
            else
                redoButton.setBounds ({});
        }
        status.setBounds (strip);
        eligeEstado();
        colocaBusy();
    }
    area.removeFromBottom (Metrics::sm);

}

void MainComponent::maquetaMaquina (Cara& c)
{
    auto& area = c.area;
    auto& padCol = c.padCol;
    const int padSeamExtra = c.padSeamExtra, padsNeed = c.padsNeed, faceTop = c.faceTop;
    const bool cristalApretado = c.cristalApretado;
    // --- Machine face: CTRL 1-3 and their readout, the six FX, pads ---
    {
        auto mrow = area.removeFromTop (ZatiLookAndFeel::kCtrlPlate);
        ctrlPlateArea = mrow.expanded (Metrics::margenPlato, Metrics::aireTapa);   // the plate they sit on

        //  plato#paginas: las flechas, una a cada lado del titulo de la costura y del alto de un dedo, centradas en ella.
        {
            PaginaPlato pg[kPaginasPlato];
            const bool conPaginas = platoModo == ModoPlato::fx && fxEstaPuesto (focusedFx) && ! fxTraeCara (focusedFx)
                                    && paginasPlato (focusedFx, pg) > 1;
            platoAtras.setVisible (conPaginas);
            platoAdelante.setVisible (conPaginas);
            if (conPaginas)
            {
                const auto span = faceColumn.isEmpty() ? getLocalBounds() : faceColumn;
                const float tw = juce::GlyphArrangement::getStringWidth (ZatiColours::labelFont (Metrics::fMeta),
                                                                         textoCosturaControl());
                const int cy = (ctrlSeamTop + ctrlPlateArea.getY()) / 2;
                //  La banda de las mayusculas del titulo, con la cuenta de `engraveIn`: caja de 11 px centrada en la mitad de la
                //  costura, la linea centrada en la caja por ascendente + descendente, y la «E» de alto desde la linea base.
                float capArribaAbs = 0.0f, capAbajoAbs = 0.0f;
                {
                    const auto fT = ZatiColours::labelFont (Metrics::fMeta);
                    juce::GlyphArrangement ga;
                    ga.addLineOfText (fT, "E", 0.0f, 0.0f);
                    juce::Path trazo;
                    ga.createPath (trazo);
                    const float cap = -trazo.getBounds().getY();          // de la linea base a lo alto de la E
                    const float yMedio = (float) (ctrlSeamTop + ctrlPlateArea.getY()) * 0.5f;
                    const float cajaY = (float) (int) (yMedio - 5.0f);
                    const float base = cajaY + (11.0f - (fT.getAscent() + fT.getDescent())) * 0.5f + fT.getAscent();
                    capArribaAbs = base - cap;
                    capAbajoAbs  = base;
                }
                const int x0 = (int) std::floor ((float) span.getCentreX() - tw * 0.5f) - Metrics::xs;
                const int x1 = (int) std::ceil  ((float) span.getCentreX() + tw * 0.5f) + Metrics::xs;
                //  De alto, la costura entera y no un dedo: un dedo pisaba 15 px de REC y CICLO (expo.py, OVERLAP).
                (void) cy;
                //  Y desde donde acaba la CAJA del transporte, no su tapa: la caja baja 5 px mas (expo.py, OVERLAP 40x5).
                const int y0 = juce::jmax (ctrlSeamTop, loadButton.getBounds().isEmpty() ? ctrlSeamTop : loadButton.getBottom());
                const int h  = juce::jmax (1, ctrlPlateArea.getY() - y0);
                platoAtras.setBounds    (x0 - Metrics::hit, y0, Metrics::hit, h);
                platoAdelante.setBounds (x1,                y0, Metrics::hit, h);
                for (auto* fl : { &platoAtras, &platoAdelante })
                {
                    fl->capArriba = capArribaAbs - (float) y0;
                    fl->capAbajo  = capAbajoAbs  - (float) y0;
                    fl->repaint();
                }
            }
            else
            {
                platoAtras.setBounds ({});
                platoAdelante.setBounds ({});
            }
        }
        juce::Slider* mk[3] = { &macroCtrl1, &macroCtrl2, &macroCtrl3 };

        //  EL PLATO ES DE QUIEN LO OCUPA. Con un efecto que trae su propia
        //  cara -hoy el EQ- la superficie se lleva el plato ENTERO y los tres
        //  mandos se van: apagados Y sin limites, que son las dos mitades de
        //  la misma regla.
        //
        //  Entero y no dos tercios, y eso es una medida: en 280x653 a cada
        //  nodo le tocan 48 px -por encima del dedo- y con el reparto a dos
        //  tercios puesto a proposito, **31**. Un nodo que no se puede agarrar
        //  es peor que un mando que hay que ir a buscar al XY.
        if (eqCurva.isVisible() || geqCara.isVisible())   // analogico#: la curva del EQ o los faders del GEQ
        {
            //  Sin las dos bandas de rotulo: la curva se explica sola -tiene
            //  su linea de cero y sus decadas- y esos 34 px son el 40 % de su
            //  alto. El nombre del efecto ya esta encendido en su ranura.
            auto& cara = eqCurva.isVisible() ? (juce::Component&) eqCurva : (juce::Component&) geqCara;
            auto& otra = eqCurva.isVisible() ? (juce::Component&) geqCara : (juce::Component&) eqCurva;
            otra.setVisible (false);
            otra.setBounds ({});
            cara.setBounds (mrow.reduced (Metrics::margenPlato, Metrics::margenPlato));
            //  Y la miniatura de los otros diez no pinta nada aqui: el EQ trae
            //  su propia cara, que es la version grande de lo mismo.
            platoMini.setVisible (false);
            platoMini.setBounds ({});
            platoPadBtn.setVisible (false);
            platoPadBtn.setBounds ({});
            //  APAGADOS *Y* SIN LIMITES, que son las dos mitades de la misma
            //  regla y aqui solo estaba puesta una. Un control encendido y de
            //  0x0 pasa las ocho reglas de geometria -no solapa, no se sale,
            //  no corta un rotulo- y es lo que tuvo a SEGUIR visible desde el
            //  primer dia. El banco lo canto en cuanto hubo una ficha que
            //  abre el EQ: **807 CERO** en `eq` y `eqb`.
            for (auto* k : mk) { k->setVisible (false); k->setBounds ({}); }
        }
        else
        {
            eqCurva.setVisible (false);
            eqCurva.setBounds ({});
            geqCara.setVisible (false);
            geqCara.setBounds ({});
            for (int k = 0; k < 3; ++k) mk[k]->setVisible (! mandoVacio (k));   // plato#paginas: el hueco no se pinta

            //  Y LOS OTROS DIEZ ENSEÑAN LO QUE SON EN EL MISMO PLATO.
            //
            //  Tres mandos dicen lo que le has PEDIDO al efecto y ninguno lo
            //  que esta haciendo: el EQ contesta esa pregunta con su curva y
            //  los demas no contestaban nada. La miniatura va donde ya vive esa
            //  respuesta -a la izquierda del plato, como el visor de un aparato
            //  al lado de sus mandos- y no en la fila del rack, que es donde
            //  estuvo una tanda y donde no encajaba.
            //
            //  UN TERCIO Y CON SUELO, que es una medida y no una proporcion
            //  elegida: cada celda de mando pierde `2 * margenPlato` en su
            //  inset y el mando no puede bajar del dedo, asi que a las tres se
            //  les garantiza eso antes de dar un pixel al visor.
            //
            //  Y EL SUELO SALE DEL TOKEN. Era `hit + 20` escrito a mano, y ese
            //  veinte ERA el `reduced (10, 0)` de la celda del mando contado a
            //  mano dos lineas mas arriba: la misma regla escrita dos veces, y
            //  la que se quedara vieja dejaria el visor comiendole el dedo al
            //  mando sin que nada fallara. Ver Metrics::margenPlato.
            const int cellMin = Metrics::hit + 2 * Metrics::margenPlato;
            const int techoV  = juce::jmax (0, juce::jmin (120, mrow.getWidth() - 3 * cellMin));   // estabilidad#18
            const int visorW  = juce::jlimit (0, techoV, mrow.getWidth() / 3);
            //  EN MODO PAD el visor no tiene efecto que ensenar y su sitio es
            //  de la tapa que dice de que pad son los mandos -y los devuelve
            //  al efecto-. El mismo rectangulo, un inquilino a la vez.
            const bool enPad = platoModo == ModoPlato::pad;
            platoMini.setVisible (visorW >= 48 && ! enPad);
            platoPadBtn.setVisible (visorW >= 48 && enPad);
            if (visorW >= 48)
            {
                const auto visor = Lang::takeStart (mrow, visorW)
                                       .reduced (Metrics::margenPlato, Metrics::margenPlato);
                platoMini.setBounds (enPad ? juce::Rectangle<int>() : visor);
                platoPadBtn.setBounds (enPad ? visor.withSizeKeepingCentre (visor.getWidth(),
                                                     juce::jmin (visor.getHeight(), Metrics::btn))
                                             : juce::Rectangle<int>());
            }
            else
            {
                //  APAGADO *Y* SIN LIMITES, las dos mitades de la misma regla.
                platoMini.setBounds ({});
                platoPadBtn.setBounds ({});
            }

            const int w = mrow.getWidth() / 3;
            for (int i = 0; i < 3; ++i)
            {
                auto cell = (i < 2 ? Lang::takeStart (mrow, w) : mrow);
                //  The plate keeps its height and the two labels give theirs
                //  up, so the knob inside grows by ten pixels without the section
                //  taking one from the pads.
                //  Y EL HUECO DEL CONJUNTO, igual que en la ficha del pad: el
                //  rotulo se aparta con su `kKnobNameGap` y la chapa con su
                //  `kKnobChipGap`. Aqui los tres mandos llevan NoTextBox y la
                //  celda se parte a mano, asi que `getSliderLayout` no pasa
                //  por ellos y el dial acababa CLAVADO donde empieza la cifra
                //  -cero px- mientras el mismo conjunto en la ficha tenia
                //  cuatro. Dos huecos distintos para la misma figura.
                cell.removeFromTop (ZatiLookAndFeel::kCtrlName
                                    + ZatiLookAndFeel::kKnobNameGap);
                cell.removeFromBottom (ZatiLookAndFeel::kCtrlChip
                                       + ZatiLookAndFeel::kKnobChipGap);
                mk[i]->setBounds (cell.reduced (Metrics::margenPlato, 0));
            }
        }
        //  Y LA COSTURA EMPIEZA DONDE ACABA LA TINTA, no donde acaba el
        //  rectangulo que se reservo. El plato se pinta hasta su borde -son
        //  dos px por debajo de `mrow`, que es lo que `expanded (4, 2)` le
        //  anade- asi que tomar `area.getY()` metia esos dos en el hueco y la
        //  palabra salia alta. Ver el parrafo de engraveIn en el pintor: es la
        //  misma correccion que `ctrlSeamTop` ya hacia por el otro lado.
        fxSeamTop = ctrlPlateArea.isEmpty() ? area.getY() : ctrlPlateArea.getBottom();
        //  LA MISMA COSTURA QUE CONTROL, sin el Metrics::sm de mas.
        //
        //  Las tres bandas grabadas de la cara se reservaban con tres formulas
        //  distintas y esta llevaba ocho pixeles que las otras no. engraveIn
        //  centra la palabra en su costura, asi que ese ocho salia repartido en
        //  cuatro por lado: medido en 412x915, CONTROL quedaba con 13 px de
        //  aire alrededor y EFECTOS con 18, y en 360x640 con 10 y 15. Es poco
        //  de mirar y mucho de leer - una cara con tres ritmos distintos se lee
        //  como tres maquetas pegadas.
        //
        //  Igualadas: 13/14 contra 14/15 en 412x915 y 10/10 contra 11/11 en
        //  360x640, que es el redondeo de layoutAir y no una diferencia.
        //
        //  PADS se queda mas alta a proposito y no es una excepcion olvidada:
        //  su costura ALOJA los chips A B C D de 40 px, y la palabra va
        //  centrada con ellos porque son una sola fila. Ahi el aire grande es
        //  la consecuencia de un control, no un descuido de maquetado.
        //
        //  Los ocho pixeles no se pierden: el sobrante de la cara lo reparte
        //  layoutAir entre las costuras, y ese si es el mismo para las tres.
        area.removeFromTop (ZatiLookAndFeel::kAir + layoutAir + kSeamLabelH);
        fxRowArea = area.removeFromTop (ZatiLookAndFeel::kFxRow);
        {
            auto row = fxRowArea;
            const int sw = row.getWidth() / kNumRanuras;
            //  EL AIRE SE CEDE ANTES QUE EL DEDO, Y SOLO LO QUE SOBRA.
            //
            //  Estas seis tapas se repartian el ancho y luego cada una se comia
            //  dos pixeles por lado: veinticuatro tirados en la fila. En el Fold
            //  cerrado tocaban a 42 y salian a 38, dos por debajo del dedo, y
            //  eran 648 de los 2507 incumplimientos que quedaban en las 756
            //  corridas - el grupo mas grande de la app, y no por falta de sitio
            //  sino por el hueco entre tapas.
            //
            //  Se cede lo que sobra sobre Metrics::hit y ni un pixel mas, que es
            //  la misma regla con la que el cristal le presta a la costura de
            //  los bancos. Donde el ancho da de sobra el aire sigue siendo el de
            //  siempre; donde no da, la separacion se cierra antes que la tapa
            //  deje de poder tocarse. Un hueco es estetica, el dedo no.
            const int aire = juce::jlimit (0, Metrics::aireTapa, (sw - Metrics::hit) / 2);
            //  Y EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA.
            //
            //  El `aire` de arriba es el hueco ENTRE hermanas y sobra en los
            //  dos extremos: esta fila salia de 16 a 396 mientras el cristal,
            //  los cuatro bancos y los dieciseis pads van de 14 a 398 - o sea
            //  dos filos distintos en la pantalla que no se puede evitar, y es
            //  la fila que la queja nombro. Se expande una vez, DESPUES de que
            //  `aire` este decidido, asi que el reparto del dedo no se mueve.
            const auto dada = row;
            row = row.expanded (aire, 0);
            //  Y el ancho de celda se vuelve a repartir sobre lo expandido: con
            //  el `sw` de antes las cinco primeras se quedaban igual y la sexta
            //  se llevaba los cuatro pixeles enteros, que es cambiar un filo
            //  torcido por una tapa mas ancha que sus hermanas.
            const int sc = row.getWidth() / kNumRanuras;
            for (int f = 0; f < kNumRanuras; ++f)
                fxButtons[f]->setBounds ((f < kNumRanuras - 1 ? Lang::takeStart (row, sc) : row).reduced (aire, 0));
            UiAudit::fila (dada, fxButtons[0]->getBounds()
                                     .getUnion (fxButtons[kNumRanuras - 1]->getBounds()));
        }
        //  In two columns the pads have a column of their own and the seam
        //  above them is simply the room the square grid does not use, so the
        //  engraving lands there without anything being reserved for it.
        //  THE BANK CHIPS, MEASURED LIKE EVERYTHING ELSE.
        //
        //  They ride in the seam the engraved PADS already occupies, so they
        //  cost the face no height - but riding somewhere is not the same as
        //  being squeezed into it. They take the seam's full height less its
        //  air, they are `Metrics::gap` apart like every other row on this
        //  machine, and the engraved rule is told to stop before them instead
        //  of running underneath.
        //
        //  TWO AND TWO, one pair at each end of the seam. All four pinned to
        //  the trailing end left the word floating in a wide empty half with a
        //  clump of controls jammed against one edge - the seam read as
        //  lopsided at every one of the seven test sizes. Split down the
        //  middle, the engraved PADS sits exactly between the pairs and the
        //  rule breaks symmetrically on both sides of it.
        auto placeBanks = [this] (juce::Rectangle<int> seam)
        {
            //  THE BOTTOM OF A CAP IS ITS SHADOW, and the plate's lip is drawn
            //  five pixels above the grid. Centring the chip in the whole seam
            //  therefore centred it against a floor that is not where the face
            //  visibly ends: eight pixels of air over the caps, two under the
            //  shadows, and the shadow of every chip resting on the plate edge.
            //  Take the lip off the seam FIRST and then centre in what is left,
            //  so the air above the cap and the air below the shadow are the
            //  same number and that number is Metrics::halfGap.
            seam = seam.withTrimmedBottom (ZatiLookAndFeel::kPlateLip);

            //  Ceiling at Metrics::hit, not Metrics::tab. The seam is now given
            //  the height for a finger (see padSeamExtra), and a 32 px ceiling
            //  would have taken the extra and thrown eight of it away.
            //
            //  ...and a final clamp to the seam itself, because jlimit clamps UP
            //  as readily as down and that is how this exact bug is written
            //  three times over in this file's history. On a 360x640 the seam
            //  is worth nineteen usable pixels and the floor of twenty-two put
            //  a chip THREE PIXELS TALLER THAN ITS OWN SEAM, centred, so it
            //  overhung the effects row above and the plate lip below by one
            //  and a half each. A missing pixel comes out of the chip, never
            //  out of the section next to it.
            const int room    = seam.getHeight() - Metrics::gap;
            const int h       = juce::jmin (seam.getHeight(),
                                            juce::jmin (Metrics::hit, juce::jmax (20, room)));
            const int perSide = kNumBanks / 2;
            //  Half the seam belongs to the word; each pair gets one of the
            //  remaining quarters, so a pair plus its air can never grow into
            //  the room PADS needs however wide the screen is.
            int w = juce::jlimit (30, 46,
                                  (seam.getWidth() / 4 - (perSide - 1) * Metrics::gap) / perSide);

            //  Y EL SUELO DEL DEDO TAMBIEN A LO ANCHO, si la palabra sigue
            //  cabiendo entre los dos pares. Repartir la costura en cuartos es
            //  lo que parece justo y no lo es: la palabra grabada no necesita
            //  la mitad del ancho, necesita lo que MIDE. Con los cuartos los
            //  chips salian a 37 px en un 360x640, 35 en el Fold abierto y 30
            //  en el cerrado, con el alto ya en 40 - o sea a un toque de ser
            //  tocables y fallando por el otro lado.
            //
            //  Se pregunta con el texto puesto y en el idioma que toque, que es
            //  como se reparten ya las filas de modulos: "PADS" no mide lo
            //  mismo que la palabra china. Y si no cabe, se queda como estaba -
            //  subir el suelo cuando no cabe es como se convierte un chip
            //  estrecho en una palabra que no se dibuja.
            if (w < Metrics::hit)
            {
                const int anchoPares = 2 * (perSide * Metrics::hit + (perSide - 1) * Metrics::gap);
                const auto fuente = ZatiColours::labelFont (Metrics::fMeta);
                //  Lo que engraveIn reserva alrededor: nueve px de aire a cada
                //  lado de la palabra y diez de margen del rayado.
                const int palabra = (int) std::ceil (juce::GlyphArrangement::getStringWidth (fuente, T ("PADS")))
                                  + 2 * 9 + 2 * 10;
                if (seam.getWidth() - anchoPares >= palabra) w = Metrics::hit;
            }

            const int total = perSide * w + (perSide - 1) * Metrics::gap;

            //  takeStart/takeEnd, not removeFromLeft/Right: in Arabic the pair
            //  that reads first has to be the one on the right, or A B C D runs
            //  backwards across a face whose every other row was mirrored.
            auto lead  = Lang::takeStart (seam, total).withSizeKeepingCentre (total, h);
            auto trail = Lang::takeEnd   (seam, total).withSizeKeepingCentre (total, h);
            bankRowLeftArea  = lead;
            bankRowRightArea = trail;

            for (int b = 0; b < bankButtons.size(); ++b)
            {
                auto& row = (b < perSide ? lead : trail);
                bankButtons[b]->setBounds (Lang::takeStart (row, w));
                if (b % perSide < perSide - 1) Lang::takeStart (row, Metrics::gap);
            }
        };

        //  ...plus whatever the budget managed to borrow for the chips. The
        //  engraved word stays centred in the seam whatever it grows to, so the
        //  extra reads as air around the controls and not as a gap in the face.
        //  Lo que el panel XY puede ocupar: desde donde empieza la cara hasta
        //  donde empieza la costura de PADS, y en dos columnas solo la columna
        //  izquierda - la de los pads es de los pads.
        faceTopArea = wideFace ? faceColumn
                               : juce::Rectangle<int> (area.getX(), faceTop,
                                                       area.getWidth(),
                                                       juce::jmax (0, area.getY() - faceTop));

        //  EL TESTIGO DEL PRESUPUESTO, que es una cifra y no catorce.
        //
        //  «Aprovechar el espacio al maximo» se contesta con un numero o no se
        //  contesta, y lo que no habia mirado nadie NUNCA es si lo que la cara
        //  RESERVA es lo que la cara COLOCA. Hay dos precedentes escritos de
        //  que se desvia -el `Metrics::xs` de las pestañas y el `Metrics::sm`
        //  de esta misma costura- y las dos veces se encontro a mano.
        //
        //  No hace falta un libro de catorce bandas: los pads son el ELASTICO
        //  de esta columna -todo lo demas tiene alto fijo y ellos se llevan lo
        //  que quede- asi que un termino de mas o de menos en cualquier sitio
        //  del presupuesto aterriza aqui y solo aqui. Se mide ANTES de que la
        //  costura les pida prestado, que ese prestamo es deliberado y esta
        //  medido.
        {
            const int costura = ZatiLookAndFeel::kAir + (wideFace ? 0 : layoutAir)
                              + kSeamLabelH + padSeamExtra;
            UiAudit::caraSobra (wideFace ? area.getHeight()
                                         : area.getHeight() - costura - padsNeed,
                                cristalApretado);
        }

        if (wideFace)
        {
            padSeamTop = padCol.getY();
            auto seam = padCol.removeFromTop (ZatiLookAndFeel::kAir + kSeamLabelH + padSeamExtra);
            placeBanks (seam);
            layoutPadGrid (padCol, 4, 4, ZatiLookAndFeel::kPadGap);
        }
        else
        {
            //  Y descontando lo que la fila de efectos deja vacio DENTRO de
            //  su propio rectangulo: la tapa se pinta tres cuartos, asi que
            //  entre la ultima tinta del efecto y `area.getY()` hay cinco px
            //  que el hueco ya tiene y la banda no contaba. Es la correccion
            //  de `ctrlSeamTop` -su comentario la cuenta- aplicada a la
            //  costura que estaba sin ella: sin esto PADS se dibujaba en 462.5
            //  con el hueco visible de 431 a 487, o sea centro 459.
            padSeamTop = area.getY()
                       - ZatiLookAndFeel::aireTapaVertical (fxRowArea.getHeight());

            //  Y LO QUE LE SIGA FALTANDO A LA COSTURA SE LO PRESTAN LOS PADS.
            //
            //  El cristal es la banda que da mientras le quede algo por encima
            //  de su suelo, y en un 360x640 no le queda: la cara esta
            //  sobre-suscrita -lo que se reserva pasa de lo que hay- y quien
            //  absorbe la diferencia es la rejilla, que se lleva el resto. Asi
            //  que los chips se quedaban en 20 px mientras el pad de al lado
            //  tenia 48, ocho por encima de su propio suelo. Ocho pixeles de
            //  pad valen menos que veinte de chip: un pad de 43 sigue siendo un
            //  dedo y un chip de 20 es medio.
            //
            //  Se presta lo que sobra sobre Metrics::hit y ni un pixel mas, que
            //  es la diferencia entre repartir la escasez y mover el problema
            //  de sitio - el error que ya costo 173 rotulos cortados una vez.
            {
                int seamH = ZatiLookAndFeel::kAir + layoutAir + kSeamLabelH + padSeamExtra;
                const int falta = juce::jmax (0, kBankSeamWant - seamH);
                if (falta > 0)
                {
                    const int celda = (area.getHeight() - seamH - 3 * ZatiLookAndFeel::kPadGap) / 4;
                    seamH += juce::jlimit (0, falta, (celda - Metrics::hit) * 4);
                }
                auto seam = area.removeFromTop (seamH);
                placeBanks (seam);
            }
            layoutPadGrid (area, 4, 4, ZatiLookAndFeel::kPadGap);
        }
    }
}

//  Centred, not risen from the bottom. A bottom sheet at 86% buried the pad
//  grid exactly while you were editing a pad — you lost sight of the thing
//  you were adjusting. Centred at 78% x 92% the instrument stays visible
//  behind the scrim and the window reads as temporary.
//  The sheet covers the WHOLE window, not just the safe area.
//
//  Every rectangle below - the card and each control in it - is worked out
//  in MainComponent coordinates from `full`, and then handed to children
//  of the sheet. That only lines up if the sheet's own origin is (0,0):
//  setBounds(full) put it at the system inset instead, so on Android 15
//  the whole card and its contents were displaced downward by the height
//  of the status bar, and sideways by the left inset in landscape. On a
//  desktop, where the insets are zero, it was invisible.
//
//  Covering everything is also the better scrim: a dimmed sheet that stops
//  short of the status bar reads as a panel with a gap behind it.
juce::Rectangle<int> MainComponent::sheetFromBottom (Sheet& s, int desiredH)
{
    const auto full = safeArea();
    //  visual#6: el aire de abajo de la ultima caja; se pide solo si cabe, se deja siempre
    const int aire = Metrics::panelAireY;
    if (s.desplazable || desiredH + aire <= altoTarjeta (full)) desiredH += aire;
    s.setBounds (getLocalBounds());
    //  APAISADO, LA TARJETA PUEDE SER MAS ALTA.
    //
    //  El 78% viene de que la ficha no tape el instrumento que estas
    //  ajustando: en vertical, por debajo de la tarjeta se siguen viendo
    //  los pads, y eso es lo que hace que la ficha se lea como temporal.
    //  Girado no queda nada que proteger - la cara ya esta en dos columnas
    //  y la tarjeta cubre el ancho entero - y en cambio 412 px de alto por
    //  0.78 son 321, que es de donde salian los controles de altura CERO.
    //
    //  Medido en 915x412: con 0.78, la ficha de PASO dejaba un mando de
    //  393x0 - la REJILLA, la ultima de su columna - y con 0.90 cabe.
    const int h = juce::jmin (desiredH, altoTarjeta (full));
    //  LO QUE PIDE Y LO QUE HAY, apuntado. Este `jmin` recorta EN SILENCIO
    //  y lo que falta se lo come lo ultimo que se maqueta: es la causa de
    //  la fila de CADENA, de la REJILLA a 217x0, de las cuatro tapas de
    //  CARCASA a 4 px y de la celda de la linea de tiempo cayendo a 9. Las
    //  nueve reglas ven el sintoma y solo cuando lo que se cae es medible.
    //  Ver UiAudit::tarjeta.
    const int w = anchoTarjeta (full.getWidth());
    //  CON EL BORDE DE ARRIBA QUIETO. Centrada, una pagina mas alta subia
    //  la tarjeta entera y las pestanas con ella: en la feria (J1-J4) la
    //  rejilla de SEC subia unos 150 px tras el primer toque y los toques
    //  siguientes caian en otra pista, y las pestanas de AJUSTES cambiaban
    //  de altura. El techo es el de la tarjeta mas alta posible; lo que
    //  crece o mengua es solo el borde de abajo.
    auto sheet = juce::Rectangle<int> (0, 0, w, h).withCentre (full.getCentre())
                     .withY (full.getCentreY() - altoTarjeta (full) / 2);
    //  Y LO QUE QUEDA VER DEBAJO, apuntado con el rectangulo YA colocado y
    //  no con la formula: el tope de pie se deriva de que asome un pad
    //  entero -y desde `onFuera` esos pads se tocan- asi que quien lo
    //  comprueba tiene que mirar donde acabo la tarjeta, no repetir la
    //  cuenta que la puso. La tarjeta se CENTRA, asi que el hueco de abajo
    //  no es «ventana menos alto».
    if (s.isVisible())
        UiAudit::tarjeta (desiredH, altoTarjeta (full),
                          s.desplazable || s.listaPropia,
                          full.getBottom() - sheet.getBottom(),
                          full.getWidth() > full.getHeight()
                              ? 0 : ZatiLookAndFeel::kStatus + Metrics::hit,
                          sheet, Metrics::margenFichaX, Metrics::margenFichaY,
                          (int) s.getProperties()["capa"]);
    s.sheetBounds = sheet;
    //  Y SI LA TARJETA CAMBIA DE TAMANO, ella y lo que deja al descubierto:
    //  la ficha ocupa la ventana entera y su `setBounds` no se mueve, asi
    //  que nadie mas lo avisa. Lo hacia de rebote el `repaint` de la ficha
    //  entera en cada toque. Medido: 1 OCTAVA en el piano, 14 415 px viejos.
    if (s.isVisible() && ! s.tarjetaPintada.isEmpty() && s.tarjetaPintada != sheet)
        s.repintaTarjeta();
    auto dentro = sheet.reduced (Metrics::margenFichaX, Metrics::margenFichaY);

    //  LA QUE NO SE DESPLAZA, EXACTAMENTE COMO ESTABA. Ver Sheet::hazDesplazable.
    if (! s.desplazable)
        return dentro.withTrimmedBottom (aire);

    //  Y LA QUE SI: la tarjeta sigue midiendo lo que el tope permite -no
    //  tapa la maquina entera- pero el CONTENIDO mide lo que pidio, y lo
    //  que no se ve se alcanza arrastrando. Cuando lo pedido cabe, esto
    //  devuelve el mismo rectangulo de siempre y no cambia nada: el
    //  desplazamiento solo existe en las pantallas donde antes se caian
    //  filas enteras.
    const int pedido = desiredH - 2 * Metrics::margenFichaY;
    const bool sobra = pedido > dentro.getHeight();
    //  La barra solo se lleva su ancho cuando la hay, o cada fila sale
    //  ocho pixeles corta en las pantallas que no la necesitaban. Y es
    //  la de la casa, AL LADO de la vista y no dentro como la de JUCE: el
    //  cuerpo mide lo mismo que medía -la tarjeta menos la barra-.
    //  Ver Sheet::barra.
    auto zonaVista = dentro;
    s.barra.setVisible (sobra);
    if (sobra) s.barra.setBounds (zonaVista.removeFromRight (Sheet::kBarra));
    s.vista.setBounds (zonaVista);
    s.cuerpo.setSize (juce::jmax (40, zonaVista.getWidth()),
                      juce::jmax (zonaVista.getHeight(), pedido));
    s.sincronizaBarra();
    return s.cuerpo.getLocalBounds().withTrimmedBottom (aire);
}

void MainComponent::placeKnobRow (juce::Rectangle<int> row, juce::Slider** ks, int n)
{
    const int w = row.getWidth() / juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        auto cell = (i < n - 1 ? row.removeFromLeft (w) : row);
        //  Y EL RENGLON QUE SE APARTA ES EL ROTULO **MAS SU HUECO**. Se
        //  quitaban 16 -el rotulo pelado- y `bandAbove` dibuja la palabra
        //  a `kKnobNameGap` POR ENCIMA del mando, o sea cuatro px mas
        //  arriba de donde la celda se los reservo: la banda se metia en
        //  el aire de la fila anterior y el hueco que se veia entre una
        //  chapa y el rotulo de debajo era 8 - 4 = 4, no los 8 que pedia
        //  el reparto. Reservando los dos, la banda cae EXACTAMENTE en lo
        //  apartado y el aire entre filas es el que se escribio.
        cell.removeFromTop (ZatiLookAndFeel::kKnobName
                            + ZatiLookAndFeel::kKnobNameGap);
        if (i > 0)     cell.removeFromLeft  (Metrics::halfGap);
        if (i < n - 1) cell.removeFromRight (Metrics::halfGap);
        ks[i]->setBounds (cell);
    }
}

void MainComponent::maquetaPadPick()
{
    //  LA REJILLA DE DIECISEIS PARA ELEGIR PAD. Ver abrePadPicker.
    //
    //  Se maqueta la PRIMERA de las fichas a proposito: es la unica que se
    //  dibuja ENCIMA de otra, asi que sus limites no dependen de los de nadie -
    //  y asi queda claro que no le quita un pixel a la ficha que hay debajo.
    if (padPickAbierto)
    {
        //  Lo que pide, sumado y no probado: dos margenes, la cabecera, el aire,
        //  cuatro filas de tapa con sus tres huecos, el aire y la fila de
        //  bancos: Ficha::cromo + 4*44 + 3*4 + 8 + 40 = 308.
        const int quiere = Ficha::cromo
                           + 4 * Metrics::btn + 3 * Metrics::xs
                           + Metrics::sm + Metrics::hit;
        auto inner = sheetFromBottom (padPickSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        padPickCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                     .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        inner.removeFromTop (Metrics::sm);

        //  LA FILA DE BANCOS SE APARTA PRIMERO, que es la regla de la casa:
        //  cuatro tapas no encogen y las filas de la rejilla si.
        auto bancos = inner.removeFromBottom (Metrics::hit);
        inner.removeFromBottom (Metrics::sm);

        for (auto* b : padPickBtns) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }

        const int filaH = juce::jmax (Metrics::hit,
                                      (inner.getHeight() - 3 * Metrics::xs) / 4);
        for (int r = 0; r < 4; ++r)
        {
            auto row = inner.removeFromTop (filaH);
            const int w = row.getWidth() / 4;
            for (int c = 0; c < 4; ++c)
            {
                //  De abajo arriba, como la cara y como el RACK: el 01 abajo a
                //  la izquierda. Numerar al reves seria un mapa distinto del
                //  mismo instrumento.
                const int i = currentBank * kPadsPerBank + (3 - r) * 4 + c;
                padPickBtns[i]->setVisible (true);
                padPickBtns[i]->setBounds ((c < 3 ? row.removeFromLeft (w) : row)
                                               .reduced (Metrics::aireTapaDensa, 0));
            }
            inner.removeFromTop (Metrics::xs);
        }

        {
            const int w = bancos.getWidth() / kNumBanks;
            for (int b = 0; b < kNumBanks; ++b)
                padPickBankBtns[b]->setBounds ((b < kNumBanks - 1 ? bancos.removeFromLeft (w) : bancos)
                                                 .reduced (Metrics::aireTapaDensa, 0));
        }
    }
}

void MainComponent::maquetaCanalPick()
{
    //  LA REJILLA DE CANALES. Ver canalSheet en la cabecera.
    //
    //  La MISMA cuenta que la de pads, fila de bancos incluida: desde que hay
    //  treinta y dos canales la rejilla enseña dieciseis y los otros dieciseis
    //  se alcanzan con un chip, exactamente como los pads llegan a sesenta y
    //  cuatro con A B C D. Dieciseis en fila ya estan medidos y no caben -26 px
    //  en 280- y treinta y dos menos, asi que la rejilla no crece: crece el
    //  numero de bancos: Ficha::cromo + 4*44 + 3*4 + 8 + 40 = 308.
    if (canalPickAbierto)
    {
        const int quiere = Ficha::cromo
                           + 4 * Metrics::btn + 3 * Metrics::xs
                           + Metrics::sm + Metrics::hit;
        auto inner = sheetFromBottom (canalSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        canalCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                   .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        inner.removeFromTop (Metrics::sm);

        //  LA FILA DE BANCOS SE APARTA PRIMERO, que es la regla de la casa: los
        //  chips no encogen y las filas de la rejilla si.
        auto bancos = inner.removeFromBottom (Metrics::hit);
        inner.removeFromBottom (Metrics::sm);

        //  LAS DOS MITADES -apagar Y vaciar-, que es lo que tuvo a SEGUIR
        //  visible y de 0x0 desde el primer dia. Con treinta y dos tapas en
        //  dieciseis celdas, sin esto dieciseis se quedan VISIBLES y con las
        //  coordenadas de la pasada anterior: CERO, RESIDUO y solapes.
        for (auto* b : canalBtns) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }

        const int filaH = juce::jmax (Metrics::hit,
                                      (inner.getHeight() - 3 * Metrics::xs) / 4);
        for (int r = 0; r < 4; ++r)
        {
            auto row = inner.removeFromTop (filaH);
            const int w = row.getWidth() / 4;
            for (int c = 0; c < 4; ++c)
            {
                //  De abajo arriba, como la cara, el RACK y la rejilla de pads.
                const int i = canalBanco * kCanalesPorBanco + (3 - r) * 4 + c;
                canalBtns[i]->setVisible (true);
                canalBtns[i]->setBounds ((c < 3 ? row.removeFromLeft (w) : row)
                                             .reduced (Metrics::aireTapaDensa, 0));
            }
            inner.removeFromTop (Metrics::xs);
        }

        {
            //  Y SIN CANAL COMPARTE EL RENGLON DE LOS BANCOS, que es el unico
            //  sitio donde no cuesta un pixel: la rejilla es de cuatro por
            //  cuatro y esta medida, y una quinta fila se la quitaria a las
            //  celdas -que son lo que se toca- en las dos pantallas cortas.
            //
            //  La mitad para ella y la otra para los bancos: no es un banco mas
            //  -pasear por bancos es MIRAR y esto TOCA- pero si es la otra cosa
            //  que se hace en esta rejilla sin ser una celda.
            canalNingunoBtn.setVisible (true);
            canalNingunoBtn.setBounds (Lang::takeEnd (bancos, bancos.getWidth() / 2)
                                         .reduced (Metrics::aireTapaDensa, 0));
            const int w = bancos.getWidth() / kNumCanalBancos;
            for (int b = 0; b < kNumCanalBancos; ++b)
                canalBankBtns[b]->setBounds ((b < kNumCanalBancos - 1 ? bancos.removeFromLeft (w) : bancos)
                                               .reduced (Metrics::aireTapaDensa, 0));
        }
    }
}

void MainComponent::maquetaMidi()
{
    // ------------------------------------------------------------------
    //  LA FICHA MIDI: dos verbos y un renglon que dice lo que paso.
    //
    //  Pequeña a proposito. Lo que hay que decidir aqui es de que patron y de
    //  que pad sale el fichero, y eso no se elige: sale del que estas editando.
    //  Una ficha con selectores seria pedir dos veces lo que la ficha del
    //  secuenciador ya tiene puesto.
    // ------------------------------------------------------------------
    if (midiSheet.isVisible())
    {
        auto inner = sheetFromBottom (midiSheet,
                                      Ficha::cromo
                                        + kRenglonesAyudaMidi * Metrics::bandaSubtitulo + Metrics::sm
                                        + Metrics::hit + Metrics::sm + Metrics::bandaSubtitulo);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        midiCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                     .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        midiTitleArea = centraEnRenglon (titleRow.reduced (Metrics::lg, 0)
                                             .withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        //  El renglon de ayuda, que dice la convencion: sin el, «do central» y
        //  «una semicorchea por paso» son dos cosas que hay que adivinar
        //  probando, y probando se pierde el patron que tenias escrito.
        midiAyudaArea = inner.removeFromTop (kRenglonesAyudaMidi * Metrics::bandaSubtitulo)
                            .reduced (Metrics::lg, 0);
        inner.removeFromTop (Metrics::sm);

        {
            auto fila = inner.removeFromTop (Metrics::hit);
            midiPanel = fila.reduced (Metrics::md, 0);
            juce::TextButton* pb[2] = { &midiExportBtn, &midiImportBtn };
            layoutModuleBar (fila.reduced (Metrics::lg, 0), pb, 0, 2);
        }
        inner.removeFromTop (Metrics::sm);
        //  Y EL PARTE, en su propia banda y publicada por el maquetado: es la
        //  tercera vez que esta casa paga que el pintor se invente una banda.
        midiParteArea = inner.removeFromTop (Metrics::bandaSubtitulo)
                            .reduced (Metrics::lg, 0);
    }
    else
    {
        midiCloseButton.setBounds ({});
        midiExportBtn.setBounds ({});
        midiImportBtn.setBounds ({});
        midiTitleArea = midiAyudaArea = midiParteArea = midiPanel = {};
    }
}

void MainComponent::maquetaRanura()
{
    //  EL MENU DE UNA RANURA. Ver abreMenuRanura.
    //
    //  Tambien de las que se dibujan ENCIMA, asi que va aqui arriba con la
    //  rejilla de pads y por lo mismo: sus limites no dependen de los de nadie
    //  y no le quita un pixel a lo que hay debajo.
    if (ranuraEditada >= 0)
    {
        const bool conVaciar = ranuraVaciarBtn.isVisible();

        //  LAS COLUMNAS SE PIDEN, como las filas. Ver `menuRanuraColumnas`:
        //  `cols` estaba clavado en 3 debajo de un comentario que prometia que
        //  «el numero de columnas y el de filas salen de la TABLA», y solo lo
        //  cumplia la mitad. Con once tipos daba lo mismo -tres columnas y
        //  cuatro filas en las siete pantallas-; con veintiuno son siete filas
        //  y apaisado no caben.
        //
        //  Se pregunta con el tope de tarjeta de esta ventana y con el ancho
        //  que va a tener dentro, que son exactamente los dos numeros con los
        //  que `sheetFromBottom` decide. Escribirlos aqui a ojo seria la misma
        //  regla en dos sitios.
        const auto zona = safeArea();
        const int topeAlto = altoTarjeta (zona);
        const int anchoDentro = anchoTarjeta (zona.getWidth()) - 2 * Metrics::margenFichaX;
        //  CUATRO COLUMNAS PEDIDAS: cada fila es una familia de efectos. Ver
        //  `MainComponent::ordenFx` y `menuRanuraColumnas`.
        const int cols  = menuRanuraColumnas (kNumFx, topeAlto, anchoDentro, conVaciar,
                                              kFxPorTipo);
        const int filas = (kNumFx + cols - 1) / cols;
        //  LOS ROTULOS DE FAMILIA, y solo si cada fila ES una familia.
        //
        //  El reparto por familias existe desde que `ordenFx` puso los treinta
        //  en seis grupos de cinco, pero los nombres vivian en un comentario
        //  del codigo. Ahora salen a la ficha — «organiza el pop-up de efectos
        //  por categorias o secciones como esta el de los instrumentos» — y
        //  ni una tapa cambia de sitio: el rotulo se mete ENTRE filas, no
        //  reordena la rejilla, que es lo que hace que se pueda aprender donde
        //  esta cada efecto.
        //
        //  Y con la condicion, que es la parte honesta: si la pantalla no da
        //  para cinco columnas, `menuRanuraColumnas` cae a otra cuenta y una
        //  familia deja de ser una fila. Un rotulo encima de una fila que no
        //  es su familia miente, asi que ahi no se pinta ninguno.
        //  siglas#: Y YA NO SE PINTAN CINCO POR FILA, que ahi solo cabian siglas de tres letras: siempre
        //  familias a un lado y los efectos de la elegida al otro, con su nombre entero.
        const bool conFamilias = false;
        //  analogico#: si las familias no caben como filas, dos columnas -familias y efectos de la elegida- y no
        //  una rejilla de treinta y tres sin rotulos que ademas se sale de la tarjeta (280x653 pedia 648 de 541).
        ranuraNavegador = ! conFamilias;
        const int navFilas = navegadorFilas (kFxCategorias, kFxPorTipo, topeAlto, conVaciar);
        const int quiere = ranuraNavegador ? menuRanuraPide (navFilas, conVaciar, Metrics::hit, 0)
                                           : menuRanuraPide (filas, conVaciar, Metrics::btn,
                                                             conFamilias ? filas : 0);
        auto inner = sheetFromBottom (ranuraSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        ranuraCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                    .withSizeKeepingCentre (Metrics::hit, Metrics::hit));

        //  LA PUERTA A LOS PRESETS, y en este renglon porque es el unico sitio
        //  de este camino donde sobra ancho: la fila del rack esta llena y
        //  medida -el fader se queda en 119 px a 280x653- y otra tapa de
        //  cuarenta la dejaria en 79.
        //
        //  Solo con un tipo PUESTO: sobre una ranura vacia no hay presets que
        //  elegir, que es la misma regla que ya tiene VACIAR ahi abajo. Y con
        //  la escalera del renglon, igual que VOLVER en la ficha del
        //  instrumento: si no cabe con el titulo, no se esconde -se queda
        //  fuera y el titulo manda-, porque un menu sin titulo no dice de que
        //  ranura es.
        {
            const int puestoR = conVaciar ? enRanura (ranuraEditada) : kSlotVacia;
            const auto fPre = ZatiLookAndFeel::letraDeTapa (
                                  ZatiLookAndFeel::capaDe (juce::Rectangle<float> (
                                      0.0f, 0.0f, (float) Metrics::hit, (float) Metrics::hit))
                                  .getHeight());
            const int pidePre = juce::jmax (Metrics::hit,
                                  (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                    (fPre, ranuraPresetsBtn.getButtonText())) + 2 * Metrics::margenTapa);
            const auto fTitR = ZatiColours::labelFont (Metrics::fLabel);
            const int pideTitR = (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                   (fTitR, T ("PRESETS"))) + 2 * Metrics::lg;
            const bool cabePre = puestoR >= 0
                                   && titleRow.getWidth() >= Metrics::xs + pidePre + pideTitR;
            ranuraPresetsBtn.setVisible (cabePre);
            if (cabePre)
            {
                Lang::takeEnd (titleRow, Metrics::xs);
                ranuraPresetsBtn.setBounds (Lang::takeEnd (titleRow, pidePre)
                                              .withSizeKeepingCentre (pidePre, Metrics::hit));
            }
            else
            {
                ranuraPresetsBtn.setBounds ({});
            }
        }
        //  El titulo se queda con lo que sobra del renglon, y lo PUBLICA para
        //  que el pintor no vuelva a calcularlo: una banda deducida dos veces
        //  son dos bandas.
        ranuraTituloBanda = centraEnRenglon (titleRow.withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        //  VACIAR SE APARTA PRIMERO, que es la regla de la casa: una fila de
        //  tapas no encoge y las filas de la rejilla si.
        if (conVaciar)
        {
            ranuraVaciarBtn.setBounds (inner.removeFromBottom (Metrics::btn));
            inner.removeFromBottom (Metrics::sm);
        }
        else
        {
            ranuraVaciarBtn.setBounds ({});
        }

        //  Las bandas se apartan del alto disponible ANTES de repartir las
        //  filas: si no, `filaH` cree que tiene todo el hueco y la ultima fila
        //  se sale por abajo.
        const int altoBandas = conFamilias ? filas * (Metrics::bandaTitulo + Metrics::xs) : 0;
        const int filaH = juce::jmax (Metrics::hit,
                                      (inner.getHeight() - altoBandas
                                         - (filas - 1) * Metrics::xs) / filas);
        //  VACIAS POR DEFECTO, no con los limites de la ultima vez: una banda
        //  que sobrevive a un cambio de pantalla se pinta encima de la rejilla,
        //  que es el mismo fallo que ya costo el titulo de la ficha del
        //  instrumento.
        for (auto& rr : ranuraCatArea) rr = {};
        for (int i = 0; i < ranuraFamBtns.size(); ++i)
            if (auto* b = ranuraFamBtns[i]) { b->setVisible (ranuraNavegador); if (! ranuraNavegador) b->setBounds ({}); }
        if (! ranuraNavegador)
            for (auto* v : ranuraMinis) { v->setVisible (false); v->setBounds ({}); }
        for (auto* b : ranuraBtns) if (b != nullptr) b->setVisible (true);
        if (ranuraNavegador)
        {
            //  Las familias en `famCols` sub-columnas y los efectos de la elegida en `efCols`, todas de `navFilas` filas.
            const int famCols = (kFxCategorias + navFilas - 1) / navFilas;
            const int efCols  = (kFxPorTipo + navFilas - 1) / navFilas;
            //  Cada lado pide lo que mide su rotulo mas largo -de TODAS las familias, para que la columna
            //  no baile al cambiar- y lo que sobra o falta se reparte a prorrata.
            auto masAncho = [] (const juce::OwnedArray<Boton>& bs)
            { int m = Metrics::hit; for (auto* b : bs) if (b != nullptr) m = juce::jmax (m, ZatiLookAndFeel::anchoJusto (*b, Metrics::hit)); return m + 2 * Metrics::aireTapaDensa; };
            const int pideF = masAncho (ranuraFamBtns) * famCols, pideE = masAncho (ranuraBtns) * efCols;
            const int hay = inner.getWidth() - Metrics::sm;
            auto colF = Lang::takeStart (inner, juce::jlimit (Metrics::hit, hay - Metrics::hit,
                                                              pideF + pideE <= hay ? pideF : hay * pideF / juce::jmax (1, pideF + pideE)));
            Lang::takeStart (inner, Metrics::sm);
            //  menu#justo: la celda es la columna, y la tapa dentro mide su rotulo y su aire, pegada al principio.
            auto celda = [&] (juce::Rectangle<int> caja, int i, int nCols)
            {
                const int c = i / navFilas, f = i % navFilas;
                const int w = caja.getWidth() / juce::jmax (1, nCols);
                const int x = Lang::isRightToLeft (Lang::current()) ? caja.getRight() - (c + 1) * w : caja.getX() + c * w;
                return juce::Rectangle<int> (x, caja.getY() + f * (Metrics::hit + Metrics::xs), w, Metrics::hit).reduced (Metrics::aireTapaDensa, 0);
            };
            auto justa = [] (juce::Rectangle<int> cel, const juce::TextButton& b)
            { return Lang::takeStart (cel, juce::jmin (cel.getWidth(), ZatiLookAndFeel::anchoJusto (b, Metrics::hit))); };
            for (int i = 0; i < ranuraFamBtns.size(); ++i)
                if (auto* b = ranuraFamBtns[i]) b->setBounds (justa (celda (colF, i, famCols), *b));
            const int desde = ranuraFamilia * kFxPorTipo;
            for (int i = 0; i < ranuraBtns.size(); ++i)
            {
                auto* b = ranuraBtns[i];
                if (b == nullptr) continue;
                const bool suya = i >= desde && i < desde + kFxPorTipo;
                b->setVisible (suya);
                b->setBounds (suya ? justa (celda (inner, i - desde, efCols), *b) : juce::Rectangle<int>());
            }
            //  Y EL RESTO DEL RENGLON, EL DIBUJO DE LO QUE HACE: todos al mismo ancho, el que deja el nombre mas largo.
            int nombre = 0;
            for (int i = 0; i < kFxPorTipo; ++i)
                if (auto* b = ranuraBtns[desde + i]) nombre = juce::jmax (nombre, b->getWidth());
            for (int i = 0; i < ranuraMinis.size(); ++i)
            {
                auto cel = celda (inner, i, efCols);
                Lang::takeStart (cel, nombre + Metrics::sm);
                const bool cabe = desde + i < ranuraBtns.size() && cel.getWidth() >= Metrics::hit;
                ranuraMinis[i]->setVisible (cabe);
                ranuraMinis[i]->setBounds (cabe ? cel : juce::Rectangle<int>());
            }
        }
        for (int r = 0; r < (ranuraNavegador ? 0 : filas); ++r)
        {
            if (conFamilias && r < (int) ranuraCatArea.size())
            {
                ranuraCatArea[(size_t) r] = inner.removeFromTop (Metrics::bandaTitulo);
                inner.removeFromTop (Metrics::xs);
            }
            auto row = inner.removeFromTop (filaH);
            const int w = row.getWidth() / cols;
            for (int c = 0; c < cols; ++c)
            {
                const int f = r * cols + c;
                if (f >= ranuraBtns.size()) break;
                //  Una fila incompleta reparte sus celdas al ANCHO DE COLUMNA
                //  y no se reparte lo que queda entre las que hay: una celda
                //  del doble de ancho que sus hermanas se lee como otra cosa,
                //  no como la ultima de la lista.
                const bool ultima = (f == ranuraBtns.size() - 1) || (c == cols - 1);
                //  menu#justo: la celda sigue siendo la columna (el sitio de cada efecto no se mueve), y la tapa dentro mide su
                //  rotulo y su aire, pegada a la izquierda, en vez de estirarse a la columna.
                auto cel = (ultima && c == cols - 1 ? row : row.removeFromLeft (w)).reduced (Metrics::aireTapaDensa, 0);
                ranuraBtns[f]->setBounds (cel.withWidth (juce::jmin (cel.getWidth(),
                                                                     ZatiLookAndFeel::anchoJusto (*ranuraBtns[f], cel.getHeight()))));
                if (f == ranuraBtns.size() - 1) break;
            }
            inner.removeFromTop (Metrics::xs);
        }
    }
}

void MainComponent::maquetaPreset()
{
    //  LA FICHA DE PRESETS DE UN EFECTO. Ver abreMenuPresets.
    //
    //  Misma maquinaria que el menu de ranura y no una nueva: `sheetFromBottom`
    //  para la tarjeta y su tope, y `menuRanuraColumnas` para repartir las
    //  celdas. Lo unico que cambia es CUANTAS son —seis de fabrica mas los
    //  tuyos, contra veintitres tipos— y que la fila de abajo no es VACIAR sino
    //  la caja del nombre con GUARDAR.
    if (presetEditado >= 0)
    {
        const int celdas = juce::jmax (1, FxPresets::kPresets + presetTuyosVistos.size());

        const auto zonaP = safeArea();
        const int topeAltoP = altoTarjeta (zonaP);
        const int anchoDentroP = anchoTarjeta (zonaP.getWidth()) - 2 * Metrics::margenFichaX;
        //  LA CELDA DE UN PRESET SON DOS RENGLONES: el nombre y su curva.
        //
        //  Y el alto de la curva es `Metrics::btn` y no un numero nuevo: es el
        //  renglon de esta casa, el mismo que ocupa el nombre encima, y por
        //  debajo del dedo minimo una curva deja de ser una curva y es una
        //  raya. Lo que crece son las celdas, asi que `menuRanuraColumnas`
        //  tiene que preguntar con ESE alto o contestaria que caben el doble de
        //  filas de las que caben — y lo que no cabe en esta ficha no se
        //  alcanza arrastrando, porque no se desplaza.
        const int altoCeldaP = Metrics::btn + Metrics::btn;
        const int colsP  = menuRanuraColumnas (celdas, topeAltoP, anchoDentroP, true, 0, altoCeldaP);
        const int filasP = (celdas + colsP - 1) / colsP;
        auto innerP = sheetFromBottom (presetSheet, menuRanuraPide (filasP, true, altoCeldaP));

        auto titleRowP = innerP.removeFromTop (Metrics::hit);
        presetCloseBtn.setBounds (Lang::takeEnd (titleRowP, Metrics::hit)
                                    .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        presetTituloBanda = centraEnRenglon (titleRowP.withHeight (Metrics::bandaTitulo));
        innerP.removeFromTop (Metrics::sm);

        //  LA FILA DE GUARDAR SE APARTA PRIMERO, que es la regla de la casa:
        //  una fila de tapas no encoge y las filas de la rejilla si.
        {
            auto filaG = innerP.removeFromBottom (Metrics::btn);
            innerP.removeFromBottom (Metrics::sm);
            const auto fG = ZatiLookAndFeel::letraDeTapa (
                                ZatiLookAndFeel::capaDe (juce::Rectangle<float> (
                                    0.0f, 0.0f, (float) Metrics::btn, (float) Metrics::btn))
                                .getHeight());
            const int pideG = juce::jmax (Metrics::hit,
                                (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                  (fG, presetGuardarBtn.getButtonText())) + 2 * Metrics::margenTapa);
            presetGuardarBtn.setBounds (Lang::takeEnd (filaG, pideG));
            Lang::takeEnd (filaG, Metrics::xs);
            presetNombreBox.setBounds (filaG);
        }

        const int filaHP = juce::jmax (altoCeldaP,
                                       (innerP.getHeight() - (filasP - 1) * Metrics::xs) / filasP);
        for (int r = 0; r < filasP; ++r)
        {
            auto row = innerP.removeFromTop (filaHP);
            const int w = row.getWidth() / colsP;
            for (int c = 0; c < colsP; ++c)
            {
                const int i = r * colsP + c;
                if (i >= celdas) break;
                //  Una fila incompleta reparte sus celdas al ANCHO DE COLUMNA y
                //  no se reparte lo que queda entre las que hay, igual que el
                //  menu de ranura y por lo mismo.
                const bool ultima = (i == celdas - 1) || (c == colsP - 1);
                auto celda = (ultima && c == colsP - 1 ? row : row.removeFromLeft (w))
                               .reduced (Metrics::aireTapaDensa, 0);

                //  LA TAPA SE QUEDA LA CELDA ENTERA y la curva se dibuja en su
                //  mitad de abajo, encima. No son dos objetivos: `FxMini` no
                //  intercepta el raton, asi que el dedo que cae sobre la curva
                //  cae en la tapa. Partir la celda en dos controles dejaria la
                //  mitad de cada celda sin gesto, que es la mitad que la
                //  persona apunta cuando lo que mira es el dibujo.
                const int alto = juce::jmin (Metrics::btn, celda.getHeight() / 2);
                presetBtns[i]->setBounds (celda);
                //  Y DONDE CAE LA CURVA LO DICE `reparteTapa` Y NO ESTA FUNCION.
                //
                //  Es la banda que el rotulo NO se queda, medida sobre la CAPA
                //  -que no es el componente: la capa va `kCapLift` por encima y
                //  baja al pulsarla-. Restarla aqui a mano pondria el dibujo
                //  donde el rotulo se centra, que es como se solapan dos cosas
                //  que cada una cree que tiene sitio.
                presetBtns[i]->getProperties().set ("cola", alto);
                if (auto* v = (i < presetCurvas.size() ? presetCurvas[i] : nullptr))
                {
                    const auto rep = ZatiLookAndFeel::reparteTapa (*presetBtns[i]);
                    v->setBounds (v->tipo() < 0 || rep.cola.isEmpty()
                                    ? juce::Rectangle<int>()
                                    : rep.cola.translated (presetBtns[i]->getX(),
                                                           presetBtns[i]->getY())
                                              .reduced (Metrics::margenPlato,
                                                        Metrics::margenPlato / 2));
                }
                if (i == celdas - 1) break;
            }
            innerP.removeFromTop (Metrics::xs);
        }
    }
}

void MainComponent::maquetaCanal()
{
    //  LA FICHA DEL NOMBRE DE UNA TIRA. Ver abreCanalNombre.
    //
    //  Cabecera, la fila del nombre con GUARDAR, la rejilla de iconos (o el
    //  lienzo, que ocupa lo mismo) y la fila de NUMERO y DIBUJAR. Las dos filas
    //  de tapas se apartan primero y la del medio se queda lo que sobra.
    if (canEditado >= 0)
    {
        //  CUANTAS POR FILA: seis, que es la rejilla pedida -«reducidos»-,
        //  si la celda llega al dedo y las cuatro filas caben de alto. Si no
        //  caben -apaisado- ocho o doce, menos filas; y si seis no llegan al
        //  dedo de ancho -280-, cuatro. Ancho primero: una celda por debajo de
        //  `Metrics::hit` no es una celda.
        const auto zonaC = safeArea();
        const int anchoDentro = anchoTarjeta (zonaC.getWidth()) - 2 * Metrics::margenFichaX;
        const int topeAlto = altoTarjeta (zonaC);
        auto pidePara = [] (int f)
        {
            return Ficha::cromo + Metrics::hit + Metrics::sm + Metrics::btn + Metrics::sm
                   + f * Metrics::hit + (f - 1) * Metrics::xs + Metrics::sm + Metrics::btn;
        };
        int cols = 0;
        for (int k : { 6, 8, 12, 4 })
        {
            if (anchoDentro / k < Metrics::hit + 2 * Metrics::aireTapaDensa) continue;
            if (cols == 0 || k > cols) cols = k;      // la mas ancha que llega al dedo, por si nada cabe
            if (pidePara ((Sintes::kFamilias + k - 1) / k) <= topeAlto) { cols = k; break; }
        }
        cols = juce::jmax (4, cols);
        const int filas = (Sintes::kFamilias + cols - 1) / cols;
        const int quiere = pidePara (filas);
        auto inner = sheetFromBottom (canNomSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        canNomCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                    .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        canNomTituloBanda = centraEnRenglon (titleRow.withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        {
            auto filaN = inner.removeFromTop (Metrics::btn);
            inner.removeFromTop (Metrics::sm);
            const auto fG = ZatiLookAndFeel::letraDeTapa (
                                ZatiLookAndFeel::capaDe (juce::Rectangle<float> (
                                    0.0f, 0.0f, (float) Metrics::btn, (float) Metrics::btn))
                                .getHeight());
            const int pideG = juce::jmax (Metrics::hit,
                                (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                  (fG, canNomGuardarBtn.getButtonText())) + 2 * Metrics::margenTapa);
            canNomGuardarBtn.setBounds (Lang::takeEnd (filaN, pideG));
            Lang::takeEnd (filaN, Metrics::xs);
            canNomBox.setBounds (filaN);
        }

        {
            auto filaB = inner.removeFromBottom (Metrics::btn);
            inner.removeFromBottom (Metrics::sm);
            auto& izq = canDibujando ? (juce::Button&) canBorrarBtn : (juce::Button&) canNumeroBtn;
            auto& der = canDibujando ? (juce::Button&) canUsarBtn   : (juce::Button&) canDibujarBtn;
            const int w = (filaB.getWidth() - Metrics::xs) / 2;
            izq.setBounds (Lang::takeStart (filaB, w));
            Lang::takeStart (filaB, Metrics::xs);
            der.setBounds (filaB);
        }

        if (canDibujando)
        {
            const int lado = juce::jmin (inner.getWidth(), inner.getHeight());
            canLienzo.setBounds (inner.withSizeKeepingCentre (lado, lado));
        }
        else
        {
            const int filaH = juce::jmax (Metrics::hit,
                                          (inner.getHeight() - (filas - 1) * Metrics::xs) / filas);
            for (int r = 0; r < filas; ++r)
            {
                auto row = inner.removeFromTop (filaH);
                const int w = row.getWidth() / cols;
                for (int c = 0; c < cols && r * cols + c < canIconoBtns.size(); ++c)
                    if (auto* b = canIconoBtns[r * cols + c])
                        b->setBounds ((c == cols - 1 ? row : Lang::takeStart (row, w))
                                        .reduced (Metrics::aireTapaDensa, 0));
                inner.removeFromTop (Metrics::xs);
            }
        }
    }
}

void MainComponent::maquetaEqBanda()
{
    //  LA FICHA DE UNA BANDA DEL EQ. Pide: dos margenes, la cabecera, el aire,
    //  las filas de chips de TIPO y el mando Q con su lectura.
    if (eqBandaSheet.isVisible())
    {
        //  Las dos filas y su reparto son UN dato y no dos: el presupuesto
        //  decia «dos filas» y la colocacion partia 3 + 2 doce lineas mas
        //  abajo, unidos por un comentario. Si alguna vez son tres tipos mas,
        //  esto para la compilacion en vez de pedir una fila de menos.
        constexpr int filasTipo = 2, tiposArriba = 3, tiposAbajo = 2;
        static_assert (tiposArriba + tiposAbajo == Eq5::kNumTipos,
                       "los tipos de banda del EQ no caben en las filas que se piden");
        const int quiere = Ficha::cromo
                           + filasTipo * Metrics::btn + Metrics::xs
                           + Metrics::sm + ZatiLookAndFeel::kKnobRow;
        auto inner = sheetFromBottom (eqBandaSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        eqBandaCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                     .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        eqBandaTituloBanda = centraEnRenglon (titleRow.withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        //  El mando SE APARTA PRIMERO por la regla de siempre: los chips son
        //  una fila de tapas y no encogen, el mando tiene suelo y se lleva lo
        //  que quede.
        auto qRow = inner.removeFromBottom (juce::jmin (ZatiLookAndFeel::kKnobRow, inner.getHeight() / 2));
        inner.removeFromBottom (Metrics::sm);
        //  El nombre ANCHO se pinta `kKnobNameGap` POR ENCIMA del mando, asi
        //  que su sitio sale de la fila y no del aire de arriba: sin esto caia
        //  a 2 px de PASO ALTO y PASO BAJO (foto 393x851). Es la misma cuenta
        //  que la celda de mandos de la ficha del pad, unas lineas mas abajo.
        qRow.removeFromTop (ZatiLookAndFeel::kKnobName + ZatiLookAndFeel::kKnobNameGap);
        eqQKnob.setBounds (qRow.withSizeKeepingCentre (juce::jmin (qRow.getWidth(), 120),
                                                       qRow.getHeight()));

        //  POR EL TEXTO y no a quintos: «PASO BAJO» pide el doble que
        //  «CAMPANA». `layoutModuleBar` es quien ya sabe repartir asi, y quien
        //  sube el suelo al dedo cuando cabe.
        //  En dos filas siempre: cinco tapas en una sola le tocan 45 px en
        //  280x653 y «PASO ALTO» pide mas. Tres arriba y dos abajo.
        juce::TextButton* arriba[tiposArriba] = { eqTipoBtns[0], eqTipoBtns[1], eqTipoBtns[2] };
        juce::TextButton* abajo [tiposAbajo]  = { eqTipoBtns[3], eqTipoBtns[4] };
        layoutModuleBar (inner.removeFromTop (Metrics::btn + Metrics::xs), arriba, Metrics::xs, tiposArriba);
        layoutModuleBar (inner.removeFromTop (Metrics::btn), abajo, 0, tiposAbajo);
    }
    else if (! eqBandaSheet.sheetBounds.isEmpty())
    {
        eqBandaSheet.sheetBounds = {};
    }
}

void MainComponent::maquetaMandos()
{
    //  LA FICHA DE MANDOS (tanda 32). Pide: la cabecera, la fila MANDO 1-3,
    //  su renglon de ayuda, hasta tres filas de cuatro mandos, y -si el tipo
    //  engancha- la fila de divisiones y la tapa de PRESETS.
    //
    //  EN FILAS DE CUATRO, que es lo que cabe a 280 de ancho con el dedo: doce
    //  mandos son tres filas y ninguna ficha de la app pide mas. Cada fila por
    //  `placeKnobRow`, la misma que colocan el pad y el instrumento.
    if (mandosSheet.isVisible())
    {
        constexpr int porFila = 4;
        const int n     = juce::jmin (mandosFichaDestino.size(), mandosFicha.size());
        const int filas = juce::jmax (1, (n + porFila - 1) / porFila);
        const bool sync = ! mandosSyncBtns.isEmpty() && mandosSyncBtns[0]->isVisible();
        const bool pres = mandosPresetsBtn.isVisible();
        juce::TextButton* chips[(int) std::size (AudioEngine::kFigurasSync)];
        const int nc = juce::jmin ((int) std::size (chips), mandosSyncBtns.size());
        for (int i = 0; i < nc; ++i) chips[i] = mandosSyncBtns[i];
        //  SQUEEZE: las siete figuras no caben en una fila a 280 px; entonces dos, 4 + 3.
        const auto cabeSync = [&] (int w) { return filaSinApretar (w, chips, nc); };
        const bool syncDos = sync && ! cabeSync (mandosSheet.getWidth() - 2 * Metrics::margenFichaX);
        const int quiere = Ficha::cromo
                           + Metrics::btn + Metrics::xs + Metrics::bandaSubtitulo + Metrics::sm
                           + filas * ZatiLookAndFeel::kKnobRow + (filas - 1) * Metrics::xs
                           + (sync ? Metrics::sm + Metrics::btn : 0)
                           + (syncDos ? Metrics::xs + Metrics::btn : 0)
                           + (pres ? Metrics::sm + Metrics::btn : 0);
        auto inner = sheetFromBottom (mandosSheet, quiere);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        mandosCloseBtn.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                    .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        mandosTituloBanda = centraEnRenglon (titleRow.withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        juce::TextButton* para[3] = { mandosParaBtns[0], mandosParaBtns[1], mandosParaBtns[2] };
        layoutModuleBar (inner.removeFromTop (Metrics::btn), para, 0, 3);
        inner.removeFromTop (Metrics::xs);
        //  Es una banda de AYUDA y mide lo que el contrato le da a una:
        //  `bandaSubtitulo`. Con `bandaTitulo` median 16 px contra 14, y
        //  expo.py lo canto en las nueve pantallas y los cuatro idiomas.
        mandosAyudaBanda = inner.removeFromTop (Metrics::bandaSubtitulo);
        inner.removeFromTop (Metrics::sm);

        //  Las tapas SE APARTAN PRIMERO, por la regla de siempre: una fila de
        //  tapas no encoge y los mandos se llevan lo que quede.
        if (pres)
        {
            mandosPresetsBtn.setBounds (inner.removeFromBottom (Metrics::btn));
            inner.removeFromBottom (Metrics::sm);
        }
        else mandosPresetsBtn.setBounds ({});
        if (sync)
        {
            if (cabeSync (inner.getWidth()))
                layoutModuleBar (inner.removeFromBottom (Metrics::btn), chips, 0, nc);
            else
            {
                const int arriba = (nc + 1) / 2;
                auto f2 = inner.removeFromBottom (Metrics::btn);
                inner.removeFromBottom (Metrics::xs);
                layoutModuleBar (inner.removeFromBottom (Metrics::btn), chips, 0, arriba);
                layoutModuleBar (f2, chips + arriba, 0, nc - arriba);
            }
            inner.removeFromBottom (Metrics::sm);
        }
        else for (auto* b : mandosSyncBtns) b->setBounds ({});

        //  CON `xs` ENTRE FILAS: pegadas median 20 px de mando a mando -el
        //  aire que placeKnobRow deja dentro de la celda- y expo.py lo canto
        //  fuera de la escala en las nueve pantallas, 36 huecos. Con `sm`
        //  salian 28, fuera tambien. Las filas son UN grupo -los mandos del
        //  mismo efecto- y dentro de un grupo el aire es `xs`: 24, en escala.
        const int filaH = juce::jmin (ZatiLookAndFeel::kKnobRow,
                                      (inner.getHeight() - (filas - 1) * Metrics::xs) / filas);
        for (int f = 0; f < filas; ++f)
        {
            if (f > 0) inner.removeFromTop (Metrics::xs);
            auto fila = inner.removeFromTop (filaH);
            const int enFila = juce::jmin (porFila, n - f * porFila);
            if (enFila <= 0) break;
            //  LA ULTIMA FILA, CORTA, NO SE ESTIRA: sus mandos caen bajo los de
            //  arriba, del ancho de un cuarto, que es lo que hace de las filas
            //  una rejilla y no tres repartos distintos.
            auto usada = Lang::takeStart (fila, fila.getWidth() * enFila / porFila);
            juce::Slider* ks[porFila] = {};
            for (int i = 0; i < enFila; ++i) ks[i] = mandosFicha[f * porFila + i];
            placeKnobRow (usada, ks, enFila);
        }
        for (int i = n; i < mandosFicha.size(); ++i) mandosFicha[i]->setBounds ({});
    }
    else if (! mandosSheet.sheetBounds.isEmpty())
    {
        mandosSheet.sheetBounds = {};
    }
}

void MainComponent::maquetaPad (juce::Rectangle<int> full)
{
    // PADS sheet, dos paginas. Ver PadPage en la cabecera: SONIDO es lo que
    // suena el pad y EL PAD es lo que el pad es. Cada pagina pide la altura que
    // va a usar, asi que la ficha encoge cuando lo de dentro ocupa menos - la
    // de EL PAD no arrastra el hueco de la onda, que no lleva.
    {
        constexpr int secH = Metrics::bandaSubtitulo;
        //  644 y 418 salen de sumar lo que lleva cada pagina, no de probar:
        //  ver el desglose de cada bloque mas abajo.
        const int sheetInnerW = anchoTarjetaInterior (full.getWidth());
        //  Lo que pide cada pagina, sumado y no probado:
        //  SONIDO  = titulo+pestanas+margenes (116) + secH + 3*kKnobRow (94)
        //            + 2*sm de aire entre filas + sm+panelAireY + 56 + 8
        //  RECORTE = 116 + secH + 34+4+34+8 + hit + 8 + 180 de onda
        //  EL PAD  = 116 + 3*secH + 2*kKnobRow + 2*hit + 3*sm + chip
        //  sheetFromBottom recorta si no cabe, y de eso se ocupa el reparto.
        //  116 son el titulo, las pestanas y los margenes de la tarjeta; el
        //  resto lo dice altoContenidoElPad, que es la MISMA funcion con la que
        //  el maquetado decide si tiene que apretar. Ver su comentario: mientras
        //  fueron dos numeros, mudar los envios al RACK dejo la peticion vieja y
        //  la ficha reservaba 134 px que nadie usaba.
        const int rigH = 116 + altoContenidoElPad (sheetInnerW);
        //  LA FILA DE CHOKE PUEDE SER DOS.
        //
        //  CHOKE se lleva un tercio escaso y en el se meten su casilla y sus
        //  dos teclas: en 280x653 al numero le quedan 30 px, y ahi dice tambien
        //  "off" - que en arabe es مغلق y pide 28 de letra, asi que se encogia.
        //  No se arregla quitandole sitio a MODO y NORMALIZAR, que ya piden el
        //  suyo: donde los tres no caben, CHOKE se queda una fila entera y las
        //  otras dos bajan. Es lo que ya hacen las pestanas de AJUSTES y la
        //  barra de modulos del pad.
        //  Y `sheetInnerW` YA ES EL INTERIOR: restarle otra vez el margen
        //  quitaba 2 x margenFichaX = 28 px que no existen, asi que esta
        //  pregunta se contestaba con una fila mas estrecha que la que se
        //  coloca y CHOKE se iba a un renglon propio -y la ficha pedia
        //  hit + halfGap de mas- en pantallas donde los tres caben. El fallo
        //  estaba escrito en MainComponent.h al declarar la funcion y nadie lo
        //  cerro. Ver anchoTarjetaInterior.
        const int anchoFila3 = sheetInnerW;
        //  Y LA PREGUNTA SE HACE UNA VEZ Y EN UN SITIO. Estaba escrita aqui a
        //  pelo, asi que el presupuesto la usaba y el reparto de la celda de
        //  abajo no se enteraba de que CHOKE tenia la fila para el solo.
        //  Y ES UN NUMERO -cuantas tapas acompañan a CHOKE-, no un si/no.
        //  Ver MainComponent::padChokeAcompanan para los 213 px muertos que
        //  dejaba el reparto por porcentaje en 412x915.
        const int  chokeAcomp = padChokeAcompanan (anchoFila3);
        //  `filaExtra` es lo unico que el presupuesto necesita saber: si algo
        //  baja a un renglon propio. Baja NORMALIZAR sola, o las dos tapas.
        const bool filaExtra  = chokeAcomp < 2;
        //  EL PEDIDO DE SONIDO LO DICE LA MISMA FUNCION QUE LO COLOCA.
        //
        //  Era `438 + secH + 2 * panelAireY`, con el desglose en el comentario
        //  de arriba y no en el codigo, y de las dos sumas SOBRABAN DIEZ: el
        //  `+ 8` del desglose es el `Metrics::sm` de debajo de las pestañas,
        //  que ya esta contado dentro de los 116, y `panelAireY` se pedia dos
        //  veces donde el maquetado reserva uno. Diez pixeles que `wantH` pide,
        //  `sheetFromBottom` concede -caben, asi que `TARJETA` calla- y nadie
        //  coloca: se quedan de aire muerto DENTRO del panel de abajo, entre la
        //  fila de MODO/NORMALIZAR y la banda de CHOKE. Medido en 412x915: pide
        //  500, coloca 490, y el hueco va de 627 a 639.
        //  Los 116 siguen siendo el cromo de la ficha -dos margenes, el titulo,
        //  el aire y las pestañas- y son comunes a las tres paginas.
        //  Y EL AIRE DEL PANEL ENTRA EN EL PRESUPUESTO. `pintaPaneles` hace un
        //  `expanded (panelAireX, panelAireY)` incondicional, asi que un grupo
        //  que se pega a lo de arriba se dibuja panelAireY POR DENTRO del
        //  ultimo mando. Medido en 360x640: el panel de abajo empezaba en 446 y
        //  la fila de CORTE, RESON y ANCHO acababa en 448 - dos pixeles encima
        //  del numero de los tres mandos, que es la queja «sigue habiendo ese
        //  error de diseno en pad settings». Son 2 x panelAireY porque el panel
        //  crece por arriba y por abajo. Ver Tests/paneles.py, regla AJENO.
        const int wantH = (padPage == padPageSound) ? 116 + altoContenidoPadSonido (anchoFila3)
                        : (padPage == padPageTrim)  ? 436 + secH + Metrics::xs + 2 * (ZatiLookAndFeel::kTrimRow + Metrics::xs)
                                                    //  Y la fila de la muestra puede ser DOS desde que
                                                    //  esta RECORTAR: la misma pregunta que la coloca.
                                                    + (padMuestraWraps (sheetInnerW)
                                                         ? Metrics::hit + Metrics::halfGap : 0)
                                                    : rigH;
        auto inner = sheetFromBottom (padSheet, wantH);
        auto titleRow = inner.removeFromTop (Metrics::hit);
        padCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        Lang::takeEnd (titleRow, Metrics::xs);
        previewButton.setBounds (Lang::takeEnd (titleRow, 68));
        //  LA PUERTA A LA REJILLA DE DIECISEIS, en la cabecera y a la derecha,
        //  igual que en la pagina del piano: las dos fichas que editan "el pad
        //  que tengas elegido" lo cambian desde el mismo sitio. Ver
        //  padPickSheet. Y solo si queda ancho para ella y para el titulo: el
        //  rotulo son dos cifras, asi que le basta el dedo.
        {
            Lang::takeEnd (titleRow, Metrics::xs);
            const bool cabe = titleRow.getWidth() >= Metrics::hit * 2;
            padPadPickBtn.setVisible (cabe);
            padPadPickBtn.setBounds (cabe ? Lang::takeEnd (titleRow, Metrics::hit)
                                              .withSizeKeepingCentre (Metrics::hit, Metrics::hit)
                                          : juce::Rectangle<int>());
        }

        //  Las pestanas, debajo del titulo y en las dos paginas.
        inner.removeFromTop (Metrics::xs);
        {
            auto tabRow = inner.removeFromTop (Metrics::hit);
            juce::TextButton* tb[3] = { &padSoundBtn, &padTrimBtn, &padRigBtn };
            layoutModuleBar (tabRow, tb, 0, 3);
        }
        inner.removeFromTop (Metrics::sm);

        //  LOS GRUPOS DE ESTA FICHA. Se apuntan aqui, mientras se reparte el
        //  alto, con las coordenadas que la maqueta acaba de dar - no se
        //  maquetan, asi que no cuestan un pixel. `cierra` toma el borde de
        //  arriba y cierra por donde `inner` haya llegado, que es el fondo de
        //  lo ultimo colocado: llamarlo DESPUES del aire de separacion metia
        //  ese aire dentro del panel y los dejaba tocandose otra vez.
        padGrupos.clear();
        //  ABRE Y CIERRA UN GRUPO, y la sangria va en la pareja y no en cada
        //  fila.
        //
        //  `abre` mete `inner` los `panelSangria` que el panel va a expandir de
        //  vuelta y devuelve la y por donde empieza el grupo; `cierra` lo
        //  publica y devuelve el ancho. Sin esto las filas de un grupo ocupan
        //  la columna de contenido entera y el panel se pinta clavado encima
        //  de ellas: medido en 412x915, ficha del pad, la fila de CHOKE ocupa
        //  33..380 y el panel tambien, o sea «off» y «NORMALIZAR» tocando el
        //  filo del color. Ver `Metrics::panelSangria` y la regla RELLENO de
        //  Tests/paneles.py.
        auto abre = [&inner] { inner.reduce (Metrics::panelSangria, 0); return inner.getY(); };
        auto cierra = [this, &inner] (int y0)
        {
            if (inner.getY() > y0)
                padGrupos.add ({ inner.getX(), y0, inner.getWidth(), inner.getY() - y0 });
            inner.expand (Metrics::panelSangria, 0);
        };

        if (padPage == padPageRig)
        {
            //  EL PAD: 3*secH + 40 (la puerta del RACK) + 8 + 40 (corte) + 8
            //  + 40 (fuente) + 8 + chip + margenes.
            //  ¿HAY SITIO PARA LA PAGINA ENTERA?
            //
            //  En apaisado - 915x412 - la ficha no puede pasar del 78% de 412,
            //  que son 321, y esta pagina pide 481. Lo que se sale por abajo no
            //  desaparece: se queda con altura CERO, y un boton de altura cero
            //  se ve en el volcado como un control de 265x0. Asi que la pagina
            //  se mide contra el hueco que le han dado y, si no cabe, los seis
            //  envios pasan a una sola fila y las muestras de color - que son
            //  una etiqueta y no un ajuste - se quedan fuera.
            const int needFull = altoContenidoElPad (inner.getWidth());
            //  APRETADO NO ES LO MISMO QUE ESTRECHO, y confundirlos costo una
            //  medida: en 280x653 la pagina tampoco cabe de alto, se fue por
            //  la rama de la fila unica, y cinco tapas en 225 px son 45 px
            //  cada una - AUTO CHOP, GRABAR MIC y AUTOCUT truncados los tres.
            //  Fundir las dos secciones solo sirve cuando lo que sobra es
            //  ANCHO, que es lo que pasa en apaisado y no en un movil de pie.
            const bool tight = inner.getHeight() < needFull;
            const bool merge = tight && padRowFits (inner.getWidth(),
                                                    { &autocutButton, &duckButton, &chopButton,
                                                      &micButton, &resampleButton });

            padRigTight = merge;

            //  LOS SEIS ENVIOS ESTABAN AQUI Y EN EL RACK, los mismos seis
            //  valores movidos desde dos fichas distintas. Dos sitios para una
            //  cosa no son dos comodidades: son dos maquetados que mantener,
            //  dos formas de que uno se quede viejo, y una pregunta -"¿cual de
            //  las dos es la buena?"- que no deberia existir.
            //
            //  Se queda el RACK, que es el que dice algo mas: apaga el envio
            //  cuyo efecto esta cerrado -"lo que pongas ahora es lo que usara
            //  cuando lo enciendas"- y trae su propio selector de pad, asi que
            //  se pueden repasar los dieciseis sin cerrar nada. Aqui queda la
            //  puerta, que ademas devuelve 86 px de alto a la pagina mas
            //  apretada de la ficha.
            const int gEnvios = abre();
            padSectionArea[0] = inner.removeFromTop (secH);   // pintado: ENVIOS
            {
                //  Las dos puertas de este pad: a donde va -ENVIOS- y que toca
                //  -PIANO-. Repartidas por el texto que llevan, como el resto.
                //  Y LA CUARTA SOLO CUANDO LA HAY. Un pad de instrumento la
                //  lleva y los otros no: una tapa que abre una ficha vacia es
                //  peor que no tenerla, y ademas le quitaria ancho a las tres
                //  que si sirven siempre. Quien la apaga es el bloque de
                //  visibilidad de arriba, que corre en TODAS las paginas.
                const bool esInstr = vstButton.isVisible();

                //  Y EL CANAL, que no es una puerta a otra ficha sino a DONDE VA
                //  este pad — y es lo que hace que la fila de la cara
                //  signifique algo al cambiar de pad. Va aqui y no en la fila
                //  de CHOKE porque es reparto y no ajuste: la seccion se llama
                //  EFECTOS y esto es por donde el pad llega a ellos.
                //
                //  Y SE CAE A SU PROPIA FILA DONDE NO CABEN TODAS, que es la
                //  misma escalera que la fila de FUENTE y la de CHOKE: con el
                //  CANAL dentro son cuatro tapas y en 280x653 a RACK le tocaban
                //  35 px de ancho contra un dedo de 40. La pregunta la contesta
                //  `padPuertasWraps`, que es la MISMA con la que se presupuesta
                //  el alto — dos cuentas parecidas son dos reglas.
                if (padPuertasWraps (inner.getWidth()))
                {
                    juce::TextButton* cb[1] = { &padCanalBtn };
                    layoutModuleBar (inner.removeFromTop (Metrics::hit), cb, 0, 1);
                    inner.removeFromTop (Metrics::xs);
                    juce::TextButton* pb[4] = { &padRackBtn, &pianoButton,
                                                &nivelesButton, &vstButton };
                    layoutModuleBar (inner.removeFromTop (Metrics::hit), pb, 0, esInstr ? 4 : 3);
                }
                else
                {
                    juce::TextButton* pb[5] = { &padCanalBtn, &padRackBtn, &pianoButton,
                                                &nivelesButton, &vstButton };
                    layoutModuleBar (inner.removeFromTop (Metrics::hit), pb, 0, esInstr ? 5 : 4);
                }
            }
            cierra (gEnvios);
            inner.removeFromTop (Metrics::sm);

            if (merge)
            {
                //  Apaisado: CORTE y FUENTE se funden en una sola seccion de
                //  cinco tapas. La ficha mide 841 px de ancho ahi y solo 321
                //  de alto, asi que lo que sobra es exactamente lo que a lo
                //  otro le falta - y dos titulos de seccion con sus dos filas
                //  cuestan 138 px de alto para decir lo mismo que una.
                const int gPad = abre();
                padSectionArea[1] = inner.removeFromTop (secH);   // pintado: EL PAD
                padSectionArea[2] = {};
                auto rr = inner.removeFromTop (Metrics::hit);
                juce::TextButton* pb[5] = { &autocutButton, &duckButton,
                                            &chopButton, &micButton, &resampleButton };
                layoutModuleBar (rr, pb, 0, 5);
                cierra (gPad);
            }
            else
            {
                const int gCorte = abre();
                padSectionArea[1] = inner.removeFromTop (secH);   // pintado: CORTE
                {
                    auto rr = inner.removeFromTop (Metrics::hit);
                    juce::TextButton* pb[2] = { &autocutButton, &duckButton };
                    layoutModuleBar (rr, pb, 0, 2);
                }
                cierra (gCorte);
                inner.removeFromTop (Metrics::sm);

                const int gFuente = abre();
                padSectionArea[2] = inner.removeFromTop (secH);   // pintado: FUENTE
                //  Tres formas de poner un sonido en un pad: cortar uno que ya
                //  tienes, grabar la sala, o imprimir lo que la maquina esta
                //  tocando. En una fila cuando caben las tres palabras y en dos
                //  cuando no: en 280x653 son 225 px para AUTO CHOP, GRABAR MIC
                //  y REMUESTREAR, que piden 272 entre las tres. Antes esta fila
                //  se salia por abajo de la ficha y por eso el banco no la veia.
                if (padSourceWraps (inner.getWidth()))
                {
                    auto ra = inner.removeFromTop (Metrics::hit);
                    juce::TextButton* p2[2] = { &chopButton, &micButton };
                    layoutModuleBar (ra, p2, 0, 2);
                    inner.removeFromTop (Metrics::xs);
                    auto rb = inner.removeFromTop (Metrics::hit);
                    juce::TextButton* p1[1] = { &resampleButton };
                    layoutModuleBar (rb, p1, 0, 1);
                }
                else
                {
                    auto rr = inner.removeFromTop (Metrics::hit);
                    juce::TextButton* pb[3] = { &chopButton, &micButton, &resampleButton };
                    layoutModuleBar (rr, pb, 0, 3);
                }
                cierra (gFuente);
            }
            inner.removeFromTop (Metrics::sm);

            //  El color es una ETIQUETA, no diseno de sonido, y llego a ser lo
            //  mas llamativo de la ficha: una fila entera de 44 px con dos
            //  teclas y una barra de color saturado gritando por encima de
            //  PITCH. Son ocho muestras en una tira de altura de chip - y son
            //  lo primero que se cae cuando no hay hueco, por ser lo unico de
            //  esta pagina que no cambia como suena nada.
            zatiSwatchArea = (inner.getHeight() < Metrics::chip)
                                 ? juce::Rectangle<int>()
                                 : inner.removeFromTop (Metrics::chip).reduced (Metrics::halfGap, 0);
            editInfoArea = {};
        }
        else if (padPage == padPageSound)
        {

        padSectionArea[0] = inner.removeFromTop (secH);   // painted: SONIDO

        //  Los 86 son el alto comodo de un mando con su nombre y su numero, y
        //  no son un derecho: en apaisado la ficha se queda en 321 px y esta
        //  pagina pide 373, asi que las dos filas de mandos se apretaban hasta
        //  que la tercera - CHOKE, MODO, NORMALIZAR - se salia por abajo con
        //  altura cero. Sale de lo que hay, con 60 de suelo.
        //  LA FILA DE ABAJO SE APARTA PRIMERO.
        //
        //  Los tres mandos se llevaban de arriba lo que pedian y esta fila se
        //  quedaba con lo que sobrara: medido girado, CINTA, MODO y NORMALIZAR
        //  salian de 37 px. Es el mismo fallo que el TEMPO del secuenciador y
        //  se arregla igual - se reserva lo que no puede encoger y los mandos,
        //  que SI pueden (tienen suelo de 60), se reparten el resto.
        //  Y LA FILA SE METE `panelSangria`, que es lo que le deja sitio al
        //  relleno del panel. Sin esto la fila ocupa 33..380 y el panel
        //  tambien, asi que «off» y «NORMALIZAR» nacen pegados al filo del
        //  color - la queja «por los lados tiene que tener mas aire». Con los
        //  doce, la fila cae en 45..368 y el panel en 37..376, alineado con la
        //  columna visible de los mandos de arriba.
        auto filaBaja = inner.removeFromBottom (ZatiLookAndFeel::kKnobName + Metrics::hit)
                             .reduced (Metrics::panelSangria, 0);
        //  Y EL AIRE DEL PANEL, reservado aqui y no supuesto. El grupo de abajo
        //  lo pinta `pintaPaneles` con un `expanded` incondicional, asi que sin
        //  estos dos pixeles el panel se mete dentro de la fila de mandos que
        //  tiene encima - que es lo que se veia en la captura del telefono.
        //
        //  Y `sm` POR DELANTE, que es el hallazgo del telefono de esta tanda:
        //  «de ahi tendria que haber algo de aire para arriba». Medido en
        //  412x915: la chapa de ABIERTO/0%/100% acaba en 618 y el panel
        //  empezaba en 618 CLAVADO, o sea cero. Lo que parecia aire entre la
        //  ultima fila de mandos y la fila de CHOKE era el escalon de color de
        //  la losa, no un hueco: en cuanto se mira sin el tinte, las dos cosas
        //  se tocan. Los dos pixeles de `panelAireY` son lo que el panel se
        //  EXPANDE, no lo que separa; el hueco de verdad es este.
        inner.removeFromBottom (Metrics::sm + Metrics::panelAireY);

        {
            //  AIRE ENTRE LAS TRES FILAS DE MANDOS.
            //
            //  Las tres se apilaban pegadas -`removeFromTop (knobH)` tres
            //  veces- y el nombre de cada fila se pinta en los kKnobName de
            //  ARRIBA de su propia celda, asi que el rotulo quedaba mas cerca
            //  de la chapa de la fila de encima que de su propio mando. Medido
            //  a pixel en 412x915, columna de PITCH: rotulo 355..360, hueco de
            //  DIEZ, mando 371..405, hueco de DIEZ, chapa 416..437, y hueco de
            //  TRES hasta el rotulo PAN en 441. Diez por dentro y tres por
            //  fuera es la proximidad al reves: «PAN» se leia como pie de «0
            //  st» y no como nombre del mando que tiene debajo. Es la queja «no
            //  hay casi aire entre los knobs y los textos».
            //
            //  Con `sm` entre filas el hueco de fuera pasa a ONCE y el de
            //  dentro se queda en diez, que es el orden que la vista necesita.
            //  Y sale del reparto ANTES de dividir, no despues: sumarselo a
            //  cada fila lo convertiria en otro clamp hacia arriba de los que
            //  esta pagina ya ha pagado dos veces.
            //  OCHO, Y AHORA SON OCHO DE VERDAD. Este hueco siempre valio
            //  `sm`, pero el rotulo de la fila de abajo se dibuja
            //  `kKnobNameGap` POR ENCIMA de su mando y la celda solo se habia
            //  reservado el rotulo pelado, asi que la banda se metia en este
            //  aire y de los ocho se veian cuatro. Arreglado en placeKnobRow
            //  -que ahora aparta rotulo MAS hueco- sin tocar el numero: subirlo
            //  a `md` fue el primer intento y lo canto maqueta.py, que solo
            //  admite `sm` entre grupos y `xs` dentro de uno. Tenia razon: la
            //  frontera no necesitaba un tercer valor, necesitaba cobrarse
            //  entera.
            const int aireFilas = 2 * Metrics::sm;
            const int forKnobs = juce::jmax (0, inner.getHeight() - aireFilas);
            //  SE PIDE LO QUE HAY. `jlimit (60, kKnobRow, forKnobs/3)` es un
            //  clamp HACIA ARRIBA disfrazado de suelo -el fallo mas repetido de
            //  esta casa, ya pagado en layoutPadGrid con `jmax (24, ...)` y en
            //  la celda de paso con `jlimit (12, 26, ...)`-: cuando el tercio
            //  no llega a 60 lo SUBE a 60, se piden 180 px donde hay menos,
            //  removeFromTop no se queja y la tercera fila -CORTE, RESO y
            //  ANCHO- se queda con lo que sobre. Vivo en apaisado, donde esta
            //  pagina pide 438 px en una tarjeta que puede medir 371.
            const int knobH = juce::jmin (ZatiLookAndFeel::kKnobRow,
                                          juce::jmax (juce::jmin (60, forKnobs / 3), forKnobs / 3));
            juce::Slider* k1[3] = { &pitchSlider, &fineSlider, &volSlider };
            juce::Slider* k2[3] = { &panSlider, &attackSlider, &releaseSlider };
            //  Y la tercera fila son TRES desde que existe el ANCHO. Era de
            //  dos celdas anchas con este argumento: "media fila vacia se lee
            //  como un mando que falta". Con tres la fila esta llena, que es lo
            //  que ese argumento pedia, y no cuesta un pixel de alto - que es
            //  lo unico que a esta ficha le falta.
            //
            //  ANCHO aqui y no al lado de PAN, que seria su pareja: la fila de
            //  PAN ya lleva ATTACK y RELEASE, y separarlos para juntar esta
            //  pareja romperia la otra. Una fila mas cuesta 60 px en la pagina
            //  mas apretada de la ficha.
            juce::Slider* k3[3] = { &cutSlider, &resoSlider, &anchoSlider };
            placeKnobRow (inner.removeFromTop (knobH), k1);
            inner.removeFromTop (Metrics::sm);
            placeKnobRow (inner.removeFromTop (knobH), k2);
            inner.removeFromTop (Metrics::sm);
            placeKnobRow (inner.removeFromTop (knobH), k3);
        }
        //  UN SOLO PANEL EN ESTA PAGINA, y es el de ABAJO. Los nueve mandos
        //  dicen COMO SUENA el pad y las tres tapas de abajo QUE HACE -a quien
        //  corta, si es cinta o tono, si se normaliza- asi que son dos grupos;
        //  lo que no hay es AIRE entre ellos. `filaBaja` se aparta del fondo y
        //  los mandos se comen lo que queda, asi que en la rama apretada estan
        //  pegados y en la otra los separa Metrics::halfGap - cuatro, y el
        //  panel se sale dos por arriba y dos por abajo. Medido en 412x915: los
        //  dos paneles se tocaban y la pagina entera salia sobre una sola losa,
        //  que es exactamente lo que se lee sin dibujar ninguno.
        //
        //  Con uno solo hay UNA frontera y se ve: el panel de abajo contra la
        //  tarjeta desnuda de los mandos. Un panel no dice "esto es un grupo",
        //  dice "esto y aquello no son lo mismo", y para eso hace falta uno y
        //  no dos.

        //  A third row for the two controls that are not dials: CHOKE, which
        //  is a pair of increment buttons, and the tape/tone switch. Giving
        //  them a knob-sized cell was what turned CHOKE into two tall slabs
        //  that swallowed their column.
        {
            auto r3 = filaBaja;
            r3.removeFromTop (ZatiLookAndFeel::kKnobName);   // gap for the names
            //  Tres celdas, no tres tercios. NORMALIZAR es la palabra mas
            //  larga de la ficha y en 280x653 pedia 66 px de un tercio que
            //  daba 55: el banco lo saco como TRUNC en cuanto entro el boton.
            //  Repartirlo a mano fue perseguirse la cola - 42 dejaba
            //  NORMALIZAR dos pixeles corto y 44 truncaba el MODO arabe, que
            //  es mas ancho que el castellano. CHOKE se queda con su tercio
            //  escaso, que es lo que piden sus dos teclas, y los otros dos se
            //  reparten POR EL TEXTO QUE LLEVAN, que es lo mismo que hacen
            //  las barras de modulos y lo unico que se ajusta solo en cuatro
            //  idiomas.
            //  Y CUANDO VA SOLO, LA CELDA ES LA QUE PIDE Y NO LA FILA.
            //
            //  Era `r3.getWidth()` entera: CHOKE bajaba a su propio renglon
            //  porque los tres no caben, y alli se quedaba TODO el ancho por no
            //  haber nadie mas. La casilla del deslizador sale de restarle a la
            //  celda las dos teclas, asi que en 412x915 media 347 px contra los
            //  107 de las otras nueve casillas de la ficha - un "off" de tres
            //  letras en un campo tres veces mas ancho que cualquier otro, con
            //  las teclas desterradas al filo. Un control mide lo que pide.
            //
            //  `chokeCeldaPide` es lo que pide, y es el MISMO numero con el que
            //  se decidio bajarlo de fila: si no caben tres celdas de ese ancho,
            //  se baja; y abajo se le da ese ancho, no el que sobre.
            //  Y AHORA EN LAS DOS RAMAS, no solo cuando va solo. El
            //  `32 / 100` de la rama compartida era el mismo defecto por el
            //  otro lado: en 915x412 daba 254 px a un estribo que dice "off" y
            //  pide 134. Un control mide lo que pide, acompañado tambien.
            const int w3 = juce::jmin (chokeCeldaPide, r3.getWidth());
            //  Sin recorte vertical: la fila mide Metrics::hit justo, que es
            //  el dedo minimo, y quitarle 3 arriba y 3 abajo dejaba tres
            //  controles de 34 px que el banco saca como TOUCH. Encima hay 16
            //  px de rotulo y debajo Metrics::sm, asi que a 40 no toca nada.
            //  Metrics::aireTapa y no un 6: es el margen de todas las demas
            //  filas, y con seis CHOKE entraba cuatro pixeles mas que las dos
            //  tapas que tiene debajo en el mismo panel - filas que empiezan
            //  en 10 y en 6, que es lo que Tests/paneles.py llama FILAS.
            //  Y EL FILO DE FUERA ES EL DE LA FILA, no el de la tapa.
            //
            //  `reduced (aireTapa, 0)` mete la celda por los DOS lados, y ese
            //  aire solo tiene sentido en el que da a la hermana: por el otro
            //  dejaba CHOKE dos pixeles mas dentro que la fila de tapas que
            //  tiene debajo en el mismo panel, que es lo que `Tests/paneles.py`
            //  llama FILAS. El comentario de aqui ya contaba esta misma
            //  historia con el numero anterior; lo que cambio es que desde que
            //  `layoutModuleBar` alinea sus filas con el rectangulo que recibe,
            //  la referencia es el filo y no `aireTapa`.
            //
            //  Y la celda gana los dos pixeles, que en la fila mas apretada de
            //  la ficha no sobran: CHOKE se queda con su tercio escaso.
            //  Y POR EL BORDE DE ENTRADA, NO CENTRADA.
            //
            //  Centrarla parecia lo natural -un mando solo en su renglon- y el
            //  banco la tumbo en el sitio: `Tests/paneles.py`, regla FILAS, 24
            //  hallazgos en las seis pantallas por los dos idiomas que llegan a
            //  esta rama, «filas que empiezan en 4/110 px». Las dos filas de un
            //  panel empiezan donde empieza el panel, y eso no tiene excepcion
            //  legitima: MODO y NORMALIZAR arrancan en el filo y CHOKE tiene
            //  que arrancar con ellas.
            //
            //  `Lang::takeStart` y no `removeFromLeft`, que es la mitad que se
            //  olvida: en arabe el borde de entrada es el DERECHO -FILAS lo mide
            //  asi a proposito- y morder por la izquierda habria dado por bueno
            //  en tres idiomas lo que se rechaza en el cuarto.
            //  EL RECTANGULO QUE ESTA FILA RECIBIO, apuntado ANTES de morderlo.
            //  Ver la publicacion de `UiAudit::fila` mas abajo.
            const auto filaDada = r3;
            auto celdaChoke = Lang::takeStart (r3, w3);
            //  EL AIRE A LA HERMANA SE QUITA POR EL LADO DONDE ESTA LA
            //  HERMANA, y en arabe ese lado es el IZQUIERDO.
            //
            //  Era `withTrimmedRight` fijo, la misma mitad que se olvida que
            //  `Lang::takeStart` arregla dos lineas mas arriba: con la celda
            //  mordida por el filo derecho, en arabe los dos pixeles se
            //  quitaban del filo EXTERIOR de la fila -CHOKE quedaba dos px
            //  dentro del borde del panel- y CHOKE y CINTA se tocaban. Lo saco
            //  la regla `FILA` en cuanto esta fila empezo a publicarse: en
            //  412x915/ar «recibio 0..347 y ocupa 0..345». Tres tandas con
            //  este codigo y nadie lo habia visto, porque la unica rama donde
            //  pasaba era la compartida y en arabe no se mira una foto.
            auto chokeCell = celdaChoke;
            if (chokeAcomp > 0)
                Lang::takeEnd (chokeCell, Metrics::aireTapa);
            //  LO QUE PIDE CONTRA LO QUE SE LE DA, publicado por quien lo sabe.
            //  Ver Tests/expo.py, regla SOBRA.
            //
            //  Y EN TODAS LAS RAMAS DESDE QUE LA CELDA PIDE LO MISMO EN TODAS.
            //  Estaba dentro de un `if (chokeSolo)` porque en la rama
            //  compartida la celda era un TERCIO REPARTIDO -254 px en 915x412
            //  contra los 134 que pide- y publicarlo sacaba un hallazgo por
            //  pantalla apaisada. Eso no era una exencion: era la regla
            //  diciendo la verdad sobre un reparto que estaba mal, y callarla
            //  fue tapar el segundo lado del mismo fallo durante tres tandas.
            //  Ahora las dos ramas dan `chokeCeldaPide` y la regla mide las
            //  once pantallas.
            //
            //  Se mide `celdaChoke` y no `chokeCell`: los `Metrics::aireTapa`
            //  que la segunda se quita son el aire A LA HERMANA, o sea algo que
            //  pasa DENTRO de la celda, y contarlos como deficit sacaria un
            //  hallazgo de 2 px en cada pantalla donde el reparto es correcto.
            UiAudit::celda ("choke", chokeCeldaPide, celdaChoke.getWidth());
            //  JUCE stacks a slider's +/- buttons whenever the space left for
            //  them is taller than it is wide, and on a narrow screen the
            //  readout was eating enough of the cell to trigger exactly that -
            //  two 17-pixel slivers. Reserve the buttons their width first.
            //  70 was a hand-picked number that made CHOKE's keys a different
            //  size from every other stepper's. Same reservation as the rest.
            //  TREINTA Y CUATRO, no treinta: el suelo estaba puesto para un
            //  numero de dos cifras y la casilla dice tambien "off" - y en
            //  arabe "off" es مغلق, que pide 28 px de letra. Con treinta le
            //  quedaban 26 y se encogia. Un suelo que solo cuenta el caso
            //  facil no es un suelo.
            chokeSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                         juce::jmax (34, chokeCell.getWidth() - Metrics::gap - 2 * Metrics::stepKey),
                                         Metrics::readout);
            chokeSlider.setBounds (chokeCell);
            //  NORMALIZAR va aqui y no en la fila de REV/LOOP porque
            //  pertenece al nivel, y el nivel es esta seccion.
            juce::TextButton* r3b[2] = { &modeButton, &normButton };
            //  Y con CHOKE solo en su fila, MODO y NORMALIZAR bajan a un
            //  renglon propio que sale de lo que quedaba de `inner` - o sea
            //  ENCIMA de filaBaja. El grupo es la union de los dos, que es lo
            //  que se lee: las tres cosas que no son mandos.
            //  Y `gBajo` SE TOMA DESPUES DEL AIRE, no antes. Leido arriba, el
            //  grupo empezaba Metrics::xs = 4 px mas alto que la primera cosa
            //  que lleva dentro, y el panel anade otros panelAireY: seis
            //  pixeles de losa por encima de MODO, dentro de la fila de mandos.
            //  Es el mismo fallo que `ensureDirectory` - lo que importa no es
            //  lo que devuelve la orden sino donde acabo el rectangulo.
            //  LA FILA SE LLENA DE IZQUIERDA A DERECHA Y LO QUE NO CABE BAJA.
            //
            //  `chokeAcomp` dice cuantas tapas se quedan con CHOKE, y las que
            //  sobran son las de la cola del array: con dos, la fila es CHOKE +
            //  CINTA + NORMALIZAR y no baja nadie; con una, CINTA se queda y
            //  NORMALIZAR ocupa un renglon entero; con ninguna, bajan las dos.
            //  La que se queda es la corta y la que baja es la larga, que es la
            //  que mas partido le saca a un renglon propio.
            int gBajo = inner.getY();
            if (chokeAcomp > 0)
                layoutModuleBar (r3, r3b, 0, chokeAcomp);
            //  Y LA FILA SE PUBLICA COMO FILA.
            //
            //  `FILA` -Tests/expo.py- es la regla que tenia que haber cazado
            //  los 213 px muertos de esta fila y no los cazo por un motivo
            //  tonto: nadie se la daba. La publica `layoutModuleBar`, que es
            //  quien coloca las filas de tapas de la app, y esta fila no pasa
            //  entera por ahi porque la celda de CHOKE se recorta a mano antes.
            //  O sea que la unica fila de la app maquetada a medias era
            //  tambien la unica sin la regla que mide si se llena. Con esto,
            //  el fallo de la foto sale como «la fila y=628 recibio 33..380 y
            //  ocupa 33..167» - 213 px, el numero exacto - y en arabe por el
            //  filo contrario, que es donde `takeStart` muerde.
            //
            //  Se publica en TODAS las ramas, incluida la de CHOKE sin
            //  compañia: esa deja hueco de verdad, asi que si alguna pantalla
            //  llega a ella tiene que cantar. Ninguna de las once del barrido
            //  lo hace -la mas estrecha, 225 px, aun da para CINTA- pero una
            //  rama exenta es una rama que nadie mide.
            {
                juce::Rectangle<int> puesta = chokeSlider.getBounds();
                for (int i = 0; i < chokeAcomp; ++i)
                    if (r3b[i]->isVisible() && ! r3b[i]->getBounds().isEmpty())
                        puesta = puesta.getUnion (r3b[i]->getBounds());
                UiAudit::fila (filaDada, puesta);
            }
            if (filaExtra)
            {
                inner.removeFromTop (Metrics::xs);
                gBajo = inner.getY();
                //  Metida como `filaBaja`: es la otra fila del MISMO panel, y
                //  dos filas de un panel que no empiezan en la misma x es lo
                //  que `Tests/paneles.py` llama FILAS.
                layoutModuleBar (inner.removeFromTop (Metrics::hit)
                                      .reduced (Metrics::panelSangria, 0),
                                 r3b + chokeAcomp, 0, 2 - chokeAcomp);
            }
            padGrupos.add (filaExtra
                             ? filaBaja.getUnion (juce::Rectangle<int> (filaBaja.getX(), gBajo,
                                                                        filaBaja.getWidth(),
                                                                        inner.getY() - gBajo))
                             : filaBaja);
        }

        //  Y LO QUE LA PAGINA PIDIO CONTRA LO QUE ACABA DE COLOCAR.
        //
        //  `inner` es lo que queda despues de repartirlo todo, asi que su alto
        //  es el aire que la ficha pidio y no uso. Con la misma pieza que la
        //  celda -lo que pide contra lo que se le da- porque es la misma
        //  pregunta: `TARJETA` no puede hacerla aqui, y no por descuido sino
        //  porque esta ficha SE DESPLAZA y una ficha que se desplaza puede
        //  pedir lo que quiera. Eso la deja sin la unica regla que mira su
        //  presupuesto: con el `438` a mano pedia 500 y colocaba 490, y los
        //  diez se quedaban de aire muerto DENTRO del panel de abajo.
        //
        //  Se mide lo que se COLOCO -no la formula otra vez- o esto seria la
        //  prueba repitiendo la constante del codigo, que es como `icono.py`
        //  dio verde dos veces con la mascara del lanzador rota.
        UiAudit::celda ("pad/sonido", wantH - juce::jmax (0, inner.getHeight()), wantH);

        padSectionArea[1] = {};

        padSectionArea[2] = {};
        zatiSwatchArea = {};
        editInfoArea = {};
        }
        else
        {
        //  RECORTE: la regla, la onda y las tres cosas que se le hacen a la
        //  muestra que se esta mirando.
        const int gRecorte = abre();
        padSectionArea[0] = inner.removeFromTop (secH);   // pintado: RECORTE
        //  Y SU AIRE: el rotulo acababa JUSTO donde empieza la regla de INICIO,
        //  que en LTR no se nota porque el rotulo va a la izquierda y la regla
        //  empieza a kTrimLabel, pero en arabe el rotulo va a la derecha, sobre
        //  la regla, a cero pixeles de ella. Regla PEGADO de Tests/expo.py,
        //  medido en 360x640/ar. Contado en wantH.
        inner.removeFromTop (Metrics::xs);
        padSectionArea[1] = {};
        padSectionArea[2] = {};

        {
            const auto f = ZatiColours::rotuloFont (Metrics::fLabel);
            int ancho = 0;
            for (auto* s : { &startSlider, &endSlider, &fadeInSlider, &fadeOutSlider })
                if (const char* t = claveDeMando (*s))
                    ancho = juce::jmax (ancho, juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, T (t))) + 6);
            trimLabelW = juce::jlimit (ZatiLookAndFeel::kTrimLabel, juce::jmax (ZatiLookAndFeel::kTrimLabel, inner.getWidth() / 3), ancho);
        }
        const int labelW = trimLabelW;
        auto ctrlRow = [&inner, labelW] (int h) { auto r = inner.removeFromTop (h); r.removeFromLeft (labelW); return r; };
        startSlider.setBounds (ctrlRow (ZatiLookAndFeel::kTrimRow)); inner.removeFromTop (Metrics::xs);
        endSlider.setBounds   (ctrlRow (ZatiLookAndFeel::kTrimRow)); inner.removeFromTop (Metrics::xs);
        //  Los dos fundidos justo debajo de los dos bordes que suavizan, con la
        //  misma forma de fila: rotulo a la izquierda y valor a la derecha. En
        //  otra pagina, o con otra forma, no se leerian como lo que son - lo que
        //  le pasa al borde de arriba.
        fadeInSlider.setBounds  (ctrlRow (ZatiLookAndFeel::kTrimRow)); inner.removeFromTop (Metrics::xs);
        fadeOutSlider.setBounds (ctrlRow (ZatiLookAndFeel::kTrimRow));
        //  LAS CUATRO ASAS SON UN GRUPO: INICIO y FIN dicen DONDE empieza y
        //  acaba el trozo, y los dos SUAVE que le pasa a esos dos bordes. La
        //  fila de debajo -REV, BUCLE, QUITAR RUIDO- es otra cosa: dice COMO se
        //  recorre lo que se acaba de marcar. Cuatro renglones seguidos y una
        //  fila de tapas debajo se leian como cinco cosas en una lista.
        cierra (gRecorte);
        inner.removeFromTop (Metrics::sm);

        //  REV y LOOP viven aqui, con el recorte, y no en la barra de EL PAD:
        //  las dos deciden COMO SE RECORRE el trozo que se acaba de marcar,
        //  igual que START y END deciden cual es. Estaban al lado de AUTOCUT
        //  y BOMBEO, que son cosas del pad y no de la muestra. QUITAR RUIDO va
        //  con ellas por lo mismo: es de la muestra.
        {
            const int gLectura = abre();
            //  CUATRO TAPAS Y NO TRES desde que esta RECORTAR, asi que la fila
            //  se parte donde no caben - con la MISMA pregunta que se hace al
            //  presupuestar el alto (`padMuestraWraps`), o la ficha reserva una
            //  fila que no usa o usa una que no reservo. Es lo que ya pasa con
            //  las puertas del pad y con CHOKE.
            //  tempo#sincro: AL TEMPO va con REV y BUCLE, que tambien dicen como se recorre el trozo.
            juce::TextButton* pb[5] = { &reverseButton, &loopButton, &tempoButton,
                                        &denoiseButton, &recorteButton };
            if (padMuestraWraps (inner.getWidth()))
            {
                auto r1 = inner.removeFromTop (Metrics::hit);
                layoutModuleBar (r1, pb, 0, 3);
                inner.removeFromTop (Metrics::xs);
                auto r2 = inner.removeFromTop (Metrics::hit);
                layoutModuleBar (r2, pb + 3, 0, 2);
            }
            else
            {
                auto rr = inner.removeFromTop (Metrics::hit);
                layoutModuleBar (rr, pb, 0, 5);
            }
            cierra (gLectura);
        }
        inner.removeFromTop (Metrics::sm);
        //  Las muestras de color son de la otra pagina. Sin borrarlo, la tira
        //  se seguia pintando aqui - en las coordenadas donde estaba EN LA
        //  OTRA PAGINA -, que es el fallo clasico de un area guardada en un
        //  miembro y no vuelta a calcular.
        zatiSwatchArea = {};

        //  The cut itself, with its fragments and its draggable trim handles.
        //  It used to be a painted, untouchable card here while the real one
        //  lived on the face; now the interactive one is where the editing is.
        editInfoArea = inner;
        waveform.setBounds (inner);

        //  Las tres tapas del zoom, ENCIMA de la onda y pegadas a su esquina
        //  de abajo a la derecha, que es la unica parte de la pantalla donde
        //  no hay ni rotulo ni asa. Se colocan en coordenadas de la ficha
        //  porque son hermanas de la onda, no hijas suyas: hijas, un arrastre
        //  sobre ellas seria un arrastre sobre la onda.
        {
            //  Solo si queda pantalla debajo de ellas. En apaisado la ficha no
            //  puede pasar de 321 px y a la onda le quedan 56: tres tapas de
            //  40 encima de 56 no son un zoom, son una barra tapando lo unico
            //  que se estaba mirando - y colocadas donde no caben, salen a
            //  altura cero, que es un control que no se puede pulsar.
            //  Y por ENCIMA de la franja del rotulo TRIM: pegadas al fondo de
            //  la onda tapaban "TRIM 0.00 -> 1.00" y la regla (foto 393x851).
            inner.removeFromBottom (WaveformDisplay::kPie);
            const bool room = inner.getHeight() >= 2 * Metrics::hit;
            juce::TextButton* zb[3] = { &zoomOutButton, &zoomFitButton, &zoomInButton };
            for (auto* b : zb) b->setVisible (room);

            if (room)
            {
                //  El aire de abajo se RESERVA, no se recorta de la tapa: la
                //  fila mide Metrics::hit -el minimo justo- y quitarle
                //  halfGap por debajo dejaba las tres en 36 px. Se pide una
                //  fila mas alta y el hueco sale de ella.
                auto strip = inner.removeFromBottom (Metrics::hit + Metrics::halfGap)
                                  .withTrimmedBottom (Metrics::halfGap);
                //  CENTRADAS y no pegadas al filo. Tres tapas de zoom colgando
                //  de una esquina se leen como si sobraran; en medio de la
                //  onda se leen como los mandos de la onda, que es lo que son.
                strip = strip.withSizeKeepingCentre (juce::jmin (3 * Metrics::hit + 2 * Metrics::halfGap,
                                                                strip.getWidth()),
                                                     strip.getHeight());
                const int w = juce::jmax (24, (strip.getWidth() - 2 * Metrics::halfGap) / 3);
                for (int i = 0; i < 3; ++i)
                {
                    zb[i]->setBounds (Lang::takeStart (strip, w));
                    if (i < 2) Lang::takeStart (strip, Metrics::halfGap);
                }
            }
        }
        }
    }
}

void MainComponent::maquetaManual()
{
    // La ficha del MANUAL: titulo, subtitulo y todo lo demas es la lista, que
    // se desplaza. Pide de alto lo que le den - hasta el tope del 78% - porque
    // aqui cuanta mas se lea de una vez, mejor.
    {
        auto inner = sheetFromBottom (manualSheet, 1200);
        auto titleRow = inner.removeFromTop (Metrics::hit);
        manualCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                        .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        //  RECORRER TODO va en el renglon del titulo, medido por su TEXTO: a
        //  ojo es como se cortaron los rotulos de la fila de IDIOMA.
        const auto capFont = ZatiLookAndFeel::letraDeFila();
        auto anchoDe = [&] (const juce::TextButton& b)
        {
            const auto texto = b.getButtonText();
            auto hit = guiaAnchoTexto.find (texto);
            if (hit == guiaAnchoTexto.end())
                hit = guiaAnchoTexto.emplace (texto,
                          (int) std::ceil (juce::GlyphArrangement::getStringWidth (capFont, texto))).first;
            return juce::jmax (Metrics::hit, hit->second + 2 * Metrics::sm + 2 * Metrics::aireTapa);
        };
        inner.removeFromTop (Metrics::bandaSubtitulo + Metrics::sm);   // pintado: el subtitulo
        //  RECORRER TODO, EN SU PROPIA FILA bajo el subtitulo. Iba en el
        //  renglon del titulo, y la tapa mide Metrics::hit de alto contra
        //  bandaTitulo del titulo: bajaba hasta el subtitulo y lo tapaba
        //  (expo: TAPADO 10), y recortar el subtitulo antes de ella lo dejaba
        //  en 87 px de los 175 que pide en 280x653 (CORTADO 6).
        guiaTodoBtn.setBounds (inner.removeFromTop (Metrics::btn));
        inner.removeFromTop (Metrics::sm);

        //  LA BARRA DE LA CASA al lado de la lista, con el grosor que tenia
        //  la de JUCE y reservado SIEMPRE, como estaba: el manual no cabe en
        //  ninguna pantalla. Ver Sheet::barra.
        manualBarra.setBounds (inner.removeFromRight (Sheet::kBarra));
        manualScroll.setBounds (inner);
        manualBody.setSize (juce::jmax (40, inner.getWidth()),
                            juce::jmax (inner.getHeight(),
                                        manualContentHeight (inner.getWidth())));
        manualBarra.setVisible (manualBody.getHeight() > inner.getHeight());
        manualBarra.ponRango (manualScroll.getViewPositionY(), inner.getHeight(), manualBody.getHeight());

        //  ENSENAMELO, en el renglon del titulo de cada capitulo. La y se
        //  camina IGUAL que en paintManualBody y manualContentHeight - la misma
        //  tabla con las mismas alturas -, o la tapa se queda en el capitulo
        //  de al lado en cuanto uno gane una linea.
        auto r = manualBody.getLocalBounds().reduced (Metrics::sm, 0);
        r.removeFromTop (Metrics::sm);
        int c = 0;
        for (const auto& ch : kManual)
        {
            auto band = r.removeFromTop (kManualTitleH);
            if (auto* ver = guiaVerBtns[c])
                ver->setBounds (Lang::takeEnd (band, juce::jmin (anchoDe (*ver), band.getWidth() / 2)));
            if (ch.gestos) r.removeFromTop (kNumGestures * kManualLineH);
            for (const char* l : ch.lines)
                if (l != nullptr) r.removeFromTop (kManualLineH);
            r.removeFromTop (kManualGap);
            ++c;
        }
    }
}

void MainComponent::maquetaBrowse (juce::Rectangle<int> full)
{
    // BROWSE sheet: the tallest of them all — the file list wants the room.
    {
        auto inner = sheetFromBottom (browseSheet, full.getHeight());   // clamps to the 86% cap
        auto titleRow = inner.removeFromTop (Metrics::hit);
        browseCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        inner.removeFromTop (Metrics::xs);      // PEGADO: en arabe el subtitulo quedaba a 1 px del boton de subir

        //  CUATRO ACCIONES NO CABEN EN UNA FILA ESTRECHA, igual que las cuatro
        //  pestanas de AJUSTES. Eran tres y entraban; FABRICA las puso en
        //  cuatro y el banco lo canto: en 280x653 "CARGAR KIT" pide 75 px y la
        //  tapa le dejaba 61, y con ella se apretaban LOAD KIT, FACTORY y
        //  تحميل. layoutModuleBar reparte proporcionalmente pero no se NIEGA
        //  cuando no hay sitio: aprieta y sigue.
        //
        //  Se pregunta con la misma cuenta que hace el reparto - misma fuente,
        //  mismo margen - y si no caben, dos filas de dos.
        //  EN MODO CARPETA LAS ACCIONES SON OTRA. Elegir donde cae el rebote no
        //  tiene nada que ver con cargar un sonido, un kit o la fabrica: la
        //  unica accion posible es "esta". Ensenar las otras cuatro apagadas
        //  seria ensenar cuatro controles muertos, que es lo que esta app no
        //  hace desde la tira del paso.
        //  Y EN MODO MIDI, igual: la unica accion es traerse ese fichero. Las
        //  cinco de cargar sonido no significan nada con un .mid delante.
        const bool eligiendoCarpeta = (browseModo == browseCarpeta);
        const bool buscandoMidi     = (browseModo == browseMidi);
        const bool unaSola          = eligiendoCarpeta || buscandoMidi;
        for (auto* b : { &browseLoadButton, &browseKitButton,
                         &browseFactoryButton, &browseSystemButton,
                         &browseKitsDirButton })
        {
            b->setVisible (! unaSola);
            if (unaSola) b->setBounds ({});
        }
        browseUseDirBtn.setVisible (eligiendoCarpeta);
        if (! eligiendoCarpeta) browseUseDirBtn.setBounds ({});
        browseMidiBtn.setVisible (buscandoMidi);
        if (! buscandoMidi) browseMidiBtn.setBounds ({});

        if (unaSola)
        {
            auto actions = inner.removeFromBottom (Metrics::btn);
            juce::TextButton* ub[1] = { eligiendoCarpeta ? &browseUseDirBtn : &browseMidiBtn };
            layoutModuleBar (actions, ub, 0, 1);
        }
        else
        {
        //  Cinco, y la fila se parte en 2+3 cuando no caben. Arriba las dos
        //  puertas por las que entra el sonido -un fichero a un pad, o el
        //  catalogo entero- y abajo las tres que van a una CARPETA: repartir la
        //  que estas viendo, las tuyas, y el selector del sistema.
        //
        //  Y se parte 2+3 y no 3+2 porque los rotulos largos van donde se
        //  reparte entre menos. El mas largo fue "CARGAR KIT" -75 px con 74, y
        //  83 con 80 en arabe- y despues "INSTRUMENTOS", que en 280x653 pedia
        //  90 con 79 y fue el unico rotulo CORTADO de las 812 corridas. Con
        //  EXTRAS en su sitio -seis letras- el largo vuelve a ser CARGAR KIT,
        //  pero el reparto se queda: sigue siendo el que le da mas ancho al
        //  rotulo mas largo, y cambiarlo seria mover la maqueta por un numero
        //  que ya no aprieta.
        juce::TextButton* pb[5] = { &browseLoadButton, &browseFactoryButton,
                                    &browseKitButton, &browseKitsDirButton,
                                    &browseSystemButton };
        const bool actionsFit = moduleBarFits (inner.getWidth(), pb, 5);

        if (actionsFit)
        {
            auto actions = inner.removeFromBottom (Metrics::btn);
            layoutModuleBar (actions, pb, 0, 5);
        }
        else
        {
            auto lower = inner.removeFromBottom (Metrics::btn);
            layoutModuleBar (lower, pb + 2, 0, 3);
            inner.removeFromBottom (Metrics::xs);
            auto upper = inner.removeFromBottom (Metrics::btn);
            layoutModuleBar (upper, pb, 0, 2);
        }
        }
        inner.removeFromBottom (Metrics::sm);
        if (browser != nullptr) browser->setBounds (inner);
        //  El rotulo de vacio ocupa la MISMA caja que el navegador y se centra
        //  en ella: es lo que sustituye a la lista, no una nota al pie.
        browseVacio.setBounds (inner);
    }
}

void MainComponent::maquetaSet (juce::Rectangle<int> full)
{
    // PROJECT sheet: list of saved projects + the four actions.
    {
        //  Height follows the list, instead of claiming 70% of the screen and
        //  leaving whatever the projects did not fill as a white hole. With no
        //  projects saved that hole was most of the card, which reads as
        //  something failing to load rather than as an empty list.
        //  ONE card, whichever page is showing. Its height is the height of
        //  that page: a settings card that stayed as tall as its tallest page
        //  would open with a hole in it half the time.
        const bool onAudio = (setPage == pageAudio);
        const bool onProj  = (setPage == pageProjects);
        const bool onGest  = (setPage == pageGestures);
        const bool onMidi  = (setPage == pageMidi);
        const bool onAsp   = (setPage == pageAspecto);

        const int listRowH = juce::jmax (22, projList.getRowHeight());
        //  FIJA y no la de la lista: con una fila por proyecto, GUARDAR y BORRAR
        //  bajaban a cada guardado y el dedo caia en otra tapa (ux-flujos#15).
        //  Las cuatro de copia van en UNA fila si caben con su dibujo -apaisado y
        //  tableta-: en dos, ZIP e IMPORTAR caian bajo el filo en 915x412.
        int pideCopia = 0;
        for (auto* b : { &projExportButton, &projKitButton, &projZipButton, &projImportButton })
        {
            b->getProperties().remove ("sinIcono");
            pideCopia += ZatiLookAndFeel::anchoJusto (*b, Metrics::btn) + 2 * Metrics::aireTapa;
        }
        const bool copiaJunta = pideCopia <= anchoTarjetaInterior (full.getWidth()) - 2 * Metrics::panelSangria;
        const int filasProj = copiaJunta ? 2 : 3;
        const int fijoProj = Ficha::cromo
                  + Metrics::hit + Metrics::xs + Metrics::bandaSubtitulo + Metrics::sm
                  + Metrics::btn * filasProj + Metrics::xs * (filasProj - 1) + Metrics::sm;
        const int listH    = juce::jlimit (3, kFilasProyectos, (altoTarjeta (full) - fijoProj) / listRowH) * listRowH;

        //  Y la altura de la tarjeta cuenta las DOS filas cuando hacen falta,
        //  o la ficha se queda corta y lo que se sale es lo que se maqueta al
        //  final. Se pregunta con el ancho que va a tener el interior.
        //  Y CON EL ANCHO DE LA TARJETA, no con el de la VENTANA.
        //
        //  `setSheet.getWidth()` es el componente que ocupa la pantalla entera,
        //  asi que esta cuenta preguntaba "caben las pestanas" con 412 px
        //  mientras el maquetado las coloca con los 347 del interior de la
        //  tarjeta: una decia que si y el otro que no, se reservaba UNA fila y
        //  se usaban DOS, y lo que se comia la diferencia era la ultima fila que
        //  se maqueta - la de CARCASA, a 4 px de alto. Una cuenta, un dueno.
        const int setInnerW = juce::jmax (1, anchoTarjetaInterior (full.getWidth()));
        const bool tabsFitH = setTabsFit (setInnerW);
        const int tabsH = (tabsFitH ? Metrics::tab : Metrics::tab * 2 + Metrics::xs) + Metrics::sm;
        //  The gestures page is a printed list: one row per gesture, and the
        //  card is exactly as tall as the list is. See paintGesturesPage.
        //
        //  Y EL TREINTA SALE DE LOS TOKENS, no de la mano. Una fila de esta
        //  lista lleva dos columnas de texto y el aire que la separa de la
        //  siguiente: `readout` es el alto de una banda de texto en esta casa y
        //  `gap` es lo que hay entre dos cosas que no son la misma. Son los
        //  mismos 30 px de antes -no cambia un pixel- y ahora se mueven cuando
        //  la escala se mueva, que es lo que `Tests/maqueta.py` existe para
        //  pedir.
        const int gestRowH = Metrics::readout + Metrics::gap;
        //  Y LA FILA DE MANUAL/TOUR SE PIDE AQUI, que es donde no se pedia.
        //
        //  Se le quitaba al mismo rectangulo cien lineas mas abajo, con un
        //  `removeFromBottom` que no aparecia en `wanted`: la tarjeta pedia
        //  alto para seis filas y despues se gastaba 48 px en una fila que
        //  nadie habia presupuestado, asi que a la lista le quedaban 140 px
        //  para 180 de filas y la ULTIMA salia a 20 px -a 16 en 280x653, con
        //  las pestañas partidas en dos-. Es la misma cuenta que ya costo la
        //  fila de CADENA y la REJILLA a 217x0: lo que falta se lo come en
        //  silencio lo ultimo que se maqueta.
        const int gestPieH = Metrics::hit + Metrics::sm;
        //  La pagina de MIDI: dos bloques de rotulo + tapa + selector, y el
        //  texto que explica la nota de cada pad.
        const int midiH = Ficha::cromoDesnudo (tabsH, false)
                            + (Metrics::bandaSubtitulo + Metrics::hit + Metrics::xs
                               + Metrics::hit + Metrics::sm) * 2
                            + Metrics::hit + Metrics::sm;
        //  LOS CHIPS DE IDIOMA Y CARCASA NO CABEN A CUARTOS.
        //
        //  La fila reparte el ancho a partes iguales, y en 280x653 a cada uno
        //  le tocan 46 px: "ESPANOL" pide 52 y salia cortado, y con el ENGLISH,
        //  el arabe y GRAFITO - dieciseis rotulos cortados por repartir a ojo.
        //  Si no caben, dos filas de dos, que es lo que ya hacen las pestanas
        //  de esta misma ficha y la barra de modulos del pad.
        //
        //  La pregunta se hace UNA vez y aqui, porque de la respuesta depende
        //  la altura que se pide: preguntarla otra vez abajo con otro ancho es
        //  como una fila se queda sin sitio. Ver dosColumnasSet.
        //  DOS filas de chips y no cuatro: IDIOMA y CARCASA se fueron a su
        //  propia pagina, aqui quedan BUFER y RELOJ.
        //  TRES filas de chips desde que la cuenta atras esta aqui: BUFER,
            //  RELOJ y CUENTA.
            const int filasChips = 3 * (Metrics::hit + Metrics::xs);
        //  EL RECUADRO DE AUDIO MIDE LO MISMO EN LOS CUATRO SITIOS.
        //
        //  Ese 158 estaba escrito a mano cuatro veces -dos veces para pedir el
        //  alto y dos para colocarlo, con dos aritmeticas distintas- y es
        //  exactamente el tipo de numero que se queda viejo en tres sitios de
        //  cuatro. Es cuanto texto pinta paintAudioInfo, o sea suyo.
        const int estAltoAudio = Metrics::bandaTitulo + Metrics::sm + tabsH
                               + altoAudioInfo() + Metrics::xs + filasChips
                               + Metrics::xs + Metrics::bandaSubtitulo + Metrics::hit + Metrics::sm;
        //  DOS COLUMNAS CUANDO LA DE UNA NO CABE, y la pregunta es esa y no
        //  otra. La condicion anterior comparaba la altura consigo misma menos
        //  dos filas -"346 < 334"- y era falsa siempre por doce pixeles, asi
        //  que en 915x412 la ficha se quedaba en una columna que pide 458 px
        //  dentro de una tarjeta que puede medir 346: las cuatro tapas de
        //  IDIOMA salian a 8 px de alto y las cuatro de CARCASA a CERO.
        //  removeFromTop no se queja, devuelve lo que queda.
        //
        //  El tope es el mismo que aplica sheetFromBottom - 0.90 girado, 0.78
        //  de pie - menos el margen vertical de la tarjeta. Escrito aqui
        //  porque aqui es donde se decide, y decidirlo con otro numero es
        //  como se llega a una fila de altura cero.
        const int topeCarta = altoTarjeta (full) - 2 * Metrics::margenFichaY;
        const bool dosColumnasSet = setInnerW >= 560 && estAltoAudio > topeCarta;
        //  Menos el canalon del rotulo Y SU AIRE, que es lo que `chipRow` quita
        //  de verdad: preguntar con cuatro pixeles de mas es decir que cabe
        //  donde no cabe.
        const int anchoChip = (dosColumnasSet ? setInnerW / 2 - Metrics::sm : setInnerW)
                            - Metrics::canalonSeccion - Metrics::xs;
        auto chipsCaben = [this, anchoChip] (juce::OwnedArray<Boton>& btns)
        {
            juce::TextButton* arr[8] {};
            const int n = juce::jmin (8, btns.size());
            for (int i = 0; i < n; ++i) arr[i] = btns[i];
            return n <= 2 || moduleBarFits (anchoChip, arr, n);
        };
        const bool partirLang = ! chipsCaben (langButtons);
        const bool partirSkin = ! chipsCaben (skinButtons);
        const bool partirMov  = ! chipsCaben (movButtons);
        const int filasExtra = (partirLang ? Metrics::hit + Metrics::xs : 0)
                             + (partirSkin ? Metrics::hit + Metrics::xs : 0)
                             + (partirMov  ? Metrics::hit + Metrics::xs : 0);

        //  CUANTAS FILAS DE CHIPS LLEVA LA PAGINA DE AUDIO: BUFER, RELOJ,
        //  CUENTA, MONITOR y TOMAS. Escrito UNA vez porque lo piden dos sitios —lo que
        //  la pagina pide de alto y lo que el recuadro de AUDIO tiene que
        //  cederles— y ya se pago: el `2 *` de mas abajo se quedo en dos el dia
        //  que entro la CUENTA, asi que la fila de abajo se quedaba con lo que
        //  sobrara. Medido con el MONITOR puesto: tres tapas de 4 px de alto.
        constexpr int kFilasChipsAudio = 5;

        const int wanted = onMidi ? midiH
            : onAudio
            ? Ficha::cromoDesnudo (tabsH, false)
                + altoAudioInfo() + Metrics::xs
                + Metrics::bandaSubtitulo + Metrics::hit + Metrics::sm
                + (Metrics::hit + Metrics::xs) * kFilasChipsAudio + (Metrics::sm - Metrics::xs) + Metrics::sm
            : onAsp
              ? Ficha::cromoDesnudo (tabsH, false)
                  + (Metrics::hit + Metrics::xs) * 3 + filasExtra + Metrics::sm
            : onGest
              //  Con la banda del encabezado GESTOS contada, que es lo que
              //  `paintGesturesPage` se lleva de `area` antes de repartir: sin
              //  ella la lista tenia 14 px menos de los que pide y el reparto
              //  se los quitaba a las nueve filas por igual.
              ? Ficha::cromoDesnudo (tabsH, false)
                  + Metrics::bandaSubtitulo
                  + kNumGestures * gestRowH + gestPieH + Metrics::sm
              : fijoProj + listH;

        auto inner = sheetFromBottom (setSheet, wanted);

        //  EL TITULO SOLO, Y LA X CON LAS PESTANAS.
        //
        //  La x colgaba de un renglon de 40 px que no llevaba nada mas, asi que
        //  entre el nombre de la ficha y la fila de pestanas quedaba una banda
        //  vacia que no era ni aire ni contenido. Ahora el titulo ocupa lo que
        //  mide -16 px- y la x se va a la fila de las pestanas, que es donde
        //  hay un renglon de verdad: mismo alto, misma linea, y veinticuatro
        //  pixeles menos de tarjeta.
        //
        //  Y PROYECTOS, QUE NO TIENE PESTANAS, lleva la cabecera de cualquier
        //  otra ventana: titulo, su renglon debajo y la x en el mismo dedo.
        projSubArea = {};
        if (onProj)
        {
            for (auto* b : { &pageAudioBtn, &pageMidiBtn, &pageAspBtn, &pageGestBtn })
            { b->setVisible (false); b->setBounds ({}); }
            auto cab = inner.removeFromTop (Metrics::hit);
            projSubArea = centraEnRenglon (cab.withTrimmedTop (Metrics::bandaTitulo).withHeight (Metrics::bandaSubtitulo), altoCabecera (true));
            setCloseButton.setBounds (Lang::takeEnd (cab, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
            projSubArea = antesDe (projSubArea, setCloseButton);
            inner.removeFromTop (Metrics::sm);
            setGrupos.clear();
        }
        else
        {
            inner.removeFromTop (Metrics::bandaTitulo);
            inner.removeFromTop (Metrics::sm);
        }

        //  The tab row, directly under the title on every page so it does not
        //  move when you switch.
        if (! onProj)
        {
            //  CUATRO PESTANAS NO CABEN EN UNA FILA ESTRECHA.
            //
            //  Eran tres y entraban; la de MIDI las puso en cuatro y el banco
            //  lo canto en la corrida siguiente: en 280x653 "PROYECTOS" pide 56
            //  px de letra y la tapa le dejaba 42, y con ella se recortaban
            //  tambien GESTOS, PROJECTS y المشاريع. Dieciseis rotulos cortados
            //  por una pestana nueva.
            //
            //  No se arregla acortando los rotulos - "PROYS" no es una palabra -
            //  sino preguntando si caben, que es lo que padRowFits ya hacia para
            //  la ficha del pad. Si no caben, dos filas de dos: la tarjeta crece
            //  32 px en el movil mas estrecho que existe y en todos los demas se
            //  queda como estaba.
            const bool tabsFit = setTabsFit (inner.getWidth());
            juce::TextButton* tb[4] = { &pageAudioBtn, &pageMidiBtn, &pageAspBtn, &pageGestBtn };
            for (auto* b : tb) b->setVisible (true);
            //  Cada una lo que pide, y lo que sobra a partes iguales.
            auto reparte = [] (juce::Rectangle<int> row, juce::TextButton** b, int n)
            {
                int pide = 0;
                for (int i = 0; i < n; ++i) pide += ZatiLookAndFeel::anchoJusto (*b[i], Metrics::tab);
                const int sobra = row.getWidth() - pide;
                for (int i = 0; i < n; ++i)
                {
                    const int w = ZatiLookAndFeel::anchoJusto (*b[i], Metrics::tab) + sobra / n;
                    b[i]->setBounds ((i == n - 1 ? row : Lang::takeStart (row, w))
                                         .reduced (Metrics::aireTapa, 0));
                }
            };

            {
                //  LA X VIVE EN ESTA FILA. Ver arriba: sola en su renglon
                //  dejaba una banda vacia entre el titulo y las pestanas.
                auto primera = inner.removeFromTop (Metrics::tab);
                setCloseButton.setBounds (Lang::takeEnd (primera, Metrics::hit)
                                              .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
                Lang::takeEnd (primera, Metrics::xs);

                if (tabsFit)
                {
                    reparte (primera, tb, 4);
                }
                else
                {
                    reparte (primera, tb, 2);
                    inner.removeFromTop (Metrics::xs);
                    reparte (inner.removeFromTop (Metrics::tab), tb + 2, 2);
                }
            }

            //  Estas cuatro se reparten a mano y no por layoutModuleBar, asi que
            //  hay que preguntarles aparte.
            filaDeIconos (tb, 4);
            inner.removeFromTop (Metrics::sm);

            //  LOS GRUPOS DE ESTA FICHA. Ver el mismo bloque en EL PAD: se
            //  apuntan mientras se reparte el alto, con las coordenadas que la
            //  maqueta acaba de dar, asi que no cuestan un pixel.
            setGrupos.clear();

            //  Whatever is left of the card belongs to the gestures list.
            if (onGest)
            {
                //  El boton del manual, al pie de la pagina de gestos: los
                //  gestos son la mitad de las preguntas y el manual es la otra
                //  mitad, asi que estan en el mismo sitio.
                //  MANUAL y TOUR compartian renglon, repartido por su texto.
                //  Ahora es UNA SOLA tapa, GUIA: el tour y el manual son la misma
                //  tabla de capitulos, leida o ensenada. TOUR se queda sin
                //  sitio - vive dentro, como RECORRER TODO -, con sus limites
                //  vaciados por la misma razon que abajo.
                manualButton.setVisible (true);
                tourButton.setVisible (false);
                tourButton.setBounds ({});
                manualButton.setBounds (inner.removeFromBottom (Metrics::hit));
                inner.removeFromBottom (Metrics::sm);
                gesturesArea = inner;
            }
            else
            {
                //  Y con sus limites vaciados: un componente invisible que
                //  conserva sus coordenadas sigue estando ahi para todo lo que
                //  mida geometria. Es el fallo de las tapas de banco - y estaba
                //  aplicado a UNA de las dos tapas de esta fila, con el
                //  comentario que lo explica escrito justo entre las dos.
                manualButton.setVisible (false);
                manualButton.setBounds ({});
                tourButton.setVisible (false);
                tourButton.setBounds ({});
                gesturesArea = {};
            }
        }

        if (onMidi)
        {
            auto block = [this, &inner] (juce::TextButton& btn, juce::ComboBox& box, juce::ComboBox* canal)
            {
                //  El rotulo, el interruptor y la lista de puertos son UN
                //  grupo: SALIDA y ENTRADA son dos cosas y aqui se leian como
                //  cuatro filas seguidas.
                //  La sangria del panel, que sale del ancho de la fila y no del
                //  margen de la tarjeta. Ver Metrics::panelSangria.
                inner.reduce (Metrics::panelSangria, 0);
                const int g0 = inner.getY();
                inner.removeFromTop (Metrics::bandaSubtitulo);       // pintado: el rotulo
                auto row = inner.removeFromTop (Metrics::hit);
                btn.setBounds (Lang::takeStart (row, juce::jmax (96, row.getWidth() / 3))
                                   .reduced (Metrics::aireTapa, 0));
                if (canal != nullptr)   // secuenciador#11: el canal, al lado de MANDAR
                    canal->setBounds (Lang::takeStart (row, juce::jmin (row.getWidth(), juce::jmax (120, row.getWidth() / 2)))
                                          .reduced (Metrics::aireTapa, 0));
                inner.removeFromTop (Metrics::xs);
                box.setBounds (inner.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0));
                setGrupos.add ({ inner.getX(), g0, inner.getWidth(), inner.getY() - g0 });
                inner.expand (Metrics::panelSangria, 0);
                inner.removeFromTop (Metrics::sm);
            };
            block (midiOutBtn, midiOutBox, &midiCanalBox);
            block (midiInBtn,  midiInBox, nullptr);
            //  Y COMO SE LEE LO QUE ENTRA, la tercera pregunta de esta pagina:
            //  que mando, que recibo, y como lo leo. Con la misma sangria y el
            //  mismo panel que los dos de arriba, porque es la misma clase de
            //  ajuste y leerlo suelto lo convertiria en una fila huerfana -que
            //  es lo que `Tests/paneles.py` canta como VACIO-.
            if (midiModoButtons.size() >= 2)
            {
                inner.reduce (Metrics::panelSangria, 0);
                const int g0 = inner.getY();
                inner.removeFromTop (Metrics::bandaSubtitulo);   // pintado: el rotulo
                auto row = inner.removeFromTop (Metrics::hit);
                juce::TextButton* arr[2] = { midiModoButtons[0], midiModoButtons[1] };
                layoutModuleBar (row, arr, 0, 2);
                midiModoRowArea = row;
                setGrupos.add ({ inner.getX(), g0, inner.getWidth(), inner.getY() - g0 });
                inner.expand (Metrics::panelSangria, 0);
                inner.removeFromTop (Metrics::sm);
            }
            midiArea = inner.removeFromTop (40);                // pintado: la nota
            audioInfoArea = bufRowArea = rateRowArea = langRowArea = skinRowArea = movRowArea = {};
            cuentaRowArea = monRowArea = tomasRowArea = {};
            for (auto* b : cuentaButtons) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            for (auto* b : monButtons)    if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            for (auto* b : tomasButtons)  if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            pruebasLabelArea = {};
            projNameRowArea = projPathRowArea = {};
        }
        else if (onAudio)
        {
            midiArea = {};
            for (auto* b : midiModoButtons) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            midiModoRowArea = {};

            //  DOS COLUMNAS CUANDO LA TARJETA ES ANCHA Y BAJA.
            //
            //  Esta pagina pide 158 px de informacion mas cuatro filas de chips
            //  - buffer, frecuencia, idioma y carcasa -, o sea unos 350. Con el
            //  movil girado la tarjeta se queda en el 78% de 412, y despues del
            //  titulo y las pestanas quedan unos 200: las dos ultimas filas se
            //  iban al vacio. removeFromTop de un rectangulo agotado no falla,
            //  devuelve altura CERO, asi que los ocho chips de IDIOMA y CARCASA
            //  salian de 189x0 - existentes, invisibles e IMPOSIBLES DE PULSAR.
            //
            //  Medido en 915x412: 8 controles de altura cero en esta ficha, y el
            //  selector de idioma entre ellos. Girar el telefono dejaba la app
            //  sin forma de cambiar de idioma.
            //
            //  Apaisado, la tarjeta sobra de ancho -841 px- y falta de alto. Dos
            //  columnas cambian exactamente eso: la informacion a un lado, los
            //  cuatro chips al otro, y la altura que hace falta se parte por la
            //  mitad.
            const bool dosColumnas = dosColumnasSet;

            //  LAS TRES ACCIONES DE AUDIO, EN SU SECCION.
            //
            //  Colgaban del renglon del TITULO -lo que sobra a la derecha del
            //  nombre de la ficha- y de ahi salian dos cosas mal: en la pantalla
            //  ancha se leian como parte de la cabecera, pegadas a la x, y en la
            //  estrecha no cabian y bajaban a una fila propia, asi que la misma
            //  ficha tenia dos sitios distintos para lo mismo segun el telefono.
            //  Ahora es siempre una seccion de la pagina de AUDIO, que es lo que
            //  son: MEDIR mide la salida, CUADRAR la compensa y TEST manda un
            //  tono por ella.
            auto ponPruebas = [this] (juce::Rectangle<int>& donde)
            {
                donde.removeFromTop (Metrics::xs);
                donde.reduce (Metrics::panelSangria, 0);
                pruebasLabelArea = donde.removeFromTop (Metrics::bandaSubtitulo);
                auto fila = donde.removeFromTop (Metrics::hit);
                juce::TextButton* ab[3] = { &quantButton, &measureButton, &testButton };
                layoutModuleBar (fila, ab, 0, 3);
                //  El rotulo PRUEBAS y sus tres tapas son UNA cosa, igual que en
                //  el secuenciador el nombre y el mando que lleva debajo.
                setGrupos.add (pruebasLabelArea.getUnion (fila));
                donde.expand (Metrics::panelSangria, 0);
                donde.removeFromTop (Metrics::sm);
            };

            juce::Rectangle<int> columnaChips = inner;
            columnaChips.reduce (Metrics::panelSangria, 0);
            if (dosColumnas)
            {
                auto izda = inner.removeFromLeft (inner.getWidth() / 2 - Metrics::sm);
                inner.removeFromLeft (Metrics::sm);
                audioInfoArea = izda.removeFromTop (juce::jmin (altoAudioInfo(), izda.getHeight()));
                ponPruebas (izda);
                columnaChips = inner.reduced (Metrics::panelSangria, 0);
            }
            else
            {
                //  LO QUE NO PUEDE ENCOGER SE APARTA PRIMERO. El recuadro de
                //  AUDIO son 158 px de texto PINTADO: encoge sin que nadie se
                //  entere. Las cuatro filas de chips no, y en 280x653 la
                //  tarjeta tiene 485 px para 558 de contenido, asi que
                //  removeFromTop le daba a CARCASA lo que quedaba - ACERO y
                //  LACA a CERO de alto, existentes e imposibles de tocar.
                //  Es el mismo fallo que el TEMPO del secuenciador, contado en
                //  otro sitio.
                //  Y las tres pruebas cuentan como mueble que no encoge, igual
                //  que los chips: si no se restan aqui, el recuadro se queda
                //  con su altura entera y la fila de PRUEBAS se cae por abajo.
                const int chipsNecesarios = kFilasChipsAudio * (Metrics::hit + Metrics::xs)
                                          + (Metrics::sm - Metrics::xs)
                                          + Metrics::xs + 14 + Metrics::hit + Metrics::sm;
                audioInfoArea = inner.removeFromTop (
                                    juce::jlimit (0, altoAudioInfo(), inner.getHeight() - Metrics::xs - chipsNecesarios));
                inner.removeFromTop (Metrics::xs);
                ponPruebas (inner);
                columnaChips = inner.reduced (Metrics::panelSangria, 0);
            }

            //  Repartidos POR EL TEXTO QUE LLEVAN y no a partes iguales, y en
            //  dos filas cuando ni asi caben. `partir` viene de arriba, de
            //  donde se pidio la altura: decidirlo aqui otra vez con otro
            //  ancho es como una fila se queda con altura cero.
            auto chipRow = [this, &columnaChips] (juce::OwnedArray<Boton>& btns,
                                                  int labelW, bool partir)
            {
                juce::TextButton* arr[8] {};
                const int n = juce::jmin (8, btns.size());
                for (int i = 0; i < n; ++i) arr[i] = btns[i];

                auto row = columnaChips.removeFromTop (Metrics::hit);
                auto r = row;
                Lang::takeStart (r, labelW);
                //  Y EL AIRE DEL ROTULO, detras de su canalon. El canalon mide
                //  lo que pide MOVIMIENTO -58, ver Metrics::canalonSeccion- y
                //  el chip empezaba en el 58, o sea a CERO del rotulo cuando
                //  este lo llena: PEGADO en expo.py, cinco veces en tres
                //  pantallas. Cada texto lleva su marco de aire -`UiAudit::
                //  rotulo`-, y el chip empieza detras de el. Lo paga el chip,
                //  cuatro pixeles, y lo descuenta `anchoChip`, que es quien
                //  decide si la fila se parte.
                Lang::takeStart (r, Metrics::xs);

                //  CERO TAPAS ES UN CASO REAL: resized() corre desde el
                //  constructor -por retranslateUi- y ahi estas listas todavia
                //  estan vacias. layoutModuleBar pide el texto de la primera y
                //  la primera es un puntero nulo: la app se cerraba al
                //  arrancar, y la caja negra lo dijo en una linea, "CAIDA senal
                //  11 en arranque".
                if (n <= 0) { columnaChips.removeFromTop (Metrics::xs); return row; }

                if (! partir || n <= 2)
                {
                    layoutModuleBar (r, arr, 0, n);
                }
                else
                {
                    const int mitad = (n + 1) / 2;
                    layoutModuleBar (r, arr, 0, mitad);
                    columnaChips.removeFromTop (Metrics::xs);
                    auto row2 = columnaChips.removeFromTop (Metrics::hit);
                    auto r2 = row2;
                    Lang::takeStart (r2, labelW);
                    Lang::takeStart (r2, Metrics::xs);
                    layoutModuleBar (r2, arr + mitad, 0, n - mitad);
                    row = row.getUnion (row2);
                }
                columnaChips.removeFromTop (Metrics::xs);
                return row;
            };
            bufRowArea  = chipRow (bufButtons,  Metrics::canalonSeccion, false);
            rateRowArea = chipRow (rateButtons, Metrics::canalonSeccion, false);
            //  Y LA CUENTA ATRAS, en la misma columna y con el mismo canalon.
            //  Tres chips, no cuatro: son SIN, 1 y 2 - `armaCuentaAtras` admite
            //  hasta ocho compases y ofrecer ocho seria ofrecer siete que nadie
            //  usa. El clic no tiene chip porque su tapa ya existe en CANCION.
            //  LA FRONTERA ENTRE DOS GRUPOS ES `sm`, no el aire de fila. Las
            //  cinco filas iban a `xs` todas, y el panel de CUENTA/MONITOR/
            //  TOMAS crece `panelAireY` hacia arriba: el rotulo RELOJ quedaba
            //  a DOS pixeles de un panel que no es el suyo, que es lo que
            //  `PEGADO` canta en expo.py desde esta tanda -«que cada texto
            //  tenga su marco de aire»-. Con aparato, ademas, los dos paneles
            //  quedaban a cero, que es justo lo que Tests/maqueta.md dice de
            //  una frontera a `xs`. Contado en `wanted` y en `chipsNecesarios`.
            columnaChips.removeFromTop (Metrics::sm - Metrics::xs);
            cuentaRowArea = chipRow (cuentaButtons, Metrics::canalonSeccion, false);
            //  Y EL MONITOR, dos chips en la misma columna: es la otra mitad de
            //  «como se prepara una toma», y como la cuenta es una preferencia
            //  de la persona y de su aparato.
            monRowArea = chipRow (monButtons, Metrics::canalonSeccion, false);
            //  Y EL BANCO DE TOMAS, la tercera de la misma pregunta: donde cae
            //  lo que grabes. Cuatro chips, las mismas letras que la fila de
            //  bancos de la cara.
            tomasRowArea = chipRow (tomasButtons, Metrics::canalonSeccion, false);
            //  UN panel para las DOS, y no uno por fila: entre ellas hay
            //  `Metrics::xs` -cuatro- y dos paneles que se salen dos por lado
            //  dejan CERO de hueco, que se lee igual que no dibujar ninguno. Es
            //  el mismo intento fallido que ya esta contado aqui abajo para
            //  BUFER y RELOJ, y `Tests/paneles.py` lo canto en la primera
            //  corrida: PEGADOS 28.
            //
            //  Y ademas es la lectura correcta: las dos son «como se prepara
            //  una toma» -cuantos compases para coger aire y si te oyes por los
            //  cascos- contra el reloj del aparato de abajo.
            if (cuentaButtons.size() + monButtons.size() + tomasButtons.size() > 0)
                setGrupos.add (cuentaRowArea.getUnion (monRowArea).getUnion (tomasRowArea));
            //  UN panel para las dos filas y no uno por fila, que fue el primer
            //  intento y salio igual que no dibujar nada: entre BUFER y RELOJ
            //  hay Metrics::xs -cuatro- y el panel se sale dos por arriba y dos
            //  por abajo, asi que los dos se TOCABAN y se leian como una losa.
            //  Es el mismo fallo que ya costo un intento en el secuenciador,
            //  alli con cuatro pixeles por lado en vez de dos.
            //
            //  Y ademas es la lectura correcta: los dos son el reloj del
            //  aparato -cuanto tarda en contestar y a que velocidad va- contra
            //  las tres PRUEBAS de arriba, que son cosas que se HACEN.
            //  Y SOLO SI HAY CHIPS QUE ENVOLVER. Sin dispositivo de audio las
            //  dos listas estan vacias -chipRow devuelve la fila igual, que es
            //  correcto: el renglon existe- y quedaba una losa de 88 px detras
            //  de dos rotulos y de nada mas. Un panel dice "estos van juntos";
            //  sin estos, no dice nada. Lo saco Tests/paneles.py como VACIO en
            //  28 corridas.
            if (bufButtons.size() + rateButtons.size() > 0)
                setGrupos.add (bufRowArea.getUnion (rateRowArea));
            //  IDIOMA y CARCASA viven ahora en su pagina.
            langRowArea = skinRowArea = movRowArea = {};
            projNameRowArea = projPathRowArea = {};
        }
        else if (onAsp)
        {
            //  LA PAGINA DE ASPECTO: el idioma y la carcasa, que es lo unico
            //  de esta ficha que cambia como SE VE la maquina. Estaban en AUDIO
            //  al lado del reloj y del bufer porque ahi habia sitio.
            midiArea = audioInfoArea = bufRowArea = rateRowArea = cuentaRowArea = monRowArea = tomasRowArea = {};
            for (auto* b : cuentaButtons) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            for (auto* b : monButtons)    if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            for (auto* b : tomasButtons)  if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            //  Y los dos de como se lee el MIDI: apagar Y vaciar los limites,
            //  que es el fallo de las tapas de banco -un componente invisible
            //  que conserva sus coordenadas sigue estando ahi para todo lo que
            //  mida geometria-.
            for (auto* b : midiModoButtons) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
            midiModoRowArea = {};
            pruebasLabelArea = {};
            projNameRowArea = projPathRowArea = {};

            //  Y LA COLUMNA SE METE LA SANGRIA DEL PANEL: cada fila de chips
            //  es un grupo y el panel se pinta `panelAireX` por fuera de ella,
            //  asi que si la fila ocupa la columna de contenido entera el color
            //  nace pegado al primer chip. Ver Metrics::panelSangria.
            juce::Rectangle<int> columnaChips = inner;
            columnaChips.reduce (Metrics::panelSangria, 0);
            auto chipRow = [this, &columnaChips] (juce::OwnedArray<Boton>& btns,
                                                  int labelW, bool partir)
            {
                juce::TextButton* arr[8] {};
                const int n = juce::jmin (8, btns.size());
                for (int i = 0; i < n; ++i) arr[i] = btns[i];

                auto row = columnaChips.removeFromTop (Metrics::hit);
                auto r = row;
                Lang::takeStart (r, labelW);
                //  El aire del rotulo detras del canalon: ver la misma fila
                //  en la pagina de AUDIO.
                Lang::takeStart (r, Metrics::xs);
                //  Cero tapas es un caso real: resized() corre desde el
                //  constructor y estas listas estan vacias. Ver el mismo
                //  guardia en la pagina de AUDIO.
                if (n <= 0) { columnaChips.removeFromTop (Metrics::xs); return row; }

                if (! partir || n <= 2)
                {
                    layoutModuleBar (r, arr, 0, n);
                }
                else
                {
                    const int mitad = (n + 1) / 2;
                    layoutModuleBar (r, arr, 0, mitad);
                    columnaChips.removeFromTop (Metrics::xs);
                    auto row2 = columnaChips.removeFromTop (Metrics::hit);
                    auto r2 = row2;
                    Lang::takeStart (r2, labelW);
                    Lang::takeStart (r2, Metrics::xs);
                    layoutModuleBar (r2, arr + mitad, 0, n - mitad);
                    row = row.getUnion (row2);
                }
                columnaChips.removeFromTop (Metrics::xs);
                return row;
            };
            langRowArea = chipRow (langButtons, Metrics::canalonSeccion, partirLang);
            skinRowArea = chipRow (skinButtons, Metrics::canalonSeccion, partirSkin);
            movRowArea  = chipRow (movButtons,  Metrics::canalonSeccion, partirMov);
            //  Y ESTA PAGINA SIGUE SIN PANELES con tres filas por lo mismo que
            //  con dos: son filas de la MISMA pregunta -como se ve la maquina-
            //  asi que un panel las cubriria todas, y eso agrupa exactamente lo
            //  mismo que no dibujar nada. Un panel dice "estos van juntos y
            //  esos no", y aqui sigue sin haber esos.
        }
        //  Y ESTA RAMA ES LA DE PROYECTOS, dicho con su nombre.
        //
        //  Era el `else` final de la cadena, asi que la quinta pagina -GESTOS-
        //  caia dentro y HEREDABA su maquetado entero: los dos paneles de
        //  PROYECTOS se pintaban encima de la lista de gestos, que es la queja
        //  «como tambien en el apartado de ayuda». Lo que se veia eran dos
        //  renglones con banda, cuatro sin y tres con, y la banda no significa
        //  NADA: es un grupo de otra pagina. Los controles si estaban
        //  apagados -`muestra` los apaga y les vacia los limites- pero un panel
        //  no es un control: es un rectangulo que `resized()` publica y que
        //  `paintContent` pinta, y nadie lo apagaba. `onProj` ya estaba
        //  calculado desde siempre y no se usaba de guardia.
        else if (onProj)
        {
            midiArea = {};
            skinRowArea = {};
            //  Las dos filas del nombre y la ruta se meten la sangria del
            //  panel; ver Metrics::panelSangria.
            inner.reduce (Metrics::panelSangria, 0);
            projNameRowArea = inner.removeFromTop (Metrics::hit);
            {
                auto r = projNameRowArea;
                Lang::takeStart (r, Metrics::canalonSeccion);
                //  Aire SOLO a los lados. El renglon mide Metrics::hit -40, el
                //  minimo- y quitarle cuatro por arriba y cuatro por abajo
                //  dejaba la caja donde se escribe el nombre del proyecto en
                //  32: es el mismo reduced (x, n) que ya costo las tapas de la
                //  mesa y las de la cadena.
                projNameBox.setBounds (r.reduced (Metrics::aireTapa, 0));
            }
            //  Y LA RUTA CON SU MARCO DE AIRE: iba pegada a la caja del
            //  nombre -cero pixeles- y un texto a cero de una caja se lee como
            //  parte de la caja. Es la regla PEGADO de expo.py. Contado en
            //  `wanted`.
            inner.removeFromTop (Metrics::xs);
            projPathRowArea = inner.removeFromTop (Metrics::bandaSubtitulo);
            //  El nombre del proyecto y la ruta donde vive son UNA cosa; las
            //  tapas de abajo, otra. Sin panel, la caja de escribir se leia como
            //  una fila mas de la lista que hay debajo.
            setGrupos.add (projNameRowArea.getUnion (projPathRowArea));
            inner.expand (Metrics::panelSangria, 0);
            inner.removeFromTop (Metrics::sm);

            inner.reduce (Metrics::panelSangria, 0);
            const int gAcciones = inner.getBottom();
            if (copiaJunta)
            {
                juce::TextButton* pc[4] = { &projExportButton, &projKitButton, &projZipButton, &projImportButton };
                layoutModuleBar (inner.removeFromBottom (Metrics::btn), pc, 0, 4);
            }
            else
            {
                //  android#2: ZIP e IMPORTAR en su fila; cuatro en una cortaban a 280.
                auto copia = inner.removeFromBottom (Metrics::btn);
                juce::TextButton* pc[2] = { &projZipButton, &projImportButton };
                layoutModuleBar (copia, pc, 0, 2);
                inner.removeFromBottom (Metrics::xs);
                auto fila = inner.removeFromBottom (Metrics::btn);
                juce::TextButton* pe[2] = { &projExportButton, &projKitButton };
                layoutModuleBar (fila, pe, 0, 2);
            }
            inner.removeFromBottom (Metrics::xs);

            //  Repartidas POR EL TEXTO y no a cuartos: en 280x653 a cada una le
            //  tocaban 43 px y "GUARDAR" pide 52, asi que salia cortada y
            //  BORRAR apretada. Es la misma barra que usan los modulos.
            {
                auto actions = inner.removeFromBottom (Metrics::btn);
                juce::TextButton* pa[4] = { &projSaveButton, &projLoadButton,
                                            &projNewButton,  &projDeleteButton };
                juce::TextButton* pn[3] = { &nuevoVacioBtn, &nuevoKitBtn, &nuevoNoBtn };
                if (eligiendoNuevo) layoutModuleBar (actions, pn, 0, 3);
                else                layoutModuleBar (actions, pa, 0, 4);
            }
            setGrupos.add ({ inner.getX(), inner.getBottom(),
                             inner.getWidth(), gAcciones - inner.getBottom() });
            inner.expand (Metrics::panelSangria, 0);
            inner.removeFromBottom (Metrics::sm);

            projList.setBounds (inner);
            projVacio.setBounds (inner.withTrimmedTop (projList.getRowHeight()));
            bufRowArea = rateRowArea = langRowArea = movRowArea = audioInfoArea = {};
        }
        else
        {
            //  GESTOS. La lista es pintada -no hay un solo control que colocar-
            //  asi que esta rama existe para VACIAR: sin ella, las bandas de la
            //  pagina anterior se quedan publicadas y se pintan encima.
            midiArea = skinRowArea = {};
            projNameRowArea = projPathRowArea = {};
            bufRowArea = rateRowArea = langRowArea = movRowArea = audioInfoArea = {};
            projList.setBounds ({});
        }
    }
}

void MainComponent::maquetaExport()
{
    // EXPORT sheet: what will be rendered, then the two products.
    {
        //  Con la fila de CAMBIAR contada: pedir sin ella y colocarla igual es
        //  como una fila se queda con altura cero, que en esta app ya tiene
        //  nombre y medidas.
        //  Y CON LA FILA DE EN VIVO CONTADA, por lo mismo. El banco lo canto en
        //  la primera corrida: la tapa salia a 28 px de alto en las siete
        //  pantallas -pedida sin ella, `removeFromBottom` devuelve lo que
        //  queda- o sea 28 TOUCH nuevos de un solo control.
        //  Y LA CABECERA PEDIDA ES LA QUE SE COLOCA: pedia 32 y dos lineas mas
        //  abajo coloca `Metrics::hit`, o sea ocho pixeles que la tarjeta no
        //  sabia que iba a ocupar.
        //  Con las DOS filas de carpetas contadas -cuatro tapas a dos por
        //  fila-, que es la leccion que esta misma ficha ya lleva escrita dos
        //  veces aqui arriba: pedir sin una fila y colocarla igual es como una
        //  fila se queda con altura cero.
        //  Y SIN PEDIR DE MAS: una fila y dos aires que ya no se colocan dejaban 64 px muertos en medio.
        auto inner = sheetFromBottom (exportSheet, Metrics::hit + kExportBloque + Metrics::sm
                                                     + (Metrics::hit + Metrics::sm) * 2
                                                     + Metrics::hit + Metrics::sm + Metrics::btn + Ficha::marco);
        exportGrupos.clear();

        auto titleRow = inner.removeFromTop (Metrics::hit);
        exportCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));

        inner.removeFromTop (kExportBloque);   // pintado: fuente, duracion, pistas, destino y la ayuda
        //  Y SU MARCO DE AIRE, que el texto pintado no tenia. Del telefono,
        //  con la foto de la ayuda pisando el panel de las carpetas: «el error
        //  es que el texto no tiene un marco, con lo cual la seccion de los
        //  cuatro botones no entiende que tiene que respetar ese aire; que
        //  cada texto tenga su marco de aire». El bloque pintado acababa
        //  JUSTO donde empezaba el panel -cero pixeles- y un rotulo pegado a
        //  una caja se lee como parte de la caja. Es la regla PEGADO de
        //  `Tests/expo.py`, que desde esta tanda la pide para todos.
        inner.removeFromTop (Metrics::sm);

        //  LAS CUATRO CARPETAS, A DOS POR FILA Y A TODO EL ANCHO.
        //
        //  Estaban en cuatro filas de UNA tapa a un tercio del ancho, pegadas
        //  a la derecha: la de CAMBIAR se puso asi para quedar al lado de la
        //  linea pintada del destino, y las tres que llegaron despues copiaron
        //  el reparto. El resultado, visto en la foto desde el telefono: «los
        //  cuatro botones a la derecha y el hueco a la izquierda, ¿por que?».
        //  No habia por que: era una maqueta de una tapa repetida cuatro
        //  veces. Ahora son un panel de dos filas de dos, a todo el ancho de
        //  la ficha y con la sangria de panel que ya llevan las dos filas de
        //  abajo, y la tapa del rebote se llama REBOTE y no CAMBIAR, que al
        //  lado de PROYECTOS, SONIDOS y KITS tiene que decir QUE carpeta es.
        //  Dos filas en vez de cuatro: la ficha pide 96 px menos.
        {
            inner.reduce (Metrics::panelSangria, 0);
            juce::TextButton* c1[2] = { &exportDirBtn, &projDirBtn };
            juce::TextButton* c2[2] = { &samplesDirBtn, &kitsDirBtn };
            for (auto* b : { &exportDirBtn, &projDirBtn, &samplesDirBtn, &kitsDirBtn })
                b->setVisible (true);
            auto f1 = inner.removeFromTop (Metrics::hit);
            layoutModuleBar (f1, c1, 0, 2);
            inner.removeFromTop (Metrics::sm);
            auto f2 = inner.removeFromTop (Metrics::hit);
            layoutModuleBar (f2, c2, 0, 2);
            exportGrupos.add (f1.getUnion (f2));
            inner.expand (Metrics::panelSangria, 0);
            inner.removeFromTop (Metrics::sm);
        }

        //  Las dos filas de abajo son el panel de esta ficha, asi que se meten
        //  la sangria: ver Metrics::panelSangria.
        inner.reduce (Metrics::panelSangria, 0);
        auto row = inner.removeFromBottom (Metrics::btn);
        exportCancelButton.setBounds (row);
        //  Y EL REBOTE EN VIVO, en su PROPIA fila justo encima. MASTER y PISTAS
        //  son dos PRODUCTOS del mismo rebote offline; esto es otro MODO, y una
        //  cuarta palabra en esa fila le quitaria ancho a las tres que ya estan
        //  medidas -se reparten por el texto-.
        {
            //  EL AIRE SE QUITA ANTES DE LA FILA Y NO DESPUES, que con
            //  `removeFromBottom` es lo que decide de que LADO cae.
            //
            //  Estaba escrito al reves y el resultado eran DOS PIXELES entre EN
            //  VIVO y la fila de WAV / MASTER / PISTAS, en las siete pantallas y
            //  los cuatro idiomas -medido: 28 huecos de 2 px, el unico numero
            //  escrito a mano fuera de la escala que quedaba en toda la app-.
            //  Los ocho se estaban gastando por ARRIBA, entre EN VIVO y lo que
            //  hubiera encima, donde ya hay hueco de sobra.
            //
            //  Y dos pixeles no es poco aire: es el fallo que `Metrics::gap`
            //  describe en su propio comentario -«two things that touch read as
            //  one thing»-. Cuatro tapas de accion pegadas se leen como una sola
            //  barra de cuatro celdas, y EN VIVO no es una cuarta forma de
            //  exportar: es otro MODO, que es justo lo que el parrafo de abajo
            //  dice que hay que poder distinguir.
            //
            //  El presupuesto no cambia -el `sm` se pedia y se sigue pidiendo-,
            //  solo de que lado del renglon cae.
            inner.removeFromBottom (Metrics::sm);
            auto fila = inner.removeFromBottom (Metrics::hit);
            //  Y COMPARTIR COMPARTE ESTA FILA, que es la unica forma de meterlo
            //  sin fila propia: la ficha ya pide Metrics::hit*4 + btn*2 + sm*4 y
            //  en 915x412 la tarjeta da 370 px para 432 pedidos -lo que falta se
            //  lo come lo ultimo que se maqueta, que ya costo una vez EN VIVO a
            //  809x6-. Solo esta cuando hay un `content://` que mandar, asi que
            //  la fila es de UNA tapa mientras no haya rebote publicado y de dos
            //  justo despues: el reparto se pide por lo que se ve, no por lo
            //  declarado.
            //  Y LA FUENTE DELANTE: PATRON o CANCION, elegida aqui mismo
            //  (feria 2026-10, J5). Comparte la fila y no pide altura.
            juce::TextButton* lb[4] = { &exportFuenteBtn, &exportNivelBtn, &exportLiveButton, &exportShareBtn };
            const int cuantas = exportShareBtn.isVisible() ? 4 : 3;
            if (! exportShareBtn.isVisible()) exportShareBtn.setBounds ({});
            layoutModuleBar (fila, lb, 0, cuantas);
            //  Y LA FILA DECIDE EL DIBUJO DE GOLPE: PATRON lo tiene y EN VIVO
            //  y COMPARTIR no, y una fila con una tapa dibujada y otra sin
            //  dibujo se lee como una tapa a la que le falta algo (planos.py,
            //  HUECO). filaDeIconos no sirve: salta las que no piden dibujo.
            bool todas = true;
            for (int i = 0; i < cuantas; ++i)
                todas = todas && (int) lb[i]->getProperties().getWithDefault ("icono", 0) != 0;
            for (int i = 0; i < cuantas; ++i)
                if (todas) lb[i]->getProperties().remove ("sinIcono");
                else       lb[i]->getProperties().set ("sinIcono", 1);
        }
        //  Tres tapas: el formato primero porque se elige ANTES de decidir si
        //  es master o pistas, y repartidas por el texto - "PISTAS" y "MASTER"
        //  no miden lo mismo que "WAV".
        {
            juce::TextButton* eb[3] = { &exportFmtBtn, &exportMasterButton, &exportStemsButton };
            layoutModuleBar (row, eb, 4, 3);
        }

        //  Y LAS DOS FILAS DE ABAJO EN UN SOLO PANEL, que es el intento fallido
        //  que esta casa ya escribio tres veces -los tres de la tira del paso y
        //  el par MONITOR/CUENTA de AJUSTES-: entre ellas hay `Metrics::sm` y
        //  cada panel se sale `panelAireY` por lado, asi que dos saldrian
        //  TOCANDOSE, que se lee igual que no dibujar ninguno. Y ademas es la
        //  lectura buena: el formato, el master, las pistas y el rebote en vivo
        //  son todos «como sale el fichero». CANCELAR se queda fuera porque no
        //  es una forma de exportar, es no hacerlo.
        {
            auto fila = row;
            for (auto* b : { (juce::Component*) &exportLiveButton, (juce::Component*) &exportNivelBtn, (juce::Component*) &exportFuenteBtn })
                if (b->isVisible() && ! b->getBounds().isEmpty())
                    fila = fila.getUnion (b->getBounds());
            if (! fila.isEmpty()) exportGrupos.add (fila);
        }
        inner.expand (Metrics::panelSangria, 0);
    }
}

void MainComponent::maquetaRack()
{
    // RACK sheet: which pad, and how much of it reaches each effect.
    {
        const int chipRowH = Metrics::hit;
        //  sheetFromBottom takes the card's OUTER height and hands back the
        //  inside, so the vertical margin it removes has to be part of what we
        //  ask for - without it the last send row fell off the bottom edge.
        //  LA FILA SE QUEDA COMO ESTABA, y eso es una vuelta atras medida.
        //
        //  La miniatura de un efecto estuvo aqui una tanda: la fila crecia a 74
        //  px y la mitad derecha se partia en horizontal. Se deshizo mirando la
        //  foto — el dibujo quedaba flotando encima del fader, sin alinear con
        //  el canalon, y la fila entera perdia el orden que tenia. Y ademas el
        //  sitio era el equivocado: lo que dice QUE ES un efecto va donde el EQ
        //  ya lo dice, o sea en el PLATO. Ver FxMini.h y layoutFace.
        //  PERO GANA UNA TAPA MAS, que es la del preset, y EN LA MISMA FILA.
        //
        //  Y no es la vuelta de aquella miniatura: aquello era un DIBUJO
        //  flotando sobre el fader, sin alinear con el canalon y sin poderse
        //  tocar. Esto es una TAPA en la hilera, con el dedo entero de alto y
        //  su sitio contado en el reparto.
        //
        //  Estuvo media tanda en un SEGUNDO renglon de lado a lado, y eso
        //  costaba 48 px por fila -de 48 a 96, 288 px de ficha- y dejaba un
        //  hueco vacio por cada ranura sin efecto. No hacia falta: medido en
        //  280x653 la fila reparte 215 px y, quitado el canalon -54- y la tapa
        //  de apagar -42-, quedan 119 para el fader, de los que 44 son el
        //  cuadrito del numero. Lo que se le quita al fader es RECORRIDO, y el
        //  recorrido es lo que sobra: de 0 a 100 en 75 px se anda con el mismo
        //  dedo que en 31, mientras que el hueco de un segundo renglon no se
        //  recupera.
        //
        //  Y EL NUMERO SE DERIVA. `48` estaba escrito a mano y es
        //  `hit + 2*halfGap`: el dedo y el aire que la fila le deja por arriba
        //  y por abajo.
        const int filaFx = Metrics::hit + 2 * Metrics::halfGap;

        //  Y LA CABECERA RESERVA LO QUE SE PINTA.
        //
        //  Reservaba `Metrics::hit` para el titulo y 14 px mas «painted: which
        //  pad this is», y el pintor dibuja el titulo en 0..16 y la ayuda en
        //  16..30 — o sea los dos DENTRO del renglon de 40, con la banda de 14
        //  vacia debajo. No solapaba nada -por eso TAPADO daba 0- y son catorce
        //  pixeles muertos con la reserva en un sitio y el dibujo en otro, que
        //  es exactamente como se acaba pintando encima de algo. La cruz mide
        //  un dedo y manda sobre el alto de la banda; el texto cabe debajo.
        const int cabecera = juce::jmax (Metrics::hit, 16 + 14);
        auto inner = sheetFromBottom (rackSheet, Ficha::marco + cabecera
                                                   + (chipRowH + Metrics::xs) * 4
                                                   + Metrics::hit + Metrics::xs
                                                   + Metrics::sm + kNumRanuras * filaFx + Metrics::sm);
        auto titleRow = inner.removeFromTop (cabecera);
        rackCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));

        //  CUATRO POR CUATRO, COMO LA CARA. El rack elige un pad del banco que
        //  esta en pantalla; los otros cuarenta y ocho se esconden en vez de
        //  colocarse, que el rack es "cual de ESTOS dieciseis estoy mandando"
        //  y no un directorio.
        //
        //  Eran dos filas de ocho y en 280 px le tocaban 26 px de ancho a cada
        //  tapa - dos tercios de un dedo, y no hay reparto que lo arregle: ocho
        //  por cuarenta son 320 y la tarjeta mide 225. En cuatro por cuatro
        //  cada una pasa a 56, y ademas queda con la MISMA forma que la rejilla
        //  de pads de la cara, asi que el numero 07 esta donde la mano ya sabe.
        //  Cuesta dos filas mas, que con la ficha desplazandose no duelen.
        //
        //  Y de abajo arriba, tambien como la cara: el 01 abajo a la izquierda.
        //  Numerar al reves aqui seria un mapa distinto del mismo instrumento.
        //
        //  LAS DOS MITADES -apagar Y vaciar-: esconder sin vaciar es media
        //  regla, y con treinta y dos tapas en dieciseis celdas las dieciseis
        //  que no salen conservarian las coordenadas de la pasada anterior.
        for (auto* b : rackPadBtns) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }

        for (int r = 0; r < 4; ++r)
        {
            auto row = inner.removeFromTop (chipRowH);
            const int w = row.getWidth() / 4;
            for (int c = 0; c < 4; ++c)
            {
                //  CON SU BANCO, y el MISMO indice que la rejilla de EL PAD:
                //  el canal elegido es uno solo, asi que un banco por selector
                //  dejaria el rack enseñando del 1 al 16 despues de mover un pad
                //  al canal 20 -o sea el elegido fuera de la rejilla-.
                const int i = canalBanco * kCanalesPorBanco + (3 - r) * 4 + c;
                rackPadBtns[i]->setVisible (true);
                //  Sin aire VERTICAL: la fila ya mide Metrics::hit y quitarle
                //  un pixel por arriba y otro por abajo deja las tapas dos por
                //  debajo del dedo minimo para ganar un hueco que la fila de al
                //  lado ya paga con Metrics::xs. Es el mismo reduced (x, n) que
                //  costo 656 tapas en la cara.
                rackPadBtns[i]->setBounds ((c < 3 ? row.removeFromLeft (w) : row)
                                               .reduced (Metrics::aireTapaDensa, 0));
            }
            inner.removeFromTop (Metrics::xs);
        }

        {
            auto bancos = inner.removeFromTop (Metrics::hit);
            const int w = bancos.getWidth() / kNumCanalBancos;
            for (int b = 0; b < kNumCanalBancos; ++b)
                rackBankBtns[b]->setBounds ((b < kNumCanalBancos - 1 ? bancos.removeFromLeft (w) : bancos)
                                              .reduced (Metrics::aireTapaDensa, 0));
            inner.removeFromTop (Metrics::xs);
        }
        inner.removeFromTop (Metrics::sm);

        //  The name of the effect is painted in the gutter, so the fader gets
        //  the width instead of a label component competing for it.
        //
        //  Y EN DOS COLUMNAS CUANDO NO CABEN LOS SEIS.
        //
        //  Seis filas de 48 son 288 px, y con el telefono girado la tarjeta se
        //  queda en 321 menos titulo, nombre y las dos filas de pads: los tres
        //  ultimos envios salian de 751x0. Un fader de altura cero es un fader
        //  que no existe - medido, tres de seis - y ademas ancho: 751 px de
        //  ancho para un mando que no se puede tocar, mientras la tarjeta sobra
        //  de anchura por los dos lados.
        //
        //  Tres y tres. Lo que falta de alto lo hay de ancho, que es lo mismo
        //  que hace la pagina de AUDIO y lo que hace la cara con wideFace.
        //  (`filaFx` se decide arriba, junto a lo que la tarjeta pide: quien
        //  reserva y quien coloca tienen que contar lo mismo.)

        //  UNA FILA DEL RACK: el canalon a la izquierda -que desde esta tanda
        //  es una TAPA y no texto pintado, porque es la puerta al menu de la
        //  ranura- y el fader con lo que queda.
        //
        //  Seis pixeles arriba y abajo de una fila de 48 dejan el fader en 36,
        //  cuatro por debajo del dedo. El aire entre filas ya lo da la fila
        //  siguiente; el que se le quita al control sale del control.
        auto colocaFilaRack = [this] (int s, juce::Rectangle<int> fila)
        {
            auto row = fila;
            //  siglas#: el nombre entero, y lo paga el fader hasta dejarle un tercio de la fila.
            int pideNombre = 54;
            for (auto* b : rackSlotBtns) if (b != nullptr) pideNombre = juce::jmax (pideNombre, ZatiLookAndFeel::anchoJusto (*b, Metrics::hit));
            //  Y en una fila estrecha, la sigla: con el nombre, el fader de 280 px se quedaba en 25.
            rackNombres = fila.getWidth() >= 300;
            if (const int fx = enRanura (s); fx >= 0 && rackSlotBtns[s] != nullptr)
                rackSlotBtns[s]->setButtonText (rackNombres ? T (nombreLargoFx (fx)) : juce::String (fxDefs[fx].name));
            auto canalon = Lang::takeStart (row, rackNombres ? juce::jmin (pideNombre, fila.getWidth() * 36 / 100) : 54);
            if (rackSlotBtns[s] != nullptr)
                rackSlotBtns[s]->setBounds (canalon.reduced (Metrics::aireTapaDensa, Metrics::halfGap));
            //  Y LA TAPA DE APAGAR, entre el canalon y el fader.
            //
            //  Lo que cuesta sale del FADER y no del canalon, que es donde
            //  sobra ancho: medido, en 412x915 el fader pasa de 289 px a 245 y
            //  en la tarjeta mas estrecha de 157 a 113 — sigue muy por encima
            //  del dedo, que es lo que `expo.py` mide. Quitarselo al canalon
            //  habria dejado «FLT» sin sitio para su dibujo, que es la mitad de
            //  lo que esa tapa dice.
            //  Y DOS PIXELES MAS DE LOS QUE MIDE EL DEDO, que es lo que el
            //  `reduced (1, 4)` de abajo se lleva: pedir `Metrics::hit` clavado
            //  deja la tapa en 38 y el banco lo canta -medido, 38x40-. Es el
            //  mismo `reduced` que ya cuesta dos pixeles en el canalon, contado
            //  donde se PIDE y no donde se coloca.
            auto mute = Lang::takeStart (row, Metrics::hit + 2);
            if (rackMuteBtns[s] != nullptr)
                rackMuteBtns[s]->setBounds (mute.reduced (Metrics::aireTapaDensa, Metrics::halfGap));

            //  Y LA TAPA DEL PRESET, entre la de apagar y el fader.
            //
            //  Aqui y no al final de la fila: el fader y su cuadrito del numero
            //  son UN mando -el mando y lo que marca-, y meter una tapa entre
            //  los dos los separa. A la izquierda queda la hilera de tapas
            //  -que efecto, encendido, que preset- y a la derecha el mando con
            //  su lectura, que es como se lee la fila de un mezclador.
            //
            //  EL ANCHO SE DERIVA DE LO QUE SOBRA, con suelo y techo:
            //    · suelo `hit + xs` = 44, que es justo lo que mide el cuadrito
            //      del numero del fader (linea 943). Los dos visores de la fila
            //      miden lo mismo por construccion, y 44 es el dedo mas el aire
            //      mas pequeno, no un numero elegido.
            //    · techo `btn * 2` = 88, que es donde cabe el nombre mas largo
            //      de la tabla -«SUB CENTRO», diez letras-: darle mas es
            //      recorrido de fader tirado.
            //    · y entre medias, un TERCIO de lo que le quedaba al fader, que
            //      es lo que reparte igual de bien en 280 -119/3, al suelo- que
            //      en 412 -241/3 = 80- sin escribir una talla por pantalla.
            //
            //  APAGADA Y VACIADA cuando la ranura no tiene efecto, las dos
            //  cosas: un control encendido y de 0x0 pasa las ocho reglas de
            //  geometria sin rozarlas. Quien decide si se ve es
            //  `refrescaRanuras`; aqui solo se le dan -o se le quitan- los
            //  limites, que es el mismo reparto que el plato y su curva.
            if (auto* pb = (s < rackPresetBtns.size() ? rackPresetBtns[s] : nullptr))
            {
                if (pb->isVisible())
                {
                    const int anchoPreset = juce::jlimit (Metrics::hit + Metrics::xs,
                                                          Metrics::btn * 2,
                                                          row.getWidth() / 3);
                    pb->setBounds (Lang::takeStart (row, anchoPreset)
                                       .reduced (Metrics::aireTapaDensa, Metrics::halfGap));
                    //  Y CON EL ANCHO YA PUESTO, que rotule lo que quepa: el
                    //  nombre del preset donde entra y su numero donde no.
                    //  Esto es lo unico que puede decidirlo aqui, porque el
                    //  ancho sale del reparto de esta misma fila.
                    if (const int fx = enRanura (s); fx >= 0)
                        rotulaFxPreset (*pb, fx);
                }
                else
                    pb->setBounds ({});
            }

            if (rackSends[s] != nullptr)
                rackSends[s]->setBounds (row.reduced (Metrics::aireTapaDensa, Metrics::halfGap));
        };
        const bool dosCol = inner.getWidth() >= 560 && inner.getHeight() < kNumRanuras * filaFx;
        if (dosCol)
        {
            auto izda = inner.removeFromLeft (inner.getWidth() / 2 - Metrics::sm);
            inner.removeFromLeft (Metrics::sm);
            for (int f = 0; f < kNumRanuras; ++f)
            {
                auto& col = (f < kNumRanuras / 2) ? izda : inner;
                auto row = col.removeFromTop (filaFx);
                colocaFilaRack (f, row);
            }
        }
        else
        {
            for (int f = 0; f < kNumRanuras; ++f)
            {
                auto row = inner.removeFromTop (filaFx);
                colocaFilaRack (f, row);
            }
        }
    }
}

void MainComponent::maquetaInst()
{
    //  INSTRUMENTOS: el pack, la rejilla de dieciseis y una linea que dice
    //  donde va a caer lo que se toque.
    {
        const int filaPack = Metrics::hit;
        const int filaInst = Metrics::hit;
        //  UNA LISTA Y NO UNA REJILLA, que es lo que el banco corrigio.
        //
        //  Empezo en cuatro por cuatro copiando el selector del RACK y la cara,
        //  y esa forma es para NUMEROS: el 07 esta donde la mano ya sabe porque
        //  ocupa una posicion, no porque se lea. Un instrumento es una PALABRA,
        //  y en 360x640 una celda de esa rejilla mide 62 px: "ELECTRIC PIANO"
        //  pide 120. Medido: 121 rotulos CORTADOS y 61 apretones nuevos, o sea
        //  el arreglo de maquetado que esta casa ya ha rechazado dos veces -
        //  cambiar un apreton por un corte no es un arreglo.
        //
        //  De ancho entero, hasta la pantalla mas estrecha da 217 px, y una
        //  lista de nombres se lee de arriba abajo. Sale mas alta que la
        //  tarjeta y por eso esta ficha se desplaza.
        const int cuantos = (instPack >= 0 && instPack < (int) instCatalogo.size())
                                ? (int) instCatalogo[(size_t) instPack].instr.size() : 0;

        //  REJILLA O LISTA, y no es una preferencia: son dos cosas distintas.
        //
        //  Un instrumento de SINTES va a UN pad, asi que el menu puede tener la
        //  forma del sitio donde va - la rejilla de pads - y encima se elige el
        //  destino tocandolo. Un pack de disco o un banco de fabrica van a un
        //  banco ENTERO: no hay un pad por instrumento que enseñar, sus nombres
        //  no caben en una celda de 56 px y no tienen dibujo que los sustituya.
        //  Esos se quedan en lista, que es donde un nombre se lee.
        const bool rejilla = (instPack >= 0 && instPack < (int) instCatalogo.size())
                          && ! instCatalogo[(size_t) instPack].instr.empty()
                          && instCatalogo[(size_t) instPack].instr[0].familiaSintes >= 0;

        const int filas = juce::jmax (1, cuantos);
        const int alto4x4 = (Metrics::hit + Metrics::xs) * 4;
        //  Y LA DE LOS INSTRUMENTOS, EN DOS COLUMNAS DE OCHO.
        //
        //  Con la palabra al lado del dibujo no cabe en cuatro columnas y no es
        //  cuestion de apretarla: en 412x915 la celda de cuatro mide 84 px, su
        //  caja de rotulo 74, y "CUERDA PULS" pide 83 - o sea que el nombre no
        //  entra AUNQUE se caiga el dibujo. Por eso las dieciseis salian mudas.
        //  En dos columnas la celda pasa a 173 px y la caja a 163: el nombre
        //  entero, el dibujo de 18 al lado y 76 px de sobra. Cuesta cuatro
        //  filas mas, que es alto y no ancho, y esta ficha ya se desplaza.
        //  Y CUATRO BANDAS DE CATEGORIA repartidas entre las ocho filas: las
        //  veinticuatro familias van por tipo -ver `Sintes::ordenDeMenu`- y una
        //  lista agrupada sin rotulo de grupo es una lista barajada de otra
        //  forma. Cada banda cuesta lo que un titulo de seccion.
        const int altoCat  = Metrics::bandaTitulo + Metrics::xs;
        //  Y LAS FILAS SALEN DE LAS FAMILIAS, no de un ocho escrito a mano.
        //
        //  Veinticuatro familias en dos columnas son DOCE filas, y aqui habia
        //  ocho: se reservaban 432 px para 608 de contenido, o sea 176 px -
        //  cuatro filas- de menos, que es exactamente la cuarta categoria. Con
        //  el ocho, subir de 16 a 24 familias cambiaba el catalogo y no la
        //  ficha, que es como se puede tener 384 sonidos y ver 16.
        const int alto2col = (Metrics::hit + Metrics::xs) * (Sintes::kFamilias / 2)
                                + altoCat * Sintes::kCategorias;
        auto inner = sheetFromBottom (instSheet, Ficha::cromo + filaPack
                                                   + Metrics::sm
                                                   + (rejilla ? (Metrics::hit + Metrics::sm
                                                                 + alto4x4 + Metrics::md + alto2col)
                                                              : (filaInst + Metrics::xs) * filas)
                                                   + Ficha::pie (2));
        auto titleRow = inner.removeFromTop (Metrics::hit);
        instCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                       .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        //  LA BANDA DEL TITULO LA PUBLICA EL MAQUETADO, no la rehace el pintor.
        //
        //  paintInstSheetContent repetia esta cuenta por su cuenta y con otro
        //  origen -de la tarjeta y no del cuerpo, y con un reduced de mas- asi
        //  que el titulo caia encima de la primera tapa y el nombre del pack
        //  encima de la segunda. Es la misma regla que ya siguen las bandas de
        //  AJUSTES y los paneles del secuenciador: una cuenta, un dueno.
        //  Y AL FILO DE SUS PROPIAS TAPAS, no dieciseis pixeles mas adentro.
        //
        //  Llevaba un `reduced (Metrics::lg, 0)` que las tapas de debajo NO
        //  llevan, asi que el titulo empezaba en 49 y la primera fila en 33:
        //  medido sobre las 53 pantallas, 35 fichas ponen su titulo en 33 —el
        //  margen de ficha— y esta era de las seis que no. Un titulo que no
        //  arranca donde arranca su contenido es la version entre renglones de
        //  «la pagina esta torcida»: se ve y no se puede senalar.
        //
        //  La cruz de cerrar ya se aparto de `titleRow` justo aqui arriba, asi
        //  que quitar el margen no la toca.
        instTitleArea = centraEnRenglon (titleRow.withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        //  MENOS Y MAS EN LOS EXTREMOS y el nombre del pack pintado en medio.
        //  Es lo mismo que hace el RACK con el nombre del efecto: un rotulo que
        //  solo se lee no necesita ser un componente, y siendolo le quitaria el
        //  ancho a las dos tapas que si se tocan.
        {
            auto fila = inner.removeFromTop (filaPack);
            const int w = juce::jmin (Metrics::hit * 2, fila.getWidth() / 3);
            instPackDownBtn.setBounds (fila.removeFromLeft (w));
            instPackUpBtn  .setBounds (fila.removeFromRight (w));
            instPackArea = fila;
        }
        inner.removeFromTop (Metrics::sm);

        //  De arriba abajo, al reves que el RACK y que la cara: ahi el 01 va
        //  abajo porque son PADS y la rejilla de pads empieza abajo; una lista
        //  de palabras se lee al derecho.
        for (auto* b : instBtns)      if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
        for (auto* b : instDestBtns)  if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }
        for (auto* b : instBancoBtns) if (b != nullptr) { b->setVisible (false); b->setBounds ({}); }

        //  Una lambda para las dos rejillas: es la MISMA forma -la del selector
        //  del RACK y la de la cara- y escribirla dos veces son dos reglas.
        //  De abajo arriba: el 01 abajo a la izquierda. Numerar al reves aqui
        //  seria un mapa distinto del mismo instrumento.
        auto pon4x4 = [] (juce::Rectangle<int> caja, juce::OwnedArray<Boton>& bs)
        {
            for (int r = 0; r < 4; ++r)
            {
                auto row = caja.removeFromTop (Metrics::hit);
                const int w = row.getWidth() / 4;
                for (int c = 0; c < 4; ++c)
                {
                    const int i = (3 - r) * 4 + c;
                    if (i >= bs.size()) continue;
                    bs[i]->setVisible (true);
                    //  Sin aire vertical, que es el reduced (x, n) que ya costo
                    //  656 tapas en la cara.
                    bs[i]->setBounds ((c < 3 ? row.removeFromLeft (w) : row)
                                      .reduced (Metrics::aireTapaDensa, 0));
                }
                caja.removeFromTop (Metrics::xs);
            }
        };

        //  Y LA DE LOS NOMBRES, en dos columnas y al DERECHO.
        //
        //  De arriba abajo y no de abajo arriba como la de pads: la de pads es
        //  un MAPA -el 01 abajo a la izquierda, donde esta en la cara- y esta
        //  es una lista de palabras, que se lee por donde se empieza a leer.
        //  Son dos preguntas distintas y ahora tambien se ven distintas, que
        //  era la otra mitad del problema: dos rejillas de cuatro por cuatro,
        //  una encima de la otra, se leen como dos mitades de lo mismo.
        auto pon2col = [this] (juce::Rectangle<int> caja, juce::OwnedArray<Boton>& bs)
        {
            //  Y EL TOPE ES EL POZO DE TAPAS, no un 16 escrito aqui. Con el
            //  16 esta lambda colocaba seis, seis, cuatro y CERO: la cuarta
            //  categoria se quedaba sin una sola tapa y, como su banda salia
            //  vacia, `paintInstSheetContent` se saltaba tambien su titulo
            //  -«if (banda.isEmpty()) continue»- asi que la pagina no decia ni
            //  que faltara nada. Es la queja del telefono, y el numero es
            //  `Sintes::kFamilias` por la misma razon que en `Instrumentos.h`.
            const int n = juce::jmin (Instrumentos::kMaxInstr, bs.size());
            //  Cuatro por categoria, o sea dos filas de dos debajo de cada
            //  rotulo. El numero sale del reparto y no se escribe aparte: ver
            //  `Sintes::ordenDeMenu`, que es quien lo decide.
            const int porCat = Sintes::kFamilias / Sintes::kCategorias;
            int i = 0;
            for (int cat = 0; cat < Sintes::kCategorias; ++cat)
            {
                instCatArea[(size_t) cat] = caja.removeFromTop (Metrics::bandaTitulo);
                caja.removeFromTop (Metrics::xs);
                for (int r = 0; r < porCat / 2; ++r)
                {
                    auto row = caja.removeFromTop (Metrics::hit);
                    const int w = row.getWidth() / 2;
                    for (int c = 0; c < 2; ++c, ++i)
                    {
                        if (i >= n) continue;
                        bs[i]->setVisible (true);
                        bs[i]->setBounds ((c == 0 ? row.removeFromLeft (w) : row)
                                          .reduced (Metrics::aireTapaDensa, 0));
                    }
                    caja.removeFromTop (Metrics::xs);
                }
            }
        };

        if (rejilla)
        {
            {
                auto fila = inner.removeFromTop (Metrics::hit);
                const int w = fila.getWidth() / kNumBanks;
                for (int b4 = 0; b4 < kNumBanks; ++b4)
                {
                    instBancoBtns[b4]->setVisible (true);
                    instBancoBtns[b4]->setBounds ((b4 < kNumBanks - 1 ? fila.removeFromLeft (w) : fila)
                                                      .reduced (Metrics::aireTapaDensa, 0));
                }
            }
            inner.removeFromTop (Metrics::sm);
            pon4x4 (inner.removeFromTop (alto4x4), instDestBtns);
            inner.removeFromTop (Metrics::sm);
            pon2col (inner.removeFromTop (alto2col), instBtns);
            //  Y AQUI, con las celdas ya colocadas: reparteTapa mide el ancho
            //  del componente, asi que preguntarlo antes seria preguntarle a
            //  una tapa de cero pixeles. Es lo mismo que hace layoutModuleBar
            //  con filaDeIconos.
            rejillaDeIconos (instBtns, Sintes::kFamilias);
        }
        else
        {
            //  UN PACK DE DISCO NO TIENE CATEGORIAS, asi que las bandas se
            //  vacian: dejarlas con los limites de la ultima vez las pintaria
            //  encima de la lista, que es exactamente el fallo que ya costo el
            //  titulo de esta misma ficha.
            for (auto& r : instCatArea) r = {};

            for (int i = 0; i < instBtns.size(); ++i)
            {
                if (i >= cuantos) break;
                auto fila = inner.removeFromTop (filaInst);
                inner.removeFromTop (Metrics::xs);
                instBtns[i]->setVisible (true);
                instBtns[i]->setBounds (fila);
            }
        }

        //  Y EL PIE LO PUBLICA EL MAQUETADO.
        //
        //  El pintor lo colocaba con una cuenta suya -"debajo del nombre del
        //  pack, mas una fila por instrumento"- que solo vale para la LISTA:
        //  con la rejilla puesta, esas dieciseis filas son 704 px y las dos
        //  frases que explican la ficha se pintaban FUERA del cuerpo, o sea
        //  que no las ha visto nadie desde que la rejilla existe. Es la misma
        //  regla que ya costo el titulo y el nombre del pack: una cuenta, un
        //  dueno, y el dueno es quien coloca.
        inner.removeFromTop (Metrics::sm);
        instPieArea = inner.removeFromTop (Ficha::pie (2) - Metrics::sm);
    }
}

void MainComponent::maquetaVst (juce::Rectangle<int> full)
{
    // ------------------------------------------------------------------
    //  LA FICHA DEL INSTRUMENTO. Cabecera con el dibujo de la familia, un
    //  teclado que se toca y la lista de los dieciseis presets.
    //
    //  De ancho entero la lista, por lo mismo que la de instrumentos: en la
    //  pantalla mas estrecha una rejilla de cuatro columnas deja 62 px por
    //  celda y "TREMOLO ST" pide 85. Una lista de nombres se lee de arriba
    //  abajo, sale mas alta que la tarjeta, y por eso esta ficha se desplaza.
    // ------------------------------------------------------------------
    {
        //  LA CHAPA: el dibujo de la familia se lleva el alto entero de la
        //  cabecera, asi que el alto de la banda ES el lado del dibujo. Sale
        //  del dedo y no de un numero a ojo - un dedo y medio.
        const int cabecera = Metrics::hit + Metrics::xl;
        const int teclas   = 72;      // una octava que se pueda tocar con el dedo
        const int filaP    = Metrics::hit;
        //  LOS DOCE MANDOS CUESTAN ALTO en la unica ficha de la casa que ya se
        //  desplazaba: una lista de dieciseis presets no cabia en una tarjeta el
        //  dia que existia, asi que `hazDesplazable` esta puesto desde entonces.
        //  Por eso esto no puede costarle un pixel a ninguna rejilla - no hay
        //  ninguna aqui - y por eso el ALTO es la moneda barata.
        //
        //  Y POR ESO LA ESCALERA VA EN LAS COLUMNAS Y NO EN LAS FILAS. Cuatro
        //  por fila es lo que se lee mejor -los cuatro de FORMA en un renglon y
        //  los cuatro COMUNES en el de abajo- y en 280x653 la celda se quedaba
        //  en 46 px, o sea el mando en **38x70**: por debajo del dedo, y un
        //  mando giratorio se ajusta ARRASTRANDO, que es el control que menos
        //  puede permitirse ser fino. El banco lo cantaba con su cifra, 32
        //  TOUCH. Donde cuatro no caben van DOS, que en esa misma pantalla
        //  deja la celda en 97 px - y las cuatro filas que cuesta salen del
        //  desplazamiento, que aqui no le quita nada a nadie.
        //
        //  La pregunta es la del dedo y no la del texto: el rotulo va PINTADO
        //  encima -`bandAbove`- y el numero se lee en por ciento, o sea tres
        //  cifras como mucho. Lo que decide es el mando.
        const int filaM = ZatiLookAndFeel::kKnobRow;
        //  Y EL ANCHO SE PIDE CON LA BARRA PUESTA, que es la unica forma de no
        //  repetir aqui el fallo que `anchoTarjetaInterior` existe para evitar:
        //  esta ficha se desplaza, asi que el cuerpo mide la tarjeta MENOS la
        //  barra, y la barra depende del alto pedido, que depende de las
        //  columnas. La circularidad se corta por el lado conservador -se da la
        //  barra por puesta- y lo que cuesta esta medido: nueve pixeles, que no
        //  mueven la respuesta en ninguna de las siete pantallas.
        const int anchoCuerpoM = anchoTarjetaInterior (full.getWidth()) - Sheet::kBarra;
        const int zonaM = juce::jmax (1, anchoCuerpoM - Metrics::lg * 2);
        const int colsM = (zonaM / 4 >= Metrics::hit + Metrics::halfGap * 2) ? 4 : 2;

        //  ¿CABE EL CONMUTADOR DEL PRESET EN EL RENGLON DE LA CABECERA? Se
        //  pregunta AQUI y no ahi abajo porque la respuesta decide el alto que
        //  la ficha pide, y `sheetFromBottom` recorta en silencio lo que se le
        //  pida de mas: es el mismo fallo que costo la fila de CARCASA a 4 px
        //  cuando `setTabsFit` preguntaba con el ancho de la ventana y el
        //  maquetado colocaba con el de la tarjeta.
        //
        //  Y se pregunta con el TEXTO puesto -el nombre de la familia- porque
        //  de los dos es el unico que no puede encoger: las dos flechas llevan
        //  el signo y el cristal es una pantalla, que elide.
        const auto fuenteNombre = fuenteFamilia (cabecera);
        auto* sbCab = uiSample[(size_t) juce::jlimit (0, kNumPads - 1, vstPad)].get();
        const int famCab = (sbCab != nullptr) ? sbCab->familia : -1;
        //  Y EL CRISTAL PIDE LO QUE SU PEOR CADENA MIDE, no un numero redondo.
        //  Estaba en `hit * 4` -160 px escritos a mano- y el peor de los 384 es
        //  «16/16   BRIGHT GT», DIECISIETE caracteres: en 280x653 el cristal
        //  salia a 85 px pidiendo 97, o sea CORTADO, y las dos flechas se
        //  llevaban 48 cada una teniendo el dedo en 40. Lo que no puede encoger
        //  se aparta primero, y aqui lo que no encoge es el TEXTO: las flechas
        //  bajan hasta el dedo y el cristal se queda el resto.
        //  Y son DOS numeros y no uno: lo que pide el CRISTAL y lo que pide el
        //  conmutador entero, que es el cristal mas sus dos flechas. Con uno
        //  solo, la pregunta de si cabe en el renglon se hacia con el ancho del
        //  cristal pelado y decia que si donde no cabe: en 412x915 la caja
        //  salia de 119 px para 185, y el cristal se quedaba en 47 pidiendo 97.
        //  EL CANALON DE DENTRO DEL CRISTAL ES `aireTapa` Y NO `halfGap`, y
        //  eso lo decidio el banco por un pixel: en 280x653 y en ARABE la fila
        //  del preset mide 185 px, las dos flechas estan CLAVADAS en su suelo
        //  de dedo -40 cada una, o sea que no tienen nada que ceder- y
        //  «14/16   BRIGHT GT» pedia 98 con 97. `CORTADO 2`.
        //
        //  `halfGap` es el aire ENTRE dos celdas vecinas y aqui no hay dos: es
        //  el canalon de dentro de UN cristal, que es la familia de `aireTapa`
        //  -lo que un control se deja dentro de su fila-. Es la misma
        //  distincion con la que se renombraron los separadores, aplicada a lo
        //  de dentro. Cuatro pixeles, y el cristal pasa a 101 con 98 pedidos.
        const int pideLcd    = anchoPeorPreset (famCab) + Metrics::aireTapa * 2;
        const int pidePreset = Metrics::hit * 2 + pideLcd;
        const int pideNombre = famCab >= 0
            ? (int) std::ceil (juce::GlyphArrangement::getStringWidth (
                                   fuenteNombre, T (Sintes::tabla()[famCab].nombre)))
            : Metrics::hit;
        const bool presetArriba = anchoCuerpoM - Metrics::lg * 2 - cabecera - Metrics::sm
                                      >= pideNombre + Metrics::sm + pidePreset;

        //  LOS DOCE MANDOS SON DOS GRUPOS Y NO UNO: los CUATRO de FORMA -cuyo
        //  nombre lo dice la familia, y por eso hay veinticuatro familias y no
        //  uno con los numeros movidos- y los OCHO COMUNES, que son los
        //  mismos en las veinticuatro. Dos paneles con su frontera de `Metrics::sm`
        //  y VOLVER fuera de los dos: no es un mando, es la vuelta atras de los
        //  doce, igual que CANCELAR se queda fuera del panel de EXPORTAR.
        //
        //  Y LA FRONTERA NO ESTA A LA MITAD, que es lo que decia
        //  `jmax (1, filasM / 2)`. Con ocho mandos la mitad acertaba por
        //  casualidad -cuatro y cuatro-; con doce coloca 0-3 y 4-7 y deja
        //  CUATRO MANDOS SIN `setBounds`, o sea en 0x0, y ademas pide una fila
        //  de alto de menos. La frontera esta en «cuatro de forma y el resto
        //  comunes», que es lo que la prosa de aqui arriba ya decia en
        //  palabras: se deriva de ahi y no de una division.
        const int filasF = (4 + colsM - 1) / colsM;
        const int filasC = (Sintes::kMandos - 4 + colsM - 1) / colsM;

        //  CUANTO ALTO PIDE LA FICHA DEPENDE DE SI VOLVER CABE ARRIBA, y eso
        //  hay que saberlo ANTES de pedirlo — si se decide despues, la ficha se
        //  reserva un renglon de menos y el contenido se sale por abajo.
        //
        //  El ancho del renglon del titulo sale del de la ficha menos su cromo,
        //  que se conoce aqui, asi que la cuenta se hace una vez y la usan las
        //  dos: la del alto y la de la escalera.
        //  Y LA PALABRA SE MIDE CON LA LETRA QUE LA DIBUJA, no con una parecida.
        //
        //  Esto llevaba `textoFont (fMeta, true)` escrito a mano, y la tapa no
        //  usa esa: `reparteTapa` saca la letra del alto de la CAPA -no del
        //  componente- y recorta `margenTapa` y `keyAir`. Con la copia salia
        //  justo la tapa de 40 px que `expo.py` canto: «VOLVER needs 35 has
        //  34», un pixel. Es la misma leccion que `UiAudit` ya tiene escrita
        //  encima de `reparteTapa` — *una regla duplicada que no se contrasta
        //  son dos reglas*.
        const auto capaV = ZatiLookAndFeel::capaDe (
                             juce::Rectangle<float> (0.0f, 0.0f,
                                                     (float) Metrics::hit, (float) Metrics::hit));
        //  Y NUNCA POR DEBAJO DEL DEDO: en chino la palabra son dos signos y
        //  la tapa salia de 26 px de ancha, o sea una diana mas estrecha que el
        //  minimo que esta casa exige en toda la app. El rotulo decide cuanto
        //  MAS que un dedo mide, no cuanto menos.
        const int pideVolver = juce::jmax (Metrics::hit,
                                 (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                   (ZatiLookAndFeel::letraDeTapa (capaV.getHeight()), T ("VOLVER")))
                                   + 2 * Metrics::margenTapa);

        //  Y EL ANCHO DEL RENGLON SALE DE DONDE SALE EL DE LA FICHA.
        //
        //  Decia `vstSheet.getWidth()`, que en este punto es la VENTANA entera
        //  -`sheetFromBottom` empieza con `setBounds (getLocalBounds())`- y no
        //  la tarjeta: la guarda creia tener cincuenta pixeles de mas. El
        //  camino de verdad es `anchoTarjeta` menos los dos margenes, y menos
        //  la barra de desplazamiento, que se reserva SIEMPRE: si sobra, VOLVER
        //  baja a su fila en una pantalla donde habria cabido arriba, y si
        //  falta se aprieta. De los dos errores solo el segundo se ve.
        const int anchoTitulo = anchoTarjeta (full.getWidth())
                                  - 2 * Metrics::margenFichaX
                                  - Sheet::kBarra;

        //  Y LA GUARDA RESERVA EL TITULO, que es lo que le faltaba. Pedia sitio
        //  para las TAPAS -VOLVER, PAD y la cruz- y no para la palabra, asi que
        //  a 412 px entraban las tres y el titulo se quedaba sin aire: «SQUEEZE
        //  28, ANATOMIA 28». Es la misma cuenta que la escalera del titulo de
        //  MIDI hace con `pideTitulo`, y por la misma razon.
        const auto fTit = ZatiColours::labelFont (Metrics::fLabel);
        const int pideTit = (int) std::ceil (juce::GlyphArrangement::getStringWidth
                              (fTit, T ("INSTRUMENTO") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7"))
                                       + "  " + T ("PAD %1", juce::String ("64"))))
                              + 2 * Metrics::lg;
        //  Y LA CUENTA ES LA DEL RENGLON, ENTERA: la cruz, su aire, PAD, su
        //  aire, VOLVER y lo que el titulo pide. Los dos `xs` faltaban, que es
        //  la otra mitad del pixel de «needs 35 has 34».
        //  vst#barra: la fila de abajo se guarda solo si VOLVER no cabe arriba, se vea o no
        const bool cabeArriba = anchoTitulo >= Metrics::hit * 2 + 2 * Metrics::xs
                                                 + pideVolver + pideTit;
        const bool volverArriba = vstVolver.isVisible() && cabeArriba;
        auto inner = sheetFromBottom (vstSheet, Ficha::cromo + cabecera
                                                  + (presetArriba ? 0 : Metrics::xs + filaP)
                                                  + Metrics::sm + Metrics::hit + teclas
                                                  + Metrics::sm + filaM * filasF
                                                  + Metrics::sm + filaM * filasC
                                                  + Metrics::sm + Metrics::hit
                                                  //  Y de la fila de VOLVER se descuenta el ALTO, no el
                                                  //  aire: el `Metrics::sm` se quita de `inner` con fila y
                                                  //  sin ella —esta escrito fuera del `if`— asi que
                                                  //  descontarlo dejaba la ficha pidiendo 8 px de menos, y
                                                  //  esos 8 se los come lo ultimo que se maqueta, que es la
                                                  //  banda de pie: «la banda de pie mide 34 px y el
                                                  //  contrato dice 42», 22 veces en `expo.py`.
                                                  + Metrics::sm + (cabeArriba ? 0 : Metrics::hit)
                                                  + Ficha::pie (3));

        auto titleRow = inner.removeFromTop (Metrics::hit);
        vstCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                      .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        //  LA PUERTA A EL PAD, del lado del cierre y con la misma pregunta que
        //  ya decide la de la rejilla de dieciseis en EL PAD y en el piano:
        //  solo si queda ancho para ella Y para el titulo. Su rotulo es una
        //  palabra de tres letras, asi que le basta el dedo.
        {
            Lang::takeEnd (titleRow, Metrics::xs);
            const bool cabe = titleRow.getWidth() >= Metrics::hit * 2;
            vstPadBtn.setVisible (cabe);
            vstPadBtn.setBounds (cabe ? Lang::takeEnd (titleRow, Metrics::hit)
                                          .withSizeKeepingCentre (Metrics::hit, Metrics::hit)
                                      : juce::Rectangle<int>());
        }
        //  Y VOLVER AQUI, que es donde tenia que estar.
        //
        //  Se llevaba una FILA ENTERA -44 px mas su aire- para una tapa de un
        //  tercio, y ademas solo existe con la receta movida: la ficha daba un
        //  SALTO en cuanto tocabas un mando, porque le crecia un renglon por
        //  debajo. Un boton que aparece no deberia mover lo que ya estabas
        //  mirando.
        //
        //  Llego del telefono: «el boton que aparece cuando modificas algo, como
        //  VOLVER, que seria como un reset en verdad». Y eso es lo que es — la
        //  vuelta a la fila de la tabla— asi que vive donde viven las acciones
        //  de la ficha, en el renglon del titulo, al lado de la cruz y de PAD.
        //  Alli el renglon existe siempre, asi que aparecer ya no mueve nada.
        {
            Lang::takeEnd (titleRow, Metrics::xs);
            //  Y SI NO CABE, NO DESAPARECE: BAJA. Esconderla dejaria un RESET
            //  inalcanzable en las pantallas estrechas, que es peor que la fila
            //  que se queria ahorrar. Es la escalera que el titulo de MIDI ya
            //  usa y por lo mismo: una tapa que no cabe en su renglon se busca
            //  otro, no se borra. La cuenta se hizo arriba, con el alto.
            if (volverArriba)
                vstVolver.setBounds (Lang::takeEnd (titleRow, pideVolver)
                                       .withSizeKeepingCentre (pideVolver, Metrics::hit));
        }

        vstTitleArea = centraEnRenglon (titleRow.reduced (Metrics::lg, 0).withHeight (Metrics::bandaTitulo));
        inner.removeFromTop (Metrics::sm);

        //  LA CABECERA ES LA CHAPA DE LA FAMILIA, y es lo unico de esta ficha
        //  que dice QUE instrumento es antes de leer una palabra.
        //
        //  Se pidio que «el pop up de cada instrumento tenga algo en el diseno
        //  diferente», y la identidad no se INVENTA: no entra una tabla
        //  familia->color -seria un segundo sistema de color al lado de los
        //  zatis, elegido a mano y sin una prueba que lo mida- ni el zati del
        //  pad como senal de familia, que el zati contesta QUE PAD y no que
        //  instrumento: los pads 49 y 57 comparten color con dos familias
        //  distintas. Lo que SI separa veinticuatro familias y ya existe es el
        //  DIBUJO (Iconos::deFamilia), que `Tests/iconos.py` ya juzga contra
        //  los otros 109. Era un adorno de 48 px en un rincon de una banda de
        //  56; ahora se lleva el alto ENTERO de la cabecera.
        //
        //  Y EL CONMUTADOR DEL PRESET SUBE AQUI DONDE CABE. Era una fila
        //  propia debajo, y la cabecera dejaba **160 px de hueco a la derecha
        //  en un movil grande -el 51 % de la banda- y 614 apaisado, el 80 %**:
        //  una fila entera de alto gastada al lado de medio renglon vacio. Se
        //  pregunta con el TEXTO puesto -el nombre de la familia es lo unico
        //  de los dos que no puede encoger- y donde no cabe baja a su fila,
        //  que es la escalera que ya deciden BANCO, PADS y la tira del paso.
        //
        //  Y LOS DOS COMPARTEN UN SOLO PANEL, esten en uno o en dos renglones:
        //  son la misma pregunta -que instrumento y cual de sus dieciseis- asi
        //  que un panel por fila diria «estos y aquellos no son lo mismo»
        //  siendo lo mismo. De paso resuelve por construccion el `VACIO` que
        //  `Tests/paneles.py` habria cantado el dia que esta ficha entrase en
        //  su lista: la cabecera SOLA no envuelve un solo control -su dibujo y
        //  su nombre se PINTAN- y era una losa detras de dos rotulos, que es
        //  exactamente lo que ya se cazo detras de BUFER y RELOJ.
        {
            auto banda = inner.removeFromTop (cabecera);
            auto fila  = banda.reduced (Metrics::lg, 0);
            vstIconArea = Lang::takeStart (fila, cabecera).reduced (Metrics::xs);
            fila.removeFromLeft (Metrics::sm);

            auto ponPreset = [this, pideLcd] (juce::Rectangle<int> f)
            {
                //  Las dos flechas llevan SOLO el signo -el nombre se lee en el
                //  cristal de en medio- asi que les basta el dedo y el resto es
                //  pantalla. Con SUELO en `hit` y no un cuarto pelado: en la
                //  pantalla mas estrecha un cuarto son 48 px de flecha y el
                //  cristal se quedaba doce por debajo de lo que su texto pide.
                const int w = juce::jlimit (Metrics::hit, Metrics::hit * 2,
                                            (f.getWidth() - pideLcd) / 2);
                vstPreDown.setBounds (f.removeFromLeft (w));
                vstPreUp  .setBounds (f.removeFromRight (w));
                vstPreArea = f.reduced (Metrics::aireTapa, Metrics::keyAir);
            };

            if (presetArriba)
            {
                auto caja = Lang::takeEnd (fila, juce::jmax (pidePreset,
                                                            fila.getWidth() - pideNombre
                                                                - Metrics::sm));
                ponPreset (caja.withSizeKeepingCentre (caja.getWidth(), filaP));
                //  El `sm` va en el lado del PRESET, que es el final de la fila
                //  y en arabe esta a la izquierda. Era `removeFromRight`, o sea
                //  el lado bueno solo en LTR: en 800x1280 y arabe el nombre de
                //  la familia quedaba a CERO de la flecha +, y lo vio PEGADO en
                //  expo.py con el marco de aire de cuatro lados.
                Lang::takeEnd (fila, Metrics::sm);
                vstNombreArea = fila;
                vstPanelCab = banda.reduced (Metrics::md, 0);
                vstPanelPre = {};
            }
            else
            {
                vstNombreArea = fila;
                //  Dentro de un grupo las filas se separan con `xs`; `sm` es la
                //  frontera ENTRE grupos, y aqui no hay dos.
                inner.removeFromTop (Metrics::xs);
                auto segunda = inner.removeFromTop (filaP);
                ponPreset (segunda.reduced (Metrics::lg, 0));
                vstPanelCab = banda.getUnion (segunda).reduced (Metrics::md, 0);
                vstPanelPre = {};
            }
        }
        inner.removeFromTop (Metrics::sm);

        //  Y EL TECLADO CON SU OCTAVA, en un panel: los dos son la parte que se
        //  TOCA, y el mapa de las cinco raices vive entre las dos flechas
        //  porque dice exactamente lo que la octava cambia.
        {
            auto caja = inner.removeFromTop (Metrics::hit + teclas);
            //  UN SOLO FILO IZQUIERDO en los cuatro paneles de la ficha. La
            //  cabecera y el preset entraban por `Metrics::lg` y estos dos por
            //  `lg - halfGap`, asi que los paneles se dibujaban en **45 y 41**:
            //  cuatro pixeles de desnivel entre hermanos de la misma tarjeta,
            //  con el segundo numero escrito como una resta en vez de por su
            //  nombre. `lg - halfGap` ES `Metrics::md`, y el de dentro `lg`.
            vstPanelTec = caja.reduced (Metrics::md, 0);
            auto fila = caja.removeFromTop (Metrics::hit).reduced (Metrics::lg, 0);
            //  UN TERCIO Y NO UN CUARTO: estas dos tapas llevan la palabra
            //  -"OCT -"- y las del preset solo el signo. Con un cuarto, en
            //  280x653 y en arabe "أوكتاف +" pedia 50 px de letra y tenia 42.
            //  El reparto sale del texto que lleva la tapa, no de la fila.
            const int w = juce::jmin (Metrics::hit * 2, fila.getWidth() / 3);
            vstOctDown.setBounds (fila.removeFromLeft (w));
            vstOctUp  .setBounds (fila.removeFromRight (w));
            vstOctArea = fila.reduced (Metrics::halfGap, Metrics::halfGap);
            vstTeclado.setBounds (caja.reduced (Metrics::lg, Metrics::keyAir));
        }
        inner.removeFromTop (Metrics::sm);

        //  Y LOS DOCE MANDOS, en su propio panel: los cuatro de arriba son de
        //  la FORMA -lo que hace que un organo no sea un bajo con otros
        //  numeros- y los cuatro de abajo son los mismos en las dieciseis. Dos
        //  grupos que se leen como uno porque los ocho son la misma pregunta:
        //  como suena este preset.
        {
            auto ponGrupo = [&] (juce::Rectangle<int>& donde,
                                 int desde, int cuantos, int filas) -> juce::Rectangle<int>
            {
                auto caja = donde.removeFromTop (filaM * filas);
                auto zona = caja.reduced (Metrics::lg, 0);
                if (vstMandos.size() == Sintes::kMandos)
                    for (int f = 0; f < filas; ++f)
                    {
                        juce::Slider* fila[4] = {};
                        for (int c = 0; c < colsM; ++c)
                        {
                            const int i = f * colsM + c;
                            if (i < cuantos) fila[c] = vstMandos[desde + i];
                        }
                        placeKnobRow (zona.removeFromTop (filaM), fila, colsM);
                    }
                return caja.reduced (Metrics::md, 0);
            };

            //  El orden no cambia con las columnas: los de FORMA primero y los
            //  COMUNES detras, asi que con dos columnas la mitad de arriba
            //  sigue siendo la forma y la de abajo lo que comparten las
            //  veinticuatro familias. Lo que cambia es que ahora eso se VE.
            vstPanelForma  = ponGrupo (inner, 0, 4, filasF);
            inner.removeFromTop (Metrics::sm);
            vstPanelMandos = ponGrupo (inner, 4, Sintes::kMandos - 4, filasC);
            inner.removeFromTop (Metrics::sm);

            //  Y AQUI SOLO SI ARRIBA NO CABIA. Ver el renglon del titulo.
            if (! cabeArriba)
            {
                auto filaV = inner.removeFromTop (Metrics::hit).reduced (Metrics::lg, 0);
                if (vstVolver.isVisible())
                    vstVolver.setBounds (Lang::takeStart (filaV, juce::jmin (Metrics::hit * 3,
                                                                             filaV.getWidth() / 3))
                                             .withHeight (Metrics::hit));
            }
        }
        inner.removeFromTop (Metrics::sm);

        //  Y LAS TRES PUERTAS DEL REPARTO, en su propio panel.
        //
        //  Se pidio que esta ficha tuviera «la mayoria de opciones y botones de
        //  envios o cosas que hay en pad settings», y medido: desde aqui el
        //  RACK estaba a TRES toques -PAD, RIG, RACK- y el canal y el piano
        //  igual. Son PUERTAS y no copias: los nueve deslizadores de EL PAD
        //  siguen teniendo un dueño y su propia puerta en la cabecera.
        //
        //  Y un panel, porque son otra pregunta: los doce mandos de arriba son
        //  COMO SUENA este preset y estas tres son A DONDE VA este pad y con
        //  que se escribe. Un panel no dice «estos van juntos», dice «estos y
        //  aquellos no son lo mismo».
        //
        //  Cuesta `Metrics::sm + Metrics::hit` en la unica ficha de la casa que
        //  ya se desplazaba, que es la moneda barata: aqui no hay una sola
        //  rejilla a la que quitarle un pixel.
        {
            auto banda = inner.removeFromTop (Metrics::hit);
            vstPanelRig = banda.reduced (Metrics::md, 0);
            juce::TextButton* pb[3] = { &vstCanalBtn, &vstRackBtn, &vstPianoBtn };
            layoutModuleBar (banda.reduced (Metrics::lg, 0), pb, 0, 3);
        }
        inner.removeFromTop (Metrics::sm);
        //  Y EL PIE LO COLOCA EL MAQUETADO, no el pintor. Lo calculaba el
        //  pintor «debajo del panel del teclado», que era cierto mientras el
        //  teclado fuera lo ultimo de la ficha: con los doce mandos debajo, esa
        //  cuenta lo dibujaba ENCIMA de ellos. Es la tercera vez que se paga en
        //  una ficha de este proyecto -ya paso con el titulo y el nombre del
        //  pack de INSTRUMENTOS- y la regla es la misma: la banda la publica
        //  quien coloca.
        vstPieArea = inner.removeFromTop (Ficha::pie (3) - Metrics::sm);
    }
}

void MainComponent::maquetaChop()
{
    // AUTO CHOP sheet: how many pieces, where they land, and one red verb.
    {
        chopGrupos.clear();
        const int explainH = 40, plannedH = 40;
        //  Una fila mas que antes: la de COMO se corta, encima de la de en
        //  cuantos trozos, porque el modo cambia lo que significa el numero.
        auto inner = sheetFromBottom (chopSheet, Ficha::marco + Metrics::hit + explainH
                                                   + Metrics::sm + Metrics::bandaSubtitulo + Metrics::hit
                                                   + Metrics::sm + Metrics::bandaSubtitulo + Metrics::hit
                                                   + Metrics::sm + Metrics::hit
                                                   + Metrics::md + plannedH
                                                   //  Y LA VISTA PREVIA, que si no se pide no existe.
                                                   //
                                                   //  sheetFromBottom da lo que se le pide y recorta al
                                                   //  78%; lo que falte se lo come lo ULTIMO que se
                                                   //  maqueta, en silencio. Se anadio el componente sin
                                                   //  sumar su alto aqui y salia de cero en las tres
                                                   //  pantallas: existente, invisible y sin que ninguna
                                                   //  de las seis reglas lo viera, porque un componente
                                                   //  de 0x0 no solapa ni se sale. Es el mismo fallo que
                                                   //  ya dejo EUCLIDES en 217x0.
                                                   + kChopVistaH + Metrics::sm
                                                   + Metrics::sm + Metrics::btn);
        auto titleRow = inner.removeFromTop (Metrics::hit);
        chopCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        //  LA PUERTA A LA REJILLA DE DIECISEIS, en el mismo rincon que en EL
        //  PAD y en el piano: las TRES fichas que editan «el pad que tengas
        //  elegido» lo cambian desde el mismo sitio. Caja fija de Metrics::hit
        //  -no entra en el reparto por texto, que ahi el rotulo son dos cifras
        //  y le tocarian 38 px- y solo si queda ancho para ella y para el
        //  titulo. Cero de ALTO: comparte el renglon que ya existe.
        {
            Lang::takeEnd (titleRow, Metrics::xs);
            const bool cabe = titleRow.getWidth() >= Metrics::hit * 2;
            chopPadPickBtn.setVisible (cabe);
            chopPadPickBtn.setBounds (cabe ? Lang::takeEnd (titleRow, Metrics::hit)
                                                 .withSizeKeepingCentre (Metrics::hit, Metrics::hit)
                                           : juce::Rectangle<int>());
        }

        inner.removeFromTop (explainH);                 // painted: what this does
        inner.removeFromTop (Metrics::sm);

        //  LOS DOS GRUPOS DE ESTA FICHA, que llevaban una tanda declarados y sin
        //  dueño: `chopGrupos` estaba en el `.h` -al lado de un comentario que
        //  daba por agrupados EXPORTAR y el TROCEADO- y no lo escribia ni lo
        //  leia nadie. EXPORTAR si; este seguia siendo una columna de renglones
        //  sueltos sobre el mismo fondo, que es exactamente la queja que trajo
        //  los paneles a las otras cuatro fichas.
        //
        //  Son DOS y no uno: COMO dice de que manera se corta y TROZOS en
        //  cuantos, y entre los dos hay `Metrics::sm` -la frontera de la casa-
        //  asi que los dos paneles se salen `panelAireY` por lado y queda el
        //  hueco de cuatro que se ve. Y CUADRAR se queda fuera, como CANCELAR
        //  en EXPORTAR: un panel alrededor de un solo control no agrupa nada.
        //
        //  Cada uno envuelve su banda de ROTULO y su fila, que es lo que hace
        //  que el nombre pintado quede dentro de la placa y no encima del filo.
        //  No cuestan un pixel: se deducen de lo que `resized()` ya reserva.
        //  Los dos grupos se meten la sangria del panel; ver
        //  Metrics::panelSangria.
        inner.reduce (Metrics::panelSangria, 0);
        auto grupoComo = inner.removeFromTop (Metrics::bandaSubtitulo);      // pintado: "COMO"
        {
            auto row = inner.removeFromTop (Metrics::hit);
            grupoComo = grupoComo.getUnion (row);
            juce::TextButton* mb[2] = { &chopEvenBtn, &chopHitsBtn };
            layoutModuleBar (row, mb, 0, 2);
        }
        chopGrupos.add (grupoComo);

        inner.removeFromTop (Metrics::sm);
        auto grupoTrozos = inner.removeFromTop (Metrics::bandaSubtitulo);    // pintado: "TROZOS"

        {
            auto row = inner.removeFromTop (Metrics::hit);
            grupoTrozos = grupoTrozos.getUnion (row);
            const int w = row.getWidth() / chopCountBtns.size();
            for (int i = 0; i < chopCountBtns.size(); ++i)
                chopCountBtns[i]->setBounds ((i < chopCountBtns.size() - 1 ? row.removeFromLeft (w) : row)
                                                 .reduced (Metrics::aireTapa, 0));
        }
        chopGrupos.add (grupoTrozos);
        inner.expand (Metrics::panelSangria, 0);

        inner.removeFromTop (Metrics::sm);
        chopSafeButton.setBounds (inner.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0));
        //  EL VERBO ROJO SE APARTA PRIMERO.
        //
        //  Se colocaba con lo que quedara despues de todo lo demas, y girado
        //  no quedaba: 26 px de alto para la unica tapa de la ficha que hace
        //  algo irreversible. Se reserva del fondo, y lo que encoge es el
        //  hueco pintado que explica donde caen los trozos - un texto se lee
        //  igual con dos lineas menos, una tapa de 26 px no se toca igual.
        auto verbo = inner.removeFromBottom (Metrics::btn);
        inner.removeFromBottom (Metrics::sm);

        inner.removeFromTop (Metrics::sm);

        //  LA VISTA PREVIA SE QUEDA CON LO QUE HAY, y lo que encoge es el texto.
        //
        //  Se aparta despues del verbo rojo -que ya se reservo del fondo- y
        //  antes del parrafo, que es la misma escalera que esta ficha ya tenia:
        //  lo que no puede encoger va primero. Un texto se lee igual con dos
        //  lineas menos; una onda de treinta pixeles no dice donde cae un
        //  corte, que es justo para lo que existe.
        //
        //  Donde ni con esas cabe, no se dibuja: media vista previa es peor que
        //  ninguna, porque parece que la muestra es esa.
        {
            const int quiere = kChopVistaH;
            if (inner.getHeight() >= quiere + Metrics::sm)
            {
                chopVista.setVisible (true);
                chopVista.setBounds (inner.removeFromTop (quiere));
                inner.removeFromTop (Metrics::sm);
            }
            else
            {
                chopVista.setVisible (false);
                chopVista.setBounds ({});
            }
        }

        //  Y LA BANDA DEL PLAN LA PUBLICA QUIEN COLOCA, como el pie del VST.
        //
        //  El pintor la calculaba por su cuenta sumando la misma escalera de
        //  alturas que esta funcion, y las dos escaleras se separaron el dia
        //  que entro la vista previa: la banda pintada caia justo donde esta
        //  `chopVista`, que es un componente opaco, y «va a pads: 02 03 04» y
        //  el aviso rojo de «PISA 3 pads con sonido» -lo unico por lo que
        //  existe esta ficha- no se veian nunca. Dos cuentas del mismo sitio
        //  son dos reglas; esta es la unica.
        chopPlanBanda = inner.removeFromTop (juce::jmin (plannedH, inner.getHeight()));
        chopGoButton.setBounds (verbo.reduced (Metrics::aireTapa, 0));
    }
}

void MainComponent::maquetaSong (juce::Rectangle<int> full)
{
    // SONG sheet: palette, timeline, page row.
    {
        //  EL CARRIL DEJA DE ESTAR CLAVADO EN CUARENTA.
        //
        //  Era una constante escrita a mano, asi que compactar las filas de
        //  arriba NO agrandaba el area de trabajo: dejaba la tarjeta mas corta
        //  y el carril donde estaba. Medido antes de tocar nada: 42.0 px en un
        //  movil grande, en tableta y en el Fold - los tres capados por el 40 -
        //  y 28.8 y 20.2 en las dos estrechas, que es donde `sheetFromBottom`
        //  ya se comia la diferencia.
        //
        //  Ahora pide un SUELO y se lleva lo que sobre hasta un tope. Es la
        //  regla de siempre -lo que no puede encoger se aparta primero y el
        //  elastico se queda el resto- aplicada a lo unico para lo que esta
        //  pagina existe. El tope existe porque un carril de doscientos pixeles
        //  no es mas util que uno de setenta: lo que sobra por encima se lo
        //  queda la maquina, que se sigue viendo detras de la tarjeta.
        //  Y SON DOS SUELOS Y NO UNO, QUE ES LO QUE ERA.
        //
        //  `jmax (celdaCancion, 34)` es el suelo declarado -veinte, el de una
        //  celda de lienzo, que es el que el banco juzga- tapado por un
        //  TREINTA Y CUATRO escrito a mano que nadie midio. Dos numeros para
        //  la misma regla son dos reglas, y la que mandaba era la de a mano:
        //  en 412x480 la pagina pedia 490 px sobre 368 por no bajar de 34, y
        //  `sheetFromBottom` recortaba en silencio hasta dejar la celda en
        //  SEIS - por debajo del suelo de verdad y por debajo de todo.
        //
        //  El comodo se pide mientras haya; el declarado es hasta donde se
        //  puede ceder. Un carril de veinte se pinta con el dedo -es la misma
        //  celda que la rejilla de pasos- y uno de seis no.
        const int laneComodo = 34;
        const int laneMin = Metrics::celdaCancion;
        const int laneMax = 72;
        int laneH = laneComodo;
        //  Y la fila de modos puede ser DOS desde que son cuatro tapas, asi que
        //  la altura que se pide lo cuenta: pedirla de una y usar dos es como
        //  un control se queda con altura cero.
        //  La tira de herramientas cuesta su fila, y se cuenta AQUI: pedir sin
        //  ella y colocarla abajo es como un control se queda con altura cero -
        //  el fallo que esta misma ficha ya pago con la fila de paginas.
        //  Y AHORA ES INCONDICIONAL: la rejilla es UNA sola y lleva las
        //  cuatro herramientas siempre - patrones y clips comparten carril, asi
        //  que la tira sirve para los dos.
        //  Y DESDE QUE SON SIETE PUEDE SER DOS. SEL y LUPA se suman a las
        //  cinco, y siete tapas a `hit + 2*aireTapa` son 308 px: en 280 de
        //  ancho no caben. Se parte en dos filas ANTES que encoger la tapa por
        //  debajo del dedo - la vez que se encogio, el banco saco 222 TOUCH
        //  nuevos en una ficha donde ninguna regla dura se habia movido.
        int filasHerr = Metrics::hit + Metrics::halfGap;
        //  LA TIRA DE LA BANDA: cuatro tapas, y solo cuando hay banda. Se
        //  cuenta aqui porque de ella depende la altura que se pide, y pedir
        //  sin ella y colocarla abajo es como un control se queda con altura
        //  cero -el fallo que esta misma ficha ya pago con la fila de paginas-.
        int filasSel = songSel.activa() ? Metrics::hit + Metrics::halfGap : 0;
        int filasModo = Metrics::hit;
        //  Y la de herramientas puede ser dos por lo mismo: son cinco tapas y
        //  en arabe INSERTAR y QUITAR piden bastante mas ancho que en ingles.
        int filasUtil = Metrics::hit;
        //  EL ANCHO DE LA COLUMNA SE DERIVA DE LO QUE SUS FILAS NECESITAN, y
        //  no de un tercio de la ventana.
        //
        //  Era `jlimit (200, 340, ancho / 3)`. En 640x360 ese tercio son 213 y
        //  a las tapas les quedan 181: la fila de modos no cabe -pide 280
        //  medidos con sus rotulos- y la de arreglo se parte en CUATRO, asi
        //  que la columna pedia 360 px de alto sobre una tarjeta de 324 y
        //  `sheetFromBottom` se comia 36 en silencio. Ensanchar la columna
        //  cuesta ancho de la linea de tiempo, que ahi sobra, y le devuelve
        //  132 px de alto, que es lo unico que girado no hay.
        //
        //  Se pregunta con `moduleBarFits` -lo mismo que decide las filas- y
        //  se para en cuanto la linea de tiempo bajaria de su celda declarada:
        //  los compases que se ven por `celdaCancion`. Preguntar si cabe antes
        //  de repartir es la regla de la casa; un reparto que se pasa en
        //  silencio no protege, esconde.
        const int interiorFicha = anchoTarjetaInterior (safeArea().getWidth());
        const int anchoRejMin   = juce::jmax (1, songGrid.getCompasesVista())
                                    * Metrics::celdaCancion;
        //  DOS COLUMNAS SE DECIDE POR LA FORMA DE LA TARJETA. Ver
        //  MainComponent::tarjetaAncha: `wideFace` pide ademas 556 px de area
        //  segura y eso es una pregunta sobre la CARA, no sobre esta ficha.
        int colUtil = 0;
        if (tarjetaAncha (full))
        {
            juce::TextButton* sm5[5] = { &songPadModeBtn, &songRecBtn, &songClickBtn,
                                         (juce::TextButton*) &autoBtn, &songModeBtn };
            //  El techo: lo que se puede dar sin dejar la rejilla por debajo
            //  de su celda. El suelo: los 200 de siempre, que es lo que hace
            //  falta para que una tapa de la columna siga siendo tocable.
            const int techo = interiorFicha - Metrics::gap - anchoRejMin;
            for (int w = 200; w <= juce::jmin (340, techo); w += Metrics::xs)
            {
                colUtil = w;
                //  Con la sangria del panel, que es la misma cuenta que
                //  `anchoUtil`: la columna que se elige aqui es la que va a
                //  llevar esas cinco tapas, y se colocan dentro del panel.
                if (moduleBarFits (w - 2 * Metrics::margenFichaX
                                     - 2 * Metrics::panelSangria, sm5, 5)) break;
            }
        }
        const bool songDosCol = colUtil > 0;
        {
            //  Y ESTE es el ancho con el que se cuentan las filas: girado, las
            //  tapas no cruzan la tarjeta, viven en una columna de 300 px. Se
            //  contaban con el ancho de la PANTALLA - 815 px - asi que las
            //  nueve "caben en una fila", se pedia altura para UNA y abajo se
            //  maquetaban TRES. Las dos ultimas filas se salian de la tarjeta y
            //  el pie entero -PLAY, el largo y las paginas- quedaba en 72x0:
            //  la ficha de CANCION no tenia boton de play en apaisado, que es
            //  justo la orientacion en la que se pidio.
            //  Y EL ANCHO ES EL QUE LA FILA VA A RECIBIR, no el de la
            //  tarjeta: dentro de esta ficha TODAS las filas se colocan entre
            //  `abreSong` y `cierraSong`, que hacen `panel.reduce
            //  (Metrics::panelSangria, 0)` para que el panel las envuelva. Son
            //  ocho por lado, y preguntar sin ellos es preguntar por una fila
            //  dieciseis pixeles mas ancha que la que se maqueta.
            //
            //  Medido en 360x640 con `ZATI_OPEN=songsel`, que es la corrida que
            //  lo saco: el presupuesto preguntaba con 299 y la fila se colocaba
            //  en 283. En espanol las cinco brochas caben en los dos y no pasa
            //  nada; en INGLES caben en 299 y no en 283, asi que se pedia UNA
            //  fila y se colocaban DOS. Cuarenta y cuatro pixeles que
            //  `sheetFromBottom` se lleva de lo ultimo que se maqueta, o sea de
            //  los cuatro carriles: la celda de la linea de tiempo cayo de 22
            //  px a ONCE -por debajo de los doce del banco y de los veinte de
            //  `laneMin`- y solo en uno de los cuatro idiomas. Es, otra vez,
            //  pedir con una cuenta y colocar con otra.
            const int anchoUtil = (songDosCol ? colUtil - 2 * Metrics::margenFichaX
                                              : anchoTarjetaInterior (safeArea().getWidth()))
                                - 2 * Metrics::panelSangria;
            //  LA MISMA FILA QUE SE VA A MAQUETAR, y no otra parecida: en la
            //  vista de audio son CINCO -las dos brochas, GRABAR, el clic y el
            //  modo- y preguntar por cuatro seria pedir con una cuenta y
            //  colocar con otra, que es como una fila se sale de la tarjeta.
            juce::TextButton* sb[5] = { &songPadModeBtn, &songRecBtn, &songClickBtn,
                                        (juce::TextButton*) &autoBtn, &songModeBtn };
            const int nb = 5;
            if (! moduleBarFits (anchoUtil, sb, nb)) filasModo = 2 * Metrics::hit + Metrics::halfGap;

            //  DOBLAR baja aqui desde la fila de modos: con la rejilla fundida
            //  esa fila son las cinco de la banda de audio - las dos brochas,
            //  GRABAR, el clic y el modo- y no queda hueco. Y ademas es donde
            //  le toca: doblar la cancion es una herramienta de ARREGLO, como
            //  insertar un compas o quitarlo, no una brocha.
            //  LA TIRA DE HERRAMIENTAS, CONTADA CON EL ANCHO DE VERDAD y no
            //  con el de la pantalla: siete tapas a `hit + 2*aireTapa` piden
            //  308 px y en 280 salen dos filas.
            filasHerr = (anchoUtil >= kNumHerramientas * (Metrics::hit + 2 * Metrics::aireTapa))
                          ? Metrics::hit + Metrics::halfGap
                          : 2 * Metrics::hit + 2 * Metrics::halfGap;

            //  OCHO Y NO DIEZ: COPIAR y PEGAR DE COMPAS se fueron -copiaban una
            //  columna de cuatro celdas sin sus clips- y los sustituye la tira
            //  de la banda, que recorta por los filos de lo seleccionado.
            juce::TextButton* su[8] = { &songLeftBtn, &songRightBtn, &songShortBtn,
                                        &songLongBtn, &songInsertBtn, &songRemoveBtn,
                                        &songLoopBtn, &songDoubleBtn };
            //  Nueve tapas no caben en una fila salvo en tableta, y en 280 px
            //  tampoco en dos - medido con siete, ADELANTE pedia 60 px y tenia
            //  51. Tres escalones, y el que se elige aqui es el mismo que se
            //  maqueta abajo, que pedir uno y usar otro deja la ultima fila
            //  con altura cero.
            //  Y DESDE QUE SON ICONOS SIN ROTULO, LA PREGUNTA ES EL DEDO Y NO
            //  EL TEXTO. `moduleBarFits` mide rotulos, y con el rotulo vacio
            //  diria que si siempre: nueve tapas en 225 px son 25, la mitad de
            //  un dedo, y el banco lo cantaria entero. Nueve por cuarenta, y
            //  donde no caben, en dos filas.
            juce::ignoreUnused (su);
            filasUtil = (anchoUtil >= 8 * Metrics::hit) ? Metrics::hit
                      : (anchoUtil >= 4 * Metrics::hit) ? 2 * Metrics::hit + Metrics::halfGap
                                                        : 4 * Metrics::hit + 3 * Metrics::halfGap;
        }
        //  Girado, la tarjeta no tiene que ser tan alta como la suma de las
        //  filas: las filas estan en una columna al lado de la rejilla, asi
        //  que la altura que se pide es la de la COLUMNA - que es la mayor de
        //  las dos - y no la de las dos apiladas.
        //
        //  Y EL PIE -paginas y transporte- NO va en la columna cuando esta
        //  girada. Girado la columna ya pide 268 px de sus tres bloques y la
        //  tarjeta solo puede medir el 86% de 412; meter ahi otros 92 la
        //  desbordaba y la ultima fila salia con altura cero. Debajo de la
        //  linea de tiempo hay sitio de sobra: cuatro carriles pasan de 68 px
        //  a 49, que sigue siendo compas y medio de dedo.
        //  CUANTAS FILAS OCUPAN LA PALETA Y LAS PAGINAS, decidido AQUI y no
        //  abajo, porque de ellas depende la altura que se pide y abajo ya es
        //  tarde. Al partir las ocho tapas de la paleta en dos filas sin
        //  contarlas aqui, la linea de tiempo -que se lleva lo que sobra- cayo
        //  a 9 px por carril en 280x653: la cuarta parte del suelo. Es el mismo
        //  fallo que ya costo el TEMPO del secuenciador y la fila de
        //  herramientas de esta misma ficha, contado por tercera vez.
        const int anchoPaleta = songDosCol ? colUtil - 2 * Metrics::margenFichaX
                                         : anchoTarjetaInterior (safeArea().getWidth());
        //  CELDA: la tira de la banda se cuenta con las filas que de verdad pone (1, 4+4 o 3+3+2), no con una.
        if (songSel.activa())
        {
            juce::TextButton* ssW[8] = { &songCopiaBtn, &songCorteSelBtn, &songPegaBtn, &songBorraSelBtn,
                                         &songAudioSelBtn, &songMarcadorBtn, &songAutoSelBtn, &songAutoLapizBtn };
            const int w = anchoPaleta - 2 * Metrics::panelSangria;
            const int n = moduleBarFits (w, ssW, 8) ? 1
                        : (w >= 260 || (moduleBarFits (w, ssW, 4) && moduleBarFits (w, ssW + 4, 4))) ? 2 : 3;
            filasSel = n * Metrics::hit + (n - 1) * Metrics::sm + Metrics::halfGap;
        }

        //  LA FILA DE PAGINAS -1, 9, 17...- PASA A SER UNA BARRA QUE SE ARRASTRA.
        //
        //  Ocho tapas numeradas eran un salto por pagina y nada mas: para ver
        //  el compas 12 con la vista en 8 habia que ir a la pagina 2 y la mitad
        //  del estribillo quedaba fuera. Una barra desplaza COMPAS A COMPAS y
        //  ademas dibuja donde esta el cabezal sobre los sesenta y cuatro, que
        //  es lo que la fila de tapas hacia pintando de rojo la que tocaba.
        //
        //  Y NO CUESTA ALTO: mide `Metrics::hit` -es un control que se ajusta
        //  ARRASTRANDO, y esta casa ya tiene medido que esos son los que menos
        //  pueden permitirse ser finos- que es exactamente lo que costaba la
        //  fila de una pagina; donde las paginas no cabian a dedo se partia en
        //  DOS y ahi la barra devuelve 44 px a los carriles.
        //
        //  Solo cuando hace falta: con la cancion por defecto -ocho compases- y
        //  la vista en ocho no hay nada que desplazar, asi que no se pide. Es la
        //  misma pregunta que la barra del secuenciador.
        const bool songHayBarra = engine.getSongLength() > songGrid.getCompasesVista();
        const int altoBarraVista = songHayBarra ? BarraVista::kGrueso : 0;

        //  LO QUE PIDE LA FICHA, con la paleta de una fila o de dos. Escrito una
        //  vez y preguntado dos, que es la unica forma de que la respuesta valga:
        //  el primer intento comparo el tope con una cuenta inventada aqui mismo
        //  -medio presupuesto- y dijo que cabia cuando no cabia.
        //  LA FILA DE PESTANAS, CONTADA. Es la misma regla que el secuenciador
        //  ya paga con PASOS/PIANO/PATRON y cuesta `Metrics::tab` de alto; no
        //  contarla aqui seria pedir con una cuenta y colocar con otra, que es
        //  como un carril se queda en nueve pixeles.
        //
        //  Y en la vista de AUDIO la columna es OTRA: no hay paleta de patrones
        //  ni herramientas de arreglo, asi que pedir el alto de la vista de
        //  patrones dejaria la banda de audio con ciento y pico pixeles de aire
        //  vacio debajo - una tarjeta que da un salto de tamano al cambiar de
        //  pestana se lee como un fallo, y una que reserva sitio para lo que no
        //  hay se lee peor.
        auto pideCancion = [&] (int filasPal)
        {
            const int pie = altoBarraVista + Metrics::xs + Metrics::btn + Metrics::xs;
            const int col = filasPal * Metrics::hit + (filasPal - 1) * Metrics::halfGap + Metrics::xs
                          + filasHerr + filasModo + filasUtil + filasSel + Metrics::sm * 2;
            juce::ignoreUnused (col);
            const int rej = Playlist::kLanes * laneH;
            return Ficha::marco + Metrics::hit
                 + (songDosCol ? juce::jmax (col, rej + pie) : col + Metrics::sm + pie + rej);
        };

        //  Y LA LINEA DE TIEMPO MANDA SOBRE LA PALETA.
        //
        //  Partir las ocho tapas en dos filas las hace tocables -de 26 px de
        //  ancho a 56- y cuesta 48 px de alto, que de pie salen de lo unico para
        //  lo que existe esta pagina: los cuatro carriles. sheetFromBottom
        //  recorta al 78 % y lo que falta se lo come lo ultimo que se maqueta,
        //  asi que el carril caia de 21 px a NUEVE sin que nadie se enterase.
        //  Una tapa estrecha se acierta con cuidado; un carril de nueve pixeles
        //  no se acierta.
        //  Y con la FORMA de la ventana, no con `wideFace`. Son dos preguntas
        //  distintas: wideFace pide ademas 560 px de ancho -es "la cara cabe en
        //  dos columnas"- y sheetFromBottom decide el tope con w > h a secas.
        //  En 480x412 -la pantalla partida que ya saco dieciseis solapes-
        //  wideFace es falso y la tarjeta mide 0.90: la pregunta de si la
        //  paleta cabe en dos filas se hacia con 50 px menos de los que hay, y
        //  la paleta se quedaba de ocho sin necesidad.
        const int topeCancion = altoTarjeta (full);

        //  Y LA ESCALERA DE LAS PAGINAS SE VA CON ELLAS. Existia porque ocho
        //  tapas numeradas no caben a dedo en 280 px y se partian en dos filas,
        //  llevandose 44 px de los cuatro carriles -medido, el carril caia de
        //  21 px a DIEZ-. Una barra ocupa una fila y solo una pase lo que pase,
        //  asi que esa pregunta ya no existe.

        const bool paletaAnchaCabe = (anchoPaleta / kNumPatterns - 2 >= Metrics::hit);
        const int filasPaleta = (paletaAnchaCabe || pideCancion (2) > topeCancion) ? 1 : 2;
        const int porFilaPal  = kNumPatterns / juce::jmax (1, filasPaleta);

        const int altoPie  = altoBarraVista + Metrics::xs + Metrics::btn + Metrics::xs;
        //  ESCRITA UNA VEZ Y PREGUNTADA TRES, que es la unica forma de que la
        //  respuesta valga: la columna con y sin la fila de arreglo, y la
        //  ficha entera con el carril que se le pase.
        const auto colCon = [&] (int fu, int fm)
        {
            return filasPaleta * Metrics::hit
                 + (filasPaleta - 1) * Metrics::halfGap + Metrics::xs   // paleta
                 + filasHerr + fm + fu + filasSel + Metrics::sm * 2;
        };
        const auto pideSong = [&] (int fu, int fm, int lane)
        {
            const int rej = Playlist::kLanes * lane + altoPie;
            return Ficha::marco + Metrics::hit + Metrics::panelAireY
                 + (songDosCol ? juce::jmax (colCon (fu, fm), rej)
                               : colCon (fu, fm) + Metrics::sm + rej);
        };

        //  Y SI NI CON EL CARRIL EN SU SUELO CABE, SE CAE LA FILA DE ARREGLO.
        //
        //  Medido en 412x480 -la pantalla partida-: la tarjeta es 379x368 y
        //  ancha, pero no da para dos columnas -la linea de tiempo se quedaria
        //  en 27 px de ancho, por debajo de una celda- asi que la pagina va en
        //  una y pide 434 con el carril ya en veinte. Faltan 66 y no hay de
        //  donde: el resto son la paleta -QUE se pinta-, las brochas -CON QUE-
        //  y el pie con PLAY.
        //
        //  Las diez de arreglo son lo unico que actua sobre lo que YA esta
        //  puesto, o sea lo unico que no hace falta para escribir una cancion:
        //  se cae esa, que son 84 px, y la pagina queda en 350. Es el mismo
        //  orden que la pagina del PASO ya tiene escrito -«primero la banda de
        //  los cuatro bloqueos y despues la CADENA»-, y como alli, lo que se
        //  cae se APAGA y se le vacian los limites: una tapa invisible que
        //  conserva su sitio sigue contando como colocada.
        songUtilAqui = (pideSong (filasUtil, filasModo, laneMin) <= topeCancion);
        //  Y EL SEGUNDO ESCALON: LA FILA DE MODOS.
        //
        //  Con la cancion LLENA aparece la barra que la recorre -la cancion es
        //  mas larga que la vista- y el pie pasa de 52 px a 92. En 412x480 eso
        //  deja la pagina en 390 sobre 368 con la fila de arreglo YA caida y
        //  el carril ya en veinte: faltan 22 y ninguna pieza mide 22.
        //
        //  El orden lo da para que existe la pagina, que es PINTAR la cancion:
        //  la paleta dice QUE se pinta y las brochas CON QUE, y el pie la
        //  recorre y la toca. Los MODOS -uno o clip, cancion o patron, GRABAR,
        //  CLIC- eligen como se comporta la pagina, no ponen ni quitan nada
        //  del arreglo, asi que son lo siguiente en caer despues de las
        //  herramientas. Cuarenta px, y la pagina queda en 350.
        songModosAqui = songUtilAqui
                     || (pideSong (0, filasModo, laneMin) <= topeCancion);
        //  TARJETA: si ni asi cabe la tira de la banda en varias filas, va en una (apretada) antes que pasarse del tope.
        songSelUnaFila = false;
        if (filasSel > Metrics::hit + Metrics::halfGap
            && pideSong (songUtilAqui ? filasUtil : 0, songModosAqui ? filasModo : 0, laneMin) > topeCancion)
        {
            filasSel = Metrics::hit + Metrics::halfGap;
            songSelUnaFila = true;
        }
        //  Y AQUI SE REPARTE LO QUE SOBRA. Se pide la ficha con el carril en
        //  su SUELO -que es lo que el resto de la maqueta necesita para caber-
        //  y lo que quede hasta el tope de la tarjeta se lo llevan los cuatro
        //  carriles, acotado por arriba. Donde no sobra nada, el suelo, que es
        //  exactamente lo que habia en las dos pantallas estrechas.
        {
            //  El `panelAireY` es el que la paleta se aparta del renglon del
            //  titulo para que su panel no lo pise; sin contarlo aqui, lo que
            //  cuesta se lo comen los carriles, que es lo unico para lo que
            //  existe esta pagina.
            //  Y SE PREGUNTA CON EL CARRIL COMODO, no con el suelo.
            //
            //  Con el suelo, lo que sobra se cuenta sobre veinte y el reparto
            //  sale MAS BAJO que antes de que el suelo bajase: en 915x412 la
            //  columna es la que manda -272 px contra 188- asi que `sobra` no
            //  depende del carril, y repartirlo desde veinte daba 28 px donde
            //  el codigo de antes daba 42. Se pide lo comodo y se reparte la
            //  diferencia, que puede ser negativa: eso es ceder.
            //  EL NOMBRE DEBAJO DE CADA DIBUJO, donde caben los quince en su idioma y la rejilla no baja de comoda.
            {
                juce::TextButton* su[8] = { &songLeftBtn, &songRightBtn, &songShortBtn, &songLongBtn,
                                            &songInsertBtn, &songRemoveBtn, &songLoopBtn, &songDoubleBtn };
                static const char* kPie[8] = { "IZQ|pie", "DER|pie", "CORTO|pie", "LARGO|pie", "METER|pie", "QUITAR|pie", "BUCLE|pie", "DOBLAR|pie" };
                const auto letra = ZatiLookAndFeel::letraDePie();
                const auto ancho = [&letra] (const juce::String& t) { return (int) std::ceil (juce::GlyphArrangement::getStringWidth (letra, t)); };
                int pide = 0;
                for (auto* k : kPie) pide = juce::jmax (pide, ancho (T (k)));
                const int celda = (songDosCol ? colUtil : anchoPaleta - 2 * Metrics::panelSangria) / 8 - 2 * Metrics::aireTapa - 2;
                int pideHerr = 0;
                for (auto& h : kHerramientas) pideHerr = juce::jmax (pideHerr, ancho (T (h.pie)));
                const int mas = Metrics::filaPie - Metrics::hit;
                songPieAqui = songUtilAqui && filasUtil == Metrics::hit && filasHerr == Metrics::hit + Metrics::halfGap
                           && pide <= celda && pideHerr <= celda
                           && pideSong (filasUtil + 2 * mas, filasModo, laneComodo) <= topeCancion;
                if (songPieAqui) { filasUtil += mas; filasHerr += mas; }
                for (int i = 0; i < 8; ++i)
                    if (songPieAqui) su[i]->getProperties().set ("pie", T (kPie[i])); else su[i]->getProperties().remove ("pie");
                for (int i = 0; i < songToolBtns.size() && i < kNumHerramientas; ++i)
                    if (songPieAqui) songToolBtns[i]->getProperties().set ("pie", T (kHerramientas[i].pie));
                    else             songToolBtns[i]->getProperties().remove ("pie");
                songDoubleBtn.setButtonText (songPieAqui ? juce::String() : T ("DOBLAR"));
            }
            const int pedidoConSuelo = pideSong (songUtilAqui ? filasUtil : 0,
                                                 songModosAqui ? filasModo : 0, laneComodo);
            //  Y CUANDO NO SOBRA, SE CEDE: el reparto es el mismo en los dos
            //  sentidos. Antes solo subia -`if (sobra > 0)`- y el carril se
            //  quedaba en su alto comodo pidiendo mas tarjeta de la que hay,
            //  que es como en 412x480 la celda acabo en SEIS px: lo que la
            //  cuenta no cedia se lo quitaba `sheetFromBottom` de golpe y a lo
            //  ultimo que se maqueta. Se cede hasta el suelo declarado y ni un
            //  pixel mas.
            //  Y EL REPARTO SE REDONDEA HACIA ABAJO TAMBIEN CUANDO ES
            //  NEGATIVO, que la division entera de C++ no lo hace.
            //
            //  Trunca hacia CERO: -38 entre cuatro son -9 y no -10, asi que
            //  cediendo se cede de menos y la ficha vuelve a pedir mas de lo
            //  que hay. Medido en 412x480: 370 px sobre una tarjeta de 368,
            //  dos pixeles que `sheetFromBottom` se comia en silencio del
            //  ultimo carril. Es la misma trampa que el suelo de la fila del
            //  piano, por el otro lado.
            const int sobra   = topeCancion - pedidoConSuelo;
            const int reparto = (int) std::floor ((double) sobra / Playlist::kLanes);
            laneH = juce::jlimit (laneMin, laneMax, laneComodo + reparto);
        }
        auto inner = sheetFromBottom (songSheet,
                                      pideSong (songUtilAqui ? filasUtil : 0,
                                                songModosAqui ? filasModo : 0, laneH));
        auto titleRow = inner.removeFromTop (Metrics::hit);
        songCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));

        //  LAS DOS PESTANAS VAN EN EL RENGLON DEL TITULO Y NO EN UNA FILA
        //  PROPIA, y esto se midio antes de decidirlo.
        //
        //  El secuenciador las lleva en su fila y ahi cuesta `Metrics::tab`. Se
        //  copio, y el banco lo canto en la primera corrida: en 280x653 la
        //  celda de la linea de tiempo paso de 20.2 px a **9x25**, porque esta
        //  ficha ya llegaba al tope del 78% y `sheetFromBottom` se come lo que
        //  falta de lo ULTIMO que se maqueta - que aqui es lo unico para lo que
        //  la pagina existe. Es el mismo fallo que ya costo la fila de CADENA y
        //  la rejilla de la pagina PATRON, escrito una vez mas.
        //
        //  El renglon del titulo ya esta ahi, mide `Metrics::hit` y solo lleva
        //  una palabra pintada y una cruz: dos tapas cortas caben al lado sin
        //  costar un pixel de alto. El titulo se aparta solo, que es lo que
        //  `antesDe` hace desde que existe.
        {
            //  UNA sola desde que la ficha tiene una rejilla y no dos: el
            //  interruptor de vista se retiro con las dos vistas. Dice el
            //  ESTADO -cuantos compases se ven- y no cuesta un pixel de alto,
            //  que es lo unico que en esta ficha no sobra.
            auto zona = Lang::takeEnd (titleRow, juce::jmin (titleRow.getWidth() / 2,
                                                             Metrics::hit * 3));
            juce::TextButton* vb[1] = { &songZoomBtn };
            layoutModuleBar (zona, vb, 1, 1);
        }

        //  APAISADO, LA TARJETA SE PARTE EN DOS.
        //
        //  Girado, esta ficha ponia sus tres filas de tapas cruzando los 900
        //  px de ancho y le dejaba a la LINEA DE TIEMPO -que es para lo unico
        //  que existe la pagina- unos 80 px de alto para cuatro carriles:
        //  diecinueve pixeles por carril, la mitad de un dedo. Era la maqueta
        //  vertical estirada, no una maqueta apaisada.
        //
        //  Las tapas se van a una columna de la izquierda, apiladas, y la
        //  linea de tiempo se queda con el ancho que sobra Y CON TODO EL ALTO.
        //  Es la misma decision que ya tomo la ficha del secuenciador, y por
        //  la misma razon: la pantalla tiene la forma que tiene.
        auto columna = songDosCol ? Lang::takeStart (inner, colUtil) : juce::Rectangle<int>();
        if (songDosCol) Lang::takeStart (inner, Metrics::gap);
        auto& panel = songDosCol ? columna : inner;

        //  LOS GRUPOS DE ESTA FICHA, y SIN ROTULO. Las otras dos los heredan de
        //  bandas de nombre que ya estaban reservadas; aqui no hay ninguna, y
        //  ponerlas costaria tres renglones de 14 px que salen de lo unico para
        //  lo que existe la pagina - los cuatro carriles de la linea de tiempo,
        //  que en 280x653 ya andan por 21 px. El panel agrupa igual sin decir
        //  como se llama el grupo: lo que separa una paleta de una fila de
        //  herramientas no es su nombre, es que sean dos bloques.
        //  Abre y cierra, con la sangria en la pareja: ver `abre`/`cierra` de la
        //  ficha del pad y `Metrics::panelSangria`.
        songGrupos.clear();
        auto abreSong = [&panel] { panel.reduce (Metrics::panelSangria, 0); return panel.getY(); };
        auto cierraSong = [this, &panel] (int y0)
        {
            if (panel.getY() > y0)
                songGrupos.add ({ panel.getX(), y0, panel.getWidth(), panel.getY() - y0 });
            panel.expand (Metrics::panelSangria, 0);
        };

        //  El borde de arriba del panel de LA BROCHA, que empieza en la paleta
        //  y acaba en la fila de modos. Ver el cierre, dos bloques mas abajo.
        //
        //  Y CON EL AIRE DEL PANEL POR DELANTE. La paleta empezaba justo donde
        //  acaba el renglon del titulo, y `pintaPaneles` expande panelAireY
        //  hacia arriba: medido en 360x640, el panel empezaba en 106 y la tapa
        //  del zoom acababa en 108 - la losa cruzando por dentro de una tapa
        //  que no envuelve. Ver Tests/paneles.py, regla AJENO.
        panel.removeFromTop (Metrics::panelAireY);
        const int gBrocha = abreSong();

        // Palette: P1..P8.
        //
        //  Y SE MAQUETA SIEMPRE desde que la rejilla es UNA: la paleta elige
        //  que PATRON pinta la brocha, y con los clips en el mismo carril esa
        //  pregunta no desaparece nunca. Antes se apagaba en la vista de audio
        //  -que ya no existe- y habia que apagarla Y no colocarla, las dos
        //  cosas, o `resized()` le devolvia sus 44 px al maquetar.
        {
            auto row = panel.removeFromTop (Metrics::hit);
            //  OCHO EN UNA FILA SOLO SI CABEN A DEDO.
            //
            //  Girado ya se partia en dos, con el argumento de que en una
            //  columna de 300 px las ocho salen a 37 y el numero no se lee. El
            //  argumento es bueno y la condicion era mala: de pie en un movil
            //  estrecho salen a 26 px, peor todavia, y ahi no se partia. La
            //  pregunta es el ANCHO que hay, no como esta girado el telefono.
            //  La MISMA respuesta que decidio la altura, no una nueva: pedir
            //  con una cuenta y colocar con otra es como un carril se queda en
            //  nueve pixeles.
            const int porFila = porFilaPal;
            for (int f = 0; f < kNumPatterns / porFila; ++f)
            {
                auto fila = (f == 0) ? row : panel.removeFromTop (Metrics::hit);
                //  EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA.
                //
                //  Esta paleta sobresalia UN pixel por los dos lados respecto a
                //  la fila de brochas que comparte panel con ella -filas que
                //  empiezan en 5 y en 6, dicho por Tests/paneles.py- porque
                //  llevaba su margen escrito a mano y layoutModuleBar usa
                //  Metrics::aireTapa.
                //
                //  Y ponerle aireTapa a cada tapa SALIO PEOR, que es lo que
                //  hacia falta medir antes de creerselo: son ocho en una fila y
                //  cada pixel de margen se lo quitan a las ocho, asi que en
                //  412x915 pasaban de 41x40 a **39x40** - por debajo del dedo
                //  minimo, y expo.py saco 28 TOUCH nuevos. Cambiar un desliz de
                //  un pixel por un objetivo que no se puede tocar no es un
                //  arreglo, que es la misma regla que ya deshizo dos veces el
                //  reparto de las barras de modulos.
                //
                //  Asi que el pixel que falta se lo come la FILA una sola vez:
                //  el filo de fuera queda en aireTapa como el de cualquier otra
                //  fila, el hueco entre tapas sigue siendo el de siempre, y las
                //  ocho pierden 1/8 de pixel en vez de dos cada una.
                //  Y el filo de FUERA queda donde el de la fila: desde que
                //  `layoutModuleBar` alinea las suyas con el rectangulo que
                //  recibe, dejarlo en `aireTapa` ponia esta paleta dos pixeles
                //  mas dentro que la fila de brochas que comparte panel con
                //  ella - las mismas «filas que empiezan en 4 y en 6» que este
                //  parrafo ya arreglo una vez con la referencia anterior.
                fila = fila.expanded (Metrics::aireTapaDensa, 0);
                const int w = fila.getWidth() / porFila;
                for (int i = 0; i < porFila; ++i)
                {
                    const int k = f * porFila + i;
                    songPatBtns[k]->setBounds ((i < porFila - 1 ? fila.removeFromLeft (w) : fila)
                                                   .reduced (Metrics::aireTapaDensa, 0));
                }
                if (f + 1 < kNumPatterns / porFila) panel.removeFromTop (Metrics::halfGap);
            }
            panel.removeFromTop (Metrics::xs);
        }
        // Brush modes + song mode + DOBLAR.
        //
        //  Repartidos POR EL TEXTO QUE LLEVAN y no a cuartos: "CANCION" pide el
        //  doble que "DOBLAR", y a cuartos el arabe de SONIDO se cortaba. Es lo
        //  mismo que hacen las barras de modulos, y con la misma pregunta
        //  delante - si los cuatro no caben en una fila, dos filas de dos - que
        //  es lo que ya hicieron las cuatro pestanas de AJUSTES.
        {
            //  EN AUDIO, TRES Y NO CUATRO: DOBLAR duplica los compases de
            //  patron y en una banda de clips no significa nada todavia. Una
            //  tapa que se pulsa y no hace nada es peor que no tenerla.
            //  EN AUDIO SON CINCO: las dos brochas, el modo, GRABAR y el
            //  metronomo. GRABAR y CLIC van aqui y no en una fila propia
            //  porque una fila cuesta 44 px de lo unico para lo que existe la
            //  pagina - los carriles - y esta fila ya esta puesta.
            //  LA TIRA DE HERRAMIENTAS: cuatro iconos sin rotulo.
            //
            //  Se reparte por el DEDO y no por el texto -no hay texto- asi que
            //  la pregunta es 4 x Metrics::hit y no `moduleBarFits`, que mide
            //  rotulos. Con cuatro son 160 px y caben en las siete pantallas,
            //  incluida la mas estrecha que nadie fabrica.
            {
                const int n = songToolBtns.size();
                //  DOS FILAS DONDE SIETE NO CABEN. La celda es el dedo mas lo
                //  que el aire se come, y siete por 44 son 308: en 280 px la
                //  tira se parte 4+3 en vez de encoger la tapa, que es lo que
                //  se probo la primera vez y devolvio 222 TOUCH.
                const int celdaHerr = Metrics::hit + 2 * Metrics::aireTapa;
                const int filasHerrAqui = (panel.getWidth() >= n * celdaHerr) ? 1 : 2;
                auto fila = panel.removeFromTop (songPieAqui ? Metrics::filaPie : Metrics::hit);
                if (n > 0)
                {
                    //  A `Metrics::hit` por tapa y NO estirada: cuatro iconos
                    //  a todo lo ancho de la tarjeta se leerian como cuatro
                    //  tapas de otra cosa - lo que dice que son una familia es
                    //  que miden lo que mide un dedo y nada mas.
                    //
                    //  Y ARRIMADA AL FILO Y NO CENTRADA, que es lo que el banco
                    //  de paneles pidio: esta tira vive dentro del panel de la
                    //  brocha, y ahi «las filas empiezan todas en el mismo
                    //  sitio» no tiene excepcion legitima - centrada arrancaba
                    //  en 60 px donde sus hermanas arrancan en 6, y salieron 28
                    //  hallazgos en las siete pantallas. Alinearla no le cuesta
                    //  un pixel a la tapa; lo unico que se pierde es el centrado.
                    //
                    //  Y LA CELDA ES EL DEDO MAS LO QUE EL AIRE SE COME, que es
                    //  la unica forma de que la tapa ACABE midiendo cuarenta.
                    //  La primera version pidio la celda de `Metrics::hit`
                    //  clavada y la recorto `(aireTapa, 4)`: las cuatro salieron
                    //  a 36x32 y el banco lo canto con 222 TOUCH nuevos - en una
                    //  ficha donde ninguna de las once reglas duras se movio.
                    //  Es el mismo fallo que ya costo una medida en la tapa de
                    //  apagar del rack, donde el `reduced (1, 4)` de la fila
                    //  dejaba 38x40.
                    //
                    //  Y EL AIRE VERTICAL ES CERO Y NO CUATRO: la fila mide
                    //  `Metrics::hit` justo, asi que no hay holgura de la que
                    //  sacarlo. Es lo que `layoutModuleBar` hace desde que se
                    //  midio -acotar el aire a lo que sobra por encima del
                    //  dedo- y esta tira no pasa por ella porque se reparte por
                    //  el dedo y no por el texto.
                    const int porFila = (n + filasHerrAqui - 1) / filasHerrAqui;
                    //  Y SI LO QUE SOBRA NO DA PARA OTRA TAPA, SE REPARTE: con siete
                    //  a dedo clavado la tira se quedaba 27 px corta de sus dos
                    //  hermanas de panel y se leia como un hueco (visual#22).
                    const int anchoCelda = fila.getWidth() / porFila;
                    const bool reparte = filasHerrAqui == 1 && (songPieAqui || anchoCelda < celdaHerr + Metrics::sm);
                    const int celda = juce::jmin (celdaHerr, anchoCelda);
                    //  Por el borde de ENTRADA y no por la izquierda: en
                    //  arabe la fila empieza a la DERECHA, y leer siempre la
                    //  izquierda daba por bueno alli justo lo que se rechaza
                    //  aqui - siete hallazgos, uno por pantalla y solo en `ar`.
                    //  Es la misma leccion que el propio banco de paneles tiene
                    //  escrita sobre por que mide el borde de entrada.
                    //  Y EL FILO DE FUERA SE ALINEA POR LA FILA Y NO POR
                    //  LA TAPA, que es lo mismo que ya hacen `layoutModuleBar`
                    //  y la paleta de patrones: la celda le quita `aireTapa` a
                    //  cada tapa, asi que sin expandir la zona la PRIMERA
                    //  arrancaba dos pixeles mas dentro que sus hermanas de
                    //  panel — «filas que empiezan en 4/6 px», 28 hallazgos en
                    //  `Tests/paneles.py` con las once reglas duras en cero. El
                    //  aire entre tapas es aire ENTRE hermanas y no vale en los
                    //  dos extremos de la fila.
                    int puestas = 0;
                    for (int f = 0; f < filasHerrAqui; ++f)
                    {
                        auto renglon = (f == 0) ? fila
                                                : (panel.removeFromTop (Metrics::halfGap),
                                                   panel.removeFromTop (Metrics::hit));
                        const int enEsta = juce::jmin (porFila, n - puestas);
                        auto ancha = renglon.expanded (Metrics::aireTapa, 0);
                        auto zona  = reparte ? ancha : Lang::takeStart (ancha, celda * enEsta);
                        for (int i = 0; i < enEsta; ++i)
                            songToolBtns[puestas + i]->setBounds (zona.removeFromLeft (reparte ? zona.getWidth() / (enEsta - i) : celda)
                                                                     .reduced (Metrics::aireTapa, 0));
                        puestas += enEsta;
                    }
                }
                panel.removeFromTop (Metrics::xs);
            }

            //  LAS MISMAS CINCO SIEMPRE. Eran cinco en la banda de audio y
            //  tres en la de patrones, o sea dos filas que mantener; con la
            //  rejilla fundida GRABAR, el clic y AUTO valen para lo que haya
            //  en el carril, que es todo.
            juce::TextButton* sb[5] = { &songPadModeBtn, &songRecBtn, &songClickBtn,
                                        (juce::TextButton*) &autoBtn, &songModeBtn };
            const int nBrochas = 5;
            //  APAGADAS Y SIN SITIO donde la fila no cabe. Ver songModosAqui:
            //  apagar sin vaciar los limites deja cinco tapas invisibles con
            //  las coordenadas de la ultima ventana, que para todo lo que mide
            //  geometria siguen estando ahi.
            for (auto* b : sb) b->setVisible (songModosAqui);
            if (! songModosAqui)
            {
                for (auto* b : sb) b->setBounds ({});
            }
            else if (moduleBarFits (panel.getWidth(), sb, nBrochas))
            {
                layoutModuleBar (panel.removeFromTop (Metrics::hit), sb, 0, nBrochas);
            }
            else
            {
                //  Y EN DOS FILAS DONDE NO CABEN, que es la misma pregunta
                //  que ya deciden BANCO y PADS. En audio, arriba las dos
                //  brochas y abajo lo que ACTUA - grabar, el clic y el modo.
                const int arriba = 1;   // la brocha SONIDO; lo que ACTUA baja
                layoutModuleBar (panel.removeFromTop (Metrics::hit), sb, 0, arriba);
                panel.removeFromTop (Metrics::xs);
                juce::TextButton* sc[4] = { &songRecBtn, &songClickBtn,
                                            (juce::TextButton*) &autoBtn, &songModeBtn };
                layoutModuleBar (panel.removeFromTop (Metrics::hit), sc, 0, 4);

            }
            //  LA PALETA Y LAS BROCHAS SON UN SOLO PANEL, no dos. Entre las dos
            //  filas hay Metrics::xs y dos paneles a cuatro pixeles se tocan -
            //  o sea que dibujar dos ahi es dibujar cero, que es el intento que
            //  ya esta contado en el secuenciador.
            //
            //  Y separarlas costaria cuatro pixeles de alto que salen de lo
            //  unico para lo que existe esta pagina: en 280x653 el carril anda
            //  por 21 px y son cuatro carriles. Ademas la lectura buena es esa:
            //  P1..P8 dice QUE pinta la brocha y SONIDO con QUE pinta -
            //  las dos son la brocha. Lo otro son las nueve herramientas, que
            //  actuan sobre lo que YA esta puesto.
            cierraSong (gBrocha);
            panel.removeFromTop (Metrics::sm);
        }

        //  LAS HERRAMIENTAS DE ARREGLO, en su propia fila y separadas de las
        //  brochas: las de arriba eligen QUE se pinta y estas mueven lo que ya
        //  esta puesto. Mezcladas en una sola fila, INSERTAR quedaba al lado de
        //  SONIDO y las dos parecian la misma clase de cosa.
        //  Y SON DIEZ Y SE MAQUETAN SIEMPRE: DOBLAR baja aqui desde la fila de
        //  modos -que con la rejilla fundida ya son cinco tapas- y las diez
        //  mueven la LINEA DE TIEMPO, o sea lo que haya en el carril, patrones
        //  y clips. La MISMA lista que decidio la altura, no una parecida.
        {
            const int gUtil = abreSong();
            juce::TextButton* su[8] = { &songLeftBtn, &songRightBtn, &songShortBtn,
                                        &songLongBtn, &songInsertBtn, &songRemoveBtn,
                                        &songLoopBtn, &songDoubleBtn };
            //  APAGADAS Y SIN SITIO donde la fila no cabe. Ver songUtilAqui.
            for (auto* b : su) b->setVisible (songUtilAqui);
            //  La MISMA pregunta que decidio la altura y no otra parecida: por
            //  el DEDO, que estas nueve son iconos sin rotulo y `moduleBarFits`
            //  mide rotulos. Pedir con una cuenta y colocar con otra es como
            //  una fila se sale de la tarjeta.
            //  Y LA ESCASEZ SE REPARTE, que con diez es lo que separa una fila
            //  corta de una tapa huerfana: cuatro filas de tres dejarian la
            //  ultima con UNA, y una tapa sola al final de una rejilla se lee
            //  como que falta algo. Se reparten 3, 3, 2 y 2.
            const int filas = (panel.getWidth() >= 8 * Metrics::hit) ? 1
                            : (panel.getWidth() >= 4 * Metrics::hit) ? 2 : 4;
            int puesto = 0;
            if (songPieAqui)   // ocho iguales, cada una con su nombre
            {
                auto zona = panel.removeFromTop (Metrics::filaPie).expanded (Metrics::aireTapa, 0);
                for (int i = 0; i < 8; ++i)
                    su[i]->setBounds (zona.removeFromLeft (zona.getWidth() / (8 - i)).reduced (Metrics::aireTapa, 0));
            }
            //  Y donde la fila se cayo no se recorre: un bucle que coloca cero
            //  tapas sigue gastando `removeFromTop (hit)` por vuelta, o sea
            //  que la ficha reservaria el alto que la cuenta ya no pide - la
            //  misma figura de reservar y tirar que esta ficha ya pago dos
            //  veces.
            for (int f = 0; songUtilAqui && ! songPieAqui && f < filas; ++f)
            {
                const int quedan = 8 - puesto;
                const int enEsta = (quedan + (filas - f) - 1) / (filas - f);
                layoutModuleBar (panel.removeFromTop (Metrics::hit), su + puesto, 0, enEsta);
                puesto += enEsta;
                if (f < filas - 1) panel.removeFromTop (Metrics::halfGap);
            }
            if (! songUtilAqui)
                for (auto* b : su) b->setBounds ({});
            cierraSong (gUtil);
            panel.removeFromTop (Metrics::sm);
        }

        //  LA TIRA DE LA BANDA: COPIAR · CORTE · PEGAR · BORRAR.
        //
        //  SOLO EXISTE CON BANDA, que es la regla que el piano ya escribio: una
        //  tapa que no puede hacer nada no es informacion, y cuatro tapas
        //  apagadas encima de la linea de tiempo cuestan 44 px de lo unico para
        //  lo que esta pagina existe. Y PEGAR solo con portapapeles, por lo
        //  mismo. En el orden en que se usan, con el dedo entero cada una.
        {
            juce::TextButton* ss[8] = { &songCopiaBtn, &songCorteSelBtn,
                                        &songPegaBtn, &songBorraSelBtn, &songAudioSelBtn, &songMarcadorBtn,
                                        &songAutoSelBtn, &songAutoLapizBtn };
            const bool hayBanda = songSel.activa();
            if (! hayBanda) songAutoLapizBtn.setToggleState (false, juce::dontSendNotification);   // PP3
            songGrid.lapizAuto = hayBanda && songAutoLapizBtn.getToggleState();
            for (auto* b : ss) b->setVisible (hayBanda);
            songPegaBtn.setEnabled (! songPortapapeles.bloques.empty()
                                    || ! songPortapapeles.clips.empty());
            if (! hayBanda)
            {
                for (auto* b : ss) b->setBounds ({});
            }
            else
            {
                const int gSel = abreSong();
                //  CERO: apaisado bajo la columna no tiene alto para dos filas; una apretada antes que tapas de alto cero.
                if (moduleBarFits (panel.getWidth(), ss, 8) || songSelUnaFila
                    || panel.getHeight() < 2 * Metrics::hit + Metrics::sm)   // LS8 PP3
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss, 0, 8);
                else if (panel.getWidth() >= 260
                         || (moduleBarFits (panel.getWidth(), ss, 4) && moduleBarFits (panel.getWidth(), ss + 4, 4)))
                {
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss, 0, 4);
                    panel.removeFromTop (Metrics::sm);
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss + 4, 0, 4);
                }
                else   // PP3 en el telefono mas estrecho cuatro no caben: 3+3+2
                {
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss, 0, 3);
                    panel.removeFromTop (Metrics::sm);
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss + 3, 0, 3);
                    panel.removeFromTop (Metrics::sm);
                    layoutModuleBar (panel.removeFromTop (Metrics::hit), ss + 6, 0, 2);
                }
                cierraSong (gSel);
                panel.removeFromTop (Metrics::sm);
            }
        }

        //  EL TRANSPORTE y el largo, en la misma fila: PLAY primero porque es
        //  lo que se toca mas, y el largo con lo que sobre. Girado va DEBAJO DE
        //  LA LINEA DE TIEMPO y no al final de la columna - ver la altura.
        auto& pie = songDosCol ? inner : panel;
        auto bottom = pie.removeFromBottom (Metrics::btn);
        {
            const int pw = juce::jmax (Metrics::hit * 2, bottom.getWidth() / 4);
            //  DOS de aire y no seis: la fila mide 44 y seis por lado dejaban
            //  PLAY en 32, por debajo del suelo de 40. Es la tapa que se toca
            //  con la cancion rodando, asi que es la ultima que puede encoger.
            songPlayBtn.setBounds (Lang::takeStart (bottom, pw).reduced (Metrics::halfGap, Metrics::keyAir));
            //  Idem: seis por arriba y seis por abajo de una fila de 44 dejan
            //  el mando del largo de la cancion en 32.
            songLenSlider.setBounds (bottom.reduced (Metrics::halfGap,
                                                     juce::jmax (0, (bottom.getHeight() - Metrics::hit) / 2)));
        }
        pie.removeFromBottom (Metrics::xs);

        //  LA BARRA DE LA LINEA DE TIEMPO, donde estaba la fila de paginas.
        //
        //  Su rango va en COMPASES: el primero visible, cuantos se ven -que es
        //  lo que dice el zoom- y los que la cancion tiene. Asi el pulgar mide
        //  la fraccion que se esta mirando y se arrastra compas a compas, en
        //  vez de saltar de ocho en ocho.
        //
        //  Y DIBUJA EL CABEZAL sobre el total, que es lo que la fila de tapas
        //  hacia pintando de rojo la pagina que tocaba: sin eso, con la cancion
        //  rodando fuera de la vista no habria forma de saber por donde va.
        if (songHayBarra)
        {
            songBarra.setVisible (true);
            songBarra.setBounds (pie.removeFromBottom (BarraVista::kGrueso));
            songBarra.ponRango (songGrid.getPrimerCompas(),
                                songGrid.getCompasesVista(),
                                engine.getSongLength());
            //  El CABEZAL lo pone `refreshSong` y no aqui: se mueve treinta
            //  veces por segundo y `resized` corre cuando cambia la ventana.
            //  Una funcion, un dueño.
        }
        else
        {
            //  Apagar Y vaciar los limites, las dos cosas: un componente
            //  invisible que conserva sus coordenadas sigue estando ahi para
            //  todo lo que mida geometria.
            songBarra.setVisible (false);
            songBarra.setBounds ({});
        }
        inner.removeFromBottom (Metrics::xs);

        songGrid.setBounds (inner);
    }
}

void MainComponent::maquetaMix()
{
    // MIX sheet: the sixteen channel strips of one bank, in a panel that scrolls.
    {
        //  The rows no longer negotiate with the card for their height: they
        //  are Metrics::row, always, and the card shows as many of them as it
        //  has room for. What used to be a 24 px row on a small phone - with
        //  a 20 px mute button on it - is now a scroll.
        //  FORTY-FOUR, NOT FORTY. At Metrics::hit the row lost one pixel top
        //  and bottom to its own air and two more to each control's, and M and
        //  S came out 36x36 on every screen in the matrix - under the forty the
        //  rest of the app is held to, on the two keys you hit fastest while
        //  something is playing. Four pixels of row is what buys them.
        //
        //  Y LAS DIECISEIS ENTRAN, desde el telefono: «tienen que entrar todos
        //  los canales en el pop up del mixer, o si no es una jodienda para
        //  girar los knobs de paneo». La ficha PIDE la fila plena para las
        //  dieciseis -`filaPlena`, que es lo que la tarjeta recorta si no le
        //  cabe- y las filas se reparten lo que la tarjeta dio: ver `rowH`
        //  mas abajo, donde ya se sabe cuanto quedo.
        const int filaPlena = Metrics::row;
        //  Dieciseis pads de un banco o dieciseis canales de un banco: la
        //  pagina de CANALES tiene dos, A y B (canBank), desde el telefono:
        //  «que aparezca una A y una B arriba separando los 32 canales en 16
        //  y 16, asi entraria en una pantalla como esta en los pads». Es lo
        //  que hace que las dos paginas pidan la misma ficha y que la de
        //  canales entre sin barra donde entra la de pads.
        const int kMixFilas = kPadsPerBank;
        //  La fila de chips, en las dos paginas: cuatro bancos o dos.
        const int tabsH = Metrics::tab + Metrics::sm;
        //  Y el master cuenta como mueble: es una fila fija que no se desplaza,
        //  asi que si no entra en la cuenta se la come al Viewport y la mesa
        //  pierde media fila de canal en las pantallas justas.
        const int masterH = Metrics::btn + Metrics::xs;
        const int mixFurniture = Ficha::cromoConPestanas (tabsH)
                               + Metrics::btn + masterH + Metrics::lg;
        auto inner = sheetFromBottom (mixSheet,
                                      mixFurniture + (wideFace ? kMixFilas / 2 : kMixFilas) * filaPlena);
        auto titleRow = inner.removeFromTop (Metrics::hit);
        mixCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        inner.removeFromTop (Metrics::sm);

        //  EL INTERRUPTOR DE VISTA VA EN EL RENGLON DEL TITULO, no en la fila
        //  de chips — y eso es una medida y no una preferencia.
        //
        //  Estuvo en la fila de los bancos, como una quinta tapa, y el banco lo
        //  canto: cinco chips en 280x653 dejan los cuatro bancos en **29 px de
        //  ancho** contra un dedo de 40, o sea 35 TOUCH nuevos en pantallas que
        //  ya estaban. Es exactamente el caso que la ficha de CANCION ya tenia
        //  resuelto y escrito: con DOS vistas basta un interruptor, y el
        //  renglon del titulo mide `Metrics::hit` y solo lleva una palabra
        //  pintada y una cruz, asi que una tapa corta cabe ahi sin costar un
        //  pixel de alto. El titulo se aparta solo con `antesDe`.
        {
            //  LAS DOS VISTAS, LAS DOS A LA VISTA: una sola tapa que decia PADS no contaba si era donde estas o a donde vas.
            juce::TextButton* vb[2] = { &mixPadsBtn, &mixVistaBtn };
            auto zona = Lang::takeEnd (titleRow, juce::jmin (titleRow.getWidth() * 3 / 5, Metrics::hit * 4));
            layoutModuleBar (zona, vb, 2, 2);
        }

        {
            //  Y LA FILA DE CHIPS ES LA DE LOS BANCOS, con sus cuatro tapas
            //  de siempre en PADS y las dos primeras -A y B- en CANALES, que
            //  son los treinta y dos canales en dos de dieciseis (canBank).
            //  Las mismas tapas, el mismo sitio y las mismas letras: «banco
            //  B» es lo mismo en las dos paginas de la ficha.
            auto tabs = inner.removeFromTop (Metrics::tab);
            if (mixPage == mixPageCanales)
            {
                juce::TextButton* pb[kCanBancos] = { mixBankBtns[0], mixBankBtns[1] };
                layoutModuleBar (tabs, pb, 0, kCanBancos);
                for (int b = kCanBancos; b < kNumBanks; ++b) mixBankBtns[b]->setBounds ({});
            }
            else
            {
                juce::TextButton* pb[kNumBanks] = { mixBankBtns[0], mixBankBtns[1],
                                                   mixBankBtns[2], mixBankBtns[3] };
                layoutModuleBar (tabs, pb, 0, kNumBanks);
            }
            inner.removeFromTop (Metrics::sm);
        }

        //  Aire SOLO a los lados: la fila mide Metrics::btn -44- y quitarle
        //  cuatro por arriba y cuatro por abajo dejaba las dos tapas en 36,
        //  por debajo del dedo minimo de 40. Es el mismo fallo que
        //  layoutModuleBar tenia con el mismo numero, escrito a mano aqui.
        auto bottom = inner.removeFromBottom (Metrics::btn);
        //  LA MISMA FILA EN LAS DOS PAGINAS: RACK a la derecha y SIN SOLO en
        //  lo que queda. Aqui habia una rama que en CANALES le daba el renglon
        //  entero al RACK, «porque el solo es de un pad y esa pagina no tiene
        //  ninguno» — y esa pagina tiene treinta y dos tapas de solo desde que
        //  la mesa las gano. Un reparto distinto entre las dos vistas de la
        //  MISMA ficha mueve el RACK de sitio al cambiar de vista, que es la
        //  misma razon por la que S y M se piden en el mismo orden arriba.
        rackButton.setBounds (bottom.removeFromRight (bottom.getWidth() / 3)
                                  .reduced (Metrics::halfGap, Metrics::centraDedo));
        //  efectos#rutas: en CANALES, ENVIOS entre SIN SOLO y RACK; el RACK no se mueve.
        mixEnviosBtn.setBounds (mixPage == mixPageCanales ? bottom.removeFromRight (bottom.getWidth() / 2)
                                                                  .reduced (Metrics::halfGap, Metrics::centraDedo)
                                                          : juce::Rectangle<int>());
        mixClearSolo.setBounds (bottom.reduced (Metrics::halfGap, Metrics::centraDedo));
        inner.removeFromBottom (Metrics::xs);

        //  EL MASTER, encima de las dos tapas y debajo de los canales. Fuera
        //  del Viewport a proposito: los dieciseis canales se desplazan y este
        //  no, que un master que hay que buscar arrastrando no es un master.
        {
            auto fila = inner.removeFromBottom (Metrics::btn);
            //  El rotulo se lleva lo mismo que el nombre de un canal, para que
            //  el fader del master empiece donde empiezan los otros dieciseis:
            //  una mesa se lee por donde estan los pomos, y uno desalineado se
            //  lee como otra cosa.
            masterLabel.setBounds (Lang::takeStart (fila, anchoNombreCanal (fila.getWidth()))
                                       .reduced (Metrics::aireTapa, 0));
            //  Y el numero cae si no cabe, con el mismo criterio que los
            //  canales: un fader que no se puede apuntar es peor que un fader
            //  sin cifra.
            //  La cifra va dentro de la barra, asi que no hay casilla que
            //  tirar ni condicion que la tire: ver el ramal "fader".
            masterFader.setBounds (fila.reduced (Metrics::aireTapa, Metrics::centraDedo));
            inner.removeFromBottom (Metrics::xs);
        }

        //  APAISADO, DOS COLUMNAS DE OCHO.
        //
        //  Dieciseis canales apilados son 792 px de contenido, y girado la
        //  ventana tiene 412: la mesa entera son TRES pantallas de arrastre
        //  para mirar dieciseis faders, con 900 px de ancho vacios al lado.
        //  Dos columnas de ocho parten el arrastre por la mitad y usan el
        //  ancho que la pantalla ya tiene. Cada fila sigue siendo la misma
        //  fila: no se quita ningun control, se reparte el sitio.
        const int columnas = wideFace ? 2 : 1;
        //  Dieciseis pads de un banco o dieciseis canales de un banco: la
        //  cuenta es la misma, que es lo que hace que la pagina de canales no
        //  traiga geometria nueva.
        const int cuantas  = kPadsPerBank;
        const int porCol   = cuantas / columnas;
        //  LA FILA MIDE LO QUE LA TARJETA DA, para que entren todas. Del
        //  telefono: «tienen que entrar todos los canales en el pop up del
        //  mixer, o si no es una jodienda para girar los knobs de paneo». Lo
        //  era, y por dos cosas medidas: en 393x851 la tarjeta ensena once
        //  filas de 44 y las otras cinco se arrastran, y el Viewport arrastra
        //  la lista con el MISMO gesto con el que se gira el knob -un dedo
        //  que sube sobre el pan mueve el pan Y la lista-. Sin nada que
        //  arrastrar no hay gesto que robar; y donde si lo hay, los faders y
        //  los knobs llevan `setViewportIgnoreDragFlag`.
        //
        //  Las filas se reparten el alto que quedo: `rowH` es la fila plena
        //  o lo que toca a cada una, lo que sea menor, y nunca por debajo de
        //  `Metrics::xl` (24): con menos no cabe la banda del fader -20- con
        //  su aire. Donde ni a 24 entran -280x653, 360x640, girado- la mesa
        //  vuelve a ser lo que era, dieciseis filas plenas que se arrastran
        //  con su barra. Medido: en 393x851 -la del movil- la tarjeta deja
        //  519 para dieciseis, o sea filas de 32, con el fader y los switches
        //  de 28 de alto; en 412x915, 583 y filas de 36; en 360x800, 29; en
        //  800x1280 entran las dieciseis plenas. Tests/canales.py, la regla
        //  quince, mide que entran.
        //
        //  Y EN LAS DOS PAGINAS. Estuvo solo en la de pads: repartirle el
        //  alto a treinta y dos canales daba filas de 27 en 800x1280. Desde
        //  que la de canales va en dos bancos de dieciseis (canBank) son las
        //  mismas dieciseis filas que la de pads, y entran igual: del
        //  telefono, «asi entraria en una pantalla como esta en los pads».
        //  barra#1: sin barra en ninguna pantalla; donde no entran a 24, entran mas finas.
        const bool reparte = inner.getHeight() / porCol >= Metrics::xs;
        int rowH = reparte ? juce::jmin (filaPlena, inner.getHeight() / porCol) : filaPlena;
        //  Y DONDE HAY ARRASTRE, LAS FILAS QUE SE VEN SE REPARTEN EL CAJON.
        //
        //  El cajon encajaba a un numero entero de filas PLENAS y lo que
        //  sobraba -hasta 43 px, casi una fila- se lo quedaba el aire de
        //  abajo: la foto del telefono, MEZCLA · CANALES en 412x915, ensenaba
        //  doce filas y una franja vacia de una fila entre la ultima y el
        //  MASTER. «¿Por que la pantalla de canales sigue siendo asi?».
        //  Encoger la fila para que entre una mas no vale -43 deja la S y la
        //  M en 39, bajo el dedo-, asi que el sobrante se reparte entre las
        //  filas enteras que caben: en esa foto, doce de 47 y seis pixeles
        //  de resto en vez de cuarenta y dos. Con tope en `row + md`, que
        //  solo toca cuando cabe UNA fila. Medido con canales.py, regla 18.
        //
        //  Y lo que aun sobra -menos que filas a la vista- se lo queda el
        //  aire de abajo, que es donde ya hay una frontera: en reposo la
        //  ultima fila que se ve sale entera, no partida por la mitad, que es
        //  lo que se ve al abrir y lo que sale en toda foto. Solo cuando HAY
        //  arrastre: sin el, las filas ya miden lo que la tarjeta da.
        //  Y SOLO SI CABE UNA FILA: antes de que la tarjeta tenga alto -el
        //  primer `resized`- `inner` mide cero, y repartir cero entre una fila
        //  da una fila de cero, y el resto de dividir por ella mataba la app
        //  al arrancar (SIGFPE, medido con canales.py).
        mixSobra = 0;
        if (porCol * rowH > inner.getHeight() && inner.getHeight() >= rowH)
        {
            const int enteras = inner.getHeight() / rowH;
            rowH = juce::jmin (filaPlena + Metrics::md, inner.getHeight() / enteras);
            mixSobra = inner.getHeight() % rowH;
            if (mixSobra > 0) inner.removeFromBottom (mixSobra);
        }
        const int contentH = porCol * rowH;
        //  LA BARRA DE LA CASA, al final de las filas y solo si hay mas filas
        //  que sitio: la misma pareja barra + halfGap que lleva el piano, del
        //  grueso de un dedo porque se arrastra. Del telefono: «la barra que
        //  aparece en el mixer no deberia ser la de JUCE, deberia ser hecha
        //  en la app, como alguna barra mas que aparece por ahi». Las filas
        //  miden lo que queda de `inner`, y la S de cada fila acaba a
        //  `halfGap` de la barra, que acaba donde la cruz del titulo.
        //
        //  Y SOLO SI LA FILA SE LA PUEDE PAGAR. Medido en 280x653 con expo.py:
        //  con la barra puesta el fader del pad quedaba en 31 px de ancho -el
        //  nombre a su suelo de 58, M y S a 40 y la barra con su aire 44- y
        //  un fader de 31 no se puede apuntar: la misma escalera que tira el
        //  pan y el ancho antes que el fader. Donde al fader no le queda un
        //  dedo con la barra puesta, la barra se queda fuera y la mesa se
        //  sigue arrastrando por las filas, que es como se arrastraba antes.
        //  La cuenta es la de la fila de un pad de mas abajo, en su suelo:
        //  nombre, S y M en su minimo de 32 -el ST y el pan ya se cayeron-,
        //  sus dos halfGap y el aire del fader por la izquierda.
        const int anchoColConBarra = (inner.getWidth() - BarraVista::kGrueso - Metrics::halfGap) / columnas;
        const int faderConBarra    = anchoColConBarra - anchoNombreCanal (anchoColConBarra)
                                   - 2 * (Metrics::hit - Metrics::sm) - 2 * Metrics::halfGap - Metrics::aireTapa;
        const bool hayBarra = contentH > inner.getHeight() && faderConBarra >= Metrics::hit;
        mixBarra.setVisible (hayBarra);
        if (hayBarra)
        {
            mixBarra.setBounds (Lang::takeEnd (inner, BarraVista::kGrueso));
            Lang::takeEnd (inner, Metrics::halfGap);
        }
        else
        {
            mixBarra.setBounds ({});
        }
        mixScroll.setBounds (inner);
        mixRows.setSize (juce::jmax (80, inner.getWidth()), contentH);
        mixFilaAlto = rowH;
        sincronizaMixBarra();

        auto rows = mixRows.getLocalBounds();
        const int anchoCol = rows.getWidth() / columnas;
        juce::Rectangle<int> columna;

        //  LAS TIRAS DE CANAL, con la misma fila menos el pan: el sitio en la
        //  imagen es del PAD -es lo que se coloca- y en su hueco va la cuenta de
        //  pads, que la pinta `paintMixRows`.
        //
        //  Y CON SOLO, que es lo que este parrafo decia que no. Las dos tapas se
        //  piden en el MISMO orden que en la fila de un pad -S y luego M leidas
        //  desde la derecha- porque es la misma mano la que las busca: cambiar
        //  el orden entre las dos paginas de la misma ficha es pedirle a quien
        //  toca que mire antes de apretar, en la pagina que se usa sonando.
        if (mixPage == mixPageCanales)
        {
            //  Los dieciseis del banco de canales que esta delante, como los
            //  dieciseis pads del suyo mas abajo.
            for (int c = canBank * kPadsPerBank; c < (canBank + 1) * kPadsPerBank; ++c)
            {
                const int enBanco = c - canBank * kPadsPerBank;
                if (enBanco % porCol == 0)
                    columna = (enBanco / porCol < columnas - 1)
                                ? Lang::takeStart (rows, anchoCol) : rows;

                auto row = columna.removeFromTop (rowH).reduced (columnas > 1 ? Metrics::halfGap : 0, Metrics::aireTapaDensa);
                canRowX[(size_t) c] = row.getX();
                canRotulos[c]->setBounds (row.removeFromLeft (anchoNombreCanal (columna.getWidth())));

                //  Y EN EL MISMO ORDEN Y CON EL MISMO HUECO que en la fila de
                //  un pad: la S en el borde, la M a `halfGap` de ella. Estaba
                //  al reves -la M en el borde y la S a un pixel- con el
                //  parrafo de arriba diciendo que no; la foto del telefono lo
                //  enseno. Tests/canales.py, regla 18.
                if (mixEnvios)
                {
                    //  efectos#rutas: donde iba la S, el canalon de los cables; donde la M, el knob. El fader no cambia de ancho.
                    row.removeFromRight (Metrics::hit + Metrics::halfGap);
                    canEnvios[c]->setBounds (row.removeFromRight (Metrics::hit).reduced (0, Metrics::aireTapaDensa));
                    row.removeFromRight (Metrics::halfGap);
                    canSolos[c]->setBounds ({});
                    canMutes[c]->setBounds ({});
                }
                else
                {
                canSolos[c]->setBounds (row.removeFromRight (Metrics::hit).reduced (0, Metrics::aireTapaDensa));
                row.removeFromRight (Metrics::halfGap);
                canMutes[c]->setBounds (row.removeFromRight (Metrics::hit).reduced (0, Metrics::aireTapaDensa));
                row.removeFromRight (Metrics::halfGap);
                canEnvios[c]->setBounds ({});
                }

                canFaders[c]->setBounds (row.reduced (Metrics::aireTapa, Metrics::aireTapaDensa));
            }
        }
        else
        for (int i = mixBank * kPadsPerBank; i < (mixBank + 1) * kPadsPerBank; ++i)
        {
            const int enBanco = i - mixBank * kPadsPerBank;
            if (enBanco % porCol == 0)
                columna = (enBanco / porCol < columnas - 1)
                            ? Lang::takeStart (rows, anchoCol) : rows;

            auto row = columna.removeFromTop (rowH).reduced (columnas > 1 ? Metrics::halfGap : 0, Metrics::aireTapaDensa);
            mixRowX[(size_t) i] = row.getX();
            row.removeFromLeft (anchoNombreCanal (columna.getWidth()));   // chip + number + name
            //  Padding here is not decoration, it is the hit area coming off
            //  the control. The pan was losing twelve pixels of a forty-pixel
            //  row to margins and ending up shorter than the M and S beside it.
            //  M and S are two different decisions about the channel, not one
            //  two-letter control, so they get the same air as everything else
            //  on the row.
            //  Reduced vertically only. Two pixels off each side of a cell that
            //  is exactly Metrics::hit wide is a 36 px key, and the air was
            //  already there: the halfGap between them is what separates M from
            //  S, so taking it out of the key as well paid for the same gap
            //  twice and left both under the floor on every screen measured.
            //  Y LOS DOS BOTONES CEDEN ANTES QUE EL PAN. Del telefono, con la
            //  mesa a 400 dp de ancho y sin pan: «haz los botones menos
            //  anchos, tiene que entrar todo en una fila». El pan entra
            //  cuando lo que queda tras S y M llega a `kFilaConPan` -el suelo
            //  del fader mas el tercio que el pan se lleva de esa cuenta,
            //  ver abajo-; donde le faltan unos pixeles, S y M se estrechan
            //  LO JUSTO, nunca por debajo de `hit - sm` (32), y solo si con
            //  eso el pan entra de verdad: estrecharlos para que el pan siga
            //  fuera seria pagar sin cobrar. El numero es el suelo del fader
            //  mas la celda del pan, 96 + 44. (Fue 96 + 47 cuando el pan se
            //  llevaba un tercio del resto, y antes 144, que en 412
            //  estrechaba M a 39 para nada: ahi el resto es 143 y el pan ya
            //  entraba.) Medido con la celda del pan en 44: 412 no se toca
            //  (M 40, fader 95); 400 baja M a 37, 393 -la del banco- y 392 a
            //  34, y en los tres el pan entra con 40 y el fader en 92 o 93 de
            //  bordes; 384 se queda en 40 y sin pan, porque ni a 32 le llega
            //  (resto 120, faltan 20). Tests/canales.py, regla de la fila
            //  con pan.
            //
            //  Y LA CELDA DEL PAN ES UN DEDO Y SU AIRE, no un tercio de la
            //  fila: el pan es un knob -ver drawRotarySlider- y un knob es
            //  redondo, asi que el ancho de mas que le daba el tercio (47 en
            //  412, 64 en una tableta) era aire entre el fader y el pan, que
            //  es lo que del telefono llego como «demasiado hueco entre el
            //  fader y el knob». Lo que no se lleva el pan es recorrido del
            //  fader.
            //
            //  Y LOS HUECOS SON TODOS EL MISMO. Del telefono, con la foto del
            //  knob en su celda de 44: «la distancia que quiero que guarden es
            //  la que hay entre los botones M y S». Cada hueco de la fila
            //  -fader a pan, pan a ST, ST a M, M a S- es `halfGap`, el que
            //  separaba M de S. Lo que lo hace posible es que la celda del pan
            //  mide lo que su tinta (`ZatiLookAndFeel::anchoCeldaPan`: la L,
            //  su aire, el dial, su aire y la R) y que el fader pinta su celda
            //  hasta el borde derecho: lo que la maqueta deja es lo que se ve,
            //  y canales.py -la regla dieciseis- lo mide por la tinta.
            //
            //  Y SON TRES SWITCHES, S, M y ST -mono o estereo, ver
            //  mixEstereos-, leidos desde la derecha, con el fader llevandose
            //  lo que queda. El orden en que ceden: los tres se estrechan
            //  juntos hasta 32 (`hit - sm`); luego se cae el ST -su mando a
            //  tamano real esta en EL PAD, a un toque-; luego el pan, por lo
            //  mismo; y el fader no baja de `kFaderSuelo`. El suelo del fader
            //  era 96 y pasa a 64, un dedo y medio, y es una ELECCION, no
            //  una necesidad: con 96 y la celda del pan a su tinta los tres
            //  switches entran en el movil de 393 -la cuenta sobre la fila
            //  medida, 251: los tres a 34 y el fader en 97- pero bajo 384 se
            //  cae el ST (360x800, fila de 228: 26 por switch, menos de 32)
            //  y en 360x640 (194) tambien el pan. Con 64 entran los tres y
            //  el pan hasta 360x800 y en 360x640 queda el pan, que es lo que
            //  el telefono pidio -los tres switches, y girar el pan sin
            //  jodienda-, al precio de un fader mas corto en el movil: 79 en
            //  vez de 97. El fader se arrastra en relativo
            //  -setSliderSnapsToMousePosition- y su cifra se acorta antes que
            //  cortarse, asi que 64 siguen siendo un fader que se apunta y
            //  que dice sus decibelios. Medido con canales.py: 412x915 fader
            //  92 y los tres a 40; 393x851, 79 y 40; 384x854, 72 y 40;
            //  360x800, 65 y los tres a 37; 360x640 -con la barra, que se
            //  cobra un dedo- se cae el ST y quedan S y M a 40 con el fader
            //  en 66; 280x653, sin ST ni pan, S y M a 32 y el fader en 49.
            const int     anchoPan    = ZatiLookAndFeel::anchoCeldaPan();
            constexpr int kFaderSuelo = Metrics::hit + Metrics::xl;
            constexpr int kSwMin      = Metrics::hit - Metrics::sm;
            //  Lo que queda al fader con `n` switches de `sw`, el pan si va,
            //  sus huecos de `halfGap` y el aire del fader por la izquierda.
            auto faderCon = [&row, anchoPan] (int n, int sw, bool conPan)
            {
                return row.getWidth() - n * (sw + Metrics::halfGap)
                     - (conPan ? anchoPan + Metrics::halfGap : 0) - Metrics::aireTapa;
            };
            //  Los switches a `hit`, o estrechados lo justo -los `n` por igual
            //  y nunca bajo 32- para que al fader le quede su suelo; -1 si ni
            //  asi.
            auto anchoSw = [&faderCon] (int n, bool conPan)
            {
                const int falta = kFaderSuelo - faderCon (n, Metrics::hit, conPan);
                if (falta <= 0) return (int) Metrics::hit;
                const int sw = Metrics::hit - (falta + n - 1) / n;
                return sw >= kSwMin ? sw : -1;
            };
            bool conST = true, conPan = true;
            int  sw = anchoSw (3, true);
            //  visual#5: los tres a 44 de ancho donde el fader sigue en su suelo.
            if (sw == Metrics::hit && faderCon (3, Metrics::dedoPrincipal, true) >= kFaderSuelo)
                sw = Metrics::dedoPrincipal;
            if (sw < 0) { conST  = false; sw = anchoSw (2, true); }
            if (sw < 0) { conPan = false; sw = anchoSw (2, false); }
            if (sw < 0) sw = kSwMin;

            mixSolos[i]->setBounds (row.removeFromRight (sw).reduced (0, Metrics::aireTapaDensa));
            row.removeFromRight (Metrics::halfGap);
            mixMutes[i]->setBounds (row.removeFromRight (sw).reduced (0, Metrics::aireTapaDensa));
            row.removeFromRight (Metrics::halfGap);
            //  Y EL ST ACTIVO EN TODA MUESTRA. Estuvo apagado en la de un
            //  canal -«no hay lado que abrir ni cerrar»- y del telefono llego
            //  «con una mono, todas son mono»: ahora a esa se le fabrica el
            //  lado (Estereo::abre) y el switch hace lo mismo en las dos.
            mixEstereos[i]->setVisible (conST);
            mixEstereos[i]->setEnabled (true);
            if (conST)
            {
                mixEstereos[i]->setBounds (row.removeFromRight (sw).reduced (0, Metrics::aireTapaDensa));
                row.removeFromRight (Metrics::halfGap);
            }
            else
                mixEstereos[i]->setBounds ({});
            //  El pan: escondido donde no entra, no estrechado -jlimit lo
            //  habria devuelto a un ancho que la fila no tiene y pintado
            //  encima del fader-. Sin aire propio a los lados: su celda es su
            //  tinta y el aire es el hueco de la fila.
            mixPans[i]->setVisible (conPan);
            if (conPan)
            {
                mixPans[i]->setBounds (row.removeFromRight (anchoPan).reduced (0, Metrics::aireTapaDensa));
                row.removeFromRight (Metrics::halfGap);
            }
            else
                mixPans[i]->setBounds ({});

            //  On a narrow phone the level's number was eating the level.
            //  Forty-six pixels of readout plus its air out of an eighty-five
            //  pixel cell left thirty for the fader itself - a control you set
            //  by where the thumb is, reduced to a control you cannot aim.
            //  Where it does not fit, the number goes and the fader stays: the
            //  exact figure is one tap away in the PADS sheet, and a mixer is
            //  read by the shape of its faders, not by sixteen decimals.
            //  La cifra vive dentro de la barra —ver el ramal "fader" del
            //  LookAndFeel— asi que ya no hay casilla que tirar cuando la fila
            //  aprieta: el fader se lleva lo que queda, entero, en todas las
            //  pantallas. Con aire solo por la izquierda, contra el nombre: el
            //  de la derecha es el hueco de `halfGap`, que ya esta puesto.
            mixFaders[i]->setBounds (row.withTrimmedLeft (Metrics::aireTapa).reduced (0, Metrics::aireTapaDensa));
        }
    }
}

void MainComponent::maquetaXy()
{
    // El panel XY, si esta abierto: la mitad de arriba de la cara, y ni un
    // pixel dentro de la costura de PADS. Ver XyPanel en la cabecera.
    if (xyPanel.isVisible() && ! faceTopArea.isEmpty())
    {
        //  EL PANEL SE QUEDA CON LO QUE USA, no con la mitad de la cara.
        //
        //  Antes ocupaba faceTopArea entera y centraba dentro un cuadrado del
        //  lado menor: en un hueco de 380x700 eso son 380 de mando y 320 de
        //  NADA, repartidos en dos franjas vacias, arriba y abajo. La foto que
        //  lo enseno tenia el mando en la esquina de abajo a la izquierda y un
        //  tercio del panel en blanco encima.
        //
        //  Ahora el lado del cuadrado sale del ancho -que es lo que sobra en
        //  vertical- y la altura del panel sale del lado. Sin centrar, sin
        //  hueco: si no cabe, el que se recorta es el mando.
        const int fixed = Ficha::marco             // margenes de arriba y abajo
                        + Metrics::hit             // titulo
                        + Metrics::bandaSubtitulo  // que hace soltar el dedo
                        + Metrics::sm
                        + Metrics::hit             // las seis ranuras, en UNA fila
                        + Metrics::sm;
        const int side = juce::jlimit (60,
                                       juce::jmax (60, faceTopArea.getWidth() - 2 * Metrics::margenFichaX),
                                       faceTopArea.getHeight() - fixed);
        xyPanel.setBounds (faceTopArea.withHeight (juce::jmin (faceTopArea.getHeight(),
                                                              fixed + side)));

        auto inner = xyPanel.getLocalBounds().reduced (Metrics::margenFichaX, Metrics::margenFichaY);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        xyCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit)
                                    .withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        Lang::takeEnd (titleRow, Metrics::xs);
        //  MOMENTANEO / FIJO en la fila del titulo, no en una fila propia al
        //  fondo: es un interruptor de dos estados y estaba gastando 40 px de
        //  alto mas su rotulo para decir una palabra.
        {
            //  El hueco de la palabra son 2*md y no 2*sm: con 2*sm el banco
            //  saco MOMENTANEO pidiendo 70 px de los 63 que le quedaban en las
            //  siete pantallas. La fuente con la que se mide aqui no es
            //  exactamente la que dibuja la tapa, asi que el margen se pone
            //  por arriba y no se afina al pixel.
            const auto capFont = ZatiLookAndFeel::letraDeFila();
            const int w = juce::jlimit (88, juce::jmax (88, titleRow.getWidth() / 2),
                                        (int) std::ceil (juce::GlyphArrangement::getStringWidth (
                                            capFont, xyLatchButton.getButtonText())) + 2 * Metrics::md);
            xyLatchButton.setBounds (Lang::takeEnd (titleRow, w));
        }
        inner.removeFromTop (Metrics::bandaSubtitulo);              // pintado: que hace soltar el dedo
        inner.removeFromTop (Metrics::sm);

        //  Los seis, en una fila y del mismo ancho que los seis de la cara.
        //  En dos columnas de tres al lado del mando eran una rejilla que hay
        //  que leer; en fila son la misma barra que ya esta aprendida.
        {
            auto row = inner.removeFromTop (Metrics::hit);
            for (int f = 0; f < xyFxButtons.size(); ++f)
                xyFxButtons[f]->setBounds (Lang::takeStart (row, row.getWidth() / (kNumRanuras - f))
                                             .reduced (Metrics::aireTapa, 0));
            inner.removeFromTop (Metrics::sm);
        }

        //  Cuadrado: el lado es el menor de los dos que quedan. Es lo unico
        //  que este componente tiene que garantizar - si un eje se barre con un
        //  gesto y el otro con dos, los dos parametros no se tocan igual.
        const int sq = juce::jmax (60, juce::jmin (inner.getWidth(), inner.getHeight()));
        xyPad.setBounds (inner.withSizeKeepingCentre (sq, sq));
    }
}

void MainComponent::maquetaSeq (juce::Rectangle<int> full)
{
    // SEC sheet, two pages: PASOS is the grid and what plays it; PASO is the
    // step you tapped, plus the chain and the swing. See SeqPage in the header
    // for why it stopped being one card.
    {
        const int lanes = StepGrid::kLanes;
        constexpr int nameH = Metrics::bandaSubtitulo;
        //  A named control is three things: its name, itself, and the air under
        //  it. Budget the band, never the control on its own.
        constexpr int bandH = nameH + Metrics::hit + Metrics::sm;

        const bool onGrid  = (seqPage == seqPageGrid);
        const bool onPiano = (seqPage == seqPagePiano);
        pianoGrupos.clear();

        //  rejilla#celdas: en CASILLAS de la vista y no en pasos guardados; con la vista en 1/8 sobre pasos de 1/16 un compas son 8 y no 16.
        const int patLen   = celdasDePatron (selectedPattern);
        const int celdasCompas = juce::jlimit (1, StepGrid::kBarSteps, engine.pasosPorCompas() / juce::jmax (1, pasosPorCelda()));

        //  ASK FOR WHAT YOU WILL ACTUALLY GET. sheetFromBottom clamps the card
        //  at 78% of the window and says nothing; whatever the layout asked
        //  for beyond that is simply taken off the last thing laid out. The old
        //  card asked for 800 px on a 640 px phone, and the 300 px of shortfall
        //  came out of the grid - sixteen lanes in 55 px, three and a half
        //  pixels a lane. So the lane height is now DERIVED from the cap rather
        //  than clamped up to a number the card was never going to have, and
        //  `wanted` can never exceed `capH`.
        //  Y APAISADO EL TOPE ES 0.90, como en sheetFromBottom y como en la
        //  otra pagina de esta MISMA funcion (topeSeq). Estaba clavado al 78%,
        //  asi que en 915x412 esta cuenta trabajaba con 321 px de tarjeta
        //  cuando la tarjeta iba a medir 371: cincuenta px de menos, y de ahi
        //  sale la altura del carril de la rejilla.
        const int capH   = altoTarjeta (full);
        const int chrome = Ficha::cromoConPestanas (Metrics::tab + Metrics::sm);

        //  LA PAGINA DEL PASO SE PARTE EN DOS POR LA FORMA DE LA TARJETA.
        //
        //  Lo decidia `wideFace`, que ademas pide unos 556 px de area segura
        //  porque es la pregunta de si la CARA cabe en dos columnas. En
        //  412x480 -la pantalla partida- sale que no, y sin embargo la tarjeta
        //  mide 379x368: mas ancha que alta. En una columna esta pagina pide
        //  430 px sobre 368 CON la banda de bloqueos y la cadena ya caidas, o
        //  sea que su escalera se queda sin escalones y `sheetFromBottom`
        //  recorta 62 px en silencio de lo ultimo que se maqueta -que aqui es
        //  REJILLA-. Partida, pide la columna mas alta: 178 px, y la ficha
        //  entera 332.
        //
        //  Solo la del PASO: la del PIANO tambien mira `wideFace` y ahi es la
        //  pregunta correcta -sus tapas se van a una columna de 150 px y la
        //  rejilla se queda con el ancho que sobre, que en 412x480 son 189 px
        //  para dieciseis columnas-. Una respuesta buena para una pagina no lo
        //  es para las tres.
        const bool pasoDosCol = tarjetaAncha (full);

        //  Rotated, the card is short and wide: sixteen lanes cannot share 200
        //  px of height AND leave room for four stacked controls under them.
        //  So in landscape the grid takes the whole height of the card and the
        //  controls stand in a column beside it - which is the shape the window
        //  already is, instead of the shape a phone is.
        const int sideCol = wideFace ? juce::jlimit (150, 260, full.getWidth() / 4) : 0;

        //  EL ANCHO QUE LA REJILLA VA A TENER, decidido aqui porque de el sale
        //  cuantas columnas caben y de eso si hace falta la barra. Es la misma
        //  regla que ya obliga a preguntar por el ancho de la COLUMNA y no por
        //  el de la pantalla en CANCION: pedir con una cuenta y colocar con
        //  otra es como una fila se sale de la tarjeta.
        const int anchoRejilla = wideFace
                                   ? anchoTarjetaInterior (full.getWidth()) - sideCol - Metrics::gap
                                   : anchoTarjetaInterior (safeArea().getWidth());
        const int costeBarra = Metrics::hit + Metrics::halfGap;

        int laneH  = 0;
        int wanted = 0;

        //  CUANTAS FILAS DE LA TIRA DEL PASO, decidido AQUI y no dentro de una
        //  de las dos ramas, porque las dos paginas dependen de la respuesta:
        //  la de la rejilla para colocarla, y la del patron para NO repetir lo
        //  que la tira ya lleva. Dos sitios que mueven el mismo numero es
        //  exactamente lo que esta ficha tenia y no puede volver a tener.
        int tiraFilas = 0;
        //  Y SOLO SI HAY PASO TOCADO. Sin paso elegido estos mandos no tienen
        //  sobre que actuar - es lo que decia el renglon del pie, "toca un paso
        //  para editarlo" - asi que ensenarlos es ensenar controles muertos.
        //
        //  PERO EN LA REJILLA SE RESERVA SIEMPRE. Aparecer con el primer toque
        //  encogia los carriles y subia la rejilla bajo el dedo: en la feria
        //  (J2, J4) el segundo toque y los siguientes caian en otra pista, 13
        //  pasos y un ritmo entero. Sin paso elegido la tira esta, apagada.
        const bool pasoAqui = (selectedStep >= 0);
        if (pasoAqui || onGrid)
        {
            const int base = wideFace ? 0 : bandH + costeBarra + bandH;
            //  Y LA TIRA NO BAJA LA CELDA DE 16, que es el suelo que ya piden
            //  las filas prescindibles con la tira puesta. Con doce las tres
            //  filas cabian y la barra de un patron largo salia de la rejilla:
            //  medido en 393x851, celda de 18 px con un compas y de 15 con
            //  cuatro, los 15 que midio J1 en la feria. Con dieciseis la fila
            //  de los bloqueos -lo primero que sobra, estan en PASO- se cae y
            //  la celda es la misma con uno o con cuatro compases.
            const int sueloTira = 16;
            auto cabe = [&] (int filas)
            {
                const int coste = filas * (nameH + Metrics::hit)
                                + (filas - 1) * Metrics::halfGap + Metrics::sm;
                //  Girado la rejilla no comparte columna con los mandos -esos
                //  van al lado- pero SI con la tira, que va debajo de ella. El
                //  primer intento daba por buena la tira apaisada sin mirar, y
                //  la tarjeta apaisada mide 321 px: la celda de paso se quedaba
                //  en 5.2 px de alto, la sexta parte del suelo. La cuenta es la
                //  misma en las dos orientaciones; lo unico que cambia es que
                //  girado no hay filas apiladas encima.
                return (capH - chrome - base - coste) / lanes >= sueloTira;
            };
            //  Tres filas: NOTA/GOLPE, REPETIR/CORTE y los cuatro bloqueos.
            //  La tercera cuesta 58 px y en 412x915 baja la celda de 16.9 a
            //  13.3 - por encima del suelo de 12, asi que en un telefono
            //  normal los cuatro salen. Donde no quepa, se cae entera: los
            //  bloqueos son lo ultimo que llega y lo primero que sobra.
            tiraFilas = cabe (3) ? 3 : (cabe (2) ? 2 : (cabe (1) ? 1 : 0));
        }
        seqTiraFilas = tiraFilas;

        if (onGrid)
        {
            //  Lo que la pagina lleva SIEMPRE: PATRON/LARGO, el compas cuando
            //  hay mas de uno, y el TEMPO. Las dos filas que se pueden quitar
            //  -los bancos de pads y el COPIAR/PEGAR del patron- no entran
            //  aqui a proposito: se toman despues y solo si, hechas las
            //  cuentas, los carriles siguen por encima del suelo.
            int stacked = wideFace ? 0 : bandH + bandH;

            //  LA TIRA DEL PASO, que es por lo que esta ficha tenia dos
            //  paginas y el proyecto anterior ninguna.
            //
            //  Editar un paso costaba un viaje: tocarlo en PASOS, cambiar de
            //  pestana a PASO, mover la nota, volver. Cuatro toques para subir
            //  un semitono, y con la rejilla fuera de la vista mientras se
            //  edita - o sea sin ver lo que se esta cambiando. Ahora los
            //  cuatro mandos del paso viven DEBAJO de la rejilla, y solo
            //  cuando hay un paso tocado: sin paso elegido no tienen sobre que
            //  actuar, y ocupar sitio para nada es lo que le sobra a esta
            //  pagina.
            //
            //  Son los MISMOS componentes que la pagina PASO, no copias: solo
            //  una de las dos paginas se maqueta a la vez, asi que no hay dos
            //  sitios que mantener ni dos que puedan quedarse viejos.
            //
            //  Lo que la tira se lleva, ya decidido arriba.
            stacked += tiraFilas * (nameH + Metrics::hit)
                     + juce::jmax (0, tiraFilas - 1) * Metrics::halfGap
                     + (tiraFilas > 0 ? Metrics::sm : 0);

            //  Y LA TIRA DE LA BANDA -COPIAR, CORTE, PEGAR, BORRAR- TAMBIEN SE
            //  PIDE.
            //
            //  Es la regla que esta ficha ya tiene escrita tres veces: pedir
            //  una fila y colocar dos es como la rejilla se queda sin sitio.
            //  Se coloca encima de la rejilla unas lineas mas abajo y sale
            //  entera de ella -44 px, `hit` mas `sm`-, asi que sin esta linea
            //  la tarjeta pide el alto de antes, la tira se coloca igual y los
            //  44 px se los come lo ultimo que se maqueta, que es la rejilla.
            //  DE PIE. Girado la tira se va a la columna de al lado -ver donde
            //  se coloca- que es la misma salida que ya tomo la del piano: alli
            //  no hay fila de pie donde poner una tira, y 48 px sobre la
            //  rejilla girada son justo los que no hay. Medido con la banda
            //  puesta en 915x412: sobre la rejilla, la celda caia de 12.6 a 9.6
            //  px; en la columna, se queda como estaba.
            if (! wideFace && seqSel.activa()) stacked += Metrics::hit + Metrics::sm;
            //  Y SIN SUELO, que es lo que fallaba.
            //
            //  Aqui ponia jlimit (12, 26, ...) con un parrafo explicando que
            //  doce es un suelo y no un objetivo. Pero jlimit clampa TAMBIEN
            //  HACIA ARRIBA: donde solo habia sitio para ocho pedia doce, la
            //  tarjeta salia mas alta que el tope del 78 % y sheetFromBottom
            //  se lo comia en silencio - de lo ULTIMO que se maqueta, que es
            //  la rejilla. Medido: celda de 8 px de alto en 360x640 pidiendo
            //  doce. Pedir lo que hay y quitar filas prescindibles hasta que
            //  quepa es lo que de verdad sube la celda.
            //  LA BARRA SOLO SI HAY ALGO QUE DESPLAZAR, y eso ya no es «mas de
            //  un compas»: con la celda cuadrada las columnas que entran salen
            //  del ALTO, asi que un patron de un compas puede no caber y uno de
            //  dos puede caber entero. Se pregunta en DOS pasadas y no en una:
            //  con la barra puesta el carril es mas bajo, la celda mas
            //  estrecha y caben MAS columnas, asi que la respuesta solo puede
            //  ir en un sentido y esto termina.
            //
            //  Y donde con la barra ya cabria todo se queda igual: el pulgar
            //  llena la pista, que es exactamente lo que «no hay nada que
            //  desplazar» tiene que verse.
            const int sinBarra = juce::jmin (Metrics::hit,
                                             juce::jmin ((capH - chrome - stacked) / lanes,
                                                         (anchoRejilla - StepGrid::kGutter)
                                                           / celdasCompas));
            //  rejilla#barra: sin barra la rejilla estrecha la casilla hasta un 25 % (StepGrid::anchoCelda); si asi entra, una barra con el pulgar lleno no desplaza nada.
            {
                //  Con ocho pistas a la vista el carril es el doble de alto, y la celda, que es cuadrada, el doble de ancha.
                const float doble   = pistasVista == 0 ? 1.0f : 2.0f;
                const float nominal = juce::jmax (1.0f, (float) juce::jmax (1, sinBarra) * doble * seqZoomW);
                const float cabe    = (float) (anchoRejilla - StepGrid::kGutter) / (float) juce::jmax (1, patLen);
                seqHayBarra = cabe < nominal && cabe < juce::jmax (nominal * 0.75f, StepGrid::kSuelo);
            }
            if (seqHayBarra) stacked += costeBarra;

            //  Y EL TOPE SUBE DE 26 A UN DEDO. Veintiseis era el alto de un
            //  carril cuando el ancho lo repartia otro numero; desde que la
            //  celda es cuadrada ese tope es tambien el ancho, y una celda que
            //  se pinta con el dedo arrastrado no puede tener por tope menos de
            //  lo que mide el dedo.
            //  Y EL ANCHO MANDA TAMBIEN, que es la otra mitad de «cuadradas».
            //
            //  Con el lado sacado SOLO del alto, en 412x915 el carril salia a
            //  37 px y de un patron de dieciseis pasos entraban QUINCE: una
            //  columna de menos, un trozo de tarjeta sin usar a la derecha y
            //  una barra para llegar al paso 16 de un compas. «Aprovecha el
            //  espacio a lo ancho para que las cuadriculas de forma Default
            //  carguen en cuadrado», que fue como se pidio.
            //
            //  El lado es el MENOR de los dos: el que deja los dieciseis pads
            //  lo mas altos posible y el que hace que un COMPAS entero quepa
            //  a lo ancho. Donde manda el alto -una pantalla estrecha y
            //  alta- entran las columnas que entren y la barra llega al
            //  resto, que es la escalera de siempre; donde manda el ancho, el
            //  compas entra entero y lo que sobra de alto se lo queda la
            //  maquina, que se sigue viendo detras de la tarjeta.
            const int ladoPorAncho = (anchoRejilla - StepGrid::kGutter)
                                       / celdasCompas;
            laneH  = juce::jmin (Metrics::hit,
                                 juce::jmin ((capH - chrome - stacked) / lanes,
                                             ladoPorAncho));
            //  Girado la tarjeta se queda con TODO el alto: la rejilla esta al
            //  lado de los controles, no debajo, asi que pedir "lo que suman
            //  las filas" -que apaisado es cero- dejaba la tarjeta baja y la
            //  columna sin sitio para su ultima fila.
            wanted = wideFace ? capH
                              : chrome + stacked + lanes * juce::jmax (1, laneH);
        }
        else
        {
            //  La fila de herramientas puede ser DOS, asi que la altura que se
            //  pide lo cuenta: pedirla de una y usar dos es como un control se
            //  queda con altura cero.
            //  OCHO desde que la FILA de un pad se puede copiar y pegar. La
            //  lista tiene que ser LA MISMA que la de abajo: la primera version
            //  dejo esta en cinco y la de abajo en seis, y HUMANIZAR no se
            //  colocaba nunca - existente, invisible e imposible de tocar.
            //  NUEVE desde que la banda de la rejilla tiene su SEL, y con las
            //  MISMAS tapas que se van a colocar: preguntar por ocho y poner
            //  nueve es pedir con una cuenta y colocar con otra, que es como
            //  una fila se queda con altura cero. Ya paso aqui con HUMANIZAR.
            juce::TextButton* pb5[9] = { &patLeftBtn, &patRightBtn, &patDoubleBtn,
                                         &seqHumanBtn, &copyPatBtn, &pastePatBtn,
                                         &copyRowBtn, &pasteRowBtn, &seqSelBtn };
            //  El ancho util de la tarjeta, con la misma cuenta que usa la
            //  ficha de CANCION: aqui todavia no existe `inner`, y estimarlo
            //  a ojo es como se pide una altura que luego no vale.
            const int anchoDeLaTarjeta = anchoTarjetaInterior (safeArea().getWidth());
            //  Y CON LA SANGRIA DEL PANEL YA RESTADA, que es la misma regla
            //  que este bloque repite tres veces: preguntar con una cuenta y
            //  colocar con otra es como una fila se queda con altura cero. Las
            //  dos columnas de esta pagina se meten `panelSangria` por lado
            //  -son todas grupos- asi que el ancho util es ese y no el de la
            //  tarjeta. Sin restarlo, `Tests/paneles.py` saco VACIO 2: el panel
            //  de REJILLA quedaba envolviendo un control de 279x0 en 360x640 y
            //  en 280x653, que es el mismo 217x0 que ya costo una medida aqui.
            const int anchoCol = (pasoDosCol ? (anchoDeLaTarjeta - Metrics::gap) / 2 : anchoDeLaTarjeta)
                                 - 2 * Metrics::panelSangria;
            //  Una fila si las ocho caben, dos si caben de cuatro en cuatro, y
            //  si no, tres: tres, tres y dos. `filasUtil` es lo que se paga DE
            //  MAS sobre la primera fila, que ya la cuenta bandH.
            //  Y LAS DOS MITADES, no solo la primera. Preguntar por las cuatro
            //  primeras -ATRAS, ADELANTE, DOBLAR, HUMANIZAR- y colocar tambien
            //  las cuatro segundas -COPIAR, PEGAR, COPIAR FILA, PEGAR FILA- es
            //  responder a otra pregunta: las de abajo son mas largas. Medido:
            //  en 344x882 "COPIAR FILA" pedia 82 px de letra y tenia 76, y en
            //  360x640 82 contra 81. La fila decia que cabia porque nadie habia
            //  medido esa fila.
            //  Y EL CORTE DE DOS FILAS ES 5+4 Y NO 4+4, que es el mismo reparto
            //  que coloca abajo: preguntar por cuatro y colocar cinco vuelve a
            //  ser preguntar una cosa y hacer otra.
            const int filasTools = moduleBarFits (anchoCol, pb5, 9) ? 1
                                 : (moduleBarFits (anchoCol, pb5, 5)
                                    && moduleBarFits (anchoCol, pb5 + 5, 4)) ? 2 : 3;
            const int filasUtil = (filasTools - 1) * (Metrics::hit + Metrics::halfGap);

            //  LO QUE LA TIRA YA LLEVA, AQUI NO SE REPITE.
            //
            //  Las dos pestanas movian los mismos cuatro mandos del paso, que
            //  es justo lo que esta app no permite: dos sitios para lo mismo
            //  son dos maquetados que mantener y una pregunta -"¿cual de las
            //  dos es la buena?"- que no deberia existir. Ahora el dueno del
            //  paso es la TIRA, y esta pagina se queda solo con lo que la tira
            //  no pudo llevarse: en las dos pantallas mas estrechas la tira es
            //  de una fila y REPETIR y CORTE se quedan aqui; si es de dos, aqui
            //  no queda nada del paso y la pestana pasa a llamarse PATRON.
            //  Y SOLO SI HAY PASO TOCADO. Sin paso elegido estos mandos no
            //  tienen sobre que actuar - es lo que decia el renglon del pie,
            //  "toca un paso para editarlo" - asi que ensenarlos aqui es
            //  ensenar controles muertos. Con paso tocado viven en la tira, y
            //  aqui solo aparecen los que la tira no pudo llevarse.
            const int notaCost  = (pasoAqui && tiraFilas == 0) ? bandH : 0;
            const int golpeCost = (pasoAqui && tiraFilas <  2) ? bandH : 0;
            //  Y los cuatro bloqueos, que caen aqui cuando la tira no llego a
            //  su tercera fila. Se cuenta DONDE SE DECIDE y no solo donde se
            //  coloca: sin esta linea la columna cree tener 58 px que no son
            //  suyos y la ultima fila se queda en cero de alto - el mismo
            //  fallo que ya costo un mando de 393x0 en apaisado.
            //
            //  Y SOLO SI LA PAGINA LOS AGUANTA. Esta pagina ya iba al limite:
            //  con la banda puesta a ciegas, en 280x653 y en 360x640 el mando
            //  de REJILLA -el ultimo de la pagina- salia de 217x0 y el de
            //  EUCLIDES de 217x31, porque sheetFromBottom recorta al 78 % y lo
            //  que falta se lo come lo ultimo que se maqueta, en silencio. Se
            //  pregunta con el mismo tope que aplica sheetFromBottom, que es
            //  el unico numero con el que la respuesta es la de la tarjeta que
            //  se va a dibujar.
            const int topeSeq = altoTarjeta (full);
            //  La altura que pide la pagina, con y sin la banda de bloqueos y
            //  con la MISMA cuenta: preguntar con una y colocar con otra es
            //  como se llega a un control de altura cero.
            //  Lo que cuesta la fila de la CADENA con su QUITAR CADENA: la
            //  primera cosa que se cae cuando la pagina no cabe. Ver abajo.
            //  Con las filas que la cadena vaya a usar: preguntarlo aqui con una
            //  cuenta y colocarlo abajo con otra es como una fila se queda con
            //  altura cero, que es el fallo que esta ficha ya tuvo dos veces.
            //  El ancho es el mismo que usa la fila de herramientas.
            const int filasCadena = (anchoCol / kNumPatterns - 4 >= Metrics::hit) ? 1 : 2;
            const int cadenaCost = nameH + filasCadena * Metrics::hit
                                 + (filasCadena - 1) * Metrics::halfGap + Metrics::xs
                                 + Metrics::hit + Metrics::sm;
            auto stepBandsCon = [&] (int lc, int cadena)
            {
                return cadena                            // CADENA + QUITAR CADENA
                     + notaCost                              // NOTA, si la tira no la lleva
                     + golpeCost                             // GOLPE / REPETIR y CORTE
                     + lc                                    // BLOQUEOS, si la tira no los lleva
                     + bandH + filasUtil                     // PATRON: las herramientas
                     + nameH + Metrics::hit                  // SWING
                     + Metrics::sm + nameH + Metrics::hit    // EUCLIDES
                     + Metrics::sm + nameH + Metrics::hit;   // REJILLA
            };
            //  The line at the foot that says which step is being edited is
            //  laid out, not squeezed in under the last control: unbudgeted it
            //  was drawn straight across the swing slider's track.
            //  EN DOS COLUMNAS MANDA LA MAS ALTA, no la primera.
            //
            //  Apaisado esta pagina se parte en dos: CADENA y NOTA a la
            //  izquierda, GOLPE, SWING y REJILLA a la derecha. La altura que se
            //  pedia modelaba la columna corta, asi que la tarjeta salia mas
            //  baja de lo que la otra necesita y la ULTIMA fila de la derecha
            //  -REJILLA- se quedaba sin sitio: medido en 915x412, un mando de
            //  393x0, o sea existente, invisible e imposible de tocar.
            //
            //  Dos columnas caben en la altura de la MAYOR. Es la misma cuenta
            //  que ya estaba, hecha entera.
            auto colACon = [&] (int cadena)
            {
                return cadena                                         // CADENA + QUITAR CADENA
                     + notaCost                                       // NOTA, si queda aqui
                     + bandH + filasUtil;                             // PATRON
            };
            auto colBCon = [&] (int lc)
            {
                return golpeCost                                      // GOLPE, si queda aqui
                     + lc                                             // BLOQUEOS, si quedan aqui
                     + nameH + Metrics::hit                           // SWING
                     + Metrics::sm + nameH + Metrics::hit             // EUCLIDES
                     + Metrics::sm + nameH + Metrics::hit;            // REJILLA
            };
            auto pide = [&] (int lc, int cadena, bool pie)
            {
                return chrome + (pasoDosCol ? juce::jmax (colACon (cadena), colBCon (lc))
                                          : stepBandsCon (lc, cadena))
                              + (pie ? Metrics::sm + kSeqFootH : 0);
            };

            //  CABE O NO CABE, con la misma pregunta que ya deciden BANCO y
            //  PADS en la pagina de la rejilla.
            //
            //  Esta pagina se pasaba del tope en las dos pantallas mas
            //  estrechas y nadie se enteraba: sheetFromBottom recorta al 78 %
            //  y lo que falta se lo come lo ULTIMO que se maqueta. Medido en
            //  280x653 sin paso tocado -o sea sin nada de lo nuevo-: EUCLIDES
            //  salia de 217x31 y REJILLA de 217x0, existente, invisible e
            //  imposible de tocar.
            //
            //  Se cae por orden: primero la banda de los cuatro bloqueos, que
            //  solo existe con un paso tocado; y despues la CADENA con su
            //  QUITAR CADENA, que en 280 px reparte ocho tapas a 24 px de
            //  ancho - ya por debajo del dedo minimo en esa pantalla, o sea
            //  rota alli de todas formas. Y si al quitar la cadena vuelve a
            //  haber sitio, los bloqueos vuelven: la prioridad es esa y no el
            //  orden en que se pregunta.
            //  Y EL TERCER ESCALON ES EL PIE. Los dos de arriba se agotaron
            //  con la escala de la tanda 33: en 640x360, con los bloqueos y la
            //  cadena YA caidos, la pagina seguia pidiendo 336 px sobre una
            //  tarjeta de 324 y `expo.py` lo canto ocho veces como `TARJETA`.
            //  Lo ultimo que se suelta es el renglon que dice que paso se
            //  edita: es lo unico de la pagina que no ACTUA sobre nada, y la
            //  rejilla de arriba ya ensena cual esta tocado.
            const bool quiereLock = (pasoAqui && tiraFilas < 3);
            int lockCost = quiereLock ? bandH : 0;
            int cadenaAqui = cadenaCost;
            bool pieAqui = true;
            if (pide (lockCost, cadenaAqui, pieAqui) > topeSeq && lockCost > 0) lockCost = 0;
            if (pide (lockCost, cadenaAqui, pieAqui) > topeSeq)                 cadenaAqui = 0;
            if (pide (lockCost, cadenaAqui, pieAqui) > topeSeq)                 pieAqui = false;
            if (quiereLock && lockCost == 0 && pide (bandH, cadenaAqui, pieAqui) <= topeSeq) lockCost = bandH;
            seqLocksAqui  = (lockCost > 0);
            seqCadenaAqui = (cadenaAqui > 0);
            seqPieAqui    = pieAqui;
            wanted = pide (lockCost, cadenaAqui, pieAqui);
        }

        //  LA PAGINA DEL PIANO pide lo suyo: la rejilla de tono se lleva todo lo
        //  que sobre, que es lo contrario de las otras dos - aqui lo unico que
        //  importa es cuantas notas se ven a la vez, y veinticinco filas en
        //  200 px son ocho pixeles por tecla.
        if (onPiano)
        {
            //  La fila de tapas puede ser DOS. Ver la maqueta: cinco no caben en
            //  las pantallas estrechas, y pedir una fila y colocar dos es como
            //  la rejilla del piano se queda sin sitio.
            //  NUEVE desde que la pagina tiene transporte: el modo y PLAY
            //  van delante, que es lo que se toca mientras se escribe -oir lo
            //  que llevas es la mitad de escribirlo- y las tres herramientas
            //  al final, juntas.
            //  ONCE desde que la pagina tiene SEL y el zoom horizontal, y con
            //  las MISMAS tapas que se van a colocar: preguntar por nueve y
            //  poner once es pedir con una cuenta y colocar con otra, que es
            //  como la rejilla se queda sin sitio.
            juce::TextButton* pb5[12] = { &seqModoBtn, &seqPlayBtn,
                                          &pianoOctDownBtn, &pianoOctUpBtn, &pianoVerBtn,
                                          &pianoZoomBtn,
                                          &pianoClearBtn, &pianoLapizBtn, &pianoGomaBtn,
                                          &pianoCorteBtn, &pianoSelBtn, &pianoArpBtn };
            const int anchoDeLaTarjeta = anchoTarjetaInterior (safeArea().getWidth());
            //  Apaisado no hay fila de tapas que pedir: se van a la columna
            //  de al lado. Pedir una fila que luego no se coloca es pedir 48 px
            //  de mas de lo unico que escasea girado.
            //  Y LA TIRA DE ACCIONES ES UNA FILA MAS, Y SE PIDE.
            //
            //  Es la regla que el parrafo de arriba ya tiene escrita —«pedir
            //  una fila y colocar dos es como la rejilla del piano se queda sin
            //  sitio»— aplicada a la tira que aparece con la seleccion. Sin
            //  esta linea la tarjeta pide el alto de antes, la tira se coloca
            //  igual, y los 44 px salen de lo unico que en esta pagina no
            //  sobra: la fila de nota.
            //
            //  Solo de pie: apaisado las tapas van a su columna y no hay fila
            //  que pedir, que es la misma razon por la que `filasTapas` vale
            //  cero ahi.
            int c1 = 0, c2 = 0;   // SQUEEZE
            const int filasTapas = wideFace ? 0 : reparteEnFilas (anchoDeLaTarjeta, pb5, 12, c1, c2);
            filasTapasPiano = filasTapas;
            int filaAcciones = (! wideFace && ! pianoSel.empty()) ? 1 : 0;
            if (filaAcciones > 0)   // LS7 la tira partida en dos son dos filas, y se piden
            {
                juce::TextButton* pbAcc[8];
                const int na = accionesSel (pbAcc);
                if (! moduleBarFits (anchoDeLaTarjeta - 2 * Metrics::panelSangria, pbAcc, na)) filaAcciones = 2;
            }
            const int filaArp = (! wideFace && arpVisible()) ? 1 : 0;   // LS5

            //  Y LA REJILLA PIDE LO QUE VA A CABER, NO SU DESEO ENTERO.
            //
            //  Pedia `filas * kAltoObjetivo` pasara lo que pasara, y
            //  `sheetFromBottom` recorta con un `jmin` que no se queja: en
            //  640x360 la tarjeta es 588x324, esta pagina pedia 588 y las filas
            //  salian a CATORCE pixeles; en 412x480 pedia 672 -720 con la tira
            //  de seleccion- sobre 368. Catorce es por debajo del suelo de
            //  dieciseis que el banco ya juzga, o sea que la nota que pones no
            //  es la que querias.
            //
            //  El deseo cuando cabe y el suelo cuando no, que es la misma
            //  figura que la pagina del PASO ya tiene tres lineas mas arriba:
            //  se pregunta con `topeSeq`, el MISMO numero que aplica
            //  sheetFromBottom, porque preguntar con una cuenta y colocar con
            //  otra es como se llega a un control de altura cero.
            //  Todo lo que no es rejilla, que es contra lo que se mide lo que
            //  queda.
            //
            //  Y LA FILA DE TAPAS SE CUENTA CON LOS HUECOS QUE SE COLOCAN.
            //
            //  Pedia `halfGap` entre las dos filas y nada delante; abajo se
            //  coloca `removeFromBottom (hit)`, `sm`, `removeFromBottom (hit)`
            //  y `xs`, o sea 92 px donde la cuenta decia 84. Ocho de menos, y
            //  en 412x480 salen justo de lo unico que no sobra: la rejilla
            //  pedia nueve filas de dieciseis y se colocaba a QUINCE -por
            //  debajo del suelo de celdaNota-, que es lo que el banco canto
            //  como `CELDA 18x15` en veinte corridas. Pedir con una cuenta y
            //  colocar con otra, una vez mas.
            const int sinLienzo = chrome
                                + (filasTapas + filaAcciones) * Metrics::hit
                                + (filasTapas > 0 ? Metrics::sm : 0)
                                + juce::jmax (0, filasTapas - 1) * Metrics::xs
                                + (filaAcciones > 0 ? Metrics::sm : 0)
                                + juce::jmax (0, filaAcciones - 1) * Metrics::xs
                                + filaArp * (Metrics::hit + Metrics::sm);
            const int paraLienzo = juce::jmax (0, altoTarjeta (full) - sinLienzo);

            //  Y CUANTAS FILAS CABEN SE MIDE AQUI, que es el unico sitio que
            //  sabe contra que.
            //
            //  Trece por el suelo de dieciseis son 208 px de lienzo y en
            //  640x360 quedan 186: por muchas vueltas que se le de, trece
            //  filas tocables no caben ahi. Pedirlas igual es lo que hacia
            //  esto hasta ahora, y `sheetFromBottom` las recortaba en silencio
            //  a catorce pixeles por fila. Se pide lo que se va a colocar:
            //  once filas de dieciseis en 640x360, nueve en 412x480 y seis con
            //  la tira de seleccion puesta.
            //  Y LA REGLA SE DESCUENTA ANTES DE REPARTIR: es una banda fija
            //  encima de las filas, asi que pedir el lienzo entero para filas
            //  y poner la regla encima es la cuenta de «pedir con una y
            //  colocar con otra» una vez mas.
            const int paraFilas = juce::jmax (0, paraLienzo - PianoRoll::kRegla);
            pianoGrid.acota (paraFilas / PianoRoll::kAltoMin);
            const int filasPiano = juce::jmax (1, pianoGrid.getFilas());
            const int porFila = juce::jlimit (PianoRoll::kAltoMin, PianoRoll::kAltoObjetivo,
                                              paraFilas / filasPiano);
            wanted = sinLienzo + PianoRoll::kRegla + filasPiano * porFila;
        }

        auto inner = sheetFromBottom (seqSheet, wanted);

        auto titleRow = inner.removeFromTop (Metrics::hit);
        seqCloseButton.setBounds (Lang::takeEnd (titleRow, Metrics::hit).withSizeKeepingCentre (Metrics::hit, Metrics::hit));
        //  LA PUERTA A LA REJILLA DE DIECISEIS, en la cabecera de la FICHA y no
        //  en la fila de PAD -/+ de la pagina del piano.
        //
        //  Estuvo alli y salio medido: esa fila se reparte POR EL TEXTO, y el
        //  rotulo de la puerta son dos cifras -lo mas corto de los tres- asi
        //  que en arabe y en chino, donde "PAD +" mide mas, le tocaban 38 px.
        //  Veinticuatro casos por debajo del dedo en 360x640. Y no se arregla
        //  subiendo el suelo: layoutModuleBar solo lo sube si TODAS las tapas
        //  caben a 40 con su texto, y ahi no caben - forzarlo cambia un apreton
        //  por un corte, que no es un arreglo.
        //
        //  Aqui es una caja fija de Metrics::hit, o sea el dedo exacto, y
        //  ademas queda en el MISMO sitio que en la ficha del pad: las dos
        //  fichas que editan "el pad que tengas elegido" lo cambian desde el
        //  mismo rincon. Y vale para las tres paginas, que las tres actuan
        //  sobre el pad elegido - el piano dibuja sus notas, la tira edita su
        //  paso y EUCLIDES reescribe su fila.
        {
            Lang::takeEnd (titleRow, Metrics::xs);
            const bool cabe = titleRow.getWidth() >= Metrics::hit * 2;
            pianoPadPickBtn.setVisible (cabe);
            pianoPadPickBtn.setBounds (cabe ? Lang::takeEnd (titleRow, Metrics::hit)
                                                .withSizeKeepingCentre (Metrics::hit, Metrics::hit)
                                            : juce::Rectangle<int>());
        }

        //  LA VENTANA DE PISTAS VA EN LA FILA DEL TITULO, y no con los bancos
        //  ni con el transporte, que fueron los dos primeros intentos y los dos
        //  fallaron por lo mismo: no existen donde hacen falta.
        //
        //  La fila de bancos se cae en 360x640, en el Fold y apaisado -es de
        //  las prescindibles, y se va para que la celda vuelva a su suelo-, que
        //  son justo las tres pantallas donde ver ocho pistas en vez de
        //  dieciseis cambia mas: de 15.0 px de celda a 30.0. Y la fila del
        //  transporte reparte la mitad de su ancho entre PLAY, TAP y VACIAR:
        //  una cuarta tapa pide 160 px donde hay 173 en un movil grande y 150
        //  en el Fold. Ofrecer el arreglo solo donde no hace falta es no
        //  ofrecerlo.
        //
        //  La del titulo existe en las TRES paginas y en las siete pantallas
        //  -lleva la cruz de cerrar- y ya sostiene tapas: PAD -/+ viven ahi en
        //  la pagina del piano. El titulo se pinta con drawFittedText y encoge;
        //  una tapa no.
        if (seqPage == seqPageGrid)
        {
            seqPistasBtn.setVisible (true);
            seqPistasBtn.setBounds (Lang::takeEnd (titleRow, 64)
                                      .withSizeKeepingCentre (64, Metrics::hit));
            Lang::takeEnd (titleRow, Metrics::halfGap);

            //  Y EL ZOOM DE ANCHO AL LADO DEL DE ALTO, que son la misma
            //  pregunta por los dos ejes: uno dice cuantas PISTAS se ven y el
            //  otro cuantos PASOS. Separarlos seria dos sitios para decidir el
            //  tamano de la misma celda.
            //
            //  Con la escalera de siempre y no clavado: la fila del titulo ya
            //  sostiene la cruz, el selector de pad y la ventana de pistas, y
            //  en 280x653 una cuarta tapa deja al titulo sin renglon. Donde no
            //  cabe se apaga Y se le vacian los limites -las dos cosas- y la
            //  celda se queda cuadrada, que es como arranca: lo que se pierde
            //  es poder cambiarla, no el estado bueno.
            const int anchoZoom = 56;
            const bool cabeZoom = titleRow.getWidth() >= anchoZoom + Metrics::hit * 2;
            seqZoomBtn.setVisible (cabeZoom);
            if (cabeZoom)
            {
                seqZoomBtn.setBounds (Lang::takeEnd (titleRow, anchoZoom)
                                        .withSizeKeepingCentre (anchoZoom, Metrics::hit));
                Lang::takeEnd (titleRow, Metrics::halfGap);
            }
            else
            {
                seqZoomBtn.setBounds ({});
            }
        }
        else
        {
            seqPistasBtn.setVisible (false);
            seqPistasBtn.setBounds ({});
            seqZoomBtn.setVisible (false);
            seqZoomBtn.setBounds ({});
        }

        //  Y LA PUERTA DEL MIDI, LA ULTIMA DE SU FILA Y CON EL TEXTO PUESTO.
        //
        //  Va en el renglon del titulo por lo que cuesta: CERO de alto. La fila
        //  de herramientas del piano sale ya de once tapas y se parte en dos en
        //  media pantalla, asi que dos mas ahi se las quita a la rejilla de
        //  tono, que es lo unico que esa pagina no tiene. Y vale para las TRES
        //  paginas, que es lo correcto: el fichero es del PATRON y del PAD, no
        //  de una vista - lo mismo que el selector de pad de al lado.
        //
        //  SE PIDE LA ULTIMA, y eso no es un detalle de orden: es la unica
        //  forma de que la pregunta sea EXACTA. Pedida en su sitio de lectura
        //  -al lado del selector de pad- la cuenta no sabe todavia que la
        //  pagina de la rejilla va a llevarse ademas «1-16» y el zoom, asi que
        //  contestaba que si y el titulo se quedaba con 25 px pidiendo 29:
        //  «PASOS», «STEPS», «خطوات» y «بيانو» CORTADOS en 280x653, dieciseis
        //  hallazgos. Ultima, lo que queda es lo que hay.
        //
        //  Y la pregunta se hace con el TEXTO PUESTO y en el idioma que toque
        //  -la misma que ya deciden BANCO, PADS y la cabecera de la cara- con
        //  el apreton con el que se DIBUJA: `pintaTitulo` va a 0.85, asi que
        //  medir a 1.0 seria la misma regla escrita con dos numeros, que es lo
        //  que ya costo los quince renglones de ayuda.
        //
        //  Es ademas la mas prescindible de la fila: la cruz cierra, el
        //  selector de pad cambia lo que se edita y «1-16» decide la celda; el
        //  MIDI es la unica que se puede dejar para la pantalla siguiente, y
        //  no se pierde -el fichero se importa y se exporta igual desde la
        //  pantalla donde la tapa si cabe-.
        {
            const auto fTitulo = ZatiColours::labelFont (Metrics::fLabel);
            const auto base = T (seqPage == seqPagePiano ? "PIANO"
                                                         : (seqPage == seqPageStep ? "PATRON"
                                                                                   : "PASOS"));
            const int pideTitulo = (int) std::ceil (
                juce::GlyphArrangement::getStringWidth (fTitulo, base) * 0.85f);

            //  Y EN EL PIANO SE CUENTA ADEMAS EL PAR PAD -/+, que vive en esta
            //  MISMA fila y se coloca DESPUES: crece hasta que su rotulo cabe,
            //  con el tope en dos tercios de LO QUE QUEDE, asi que quitarle 48
            //  px por delante le baja el tope y le corta el rotulo sin que la
            //  cuenta de arriba se entere. Medido en 280x653: «音垫 +» pedia 31
            //  con 27 -cuatro TRUNC- y el titulo arabe se quedaba en 9 px
            //  pidiendo 22. Se reserva su SUELO, que es el dedo por tapa; si
            //  con eso no le llega para su rotulo, la que decide es su propia
            //  escalera y no esta.
            const int parDelPiano = (seqPage == seqPagePiano) ? Metrics::hit * 2 : 0;

            //  Y SE PIDE POR EL MAS LARGO DE LOS DOS RENGLONES, no solo por el
            //  titulo.
            //
            //  De este hueco salen DOS cosas y la cuenta solo miraba una: el
            //  titulo arriba y el renglon de la cadena debajo -«sin cadena»,
            //  «no chain», «بلا سلسلة»- que es MAS LARGO que la palabra del
            //  titulo en las cuatro lenguas. Reservando 29 px para «PASOS» el
            //  de abajo se quedaba con 35 pidiendo 56: veinte `CORTADO` en
            //  360x640 y 280x653, que hasta hoy no los cantaba nadie porque la
            //  regla se tragaba el caso -ver el filtro de `expo.py`-.
            //
            //  Los dos salen del MISMO hueco, asi que lo que hay que reservar
            //  es el maximo. Y se mide cada uno con SU fuente: el titulo va en
            //  `labelFont` al 85 %, el renglon de datos en mono `fMeta` con su
            //  kerning, y medirlos con la misma seria la misma regla escrita
            //  con dos numeros.
            const auto fDato = ZatiColours::rotuloFont (Metrics::fMeta);
            //  Y CON EL AIRE QUE `dejaSitio` LE VA A QUITAR. La banda de la
            //  cadena la recorta `dejaSitio` contra CINCO tapas con
            //  `Metrics::sm` de separacion, y esta cuenta solo reservaba UNA:
            //  con la escala de la tanda 33 el renglon se quedo con 69 px
            //  pidiendo 73 en 280x653, cuatro `CORTADO` por cuatro pixeles.
            //  Reservar con una cuenta y recortar con otra es la figura que
            //  este bloque ya tiene escrita dos parrafos mas arriba.
            const int pideCadena = (seqPage == seqPagePiano) ? 0
                : (int) std::ceil (juce::GlyphArrangement::getStringWidth (fDato, T ("sin cadena")))
                    + Metrics::sm;

            const bool cabe = titleRow.getWidth() >= Metrics::hit + Metrics::xs
                                                       + parDelPiano
                                                       + Metrics::sm
                                                       + juce::jmax (pideTitulo, pideCadena);
            midiBtn.setVisible (cabe);
            if (cabe)
            {
                Lang::takeEnd (titleRow, Metrics::xs);
                //  Con su dibujo si el titulo sigue entero; si no, la palabra sola y sus hermanas tampoco lo llevan.
                const int justo   = ZatiLookAndFeel::anchoJusto (midiBtn, Metrics::hit) - 2 * Metrics::sm + 2;
                const bool dibujo = titleRow.getWidth() >= justo + parDelPiano + Metrics::sm
                                                             + juce::jmax (pideTitulo, pideCadena);
                midiBtn.setBounds (Lang::takeEnd (titleRow, dibujo ? justo : Metrics::hit)
                                     .withSizeKeepingCentre (dibujo ? justo : Metrics::hit, Metrics::hit));
                for (auto* b : { &seqZoomBtn, &seqPistasBtn })
                    if (dibujo) b->getProperties().remove ("sinIcono"); else b->getProperties().set ("sinIcono", 1);
            }
            else
            {
                midiBtn.setBounds ({});
            }
        }

        inner.removeFromTop (Metrics::sm);

        {
            auto tabs = inner.removeFromTop (Metrics::tab);
            //  EL FILO SE ALINEA POR LA FILA, NO POR LA TAPA.
            //
            //  Las tres pestanas llevaban su `reduced (aireTapa, 0)` cada una,
            //  asi que el filo de fuera caia DOS pixeles dentro de `inner`
            //  mientras la rejilla se coloca en `inner` clavado y los paneles
            //  se dibujan `panelAireX` por FUERA: tres bordes izquierdos
            //  distintos en la misma ficha, que es lo que se ve como que la
            //  cuadricula no cuadra con los bloques de arriba y de abajo.
            //
            //  Es el mismo arreglo que ya se pago en la paleta de CANCION y
            //  con la misma cuenta: el aire se lo come la FILA una sola vez.
            //  Aqui se hace expandiendo la fila antes de partirla -y no
            //  recortando lado a lado- porque `Lang::takeStart` invierte la
            //  direccion en arabe y «el lado que da a la hermana» no es el
            //  mismo en las cuatro compilaciones. Expandido, el hueco entre
            //  tapas sigue siendo `2 * aireTapa` y el de fuera pasa a cero.
            tabs = tabs.expanded (Metrics::aireTapa, 0);
            const int tercio = tabs.getWidth() / 3;
            seqGridBtn .setBounds (Lang::takeStart (tabs, tercio).reduced (Metrics::aireTapa, 0));
            seqPianoBtn.setBounds (Lang::takeStart (tabs, tercio).reduced (Metrics::aireTapa, 0));
            seqStepBtn .setBounds (tabs.reduced (Metrics::aireTapa, 0));
            //  UNA FILA, UN TRATO. Estas tres se reparten a tercios a mano -no
            //  pasan por layoutModuleBar- asi que nadie les preguntaba si el
            //  dibujo cabe en las TRES: dos con dibujo y una sin el no se lee
            //  como «aqui no cabia», se lee como una tapa a la que le falta
            //  algo. Es el mismo caso que obligo a la llamada explicita en
            //  AJUSTES. Despues de colocarlas, que `reparteTapa` mide sobre los
            //  limites que acaban de ponerse.
            {
                juce::TextButton* tb[3] = { &seqGridBtn, &seqPianoBtn, &seqStepBtn };
                filaDeIconos (tb, 3);
            }
            inner.removeFromTop (Metrics::sm);
        }

        //  Where each control's own name gets painted. paintSeqSheetContent
        //  used to reconstruct these bands from the control's bounds, which
        //  meant the name of a HIDDEN control was still drawn - four ghost
        //  captions floating over the grid the moment the card grew a second
        //  page. Now the layout records the band it reserved and paint draws
        //  only the ones that were reserved this pass.
        seqLabelBands.clear();
        seqFootArea = {};
        auto nameBand = [this] (juce::Rectangle<int>& col, const char* key)
        {
            auto b = col.removeFromTop (nameH);
            seqLabelBands.add ({ b, juce::String (key) });
            return b;
        };

        //  APAGADAS Y SIN SITIO, ANTES DE DECIDIR NADA.
        //
        //  Esto tiene que correr SIEMPRE, y el primer intento lo metio dentro
        //  del if (onGrid) - donde en la pagina PASO no corre nunca, asi que
        //  las cuatro tapas se quedaban con las coordenadas de la ultima vez
        //  que se maqueto PASOS: encima de los ocho botones de compas, 128
        //  solapes en las 476 corridas. Y ocultar no basta, hay que quitarles
        //  el sitio: un componente invisible que conserva sus limites sigue
        //  estando ahi para todo lo que mida geometria.
        for (auto* b : seqBankButtons) { b->setVisible (false); b->setBounds ({}); }

        //  Y LAS TRES DEL PATRON, POR LO MISMO Y CON MAS MOTIVO.
        //
        //  Viven en la pagina PASO. Al volver a PASOS nadie las escondia y
        //  nadie les quitaba el sitio, asi que se quedaban con las
        //  coordenadas de la ultima vez que se maqueto PASO: dibujadas encima
        //  de la fila de COMPAS, tapando sus botones y comiendose sus toques.
        //  Es el mismo fallo que el parrafo de aqui arriba describe para las
        //  tapas de banco, repetido tres lineas mas abajo.
        //
        //  El banco no lo cazo porque abre UNA ficha por arranque: con
        //  ZATI_OPEN=sec la pagina PASO no se maqueta nunca y las tres siguen
        //  en 0x0, que no solapa con nada. Hace falta cambiar de pagina dentro
        //  del mismo proceso, que es lo que hace la persona y lo que ahora
        //  hace ZATI_PAGES.
        //  Y SEL CON ELLAS, que es la sexta de esa fila y llego por el mismo
        //  camino: vive en PATRON y arma la rejilla de PASOS, asi que fuera de
        //  su pagina se apaga Y se le quita el sitio.
        for (auto* b : { &patLeftBtn, &patRightBtn, &patDoubleBtn,
                         &copyRowBtn, &pasteRowBtn, &seqSelBtn })
        {
            b->setVisible (false);
            b->setBounds ({});
        }

        //  LA PAGINA DEL PIANO. Cabecera con PAD - / PAD +, la rejilla de tono
        //  con todo lo que sobre, y una fila de tapas debajo.
        if (onPiano)
        {
            {
                //  DOS TAPAS Y NO TRES: la que abre la rejilla de dieciseis
                //  vive en la cabecera de la FICHA, que es donde puede tener su
                //  dedo entero. Ver el parrafo de pianoPadPickBtn mas arriba.
                juce::TextButton* pn[2] = { &pianoPadDownBtn, &pianoPadUpBtn };
                //  EL SITIO SE PIDE MIDIENDO EL ROTULO, no a sextos de la fila.
                //
                //  A sextos, en 344x882 a las dos tapas les tocaban 43 px y
                //  "PAD +" pide 37 con sus margenes: quedaban 25 y el rotulo se
                //  cortaba. En chino y en arabe, peor. Se crece hasta que cabe,
                //  con el tope en dos tercios de la fila para que al titulo le
                //  quede algo - drawFittedText encoge, pero un titulo de cero
                //  no se lee.
                int anchoPad = titleRow.getWidth() / 6;
                const int tope = titleRow.getWidth() * 2 / 3;
                while (anchoPad * 2 < tope && ! moduleBarFits (anchoPad * 2, pn, 2))
                    anchoPad += 4;
                anchoPad = juce::jmax (Metrics::hit, anchoPad);
                //  vInset CERO: la cabecera mide justo 40, que es el suelo del
                //  dedo, y dos pixeles por lado eran regalar los cuatro que
                //  faltaban.
                layoutModuleBar (Lang::takeEnd (titleRow, anchoPad * 2), pn, 0, 2);
            }
            //  AQUI NO SE APARTA NADA: la ayuda y la octava se pintan bajo el
            //  TITULO, encima de las pestanas. La banda que se apartaba aqui para
            //  ellas eran veinte pixeles de aire sobre la rejilla en toda pantalla.

            //  QUE TAPAS DE LA TIRA DE SELECCION EXISTEN, Y SE DECIDE UNA VEZ.
            //
            //  Estaba resuelto DENTRO del reparto de pie, asi que apaisado
            //  -donde las tapas van a su columna- nadie tocaba su visibilidad y
            //  la columna colocaba lo que hubiera quedado de la ultima vez que
            //  se miro de pie. Es la misma clase de fallo que `CERO 224`: un
            //  estado que solo se pone en una de las dos ramas.
            //
            //  Las cuatro solo existen con seleccion —la regla de la tira del
            //  paso, «un control que no puede hacer nada no es informacion, es
            //  ruido»— y PEGAR ademas pide portapapeles: pegar lo que no se ha
            //  copiado no es nada.
            const bool haySel = ! pianoSel.empty();
            const bool hayPeg = ! pianoPortapapeles.empty();
            {
                juce::TextButton* pbSel[8] = { &pianoCopiaBtn, &pianoCorteSelBtn,
                                               &pianoPegaBtn,  &pianoBorraSelBtn,
                                               &pianoLegatoBtn, &pianoFlamBtn, &pianoGlideBtn, &pianoVelBtn };
                const bool vive[8] = { haySel, haySel, hayPeg, haySel, haySel, haySel, haySel, haySel };
                pianoFlamBtn.setToggleState (pianoSelConFlam(), juce::dontSendNotification);
                pianoGlideBtn.setToggleState (pianoSelConMarca (AudioEngine::kMarcaGlide), juce::dontSendNotification);
                for (int i = 0; i < 8; ++i)
                {
                    pbSel[i]->setVisible (vive[i]);
                    //  APAGAR Y VACIAR, LAS DOS COSAS: una tapa invisible con
                    //  los limites de la vez anterior sigue contando como
                    //  colocada para el banco.
                    if (! vive[i]) pbSel[i]->setBounds ({});
                }
            }
            for (juce::TextButton* b : { &pianoArpDivBtn, &pianoArpOctBtn })   // LS5
            {
                b->setVisible (arpVisible());
                if (! b->isVisible()) b->setBounds ({});
            }

            //  APAISADO LAS CINCO TAPAS SE VAN A SU COLUMNA, que es la misma
            //  regla que ya usa la pagina de la rejilla y por el mismo motivo:
            //  girado sobra ancho y falta alto, y una fila de tapas cuesta 48
            //  px de lo unico que aqui escasea. Medido en 915x412: con la fila
            //  abajo la rejilla se queda en 184 px y la fila de una nota en
            //  14.2, por debajo del suelo; con la columna al lado son 232 y
            //  17.8. Las cinco caben apiladas -5 x 40 mas cuatro huecos son
            //  216- y a la rejilla le sobra ancho de todas formas: 35 px por
            //  columna donde solo hacen falta veinte.
            //
            //  Y se pregunta si caben ANTES de apilarlas. En 915x412 la columna
            //  tiene 232 y sobran dieciseis, pero "apaisado" es cualquier
            //  ventana ancha: en una mas baja removeFromTop reparte lo que hay
            //  y las ultimas tapas salen de alto cero sin que nadie se queje.
            //  Un tope que se supera en silencio no protege, esconde - ya paso
            //  con layoutModuleBar y sus ocho tapas.
            //  DOS OCTAVAS SOLO DONDE SE PUEDEN TOCAR. Veinticinco filas son
            //  19.3 px en un movil grande -se lee, se acierta- y 12 en un
            //  360x640, por debajo del suelo. Una eleccion que la persona toma
            //  a sabiendas es distinta de un defecto que se cuela, pero ofrecer
            //  una opcion que deja la rejilla rota no es ofrecer nada: donde no
            //  cabe, la tapa no esta - y si venia puesta del fichero de
            //  preferencias, la rejilla vuelve a una octava.
            //
            //  Se pregunta con las seis tapas puestas, que es el caso peor: si
            //  la respuesta es que no, la tapa se va y sobra sitio, no falta.
            {
                const int filasT = wideFace ? 0 : filasTapasPiano;
                const int alto = inner.getHeight() - filasT * Metrics::hit
                               - juce::jmax (0, filasT - 1) * Metrics::halfGap
                               - (filasT > 0 ? Metrics::sm : 0);
                const bool cabe = (alto - PianoRoll::kRegla) / PianoRoll::kFilasMax >= kSueloNota;
                pianoVerBtn.setVisible (cabe);
                if (! cabe)
                {
                    pianoVerBtn.setBounds ({});
                    if (pianoGrid.getFilasPedidas() != PianoRoll::kFilasMin)
                    {
                        pianoGrid.setFilas (PianoRoll::kFilasMin);
                        pianoBase = juce::jlimit (-24, pianoGrid.baseMax(), pianoBase);
                    }
                }
            }

            //  LA BARRA VERTICAL DEL TONO, o el par de tapas de OCTAVA.
            //
            //  Un salto de doce semitonos deja una melodia que cruza un DO
            //  partida entre dos vistas y no hay forma de centrarla: eso es
            //  «cambiar de pantalla todo el rato» por el otro eje. La barra
            //  recorre `pianoBase` semitono a semitono, y cuesta `Metrics::hit`
            //  de ANCHO de la rejilla — que es honesto: ese ancho lo paga quien
            //  pidio celdas mas grandes.
            //
            //  Donde ese ancho deja la columna del paso por debajo de su suelo
            //  se queda el par de tapas. Cada mando en UN sitio en cada
            //  pantalla, nunca en dos y nunca en ninguno, que es la regla de
            //  REPETIR y CORTE en la tira del paso.
            {
                const int libre = inner.getWidth() - PianoRoll::kGutter - BarraVista::kGrueso;
                pianoHayBarraVert = libre / juce::jmax (1, pianoCols) >= Metrics::celdaPaso;

                //  Y SI LA TARJETA HA RECORTADO LAS FILAS, LA BARRA NO ES
                //  OPCIONAL.
                //
                //  El par de OCTAVA mueve `pianoBase` de DOCE en doce, y eso
                //  solo cubre la escala entera mientras se vean doce filas o
                //  mas: con once -lo que cabe en 640x360- las ventanas son
                //  -24..-14, -12..-2, 0..10 y 12..22, o sea que los semitonos
                //  -13, -1, 11 y 23 no se alcanzan desde ningun paso del
                //  boton. Una fila que no se puede alcanzar es una fila que
                //  miente, que es la misma razon por la que `setFilas` solo
                //  admite trece o veinticinco.
                //
                //  La barra recorre la base semitono a semitono, asi que con
                //  ella puesta no hay hueco. Cuesta ANCHO -`kGrueso`- y estas
                //  son justo las pantallas donde sobra ancho y falta alto; si
                //  con eso la columna se queda estrecha, quien se cae es una
                //  COLUMNA de paso, que la ventana horizontal ya sabe
                //  recorrer.
                //  CELDA: ya no se fuerza; OCTAVA salta las filas que se ven y alcanza todos los tonos, y forzarla dejaba la columna en 10 px a 280.
            }
            pianoOctDownBtn.setVisible (! pianoHayBarraVert);
            pianoOctUpBtn  .setVisible (! pianoHayBarraVert);
            if (pianoHayBarraVert)
            {
                pianoOctDownBtn.setBounds ({});
                pianoOctUpBtn  .setBounds ({});
            }

            //  Y la columna se mide con las tapas que HAY, no con seis: cuando
            //  VER no esta, seis por cuarenta piden 260 px y la tarjeta
            //  apaisada tiene 232, asi que la pregunta salia que no, las tapas
            //  volvian a la fila de abajo y la rejilla perdia los 48 px que
            //  esta columna existe para devolverle - de 17.8 px por nota a
            //  14.2, por debajo del suelo. Preguntar por un mueble que no se va
            //  a colocar es la version de maquetado de reservar y tirar.
            //  Y SI LAS SIETE NO CABEN EN LA COLUMNA, SE CAE VER.
            //
            //  Apaisado las tapas van en una columna al lado y no en una fila
            //  debajo, y ese sitio no se pide en `wanted`: si la columna no las
            //  admite, se van al fondo y se comen 92 px de lo unico que
            //  escasea. Medido al meter LAPIZ: la fila de nota paso de 17.8 px
            //  a 14.2, por debajo del suelo de 16. VER es la prescindible -ya
            //  es la primera que se cae cuando dos octavas no se pueden tocar-
            //  asi que se cae tambien aqui.
            //  Y DONDE UNA COLUMNA NO LAS ADMITE, DOS.
            //
            //  Meter LAPIZ hizo siete tapas donde habia seis, y una columna de
            //  seis pide 284 px de alto que apaisado no hay: se caian a la fila
            //  del fondo y se comian 49 px de lo unico que escasea girado - la
            //  fila de nota paso de 17.8 px a 14.2, por debajo del suelo de 16.
            //
            //  Dos columnas y no que se caiga una tapa, porque apaisado lo que
            //  sobra es ANCHO: es la misma regla que puso la columna aqui en
            //  primer lugar. Con la mitad, seis piden 140 px de alto.
            //  Y LAS CUATRO NUEVAS TAMBIEN VAN A LA COLUMNA. Sin ellas aqui
            //  salian visibles y de 0x0 apaisado -48 hallazgos del banco-,
            //  porque esta es la unica lista que las coloca girado.
            //  APAISADO LAS CUATRO DE LA SELECCION VAN TAMBIEN A LA COLUMNA, y
            //  al final: girado no hay fila de pie donde poner una tira —esa es
            //  justo la razon por la que existe esta columna— asi que se
            //  agrupan al final de ella, que es lo mas parecido a una tira que
            //  este reparto admite sin robarle alto a la rejilla.
            juce::TextButton* pbCol[22] = { &seqModoBtn, &seqPlayBtn,
                                            &pianoOctDownBtn, &pianoOctUpBtn, &pianoVerBtn,
                                            &pianoZoomBtn,
                                            &pianoClearBtn, &pianoLapizBtn, &pianoGomaBtn,
                                            &pianoCorteBtn, &pianoSelBtn,
                                            &pianoCopiaBtn, &pianoCorteSelBtn,
                                            &pianoPegaBtn, &pianoBorraSelBtn,
                                            &pianoLegatoBtn, &pianoFlamBtn, &pianoGlideBtn, &pianoVelBtn,
                                            &pianoArpBtn, &pianoArpDivBtn, &pianoArpOctBtn };
            const auto altoDe = [] (int n) { return n * Metrics::hit + (n - 1) * Metrics::halfGap; };
            int nVisibles = 0;
            for (auto* b2 : pbCol) if (b2->isVisible()) ++nVisibles;

            //  LAS COLUMNAS QUE HAGAN FALTA, Y NO DOS CLAVADAS.
            //
            //  El «dos» estaba escrito a mano y con su razon al lado —«apaisado
            //  lo que sobra es ANCHO, asi que dos columnas y no que se caiga una
            //  tapa»—, que es el argumento correcto con el numero congelado en
            //  el caso que habia: siete tapas. Con la tira de la seleccion son
            //  TRECE visibles girado, siete por columna piden 304 px de alto y
            //  la tarjeta apaisada da menos: la condicion salia que no, las
            //  trece se iban a la fila del fondo y la rejilla pasaba de
            //  **533x232 a 769x136** — la fila de nota a **10 px**, que es lo
            //  que el banco canto como `CELDA 4` en 915x412.
            //
            //  Se pide el reparto mas estrecho que CABE, que es el mismo
            //  argumento sin el numero: mientras sobre ancho, una columna mas
            //  es gratis para la rejilla y una fila de pie no lo es nunca. El
            //  tope lo pone el ancho, no un numero escrito aqui: se para en
            //  cuanto la columna se queda por debajo de un dedo, porque una
            //  tapa mas estrecha que eso no se puede tocar.
            int columnas = 1;
            while (wideFace && inner.getHeight() < altoDe ((nVisibles + columnas - 1) / columnas)
                            && (sideCol - columnas * Metrics::gap) / (columnas + 1) >= Metrics::hit)
                ++columnas;
            const int porColumna = (nVisibles + columnas - 1) / columnas;
            //  TODAS las columnas caben en el ancho de UNA: partir la altura no
            //  puede costar mas ancho, que es de lo que vive la rejilla girada.
            //  Con dos, una tapa queda en 110 px y "OCTAVA -" pide 90 con su
            //  aire; con tres, en 72, y por eso el bucle de arriba se para en
            //  cuanto la columna baja del dedo.
            //  TRUNC: y nunca mas estrecha que el rotulo mas largo; ese ancho lo paga la rejilla, que girada sobra.
            int pideCol = 0;
            {
                const auto capFont = ZatiLookAndFeel::letraDeFila();
                for (auto* b2 : pbCol)
                    if (b2->isVisible())
                        pideCol = juce::jmax (pideCol, (int) std::ceil (juce::GlyphArrangement::getStringWidth (capFont, b2->getButtonText()))
                                                       + 2 * Metrics::aireTapa + 2 * Metrics::margenTapa + 2);
            }
            const int anchoCol   = juce::jmax (pideCol, columnas > 1
                                                          ? (sideCol - (columnas - 1) * Metrics::gap) / columnas
                                                          : sideCol);
            //  TRUNC: mas la sangria del panel, que se la quita `side` y la pagaba la ultima columna.
            const int anchoLado  = anchoCol * columnas + (columnas - 1) * Metrics::gap + 2 * Metrics::panelSangria;

            if (wideFace && inner.getHeight() >= altoDe (porColumna)
                         && inner.getWidth() > anchoLado + Metrics::hit * 4)
            {
                //  Y la columna se mete la sangria del panel: las celdas de
                //  esta tira son el grupo, y el panel se pinta `panelAireX`
                //  por fuera de ellas. Ver Metrics::panelSangria.
                auto side = Lang::takeEnd (inner, anchoLado).reduced (Metrics::panelSangria, 0);
                Lang::takeEnd (inner, Metrics::gap);
                juce::Rectangle<int> col = Lang::takeStart (side, anchoCol);
                int puestas = 0;
                //  Y LAS DOS COLUMNAS SON UN PANEL Y NO DOS. Entre ellas hay
                //  `Metrics::gap` y `panelAireX` vale la mitad de eso a cada
                //  lado, asi que dos paneles saldrian TOCANDOSE — que se lee
                //  igual que no dibujar ninguno. Es el intento fallido que esta
                //  casa ya escribio dos veces: los tres de la tira del paso y
                //  el par MONITOR/CUENTA de AJUSTES. Uno, deducido de lo que se
                //  acaba de colocar, asi que no cuesta un pixel.
                juce::Rectangle<int> grupo;
                for (int i = 0; i < 22; ++i)
                {
                    if (! pbCol[i]->isVisible()) continue;
                    if (puestas == porColumna)
                    {
                        Lang::takeStart (side, Metrics::gap);
                        col = Lang::takeStart (side, anchoCol);
                        puestas = 0;
                    }
                    auto celda = col.removeFromTop (Metrics::hit);
                    pbCol[i]->setBounds (celda.reduced (Metrics::aireTapa, 0));
                    grupo = grupo.isEmpty() ? celda : grupo.getUnion (celda);
                    col.removeFromTop (Metrics::xs);
                    ++puestas;
                }
                if (! grupo.isEmpty()) pianoGrupos.add (grupo);
            }
            else
            {
                //  LA TIRA DE ACCIONES DE LA SELECCION, LA PRIMERA DE ABAJO.
                //
                //  Llego del telefono: «cuando seleccionas unas notas con SEL,
                //  deberia de salir un menu para copiar cortar y demas». Las
                //  dos que habia —COPIAR y PEGAR— EXISTIAN y no se encontraban,
                //  que es distinto de no estar: se colaban sueltas en la fila de
                //  herramientas, entre VACIAR, LAPIZ, GOMA, TIJERAS y SEL.
                //
                //  Y ADEMAS PARTIAN ESA FILA. Con las nueve de siempre la fila
                //  cabe de una pieza; al seleccionar entraba una decima y en
                //  media pantalla dejaba de caber, asi que se repartia en DOS
                //  filas y la rejilla perdia 44 px —`hit` mas `xs`— en el
                //  momento exacto en el que estas mirando las notas que acabas
                //  de seleccionar. Sacadas de ahi, la fila de herramientas ya no
                //  se mueve nunca y el alto que cuesta la tira es el mismo 44 y
                //  siempre el mismo.
                //
                //  Va DEBAJO de la barra de la ventana y encima de las
                //  herramientas: es lo que se hace con lo seleccionado, no una
                //  herramienta mas, y separarla lo dice sin una palabra.
                //  Se coloca DESPUES de las herramientas, mas abajo en esta
                //  misma funcion: `removeFromBottom` reparte de abajo hacia
                //  arriba, asi que lo que se pide primero queda mas abajo — y
                //  las herramientas son las de mas abajo.

                //  La fila de tapas se aparta ANTES: es lo que no puede encoger.
                auto tapas = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                inner.removeFromBottom (Metrics::sm);

                //  TRES y no cuatro: PLAY es del transporte y ya esta en la
                //  pagina de la rejilla, con TAP y VACIAR. Una tapa que hace lo
                //  mismo en dos paginas de la MISMA ficha es la version pequena
                //  del fallo que se acaba de quitar.
                //  CINCO tapas, y si no caben en una fila, dos: OCTAVA -/+ y
                //  VACIAR arriba, las dos herramientas debajo. En 280 px cinco
                //  a lo ancho dejan "TIJERAS" en 31 de los 48 que pide.
                //  Y CON LA SELECCION PUESTA, DOS TAPAS MAS: COPIAR y PEGAR.
                //
                //  Solo con seleccion, que es la regla de la tira del paso -un
                //  control que no puede hacer nada no es informacion, es ruido-
                //  y ademas es lo unico que hace que quepan: esta fila ya sale
                //  de nueve y se parte en dos en media pantalla. PEGAR ademas
                //  pide portapapeles: pegar lo que no se ha copiado no es nada.
                const bool conSel = ! pianoSel.empty();
                const bool conPeg = ! pianoPortapapeles.empty();
                pianoCopiaBtn.setVisible (conSel);
                pianoPegaBtn .setVisible (conPeg);
                if (! conSel) pianoCopiaBtn.setBounds ({});
                if (! conPeg) pianoPegaBtn .setBounds ({});

                juce::TextButton* pbTodas[13];
                int nb = 0;
                pbTodas[nb++] = &seqModoBtn;
                pbTodas[nb++] = &seqPlayBtn;
                if (pianoOctDownBtn.isVisible()) pbTodas[nb++] = &pianoOctDownBtn;
                if (pianoOctUpBtn  .isVisible()) pbTodas[nb++] = &pianoOctUpBtn;
                if (pianoVerBtn.isVisible()) pbTodas[nb++] = &pianoVerBtn;
                pbTodas[nb++] = &pianoZoomBtn;
                pbTodas[nb++] = &pianoClearBtn;
                pbTodas[nb++] = &pianoLapizBtn;
                pbTodas[nb++] = &pianoGomaBtn;
                pbTodas[nb++] = &pianoCorteBtn;
                pbTodas[nb++] = &pianoSelBtn;
                pbTodas[nb++] = &pianoArpBtn;   // LS5
                //  COPIAR y PEGAR YA NO ESTAN AQUI: se fueron a su tira, mas
                //  abajo. Con eso esta fila se queda en NUEVE pase lo que pase
                //  y deja de partirse en dos al seleccionar.
                juce::TextButton** pb = pbTodas;
                if (moduleBarFits (tapas.getWidth(), pb, nb))
                {
                    layoutModuleBar (tapas, pb, 0, nb);
                    pianoGrupos.add (tapas);
                }
                else
                {
                    //  Tres y tres, y en ese orden: arriba lo que mueve la
                    //  VISTA -las dos octavas y cuantas se ven- y abajo lo que
                    //  toca las NOTAS. Antes eran tres y dos partidas por donde
                    //  cayera, con VACIAR arriba entre dos flechas de vista.
                    //  EL CORTE SE BUSCA, no se escribe. Con el corte fijo en
                    //  nb-3 -que valia con siete- nueve dejaban seis tapas
                    //  arriba; a mitades, cinco, y en 344x882 en arabe
                    //  "أوكتاف -" pide 69 px de letra y tenia 53. Se prueba
                    //  desde el reparto equilibrado hacia abajo y se coge el
                    //  primero en el que caben LAS DOS filas: preguntar por una
                    //  sola es como una fila corta empuja a la otra.
                    int arriba = 0, medio = 0;
                    const int nFilas = reparteEnFilas (tapas.getWidth(), pb, nb, arriba, medio);   // SQUEEZE
                    layoutModuleBar (tapas, pb, 0, arriba);
                    auto fila2 = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                    inner.removeFromBottom (Metrics::xs);
                    layoutModuleBar (fila2, pb + arriba, 0, (nFilas == 3 ? medio : nb) - arriba);
                    if (nFilas == 3)
                    {
                        auto fila3 = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                        inner.removeFromBottom (Metrics::xs);
                        layoutModuleBar (fila3, pb + medio, 0, nb - medio);
                        fila2 = fila2.getUnion (fila3);
                    }
                    //  DOS FILAS Y UN SOLO PANEL. Son dos preguntas -arriba lo
                    //  que mueve la VISTA, abajo lo que toca las NOTAS- y aun
                    //  asi no pueden ser dos paneles: entre las dos filas hay
                    //  `halfGap` y cada panel se sale `panelAireY` por lado, o
                    //  sea que quedarian pegados y eso se lee igual que no
                    //  dibujar ninguno. Separarlas con `Metrics::sm` costaria
                    //  cuatro pixeles de la unica cosa que en esta pagina no
                    //  sobra: la fila de nota. Es el mismo desenlace que la
                    //  tira del paso, que eran tres paneles tocandose y paso a
                    //  ser uno.
                    pianoGrupos.add (tapas.getUnion (fila2));
                }

                //  Y AHORA SI, LA TIRA DE ACCIONES: encima de las herramientas
                //  porque se pide DESPUES que ellas. Ver el parrafo de arriba.
                //
                //  Con su propio panel, que es la mitad del hallazgo: son un
                //  grupo distinto —lo que le haces a lo que has seleccionado— y
                //  un panel aparte lo dice sin gastar una palabra ni una fila
                //  de rotulo. Entre los dos paneles hay `Metrics::sm` y cada uno
                //  se sale `panelAireY`, asi que NO salen tocandose: es la
                //  cuenta que ya obligo a fundir en uno las dos filas de
                //  herramientas, y aqui sale al reves porque el hueco es `sm` y
                //  no `xs`.
                if (haySel)
                {
                    auto acc = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                    inner.removeFromBottom (Metrics::sm);

                    juce::TextButton* pbAcc[8];
                    const int na = accionesSel (pbAcc);
                    if (moduleBarFits (acc.getWidth(), pbAcc, na))
                    {
                        layoutModuleBar (acc, pbAcc, 0, na);
                        pianoGrupos.add (acc);
                    }
                    else
                    {
                        //  LS7 no caben: lo que se lleva notas arriba, LEGATO, FLAM, GLIDE y VEL abajo.
                        auto acc2 = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                        inner.removeFromBottom (Metrics::xs);
                        layoutModuleBar (acc2, pbAcc, 0, na - 4);
                        layoutModuleBar (acc, pbAcc + na - 4, 0, 4);
                        pianoGrupos.add (acc.getUnion (acc2));
                    }
                }

                if (arpVisible())   // LS5 la tira del arpegio, encima de todo lo demas
                {
                    auto fa = inner.removeFromBottom (Metrics::hit).reduced (Metrics::panelSangria, 0);
                    inner.removeFromBottom (Metrics::sm);
                    juce::TextButton* pbArp[2] = { &pianoArpDivBtn, &pianoArpOctBtn };
                    layoutModuleBar (fa, pbArp, 0, 2);
                    pianoGrupos.add (fa);
                }
            }

            //  Y LA VENTANA, QUE AQUI NO SE PODIA MOVER MAS QUE DE COMPAS EN
            //  COMPAS.
            //
            //  Eran las MISMAS tapas que la rejilla y por eso mismo saltaban de
            //  dieciseis en dieciseis: `base = selectedBar * 16`. Con
            //  `pianoCols` en 32 la ventana seguia arrancando en multiplo de
            //  dieciseis, o sea que la mitad de las posiciones posibles no
            //  existian. La barra es la MISMA de la pagina de la rejilla —una
            //  ventana, un dueño— y solo cambia cuantas columnas caben.
            //
            //  Y se cae antes que la fila de nota, que es lo que la guardia de
            //  «que queden tres dedos» no preguntaba: fallar de fila en esta
            //  rejilla no falla el toque, escribe otro tono y no lo dice nadie.
            const int costeBarras = BarraVista::kGrueso + Metrics::halfGap;
            const bool hayBarraH = engine.getPatternLength (selectedPattern) > pianoCols
                                && inner.getHeight() > Metrics::hit * 3
                                && (inner.getHeight() - costeBarras - PianoRoll::kRegla) / pianoGrid.getFilas()
                                       >= Metrics::celdaNota;
            seqBarra.setVisible (hayBarraH);
            if (hayBarraH)
            {
                seqBarra.setBounds (inner.removeFromBottom (BarraVista::kGrueso));
                inner.removeFromBottom (Metrics::xs);
            }
            else
            {
                seqBarra.setBounds ({});
            }

            pianoBarra.setVisible (pianoHayBarraVert);
            if (pianoHayBarraVert)
            {
                //  Debajo de la regla: la barra recorre el tono y la regla es
                //  tiempo. Una barra que empieza en la regla se lee como si
                //  la regla tambien se desplazara con ella.
                pianoBarra.setBounds (Lang::takeEnd (inner, BarraVista::kGrueso)
                                          .withTrimmedTop (PianoRoll::kRegla));
            }
            else
            {
                pianoBarra.setBounds ({});
            }

            pianoGrid.setBounds (inner);
            //  CELDA: si la maqueta dio un par de px menos de lo que conto `wanted`, manda lo colocado.
            const int cabenFilas = (inner.getHeight() - PianoRoll::kRegla) / PianoRoll::kAltoMin;
            if (cabenFilas >= 1 && cabenFilas < pianoGrid.getFilas())
            {
                pianoGrid.acota (cabenFilas);
                pianoBase = juce::jlimit (-24, pianoGrid.baseMax(), pianoBase);
            }
        }
        else if (onGrid)
        {
            //  In landscape the four controls stand in their own column and the
            //  grid keeps the full height; in portrait they stack under it in
            //  the order the work happens.
            auto side = wideFace ? Lang::takeEnd (inner, sideCol) : juce::Rectangle<int>();
            if (wideFace) Lang::takeEnd (inner, Metrics::gap);

            auto& col = wideFace ? side : inner;

            //  Y LA COLUMNA SE METE LA SANGRIA DEL PANEL mientras dura el
            //  grupo. El panel de esta ficha se deduce de la banda del rotulo
            //  mas el control que lleva debajo -ver `seqBloques` en el pintor- y
            //  se pinta `panelAireX` por fuera, asi que sin meter la columna el
            //  color nace pegado al mando. Ver Metrics::panelSangria.
            col.reduce (Metrics::panelSangria, 0);

            //  Y EL RENGLON NO SE PARTE A MITADES: SE PARTE POR LO QUE CADA
            //  MITAD VA A ESCRIBIR.
            //
            //  LARGO escribe una FRASE -«1 compas», «مازورة واحدة»- y PATRON
            //  una etiqueta de dos letras. A mitades exactas en 280x653 el
            //  renglon da 209 px, cada uno se lleva 104, y la caja de LARGO
            //  sale de 71 porque la base recorta a `ancho - kPistaMin` sin
            //  avisar: el arabe pide 71.3 sobre 67 utiles y el banco lo canto
            //  como SQUEEZE en las cuatro corridas de esa pantalla. Y no es
            //  que falte sitio en el renglon: PATRON gasta 16.4 px de los 36
            //  que tiene, o sea diecinueve tirados al lado de uno que se
            //  queda corto por cuatro decimas.
            //
            //  Se mide lo que LARGO va a escribir -con la fuente con la que
            //  se va a escribir, que es la misma figura que layoutModuleBar
            //  con los rotulos de una fila de tapas- y PATRON se queda con el
            //  resto, nunca por debajo de su caja mas sus dos teclas. Y nunca
            //  MENOS de la mitad para LARGO, que es lo que habia: donde el
            //  renglon da de si, la pista sobrante es suya y se agarra mejor.
            const auto fCifra = ZatiColours::textoFont (Metrics::fValue, true);
            const auto pideCaja = [&fCifra] (const juce::String& t)
            {
                return (int) std::ceil (juce::GlyphArrangement::getStringWidth (fCifra, t))
                       + ZatiLookAndFeel::kRotuloMargen;
            };
            //  Y LA CAJA DE PATRON SE MIDE POR SU VALOR MAS ANCHO, no por un
            //  suelo de cuarenta. Escribe «P1»..«P8» -16.4 px- y el suelo le
            //  reservaba cuarenta, que en el renglon estrecho es lo que hacia
            //  falta al lado. Ver mas abajo lo que costaban esos cuarenta.
            const int pidePat = pideCaja (patternSlider.getTextFromValue (patternSlider.getMaximum()));

            int w1 = col.getWidth();
            if (! wideFace)
            {
                const int pideLen = pideCaja (lengthSlider.getTextFromValue (lengthSlider.getValue()))
                                  + ZatiLookAndFeel::kPistaMin
                                  + 2 * Metrics::aireTapa;
                const int minPat = pidePat + Metrics::gap + 2 * Metrics::chip + 2 * Metrics::aireTapa;
                const int largo  = juce::jlimit (col.getWidth() / 2,
                                                 juce::jmax (col.getWidth() / 2, col.getWidth() - minPat),
                                                 pideLen);
                w1 = col.getWidth() - largo;
            }

            //  PATRON and LARGO share one row upright, so they share one band -
            //  split in two, a name over each control. One caption stretched
            //  across both is how NOTA once came to look like part of CADENA.
            {
                auto band = col.removeFromTop (nameH);
                if (wideFace)
                    seqLabelBands.add ({ band, juce::String ("PATRON") });
                else
                {
                    auto half = Lang::takeStart (band, w1);
                    seqLabelBands.add ({ half, juce::String ("PATRON") });
                    seqLabelBands.add ({ band, juce::String ("LARGO")  });
                }
            }
            {
                auto row = col.removeFromTop (Metrics::hit);
                //  An IncDecButtons slider gives its two keys whatever the text
                //  box leaves, so a narrow box on a wide row turns them into a
                //  pair of slabs twice the size of anything else on the card.
                //  Reserve the box first and the keys come out finger-sized.
                //  Stacked in the side column, each takes the whole width.
                //  Y EL SUELO DE LA CAJA ES LO QUE ESCRIBE, NO CUARENTA.
                //
                //  Con el suelo en cuarenta y el renglon repartido por lo que
                //  pide cada mitad, a PATRON le quedaban 99 px: caja 40, hueco
                //  8 y 44 para las dos teclas. Y ahi JUCE cambia de maqueta
                //  sin decirlo — `resizeIncDecButtons` las pone una al lado de
                //  otra solo si el hueco es MAS ANCHO QUE ALTO, y 44 menos los
                //  dos px que expande por lado son 40 contra 40 — asi que las
                //  apilo: dos teclas de 40x20 donde habia dos de 24x40. Medio
                //  dedo de alto por veinte pixeles de caja que nadie usaba.
                //
                //  La caja pide lo suyo -«P8» son 16.4 mas el margen- y las
                //  teclas se quedan con el resto, que es lo que este bloque ya
                //  queria decir: reservar la caja primero para que las teclas
                //  salgan del tamano del dedo, no para que salgan enormes.
                patternSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                               juce::jmax (pidePat, w1 - 2 * Metrics::gap - 2 * Metrics::stepKey),
                                               Metrics::readout);
                if (wideFace)
                {
                    patternSlider.setBounds (row.reduced (Metrics::aireTapa, 0));
                    col.removeFromTop (Metrics::sm);
                    nameBand (col, "LARGO");
                    lengthSlider.setBounds (col.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0));
                }
                else
                {
                    //  Y EL MANDO SE COGE POR EL MISMO LADO QUE SU ROTULO.
                    //
                    //  La banda de arriba se parte con `Lang::takeStart`, que
                    //  en arabe coge de la DERECHA, y el mando se cogia con
                    //  `removeFromLeft`, que no. Medido en 280x653/ar: el
                    //  rotulo PATRON quedaba sobre el deslizador de LARGO y al
                    //  reves - los dos nombres cruzados en la unica pantalla
                    //  donde nadie de esta casa lee. Un rotulo que no esta
                    //  sobre su mando no es un rotulo, es ruido.
                    patternSlider.setBounds (Lang::takeStart (row, w1).reduced (Metrics::aireTapa, 0));
                    lengthSlider.setBounds  (row.reduced (Metrics::aireTapa, 0));
                }
            }
            col.removeFromTop (Metrics::sm);

            //  APAISADO: EL TEMPO SE APARTA ANTES QUE NADA OPCIONAL.
            //
            //  En la columna lateral las filas se van quitando de arriba y el
            //  TEMPO se quitaba del fondo AL FINAL, o sea de lo que hubiera
            //  sobrado. Medido en 915x412: el deslizador de BPM y la tapa TAP
            //  quedaban en NUEVE pixeles de alto. Un control de nueve pixeles
            //  no esta apretado, no existe. Se aparta primero, y las filas
            //  opcionales se preguntan si caben en lo que queda.
            juce::Rectangle<int> tempoRes;
            if (wideFace)
                tempoRes = col.removeFromBottom (Metrics::hit + nameH + Metrics::sm);

            //  QUE CABE Y QUE NO, con la cuenta de verdad y hecha UNA vez.
            //
            //  Se resta lo que las lineas de mas abajo van a llevarse, una por
            //  una y CON SU ROTULO: la reserva decia hit*2 + sm*2 y se dejaba
            //  fuera los dos rotulos - COMPAS y TEMPO, 17 px cada uno - asi
            //  que creia tener 34 px mas de los que iba a tener.
            const int tempoCost = Metrics::hit + nameH + Metrics::sm;
            const int barsCost  = seqHayBarra ? costeBarra : 0;
            //  Y LA TIRA DEL PASO TAMBIEN CUENTA AQUI.
            //
            //  Se aparta del fondo mas abajo, asi que a esta altura col aun la
            //  incluye: sin restarla, las dos filas prescindibles creian tener
            //  126 px que no eran suyos y se quedaban las dos. Medido en
            //  412x915 con un paso tocado: la celda de paso bajaba a 13 px -
            //  el suelo es 12- teniendo sitio de sobra para 21 si BANCO y PADS
            //  se caian, que es justo para lo que existe esa pregunta.
            const int tiraCost  = tiraFilas * (nameH + Metrics::hit)
                                + juce::jmax (0, tiraFilas - 1) * Metrics::halfGap
                                + (tiraFilas > 0 ? Metrics::sm : 0);
            //  Y LA TIRA DE LA BANDA, POR EXACTAMENTE LO MISMO Y MEDIDA.
            //
            //  Se pidio arriba -entra en `stacked`- pero no se restaba aqui, y
            //  eso son dos cuentas distintas para el mismo hueco: la tarjeta
            //  crecia donde podia crecer y donde ya estaba en el tope del 78 %
            //  los 48 px salian enteros de la rejilla SIN que las dos filas
            //  prescindibles se enteraran. Medido con la banda puesta: la celda
            //  de paso caia de 14.0 a 11.0 px en 360x640, de 15.1 a 11.2 en
            //  393x851, de 12.6 a 9.6 en 915x412 y de 9.8 a 6.8 en 640x360 -
            //  por debajo del suelo de 12 en tres de las cuatro- mientras
            //  BANCO y PADS seguian puestas creyendo tener un sitio que ya no
            //  era suyo. Es el mismo fallo que la tira del PASO ya tuvo, con
            //  las mismas cifras y una tanda mas tarde.
            const int selCost   = seqSel.activa() ? (Metrics::hit + Metrics::sm) : 0;
            const int lanesH    = juce::jmax (0, col.getHeight() - tempoCost - barsCost
                                                 - tiraCost - selCost);
            const int rowCost   = nameH + Metrics::hit + Metrics::sm;
            //  Las dos filas prescindibles se deciden en orden y contando la
            //  una a la otra: primero la de COPIAR/PEGAR, que es la que menos
            //  falta hace aqui -las dos tapas estan tambien en PASO- y despues
            //  la de bancos de pads.
            //  De pie la pregunta es "¿la celda de paso sigue por encima del
            //  suelo?", porque estas filas salen de la rejilla. Girado la
            //  rejilla esta al lado y no pierde nada: la pregunta es si la
            //  COLUMNA tiene sitio, contando lo que aun le queda por poner.
            //  Y CON LA TIRA PUESTA, EL LISTON SUBE.
            //
            //  Doce es el suelo de la celda, no un objetivo. Con la tira del
            //  paso debajo, la pagina hace ya dos trabajos - escribir el patron
            //  y editar el paso - y los atajos son el tercero y el que menos
            //  falta hace: A B C D estan en la cara y COPIAR/PEGAR en la pagina
            //  PASO. Medido en 412x915 con un paso tocado: con las dos filas
            //  puestas la celda queda en 12.9 px, y sin ellas en 21. Se pide
            //  dieciseis para dejarlas, que es lo que separa "cabe" de "se ve".
            const int sueloCelda = tiraFilas > 0 ? 16 : kMinLaneH;
            //  Y GIRADO LA TIRA DE LA BANDA SALE DE LA COLUMNA, asi que se
            //  resta aqui tambien: ver donde se coloca, al final de esta rama.
            const bool copyRowFits = wideFace
                ? (col.getHeight() - barsCost - tiraCost - selCost >= rowCost)
                : ((lanesH - rowCost) / kPadsPerBank >= sueloCelda);
            const bool bankRowFits = wideFace
                ? (col.getHeight() - barsCost - tiraCost - selCost
                     - (copyRowFits ? rowCost : 0) >= rowCost)
                : ((lanesH - (copyRowFits ? rowCost : 0) - rowCost) / kPadsPerBank >= sueloCelda);

            //  COPIAR Y PEGAR EL BANCO, pero solo donde sobra sitio.
            //
            //  Esta fila cuesta 65 px y salen enteros de la rejilla. Medido
            //  con el banco: en 280x653 y en 360x640 con un patron de dos
            //  compases -que ademas gasta la fila de COMPAS- la celda de paso
            //  bajaba a NUEVE y a OCHO pixeles de alto con el suelo puesto en
            //  doce, porque el suelo estaba escrito con jlimit y jlimit clampa
            //  TAMBIEN HACIA ARRIBA: pedia doce donde habia ocho y medio, la
            //  tarjeta se pasaba del tope y la diferencia la pagaba lo ultimo
            //  que se maqueta, que es justo la rejilla.
            //
            //  Donde no cabe no se pierde la funcion: las dos tapas estan
            //  tambien en la pagina PASO, con las otras tres que actuan sobre
            //  el patron entero. Es la misma regla que ya seguia la fila de
            //  bancos de pads, y por la misma razon.
            copyPatBtn.setVisible  (copyRowFits);
            pastePatBtn.setVisible (copyRowFits);
            if (copyRowFits)
            {
                nameBand (col, "BANCO");
                auto row = col.removeFromTop (Metrics::hit);
                copyPatBtn.setBounds  (Lang::takeStart (row, row.getWidth() / 2).reduced (Metrics::aireTapa, 0));
                pastePatBtn.setBounds (row.reduced (Metrics::aireTapa, 0));
                col.removeFromTop (Metrics::sm);
            }
            else
            {
                //  Y sin coordenadas, que un componente invisible que conserva
                //  sus limites sigue estando ahi para todo lo que mida
                //  geometria. Ver la fila de bancos de pads.
                copyPatBtn.setBounds ({});
                pastePatBtn.setBounds ({});
            }

            //  El banco de pads, JUSTO ENCIMA de la rejilla que va a cambiar -
            //  la relacion entre las dos tiene que ser obvia sin leer nada -
            //  PERO SOLO SI CABE SIN ENCOGERLA.
            //
            //  Esta fila cuesta 66 px y salen enteros de la rejilla, que en las
            //  dos pantallas mas estrechas ya esta en el suelo: medido, la
            //  celda pasaba de 12 px de alto a OCHO en 280x653 y en 360x640, y
            //  doce ya era la tercera parte de un dedo. Una comodidad que
            //  encoge lo unico para lo que existe la ficha no es una comodidad.
            //
            //  Donde no cabe, las tapas A B C D de la cara siguen estando: se
            //  pierde el atajo, no la funcion. Y donde cabe - que son cinco de
            //  las siete pantallas del banco - se gana escribir un bombo del
            //  banco A y un bajo del D sin cerrar nada.

            //  Y SIN COORDENADAS CUANDO NO SE DIBUJAN.
            //
            //  Ocultarlas no basta: el banco mide SOLAPES sobre los limites que
            //  quedan puestos, y en la pagina PASO estas cuatro se quedaban
            //  encima de los ocho botones de compas - 128 solapes en las 476
            //  corridas, y el primer fallo duro de toda la sesion. Un
            //  componente que no se ve pero conserva su sitio sigue estando ahi
            //  para todo lo que mire geometria.
            const bool showBank = bankRowFits && onGrid;
            if (showBank)
            {
                for (auto* b : seqBankButtons) b->setVisible (true);
                nameBand (col, "PADS");
                auto row = col.removeFromTop (Metrics::hit);

                const int bw = row.getWidth() / kNumBanks;
                for (int b = 0; b < seqBankButtons.size(); ++b)
                    seqBankButtons[b]->setBounds ((b < kNumBanks - 1 ? row.removeFromLeft (bw) : row)
                                                      .reduced (Metrics::aireTapa, 0));
                col.removeFromTop (Metrics::sm);
            }

            //  TEMPO last, at the foot of whichever container it is in: it is
            //  the one number on this page that belongs to the machine rather
            //  than to the pattern.
            {
                auto& fuente = wideFace ? tempoRes : col;
                //  Sin sangria aqui: `tempoRes` se aparta de `col`, que ya la
                //  trae. Metida otra vez, el panel del TEMPO salia nueve
                //  pixeles mas estrecho por lado que PATRON y LARGO encima.
                auto row = fuente.removeFromBottom (Metrics::hit);
                //  Cuatro en la fila del tempo: el deslizador, TAP a su lado
                //  porque marcar y ver el numero es el mismo gesto, y luego
                //  VACIAR. Copiar y pegar van encima, con el patron.
                //  CINCO en la fila del tempo desde que el transporte esta
                //  aqui: PLAY primero, que es lo que mas se toca mientras se
                //  escribe un patron, y el resto igual que estaba.
                //  El deslizador se queda con la mitad y las TRES tapas se
                //  reparten la otra POR EL TEXTO QUE LLEVAN. A quintos iguales
                //  -que fue el primer intento al meter PLAY- VACIAR pedia 45 px
                //  y tenia 31 en 280x653: PLAY es corto y VACIAR no, y repartir
                //  a partes iguales le da lo mismo a los dos.
                //  El deslizador cede ancho hasta que las tres tapas caben.
                //  A la mitad justa -que fue el segundo intento- VACIAR pedia
                //  45 px y tenia 31 en 280x653: el numero del tempo se lee
                //  igual en un tercio de fila, y un rotulo cortado no.
                //  Y SEGUIR con ellas, que era una tapa MUERTA: showSeqPage la
                //  encendia con la pagina de la rejilla y nadie le daba nunca
                //  unas coordenadas, asi que llevaba desde que existe visible y
                //  de 0x0 - imposible de tocar y contando como control en todo
                //  lo que mide geometria. Entra donde las cuatro caben; donde
                //  no, se apaga Y se le vacian los limites, que es lo que hay
                //  que hacer con las dos cosas a la vez.
                //  Y EL MODO CON ELLAS, a la izquierda de PLAY: la fila del
                //  transporte de esta ficha contesta lo mismo que la de la
                //  cara. Entra por la misma escalera que SEGUIR - donde no
                //  quepa, se apaga Y se le vacian los limites.
                juce::TextButton* tb5[5] = { &seqModoBtn, &seqPlayBtn, &tapButton,
                                             &clearButton, &seqFollowBtn };
                juce::TextButton* tb4[4] = { &seqModoBtn, &seqPlayBtn, &tapButton, &clearButton };
                juce::TextButton* tb3[3] = { &seqPlayBtn, &tapButton, &clearButton };
                int paraTapas = row.getWidth() / 2;
                //  Y con sitio para el dedo, no solo para la letra: moduleBarFits
                //  mide el TEXTO, y cuatro rotulos cortos caben de sobra en una
                //  fila donde a cada tapa le tocan 35 px.
                const bool cabeSeguir = paraTapas >= 5 * Metrics::hit
                                          && moduleBarFits (paraTapas, tb5, 5);
                const bool cabeModo = cabeSeguir
                                    || (paraTapas >= 4 * Metrics::hit
                                        && moduleBarFits (paraTapas, tb4, 4));
                if (! cabeModo && ! moduleBarFits (paraTapas, tb3, 3))
                    paraTapas = row.getWidth() * 2 / 3;
                seqFollowBtn.setVisible (cabeSeguir);
                if (! cabeSeguir) seqFollowBtn.setBounds ({});
                seqModoBtn.setVisible (cabeModo);
                if (! cabeModo) seqModoBtn.setBounds ({});

                //  Y EL ROTULO DEL TEMPO SE QUEDA EN EL NUMERO cuando la fila
                //  se estrecha: "120 bpm" pide 52 px y en 280 la casilla se
                //  queda en 33. El numero solo se lee igual - la fila lleva su
                //  nombre encima, TEMPO, asi que la unidad la dice el rotulo -
                //  y un rotulo cortado no se lee de ninguna manera.
                auto celdaBpm = Lang::takeStart (row, row.getWidth() - paraTapas)
                                    .reduced (Metrics::aireTapa, 0);
                Lang::takeEnd (celdaBpm, Metrics::halfGap);   // la cifra no toca la tapa de PLAY
                bpmSlider.setTextValueSuffix (celdaBpm.getWidth() >= 150 ? " bpm" : juce::String());
                //  Y SIN CARRIL ES LA BARRA DE LA MESA, con la cifra dentro. En
                //  360x640 y girado, casilla y pomo se comian la celda y las 140
                //  pulsaciones cabian en DIEZ pixeles de recorrido: el tempo solo
                //  se podia poner tecleando o con TAP. Asi son los noventa, y el
                //  arrastre es relativo.
                {
                    const bool barra = celdaBpm.getWidth() - kCajaBpm < 2 * Metrics::hit;
                    bpmSlider.getProperties().set ("fader", barra);
                    bpmSlider.setTextBoxStyle (barra ? juce::Slider::NoTextBox : juce::Slider::TextBoxRight,
                                               false, kCajaBpm, Metrics::readout);
                    bpmSlider.setSliderSnapsToMousePosition (! barra);
                }
                bpmSlider.setBounds (celdaBpm);
                if      (cabeSeguir) layoutModuleBar (row, tb5, 0, 5);
                else if (cabeModo)   layoutModuleBar (row, tb4, 0, 4);
                else                 layoutModuleBar (row, tb3, 0, 3);
                seqLabelBands.add ({ fuente.removeFromBottom (nameH), juce::String ("TEMPO") });
                fuente.removeFromBottom (Metrics::sm);
            }

            //  LA TIRA DEL PASO, debajo de la rejilla y encima del tempo.
            if (tiraFilas > 0)
            {
                //  Se aparta del FONDO de la rejilla: lo que no puede encoger
                //  se reserva primero, y los carriles se reparten lo que queda.
                //  Y METIDA LA SANGRIA DEL PANEL: la tira entera es UN panel
                //  -grupo 1- y se pinta `panelAireX` por fuera de sus bandas.
                //  Ver Metrics::panelSangria.
                auto tira = inner.removeFromBottom (
                                tiraFilas * (nameH + Metrics::hit)
                              + (tiraFilas - 1) * Metrics::halfGap)
                                 .reduced (wideFace ? Metrics::panelSangria : 0, 0);   // de pie `inner` es `col` y ya la trae
                inner.removeFromBottom (Metrics::sm);

                //  showSeqPage las apaga al entrar en PASOS y solo resized
                //  puede encenderlas, que es el unico que sabe si caben. Misma
                //  regla que las tapas de banco.
                auto fila = [&] (juce::Slider& izq, const char* nIzq,
                                 juce::Slider& der, const char* nDer)
                {
                    auto banda = tira.removeFromTop (nameH);
                    auto mitad = Lang::takeStart (banda, banda.getWidth() / 2);
                    //  Grupo 1: la tira entera es un panel. Ver SeqLabel.
                    seqLabelBands.add ({ mitad, juce::String (nIzq), 1, 1 });
                    seqLabelBands.add ({ banda, juce::String (nDer), 1, 1 });

                    auto row = tira.removeFromTop (Metrics::hit);
                    auto celdaIzq = Lang::takeStart (row, row.getWidth() / 2).reduced (Metrics::aireTapa, 0);
                    auto celdaDer = row.reduced (Metrics::aireTapa, 0);
                    //  Las dos teclas primero y el numero con lo que quede: sin
                    //  esta reserva JUCE apila el + sobre el - en cuanto la
                    //  casilla se come el ancho. Es la misma cuenta que GOLPE.
                    auto caja = [] (juce::Slider& sl, juce::Rectangle<int> celda)
                    {
                        if (sl.getSliderStyle() != juce::Slider::IncDecButtons)
                            return;
                        //  Y LA CASILLA PIDE LO QUE ESCRIBE, no un suelo a mano.
                        //  El suelo era 34 px y una Label se cobra diez de borde:
                        //  24 utiles para «+4 st», que mide 30. Tres corridas de
                        //  expo.py en 344x882 (dos en es, una en ar) con la nota
                        //  del paso transpuesta, y ninguna en 412x915 porque alli
                        //  la celda da de sobra: el suelo solo manda en la
                        //  pantalla estrecha, que es justo donde nadie lo miro.
                        //  Es el mismo fallo que ya se corrigio en BLOQUEOS con
                        //  «مغلق», y el remedio es el mismo: se mide lo que el
                        //  mando va a escribir en sus DOS extremos -que es donde
                        //  el texto es mas largo- y se pide eso. Los seis pixeles
                        //  salen de las teclas, como alli salieron del dial.
                        const auto f = ZatiColours::textoFont (Metrics::fValue, true);
                        const int minCaja = (int) std::ceil (juce::jmax (
                                                juce::GlyphArrangement::getStringWidth (f, sl.getTextFromValue (sl.getMinimum())),
                                                juce::GlyphArrangement::getStringWidth (f, sl.getTextFromValue (sl.getMaximum()))))
                                          + ZatiLookAndFeel::kRotuloMargen;
                        sl.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                            juce::jmax (minCaja, celda.getWidth()
                                                            - Metrics::gap - 2 * Metrics::stepKey),
                                            Metrics::readout);
                    };
                    caja (izq, celdaIzq);
                    caja (der, celdaDer);
                    izq.setBounds (celdaIzq);
                    der.setBounds (celdaDer);
                    izq.setVisible (true);
                    der.setVisible (true);
                };

                fila (noteSlider, "NOTA", velSlider, "GOLPE");
                if (tiraFilas > 1)
                {
                    tira.removeFromTop (Metrics::xs);
                    fila (rollSlider, "REPETIR", lockSlider, "CORTE|filtro");
                }
                if (tiraFilas > 2)
                {
                    tira.removeFromTop (Metrics::xs);
                    //  CUATRO en la misma fila y no dos: ver la declaracion de
                    //  atkPasoSlider. Una fila mas costaria otros 58 px y en un
                    //  telefono la rejilla no los tiene.
                    auto banda = tira.removeFromTop (nameH);
                    auto row   = tira.removeFromTop (Metrics::hit);
                    juce::Slider* cuatro[4] = { &atkPasoSlider, &relPasoSlider,
                                                &iniPasoSlider, &panPasoSlider };
                    //  Claves de la tabla y no rotulos sueltos: «ATAQUE», «CAIDA» e
                    //  «INICIO» no tenian fila y salian sin tilde y sin traducir;
                    //  y el bloqueo del filtro usaba «CORTE», la de cortar una
                    //  seleccion, que en ingles dice CUT (auditoria 2026-10,
                    //  textos#0 y #1).
                    const char*   nombres[4] = { "ATAQUE|x", "CAIDA|x", "INICIO|paso", "PAN" };
                    for (int i = 0; i < 4; ++i)
                    {
                        //  Lo que queda dividido por lo que queda, y no el ancho
                        //  entre cuatro: en arabe takeStart muerde por el otro
                        //  lado y repartir por el total deja la ultima celda
                        //  fuera por el redondeo.
                        const int ancho = banda.getWidth() / (4 - i);
                        seqLabelBands.add ({ Lang::takeStart (banda, ancho), juce::String (nombres[i]), 1, 1 });
                        auto celda = Lang::takeStart (row, row.getWidth() / (4 - i))
                                         .reduced (Metrics::aireTapa, 0);
                        //  El mando primero y el numero con lo que quede, que es
                        //  la misma cuenta que ya hacen GOLPE y REPETIR: un
                        //  giratorio por debajo de Metrics::chip no se agarra, y
                        //  donde no quepan los dos el numero se va - dice OFF o
                        //  los milisegundos, y las dos cosas caben en el rotulo.
                        //
                        //  Y LA CASILLA PIDE LO QUE ESCRIBE, que aqui es una
                        //  PALABRA: «مغلق» mide 27.8 px con la fuente con la que
                        //  se dibuja y una Label se cobra diez de borde, asi que
                        //  con el suelo de 34 a mano tenia 25 utiles para 27.8.
                        //  Cuatro corridas en 412x915/ar que el banco no veia
                        //  por medir con otra fuente. Los cuatro pixeles salen
                        //  del dial: 311 px para cuatro bloqueos no dan para
                        //  dial de cuarenta Y palabra arabe, y entre un dial de
                        //  36 y un bloqueo cuyo valor no se lee no hay duda.
                        const int minCaja = (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                                (ZatiColours::textoFont (Metrics::fValue, true), T ("off")))
                                          + ZatiLookAndFeel::kRotuloMargen;
                        const int paraNum = celda.getWidth() - Metrics::hit;
                        cuatro[i]->setTextBoxStyle (celda.getWidth() - minCaja >= Metrics::chip
                                                        ? juce::Slider::TextBoxRight
                                                        : juce::Slider::NoTextBox,
                                                    false, juce::jmax (minCaja, paraNum), Metrics::readout);
                        cuatro[i]->setBounds (celda);
                        cuatro[i]->setVisible (true);
                    }
                }
            }

            //  Y las que no se colocan, sin sitio: un componente invisible que
            //  conserva sus limites sigue estando ahi para todo lo que mida
            //  geometria. Es el fallo de las tapas de banco, otra vez.
            {
                juce::Slider* tiraMandos[4] = { &noteSlider, &velSlider, &rollSlider, &lockSlider };
                const int puestos = juce::jmin (2, tiraFilas) * 2;
                for (int i = puestos; i < 4; ++i)
                {
                    tiraMandos[i]->setVisible (false);
                    tiraMandos[i]->setBounds ({});
                }
                //  Y los cuatro bloqueos, que van juntos o no van: un
                //  componente invisible que conserva sus limites sigue estando
                //  ahi para todo lo que mida geometria - es el fallo de las
                //  tapas de banco, contado por tercera vez.
                if (tiraFilas < 3)
                    for (auto* sl : { &atkPasoSlider, &relPasoSlider, &iniPasoSlider, &panPasoSlider })
                    {
                        sl->setVisible (false);
                        sl->setBounds ({});
                    }
            }

            //  LA BARRA, DEBAJO DE LA REJILLA y encima de la tira: es lo que
            //  desplaza la ventana, asi que va pegada a lo que desplaza. Se
            //  aparta del fondo DESPUES de la tira, que es la que se decidio
            //  arriba con `costeBarra` dentro.
            //  Y LA REJILLA NO ES UN GRUPO: se le devuelve la sangria. De pie
            //  `inner` es `col`, que se metio para los paneles y nadie la sacaba:
            //  dieciseis pixeles menos de casilla que en la pagina del PIANO.
            if (! wideFace) inner.expand (Metrics::panelSangria, 0);
            seqBarra.setVisible (seqHayBarra);
            if (seqHayBarra)
            {
                seqBarra.setBounds (inner.removeFromBottom (Metrics::hit));
                inner.removeFromBottom (Metrics::xs);
            }
            else
            {
                //  Apagar Y vaciar los limites, las dos cosas.
                seqBarra.setBounds ({});
            }

            //  LA TIRA DE ACCIONES DE LA BANDA, JUSTO ENCIMA DE LA REJILLA.
            //
            //  Encima y no debajo: debajo ya estan la barra de la ventana y la
            //  tira del paso, y meterla ahi la dejaria cuarta en una pila que
            //  en un telefono llega a tres filas. Y sobre todo, es lo que se
            //  hace CON lo que acabas de marcar, asi que sale donde miras - la
            //  misma razon por la que la del piano se separo de la fila de
            //  herramientas.
            //
            //  Las cuatro solo con banda puesta y PEGAR ademas con
            //  portapapeles: un control que no puede hacer nada no es
            //  informacion, es ruido. Y las que no se colocan se APAGAN Y SE
            //  QUEDAN SIN SITIO, que son las dos cosas: un componente invisible
            //  que conserva sus limites sigue estando ahi para todo lo que mida
            //  geometria.
            {
                const bool haySel = seqSel.activa();
                const bool hayPeg = ! seqPortapapeles.empty();
                juce::TextButton* pbSel[4] = { &seqCopiaBtn, &seqCorteSelBtn,
                                               &seqPegaBtn,  &seqBorraSelBtn };
                const bool vive[4] = { haySel, haySel, haySel && hayPeg, haySel };
                for (int i = 0; i < 4; ++i)
                {
                    pbSel[i]->setVisible (vive[i]);
                    if (! vive[i]) pbSel[i]->setBounds ({});
                }

                if (haySel)
                {
                    //  GIRADO LA TIRA SE VA A LA COLUMNA, y es la misma salida
                    //  que ya tomo la del piano: apaisado no hay fila de pie
                    //  que gastar y la rejilla esta al lado de los mandos, asi
                    //  que 48 px sobre ella salen enteros de lo unico que
                    //  escasea girado. Medido en 915x412 con la banda puesta:
                    //  sobre la rejilla la celda de paso caia de 12.6 a 9.6 px
                    //  -por debajo del suelo de 12-; en la columna sube a 15.4,
                    //  porque quien se cae es la fila de BANCO, que ya es
                    //  prescindible aqui por escrito.
                    //
                    //  SIN METER MAS SANGRIA. De pie `col` ES `inner` y ya se
                    //  metio la sangria del panel arriba, asi que meterla otra
                    //  vez dejaria la tira un escalon por dentro de la rejilla
                    //  que encabeza; girado, `col` es la columna y viene metida
                    //  por la misma linea. La tira mide lo que mide lo que
                    //  tiene al lado, en las dos orientaciones.
                    //  Y SI LA COLUMNA NO DA PARA UN DEDO, LA TIRA VUELVE
                    //  SOBRE LA REJILLA.
                    //
                    //  Girado la columna puede quedarse sin nada que soltar:
                    //  en 640x360 BANCO y PADS ya se caen ellas solas, asi que
                    //  al llegar aqui a `col` le quedaban CATORCE pixeles y
                    //  `removeFromTop` los reparte sin quejarse - medido, las
                    //  cuatro tapas salian de 29x14, 39x14, 31x14 y 33x14. Un
                    //  control de catorce pixeles no esta apretado, no existe.
                    //  Entre una tapa que no se puede tocar y una celda de
                    //  paso mas baja no hay duda, que es la misma eleccion que
                    //  ya hizo la fila de BANCO: el tope que se supera en
                    //  silencio no protege, esconde.
                    auto& donde = (wideFace && col.getHeight() >= Metrics::hit + Metrics::sm)
                                    ? col : inner;
                    auto acc = donde.removeFromTop (Metrics::hit);
                    donde.removeFromTop (Metrics::sm);

                    juce::TextButton* pbAcc[4];
                    int na = 0;
                    pbAcc[na++] = &seqCopiaBtn;
                    pbAcc[na++] = &seqCorteSelBtn;
                    if (hayPeg) pbAcc[na++] = &seqPegaBtn;
                    pbAcc[na++] = &seqBorraSelBtn;
                    layoutModuleBar (acc, pbAcc, 0, na);
                }
            }

            stepGrid.encajaPasos (seqHayBarra ? 0 : patLen);
            stepGrid.setBounds (inner);
        }
        else
        {
            //  Las tres del patron vuelven, que PASOS las apaga al salir - y
            //  las dos de COPIAR/PEGAR tambien, que alli su fila es
            //  prescindible y puede haberlas dejado apagadas.
            for (auto* b : { &patLeftBtn, &patRightBtn, &patDoubleBtn,
                             &copyPatBtn, &pastePatBtn, &copyRowBtn, &pasteRowBtn,
                             &seqSelBtn })
                b->setVisible (true);

            //  The foot line first, so no column can lay a control over it.
            //  Y solo si la cuenta de la altura lo reservo: colocar lo que no
            //  se pidio es exactamente como la ULTIMA fila de la columna se
            //  queda sin sitio, que es lo que ya costo un mando de 393x0.
            if (seqPieAqui)
            {
                seqFootArea = inner.removeFromBottom (kSeqFootH);
                inner.removeFromBottom (Metrics::sm);
            }
            else
                seqFootArea = {};

            //  Two columns rotated, one stacked upright - the same four groups
            //  either way, so the card never has to be taller than it is wide.
            auto colA = pasoDosCol ? inner.removeFromLeft ((inner.getWidth() - Metrics::gap) / 2) : inner;
            auto colB = pasoDosCol ? inner.withTrimmedLeft (Metrics::gap) : juce::Rectangle<int>();
            //  Y LAS DOS COLUMNAS SE METEN LA SANGRIA DEL PANEL. Esta pagina es
            //  entera grupos -cada banda de rotulo con su fila debajo- y el
            //  panel se pinta `panelAireX` por fuera de cada uno, asi que sin
            //  meter la columna el color nace pegado al mando y ademas se sale
            //  del margen de la tarjeta: medido, FILO 160 en las nueve
            //  pantallas. Ver Metrics::panelSangria.
            colA.reduce (Metrics::panelSangria, 0);
            colB.reduce (Metrics::panelSangria, 0);
            auto& second = pasoDosCol ? colB : colA;

            if (seqCadenaAqui)
            {
                nameBand (colA, "CADENA");
                const int idxCadena = seqLabelBands.size() - 1;
                {
                    //  Y EN DOS FILAS DE CUATRO DONDE OCHO NO CABEN A DEDO, la
                    //  misma cuenta que la paleta de CANCION y el selector del
                    //  rack: ocho por cuarenta son 320 px y la columna de un
                    //  movil estrecho mide 217, asi que a cada tapa le tocaban
                    //  24. No hay reparto que arregle eso; hay que doblar.
                    //  Con el aire de la tapa dentro: se reducen dos por lado.
                    const int porFila = (colA.getWidth() / kNumPatterns - 4 >= Metrics::hit) ? kNumPatterns : 4;
                    //  Y EL PANEL ABARCA LAS FILAS Y EL QUITAR CADENA, como el de
                    //  PATRON: con `filas` en uno se pintaba detras de 1-4 y la
                    //  fila 5-8 y QUITAR CADENA quedaban fuera de su propio
                    //  grupo (foto 393x851). Entre fila y fila va halfGap y antes
                    //  del QUITAR, xs: los dos miden 4, la cuenta del panel.
                    static_assert (Metrics::xs == Metrics::halfGap, "el panel de CADENA cuenta halfGap entre filas");
                    if (juce::isPositiveAndBelow (idxCadena, seqLabelBands.size()))
                        seqLabelBands.getReference (idxCadena).filas = (kNumPatterns + porFila - 1) / porFila + 1;
                    for (int f = 0; f * porFila < kNumPatterns; ++f)
                    {
                        auto row = colA.removeFromTop (Metrics::hit);
                        const int pw = row.getWidth() / porFila;
                        for (int c2 = 0; c2 < porFila; ++c2)
                        {
                            const int i2 = f * porFila + c2;
                            //  Aire SOLO a los lados: la fila mide Metrics::hit
                            //  -el minimo- y quitarle dos por arriba y dos por
                            //  abajo dejaba las ocho tapas en 36.
                            patternButtons[i2]->setBounds ((c2 < porFila - 1 ? row.removeFromLeft (pw) : row)
                                                               .reduced (Metrics::aireTapa, 0));
                            patternButtons[i2]->setVisible (true);
                        }
                        if ((f + 1) * porFila < kNumPatterns) colA.removeFromTop (Metrics::halfGap);
                    }
                    colA.removeFromTop (Metrics::xs);
                }

                //  QUITAR CADENA es de la CADENA y no del paso: compartia
                //  renglon con NOTA porque los dos cabian en una linea, y eso
                //  costo que la pagina entera pareciera "el paso". Ahora va con
                //  su grupo, que es lo que es, y NOTA solo aparece si la tira de
                //  la rejilla no se la ha llevado.
                chainClearButton.setBounds (colA.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0));
                chainClearButton.setVisible (true);
                colA.removeFromTop (Metrics::sm);
            }
            else
            {
                //  Y con los limites vaciados, no solo apagadas: un componente
                //  invisible que conserva sus coordenadas sigue estando ahi para
                //  todo lo que mida geometria. Es el fallo de las tapas de banco.
                for (int i2 = 0; i2 < kNumPatterns; ++i2)
                {
                    patternButtons[i2]->setVisible (false);
                    patternButtons[i2]->setBounds ({});
                }
                chainClearButton.setVisible (false);
                chainClearButton.setBounds ({});
            }

            if (pasoAqui && tiraFilas == 0)
            {
                nameBand (colA, "NOTA DEL PASO");
                auto row = colA.removeFromTop (Metrics::hit);
                noteSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                            juce::jmax (40, row.getWidth() - 2 * Metrics::gap - 2 * Metrics::stepKey),
                                            Metrics::readout);
                noteSlider.setBounds (row.reduced (Metrics::aireTapa, 0));
                noteSlider.setVisible (true);
                colA.removeFromTop (Metrics::sm);
            }

            //  EL PATRON ENTERO: desplazarlo y doblarlo. Ver patLeftBtn - van
            //  aqui y no en PASOS porque alli la fila saldria entera de la
            //  rejilla, que ya esta en su suelo de 12 px por carril en las dos
            //  pantallas mas estrechas.
            //
            //  Las dos flechas son cuadradas y DOBLAR se queda con el resto:
            //  una flecha no tiene texto que ensanchar, y repartir a tercios
            //  daba dos tapas enormes con un simbolo diminuto dentro.
            nameBand (colA, "PATRON");
            const int idxPatron = seqLabelBands.size() - 1;
            {
                //  Repartidas POR EL TEXTO QUE LLEVAN, con la misma barra que
                //  usan los modulos: a tercios, ADELANTE se cortaba en ingles
                //  y en arabe mientras ATRAS dejaba media tapa vacia.
                //  CINCO, no tres: COPIAR y PEGAR el banco tambien actuan
                //  sobre el patron entero, y en la pagina de la rejilla su
                //  fila es prescindible - se cae cuando la celda de paso
                //  bajaria del suelo -. Una funcion que solo vive en una fila
                //  prescindible es una funcion que en las pantallas estrechas
                //  no existe.
                //
                //  Y sobre todo: aqui se les da SITIO. Ponerlas visibles en
                //  esta pagina sin colocarlas las dejaba con las coordenadas
                //  de PASOS, encima de la fila CADENA - ocho solapes, uno por
                //  cada tapa de patron, que es el fallo que trajo esta ronda.
                //  SEIS desde que HUMANIZAR vive aqui. Y la lista tiene que
                //  ser LA MISMA que la que decidio la altura unas lineas mas
                //  arriba: la primera version dejo esta en cinco y la de la
                //  altura en seis, asi que HUMANIZAR no se colocaba nunca y se
                //  quedaba en 0x0 - existente, invisible e imposible de tocar.
                //  NUEVE desde que la banda de la rejilla tiene su SEL: es de
                //  la familia de COPIAR FILA y PEGAR FILA -las tres se llevan
                //  trozos del patron de un sitio a otro- y lo que anade es
                //  poder decir CUAL trozo.
                juce::TextButton* pb[9] = { &patLeftBtn, &patRightBtn, &patDoubleBtn,
                                            &seqHumanBtn, &copyPatBtn, &pastePatBtn,
                                            &copyRowBtn, &pasteRowBtn, &seqSelBtn };
                //  La MISMA pregunta que decidio la altura, con el mismo ancho.
                const int nFilas = moduleBarFits (colA.getWidth(), pb, 9) ? 1
                                 : (moduleBarFits (colA.getWidth(), pb, 5)
                                    && moduleBarFits (colA.getWidth(), pb + 5, 4)) ? 2 : 3;
                //  Y el panel del grupo tiene que saberlo: sin esto se pintaba
                //  detras de la primera fila y las de abajo quedaban fuera de
                //  su propio grupo.
                if (juce::isPositiveAndBelow (idxPatron, seqLabelBands.size()))
                    seqLabelBands.getReference (idxPatron).filas = nFilas;

                if (nFilas == 1)
                {
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb, 0, 9);
                }
                else if (nFilas == 2)
                {
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb, 0, 5);
                    colA.removeFromTop (Metrics::xs);
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb + 5, 0, 4);
                }
                else
                {
                    //  Tres, tres y tres: con nueve el reparto sale justo, que
                    //  es lo que antes no pasaba -eran 3+3+2 con la ultima fila
                    //  a medias-.
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb, 0, 3);
                    colA.removeFromTop (Metrics::xs);
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb + 3, 0, 3);
                    colA.removeFromTop (Metrics::xs);
                    layoutModuleBar (colA.removeFromTop (Metrics::hit), pb + 6, 0, 3);
                }
                colA.removeFromTop (Metrics::sm);
            }

            //  What the step DOES: how hard, and how many times.
            //
            //  Y SOLO LO QUE LA TIRA NO SE HAYA LLEVADO. Con la tira de dos
            //  filas aqui no queda nada del paso; con la de una, GOLPE ya esta
            //  arriba y aqui quedan REPETIR y CORTE. Repetir el mando en las
            //  dos paginas era el fallo, no la solucion.
            if (pasoAqui && tiraFilas < 2)
            {
                nameBand (second, tiraFilas == 0 ? "GOLPE" : "REPETIR");
                //  TRES celdas y no dos: el bloqueo del corte es del PASO, y
                //  este es el sitio donde vive todo lo que es del paso. Va
                //  aqui y no en una banda propia porque una banda cuesta 65 px
                //  y esta pagina ya se pasa del tope en la pantalla mas
                //  estrecha - una funcion que solo cabe en pantallas grandes
                //  no existe en las pequenas.
                auto row = second.removeFromTop (Metrics::hit);
                if (tiraFilas == 0)
                {
                    velSlider.setBounds (Lang::takeStart (row, row.getWidth() * 5 / 12).reduced (Metrics::aireTapa, 0));
                    velSlider.setVisible (true);
                }
                auto rollCell = Lang::takeStart (row, tiraFilas == 0 ? row.getWidth() * 4 / 12
                                                                     : row.getWidth() / 2).reduced (Metrics::aireTapa, 0);
                //  Las dos teclas primero y el numero con lo que quede; y si
                //  no queda, el numero se va. Medido en 280x653 con la celda
                //  repartida a tres: las teclas se llevaban 80 de 75 px y el
                //  numero quedaba en DOS - "1" pedia 8. Un numero de dos
                //  pixeles no es un numero apretado, es una raya.
                const int paraNum = rollCell.getWidth() - Metrics::gap - 2 * Metrics::stepKey;
                rollSlider.setTextBoxStyle (paraNum >= 30 ? juce::Slider::TextBoxLeft
                                                          : juce::Slider::NoTextBox,
                                            false, juce::jmax (30, paraNum), Metrics::readout);
                rollSlider.setBounds (rollCell);
                lockSlider.setBounds (row.reduced (Metrics::aireTapa, 0));
                rollSlider.setVisible (true);
                lockSlider.setVisible (true);
                second.removeFromTop (Metrics::sm);
            }

            //  Y las que la tira SI se llevo, sin sitio aqui: un componente
            //  invisible que conserva sus limites sigue estando ahi para todo
            //  lo que mida geometria. Ver las tapas de banco.
            {
                juce::Slider* delPaso[4] = { &noteSlider, &velSlider, &rollSlider, &lockSlider };
                //  Se apagan las que se llevo la TIRA - las primeras - y las
                //  cuatro cuando no hay paso tocado. Al reves, que fue el
                //  primer intento, apagaba justo las que se acababan de
                //  colocar aqui.
                const int hasta = pasoAqui ? juce::jmin (2, tiraFilas) * 2 : 4;
                for (int i = 0; i < hasta; ++i)
                {
                    delPaso[i]->setVisible (false);
                    delPaso[i]->setBounds ({});
                }
            }

            //  Y LOS CUATRO BLOQUEOS, cuando la tira no llego a la tercera
            //  fila. Misma regla que REPETIR y CORTE: lo que la tira no se
            //  lleva vive aqui, y cada mando aparece en UN sitio en cada
            //  pantalla. Sin esto los cuatro solo existirian donde caben tres
            //  filas, o sea en ninguna pantalla estrecha - "una funcion que
            //  solo cabe en pantallas grandes no existe en las pequenas".
            if (seqLocksAqui)
            {
                //  Y CADA UNO CON SU NOMBRE, como en la tira: con «BLOQUEOS»
                //  encima eran cuatro diales iguales sin decir cual es cual
                //  (secuenciador#20).
                {
                    static constexpr const char* nombres[4] = { "ATAQUE|x", "CAIDA|x", "INICIO|paso", "PAN" };
                    auto banda = second.removeFromTop (nameH);
                    for (int i = 0; i < 4; ++i)
                        seqLabelBands.add ({ Lang::takeStart (banda, banda.getWidth() / (4 - i)), juce::String (nombres[i]), 1, 1 });
                }
                auto row = second.removeFromTop (Metrics::hit);
                juce::Slider* cuatro[4] = { &atkPasoSlider, &relPasoSlider,
                                            &iniPasoSlider, &panPasoSlider };
                for (int i = 0; i < 4; ++i)
                {
                    auto celda = Lang::takeStart (row, row.getWidth() / (4 - i))
                                     .reduced (Metrics::aireTapa, 0);
                    //  Y LA CASILLA PIDE LO QUE ESCRIBE, que aqui es una
                    //  PALABRA y no una cifra: el extremo de abajo dice «off»,
                    //  y «مغلق» mide 27.8 px con la fuente con la que se
                    //  dibuja. El suelo era 34 a mano y una Label se cobra diez
                    //  de borde, asi que en 412x915 la casilla tenia 25 utiles
                    //  para 27.8 de palabra: cuatro corridas que el banco no
                    //  veia por medir con otra fuente.
                    //
                    //  Y los cuatro pixeles salen del DIAL y no del renglon,
                    //  que es la eleccion que hay: 311 px para cuatro bloqueos
                    //  no dan para dial de cuarenta Y palabra arabe, y entre un
                    //  dial de 36 y un bloqueo cuyo valor no se lee no hay duda
                    //  - el renglon sigue midiendo Metrics::hit de alto, que es
                    //  la mitad del dedo que cuesta fallar. Por debajo de
                    //  Metrics::chip de dial la casilla se cae entera, que es
                    //  lo que este bloque ya hacia.
                    const int minCaja = (int) std::ceil (juce::GlyphArrangement::getStringWidth
                                            (ZatiColours::textoFont (Metrics::fValue, true), T ("off")))
                                      + ZatiLookAndFeel::kRotuloMargen;
                    const int paraNum = celda.getWidth() - Metrics::hit;
                    cuatro[i]->setTextBoxStyle (celda.getWidth() - minCaja >= Metrics::chip
                                                    ? juce::Slider::TextBoxRight
                                                    : juce::Slider::NoTextBox,
                                                false, juce::jmax (minCaja, paraNum), Metrics::readout);
                    cuatro[i]->setBounds (celda);
                    cuatro[i]->setVisible (true);
                }
                second.removeFromTop (Metrics::sm);
            }
            else
            {
                for (auto* sl : { &atkPasoSlider, &relPasoSlider, &iniPasoSlider, &panPasoSlider })
                {
                    sl->setVisible (false);
                    sl->setBounds ({});
                }
            }

            nameBand (second, "SWING");
            swingSlider.setBounds (second.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0));
            second.removeFromTop (Metrics::sm);

            //  EUCLIDES, con el swing y la rejilla: los tres dicen COMO suena
            //  el patron entero, no que hay escrito en el.
            nameBand (second, "EUCLIDES");
            {
                auto cell = second.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0);
                euclidSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                              juce::jmax (40, cell.getWidth() - Metrics::gap - 2 * Metrics::stepKey),
                                              Metrics::readout);
                euclidSlider.setBounds (cell);
            }
            second.removeFromTop (Metrics::sm);

            nameBand (second, "REJILLA");
            {
                auto cell = second.removeFromTop (Metrics::hit).reduced (Metrics::aireTapa, 0);
                //  Las dos teclas primero, el numero con lo que quede: es la
                //  misma reserva que CHOKE y que GOLPE, y por la misma razon -
                //  sin ella JUCE apila el + sobre el - en cuanto la casilla se
                //  come el ancho, y quedan dos rendijas de 17 px.
                compasBtn.setBounds (Lang::takeEnd (cell, Metrics::hit + Metrics::sm));
                Lang::takeEnd (cell, Metrics::xs);
                gridSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false,
                                            juce::jmax (40, cell.getWidth() - Metrics::gap - 2 * Metrics::stepKey),
                                            Metrics::readout);
                gridSlider.setBounds (cell);
            }
        }
    }
}

void MainComponent::maquetaTour()
{
    //  EL MUELLE DEL TOUR, y va AL FINAL de resized() a proposito: su sitio
    //  depende de donde haya quedado el control que el paso senala, y eso solo
    //  se sabe cuando el resto ya se ha maquetado. Colocarlo antes seria
    //  colocarlo con las coordenadas de la vuelta anterior.
    {
        tourSheet.setBounds (getLocalBounds());
        tourFoco = tourObjetivo (tourPaso);
        //  guia#tumbada: lo que se senala puede estar mas abajo de lo que la ficha ensena -con el movil de lado,
        //  de la onda del pad asomaban catorce pixeles-. Debajo del velo nadie puede desplazarla: se desplaza sola.
        for (auto* c : getChildren())
            if (auto* f = dynamic_cast<Sheet*> (c);
                f != nullptr && f != &tourSheet && f->isVisible() && f->desplazable && ! tourFoco.isEmpty() && tourSheet.isVisible())
            {
                f->vista.setViewPosition (0, 0);
                tourFoco = tourObjetivo (tourPaso);
                const auto ve = f->getLocalArea (&f->vista, f->vista.getLocalBounds()) + f->getPosition();
                const int falta = tourFoco.getY() + juce::jmin (tourFoco.getHeight(), ve.getHeight() * 55 / 100) + Metrics::sm - ve.getBottom();
                if (falta <= 0 || ! ve.withHeight (juce::jmax (ve.getHeight(), 4000)).intersects (tourFoco)) continue;
                f->vista.setViewPosition (0, falta);
                tourFoco = tourObjetivo (tourPaso);
            }
        //  Ver UiAudit::tourPaso: que "este paso no señala nada" sea un numero.
        UiAudit::tourPaso  = tourPaso;
        //  Y ACOTADO A LA VENTANA. Un anillo solo puede marcar lo que se ve:
        //  el paso de INSTRUMENTOS senalaba la union de las tapas de las 24
        //  familias -337x596 desde y=420, o sea hasta y=1016 en una ventana de
        //  915- porque `instSheet` tambien se desplaza y su lista es mas alta
        //  que la tarjeta. El velo se dibuja con cuatro rectangulos alrededor
        //  del hueco, asi que un foco que se sale deja el borde de abajo sin
        //  pintar y el anillo cortado por el filo de la pantalla.
        tourFoco = tourFoco.getIntersection (getLocalBounds());
        //  Y A LO QUE SE VE DE UNA FICHA QUE SE DESPLAZA: la ventana entera no
        //  basta, la lista de EXTRAS sigue mas alla del borde de su tarjeta y el
        //  paso 15 marcaba fuera de ella (feria, J3).
        auto seVe = getLocalBounds();
        for (auto* c : getChildren())
            if (auto* f = dynamic_cast<Sheet*> (c);
                f != nullptr && f != &tourSheet && f->isVisible() && f->desplazable
                && f->sheetBounds.intersects (tourFoco))
            {
                seVe     = seVe.getIntersection (f->getLocalArea (&f->vista, f->vista.getLocalBounds()) + f->getPosition());
                tourFoco = tourFoco.getIntersection (seVe);
            }
        UiAudit::tourObj   = tourFoco;
        UiAudit::tourFocoW = tourFoco.getWidth();
        UiAudit::tourFocoH = tourFoco.getHeight();
        //  Y DONDE quedo. Ver UiAudit::tourFocoX: el tamano solo no ve un
        //  rectangulo bien medido y mal colocado.
        UiAudit::tourFocoX = tourFoco.getX();
        UiAudit::tourFocoY = tourFoco.getY();
        //  Y lo que dicen las dos salidas: en el paso de la PUERTA la de
        //  avanzar dice VER MAS y la tercera deja de decir SALTAR y cierra.
        UiAudit::tourSig     = tourNextBtn.getButtonText().toStdString();
        UiAudit::tourTercera = tourSkipBtn.getButtonText().toStdString();
        //  Y en que pagina quedo la mesa, que es lo unico que separa «el
        //  paso 11 abre la mesa» de «la abre donde lo explica».
        UiAudit::tourMixPag  = (mixPage == mixPageCanales ? 1 : 0);

        //  guia#aire: la tarjeta flota a md del filo; su alto es el de SU parrafo.
        const int anchoTexto = safeArea().reduced (Metrics::md).getWidth() - 2 * Metrics::margenFichaX;
        tourLetraBase = false;
        int altoTarjeta = Ficha::marco + Metrics::bandaTitulo + Metrics::sm + tourBodyHeight (anchoTexto);

        //  EN LA MITAD CONTRARIA A LA DEL OBJETIVO. Es lo unico que garantiza
        //  que el texto no tape lo que se esta senalando sin tener que negociar
        //  posiciones - que es donde el proyecto anterior se dejo dos redisenos.
        //  Y DENTRO DEL AREA SEGURA, no de la ventana. El velo si cubre la
        //  ventana entera -es lo que oscurece la maquina- pero la tarjeta lleva
        //  texto, y arriba del todo estan la hora y la senal: en un movil con
        //  barra de estado el titulo del paso salia DEBAJO del reloj, ilegible
        //  y pareciendo un fallo de pintado. Abajo es lo mismo con la barra de
        //  gestos. La cara ya se maqueta asi desde el principio; el muelle se
        //  escribio con getLocalBounds y se quedo fuera de esa regla.
        //  guia#aire: abajo solo sm, que la fila de RACK de la mesa llega hasta ahi (tour.py).
        auto ventana = safeArea().reduced (Metrics::md).withBottom (safeArea().getBottom() - Metrics::sm);
        const int centro = ventana.getCentreY();
        //  Y ACOTADO A LA MITAD LARGA DE LA VENTANA. El alto sale de medir el
        //  parrafo mas largo, que es lo correcto, pero medir no es lo mismo que
        //  caber: con la letra a catorce y un idioma que escriba mas, un muelle
        //  sin tope taparia la maquina que esta senalando - y el paso entero
        //  consiste en que se vea.
        const int tope = ventana.getHeight() * 55 / 100;
        const bool tumbada = ventana.getHeight() < 480;

        //  LA BOTONERA SIEMPRE ABAJO, Y SOLO SE MUEVE LA TARJETA. Iba dentro
        //  del muelle, asi que saltaba con el: SIGUIENTE estaba en y=799 en
        //  un paso y en y=170 en el siguiente, y dos toques seguidos en el
        //  mismo punto no hacian nada -o cerraban la guia, en el paso en que
        //  ese sitio pasaba a ser EMPEZAR- (feria, J3). Una tapa que se pulsa
        //  veinticuatro veces seguidas tiene que estar veinticuatro veces en
        //  el mismo sitio, y abajo es donde llega el pulgar.
        tourBotonera = ventana.removeFromBottom (Metrics::hit + 2 * Metrics::sm);
        const bool objetivoArriba = tourFoco.isEmpty() || tourFoco.getCentreY() < centro;
        //  accesibilidad#26: si la letra grande no cabe en el muelle, el parrafo vuelve a la normal.
        if (altoTarjeta > tope - (objetivoArriba ? tourBotonera.getHeight() : 0) && ZatiColours::escalaTexto.load() > 1.0f)
        {
            tourLetraBase = true;
            altoTarjeta = Ficha::marco + Metrics::bandaTitulo + Metrics::sm + tourBodyHeight (anchoTexto);
        }
        if (objetivoArriba)
            //  Tarjeta y botonera pegadas: un solo panel; el aire de abajo lo pone la botonera.
            tourDock = ventana.removeFromBottom (juce::jmin (altoTarjeta - Metrics::sm,
                                                             tope - tourBotonera.getHeight()))
                              .getUnion (tourBotonera);
        else if (tumbada && tourFoco.getBottom() - tourBotonera.getY() > (tourFoco.getHeight() < 3 * Metrics::hit ? Metrics::sm : tourFoco.getHeight() / 3))
        {
            //  guia#tumbada: con el movil de lado la botonera de abajo tapaba justo lo que se senala (EFECTOS,
            //  TEMPO, INSTRUMENTOS). Ahi sube con la tarjeta: es el unico caso en que cambia de sitio.
            tourDock = ventana.removeFromTop (altoTarjeta - Metrics::sm + tourBotonera.getHeight());
            tourBotonera = tourDock.withTop (tourDock.getBottom() - tourBotonera.getHeight());
        }
        else
            tourDock = ventana.removeFromTop (juce::jmin (altoTarjeta, tope));
        //  Y EL MUELLE TAMBIEN SE APUNTA. Es la unica tarjeta de la casa que
        //  no pasa por `sheetFromBottom`, asi que era la unica que no disparaba
        //  `UiAudit::tarjeta`: su recorte propio al 55 % era invisible para el
        //  banco -ni `TARJETA` ni `MARCO` ni `ANATOMIA` le aplicaban- desde el
        //  dia que existe. No lleva suelo abajo: no es una tarjeta centrada
        //  sobre la maquina sino un muelle pegado a un borde, asi que la regla
        //  ASOMA no es suya.
        const bool pegadas = tourDock.contains (tourBotonera);
        UiAudit::tarjeta (altoTarjeta + (pegadas ? tourBotonera.getHeight() : 0), tope,
                          false, -1, 0, tourDock,
                          Metrics::margenFichaX, Metrics::margenFichaY,
                          (int) tourSheet.getProperties()["capa"]);
        //  Y si aun asi se solapan -un objetivo que ocupa media pantalla-, manda
        //  el texto: sin leerlo el foco no explica nada.
        {
            //  MARCO: abajo el marco de ficha; el alto no crece para no tapar lo que se senala (paso 15, RACK).
            auto row = tourBotonera.reduced (Metrics::margenFichaX, 0)
                                   .withTrimmedTop (2 * Metrics::sm - Metrics::margenFichaY)
                                   .withTrimmedBottom (Metrics::margenFichaY);
            juce::TextButton* tb[3] = { &tourSkipBtn, &tourBackBtn, &tourNextBtn };
            layoutModuleBar (row, tb, 0, 3);
            //  FILA: sin SALTAR su hueco queda a proposito (showTour); la fila de las dos que quedan empieza tras el.
            if (! tourSkipBtn.isVisible() && ! UiAudit::filas.empty())
            {
                UiAudit::filas.pop_back();
                UiAudit::fila (Lang::isRightToLeft (Lang::current()) ? row.withRight (tourBackBtn.getRight())
                                  : row.withLeft (tourBackBtn.getX()),
                               tourBackBtn.getBounds().getUnion (tourNextBtn.getBounds()));
            }
        }
        auto inner = tourDock.reduced (Metrics::margenFichaX, Metrics::margenFichaY);
        inner.removeFromTop (Metrics::bandaTitulo + Metrics::sm);      // pintado: titulo y puntos
        tourBodyArea = inner.withHeight (tourBodyHeight (anchoTexto)).getIntersection (tourDock);
        //  guia#anillo: el hueco con xs de aire alrededor de lo que senala, y nunca debajo de la tarjeta.
        if (! tourFoco.isEmpty())
        {
            //  El anillo se dibuja dos por fuera: a menos de xs del filo de la ventana no se ve entero.
            auto libre = getLocalBounds().reduced (Metrics::xs);
            for (auto r : { tourDock, tourBotonera })
                if (! r.isEmpty())
                {
                    if (r.getCentreY() > tourFoco.getCentreY()) libre.setBottom (juce::jmin (libre.getBottom(), r.getY() - Metrics::xs));
                    else                                         libre.setTop (juce::jmax (libre.getY(), r.getBottom() + Metrics::xs));
                }
            //  LO SENALADO NO SE RECORTA NUNCA: dos zonas de dedo que se pisan un pixel bastaban para que el
            //  corte de abajo dejara el paso 19 en una tira de 8 px encima de MASTER. Cede solo el aire.
            const auto entero = tourFoco;
            auto objetivo = tourFoco.getIntersection (libre);
            //  ...y nunca mas pequeno que un dedo: rodea la tapa pintada, que mide menos que su zona.
            const auto aire = [] (int lado) { return juce::jmax (Metrics::xs, (Metrics::hit - lado + 1) / 2); };
            tourFoco = tourFoco.expanded (aire (tourFoco.getWidth()), aire (tourFoco.getHeight())).getIntersection (libre);
            //  guia#corte: el filo no parte una tapa; la que cae casi entera dentro entra, la otra sale.
            //  Lo que tapa una ficha de capa mayor no se ve, asi que no cuenta.
            std::vector<std::pair<juce::Rectangle<int>, int>> fichas;
            for (auto* c : getChildren())
                if (auto* f = dynamic_cast<Sheet*> (c); f != nullptr && f != &tourSheet && f->isVisible())
                    fichas.push_back ({ f->sheetBounds + f->getPosition(), (int) f->getProperties()["capa"] });
            std::vector<juce::Rectangle<int>> tapas;
            std::function<void (juce::Component&, int)> junta = [&] (juce::Component& c, int capa)
            {
                for (auto* h : c.getChildren())
                {
                    if (! h->isVisible() || h == &tourSheet) continue;
                    const int k = h->getProperties().contains ("capa") ? (int) h->getProperties()["capa"] : capa;
                    if (dynamic_cast<juce::Button*> (h) != nullptr || dynamic_cast<juce::Slider*> (h) != nullptr)
                    {
                        const auto r = tapaPintada (*h);
                        if (h->isEnabled() && std::none_of (fichas.begin(), fichas.end(), [&] (const auto& f)
                                { return f.second > k && f.first.contains (r.getCentre()); }))
                            tapas.push_back (r);
                    }
                    else
                        junta (*h, k);
                }
            };
            junta (*this, 0);
            //  Y los rotulos de familia de INSTRUMENTOS, que van pintados: «TECLAS» salia partido por el filo.
            if (tourPaso == 14 && ! instBtns.isEmpty() && instBtns[0]->getParentComponent() != nullptr)
                for (const auto& r : instCatArea)
                    if (! r.isEmpty()) tapas.push_back (getLocalArea (instBtns[0]->getParentComponent(), r));
            //  Y SI LO TAPA LA TARJETA -o lo corta el borde de una lista que se desplaza-, acaba en la ultima fila que se
            //  ve entera y no a media tapa.
            const auto limpio = libre.getIntersection (seVe);
            for (const auto& t : tapas)
                if (t.intersects (objetivo) && (entero.contains (t) || ! seVe.contains (t)) && ! limpio.contains (t))
                {
                    if (t.getBottom() > limpio.getBottom() && t.getY() > objetivo.getY())    objetivo.setBottom (t.getY());
                    else if (t.getY() < limpio.getY() && t.getBottom() < objetivo.getBottom()) objetivo.setTop (t.getBottom());
                }
            for (int vuelta = 0; vuelta < 8 && ! tourFoco.isEmpty(); ++vuelta)
            {
                bool cambio = false;
                for (const auto& t : tapas)
                {
                    if (t.isEmpty() || ! t.intersects (tourFoco) || tourFoco.contains (t) || t.contains (tourFoco)) continue;
                    const auto dentro = t.getIntersection (tourFoco);
                    const auto conAire = t.expanded (Metrics::xs).getIntersection (getLocalBounds());
                    if (vuelta < 4 && libre.contains (conAire) && seVe.contains (t)
                        && (juce::int64) dentro.getWidth() * dentro.getHeight() * 2 > (juce::int64) t.getWidth() * t.getHeight())
                        tourFoco = tourFoco.getUnion (conAire);
                    else if (t.getY() < tourFoco.getY())               tourFoco.setTop (juce::jmin (t.getBottom(), objetivo.getY()));
                    else if (t.getBottom() > tourFoco.getBottom())     tourFoco.setBottom (juce::jmax (t.getY(), objetivo.getBottom()));
                    else if (t.getX() < tourFoco.getX())               tourFoco.setLeft (juce::jmin (t.getRight(), objetivo.getX()));
                    else                                               tourFoco.setRight (juce::jmax (t.getX(), objetivo.getRight()));
                    cambio = true;
                }
                if (! cambio) break;
            }
            if (tourFoco.getWidth() <= 0 || tourFoco.getHeight() <= 0) tourFoco = {};
            UiAudit::tourFocoX = tourFoco.getX();  UiAudit::tourFocoY = tourFoco.getY();
            UiAudit::tourFocoW = tourFoco.getWidth(); UiAudit::tourFocoH = tourFoco.getHeight();
        }
        UiAudit::tourDockR   = tourDock;
        UiAudit::tourBarR    = tourBotonera;
        UiAudit::tourBtnR    = tourNextBtn.getBounds();
        UiAudit::tourTituloR = tourDock.reduced (Metrics::margenFichaX, Metrics::margenFichaY)
                                       .withHeight (Metrics::bandaTitulo);
        //  Y DONDE QUEDO SIGUIENTE, que es lo que esta regla mide: el mismo
        //  rectangulo en los veinticuatro pasos. Y si al pulsarla se cierra
        //  la guia, que solo puede pasar en el ultimo.
        UiAudit::tourPuesto    = tourSheet.isVisible() ? 1 : 0;
        UiAudit::tourSigCierra = tourSigCierra() ? 1 : 0;
    }
}
