#include "MainComponentInterno.h"

// ==========================================================================
//  LO QUE SE DIBUJA.
//
//  El fondo de la cara y el contenido de cada ficha. Es la otra mitad de la
//  pregunta que contesta el maquetado y no la misma: `resized()` dice DONDE va
//  cada cosa y esto dice COMO se ve, y ninguna llama a la otra.
//
//  Y aqui viven los rotulos que se PINTAN y no son componentes -media pantalla
//  de esta app-, que es por lo que hicieron falta `UiAudit::rotulo` y
//  `antesDe`: las reglas del banco recorren el arbol de COMPONENTES y un
//  titulo dibujado no esta en el.
// ==========================================================================

void MainComponent::paint (juce::Graphics& g)
{
    //  LA OTRA MITAD DE LO QUE CUESTA UN CUADRO. `pintaCuadro` alimenta y
    //  marca; quien PINTA es esto, y las dos corren en el hilo de mensajes.
    //  Medir solo la primera diria que un fotograma cuesta cero, que es
    //  exactamente el numero con el que la defensa del vblank no saltaria
    //  jamas. Con RAII porque esta funcion tiene salidas por varios sitios.
    struct Cronometro
    {
        double& donde;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        ~Cronometro() { donde += juce::Time::getMillisecondCounterHiRes() - t0; }
    } cronometro { cuadroGastoMs };

    //  El contador del banco. Ver UiAudit::fondosPintados: esta funcion solo
    //  corre cuando hay que repintar ventana entera, asi que contarla aqui
    //  cuenta fotogramas completos sin instrumentar nada mas.
    ++UiAudit::fondosPintados;
    {
        const auto c = g.getClipBounds();
        const auto caja = (long long) c.getWidth() * (long long) c.getHeight();
        UiAudit::pixelesPintados += UiAudit::areaRecorte >= 0 ? juce::jmin (UiAudit::areaRecorte, caja) : caja;
    }

    //  La cara es la capa 0, y se pinta antes que las fichas. Ver
    //  UiAudit::capaActual.
    UiAudit::capaActual = 0;
    UiAudit::origenPintado = { 0, 0 };
    UiAudit::costuras.clear();
    UiAudit::cunas.clear();
    UiAudit::vus.clear();
    UiAudit::vuRotulos.clear();

    auto full = getLocalBounds().toFloat();

    pintaFondo (g);

    //  pintar#pasadas: LO QUE NO TOCA EL RECORTE NI SE COMPONE. JUCE no dibuja
    //  fuera, pero el rotulo se media, la forma se rasterizaba y despues se
    //  tiraba; y con el cristal repintandose sesenta veces por segundo eso era
    //  la cabecera, las tres costuras y las dos placas en cada cuadro.
    const auto ve = [&g] (juce::Rectangle<int> r) { return g.clipRegionIntersects (r); };
    //  La banda de una costura, que sale de los dos filos y no del texto.
    const auto bandaDe = [] (int seamTop, int zoneTop)
    {
        const float y = (float) (seamTop + zoneTop) * 0.5f;
        return juce::Range<float> (y - 5.0f, y + 6.0f);
    };
    const auto veCostura = [this, &ve, &bandaDe] (int seamTop, int zoneTop)
    {
        const auto c = bandaDe (seamTop, zoneTop);
        return ve (juce::Rectangle<int> (0, (int) std::floor (c.getStart()) - 4, getWidth(), (int) std::ceil (c.getLength()) + 9));
    };

    //  1b. Structure. A white field with rows of caps on it is a list of
    //  buttons; an instrument has plates, seams and engraved lettering, and
    //  all three are drawn with lines rather than shaded. These cost no
    //  layout height at all - the seams live in gaps that already existed and
    //  the plate is drawn behind controls that were already positioned.
    auto rule = [&g] (float x1, float x2, float y, float alpha)
    {
        g.setColour (ZatiColours::ink.withAlpha (alpha));
        g.fillRect (x1, y, x2 - x1, 1.0f);
        g.setColour (ZatiColours::white.withAlpha (0.9f));      // the engraved highlight
        g.fillRect (x1, y + 1.0f, x2 - x1, 1.0f);
    };

    //  A label that rides its seam, the way silkscreen does on hardware: the
    //  line breaks for the word instead of running behind it.
    //
    //  Centred, with the rule coming in from BOTH edges to meet it. Hung off
    //  the left it read as a caption sitting on top of a line; brought to the
    //  middle with the line arriving from either side it reads as one piece of
    //  lettering that the seam was engraved around - which is what it is, and
    //  what the three of them together are supposed to say about the face.
    //  ...and centred in the seam, not hung from the top of the section below
    //  it. Placing the word a fixed six pixels over the zone put every bit of
    //  the seam's slack ABOVE the lettering and none under it, so the label
    //  read as glued to the plate beneath rather than as sitting in its own
    //  band. It takes the two edges of the gap and puts itself in the middle
    //  of them, so the air is the same above and below whatever the seam is
    //  worth on this screen.
    //  The rule runs the width of the ZONE the name belongs to, which is the
    //  whole face in portrait and one of the two columns when the window is
    //  wider than it is tall - a rule for the pads that crossed the screen and
    //  the knobs on its way there would be naming all three.
    //  Y DEVUELVE LA BANDA QUE HA PINTADO, por la misma razon por la que
    //  `apunta` y `pintaTitulo` devuelven el rectangulo del texto: para que
    //  otro pueda APARTARSE de ella sin volver a calcular donde cayo.
    //
    //  La cuña del efecto enfocado se anclaba a la tapa -`fb->getY() - 3`- y
    //  eso era correcto el dia que se escribio, con el rayado ocho pixeles mas
    //  arriba. La tanda de las costuras lo bajo 3.5 px para centrarlo en el
    //  hueco que se VE, y desde entonces la barra le cruza por dentro: medido
    //  en 412x915, la cuña ocupa F-9..F-3 y el rayado cae en F-8.5. El
    //  comentario que hay junto a la cuña -«in the band BELOW the rule, which
    //  is now empty»- dejo de ser verdad ese dia y nadie lo volvio a mirar.
    //
    //  Con la banda devuelta las dos salen del MISMO numero, que es lo unico
    //  que impide que vuelvan a separarse.
    float huecoFlechas = 0.0f;
    auto engraveIn = [&g, &full, &rule, &huecoFlechas] (const juce::String& text, int seamTop, int zoneTop,
                                         juce::Rectangle<int> span = {}) -> juce::Range<float>
    {
        const auto s = span.isEmpty() ? full : span.toFloat();

        auto engrave = [&g, &rule, &s, &huecoFlechas] (const juce::String& t, float y) -> juce::Range<float>
        {
        g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.30f));
        const float tw  = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t);
        const float cx  = s.getCentreX();
        const float x0  = cx - tw * 0.5f;
        //  plato#paginas: con flechas, la raya se aparta tambien de ellas (no las cruza).
        const float gap = 9.0f + huecoFlechas;        // air the rule leaves around the word

        const float rx0 = s.getX() + 10.0f, rx1 = x0 - gap;
        rule (rx0, rx1, y, 0.16f);
        rule (x0 + tw + gap, s.getRight() - 10.0f, y, 0.16f);

        g.setColour (ZatiColours::ink.withAlpha (0.75f));
        g.drawText (t, (int) x0 - 1, (int) (y - 5.0f), (int) tw + 3, 11,
                    juce::Justification::centred);

        //  Lo que la costura PINTA: la caja del rotulo -once pixeles centrados
        //  en `y`- unida a las dos filas del rayado. `rule` traza la tinta en
        //  `y` y el brillo en `y+1`, asi que la banda acaba en `y+2`.
        const juce::Range<float> banda (y - 5.0f, juce::jmax (y + 6.0f, y + 2.0f));

        //  Y SE APUNTA DONDE HA CAIDO, con una columna que pasa por el rayado.
        //  Es la mitad que se juzga; donde esta el hueco lo dice la FOTO.
        if (rx1 - rx0 > 6.0f)
            UiAudit::costura ((int) y, (int) rx0, (int) rx1,
                              (int) (s.getRight() - 10.0f),
                              (int) std::floor (banda.getStart()),
                              (int) std::ceil  (banda.getEnd()));
        return banda;
        };

        return engrave (text, (float) (seamTop + zoneTop) * 0.5f);
    };

    // 2. The pad plate: the pads are bolted to a recessed panel, not floating
    //    on the face. One tone step down, one hairline, four screws.
    if (! padPlateArea.isEmpty() && ve (padPlateArea))
    {
        //  The tonal step has to be big enough to see. At 3% the plate was
        //  technically there and read as a rendering artefact; the face needs
        //  three distinct values - chassis, plate, cap - or the whole thing
        //  stays white on white however many lines are drawn on it.
        auto pp = padPlateArea.toFloat();
        g.setColour (ZatiColours::plate);
        g.fillRoundedRectangle (pp, Metrics::radio);
        //  UN FILO Y NO DOS. Los dos platos de la cara llevaban DOS lineas
        //  concentricas sobre la misma caja -el filo en `reduced (0.5f)` y un
        //  "labio de luz" blanco al 55 % en `reduced (1.6f)`-, o sea un bisel de
        //  1.1 px de separacion sobre las dos superficies mas grandes de la
        //  pantalla principal. Es el unico sitio de la app con el contorno
        //  doblado, y es la queja «hay zonas donde exageras el borde muchisimo».
        //  El plato ya se distingue por RELLENO -el escalon de tono que dos
        //  parrafos mas arriba se subio a proposito para que se viera- asi que
        //  la segunda linea no separaba nada: engordaba.
        g.setColour (ZatiColours::plateEdge);
        g.drawRoundedRectangle (pp.reduced (0.5f), Metrics::radio, Metrics::filo);

    }

    //  The control plate: CTRL 1-3 and the six modules are one zone, and
    //  giving it its own plate is what turns the middle of the face from a
    //  white field with rows on it into a section of an instrument.
    if (! ctrlPlateArea.isEmpty() && ve (ctrlPlateArea))
    {
        auto cp = ctrlPlateArea.toFloat();
        g.setColour (ZatiColours::plate);
        g.fillRoundedRectangle (cp, Metrics::radio);
        g.setColour (ZatiColours::plateEdge);
        g.drawRoundedRectangle (cp.reduced (0.5f), Metrics::radio, Metrics::filo);

    }

    //  A plate, a name. EFECTOS used to be the only engraved word on the
    //  face, which made it look like a caption someone forgot to remove
    //  rather than like silkscreen: the other two plated zones - the knobs
    //  and the pads - had no title at all, and the eye reads one label among
    //  three unlabelled neighbours as an accident.
    //
    //  So the rule is now literal and it is the same for all three: every
    //  zone that sits on a PLATE gets its name engraved on the seam directly
    //  above it, left-aligned at the same inset, with the rule breaking for
    //  the word. Nothing that is not on a plate gets one - the LCD says what
    //  it is by being a screen, and the transport keys say it by being
    //  labelled LOAD, REC and PLAY. resized() reserves the seam height for
    //  these, so they can never land on the section above.
    //  Y LAS DOS COSTURAS CON DATOS se apuntan: ver miraCosturas.
    if (ctrlPlateArea.isEmpty()) cajaCosturaCtrl = {};
    if (fxRowArea.isEmpty())     cajaCosturaFx = {};
    if (! ctrlPlateArea.isEmpty() && veCostura (ctrlSeamTop, ctrlPlateArea.getY()))
    {
        //  Y CON EL NOMBRE ENTERO DEL EFECTO que gobiernan: ver nombreLargoFx.
        huecoFlechas = platoAtras.isVisible() ? (float) (Metrics::hit + Metrics::xs) : 0.0f;
        const auto b = engraveIn (textoCosturaControl(), ctrlSeamTop, ctrlPlateArea.getY(), faceColumn);
        huecoFlechas = 0.0f;
        cajaCosturaCtrl = juce::Rectangle<int> (0, ctrlSeamTop, getWidth(), ctrlPlateArea.getY() - ctrlSeamTop)
                              .getUnion (juce::Rectangle<float> (0.0f, b.getStart(), (float) getWidth(), b.getLength())
                                             .expanded (0.0f, 2.0f).getSmallestIntegerContainer());
    }

    //  ...Y CONTRA LO QUE SE PINTA, NO CONTRA LO QUE SE RESERVO.
    //
    //  Una fila de tapas deja `aireTapaVertical` vacio DENTRO de su propio
    //  rectangulo -la tapa se pinta tres cuartos- y un plato pinta hasta su
    //  borde. Asi que la banda que `resized()` reserva y el hueco que se VE no
    //  son el mismo, y una palabra centrada en la primera sale descentrada en
    //  el segundo. `ctrlSeamTop` ya lo descontaba para CONTROL -su comentario
    //  lo cuenta- y las otras dos costuras se quedaron sin ello, que es media
    //  regla.
    //
    //  Medido en 412x915 sobre la captura: el hueco de EFECTOS se ve de 367 a
    //  401 -centro 384- y el rayado se dibujaba en 380.5; el de PADS de 431 a
    //  487 -centro 459- y se dibujaba en 462.5. Tres pixeles y medio cada uno
    //  y en direcciones CONTRARIAS, porque EFECTOS tiene el plato encima y la
    //  fila debajo y PADS al reves. Es la queja, con su cifra.
    juce::Range<float> bandaEfectos;
    const int fxZona = fxRowArea.getY() + ZatiLookAndFeel::aireTapaVertical (fxRowArea.getHeight());
    if (! fxRowArea.isEmpty()) bandaEfectos = bandaDe (fxSeamTop, fxZona);
    if (! fxRowArea.isEmpty() && veCostura (fxSeamTop, fxZona))
    {
        //  Con el canal y los pads que entran: ver textoCosturaEfectos.
        engraveIn (textoCosturaEfectos(), fxSeamTop, fxZona, faceColumn);
        cajaCosturaFx = juce::Rectangle<int> (0, fxSeamTop, getWidth(), fxRowArea.getY() - fxSeamTop)
                            .getUnion (juce::Rectangle<float> (0.0f, bandaEfectos.getStart(), (float) getWidth(), bandaEfectos.getLength())
                                           .expanded (0.0f, 2.0f).getSmallestIntegerContainer());
    }

    if (! padPlateArea.isEmpty())
    {
        //  ...and it stops where the bank chips start, on BOTH sides. A rule
        //  that runs under four controls is not naming a zone, it is crossing
        //  them out. With a pair at each end the word ends up centred in what
        //  is left between them, which is the middle of the seam - that is the
        //  symmetry, and it falls out of the geometry instead of being nudged.
        //  Compared by x and not by name: in Arabic the leading pair is the
        //  one on the right, and trimming "left by lead" would clip the wrong
        //  end and let the rule run straight through the chips.
        auto span = wideFace ? padPlateArea.expanded (ZatiLookAndFeel::kAir, 0)
                             : full.toNearestInt();
        const bool leadIsLeft = bankRowLeftArea.getX() <= bankRowRightArea.getX();
        const auto nearSide = leadIsLeft ? bankRowLeftArea  : bankRowRightArea;
        const auto farSide  = leadIsLeft ? bankRowRightArea : bankRowLeftArea;
        if (! nearSide.isEmpty())
            span.setLeft  (juce::jmax (span.getX(),     nearSide.getRight() + Metrics::gap));
        if (! farSide.isEmpty())
            span.setRight (juce::jmin (span.getRight(), farSide.getX()      - Metrics::gap));
        //  An empty span means "no span" to engraveIn, and it would answer by
        //  drawing the rule across the WHOLE face - straight through the chips
        //  it was just told to avoid. On a window too narrow for both pairs and
        //  a word, the word wins and the rule simply does not appear.
        if (span.getWidth() > 2 && veCostura (padSeamTop, padPlateArea.getY()))
            engraveIn (T ("PADS"), padSeamTop, padPlateArea.getY(), span);
    }

        //  Which of the six owns the three knobs. A tap both switches an
        //  effect and hands it the knobs, and until now only the switching
        //  showed - so with two effects on there was nothing on screen saying
        //  whose parameters CTRL 1-3 were holding. A wedge in the seam above
        //  the button, pointing from the knobs down at the effect they
        //  belong to.
        //  La cuna apunta a la RANURA donde vive el tipo enfocado, que ya no
        //  es su indice: con la fila en ranuras, `fxButtons[focusedFx]` es la
        //  tapa que ESTA en ese sitio y no la del efecto. Y si el tipo no esta
        //  puesto no hay a donde apuntar, asi que no se dibuja.
        //  Y LA FRANJA DONDE PUEDE IR, se pinte o no: es lo que `miraCuna`
        //  repinta cuando la ranura del foco cambia. Las mismas dos cuentas que
        //  la cuna de abajo, con un pixel de mas por el suavizado.
        {
            const float tapaInk = (float) (fxRowArea.getY()
                                           + ZatiLookAndFeel::aireTapaVertical (fxRowArea.getHeight()));
            const float arriba  = bandaEfectos.isEmpty() ? tapaInk - 9.0f
                                                         : bandaEfectos.getEnd() + 1.0f;
            cajaCunas = juce::Rectangle<float> ((float) fxRowArea.getX(), arriba,
                                                (float) fxRowArea.getWidth(), tapaInk - arriba)
                            .expanded (1.0f).getSmallestIntegerContainer();
        }
        if (const int sFoco = slotDeFx (focusedFx); sFoco >= 0)
            if (auto* fb = fxButtons[sFoco])
            {
                //  DEBAJO DEL RAYADO, Y NO ANCLADA A LA TAPA. Se escribio como
                //  `fb->getY() - 3` con el comentario «in the band BELOW the
                //  rule, which is now empty», y esa frase era verdad el dia que
                //  se escribio: el rayado caia ocho pixeles por encima del filo
                //  de la fila. La tanda de las costuras lo bajo 3.5 px para
                //  centrarlo en el hueco que se VE -no en la banda que
                //  `resized()` reserva- y desde entonces la barra le pasaba POR
                //  DENTRO. Medido en 412x915: la cuña ocupaba F-9..F-3 y el
                //  rayado cae en F-8.5..F-7.5, con F el filo de la fila. Es una
                //  afirmacion sin medida con su fecha.
                //
                //  Las dos salen ahora del MISMO numero: `engraveIn` devuelve
                //  la banda que ha PINTADO -la caja del rotulo unida a las dos
                //  filas del rayado- y la cuña se centra entre su filo de abajo
                //  y la primera tinta de la tapa, que empieza en
                //  `aireTapaVertical` porque una tapa se pinta al 75 % de su
                //  fila. Con `layoutAir` en cero son 11.5 px de hueco para una
                //  cuña de seis.
                const float tapaInk = (float) (fxRowArea.getY()
                                               + ZatiLookAndFeel::aireTapaVertical (fxRowArea.getHeight()));
                const float arriba  = bandaEfectos.isEmpty() ? tapaInk - 9.0f
                                                             : bandaEfectos.getEnd() + 1.0f;

                //  Y LA CUÑA SE PIDE DEL TAMAÑO QUE HAYA, entre su suelo y su
                //  tope, que es la escalera de siempre y no «si no cabe no se
                //  dibuja». Lo primero que se escribio fue eso ultimo -un
                //  objetivo escondido no es un objetivo- y salio medido: el
                //  hueco vale 10.5 px en 412x915 y **5.5 en 360x640 y en
                //  280x653**, o sea que una cuña clavada en seis desaparece en
                //  dos de las siete pantallas. Y no es un adorno lo que se
                //  pierde: es lo UNICO que dice cual de las seis ranuras tiene
                //  los tres mandos, asi que quitarlo devuelve exactamente el
                //  problema por el que la cuña existe.
                //
                //  Se encoge con su FORMA -el ancho sigue al alto- porque una
                //  cuña de diez por tres es una raya torcida y no una flecha, y
                //  el suelo esta en cuatro: por debajo el triangulo se lee como
                //  una mota. Medido en las siete: 10x6 en cinco y **8x4** en las
                //  dos estrechas, con el hueco en 10.5 px y en 5.5.
                //  Y EL HUECO SE PAGA UNA VEZ Y NO DOS. Esto descontaba un
                //  pixel por arriba -`bandaEfectos.getEnd() + 1`- y otro por
                //  abajo -este `- 1.0f`-, o sea dos separaciones para un solo
                //  dibujo. Apaisado la cara parte en dos columnas y la fila de
                //  las seis ranuras baja de los cuarenta de `kFxRow` a 28, asi
                //  que entre la ultima tinta del rayado y la primera de la tapa
                //  quedan CINCO pixeles: menos las dos separaciones son tres, y
                //  el suelo de la cuña son cuatro. Resultado medido en 640x360:
                //  la cuña NO SE DIBUJABA, ni en `plato` ni en `rackf`, o sea
                //  que en esa pantalla nada decia cual de las seis ranuras
                //  tiene los tres mandos - exactamente el problema por el que
                //  la cuña existe, y el que su propio comentario dice que no se
                //  podia devolver.
                //
                //  Se conserva la de ARRIBA, que es la que el banco juzga -la
                //  cuña no puede tocar el rayado- y se suelta la de abajo: la
                //  punta de una flecha llegando al filo de lo que señala no es
                //  un defecto, es lo que hace una flecha. Medido despues: 10x6
                //  donde ya cabia, 8x5 en las dos estrechas -era 8x4- y 8x4 en
                //  640x360, que antes era nada.
                const float alto  = juce::jmin (6.0f, tapaInk - arriba);
                const float medio = alto * (5.0f / 6.0f);
                //  Y EL SUELO BAJA DE CUATRO A TRES, que es lo que hay.
                //
                //  El cuatro se eligio midiendo las siete pantallas de
                //  entonces, donde el hueco valia 10.5 px o 5.5. Apaisado la
                //  cara parte en dos columnas y la fila de las seis ranuras NO
                //  mide los cuarenta de `kFxRow`: mide 28, asi que la tinta de
                //  la tapa empieza un pixel dentro de la fila en vez de cinco.
                //  Medido en 640x360: banda 277.5..288.5, tapa a 293, hueco de
                //  3.5 px - y con el suelo en cuatro la cuña NO SE DIBUJABA, ni
                //  en `plato` ni en `rackf`. Nada en esa pantalla decia cual de
                //  las seis ranuras tiene los tres mandos.
                //
                //  Una cuña de 5x3 es pequena; ninguna es el fallo que esta
                //  cuña existe para arreglar, y eso lo dice el comentario de
                //  aqui arriba con sus cifras. Entre pequena y ninguna, gana
                //  pequena. Las demas pantallas no se mueven: siguen en 10x6 y
                //  8x5, que el `jmin` de seis ya acotaba.
                if (alto >= 3.0f)
                {
                    const float cx = (float) fb->getBounds().getCentreX();
                    const float y  = arriba + (tapaInk - arriba - alto) * 0.5f + alto;
                    juce::Path wedge;
                    wedge.addTriangle (cx - medio, y - alto, cx + medio, y - alto, cx, y);
                    g.setColour (ZatiColours::ink.withAlpha (0.75f));
                    g.fillPath (wedge);

                    //  Se apunta lo que se acaba de pintar, que es la mitad que
                    //  el banco juzga: `Tests/costuras.py` compara este
                    //  rectangulo contra el que publica la costura, o sea lo
                    //  dibujado contra lo dibujado. Repetir aqui la cuenta del
                    //  rayado seria la regla escrita dos veces y el banco daria
                    //  verde con el fallo puesto.
                    UiAudit::cuna (juce::Rectangle<float> (cx - medio, y - alto,
                                                          medio * 2.0f, alto).toNearestInt());
                }
            }

    // 3. Recessed LCD bezel around the scope, with the screws that hold the
    //    window down. This is the one object on the face that should read as
    //    hardware rather than as a rectangle of dark paint.
    if (! screenBezel.isEmpty() && ve (screenBezel.expanded (Metrics::xs)))
    {
        auto r = screenBezel.toFloat();
        //  A thinner bezel, now that nothing is bolted through it. The five
        //  pixels were there to give twelve screw heads somewhere to sit, and
        //  twelve screw heads on a phone are twelve dots of noise at the exact
        //  size where they stop reading as hardware and start reading as
        //  dirt. Three pixels of frame say the same thing and hand the other
        //  two back to the glass.
        g.setColour (ZatiColours::knobBody2);
        g.fillRoundedRectangle (r.expanded (3.0f), Metrics::radio);
        g.setColour (ZatiColours::knobEdge.withAlpha (0.7f));
        g.drawRoundedRectangle (r.expanded (3.0f).reduced (0.5f), Metrics::radio, Metrics::filo);
    }

    // 3. Header: the wordmark, the open project, and a printed colour band
    //    across the whole face.
    //
    //    The band is the only colour on the chassis, and it is not decoration:
    //    it is the state of the kit, one segment per zati, lit where a pad of
    //    that colour has a sound in it and nearly out where none does. It used
    //    to be eight nine-pixel squares hiding in the top right corner - the
    //    same information, but small enough that nobody would ever look at it,
    //    and cramped into a corner instead of belonging to the machine.
    //
    //    Across the width it reads the way a printed stripe on a piece of
    //    studio gear reads: it tells you what the box is before it tells you
    //    anything else. No touch targets here - a readout, not a control.
    if (! headerArea.isEmpty() && ve (headerArea.expanded (Metrics::xs, Metrics::md)))
    {
        auto h = headerArea;
        g.setColour (ZatiColours::ink);

        //  LA MARCA, que es un PAD con la Z cortada dentro - ver Iconos::marca.
        //  El nombre estaba solo, con la primera palabra de la cara siendo la
        //  unica cosa de la maquina sin dibujo. Y la Z es un HUECO y no un
        //  trazo encima: asi la marca funciona en las cuatro carcasas con un
        //  solo color, que es la misma regla que gobierna los iconos.
        const int ladoMarca = juce::jlimit (18, 26, h.getHeight() - 4);
        {
            auto m = Iconos::marca();
            const auto caja = juce::Rectangle<float> ((float) h.getX(),
                                                      (float) h.getCentreY() - (float) ladoMarca * 0.5f,
                                                      (float) ladoMarca, (float) ladoMarca);
            m.applyTransform (juce::AffineTransform::scale ((float) ladoMarca / 24.0f)
                                  .translated (caja.getX(), caja.getY()));
            g.fillPath (m);
        }

        const auto fuenteTitulo = ZatiColours::displayFont (Metrics::fTitle).withExtraKerningFactor (0.16f);
        const int xTitulo = h.getX() + ladoMarca + Metrics::sm;
        auto anchoDe = [&fuenteTitulo] (const char* t)
        {
            return (int) std::ceil (juce::GlyphArrangement::getStringWidth (fuenteTitulo, t));
        };

        //  EL NOMBRE ENTERO, Y LA ESCALERA DE SIEMPRE SI NO CABE.
        //
        //  La cabecera decia "ZATI" a secas con el argumento de que ahi es la
        //  marca serigrafiada en el chasis y el nombre completo se comeria la
        //  fila. Lo segundo era la parte medible, y medido no era verdad: la
        //  palabra corta mide 47 px y la larga 152, y las siete pantallas
        //  tienen sitio para las dos - la mas estrecha que nadie fabrica,
        //  280x653, deja 172 y sobran veinte.
        //
        //  Donde no quepa se cae a la corta, que es la misma pregunta que ya
        //  deciden BANCO, PADS, la tira del paso y las seis pestanas, hecha
        //  con el TEXTO puesto y no con el ancho de la ventana. Y se ha visto
        //  caer, que es lo que separa una escalera de una linea que imprime
        //  OK: el punto exacto es una ventana de 260 px -W - 108 >= 152- y
        //  medido, a 240 sale "ZATI".
        //
        //  El minimo que hay que dejarle a la linea del proyecto es el suyo,
        //  el mismo 40 con el que se apaga ocho lineas mas abajo: sin contarlo
        //  aqui, el nombre largo cabria empujando fuera lo unico de esta banda
        //  que DICE algo que cambia, y esa no es una eleccion que pueda tomar
        //  el rotulo que siempre pone lo mismo. Lo que si cuesta el nombre
        //  largo es que en 280x653 a esa linea le quedan 60 px en vez de 160
        //  y se elide - "SIN GUARD..." -, que es para lo que esa linea lleva
        //  la elipsis puesta desde que existe: un nombre de proyecto no tiene
        //  largo con el que contar y cortado a media letra se lee como un
        //  fallo, con puntos suspensivos como un nombre largo.
        const int paraNombre = h.getRight() - xTitulo - Metrics::md - 40;
        const char* nombre = anchoDe ("ZATI SAMPLER") <= paraNombre ? "ZATI SAMPLER" : "ZATI";

        //  Y EL ANCHO DEL NOMBRE SE MIDE, no se supone. Aqui habia un 140 y
        //  ocho lineas mas abajo un 138 para lo que iba detras: dos numeros a
        //  mano para el mismo borde, escritos a ojo con la fuente de aquel dia
        //  - y ahora ademas con una marca delante que los mueve.
        const int wTitulo = anchoDe (nombre);
        g.setFont (fuenteTitulo);
        //  APUNTADO, que es lo que no estaba. Esta banda se dibuja con
        //  drawText a pelo: no es un componente, asi que las seis reglas de
        //  expo.py no la ven -solo miran filas con `path`- y no pasaba por
        //  pintaTitulo, asi que tampoco salia en el volcado de rotulos. El
        //  nombre de la app era lo primero que se lee de la maquina y lo unico
        //  que ninguna prueba miraba: si se cortase, no fallaria, se
        //  publicaria.
        //
        //  Se llama a UiAudit::rotulo directo y no via pintaTitulo porque esa
        //  puerta dibuja con Lang::start() y con elipsis, y esta banda no hace
        //  ni lo uno ni lo otro: una marca no se refleja en arabe -el dibujo
        //  del pad y la palabra son una sola cosa y van juntos a la izquierda-
        //  y no se elide, se cae a la palabra corta.
        const auto cajaTitulo = juce::Rectangle<int> (xTitulo, h.getY(), wTitulo + 2, h.getHeight());
        UiAudit::rotulo (cajaTitulo, nombre, "titulo", wTitulo, g.getCurrentFont().getHeight());
        g.drawText (nombre, cajaTitulo, juce::Justification::centredLeft);

        rule ((float) h.getX(), (float) h.getRight(), (float) h.getBottom() + 2.0f, 0.22f);

        //  The band between the wordmark and the strip was empty across the
        //  whole width of the machine, while the one thing you cannot see
        //  anywhere on the face - which project is open - was buried three
        //  taps deep in PROJ. It goes here, on the baseline of the wordmark.
        {
            //  Hard to the far edge, not trailing after the wordmark.
            //
            //  Floating just to the right of ZATI it read as a subtitle - part
            //  of the logo, drifting to a different place with every project
            //  name. Pinned to the opposite end it becomes the other half of a
            //  header: the machine on one side, what is loaded in it on the
            //  other, both anchored. That is how a piece of gear labels
            //  itself, and it stops moving when the name changes.
            const int nameX = xTitulo + wTitulo + Metrics::md;
            const int nameW = h.getRight() - nameX - Metrics::md - 2 * Metrics::sm;   // la flecha y el aire de la tapa
            if (nameW > 40)
            {
                //  EL RENGLON DE CONTINUIDAD. Aqui decia el nombre del
                //  proyecto y nada mas; ahora dice ademas cuanto trabajo hay
                //  dentro y de cuando es. Lo compone `lineaDeContinuidad`, que
                //  es quien sabe que campos caben — con el TEXTO puesto, no con
                //  el ancho de la ventana.
                const auto fuenteMeta = fuenteContinuidad();
                const auto texto = lineaDeContinuidad (nameW, fuenteMeta);

                //  SE TOCA, ASI QUE PARECE UNA TAPA: era un texto suelto con una flecha y nadie sabia que abria PROYECTOS.
                g.setFont (fuenteMeta);
                const int wTexto = juce::jmin (nameW, (int) std::ceil (juce::GlyphArrangement::getStringWidth (fuenteMeta, texto)) + 2);
                const auto tapa = juce::Rectangle<int> (h.getRight() - wTexto - Metrics::md - 2 * Metrics::sm, h.getY() - 2,
                                                        wTexto + Metrics::md + 2 * Metrics::sm, h.getHeight() + 1).toFloat();
                g.setColour (ZatiColours::groove (0.42f));
                g.fillRoundedRectangle (tapa.translated (0.0f, 2.0f), Metrics::radio);
                const auto cara = ZatiColours::aparta (ZatiColours::key, ZatiColours::textOn (ZatiColours::key));
                g.setColour (cara);
                g.fillRoundedRectangle (tapa, Metrics::radio);
                g.setColour (ZatiColours::textOn (cara));
                {
                    juce::Path f;
                    const float fx = tapa.getRight() - 8.0f - Metrics::sm * 0.75f, fy = tapa.getCentreY() - 2.0f;
                    f.addTriangle (fx, fy, fx + 8.0f, fy, fx + 4.0f, fy + 5.0f);
                    g.fillPath (f);
                }

                //  APUNTADO, que es lo que no estaba. Esta linea se dibuja con
                //  `drawText` a pelo igual que su vecina de arriba: no es un
                //  componente, asi que ninguna de las once reglas de `expo.py`
                //  la ve, y hasta hoy tampoco salia en el volcado de rotulos
                //  que leen `plano.py` y `planos.py`. Es la unica de esta banda
                //  que dice algo que CAMBIA — y acaba de pasar de una palabra a
                //  tres campos, o sea exactamente el caso en que eso importa:
                //  si se metiera debajo de algo no fallaria, se publicaria.
                const auto cajaProy = juce::Rectangle<int> ((int) tapa.getX() + Metrics::sm, h.getY() - 2, wTexto, h.getHeight() + 1);
                //  El ancho que HAY, no el que ocupa hoy la linea: con el se decide que campos caben.
                cajaContinuidad = juce::Rectangle<int> (nameX, h.getY() - 2, nameW, h.getHeight() + 4);
                //  Marcada como ELIDIBLE: esta linea se corta con puntos
                //  suspensivos a proposito -un nombre de proyecto no tiene
                //  largo con el que contar, y cortado a media letra se lee como
                //  un fallo mientras que con la elipsis se lee como un nombre
                //  largo-. Lo dice la app y no una lista de rotulos en el
                //  script, que solo sabria medir una de las cuatro
                //  compilaciones.
                UiAudit::rotulo (cajaProy, texto, "proyecto", 0, g.getCurrentFont().getHeight());
                g.drawText (texto, cajaProy, juce::Justification::centredRight, true);
            }
        }

        //  The band itself: eight segments, edge to edge, sitting on the rule.
        {
            const float x0 = (float) h.getX();
            const float w  = (float) h.getWidth() / (float) Zati::kNumColours;
            const float y0 = (float) h.getBottom() + 4.0f;
            const float bh = 4.0f;
            cajaBanda = juce::Rectangle<float> (x0, y0, w * (float) Zati::kNumColours, bh)
                            .getSmallestIntegerContainer();

            for (int i = 0; i < Zati::kNumColours; ++i)
            {
                bool used = false;
                for (int p = 0; p < kNumPads && ! used; ++p)
                    used = padHasSample[(size_t) p] && padZati[(size_t) p] == i;

                //  Lit or nearly out - never absent. A gap in the stripe would
                //  read as a printing fault; a dim segment reads as a colour
                //  you have not used yet.
                //  Even unused it has to READ as a printed stripe. At a fifth
                //  it was a smudge you would take for a rendering artefact;
                //  the difference between used and not is still obvious at
                //  these two values, and the machine keeps its colour whether
                //  you have loaded anything or not.
                g.setColour (Zati::colour (i).withAlpha (used ? 1.0f : 0.45f));
                g.fillRect (x0 + (float) i * w, y0, w - 1.0f, bh);
            }
        }
    }

    // 4. Machine face: CTRL labels (bank-dependent), VU strip, step LEDs.
    {
        g.setColour (ZatiColours::ink.withAlpha (0.85f));
        g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
        juce::Slider* ks[3] = { &macroCtrl1, &macroCtrl2, &macroCtrl3 };
        for (int i = 0; i < 3; ++i)
        {
            auto r = ks[i]->getBounds();
            //  Con un efecto que trae su propia cara los tres mandos no se
            //  maquetan, y sus rotulos son PINTADOS: sin esto se dibujarian en
            //  0,0 -encima de la cabecera- y la novena regla del banco los
            //  cazaria como rotulo tapado. Un rotulo no puede sobrevivir al
            //  control que nombra.
            if (r.isEmpty() || ! ks[i]->isVisible()) continue;   // plato#paginas: un hueco no lleva rotulo ni casilla
            if (! ve (r.expanded (Metrics::lg, ZatiLookAndFeel::kCtrlName + ZatiLookAndFeel::kCtrlChip))) continue;
            const bool touched = macroTouched[(size_t) i];
            const bool vivo    = ks[i]->isEnabled();   // ux-flujos#29: sin efecto, ni nombre ni cifra

            // Label names, readout measures — never the other way round.
            g.setColour (touched ? ZatiColours::ink : ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
            g.setFont (ZatiColours::labelFont (touched ? 10.5f : 10.0f, 0.16f));
            if (vivo)
            g.drawText (touched ? macroParamLabel (i) : macroBaseLabel (i),
                        r.getX() - 8, r.getY() - ZatiLookAndFeel::kCtrlName + ZatiLookAndFeel::kTextPad,
                        r.getWidth() + 16, ZatiLookAndFeel::kCtrlName - 2 * ZatiLookAndFeel::kTextPad,
                        juce::Justification::centred);

            auto chip = juce::Rectangle<int> (r.getX() - 2, r.getBottom() + 2, r.getWidth() + 4,
                                              ZatiLookAndFeel::kCtrlChip - 4);
            g.setColour (ZatiColours::screenBg);
            g.fillRoundedRectangle (chip.toFloat(), Metrics::radioChip);
            g.setColour (touched ? ZatiColours::lcdFg : ZatiColours::lcdFg.withAlpha (0.8f));
            g.setFont (ZatiColours::monoFont (Metrics::fLabel, true));
            g.drawText (vivo ? macroReadout (i) : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")),
                        chip, juce::Justification::centred);
        }

    }
}

//  LA PAGINA DE ASPECTO: el idioma y la carcasa. Nada mas, y por eso existe -
//  estaban colgando de AUDIO, entre el reloj y el bufer, que es lo unico de
//  esta ficha con lo que no tienen nada que ver.
void MainComponent::paintAspectoPage (juce::Graphics& g)
{
    if (setSheet.sheetBounds.isEmpty()) return;

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.12f));
    if (! langRowArea.isEmpty())
        { auto r = langRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("IDIOMA"), "seccion", false, 0.75f); }
    if (! skinRowArea.isEmpty())
        { auto r = skinRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("CARCASA"), "seccion", false, 0.75f); }
    if (! movRowArea.isEmpty())
        { auto r = movRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("MOVIMIENTO"), "seccion", false, 0.75f); }
}

// The audio path, measured rather than assumed. Everything here comes from
// the device itself; nothing is a constant we hope is true.
void MainComponent::paintAudioInfo (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (area.isEmpty()) return;

    g.setColour (ZatiColours::screenBg);
    g.fillRoundedRectangle (area.toFloat(), Metrics::radio);
    auto inner = area.reduced (ZatiLookAndFeel::kAir, 7);

    auto* dev = dispositivo();

    g.setColour (ZatiColours::lcdDim);
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.20f));
    g.drawText (T ("AUDIO"), inner.removeFromTop (12), juce::Justification::centredLeft);

    //  What the app decided this phone can carry. It is not a setting, it is
    //  a report - and it is true whether or not a stream ever opened, so it
    //  goes above the part that needs one.
    {
        auto r = inner.removeFromTop (Metrics::bandaSubtitulo);
        g.setColour (ZatiColours::lcdDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
        g.drawText (T ("EQUIPO"), r.removeFromLeft (54), juce::Justification::centredLeft);
        g.setFont (ZatiColours::monoFont (Metrics::fValue, true));
        g.drawFittedText (DeviceTier::describe(), r, juce::Justification::centredLeft, 1, 0.7f);
    }

    if (dev == nullptr)
    {
        g.setColour (ZatiColours::redLcd);
        g.setFont (ZatiColours::monoFont (Metrics::fValue, true));
        g.drawText (T ("sin dispositivo de audio"), inner, juce::Justification::centredLeft);
        return;
    }

    const double sr    = dev->getCurrentSampleRate();
    const int    block = dev->getCurrentBufferSizeSamples();
    const int    outL  = dev->getOutputLatencyInSamples();
    auto msOf = [sr] (double samples) { return sr > 0.0 ? samples * 1000.0 / sr : 0.0; };

    //  Oboe's figure is already the whole path from writing a block to the
    //  speaker moving, buffer included, so adding our block size to it was
    //  counting the same milliseconds twice.
    const double devMs   = msOf ((double) outL);
    const double blockMs = msOf ((double) block);
    const double totalMs = devMs > 0.0 ? devMs : blockMs;

    auto line = [&g, &inner] (const juce::String& k, const juce::String& v, juce::Colour c)
    {
        auto r = inner.removeFromTop (Metrics::bandaSubtitulo);
        g.setColour (ZatiColours::lcdDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
        g.drawText (k, r.removeFromLeft (54), juce::Justification::centredLeft);
        g.setColour (c);
        const auto letra = ZatiColours::monoFont (Metrics::fValue, true);
        g.setFont (letra);
        //  Half of these values come from the OS - device names, granted
        //  stream terms - so none of them has a length we can plan around.
        //  Y de los que van a trozos, los que caben enteros: «the devic...» no decia nada (telefono).
        g.drawFittedText (ZatiColours::loQueCabe (letra, v, (float) r.getWidth() / 0.7f), r, juce::Justification::centredLeft, 1, 0.7f);
    };

    line (T ("ruta"),  dev->getTypeName() + " / " + dev->getName(), ZatiColours::lcdFg);
    line (T ("reloj"), juce::String ((int) sr) + " Hz", ZatiColours::lcdFg);
    //  De la cache y no del driver: en Oboe preguntar abre un flujo exclusivo
    //  temporal, y esto se pinta en cada repintado de la pagina. Ver buferesDe.
    const auto sizes = buferesDe (*dev);
    const int  burst  = sizes.isEmpty() ? block : sizes.getFirst();
    line (T ("bufer"), juce::String (block) + " · " + juce::String (msOf (block), 1) + " ms"
                     + (block <= burst ? "  (" + T ("rafaga, el minimo") + ")"
                                       : "  (" + T ("rafaga %1", juce::String (burst)) + ")"),
          ZatiColours::lcdFg);

    //  Under ~15 ms a pad feels like a pad. Past ~30 ms you hear yourself
    //  arrive late and you start compensating, which is when an instrument
    //  stops being one.
    const auto verdict = totalMs <= 15.0 ? ZatiColours::lcdFg
                       : totalMs <= 30.0 ? ZatiColours::yellow
                                         : ZatiColours::redLcd;
    line (T ("salida"), juce::String (totalMs, 1) + " ms  "
                    + (totalMs <= 15.0 ? T ("rapida")
                     : totalMs <= 30.0 ? T ("aceptable") : T ("LENTA")), verdict);

    //  Say WHOSE milliseconds these are. Our share is the block; everything
    //  past it belongs to the phone's audio path, and no setting in this app
    //  can give it back. Without this split a bad phone reads as a bad app.
    g.setColour (ZatiColours::lcdDim.withAlpha (0.85f));
    g.setFont (ZatiColours::monoFont (Metrics::fFine, false));
    juce::String note = T ("de esos, %1 ms son el bufer", juce::String (blockMs, 1));
    if (totalMs - blockMs > 20.0)
    {
        //  Once the probe has told us we never got an MMAP stream, the leftover
        //  milliseconds have a name. Saying "el telefono" invited another week
        //  of looking for a setting; naming AudioFlinger closes the question.
        if (block > burst)
            note += " " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + " " + T ("baja el bufer");
        else if (fastPath.ran && fastPath.mmapKnown && ! fastPath.mmapUsed)
            note += " " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + " " + T ("el resto es el mezclador de Android, sin MMAP en este movil");
        else
            note += " " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + " " + T ("el resto es el telefono, no lo pone nadie mas bajo");
    }
    g.drawFittedText (note, inner.removeFromTop (Metrics::bandaFina), juce::Justification::centredLeft, 1, 0.7f);

    //  Whether the phone allows the fast lane at all. JUCE already asks Oboe
    //  for exclusive + low latency, so if the answer here is "no soportado"
    //  the remaining milliseconds are the device's and no build of this app
    //  will get them back.
    const auto policy = AudioPath::mmapPolicy();
    const auto excl   = AudioPath::exclusivePolicy();
    line (T ("mmap"), AudioPath::describe (policy) + " · " + T ("excl") + " " + AudioPath::describe (excl),
          policy == AudioPath::Mmap::Never || excl == AudioPath::Mmap::Never ? ZatiColours::redLcd
        : policy == AudioPath::Mmap::Unknown ? ZatiColours::lcdDim
                                             : ZatiColours::lcdFg);

    //  ...and whether it granted it to US. "disponible" above is a capability;
    //  this line is the verdict on an actual stream, which is the only one
    //  that decides what the pads feel like.
    line (T ("via"), AudioPath::describe (fastPath),
          fastPath.exclusive ? ZatiColours::lcdFg
        : ! fastPath.ran     ? ZatiColours::lcdDim
        : fastPath.mmapUsed  ? ZatiColours::yellow   // shared, but still MMAP
                             : ZatiColours::redLcd);    // AudioFlinger's mixer

    //  ...Y SI ESTE HILO SE HA QUEDADO PARADO ALGUNA VEZ, CUANTO Y EN QUE.
    //
    //  Es el renglon que le faltaba a esta pantalla para poder contestar la
    //  pregunta que trajo aqui dos veces: «Zati Sampler no responde». Lo de
    //  arriba explica la LATENCIA, que es otra cosa; un «no responde» es el
    //  hilo de mensajes parado, y hasta esta tanda la app no lo media ni lo
    //  contaba - se dedujo leyendo codigo a partir de una captura de pantalla,
    //  que es exactamente lo que esta casa no acepta como medida.
    //
    //  Se enseña lo de ESTA sesion si lo hay, y si no lo peor de la anterior,
    //  que es el caso que importa: despues de un «Aceptar» el proceso muere y
    //  la app vuelve a abrir sin memoria de nada. Ver Bitacora.
    {
        const int peor = Bitacora::peorMs.load (std::memory_order_relaxed);
        juce::String valor;
        juce::Colour color = ZatiColours::lcdDim;

        if (peor > 0)
        {
            valor = Lang::ltr (juce::String (peor) + " ms") + "  "
                      + dondeSeParo (juce::String::fromUTF8 (Bitacora::peorDonde));
            //  Rojo a partir de tres segundos porque a los cinco Android da la
            //  app por colgada: lo que hay que ver en rojo no es el atasco que
            //  ya colgo la app, es el que iba de camino.
            color = peor >= 3000 ? ZatiColours::redLcd : ZatiColours::yellow;
        }
        else if (Bitacora::atascoPrevio.isNotEmpty())
        {
            valor = T ("la vez anterior") + ": " + Lang::ltr (juce::String (msDelAtasco (Bitacora::atascoPrevio)) + " ms") + "  "
                      + dondeSeParo (Bitacora::atascoPrevio.fromLastOccurrenceOf (" en ", false, false).trim());
            color = ZatiColours::yellow;
        }
        else
        {
            valor = T ("ninguno");
        }

        line (T ("atasco"), valor, color);
    }

    //  ...Y LA CARGA DEL HILO DE AUDIO, que es la unica cifra que contesta
    //  «crepita». Un bloque que no cabe en su presupuesto es un hueco en el
    //  sonido, y hasta esta tanda la app no lo contaba: se discutia con
    //  milisegundos de un contenedor que da 2.4 y 3.0 ms para el mismo
    //  binario. Aqui se pinta lo que mide el propio telefono.
    //
    //  Media deslizante, peor de la tanda y cuantos bloques se pasaron. El
    //  semaforo lo decide lo PASADO y no la media: una media de 70 % sin un
    //  solo bloque pasado suena perfecta, y una de 20 % con un 1 % de bloques
    //  pasados crepita.
    {
        const int   vistos  = engine.cargaVistos();
        const int   pasados = engine.cargaPasadas();
        const float media   = engine.cargaMedia();
        const float peor    = engine.cargaPeor();
        juce::String v;
        juce::Colour c = ZatiColours::lcdDim;
        if (vistos <= 0)
            v = T ("sin medir");
        else
        {
            v = Lang::ltr (juce::String ((int) (media + 0.5f)) + " %") + "  "
                  + T ("peor") + " " + Lang::ltr (juce::String ((int) (peor + 0.5f)) + " %");
            if (pasados > 0)
                v += "  " + T ("%1 pasados", Lang::ltr (juce::String (pasados)));
            const double frac = (double) pasados / (double) vistos;
            c = pasados == 0 ? (media < 70.0f ? ZatiColours::lcdFg : ZatiColours::yellow)
              : frac > 0.001 ? ZatiColours::redLcd : ZatiColours::yellow;
        }
        line (T ("carga"), v, c);
    }

    //  Y LOS CORTES QUE CUENTA EL APARATO, con el bufer que la app lleva puesto
    //  por su culpa: los dos numeros juntos o no se entiende por que la
    //  latencia subio sola. Ver checkXRuns.
    {
        const int mult = multDeRuta();
        juce::String v = xrunsSeen > 0
                           ? Lang::ltr (juce::String (xrunsSeen)) + "  " + T ("en este bufer")
                           : T ("ninguno");
        if (mult > sueloDeRuta())
            v << "  ·  " << T ("bufer x%1", Lang::ltr (juce::String (mult)));
        line (T ("cortes"), v, xrunsSeen > 0 ? ZatiColours::yellow : ZatiColours::lcdDim);
    }

    //  ...Y EL PELDANO DE CALIDAD, que es la respuesta de la app a lo de
    //  arriba. Se pinta SIEMPRE y no solo cuando ha bajado: un peldano que se
    //  mueve sin decirlo es la app sonando distinto sin motivo visible, que es
    //  exactamente la queja que trajo todo esto.
    {
        const int q = engine.getCalidad();
        juce::String v = q == 0 ? T ("plena")
                       : q == 1 ? T ("media|calidad") + "  ·  " + T ("reverb mas simple")
                                : T ("baja")  + "  ·  " + T ("reverb y saturaciones mas simples");
        if (q > 0) v << "  ·  " << T ("el aparato no daba mas");
        line (T ("calidad"), v, q == 0 ? ZatiColours::lcdFg : ZatiColours::yellow);
    }

    //  ...Y LOS SEIS INTENTOS QUE LLEVARON A ESE RENGLON.
    //
    //  La pantalla ensenaba la conclusion -«compartida MEZCLADOR»- y con el
    //  telefono delante eso no es una respuesta: no dice si el aparato nego los
    //  seis, si concedio el tercero y lo tumbo el START, o si libaaudio ni
    //  siquiera traia el simbolo. Es la diferencia entre una tanda y cinco.
    //
    //  Solo con el carril NEGADO: con exclusiva no hay nada que explicar, y el
    //  alto que esto cuesta lo reserva `altoAudioInfo` con la misma condicion -
    //  pintar seis renglones que el maquetado no reservo es pintarlos fuera.
    if (fastPath.ran && ! fastPath.exclusive && fastPath.nIntentos > 0)
    {
        g.setColour (ZatiColours::lcdDim.withAlpha (0.85f));
        g.setFont (ZatiColours::monoFont (Metrics::fFine, false));
        //  Y LO QUE COSTO LA SONDA, en el mismo renglon del rotulo. Se publica
        //  porque esta sonda ya provoco un ANR -seis flujos abiertos, arrancados
        //  y cerrados en el hilo de mensajes- y la siguiente captura de pantalla
        //  tiene que poder decir si el tiempo se va aqui, en vez de que haya que
        //  deducirlo leyendo el codigo como hubo que hacer la primera vez.
        g.drawFittedText (T ("intentos") + "  "
                            + Lang::ltr (juce::String (fastPath.ms) + " ms"),
                          inner.removeFromTop (Metrics::bandaFina),
                          juce::Justification::centredLeft, 1, 0.7f);

        for (int i = 0; i < fastPath.nIntentos; ++i)
        {
            const auto& t = fastPath.intentos[(size_t) i];
            auto r = inner.removeFromTop (Metrics::bandaFina);
            r.removeFromLeft (Metrics::sm);

            //  El mismo semaforo que la linea de arriba, para que no haya que
            //  aprender dos: verde lo que se concedio, amarillo el MMAP
            //  compartido -que cuesta un punado de milisegundos y no decenas-,
            //  rojo el mezclador, y apagado lo que ni llego a abrir.
            g.setColour (! t.abrio || ! t.arranco ? ZatiColours::lcdDim
                       : t.exclusiva             ? ZatiColours::lcdFg
                       : t.mmap                  ? ZatiColours::yellow
                                                 : ZatiColours::redLcd);
            g.setFont (ZatiColours::monoFont (Metrics::fFine, i == fastPath.gano));
            g.drawFittedText (Lang::ltr (juce::String (i + 1)) + " " + AudioPath::pideIntento (t)
                                + "  " + AudioPath::describeIntento (t),
                              r, juce::Justification::centredLeft, 1, 0.7f);
        }
    }

    //  The measurement, kept visually apart from everything the device
    //  merely claims about itself.
    if (measuring)
        line (T ("medido"), T ("escuchando..."), ZatiColours::yellow);
    else if (measuredMs >= 0.0f)
        line (T ("medido"), T ("%1 ms ida y vuelta", juce::String (measuredMs, 1))
                              + (measuredRate > 0.0
                                   ? "  " + Lang::ltr (juce::String (measuredRate / 1000.0, 1) + "k")
                                   : juce::String()),
              measuredMs <= 30.0f ? ZatiColours::lcdFg
            : measuredMs <= 60.0f ? ZatiColours::yellow : ZatiColours::redLcd);

    g.setColour (ZatiColours::lcdDim.withAlpha (0.85f));
    g.setFont (ZatiColours::monoFont (Metrics::fFine, false));
    g.drawFittedText (measureNote.isNotEmpty() ? measureNote
                                               : T ("MEDIR emite un click y lo escucha con el micro"),
                      inner.removeFromTop (Metrics::bandaFina), juce::Justification::centredLeft, 1, 0.7f);
}

//  The AUDIO card. What the device is doing, and the language it says it in.
void MainComponent::paintAudioSheetContent (juce::Graphics& g)
{
    if (setSheet.sheetBounds.isEmpty()) return;

    //  Del CUERPO y no de la tarjeta: esta ficha se desplaza, asi que
    //  sus bandas viven en coordenadas del cuerpo - las mismas de las
    //  que sale el maquetado. Ver Sheet::hazDesplazable.
    auto inner = setSheet.cuerpo.getLocalBounds();
    //  El titulo lo pinta paintSetTitle para las cuatro paginas; aqui solo se
    //  salta su banda para que lo de debajo caiga donde el maquetado lo puso.
    inner.removeFromTop (Metrics::bandaTitulo);

    paintAudioInfo (g, audioInfoArea);

    //  El nombre de la seccion de las tres acciones. Ver resized(): colgaban
    //  del renglon del TITULO, al lado de la x, y ahi se leian como parte de
    //  la cabecera de la ficha y no como lo que son - tres cosas que se le
    //  hacen al audio.
    if (! pruebasLabelArea.isEmpty())
    {
        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.12f));
        pintaTitulo (g, pruebasLabelArea, T ("PRUEBAS"), "seccion");
    }

    //  Row names for the three chip rows. The asterisk marks the driver's own
    //  burst size: on Android that is the fast path, and anything below it
    //  buys nothing.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.12f));
    //  SIN APARATO LA FILA NO SE QUEDA MUDA. Las fichas del bufer y del reloj
    //  salen del dispositivo, y sin el la fila era un rotulo y nada al lado:
    //  la feria (J4 M11) lo leyo como un control roto. Se dice por que.
    auto sinFichas = [&] (juce::Rectangle<int> r, bool vacia)
    {
        if (! vacia) return;
        Lang::takeStart (r, Metrics::canalonSeccion + Metrics::xs);
        pintaTitulo (g, r, T ("SIN AUDIO"), "seccion", false, 0.75f);
    };
    if (! bufRowArea.isEmpty())
        { auto r = bufRowArea;  pintaTitulo (g,  Lang::takeStart (r, Metrics::canalonSeccion), T ("BUFER"), "seccion", false, 0.75f);
          sinFichas (bufRowArea, bufButtons.isEmpty()); }
        if (! cuentaRowArea.isEmpty())
        { auto r = cuentaRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("CUENTA"), "seccion", false, 0.75f); }
        if (! monRowArea.isEmpty())
        { auto r = monRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("MONITOR"), "seccion", false, 0.75f); }
        if (! tomasRowArea.isEmpty())
        { auto r = tomasRowArea; pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("TOMAS"), "seccion", false, 0.75f); }
    if (! rateRowArea.isEmpty())
        { auto r = rateRowArea; pintaTitulo (g,  Lang::takeStart (r, Metrics::canalonSeccion), T ("RELOJ"), "seccion", false, 0.75f);
          sinFichas (rateRowArea, rateButtons.isEmpty()); }
}

// Sheet header: which pad is being filled and what is currently picked.
void MainComponent::paintBrowseSheetContent (juce::Graphics& g)
{
    if (browseSheet.sheetBounds.isEmpty()) return;

    auto inner = browseSheet.areaContenido();
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Y EL ENCABEZADO DICE A QUE SE HA ENTRADO. El mismo navegador sirve para
    //  dos cosas y el titulo se quedaba en "CARGAR EN PAD 1 - elige una muestra
    //  wav/aiff/flac/ogg/mp3" mientras se elegia la carpeta del rebote: dos
    //  lineas mintiendo en la unica ficha cuyo trabajo es no equivocarse de
    //  sitio. Ver ModoBrowse.
    const bool eligiendoCarpeta = (browseModo == browseCarpeta);
    //  Por pintaTitulo y no por drawText: asi el banco lo VE. Este titulo
    //  existia desde el primer dia y `Tests/plano.py` decia "browse no tiene
    //  titulo: se abre y no dice donde estas" - que es lo que se lee cuando un
    //  rotulo se dibuja a mano. La ficha que mas necesita decir a que has
    //  entrado es justo esta: el mismo navegador carga una muestra y elige la
    //  carpeta del rebote.
    auto browseTitleRow = antesDe (inner.removeFromTop (Metrics::bandaTitulo), browseCloseButton);

    //  LO ELEGIDO LO DICE `selectionChanged`, no un `stat` dentro de `paint`.
    //  Esto llamaba a `existsAsFile()` y a `getFileName()` sobre el fichero
    //  senalado en cada repintado del navegador, y esa pregunta ya la contesta
    //  -con el mismo `existsAsFile`- la funcion que enciende CARGAR. Un dueno.
    const bool picked = ! eligiendoCarpeta && browsePickName.isNotEmpty();
    //  Same reason as the pad sheet: this is a file name, and the close button
    //  shares the band.
    auto browseSubRow = antesDe (inner.removeFromTop (Metrics::bandaSubtitulo), browseCloseButton);
    juce::String sub;
    if (picked)                  sub = browsePickName;
    else if (eligiendoCarpeta)   sub = browser != nullptr
                                         ? T ("entra donde quieras y pulsa USAR ESTA CARPETA")
                                         : juce::String();
    else                         sub = T ("elige una muestra  -  wav / aiff / flac / ogg / mp3");

    //  Y LA CABECERA MIDE UNA LINEA O DOS SEGUN SI ESA SEGUNDA SE DIBUJA. Ver
    //  la del piano: aqui la frase de ayuda no cabe en 280x653 -y ademas
    //  puede estar VACIA, cuando el navegador todavia no existe- asi que ahi
    //  la cabecera es de una linea. El nombre elegido se elide, o sea que ese
    //  siempre se dibuja.
    bool hayBrowseSub = sub.isNotEmpty();
    if (hayBrowseSub && ! picked)
    {
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
        hayBrowseSub = cabeEntero (g, browseSubRow, sub, Metrics::apretonAyuda);
    }
    const int cabBrowse = altoCabecera (hayBrowseSub);
    browseTitleRow = centraEnRenglon (browseTitleRow, cabBrowse);
    browseSubRow   = centraEnRenglon (browseSubRow,   cabBrowse);

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, browseTitleRow,
                 eligiendoCarpeta
                   ? T ("CARPETA DE EXPORTAR")
                   : T ("CARGAR EN PAD %1", juce::String (juce::jmax (0, browseTargetPad) + 1)),
                 "titulo", true);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
    //  APUNTADO: se recorta con `antesDe` y nadie lo comprobaba. Un rotulo que
    //  el banco no ve puede acabar debajo de la cruz sin que las mil corridas
    //  digan nada — es como la mesa estuvo titulada «MIX» a mano durante meses.
    //  Y EL NOMBRE ELEGIDO SE ELIDE, que es lo otro: un nombre de fichero no
    //  tiene largo con el que contar —uno de Instagram es
    //  «instagram_1786902180894(44.1K)»— asi que exigirle que quepa entero es
    //  exigirle algo que no depende de la app. Los otros dos son AYUDA y caen
    //  por orden: enteros, apretados, y donde ni asi, fuera.
    if (picked)
    {
        apunta (g, browseSubRow, sub, "dato", 0.0f, 1, 1.0f);
        g.drawText (sub, browseSubRow, Lang::start(), true);
    }
    else
    {
        pintaAyuda (g, browseSubRow, sub, Lang::start());
    }
}

void MainComponent::paintBusy (juce::Graphics& g)
{
    if (busyJobs <= 0 || busyBar.getWidth() < 40) return;

    const auto r = busyBar.getLocalBounds().toFloat();

    //  Sobre el cristal de la pantalla y con sus colores: la maquina ya habla
    //  ahi, y una tarjeta de otro color encima seria un cartel del sistema
    //  operativo pegado sobre un instrumento.
    //  Opaca del todo: al 94% se leia el tempo por debajo del rotulo, y dos
    //  textos superpuestos es exactamente lo que esta barra viene a evitar.
    g.setColour (ZatiColours::screenBg);
    g.fillRoundedRectangle (r, Metrics::radio);
    g.setColour (ZatiColours::lcdFg.withAlpha (0.30f));
    g.drawRoundedRectangle (r.reduced (0.5f), Metrics::radio, Metrics::filo);

    auto in = busyBar.getLocalBounds().reduced (Metrics::sm, Metrics::halfGap);

    //  Lo que lleva, en segundos. Es el numero que convierte "esto no responde"
    //  en "esto esta tardando", y son dos cosas distintas.
    const double secs = juce::jmax (0.0, (juce::Time::getMillisecondCounterHiRes() - busyStartMs) / 1000.0);
    const auto   time = Lang::ltr (juce::String (secs, 1) + " s");

    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    const int timeW = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), time)) + 6;
    auto timeCell = Lang::takeEnd (in, timeW);

    auto label = in.removeFromTop (Metrics::bandaSubtitulo);
    g.setColour (ZatiColours::lcdFg);
    g.drawText (busyWhat, label, Lang::start(), true);
    g.setColour (ZatiColours::lcdDim);
    g.drawText (time, timeCell.withHeight (Metrics::bandaSubtitulo)
                              .withY (label.getY()), Lang::end());

    //  La barra. Con progreso cuando se sabe - exportar y cargar un kit lo
    //  saben - y un bloque que va y viene cuando no: decodificar no puede
    //  decir cuanto falta sin mentir, y una barra que miente es peor que una
    //  que solo dice "sigo aqui".
    auto bar = in.removeFromTop (6);
    if (bar.getWidth() < 8) return;

    g.setColour (ZatiColours::lcdFg.withAlpha (0.16f));
    g.fillRoundedRectangle (bar.toFloat(), Metrics::radioChip);

    if (busyProgress >= 0.0f)
    {
        auto done = bar.withWidth ((int) ((float) bar.getWidth() * juce::jlimit (0.0f, 1.0f, busyProgress)));
        //  Con la tinta DE LA PANTALLA, no con el acento del chasis: en PAPEL
        //  el acento es casi negro, y una barra casi negra sobre el cristal
        //  oscuro es una barra que no se ve. Cada superficie con su tinta.
        g.setColour (ZatiColours::lcdFg);
        g.fillRoundedRectangle (done.toFloat(), Metrics::radioChip);
    }
    else
    {
        //  Dos segundos por vuelta, y el bloque mide un quinto: lo bastante
        //  lento como para no parecer nervioso y lo bastante rapido como para
        //  que se vea que se mueve en la primera mirada.
        const float t   = (float) std::fmod (secs, 2.0) / 2.0f;
        const float w   = (float) bar.getWidth() * 0.2f;
        const float ease = 0.5f - 0.5f * std::cos (t * juce::MathConstants<float>::twoPi);
        const float x   = (float) bar.getX() + ease * ((float) bar.getWidth() - w);
        g.setColour (ZatiColours::lcdFg);
        g.fillRoundedRectangle (x, (float) bar.getY(), w, (float) bar.getHeight(), Metrics::radioChip);
    }
}

void MainComponent::paintChopSheetContent (juce::Graphics& g)
{
    //  Ver pintaPaneles: los dos grupos -COMO y TROZOS- los publica `resized()`
    //  desde las bandas que ya reserva, asi que no cuestan un pixel de alto.
    pintaPaneles (g, chopGrupos, "chopGrupos");
    if (chopSheet.sheetBounds.isEmpty()) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    const int sp = juce::jmax (0, selectedPad);
    auto inner = chopSheet.areaContenido();

    //  LA UNICA CABECERA QUE SE TALLABA UN 32 A MANO. El maquetado le reserva
    //  `Metrics::hit` -40- y el pintor se quedaba con 32 menos la frontera, o
    //  sea una banda de 24 en y 8..32: ocho pixeles del renglon sin usar por
    //  abajo y el titulo cuatro por encima de donde lo pone cualquier otra
    //  ficha. Por la puerta, como las veinte restantes.
    auto titleRow = centraEnRenglon (inner.removeFromTop (Metrics::hit)
                                          .withHeight (Metrics::bandaTitulo));
    //  Y de la puerta a la rejilla de dieciseis, que vive en este mismo
    //  renglon desde que esta ficha tambien puede cambiar de pad.
    titleRow = dejaSitio (titleRow, { &chopCloseButton, &chopPadPickBtn });
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titleRow,
                 //  Sin «PAD nn»: el numero ya lo lleva la tapa del selector, a
                 //  su lado en este renglon (decia «PAD 61» y luego «61»).
                 T ("AUTO CHOP")
                + (padName[(size_t) sp].isNotEmpty() ? "  " + dot + "  " + padName[(size_t) sp].toUpperCase()
                                                     : juce::String()), "titulo", true);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
    {
        //  Y se para antes del boton de cerrar. El titulo si lo hacia y esto
        //  no, y el boton mide 40 px sobre una fila pintada de 32: la primera
        //  linea - "...y los reparte por los pads." - pasaba por debajo de la
        //  x. El banco no puede verlo, porque mide componentes y esto es
        //  texto pintado a mano.
        auto para = antesDe (inner.removeFromTop (40), chopCloseButton);
        //  La explicacion cambia con el modo, porque lo que hace el boton
        //  cambia: dejar la de trozos iguales puesta en modo GOLPES seria la
        //  ficha describiendo lo que hacia antes.
        g.drawFittedText (chopByHits
                              ? T ("Busca donde empieza cada golpe y corta ahi, no a intervalos "
                                   "iguales. El pad de origen se queda con el primero.")
                              : T ("Parte este sample en trozos iguales y los reparte por los pads. "
                                   "El pad de origen se queda con el primero."),
                          para, Lang::start (juce::Justification::top), 3, 1.0f);
    }

    inner.removeFromTop (Metrics::sm);
    g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaCapitulo));
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
    //  Con la sangria del panel, como la maqueta: sin ella COMO y TROZOS
    //  nacian en el filo de su placa y no a plomo con sus tapas.
    pintaTitulo (g, inner.removeFromTop (Metrics::bandaSubtitulo).reduced (Metrics::panelSangria, 0), T ("COMO"), "seccion");
    inner.removeFromTop (Metrics::hit + Metrics::sm);

    g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaCapitulo));
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
    //  En GOLPES el numero es un TECHO y el rotulo lo dice, porque un boton que
    //  pone 16 y produce 9 trozos parece roto si nadie lo explica.
    //  Y por `apunta`: lo que se PINTA tiene que salir en el volcado de
    //  rotulos, o la regla de «ningun rotulo pintado debajo de un control» no
    //  puede verlo. Es la misma razon por la que `apunta` salio de dentro de
    //  `pintaTitulo` el dia que tuvo un segundo cliente.
    {
        const auto tTrozos = chopByHits ? T ("TROZOS (como mucho)") : T ("TROZOS");
        const auto banda   = inner.removeFromTop (Metrics::bandaSubtitulo).reduced (Metrics::panelSangria, 0);
        apunta (g, banda, tTrozos, "capitulo");
        g.drawText (tTrozos, banda, Lang::start());
    }

    //  The plan, in pad numbers. This is the whole point of the sheet: the
    //  old one-tap chop was destructive precisely because it never said this.
    //
    //  Y SU BANDA LA DICE `resized()`, no se vuelve a sumar aqui. El pintor
    //  llevaba su propia escalera -la fila de 2/4/8/16, aire, RESPETAR, aire-
    //  y se quedo sin el escalon de la vista previa cuando esta entro, asi que
    //  el plan se pintaba justo debajo de `chopVista`, que es opaca, y no se
    //  veia en ninguna pantalla. Dos escaleras del mismo sitio se separan;
    //  una banda con un dueno, no.
    const auto targets = chopTargets (chopSlices, chopOnlyEmpty);
    auto planned = chopPlanBanda;
    if (planned.isEmpty()) return;

    //  Y TODO LO QUE SE PINTA AQUI PASA POR `apunta`: lo que no se apunta no
    //  lo ve la regla TAPADO, que es justo la que lleva tandas sin poder ver
    //  este fallo.
    if (uiSample[(size_t) sp] == nullptr)
    {
        g.setColour (ZatiColours::red);
        g.setFont (ZatiColours::monoFont (Metrics::fLabel, true));
        const auto t = T ("Este pad no tiene sonido que cortar.");
        apunta (g, planned, t, "plan", 0.0f, 1, 0.8f);
        g.drawFittedText (t, planned, Lang::start (juce::Justification::top), 1, 0.8f);
        return;
    }

    const int hits = (chopHitsFor == sp) ? (int) chopHits.size() : 0;
    const int n = chopByHits ? juce::jmin (targets.size(), hits) : targets.size();

    juce::StringArray nums;
    for (int i = 0; i < n; ++i)
        nums.add (juce::String (targets[i] + 1).paddedLeft ('0', 2));

    int overwritten = 0;
    for (int i = 1; i < n; ++i)
        if (padHasSample[(size_t) targets[i]]) ++overwritten;

    //  Cuantos golpes hay ahi dentro, que es la unica cifra que dice si este
    //  modo tiene algo que hacer con este sonido: un pad de un solo golpe no se
    //  trocea por golpes por mucho que se pida.
    if (chopByHits)
    {
        g.setColour (hits >= 2 ? ZatiColours::inkDim : ZatiColours::red);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
        const auto t = hits >= 2 ? T ("%1 golpes encontrados", juce::String (hits))
                                 : T ("no hay golpes que separar aqui");
        const auto caja = planned.removeFromTop (18);
        apunta (g, caja, t, "plan", 0.0f, 1, 0.8f);
        g.drawFittedText (t, caja, Lang::start (juce::Justification::top), 1, 0.8f);
    }

    g.setColour (ZatiColours::ink.withAlpha (0.85f));
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
    {
        const auto t    = T ("va a pads: %1", nums.joinIntoString (" "));
        const auto caja = planned.removeFromTop (22);
        apunta (g, caja, t, "plan", 0.0f, 2, 0.8f);
        g.drawFittedText (t, caja, Lang::start (juce::Justification::top), 2, 0.8f);
    }

    //  Y ESTAS TRES FRASES PASAN POR `T()`, que es donde no estaban.
    //
    //  Las cuatro filas EXISTEN en la tabla desde hace tandas -«PISA %1 pads
    //  con sonido», su singular, «solo caben %1 sin pisar nada» y «no pisa
    //  ningun pad con sonido»- y no las usaba nadie: la frase se componia aqui
    //  a mano, o sea en espanol en las cuatro compilaciones. Ninguna regla
    //  podia verlo - la comparativa de `expo.py` recorre COMPONENTES y esto se
    //  PINTA, y `lang.py` recoge los literales escritos DENTRO de un `T (...)`,
    //  asi que para ella esa clave no la usaba nadie y las filas salian como
    //  huerfanas, que es una cifra que se imprime y no se juzga.
    juce::String warn;
    if (! chopByHits && targets.size() < chopSlices)
        warn = T ("solo caben %1 sin pisar nada", Lang::ltr (juce::String (targets.size())));
    else if (overwritten > 0)
        warn = overwritten == 1 ? T ("PISA 1 pad con sonido")
                                : T ("PISA %1 pads con sonido", Lang::ltr (juce::String (overwritten)));
    else
        warn = T ("no pisa ningun pad con sonido");

    g.setColour (overwritten > 0 ? ZatiColours::red : ZatiColours::inkDim);
    apunta (g, planned, warn, "plan", 0.0f, 1, 0.8f);
    g.drawFittedText (warn, planned, Lang::start (juce::Justification::top), 1, 0.8f);
}

void MainComponent::paintExportSheetContent (juce::Graphics& g)
{
    //  Ver pintaPaneles: los grupos los publica `resized()`, asi que no
    //  cuestan un pixel de alto.
    pintaPaneles (g, exportGrupos, "exportGrupos");
    if (exportSheet.sheetBounds.isEmpty()) return;

    auto inner = exportSheet.areaContenido();

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Con los dos numeros a mano -un 2 de arriba y una banda de 18- el titulo
    //  caia NUEVE pixeles por encima del centro de la cruz. Ninguno de los dos
    //  decidia nada que el maquetado no hubiera decidido ya.
    //  EL RENGLON ENTERO, que es lo que el maquetado consume dos funciones mas
    //  alla. Aqui se comian 16 de titulo y 14 de nada -treinta- mientras
    //  `resized()` avanzaba `Metrics::hit`: diez pixeles de desfase entre las
    //  dos pasadas sobre el MISMO rectangulo, y el bloque pintado empezaba
    //  arriba de donde la ficha le habia reservado sitio. Con el renglon
    //  entero, los px que el maquetado reserva son exactamente los que este
    //  pintor dibuja: `kExportBloque`, sumado de sus partes en el .h -el 96
    //  escrito a mano se quedo corto en seis cuando la ayuda paso a dos
    //  lineas, y la segunda pisaba el panel de las carpetas-.
    pintaTitulo (g, antesDe (centraEnRenglon (inner.removeFromTop (Metrics::hit)
                                                   .withHeight (Metrics::bandaTitulo)),
                             exportCloseButton), T ("EXPORTAR"));

    // What is going to be rendered, and how long it will be. Stated before
    // you press, not after: a bounce is the one action here you cannot undo
    // by tapping again.
    //  EL MISMO PLAN QUE ESCRIBE EL FICHERO. Ver Exporter::Plan.
    const auto plan = Exporter::planDe (engine, 48000.0, exportCancion);
    const int steps = plan.pasos;
    const int compases = juce::jmax (1, (steps + plan.pasosCompas - 1) / plan.pasosCompas);
    int loaded = 0;
    //  LOS QUE SUENAN EN ESA FUENTE y no los cargados: la fabrica llena los 64
    //  y PISTAS escribe los que salen (ux-flujos#25, producto#15).
    for (int p = 0; p < kNumPads; ++p)
        if (uiSample[(size_t) p] != nullptr && padEnLaFuente (p)) ++loaded;

    auto line = [&g, &inner] (const juce::String& k, const juce::String& v, juce::Colour vc)
    {
        auto r = inner.removeFromTop (kExportLinea);
        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
        g.drawText (k, Lang::takeStart (r, 76), Lang::start());
        g.setColour (vc);
        const auto fv = ZatiColours::monoFont (Metrics::fValue, true);
        const auto cabe = ZatiColours::loQueCabe (fv, v, (float) r.getWidth());
        g.setFont (ZatiColours::encajada (fv, cabe, (float) r.getWidth()));
        g.drawText (cabe, r, Lang::start());
    };

    line (T ("fuente"), exportSourceLabel(), ZatiColours::ink);
    line (T ("duracion"), steps > 0 ? Lang::ltr (juce::String (plan.cuerpo, 1) + " s") + " "
                                        + T ("+ %1 s de cola", Lang::ltr (juce::String (plan.cola, 1)))
                                        + "  ·  "
                                        + (compases == 1
                                               ? T ("1 compas")
                                               : T ("%1 compases", Lang::ltr (juce::String (compases))))
                                    : T ("vacio"),
          steps > 0 ? ZatiColours::ink : ZatiColours::red);
    line (T ("pistas"), loaded == 1 ? T ("1 pad que suena")
                                   : T ("%1 pads que suenan", Lang::ltr (juce::String (loaded))),
          ZatiColours::ink);
    //  El destino DE VERDAD, no el de siempre escrito a mano. Decia
    //  "ZATI/Exports/..." pasara lo que pasara, asi que el dia que la carpeta
    //  se pudo elegir habria mentido en la unica linea que dice donde acaba el
    //  trabajo. Se ensena el nombre de la carpeta y no la ruta entera: en un
    //  telefono la ruta son sesenta caracteres de los que importan los ultimos
    //  quince.
    {
        //  Y LA RUTA SE CACHEA, que `paint` no es sitio para escribir en disco.
        //
        //  ProjectStore::exports() crea la carpeta, deja dentro un fichero de
        //  un byte, lo vuelve a leer y lo borra - `canReallyWriteInto`, que es
        //  correcto donde se DECIDE (startExport) y absurdo aqui: con el rebote
        //  en marcha, pollExport repinta esta ficha en cada tic, o sea E/S de
        //  verdad treinta veces por segundo en la misma carpeta en la que el
        //  hilo de exportacion esta escribiendo.
        if (destinoCache == juce::File())
            destinoCache = ProjectStore::exports();
        const auto dir = destinoCache;
        line (T ("destino"),
              Lang::ltr (dir.getParentDirectory().getFileName() + "/" + dir.getFileName()
                         + "/" + (currentProject.isNotEmpty() ? currentProject : juce::String ("ZATI"))),
              ZatiColours::inkDim);
    }

    inner.removeFromTop (Metrics::sm);

    // Progress, then the verdict.
    if (exportJob != nullptr)
    {
        auto bar = inner.removeFromTop (Metrics::sm);
        //  El canal de la barra de progreso es un hueco; lo que lo llena es el
        //  acento. Con padBorder el canal salia mas claro que el relleno en las
        //  dos carcasas oscuras, y la barra parecia ir al reves.
        g.setColour (ZatiColours::groove (0.35f));
        g.fillRect (bar);
        g.setColour (ZatiColours::accent);
        g.fillRect (bar.withWidth ((int) ((float) bar.getWidth()
                        * juce::jlimit (0.0f, 1.0f, exportJob->progress.load (std::memory_order_relaxed)))));

        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
        g.drawText (T ("escribiendo %1", juce::String (exportJob->passDone.load (std::memory_order_relaxed) + 1)
                                       + "/" + juce::String (exportJob->passTotal.load (std::memory_order_relaxed))),
                    inner.removeFromTop (16), Lang::start());
    }
    else if (exportStatus.isNotEmpty())
    {
        g.setColour (exportOk ? ZatiColours::accent : ZatiColours::red);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
        g.drawFittedText (exportOk ? T ("listo: %1", exportStatus) : exportStatus,
                          inner.removeFromTop (kExportAyuda), Lang::start (juce::Justification::top), 2);
    }
    else
    {
        g.setColour (ZatiColours::inkDim.withAlpha (Metrics::alfaAyuda));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, false));
        //  Y APUNTADA, para que `expo.py` la vea: TAPADO mira cada rotulo
        //  apuntado contra las tapas de su capa, y este texto a pelo con
        //  `drawFittedText` era invisible para el banco -que es como seis
        //  pixeles de solape con la fila REBOTE/PROYECTOS llegaron a una foto
        //  sin que ninguna de las reglas dijera nada-.
        const auto ayuda = T ("MASTER = un %1 con lo que oyes. PISTAS = el master mas un %1 por pad, para mezclar fuera.",
                              exportOgg ? "OGG" : "WAV");
        auto caja = inner.removeFromTop (kExportAyuda);
        apunta (g, caja, ayuda, "ayuda", 0.0f, 2, 1.0f);
        g.drawFittedText (ayuda, caja, Lang::start (juce::Justification::top), 2);
    }
}

//  THE GESTURES PAGE.
//
//  Printed like the legend on a machine's lid: the gesture on the left in the
//  ink that names things, what it does on the right in the ink that says them.
//  No controls at all - there is nothing here to set, only something to know -
//  so it is one paint call and no components.
//
//  Six rows, and the list is short on purpose. A machine with thirty hidden
//  gestures has none, because nobody can hold thirty; these are the six that
//  save a sheet or a trip across the face while something is playing.
void MainComponent::paintGesturesPage (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (area.isEmpty() || setSheet.sheetBounds.isEmpty()) return;

    //  The same title the other two pages carry, in the same place. A page of
    //  a card that skips it reads as a different card.
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  El titulo lo pinta paintSetTitle para las cuatro paginas. Aqui habia
    //  un segundo "GESTOS" en otra caja: dos titulos para una pagina.

    //  LAS CLAVES LLEGAN POR INDICE, que es lo que hay que saber antes de
    //  tocar una: `T (rows[i].how)` no es un literal que `Tests/lang.py` pueda
    //  recoger barriendo el fuente, asi que esta tabla es la CUARTA que la
    //  prueba tiene que leer aparte -como `fxDefs`, `ZatiTour` y `kManual`- y
    //  hasta esta tanda no estaba. Cambiar el texto sin cambiar la fila de
    //  `Lang.cpp` deja la linea en español en las cuatro compilaciones.
    const auto& rows = kGestos;
    static_assert (std::size (kGestos) == kNumGestures,
                   "una fila de gestos de mas o de menos: la pagina reparte el alto entre kNumGestures");

    //  SE REPARTE LO QUE HAY, no se pide un suelo.
    //
    //  Esto era `jmax (24, alto / kNumGestures)`, o sea un clamp HACIA ARRIBA
    //  disfrazado de suelo - el fallo mas repetido de esta casa, ya pagado en
    //  `layoutPadGrid`, en la celda de paso y en `jlimit (60, kKnobRow, ...)`.
    //  Con seis filas pedia 144 px donde la maqueta dejaba 140, asi que las
    //  cinco primeras se llevaban 120 y a la sexta le quedaban VEINTE. Quien
    //  sabe cuanto alto hay es la maqueta; aqui solo se reparte.
    //  Y LA TABLA DICE QUE ES, ahora que la pagina se llama AYUDA. El
    //  comentario de arriba contaba que aqui hubo un segundo «GESTOS» y se
    //  quito por ser dos titulos para una pagina; con la pagina llamandose
    //  AYUDA ya no es un duplicado sino el nombre de una de sus tres partes,
    //  que es lo que un encabezado de seccion hace en las otras paginas.
    {
        auto cab = area.removeFromTop (Metrics::bandaSubtitulo);
        pintaTitulo (g, cab, T ("GESTOS"), "seccion", false, 0.75f);
    }

    const int rowH = juce::jmax (1, area.getHeight() / kNumGestures);

    for (int i = 0; i < kNumGestures; ++i)
    {
        auto r = area.removeFromTop (rowH);

        //  A hairline between rows, not a box around each: the page is a list
        //  on a card, and boxes would make six cards out of it.
        if (i > 0)
        {
            g.setColour (ZatiColours::ink.withAlpha (0.10f));
            g.fillRect (r.getX(), r.getY(), r.getWidth(), 1);
        }

        auto text = r.reduced (Metrics::aireTapa, 0);

        g.setColour (ZatiColours::ink.withAlpha (0.92f));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
        //  The gesture takes the width its own words need, and what it does
        //  takes the rest - a fixed split put "GOLPEA ARRIBA O ABAJO" over two
        //  lines in Spanish and left half the row empty in English.
        const int howW = juce::jlimit (90, text.getWidth() * 3 / 5,
                                       (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(),
                                                                                     T (rows[i].how)) + 10);
        auto howCell = Lang::takeStart (text, howW);
        //  Y EL AIRE ENTRE LAS DOS COLUMNAS. Los diez pixeles de `howW` son
        //  del COMO cuando cabe en una linea; cuando el tope de tres quintos
        //  lo parte en dos, la celda se llena hasta el filo y el QUE empezaba
        //  a CERO: «MANTEN UNA RANURA DEL RACK» en 344x882, tres filas en
        //  280x653. Cada texto lleva su marco de aire -ver UiAudit::rotulo-
        //  y el QUE empieza detras del marco del COMO.
        Lang::takeStart (text, Metrics::xs);
        //  Y APUNTADOS, que es lo que faltaba para que existieran.
        //
        //  Estas dieciseis cadenas se PINTAN, asi que ninguna de las once
        //  reglas de `expo.py` las ve -todas recorren el arbol de COMPONENTES-
        //  y tampoco salian en el volcado de rotulos que leen `plano.py` y
        //  `planos.py`. Es exactamente por eso que «abre sus ajustes sin sonar»
        //  sobrevivio tres tandas siendo falsa: la unica pantalla cuyo trabajo
        //  entero es decir la verdad era la unica que el banco no podia leer.
        //  Con `pide` en CERO: estas dos columnas se dibujan en DOS lineas, asi
        //  que el ancho de la cadena entera no dice si se lee — un texto que
        //  parte por palabras cabe en la mitad de lo que mide. La regla del
        //  rotulo cortado es de una linea y estas no lo son.
        apunta (g, howCell, T (rows[i].how), "gesto", 0.0f, 1, 1.0f);
        g.drawFittedText (T (rows[i].how), howCell, Lang::start(), 2, 1.0f);

        //  LA COLUMNA QUE MENOS SE LEIA DE TODA LA APP, y la que la queja
        //  senalaba: `inkDim` PELADO -un gris medio, sin alfa- a `fFine` 9
        //  apretado a 0.85, o sea 7.7 px reales. Tres golpes a la vez sobre
        //  el mismo texto. Ahora lleva la misma tinta que la columna de al
        //  lado -esto se LEE, no es un pie de foto- y no se aprieta.
        g.setColour (ZatiColours::ink.withAlpha (0.92f));
        g.setFont (ZatiColours::monoFont (Metrics::fFine));
        apunta (g, text, T (rows[i].what), "gesto", 0.0f, 1, 1.0f);
        g.drawFittedText (T (rows[i].what), text, Lang::start(), 2, 1.0f);
    }
}

void MainComponent::paintInstSheetContent (juce::Graphics& g)
{
    if (instSheet.sheetBounds.isEmpty()) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);

    //  LAS DOS BANDAS SALEN DEL MAQUETADO, no se vuelven a calcular aqui.
    //
    //  Esta funcion las rehacia con otro origen -de la TARJETA y no del cuerpo,
    //  que es de donde sale el maquetado desde que la ficha se desplaza- y con
    //  un reduced de mas: el titulo se pintaba encima de la tapa SUBBASS y el
    //  nombre del pack encima de ELECTRIC PIANO. Ver Sheet::hazDesplazable.
    auto titleRow = antesDe (instTitleArea, instCloseButton);
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  EL TITULO DICE A DONDE VA ESTO, que es lo unico que no se puede deducir
    //  mirando una lista de nombres, y son dos destinos distintos: un kit se
    //  lleva el banco de delante y un instrumento un pad clavado del D.
    //  EL TITULO DICE A DONDE VA, que es lo unico que no se deduce mirando una
    //  rejilla de dibujos - y son dos destinos distintos: un instrumento va al
    //  pad elegido y un kit se lleva el banco de delante.
    const bool aUnPad = (! instCatalogo.empty()
                         && ! instCatalogo[(size_t) instPack].instr.empty()
                         && instCatalogo[(size_t) instPack].instr[0].familiaSintes >= 0);
    pintaTitulo (g, titleRow,
                 T ("EXTRAS") + "  " + dot + "  "
                     + (aUnPad ? T ("PAD %1", Lang::ltr (juce::String (instDestPad + 1)))
                               : T ("BANCO %1", juce::String::charToString ((juce::juce_wchar) ('A' + currentBank)))),
                 "titulo", true);


    //  EL NOMBRE DEL PACK, entre las dos tapas. Ver la maqueta: pintado y no
    //  un componente, para que el ancho se lo queden las que se tocan.
    {
        //  Se para antes de CADA tapa y en el lado en el que esta: recortar
        //  por ANCHO da igual en las dos, y en arabe PACK + esta a la
        //  izquierda, asi que el nombre del pack se le metia debajo.
        auto fila = dejaSitio (instPackArea, { &instPackDownBtn, &instPackUpBtn });
        g.setColour (ZatiColours::ink.withAlpha (0.9f));
        g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.10f));
        const auto nombre = instCatalogo.empty() ? juce::String ("-")
                          : instCatalogo[(size_t) instPack].nombre;
        //  Pintado, no un componente, asi que lo unico que lo mide es
        //  UiAudit::rotulo. El de dentro se llama ZATI -que ya esta en la
        //  lista de los que no se traducen- y los de disco son dato.
        //  Y EN EL MEDIO, que es donde lo buscan las dos tapas que lo mueven.
        const int ancho = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), nombre)) + 2;
        pintaTitulo (g, fila.withSizeKeepingCentre (juce::jmin (fila.getWidth(), ancho), fila.getHeight()), nombre, "seccion", true);
    }
    //  LOS CUATRO ROTULOS DE CATEGORIA, sobre sus cuatro parejas de filas.
    //
    //  Pintados y no componentes, por lo mismo que el nombre del pack: un
    //  rotulo que solo se lee no necesita ser una tapa, y siendolo le quitaria
    //  el ancho a las dos que si se tocan. Las bandas salen del maquetado y
    //  vienen vacias cuando el pack de delante no es el de familias.
    //  Y CON SU TINTA PUESTA, no con la que quedara de lo anterior. El rotulo
    //  de grupo va POR DEBAJO del nombre del pack -es de dentro de la lista- y
    //  por eso `inkDim` y no `ink`: dos rotulos con el mismo peso en la misma
    //  ficha se leen como dos titulos y no como titulo y subtitulo.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
    for (int cat = 0; cat < Sintes::kCategorias; ++cat)
    {
        const auto banda = instCatArea[(size_t) cat];
        if (banda.isEmpty()) continue;
        pintaTitulo (g, banda, T (Sintes::categorias()[cat]), "seccion", true);
    }

    //  Y el pie se cuelga de la banda que el maquetado publico, no de una
    //  cuenta paralela. Ver resized: la que habia aqui solo valia para la
    //  lista, asi que con la rejilla puesta el pie caia fuera del cuerpo.
    auto inner = instPieArea;

    //  Y UNA LINEA QUE DICE QUE VA A PASAR. Tocar una tapa aqui se lleva los
    //  dieciseis pads del banco de delante, y eso no se puede deducir mirando
    //  una rejilla de nombres.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
    juce::String pie;
    //  Y CUANDO NO HAY NADA INSTALADO, DONDE SE PONEN. Es la misma falta que
    //  tenia ZATI/Kits antes de MIS KITS: quien se baja un pack no tiene forma
    //  de saber a que carpeta va, y un menu que dice "no hay nada" sin decir
    //  donde mirar deja el trabajo a medias. La ruta es fija, asi que decirla
    //  aqui no puede mentir - que es lo que le paso a la linea "destino" de
    //  EXPORTAR el dia que la carpeta se pudo elegir.
    //  Y EL PIE, para el caso de la rejilla: dos frases porque son dos gestos
    //  -elegir donde y elegir cual- y sin decirlo una rejilla de dieciseis
    //  dibujos encima de otra de dieciseis numeros no se explica sola.
    if (aUnPad)
    {
        pie = T ("Elige el pad arriba y el instrumento abajo. Va al pad %1.",
                 Lang::ltr (juce::String (instDestPad + 1)));
        pintaAyuda (g, inner.removeFromTop (2 * Metrics::bandaSubtitulo), pie,
                    Lang::start (juce::Justification::top), 1.0f, 2);
        return;
    }

    if (instCatalogo.size() <= 1)
    {
        pie = T ("Los packs van en %1", "ZATI/Instrumentos");
        if (! instCatalogo.empty())
            pie = T ("Toca uno y sus 16 presets van al banco %1. Lo que hubiera se pierde.",
                     juce::String::charToString ((juce::juce_wchar) ('A' + currentBank)))
                + "   " + pie;
    }
    else if (instCatalogo.empty())
    {
        pie = T ("No hay instrumentos instalados");
    }
    else
    {
        const auto& p = instCatalogo[(size_t) instPack];
        pie = p.abierto
                ? T ("Toca uno y sus 16 presets van al banco %1. Lo que hubiera se pierde.",
                     juce::String::charToString ((juce::juce_wchar) ('A' + currentBank)))
                : T ("Este pack no esta comprado.");
        pie += "  " + dot + "  "
             + T ("%1 de %2", juce::String (instPack + 1), juce::String ((int) instCatalogo.size()));
    }
    g.drawFittedText (pie, inner.removeFromTop (40), Lang::start (juce::Justification::top), 2, 1.0f);
}

void MainComponent::paintManualBody (juce::Graphics& g)
{
    auto r = manualBody.getLocalBounds().reduced (Metrics::sm, 0);
    r.removeFromTop (Metrics::sm);

    //  SE RECORRE LA TABLA, no una cuenta escrita al lado.
    //
    //  Aqui habia un `kManualChapters = 9` declarado en el .h mientras la
    //  tabla tenia diez filas y manualContentHeight las recorria todas: o sea
    //  que SI ALGO NO SUENA estaba traducido a los cuatro idiomas, reservaba
    //  su alto en el desplazamiento y no se pintaba NUNCA. La misma regla
    //  escrita dos veces, que es el fallo mas repetido de esta casa - y aqui
    //  no lo veia ninguna de las ocho reglas del banco, porque un capitulo que
    //  no se dibuja no es un componente. El comentario de manualContentHeight
    //  ya decia que las dos funciones tienen que recorrer «la misma tabla con
    //  las mismas alturas»; una de las dos no lo hacia.
    int c = -1;
    for (const auto& ch : kManual)
    {
        ++c;

        //  El titulo del capitulo con su filete, igual que las secciones de
        //  las fichas: asi el manual se lee como parte de la misma maquina.
        auto band = r.removeFromTop (kManualTitleH);
        //  El titulo se para antes de su ENSENAMELO, por el lado en el que
        //  este: en arabe la tapa va a la izquierda.
        if (auto* ver = guiaVerBtns[c])
            if (ver->isVisible())
                band = antesDe (band.translated (0, 0), *ver);
        const auto secText = T (ch.title);
        g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
        g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.22f));
        //  Apuntado para el banco: es lo unico que hace que «cuantos capitulos
        //  se dibujan» sea una cifra y no una lectura. Ver Tests/plano.py.
        //
        //  EN DOS RENGLONES, Y NO APRETADO. Desde que cada capitulo lleva su
        //  ENSENAMELO el titulo tiene media banda: en 280x653 «GRABAR Y
        //  REMUESTREAR» pedia 138 px con 120, y otros cinco igual. Se tapaba
        //  condensando; con la escala de la tanda 33 pide 172 sobre los mismos
        //  120 y condensar ya no alcanza -salia CORTADO en once titulos entre
        //  las dos lenguas largas-.
        //
        //  La banda es `kManualTitleH`, o sea `Metrics::btn` = 44 px: caben dos
        //  renglones de sobra, asi que el segundo no cuesta un pixel de alto.
        //  Y un titulo de capitulo es lo unico de esta ficha que NO se puede
        //  dejar caer -es el indice-, asi que la salida es partirlo, que es
        //  ademas como se lee un titulo largo en cualquier indice de papel.
        apunta (g, band, secText, "capitulo", Metrics::apretonAyuda, 2);
        g.drawFittedText (secText, band, Lang::start(), 2, Metrics::apretonAyuda);

        const float tw = juce::GlyphArrangement::getStringWidth (
                             ZatiColours::labelFont (Metrics::fMeta, 0.22f), secText);
        const float ly = (float) band.getCentreY() + 1.0f;
        g.setColour (ZatiColours::ink.withAlpha (0.18f));
        //  El filete sale por el lado por el que se lee, no siempre por la
        //  derecha: en arabe la linea va al reves y un filete a la derecha
        //  cruzaria por encima del titulo.
        auto ruleRow = band;
        const auto rule = Lang::takeEnd (ruleRow, juce::jmax (0, band.getWidth() - (int) tw - 8));
        g.fillRect ((float) rule.getX(), ly, (float) rule.getWidth(), 1.0f);

        //  EL CAPITULO DE GESTOS pinta la tabla de la pagina AYUDA -la misma,
        //  no una copia-: el gesto y lo que hace, en un renglon.
        if (ch.gestos)
            for (const auto& gf : kGestos)
            {
                auto row = r.removeFromTop (kManualLineH);
                auto dot = Lang::takeStart (row, 14);
                g.setColour (Zati::colour (c).withAlpha (0.9f));
                g.fillEllipse ((float) dot.getX() + 2.0f, (float) dot.getCentreY() - 2.5f, 5.0f, 5.0f);
                g.setColour (ZatiColours::ink.withAlpha (0.92f));
                g.setFont (ZatiColours::monoFont (Metrics::fBody));
                //  Y APUNTADOS, que es lo que faltaba. El CUERPO de la guia
                //  -sus dieciocho capitulos y la tabla de gestos que repite-
                //  se dibujaba a pelo, sin pasar por `apunta`, asi que no salia
                //  en el volcado de rotulos: la pantalla cuyo trabajo entero es
                //  explicar la app era la unica cuyo texto el banco no podia
                //  medir. Es el mismo argumento por el que las dieciseis
                //  cadenas de la pagina AYUDA se apuntaron en la tanda 30.
                //  `pide` en CERO porque son dos lineas: el ancho de la cadena
                //  entera no dice si se lee.
                //  Y `lineas` en UNO, que no es lo mismo: en el volcado
                //  `lineas` son BANDAS -es lo que `ANATOMIA` multiplica por el
                //  token del papel, ver Tests/maqueta.md- y esto es UNA banda
                //  de `kManualLineH` dentro de la cual `drawFittedText` puede
                //  partir en dos. Puesto a dos, el contrato pedia 60 px para
                //  una banda de 30 y salieron 3060 incumplimientos.
                const auto gtxt = T (gf.how) + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + T (gf.what);
                auto gcaja = row.reduced (Metrics::aireTapa, 0);
                apunta (g, gcaja, gtxt, "gesto", 0.0f, 1, 1.0f);
                g.drawFittedText (gtxt, gcaja, Lang::start(), 2, 1.0f);
            }

        for (const char* line : ch.lines)
        {
            if (line == nullptr) continue;
            auto row = r.removeFromTop (kManualLineH);

            //  El punto de color del capitulo, delante de cada linea: es lo
            //  unico que hace que un capitulo se vea como un bloque cuando lo
            //  que hay debajo es una lista de frases sueltas.
            auto dot = Lang::takeStart (row, 14);
            g.setColour (Zati::colour (c).withAlpha (0.9f));
            g.fillEllipse ((float) dot.getX() + 2.0f, (float) dot.getCentreY() - 2.5f, 5.0f, 5.0f);

            g.setColour (ZatiColours::ink.withAlpha (0.92f));
            g.setFont (ZatiColours::monoFont (Metrics::fBody));
            //  Ver el bloque de arriba: el cuerpo de la guia tambien se apunta.
            //  Con papel PROPIO -`parrafo`- y no `dato`: `dato` es el renglon
            //  de ayuda de una ficha y el contrato lo ata a `bandaSubtitulo`
            //  (14), asi que prestarselo al cuerpo de la guia -que vive en
            //  bandas de `kManualLineH`- saco 3060 ANATOMIA de golpe.
            const auto ltxt = guiaTexto (line);
            auto lcaja = row.reduced (Metrics::aireTapa, 0);
            apunta (g, lcaja, ltxt, "parrafo", 0.0f, 1, 1.0f);
            g.drawFittedText (ltxt, lcaja, Lang::start(), 2, 1.0f);
        }

        r.removeFromTop (kManualGap);
    }
}

void MainComponent::paintManualSheetContent (juce::Graphics& g)
{
    if (manualSheet.sheetBounds.isEmpty()) return;

    auto inner = manualSheet.areaContenido();
    //  Se para antes del boton de cerrar, como todas las demas fichas - y por
    //  el lado en el que ESTE, que en arabe es el izquierdo.
    //  ¿HAY SUBTITULO? SE PREGUNTA ANTES DE COLOCAR EL TITULO, que es lo que
    //  hace `altoCabecera` en las otras dos fichas que tienen segunda linea.
    //  Aqui estaba escrito a mano -`bandaTitulo + bandaSubtitulo` siempre- y
    //  desde que el subtitulo se cae donde no cabe, la cabecera reservaba dos
    //  lineas para una: `CABECERA` lo canto en 360x640 y 280x653.
    //
    //  La banda se consume IGUAL cuando no se dibuja: los capitulos de abajo
    //  los coloca `resized()` con sus ENSENAMELO, asi que subirlos dieciocho
    //  pixeles dejaria cada titulo separado de su tapa.
    const auto guiaSub = T ("lo que hay que saber, en %1 capitulos",
                            Lang::ltr (juce::String (kManualChapterCount)));
    bool hayGuiaSub = false;
    {
        auto sonda = antesDe (inner.withHeight (Metrics::bandaSubtitulo)
                                   .translated (0, Metrics::bandaTitulo),
                              manualCloseButton);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        hayGuiaSub = cabeEntero (g, sonda, guiaSub, Metrics::apretonAyuda);
    }
    const int cabGuia = altoCabecera (hayGuiaSub);

    auto titleRow = antesDe (centraEnRenglon (inner.removeFromTop (Metrics::bandaTitulo), cabGuia),
                             manualCloseButton);

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, antesDe (titleRow, manualCloseButton), T ("GUIA"), "titulo", true);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    //  EL NUMERO SALE DE LA TABLA, no de la frase.
    //
    //  Decia «en ocho capitulos» escrito a mano - en el rotulo, en la fila de
    //  Lang y en cuatro comentarios - con una tabla de diez. Un numero dentro
    //  de una frase traducida es la unica clase de constante que no se puede
    //  contrastar leyendo el codigo de al lado, asi que se interpola: el dia
    //  que entre un capitulo, la frase se entera sola en los cuatro idiomas.
    //  Y en LTR, que es la regla de la casa para las cifras latinas en arabe.
    //
    //  Apuntado y recortado antes de la x, como el titulo: se dibuja con
    //  drawText y no era un componente, asi que no lo veia nadie.
    //
    //  Y YA NO SE APRIETA: SE CAE. Se dibujaba al 0.85 porque «pedia 206 px
    //  con 181 en 280x653», y con la escala de la tanda 33 pide 227 con los
    //  mismos 181, o sea que el apreton ya no tapaba el agujero: salia
    //  APRETADO **y** CORTADO a la vez. Condensar un cuarto para que quepa
    //  media frase es lo peor de las dos salidas. Esta linea no lleva ningun
    //  dato que no se vea -la GUIA esta abierta delante- asi que donde no
    //  cabe entera no sale, que es la misma escalera de `pintaAyuda`,
    //  BANCO, PADS y la cabecera de la cara.
    const auto subRow = antesDe (centraEnRenglon (inner.removeFromTop (Metrics::bandaSubtitulo), cabGuia),
                                 manualCloseButton);
    if (hayGuiaSub)
        pintaTitulo (g, subRow, guiaSub, "subtitulo", false, Metrics::apretonAyuda);
}

// Build the chips from what THIS device actually offers. Nothing is
// hardcoded: a phone that only does 48 kHz shows one clock, and the burst
// sizes are the ones the driver will really accept.
//  LA PAGINA DE MIDI. Dos rotulos, y la unica cifra que hace falta saber para
//  enchufar algo: que nota manda cada pad.
void MainComponent::paintMidiPage (juce::Graphics& g, juce::Rectangle<int> area)
{
    //  Los rotulos de los dos bloques, sobre sus tapas. Se pintan desde las
    //  posiciones que dejo resized(), que es de donde salen todas las medidas
    //  de esta cara.
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
    g.setColour (ZatiColours::textOn (ZatiColours::chassisTop).withAlpha (0.80f));

    auto label = [&g] (juce::Rectangle<int> ctrl, const juce::String& text)
    {
        if (ctrl.isEmpty()) return;
        //  El ancho es el del TEXTO y no el de la tapa de debajo: a 360 la tapa
        //  es mas corta y salia «RECIBIR NOTAS D» (visual#16).
        const int pide = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text)) + 2;
        g.drawText (text, ctrl.withY (ctrl.getY() - Metrics::bandaSubtitulo)
                              .withHeight (Metrics::bandaSubtitulo)
                              .withWidth (juce::jmax (ctrl.getWidth(), pide)),
                    juce::Justification::centredLeft, false);
    };
    label (midiOutBtn.getBounds(), T ("MANDAR NOTAS A"));
    label (midiInBtn.getBounds(),  T ("RECIBIR NOTAS DE"));
    //  Y el tercero, con su fila de chips. Sin rotulo, dos tapas sueltas que
    //  ponen PADS y TECLADO no dicen de que son: es el mismo fallo que ya
    //  costo que «MODO» nombrara a una sola de dos tapas.
    label (midiModoRowArea, T ("LEER LO QUE ENTRA COMO"));

    if (area.isEmpty()) return;

    //  Y la unica cifra que hace falta: sin ella hay que adivinar por que el
    //  modulo de al lado toca la nota equivocada.
    g.setColour (ZatiColours::textOn (ZatiColours::chassisTop).withAlpha (0.80f));
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, false));
    //  Y DICE EL MAPA QUE ESTA PUESTO, no uno de los dos. Este renglon contaba
    //  el de PADS siempre, y con TECLADO elegido diria justo lo contrario de
    //  lo que la maquina hace.
    g.drawFittedText (midi.getModo() == MidiIo::Modo::Teclado
                          ? T ("El teclado toca el pad elegido. La nota %1 suena a su afinacion.",
                               Lang::ltr (juce::String (MidiIo::kNotaRaiz)))
                          : T ("El pad 1 es la nota %1, y de ahi hacia arriba. Canal %2.",
                               Lang::ltr (juce::String (MidiIo::kBaseNote)),
                               Lang::ltr (juce::String (midi.getChannel()))),
                      area, juce::Justification::centredLeft, 2, 1.0f);
}

//  EL CHIP DE UN CANAL: su icono -de la tabla o dibujado- o su numero.
void MainComponent::pintaChipCanal (juce::Graphics& g, int c, juce::Rectangle<int> chip, bool lleno)
{
    const auto frag = ZatiColours::conRotulo (Zati::colour (c));
    g.setColour (lleno ? frag : ZatiColours::markOn (ZatiColours::chassisTop, 0.20f));
    g.fillRect (chip);
    const auto tinta = lleno ? ZatiColours::textOn (frag)
                             : ZatiColours::inkDim;
    const int ico = canIcono[(size_t) c];
    const auto caja = chip.toFloat().reduced (2.0f);
    if (ico == kIconoDibujo && ! canDibujo[(size_t) c].isEmpty())
    {
        Iconos::Trazo t; t.linea = canDibujo[(size_t) c];
        Iconos::dibujaTrazo (g, t, caja, tinta);
        return;
    }
    if (ico >= 0 && ico < (int) Iconos::Id::kNum && (Iconos::Id) ico != Iconos::Id::ninguno)
    {
        Iconos::dibuja (g, (Iconos::Id) ico, caja, tinta);
        return;
    }
    g.setColour (tinta);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
    g.drawText (juce::String (c + 1).paddedLeft ('0', 2), chip, juce::Justification::centred);
}

//  LA TAPA DE UN CANAL: el chip y, al lado, el nombre que se le puso o, sin
//  el, la CUENTA DE PADS -cuantos le entran-, que es lo que separa un canal
//  vacio de uno que suena y no se oye. Las mismas medidas que tenia pintado
//  en la fila: el chip a cuatro del borde del fader y el nombre a seis.
void MainComponent::pintaRotuloCanal (juce::Graphics& g, int c, juce::Rectangle<int> r, bool abajo)
{
    int cuenta = 0;
    //  Y UN PAD SIN CANAL NO CUENTA EN NINGUNA TIRA: `tieneCanal` y no un
    //  `jlimit`, que clampaba el centinela al canal 31.
    for (int p = 0; p < kNumPads; ++p)
        if (padHasSample[(size_t) p] && engine.getPadCanal (p) == c) ++cuenta;
    const bool has = cuenta > 0;
    if (auto* rot = canRotulos[c]) rot->padsPintados = cuenta;

    if (abajo)
    {
        g.setColour (ZatiColours::ink.withAlpha (0.08f));
        g.fillRect (r);
    }

    const auto fila = r.reduced (0, Metrics::aireTapaDensa);
    const int  aireChip = fila.getHeight() >= 24 ? 4 : 1;      // como en la fila de un pad
    const bool estrecha = r.getWidth() < 76;
    const auto chip = juce::Rectangle<int> (r.getX() + (estrecha ? 2 : 4), fila.getY() + aireChip,
                                            estrecha ? 19 : 22, juce::jmax (8, fila.getHeight() - 2 * aireChip));
    pintaChipCanal (g, c, chip, has);

    const auto& nombre = canNombre[(size_t) c];
    g.setColour (has || nombre.isNotEmpty() ? ZatiColours::ink.withAlpha (0.8f) : ZatiColours::inkDim.withAlpha (0.5f));
    const int nameX = chip.getRight() + (estrecha ? 5 : 6);
    const auto dice = nombre.isNotEmpty() ? nombre
                                          : engine.recibeEnvios (c) ? T ("RETORNO")   // efectos#rutas: a quien le mandan hace de retorno
                                          : has ? padsTexto (cuenta)
                                                : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
    const int ancho = juce::jmax (24, r.getRight() - nameX);
    g.setFont (ZatiColours::encajada (ZatiColours::monoFont (Metrics::fMeta), dice, (float) ancho));
    g.drawText (dice, nameX, fila.getY(), ancho, fila.getHeight(), Lang::start(), true);
}

//  LA FICHA DEL CANAL: el titulo, que dice que canal se esta cambiando.
void MainComponent::paintCanalNombreContent (juce::Graphics& g)
{
    if (canNomSheet.sheetBounds.isEmpty() || canNomTituloBanda.isEmpty()
        || ! juce::isPositiveAndBelow (canEditado, kNumCanales)) return;
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Dibujando, el titulo SIGUE diciendo de que canal es, en mayusculas como
    //  todas las fichas: «Dibuja con el dedo» perdia el canal y era el unico
    //  titulo en minusculas de la app. El lienzo ya dice que se dibuja.
    const auto tituloCanal = T ("CANAL %1", Lang::ltr (juce::String (canEditado + 1)));
    pintaTitulo (g, canNomTituloBanda,
                 canDibujando ? tituloCanal + " " + juce::String::fromUTF8 ("\xc2\xb7") + " " + T ("DIBUJAR")
                              : tituloCanal,
                 "titulo", true);
}

//  efectos#rutas: LOS CABLES DEL CANAL ELEGIDO, por el canalon a la derecha de los knobs: los que salen, de su color y del grueso de su nivel; los que le entran, en tenue. Un canal del otro banco sale por el borde.
void MainComponent::pintaCablesEnvio (juce::Graphics& g)
{
    if (! juce::isPositiveAndBelow (canalActual, kNumCanales) || canEnvios.size() < kNumCanales) return;
    const int alto = mixRows.getHeight();
    auto punta = [&] (int c, int otro) -> juce::Point<float>
    {
        const auto b = canEnvios[c]->getBounds();
        if (! b.isEmpty()) return b.getCentre().toFloat();   // mesa#punta: el cable acaba EN el knob, no a su lado
        const auto o = canEnvios[otro]->getBounds();
        return { (float) o.getRight(), c < canBank * kPadsPerBank ? 0.0f : (float) alto };
    };
    auto cable = [&] (int a, int b, float v, float alfa)
    {
        if (canEnvios[a]->getBounds().isEmpty() && canEnvios[b]->getBounds().isEmpty()) return;
        const auto p0 = punta (a, b), p1 = punta (b, a);
        const float hueco = (float) (Metrics::hit + Metrics::halfGap);
        const float panza = juce::jmin (hueco - 6.0f, 8.0f + 0.25f * std::abs (p1.y - p0.y));
        //  mesa#punta: sale y entra por el centro del knob, que lo tapa; la curva va por el canalon de su derecha.
        const float sale = (float) canEnvios[a]->getWidth() * 0.5f, entra = (float) canEnvios[b]->getWidth() * 0.5f;
        juce::Path cam;
        cam.startNewSubPath (p0);
        cam.cubicTo (p0.x + sale + panza, p0.y, p1.x + entra + panza, p1.y, p1.x, p1.y);
        //  efectos#rutas: el cable entero del color del canal que manda, llegue a quien llegue: asi se sabe de donde viene cada envio.
        const auto deA = Zati::colour (a).withAlpha (alfa);
        g.setColour (deA);
        g.strokePath (cam, juce::PathStrokeType (2.0f + 2.5f * v, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        //  mesa#punta: sin bolas sueltas al lado; el que manda no tiene knob y su punto queda donde iria.
        if (! canEnvios[a]->isVisible())
        {
            g.setColour (deA);
            g.fillEllipse (p0.x - 6.0f, p0.y - 6.0f, 12.0f, 12.0f);
        }
    };
    //  mesa#gira: en reposo nada de cables; el que manda dice ENVIA y cada knob cargado lleva «← 03».
    const auto deA = Zati::colour (canalActual);
    const auto ks = canEnvios[canalActual]->getBounds();
    if (! ks.isEmpty())
    {
        g.setColour (deA);
        g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
        g.drawText (T ("ENVIA"), ks.expanded (Metrics::halfGap, 0), juce::Justification::centred, false);
    }
    const juce::String rotulo = juce::String::fromUTF8 ("\xe2\x86\x90 ") + juce::String (canalActual + 1).paddedLeft ('0', 2);
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.10f));
    for (int d = 0; d < kNumCanales; ++d)
    {
        if (d == canalActual || d == envioGira || ! canEnvios[d]->isVisible() || engine.getCanalEnvio (canalActual, d) <= 0.0f) continue;
        const auto b = canEnvios[d]->getBounds();
        g.setColour (deA);
        g.drawText (rotulo, juce::Rectangle<int> (b.getRight(), b.getY(), Metrics::hit + Metrics::halfGap, b.getHeight()),
                    juce::Justification::centredLeft, false);
    }
    if (juce::isPositiveAndBelow (envioGira, kNumCanales) && envioGira != canalActual)
        cable (canalActual, envioGira, engine.getCanalEnvio (canalActual, envioGira), 0.95f);
}


//  The chip and the name belong to the ROW, so they are painted by the panel
//  the rows live in - in its coordinates, which scroll with them. Painted on
//  the sheet behind the sliders, as they were, they stayed put while the
//  strips moved and every channel ended up wearing another channel's name.
void MainComponent::paintMixRows (juce::Graphics& g)
{
    //  LA PAGINA DE CANALES: el mismo chip y el mismo renglon, con la CUENTA DE
    //  PADS donde un pad lleva su nombre. Un canal no tiene nombre que enseñar
    //  y si tiene algo que decir de si mismo — cuantos le entran, que es lo que
    //  separa un canal vacio de uno que suena y no se oye.
    //  Y EL CHIP Y EL NOMBRE DE CADA CANAL los pinta su tapa, que es lo que
    //  se aprieta: ver RotuloCanal y pintaRotuloCanal.
    if (mixPage == mixPageCanales)
    {
        if (mixEnvios) pintaCablesEnvio (g);
        return;
    }

    //  Only the bank on show. Painting all sixty-four drew the chip, number and
    //  name of forty-eight strips whose sliders are hidden - at whatever
    //  coordinates they were left holding - straight over the sixteen in front.
    for (int i = mixBank * kPadsPerBank; i < (mixBank + 1) * kPadsPerBank; ++i)
    {
        if (mixFaders[i] == nullptr) continue;
        const auto fr = mixFaders[i]->getBounds();
        const auto frag = ZatiColours::conRotulo (Zati::colour (padZati[(size_t) i]));
        const bool has = padHasSample[(size_t) i];

        //  En la fila baja el chip es la fila entera: con el aire de la alta le quedaban ocho pixeles a una cifra de quince.
        const int aireChip = fr.getHeight() >= 24 ? 4 : 0;
        const bool estrecha = fr.getX() - mixRowX[(size_t) i] < 76;
        auto chip = juce::Rectangle<int> (mixRowX[(size_t) i] + (estrecha ? 2 : 4), fr.getY() + aireChip,
                                          estrecha ? 19 : 22, fr.getHeight() - 2 * aireChip);
        //  El chip de un canal sin sonido: marca medida contra la tarjeta, no
        //  el borde de la placa de pads - que en carcasa oscura sale mas claro
        //  que el fondo y hace que un canal vacio destaque mas que uno cargado.
        g.setColour (has ? frag : ZatiColours::markOn (ZatiColours::chassisTop, 0.20f));
        g.fillRect (chip);
        g.setColour (has ? ZatiColours::textOn (frag)
                         : ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2), chip, juce::Justification::centred);

        g.setColour (has ? ZatiColours::ink.withAlpha (0.8f) : ZatiColours::inkDim.withAlpha (0.5f));
        //  The name gets everything between its colour chip and the fader,
        //  rather than a fixed 40 px that left a gap on one side and cut the
        //  name to eight characters on the other.
        const int nameX = chip.getRight() + (estrecha ? 5 : 6);
        const auto nombre = has && padName[(size_t) i].isNotEmpty() ? padName[(size_t) i].toUpperCase()
                                                                    : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
        const int anchoNombre = juce::jmax (24, fr.getX() - (estrecha ? 3 : 6) - nameX);
        g.setFont (ZatiColours::encajada (ZatiColours::monoFont (Metrics::fMeta), nombre, (float) anchoNombre));
        g.drawText (nombre, nameX, fr.getY(), anchoNombre, fr.getHeight(), Lang::start(), true);
    }
}

void MainComponent::paintMixSheetContent (juce::Graphics& g)
{
    if (mixSheet.sheetBounds.isEmpty()) return;

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  POR T() Y NO A MANO, que era la unica ficha cuyo titulo no se traducia.
    //
    //  La tabla tiene las dos filas -MIX vale MEZCLA en espanol, SOLO ACTIVO
    //  vale SOLO ACTIVE- y la PESTANA que abre esta ficha ya usa T("MIX"): o
    //  sea que tocabas MEZCLA y aterrizabas en una tarjeta titulada MIX, y en
    //  chino y en arabe se quedaba en MIX pasara lo que pasara.
    //
    //  No lo veia ningun banco: el titulo se PINTA, y las seis reglas de
    //  expo.py recorren el arbol de COMPONENTES. Un rotulo dibujado no es un
    //  componente y por eso llevaba aqui desde el principio.
    {
        //  Y APARTANDOSE DE LAS DOS TAPAS DEL RENGLON, no solo de la cruz.
        //
        //  `antesDe (…, mixCloseButton)` dejaba el titulo pasando por debajo
        //  del interruptor CANALES/PADS, que vive en este mismo renglon desde
        //  que salio de la fila de chips. Con el titulo CORTO no se notaba;
        //  con el largo -«MIX · 64 PADS SIN CANAL», que es el titulo normal de
        //  un proyecto recien abierto- si: expo lo canto dos veces en tres
        //  tandas, en 280x653/zh y en 360x640/en, y las dos veces era el mismo
        //  rotulo debajo de la misma tapa. `dejaSitio` pregunta por el HUECO
        //  mas ancho del renglon, que es lo que no se cierra sobre si mismo al
        //  encadenar -ver su comentario-.
        const auto caja = dejaSitio (centraEnRenglon (mixSheet.sheetBounds
                                         .reduced (Metrics::margenFichaX, Metrics::margenFichaY)
                                         .removeFromTop (Metrics::bandaTitulo)),
                                     { &mixCloseButton, &mixPadsBtn, &mixVistaBtn });
        //  Y EN CANALES, CUANTOS PADS NO ESTAN EN NINGUNA TIRA.
        //
        //  La tira ya dice lo suyo -la cuenta de los que le entran, o una raya
        //  si no le entra ninguno- y eso esta bien. Lo que no decia nadie es el
        //  OTRO lado, y desde que un pad nace sin canal es el caso normal: se
        //  abre un proyecto, se va a la mesa y son treinta y dos tiras con una
        //  raya cada una y ni una pista de donde estan los sonidos.
        //
        //  Va en el TITULO y no en una fila propia: la mesa es la pantalla del
        //  reparto entero, asi que la cifra pertenece a su cabecera, y ahi
        //  cuesta cero pixeles de mueble. Es ademas el patron que esta misma
        //  linea ya tiene con SOLO ACTIVO — el titulo dice lo que hay que saber
        //  antes de mirar las filas.
        //
        //  Y solo en CANALES: en la pagina de PADS cada tira ES un pad, asi que
        //  «cuantos estan fuera» no es una pregunta de esa pantalla.
        //  Y LA CUENTA SE CAE DEL TITULO CUANDO NO CABE, en vez de salir
        //  cortada. «MEZCLA · 64 PADS SIN CANAL» pide 197 px y en 280x653 el
        //  hueco del renglon son 101: con la banda ya apartada de las dos
        //  tapas, lo que antes se pintaba ENCIMA del interruptor ahora se
        //  pintaria A MEDIAS, y un rotulo cortado miente igual. Se prueban las
        //  tres formas de mas a menos y se pinta la primera que entra; la
        //  ficha `mixsc` del volcado existe para que esto lo mida el banco y
        //  no una corrida de cada 2304.
        auto cabe = [&g, &caja] (const juce::String& t)
        {
            const auto f = ZatiLookAndFeel::cabeEn (g.getCurrentFont(), t, caja.getWidth());
            return juce::GlyphArrangement::getStringWidth (f, t) <= (float) caja.getWidth();
        };
        auto txt = tituloMesa();
        if (! cabe (txt)) txt = tituloMesa (false, true);
        if (! cabe (txt)) txt = tituloMesa (false, false);
        mixTituloPintado = txt;
        pintaTitulo (g, caja, txt);
    }
}

//  El titulo de la mesa en un sitio: lo pinta `paintMixSheetContent` y lo
//  compara `refreshMixStrip`, que solo repinta la cabecera si cambia.
juce::String MainComponent::tituloMesa (bool conCuenta, bool conSolo)
{
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    juce::String txt = T ("MIX");
    if (conSolo && engine.anySolo()) txt += "  " + dot + "  " + T ("SOLO ACTIVO");
    if (conCuenta && mixPage == mixPageCanales)
    {
        int fuera = 0;
        for (int p = 0; p < kNumPads; ++p)
            if (padHasSample[(size_t) p] && ! AudioEngine::tieneCanal (engine.getPadCanal (p)))
                ++fuera;
        if (fuera > 0)
            txt += "  " + dot + "  " + padsTexto (fuera) + " " + T ("SIN CANAL");
    }
    return txt;
}

// ============================================================================
//  LA PORTADA DEL ARRANQUE: la cara no se enseña hasta que ha dejado de moverse.
//
//  «Cuando abres la app hace un ajuste a la pantalla», y es verdad. Con
//  targetSdk 36 la app va EDGE TO EDGE -la ventana es la pantalla entera y la
//  barra de estado y la pastilla de gestos se pintan encima- asi que la cara
//  tiene que restarse esos margenes. Y en el constructor no se pueden pedir:
//  View.getRootWindowInsets() no contesta hasta que la vista esta enganchada a
//  una ventana, asi que SystemInsets::get() devuelve CERO y el primer fotograma
//  sale con la cara debajo del reloj.
//
//  El ajuste llegaba en el primer o segundo latido -60 ms por tick- cuando
//  refreshSystemInsets veia que el numero habia cambiado y llamaba a resized().
//  Y el splash del sistema NO lo tapa, por diseno: Android lo retira en cuanto
//  la app dibuja su primer fotograma, que es precisamente el que va sin
//  ajustar. La barra «Iniciando» tampoco: es una BANDA, no un velo.
//
//  Asi que la cara no se enseña hasta que sus numeros son los definitivos, y
//  mientras tanto se pinta el chasis con la marca — el MISMO dibujo sobre el
//  MISMO fondo que el splash del sistema (el workflow ya comprueba que el color
//  del tema es el chasis de la carcasa de fabrica), asi que la entrega se lee
//  como una sola pantalla en vez de como tres.
//
//  Lo que NO se promete es que la marca salga al mismo tamano que el icono del
//  splash: ese lo decide Android en dp y desde aqui no se sabe. Lo que se
//  promete es el mismo dibujo sobre el mismo fondo.
void MainComponent::paintOverChildren (juce::Graphics& g)
{
    //  LOS CONTORNOS DE DIAGNOSTICO, y AQUI y no en `paint`: `paint` del padre
    //  corre ANTES que el de los hijos, asi que un contorno dibujado alli
    //  quedaria debajo de todas las tapas y no se veria ni uno. Esta es la
    //  unica pasada que corre cuando ya esta todo pintado.
    //
    //  Y delante del `caraLista`, que devuelve antes de tiempo en cuanto la
    //  cara esta lista: dejarlo detras habria dado una lamina en blanco en las
    //  cincuenta y cuatro fichas y contornos solo en la portada del arranque.
    //  Ver UiAudit::contornos, que es un `if` que sale cuando la variable no
    //  esta puesta.
    UiAudit::contornos (g, *this);

    if (caraLista) return;

    pintaPortada (g);

    //  Y ESTO ES LO QUE DESBLOQUEA LA SESION. restoreSession() bloquea el hilo
    //  de mensajes -restaurar sintetiza, y llenar un banco de instrumentos son
    //  1238 ms medidos- asi que lanzarla antes de que la portada llegue a la
    //  pantalla la dejaria congelada sin nada dibujado. Ver timerCallback.
    portadaPintada = true;
}

//  EL TITULO DE LA REJILLA DE CANALES, que dice a que canal va el pad que se
//  esta editando: sin el, dieciseis cifras iguales no dicen de que hablan.
void MainComponent::paintCanalPickContent (juce::Graphics& g)
{
    if (canalSheet.sheetBounds.isEmpty()) return;

    auto inner = canalSheet.areaContenido();
    auto titulo = antesDe (centraEnRenglon (inner.removeFromTop (Metrics::hit)
                                                 .withHeight (Metrics::bandaTitulo)),
                           canalCloseBtn, Metrics::sm);

    const int sp = juce::jmax (0, selectedPad);
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titulo,
                 T ("PAD %1", Lang::ltr (juce::String (sp + 1))) + "  "
                   + juce::String::charToString ((juce::juce_wchar) 0x00B7) + "  " + T ("CANAL"),
                 "titulo", true);
}

void MainComponent::paintPadPickContent (juce::Graphics& g)
{
    if (padPickSheet.sheetBounds.isEmpty()) return;

    auto inner = padPickSheet.areaContenido();
    //  El titulo se aparta de la cruz por `antesDe`, que decide el lado
    //  comparando los CENTROS. Estaba escrito a mano preguntando por el idioma,
    //  que es la cuenta que ya se arreglo seis veces y luego cinco mas: quien
    //  sabe donde esta la tapa es la tapa, no la lengua.
    auto titulo = antesDe (centraEnRenglon (inner.removeFromTop (Metrics::hit)
                                                 .withHeight (Metrics::bandaTitulo)),
                           padPickCloseBtn, Metrics::sm);

    const int sp = juce::jmax (0, selectedPad);
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titulo,
                 T ("PAD %1", juce::String (sp + 1))
                   + (padName[(size_t) sp].isNotEmpty() ? "  " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + "  " + padName[(size_t) sp] : juce::String()),
                 "titulo", true);
}

//  EL TITULO DEL MENU DE UNA RANURA. La banda la publica `resized()` y no se
//  calcula aqui: es la tercera vez que esta casa lo paga -el titulo de
//  INSTRUMENTOS, el nombre de su pack y su pie se pintaban desde la TARJETA y
//  se maquetaban desde el CUERPO, noventa pixeles de diferencia- y la regla
//  quedo escrita: la banda la publica el maquetado.
void MainComponent::paintRanuraContent (juce::Graphics& g)
{
    if (ranuraSheet.sheetBounds.isEmpty() || ranuraTituloBanda.isEmpty()) return;

    auto titulo = ranuraTituloBanda;

    //  Se aparta de la cruz por el lado que toque: en arabe el texto se va a
    //  la derecha, que es donde takeEnd la ha puesto. `antesDe` decide el lado
    //  comparando los CENTROS, que es lo que costo once hallazgos el dia que
    //  se escribio `setRight` a mano seis veces.
    titulo = antesDe (titulo, ranuraCloseBtn.getBounds());

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titulo, T ("RANURA %1", juce::String (ranuraEditada + 1)),
                 "titulo", true);

    //  LAS SEIS FAMILIAS, sobre sus seis filas.
    //
    //  Pintadas y no componentes, igual que las cuatro del menu de
    //  instrumentos: un rotulo que solo se lee no necesita ser una tapa, y
    //  siendolo le quitaria ancho a las cinco que si se tocan.
    //
    //  Y CON SU TINTA PUESTA, `inkDim` y no `ink`: el nombre de familia va por
    //  debajo del titulo de la ficha, y dos rotulos con el mismo peso en la
    //  misma tarjeta se leen como dos titulos y no como titulo y subtitulo.
    //
    //  Las bandas vienen vacias cuando la rejilla no sale a cinco columnas,
    //  que es cuando una fila deja de ser una familia y el rotulo mentiria.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.16f));
    for (int cat = 0; cat < kFxCategorias; ++cat)
    {
        const auto banda = ranuraCatArea[(size_t) cat];
        if (banda.isEmpty()) continue;
        pintaTitulo (g, banda, T (categoriasFx()[cat]), "seccion", true);
    }
}

//  EL TITULO DICE DE QUE EFECTO SON Y CUAL LLEVA PUESTO -«EQ · SONRISA»-,
//  porque los seis nombres de un tipo no dicen de cual son y el mismo nombre
//  aparece en dos tipos distintos: «SUAVE» esta en CMP, en DSS, en PHA y en
//  WAH. Y el puesto al lado, que es la unica forma de que la lista diga donde
//  estas sin tener que leer las seis tapas.
void MainComponent::paintPresetContent (juce::Graphics& g)
{
    if (presetSheet.sheetBounds.isEmpty() || presetTituloBanda.isEmpty()) return;
    if (! juce::isPositiveAndBelow (presetEditado, kNumFx)) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    auto titulo = antesDe (presetTituloBanda, presetCloseBtn.getBounds());

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titulo,
                 T (nombreLargoFx (presetEditado)) + "  " + dot + "  "
                   + fxPresetNombre (presetEditado),
                 "titulo", true);
}

//  EL TITULO DICE LA BANDA Y SU FRECUENCIA -«EQ · BANDA 3 · 1.0 kHz»- porque
//  las cinco se parecen y el numero solo no dice cual estas tocando. Se aparta
//  de la cruz con `antesDe`, que decide el lado comparando los CENTROS: en
//  arabe la x esta a la izquierda y un `setRight` a mano no recorta nada.
//  LA FICHA DE MANDOS. El titulo dice DE QUE son -el efecto, el pad o el
//  instrumento-, el renglon de ayuda dice el gesto, y cada mando lleva su
//  nombre encima: en tinta de acento y con su numero los que estan en el
//  plato, que es la unica forma de ver la eleccion sin salir de la ficha.
void MainComponent::paintMandosContent (juce::Graphics& g)
{
    if (mandosSheet.sheetBounds.isEmpty() || mandosTituloBanda.isEmpty()) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    juce::String titulo;
    if (platoModo == ModoPlato::fx)
        titulo = juce::String (fxDefs[juce::jlimit (0, kNumFx - 1, focusedFx)].name);
    else
        titulo = T ("PAD %1", Lang::ltr (juce::String (selectedPad + 1)));
    titulo << " " << dot << " " << T ("MANDOS");

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, antesDe (mandosTituloBanda, mandosCloseBtn.getBounds()), titulo, "titulo", true);

    if (! mandosAyudaBanda.isEmpty())
    {
        pintaAyuda (g, mandosAyudaBanda, T ("TOCA UN MANDO PARA LLEVARLO AL PLATO"),
                    juce::Justification::centred);
    }

    Destino enPlato[3] = { destinoPlato (0), destinoPlato (1), destinoPlato (2) };
    for (int i = 0; i < mandosFicha.size() && i < mandosFichaDestino.size(); ++i)
    {
        const auto* k = mandosFicha[i];
        if (k->getBounds().isEmpty()) continue;
        int suyo = -1;
        for (int p = 0; p < 3; ++p) if (enPlato[p] == mandosFichaDestino[i]) suyo = p;
        juce::String nombre = nombreDestino (mandosFichaDestino[i]);
        if (suyo >= 0) nombre = Lang::ltr (juce::String (suyo + 1)) + " " + dot + " " + nombre;
        g.setColour (suyo >= 0 ? ZatiColours::accent : ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        g.drawText (nombre, bandAbove (*k, ZatiLookAndFeel::kKnobName, ZatiLookAndFeel::kKnobNameGap,
                                       ZatiLookAndFeel::kKnobNameBleed),
                    juce::Justification::centred);
    }
}

void MainComponent::paintEqBandaContent (juce::Graphics& g)
{
    if (eqBandaSheet.sheetBounds.isEmpty() || eqBandaTituloBanda.isEmpty()) return;

    const int b = juce::jlimit (0, Eq5::kBands - 1, eqBandaSel);
    const float hz = eqEspejo.freqDe (b);
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    const juce::String fr = hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz"
                                          : juce::String ((int) (hz + 0.5f)) + " Hz";

    auto titulo = antesDe (eqBandaTituloBanda, eqBandaCloseBtn.getBounds());
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titulo,
                 "EQ " + dot + " " + T ("BANDA %1", juce::String (b + 1))
                       + " " + dot + " " + Lang::ltr (fr),
                 "titulo", true);

    //  Y EL MANDO DICE DE QUE ES, que es lo unico que le faltaba a esta ficha.
    //
    //  Salia un dial con «0.70» debajo y ni una palabra: el unico mando de toda
    //  la app sin su nombre encima. Y no por no tenerlo — `tablaDeMandos` ya lo
    //  declara como ANCHO y `retranslateUi` se lo da a TalkBack, asi que quien
    //  no ve la pantalla si sabia de que era y quien la ve no. El pintor de esta
    //  ficha simplemente nunca dibujo esa banda.
    //
    //  Con la MISMA figura que los catorce del pad -`claveDeMando` y
    //  `bandAbove`- y no con un literal aqui: lo que se ve y lo que lee el
    //  lector de pantalla no pueden ser dos cadenas mantenidas a mano.
    if (const char* clave = claveDeMando (eqQKnob))
    {
        g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        g.drawText (T (clave), bandAbove (eqQKnob, ZatiLookAndFeel::kKnobName, ZatiLookAndFeel::kKnobNameGap, ZatiLookAndFeel::kKnobNameBleed),
                    juce::Justification::centred);
    }
}

void MainComponent::paintPadSheetContent (juce::Graphics& g)
{
    if (padSheet.sheetBounds.isEmpty()) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    const int sp = juce::jmax (0, selectedPad);
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  The pad's name is a file name and files are named by whoever made
    //  them, so this line has no length it can count on. Stop it before the
    //  close button and let it shrink rather than run underneath.
    auto padTitleRow = centraEnRenglon (padSheet.areaContenido()
                                            .removeFromTop (Metrics::bandaTitulo));
    //  Y DE LA TERCERA TAPA DE LA FILA: la puerta de la rejilla de dieciseis
    //  pads. Sin ella el titulo -"PAD 64 · ARP"- se le metia debajo en 280x653,
    //  doce hallazgos. Es la misma cuenta que ya hacian las otras dos.
    padTitleRow = dejaSitio (padTitleRow, { &previewButton, &padPadPickBtn, &padCloseButton });
    //  Ellipsised rather than squeezed: a name long enough to need shrinking
    //  is long enough that shrinking will not save it, and a sentence cut off
    //  mid-letter reads as a bug where "..." reads as a long name.
    //  «PAD» sin el numero: lo lleva la tapa del selector de al lado, y el
    //  renglon decia «PAD 64 · ARP» y luego «64». Y donde no caben los dos
    //  manda el nombre, que es lo que no dice nadie mas en la fila.
    {
        const auto nombre = padName[(size_t) sp].toUpperCase();
        const auto entero = T ("PAD") + (nombre.isNotEmpty() ? "  " + dot + "  " + nombre : juce::String());
        const bool caben  = nombre.isEmpty()
                              || juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), entero) <= (float) padTitleRow.getWidth();
        pintaTitulo (g, padTitleRow, caben ? entero : nombre, "titulo", true);
    }

    //  ...y los grupos, HUNDIDOS y debajo de todo lo demas. Los titulos de
    //  seccion con su raya ya decian donde empieza cada bloque y no donde
    //  ACABA: en la pagina del RECORTE, "RECORTE" nombraba las cuatro asas y
    //  tambien la fila de REV/BUCLE/RUIDO que hay debajo, que es de otra cosa.
    //  Ver pintaPaneles.
    pintaPaneles (g, padGrupos, "padGrupos");

    {
        //  Group headers, each with a hairline running out to the right edge -
        //  the same engraved rule the machine face uses, so a sheet reads as
        //  three blocks (what the sound is, where it is cut, what the pad is)
        //  instead of eleven controls in a column.
        static const char* secSound[3] = { "SONIDO", "", "" };
        static const char* secTrim[3]  = { "RECORTE", "", "" };
        static const char* secRig[3]   = { "EFECTOS", "CORTE",   "FUENTE" };
        static const char* secRigT[3]  = { "EFECTOS", "EL PAD",  "" };
        const char* const* secNames = (padPage == padPageSound) ? secSound
                                    : (padPage == padPageTrim)   ? secTrim
                                                                 : (padRigTight ? secRigT : secRig);
        for (int i = 0; i < 3; ++i)
        {
            const auto r = padSectionArea[(size_t) i];
            if (r.isEmpty()) continue;

            g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaCapitulo));
            g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.22f));
            //  Sitting on the bottom edge of its band put the word straight
            //  onto the control under it. It keeps its own padding now, and
            //  the rule it rides moves with it.
            //  Centred in its band, not sunk to the bottom of it: trimming
            //  only the bottom left seven pixels of air over the word and
            //  three under it.
            const auto secText = T (secNames[i]);
            const auto textRow = r;
            apunta (g, textRow, secText, "capitulo");
            g.drawText (secText, textRow, Lang::start());

            const float tw = juce::GlyphArrangement::getStringWidth (
                                 ZatiColours::labelFont (Metrics::fMeta, 0.22f),
                                 secText);
            const float ly = (float) textRow.getCentreY() + 1.0f;
            g.setColour (ZatiColours::ink.withAlpha (0.18f));
            g.fillRect ((float) r.getX() + tw + 8.0f, ly,
                        juce::jmax (0.0f, (float) r.getRight() - ((float) r.getX() + tw + 8.0f)), 1.0f);
        }

        // Knobs: label above (same convention as FX).
        //
        //  CON SU COLOR, que es lo que faltaba. Este bloque ponia la fuente y
        //  no el color, asi que heredaba el ultimo que se hubiera puesto - y
        //  el ultimo era el del FILETE de la seccion, tinta al 18%. Resultado:
        //  PITCH, FINO, GANANCIA, PAN, ATAQUE, CAIDA, INICIO, FIN y los seis
        //  envios se pintaban a 1.4 de contraste, mas claros que las propias
        //  marcas del dial que hay debajo. El nombre de un control mas flojo
        //  que su decoracion es el fallo de siempre: se ve y no se lee.
        //
        //  0.55 es el mismo con el que la cara pinta los nombres de sus tres
        //  mandos, medido en Tests/skins.py como "rotulo de seccion".
        g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        //  placeKnobRow reserves 16 for the name and then insets the knob by
        //  2, so the band is the sixteen pixels that end two above the dial.
        //  Y LA PALABRA SALE DE LA TABLA, no de un literal aqui. La misma que
        //  `retranslateUi` pone como nombre accesible: lo que se ve y lo que
        //  lee TalkBack no pueden ser dos cadenas distintas mantenidas a mano.
        auto name = [this, &g] (juce::Slider& s)
        {
            if (const char* t = claveDeMando (s))
                g.drawText (T (t), bandAbove (s, ZatiLookAndFeel::kKnobName, ZatiLookAndFeel::kKnobNameGap, ZatiLookAndFeel::kKnobNameBleed),
                            juce::Justification::centred);
        };
        if (padPage == padPageSound)
        {
            name (pitchSlider); name (fineSlider); name (volSlider);
            name (panSlider);
            name (attackSlider); name (releaseSlider);
            name (cutSlider); name (resoSlider);
            name (anchoSlider);
            name (chokeSlider);

            //  MODO NOMBRA LAS DOS TAPAS, no la primera de las dos. Ver
            //  bandAbove: centrado sobre `modeButton` la palabra caia en el
            //  centro de CINTA -212 de tinta medida contra 273 que es el centro
            //  de la pareja- y NORMALIZAR quedaba sin rotulo. Se centra sobre la
            //  UNION, y solo cuando comparten renglon: `chokeAcomp` puede bajar
            //  NORMALIZAR a una fila propia, y entonces la union seria una caja
            //  alta cuyo centro no esta sobre ninguna de las dos.
            auto grupoModo = modeButton.getBounds();
            if (normButton.isVisible() && normButton.getY() == modeButton.getY())
                grupoModo = grupoModo.getUnion (normButton.getBounds());
            g.drawText (T ("MODO"), bandAbove (grupoModo, ZatiLookAndFeel::kKnobName, ZatiLookAndFeel::kKnobNameGap, ZatiLookAndFeel::kKnobNameBleed), juce::Justification::centred);
        }
        else if (padPage == padPageTrim)
        {
            // Start/End stay linear (a trim range, not a knob): label to the left.
            g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
            g.setFont (ZatiColours::monoFont (Metrics::fLabel, true).withExtraKerningFactor (0.06f));
            auto lab = [this, &g] (juce::Slider& s)
            {
                if (const char* t = claveDeMando (s))
                {
                    auto r = s.getBounds();
                    g.drawText (T (t), r.getX() - (trimLabelW + 2), r.getY(),
                                trimLabelW - 4, r.getHeight(), Lang::start());
                }
            };
            lab (startSlider); lab (endSlider);
            lab (fadeInSlider); lab (fadeOutSlider);
        }
        else
        {
            //  Los seis envios viven en el RACK y solo alli. Ver la maqueta:
            //  aqui queda la puerta y su rotulo lo lleva la tapa.
        }

        // ZATI row: the fragment colour this pad carries, named as well as
        // shown — the number and the name are the non-chromatic half.
        if (! zatiSwatchArea.isEmpty())
        {
            const int sel = padZati[(size_t) sp];
            const auto r  = zatiSwatchArea.toFloat();
            const float w = r.getWidth() / (float) Zati::kNumColours;

            for (int i = 0; i < Zati::kNumColours; ++i)
            {
                auto cell = juce::Rectangle<float> (r.getX() + (float) i * w, r.getY(),
                                                    w, r.getHeight()).reduced (2.0f, 0.0f);

                //  The one it carries is the only one at full strength and the
                //  only one wearing an outline. The other seven are there to
                //  be picked, not to be looked at.
                const bool on = (i == sel);
                g.setColour (Zati::colour (i).withAlpha (on ? 1.0f : 0.38f));
                g.fillRoundedRectangle (cell, Metrics::radioChip);

                if (on)
                {
                    g.setColour (ZatiColours::ink.withAlpha (0.75f));
                    g.drawRoundedRectangle (cell.reduced (0.5f), Metrics::radioChip, Metrics::filoFoco);
                }
            }
        }

    }
}

void MainComponent::paintPianoSheetContent (juce::Graphics& g)
{
    if (seqSheet.sheetBounds.isEmpty()) return;

    auto inner = seqSheet.areaContenido();
    const int sp = juce::jmax (0, selectedPad);

    //  Y LOS GRUPOS, que esta pagina era la unica de las tres sin ninguno.
    //
    //  PASOS lleva tres paneles con nombre y PATRON cinco; el PIANO llevaba
    //  cero, o sea dos filas de tapas flotando sobre el mismo fondo que la
    //  rejilla — la queja fue exactamente esa, «la riqueza del pop-up del
    //  secuenciador contra la falta de cosas en el piano roll».
    //
    //  Como RECTANGULOS y no como bandas de rotulo: una banda con nombre
    //  cuesta su alto, y esta pagina ya pide 672 px donde la tarjeta da 663 en
    //  un movil grande. Es el camino de `padGrupos` y `songGrupos`, que nacio
    //  por lo mismo. Y los nombres no hacen falta aqui: las cuatro
    //  herramientas se llaman LAPIZ, GOMA, TIJERAS y SEL en su propia tapa.
    pintaPaneles (g, pianoGrupos, "pianoGrupos");

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  El titulo se aparta de las TRES tapas de la cabecera, y por el lado que
    //  toque. Antes se apartaba solo de la cruz y solo por la derecha: en arabe
    //  el texto se va a la derecha, que es justo donde takeEnd habia puesto las
    //  tapas, asi que el nombre del pad aterrizaba encima de ellas.
    //  Y de la QUINTA, la puerta del MIDI, que entro en esa misma cabecera:
    //  cada tapa que se deja fuera de la cadena saca su propio hallazgo, y
    //  esta costo 48 de los 174 de su primera corrida.
    auto titulo = dejaSitio (inner.removeFromTop (Metrics::bandaTitulo),
                             { &seqCloseButton, &pianoPadPickBtn, &midiBtn,
                               &pianoPadDownBtn, &pianoPadUpBtn }, Metrics::sm);
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);

    //  Y LA SEGUNDA LINEA SE DECIDE ANTES DE COLOCAR LA PRIMERA.
    //
    //  La cabecera se centra en el renglon que `resized()` reservo, y cuanto
    //  mide depende de si el renglon de ayuda se va a dibujar: en 280x653 no
    //  cabe ni en su forma corta -pide 99 px y hay 41- asi que ahi la cabecera
    //  es de UNA linea y centrar la pareja dejaba el titulo siete pixeles
    //  alto. Es la escalera de siempre, hecha con el TEXTO PUESTO.
    //
    //  El desplazamiento es VERTICAL y el reparto de `ayudaYDato` es de ancho,
    //  asi que preguntar antes de mover no cambia la respuesta. La fuente si:
    //  se pone la del renglon de ayuda para preguntar y se devuelve la del
    //  titulo para dibujarlo.
    auto ayuda = inner.removeFromTop (Metrics::bandaSubtitulo);
    ayuda.setLeft  (titulo.getX());
    ayuda.setRight (titulo.getRight());

    const auto fuenteTit = g.getCurrentFont();
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    const auto ayudaPiano = ayudaYDato (g, ayuda,
                                        T ("toca el teclado para oir, la rejilla para escribir"),
                                        T ("OCTAVA") + " " + PianoRoll::nombreDe (pianoBase)
                                          + " - " + PianoRoll::nombreDe (pianoBase + pianoGrid.getFilas() - 1),
    //  Y CON EL MISMO APRETON CON EL QUE SE VA A DIBUJAR. Preguntaba al 0.80
    //  y `pintaAyuda` dibuja al `apretonAyuda`: desde que ese paso a 1.0 en la
    //  tanda 33, `ayudaYDato` decia «cabe» y el pintor la dejaba fuera, asi
    //  que `altoCabecera` reservaba DOS lineas para una. El titulo se quedaba
    //  un pixel por debajo del borde de su fila en vez de centrado, y
    //  `CABECERA` lo canto 55 veces. Dos numeros para la misma pregunta.
                                        "   " + dot + "   ", Metrics::apretonAyuda);
    g.setFont (fuenteTit);

    const int cabPiano = altoCabecera (ayudaPiano.isNotEmpty());
    titulo = centraEnRenglon (titulo, cabPiano);
    ayuda  = centraEnRenglon (ayuda,  cabPiano);
    //  Y CAE POR CAMPOS: primero el nombre del pad —que se lee en el propio pad,
    //  ahi abajo— y despues «PAD nn», que lo dice la tapa del selector. Queda
    //  «PIANO», que es lo unico que no se puede deducir mirando la maquina. Ver
    //  campoAcampo.
    //  Y DICE EN QUE PATRON SE ESCRIBE, que es lo que le faltaba. PASOS dice
    //  «PASOS · PAD 1 · P1» y PATRON «PATRON · PAD 1 · P1»; el piano decia
    //  «PIANO · PAD 1» y era la unica de las tres paginas que ESCRIBE notas
    //  sin nombrar donde van. Va el segundo, antes que el nombre del pad: el
    //  pad se lee en el propio pad, ahi abajo, y el patron no se lee en ningun
    //  sitio de esta pagina. Y cae por campos como los otros dos, asi que
    //  donde no quepa no cuesta un pixel.
    const juce::String tPiano = campoAcampo (g.getCurrentFont(), titulo.getWidth(),
                                             T ("PIANO"),
                                             //  Sin «PAD nn», que es la tapa del selector de al lado.
                                             { "  " + dot + "  P" + juce::String (selectedPattern + 1),
                                               padName[(size_t) sp].isNotEmpty()
                                                   ? "   " + padName[(size_t) sp] : juce::String() },
                                             0.85f);
    pintaTitulo (g, titulo, tPiano, "titulo", false, 0.85f);

    //  Que se esta mirando, en notas y no en semitonos: "-12 a +12" no dice
    //  nada y "C-1 a C+1" dice exactamente donde esta la mano.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    //  Y la ayuda se para donde el titulo, que va justo encima: la cabecera
    //  lleva PAD -, PAD + y la cruz, y este renglon se metia por debajo de las
    //  tres - "la rejilla para escribir" acababa detras de PAD -.
    //  Y CAE POR ORDEN: primero la AYUDA y despues el renglon entero.
    //
    //  Este renglon lleva dos cosas y solo una cambia: «toca el teclado para
    //  oir, la rejilla para escribir» dice siempre lo mismo -y el manual lo
    //  dice entero- mientras que «OCTAVA C-1 - C» es el unico sitio de la
    //  pantalla que dice que se esta mirando. Medido en 280x653: los dos piden
    //  316 px y hay 41, o sea que se veia un octavo de frase; el dato solo pide
    //  99. Se cae la ayuda y queda el dato, que es la misma regla que gobierna
    //  el icono contra la palabra en una tapa. Lo que se dibuje ya se decidio
    //  arriba, que es lo que dice cuanto mide la cabecera.
    //  Y SIN CONDENSAR, que es lo que cambio en la tanda 33. Este renglon
    //  se dibujaba al 0.80: una frase de lectura con la letra encogida un
    //  quinto, que es justo lo que la peticion de esa tanda llamaba «poco
    //  legible». Condensar solo se gana un sitio donde no lo hay, y aqui hay
    //  una salida mejor que ya esta escrita dos parrafos mas arriba: donde no
    //  cabe entera, `pintaAyuda` la deja fuera. Media frase encogida no es
    //  mejor que ninguna frase.
    pintaAyuda (g, ayuda, ayudaPiano, Lang::start(), Metrics::apretonAyuda);
}

//  The PROJECTS card. The name, where it lives, and the list.
void MainComponent::paintProjSheetContent (juce::Graphics& g)
{
    if (setSheet.sheetBounds.isEmpty()) return;

    //  Del CUERPO y no de la tarjeta: esta ficha se desplaza, asi que
    //  sus bandas viven en coordenadas del cuerpo - las mismas de las
    //  que sale el maquetado. Ver Sheet::hazDesplazable.
    auto inner = setSheet.cuerpo.getLocalBounds();
    inner.removeFromTop (Metrics::bandaTitulo);   // el titulo, ver paintSetTitle

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
    //  The close button hangs off the end of this same band, so the subtitle
    //  has to stop before it starts.
    //  Stop before the corner keys - on whichever side they are. In Arabic
    //  the close button is on the LEFT, and clamping the right edge to its x
    //  collapsed the row to nothing and the subtitle vanished entirely. Por
    //  `antesDe`, que es quien tiene esa regla: el lado lo dice la TAPA y no el
    //  idioma.
    //  Donde lo dejo el maquetado: bajo el titulo. Ver projSubArea.
    auto subRow = projSubArea;
    if (eligiendoNuevo) g.setColour (proyectoModificado() ? ZatiColours::red : ZatiColours::ink);
    const auto subProj = eligiendoNuevo ? preguntaNuevo() : currentProject.isNotEmpty()
                             ? T ("abierto: %1", currentProject)
                             : T ("elige uno de la lista");
    //  Sin condensar, por lo mismo que la ayuda del piano: ver la tanda 33.
    //  Y un nombre largo se acorta en vez de caerse: sin su renglon, el titulo
    //  se queda subido y no se sabe que proyecto esta abierto.
    if (! pintaAyuda (g, subRow, subProj, Lang::start(), Metrics::apretonAyuda))
        pintaTitulo (g, subRow, subProj, "dato", true);

    //  NAME, and under it the folder these projects actually live in. The
    //  path is there because when a save goes missing the answer is almost
    //  always "it went somewhere else", and until now there was no way to see
    //  where that was from inside the app.
    if (! projNameRowArea.isEmpty())
    {
        auto r = projNameRowArea;
        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
        pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("NOMBRE"), "seccion");
    }
    if (! projPathRowArea.isEmpty())
    {
        auto r = projPathRowArea;
        g.setColour (ZatiColours::inkDim.withAlpha (Metrics::alfaAyuda));
        g.setFont (ZatiColours::monoFont (Metrics::fFine, false));
        pintaTitulo (g, Lang::takeStart (r, Metrics::canalonSeccion), T ("CARPETA"), "seccion");
        //  Y ESTA TAMBIEN SE CACHEA, por lo mismo que `destinoCache` ocho
        //  cientas lineas mas arriba y con el mismo fallo: `ProjectStore::root
        //  ()` es `sub("Projects")`, y `sub` hace `createDirectory()`. O sea un
        //  syscall por repintado de PROYECTOS. El arreglo ya estaba escrito
        //  ahi al lado y no se aplico al vecino.
        if (raizCache == juce::File())
            raizCache = ProjectStore::root();
        //  Y SE ELIDE A PROPOSITO, como el nombre del proyecto en la cabecera:
        //  una RUTA no tiene largo con el que contar -depende de donde este
        //  montada la tarjeta- asi que exigirle que quepa entera seria exigirle
        //  algo que no depende de la app. Se apunta con `pide` en CERO, que es
        //  como el volcado dice «no lo juzgues». Y ademas la que sale en el
        //  banco es la del ANDAMIO: esta casa ya pago una vez que sus hallazgos
        //  crecieran con el nombre del directorio temporal.
        //  Y SE ELIDE DE VERDAD, que es lo que el comentario de arriba dice
        //  y el codigo no hacia: `drawFittedText` con 0.7 no elide, CONDENSA
        //  -la ruta salia a 6.3 px de ancho real sobre 9 declarados- y una
        //  ruta condensada no se lee mejor que una cortada: se lee peor que
        //  las dos. `drawText` con elipsis corta por el final y deja los
        //  glifos a su tamano.
        apunta (g, r, Lang::ltr (rutaCorta (raizCache)), "dato", 0.0f, 1, 1.0f);
        g.drawText (Lang::ltr (rutaCorta (raizCache)), r, Lang::start(), true);
    }
}

void MainComponent::paintRackSheetContent (juce::Graphics& g)
{
    if (rackSheet.sheetBounds.isEmpty()) return;

    //  Del CUERPO y no de la tarjeta: esta ficha se desplaza, asi que
    //  sus bandas viven en coordenadas del cuerpo - las mismas de las
    //  que sale el maquetado. Ver Sheet::hazDesplazable.
    auto inner = rackSheet.cuerpo.getLocalBounds();
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    //  Y DICE EL CANAL Y CUANTOS PADS LE ENTRAN, que es lo que hace falta
    //  saber antes de mover un fader: un envio de un canal vacio no se oye, y
    //  sin la cuenta no hay forma de distinguirlo de uno que no suena.
    int cuantos = 0;
    for (int p = 0; p < kNumPads; ++p) if (engine.getPadCanal (p) == canalActual) ++cuantos;
    //  Y LA CABECERA MIDE UNA LINEA O DOS SEGUN SI LA SEGUNDA SE DIBUJA. Ver
    //  la del piano: en 280x653 esta ayuda pide 262 px con 247 y se cae, asi
    //  que ahi la cabecera es de una linea y centrar la pareja dejaba el
    //  titulo siete pixeles alto. Se pregunta con el texto puesto y con la
    //  fuente con la que se dibuja.
    auto titleRow  = antesDe (inner.removeFromTop (Metrics::bandaTitulo), rackCloseButton);
    auto bandaRack = antesDe (inner.removeFromTop (Metrics::bandaSubtitulo), rackCloseButton);
    const auto ayudaRack = T ("cuanto de este canal pasa por cada efecto");
    bool hayAyudaRack = false;
    {
        const auto fuenteTit = g.getCurrentFont();
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
        hayAyudaRack = cabeEntero (g, bandaRack, ayudaRack, Metrics::apretonAyuda);
        g.setFont (fuenteTit);
    }
    const int cabRack = altoCabecera (hayAyudaRack);
    titleRow  = centraEnRenglon (titleRow,  cabRack);
    bandaRack = centraEnRenglon (bandaRack, cabRack);
    pintaTitulo (g, titleRow,
                 T ("RACK") + "  " + dot + "  " + nombreCanalMesa (canalActual)
                + "  " + dot + "  " + padsTexto (cuantos), "titulo", true);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.08f));
    {
        //  Y APARTADO DE LA CRUZ, que es lo que la regla del rotulo tapado
        //  saco en la primera corrida en que este renglon se apunto: la tapa
        //  mide un dedo entero -40 px- sobre un renglon de titulo de 16, asi
        //  que se derrama VEINTICUATRO sobre la banda de abajo y el texto le
        //  pasaba por debajo en 280x653 en es, en y ar -en chino no, que ahi
        //  la frase es mas corta-. Es el mismo caso que la cadena del
        //  secuenciador y el parrafo de AUTO CHOP, y se arregla igual: quien
        //  sabe de que lado esta la tapa es la TAPA y no el idioma.
        //  Y NO SALE A MEDIAS. Esto es SOLO ayuda -no dice ningun numero que no
        //  se vea en la fila de abajo- asi que donde no cabe entera se cae: en
        //  ingles pedia 262 px con 247. Media frase se lee como un fallo.
        //  Y se mide con el MISMO 0.75 con el que se dibuja: `apunta` medía a
        //  1.0 mientras `drawFittedText` aprieta, o sea la misma regla escrita
        //  con dos numeros.
        pintaAyuda (g, bandaRack, ayudaRack, Lang::start());
    }

    //  EL NOMBRE Y EL DIBUJO YA NO SE PINTAN AQUI: el canalon de la izquierda
    //  es una TAPA desde que la fila del rack es una RANURA y no un efecto,
    //  porque es la puerta al menu donde se cambia lo que hay dentro. Un rotulo
    //  pintado no se puede tocar, y este hay que tocarlo. Lo pone
    //  `refreshRack`, desde la misma tabla que las seis tapas de la cara.
    //
    //  Lo unico que queda aqui es el velo del fader, que depende de si el
    //  efecto de esa ranura esta encendido: un envio apagado no se esconde, se
    //  atenua - lo que pongas ahora es lo que usara cuando lo enciendas.
    for (int s = 0; s < kNumRanuras; ++s)
    {
        if (rackSends[s] == nullptr) continue;
        const int fx = enRanura (s);
        rackSends[s]->setAlpha (fx >= 0 && fxEncendido (fx) ? 1.0f : 0.5f);
    }
}

// Sequencer sheet content: title/chain text + step-selection/playhead rings.
// Called from SeqOverlay::paint() (set as its paintContent callback) so it
// draws in the overlay's own paint pass, on top of everything else.
void MainComponent::paintSeqSheetContent (juce::Graphics& g)
{
    if (seqSheet.sheetBounds.isEmpty()) return;

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    const int sp = juce::jmax (0, selectedPad);
    auto inner = seqSheet.areaContenido();

    //  La pagina del piano tiene su propia cabecera - dice de que PAD son las
    //  notas, que es lo unico que hace falta saber ahi - y su propia ayuda.
    if (seqPage == seqPagePiano)
    {
        paintPianoSheetContent (g);
        return;
    }

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  EL TITULO SE PARA DONDE EMPIEZA LA TAPA DE CERRAR.
    //
    //  El nombre de la muestra entra aqui y no tiene largo: uno importado de
    //  Instagram es "instagram_1786902180894(44.1K)" y el renglon se metia por
    //  debajo del boton de cerrar, con el "P8" del final tapado. Acotado a
    //  donde empieza la tapa, y con drawFittedText, que encoge un poco antes
    //  de rendirse en vez de cortar a mitad de palabra.
    //  antesDe y no setRight: la x esta a la IZQUIERDA en arabe, asi que
    //  recortar siempre por la derecha no recorta nada en uno de los cuatro
    //  idiomas. Es el mismo fallo que ya costo 35 hallazgos en los titulos del
    //  pad y de la mesa, escrito cinco veces mas en sitios que el banco no
    //  podia ver porque nadie apuntaba el rotulo.
    //  Y DE LAS TRES TAPAS DE SU FILA, no solo de la cruz. "1-16" vive en el
    //  renglon del titulo en la pagina de la rejilla, y en 280x653 el titulo
    //  -"PASOS · PAD 64  ARP · P1"- se le metia debajo. No lo veia nadie porque
    //  este rotulo se dibujaba a mano y no lo apuntaba ninguna regla; en cuanto
    //  paso por `apunta`, once hallazgos. La tercera es la puerta de la rejilla
    //  de dieciseis pads, que vive en esta misma cabecera.
    //  Y LA CUARTA es el zoom de ancho, que entro con la celda cuadrada y se
    //  colo debajo del titulo el mismo dia: 55 hallazgos en la primera corrida
    //  con la tapa puesta. Es la cadena de siempre y no una cuenta nueva -cada
    //  tapa que se deja fuera saca su propio hallazgo- y `antesDe` decide el
    //  lado comparando los centros, que es lo unico que vale en arabe.
    //  Y LA CABECERA MIDE LO QUE SE VA A DIBUJAR, no lo que se reservo.
    //
    //  Esta cabecera centraba SIEMPRE la pareja titulo+cadena, y desde que el
    //  renglon de la cadena se cae entero cuando no cabe -«sin cadena» pide 73
    //  sobre los 69 que deja esta fila en 280x653- quedaba el titulo solo,
    //  centrado para dos lineas y por tanto NUEVE pixeles alto dentro de su
    //  fila de tapas: 115..135 contra 114..154, cuatro hallazgos de CABECERA
    //  en secp, sec, secsel y llena-sec. Es la misma escalera que ya estaba
    //  escrita en `altoCabecera` para la ayuda del piano, y aqui faltaba:
    //  primero se arma el texto de la cadena, y el alto de la cabecera sale de
    //  si ese texto existe. La banda se consume igual en los dos casos, que lo
    //  que va debajo son las bandas que `resized()` ya reservo.
    auto tituloRow = dejaSitio (inner.removeFromTop (Metrics::bandaTitulo),
                                { &seqCloseButton, &pianoPadPickBtn, &midiBtn,
                                  &seqPistasBtn, &seqZoomBtn }, Metrics::sm);
    //  Y CAE POR CAMPOS, como el del piano: el nombre del pad se lee en el pad,
    //  «PAD nn» en la tapa del selector y «P1» en la paleta de patrones, asi que
    //  los tres se piden con el TEXTO puesto y se caen por orden. Queda PASOS o
    //  PATRON, que es lo unico que dice donde estas. Ver campoAcampo.
    const juce::String t = campoAcampo (g.getCurrentFont(), tituloRow.getWidth(),
                                        T (seqPage == seqPageStep ? "PATRON" : "PASOS"),
                                        //  Sin «PAD nn»: lo dice la tapa del selector, en este
                                        //  mismo renglon (salia «PASOS · PAD 62» y luego «62»).
                                        { padName[(size_t) sp].isNotEmpty()
                                              ? "  " + dot + "  " + padName[(size_t) sp] : juce::String(),
                                          "   " + dot + "   P" + juce::String (selectedPattern + 1) },
                                        0.85f);

    //  The bank selector and the chain toggles used to sit adjacent, look
    //  identical and never say which does what. Now each row is named, and the
    //  chain shows its ACTUAL ORDER — "P1 P1 P2 P3" — instead of eight
    //  switches you have to decode.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));

    //  Y ESTE RENGLON CAE POR CAMPOS, como el titulo de arriba.
    //
    //  Desde que el zoom de ancho vive en la cabecera, esta banda pierde 60 px
    //  -la tapa mide un dedo entero sobre un renglon de 14- y la frase entera
    //  no cabia: veinte hallazgos en 360x640 y en 393x851, «pide 122 tiene
    //  83». Un renglon de dato no se dibuja a medias, y partirlo por el guion
    //  de la frase traducida seria inventarse donde corta cada lengua: son dos
    //  campos con su clave, y el segundo se cae cuando no hay sitio.
    //
    //  Lo que se queda es lo que no se puede deducir mirando la maquina: que
    //  no hay cadena. Que repite el patron puesto lo dice la paleta, donde P1
    //  esta encendido.
    seqChainBand = dejaSitio (inner.removeFromTop (Metrics::bandaSubtitulo),
                              { &seqPistasBtn, &seqCloseButton, &pianoPadPickBtn,
                                &midiBtn, &seqZoomBtn }, Metrics::sm);

    juce::String chainStr;
    if (engine.getChainLength() <= 0)
    {
        //  Y SI NO CABE NI EL PRIMER CAMPO, NO SALE NINGUNO. `campoAcampo`
        //  suma campos «mientras quepan enteros» pero da el primero por
        //  bueno sin preguntar: con la escala de la tanda 33 «sin cadena»
        //  paso a pedir 73 px sobre los 69 que deja esta fila en 280x653 y
        //  salia CORTADO cuatro veces. Media palabra no dice que no hay
        //  cadena; la paleta, con P1 encendido, si dice que repite el patron
        //  puesto. Es la escalera de siempre.
        chainStr = campoAcampo (g.getCurrentFont(), seqChainBand.getWidth(),
                                T ("sin cadena"),
                                { "  " + dot + "  "
                                    + T ("repite P%1", juce::String (selectedPattern + 1)) });
        if (! cabeEntero (g, seqChainBand, T ("sin cadena"), 1.0f))
            chainStr = {};
    }
    else
    {
        juce::String cad = T ("cadena: ");
        for (int i = 0; i < engine.getChainLength(); ++i)
            cad += "P" + juce::String (engine.getChainSlot (i) + 1) + (i + 1 < engine.getChainLength() ? " " : "");
        chainStr = campoAcampo (g.getCurrentFont(), seqChainBand.getWidth(), cad,
                                { engine.isPlaying()
                                    ? "   " + dot + "  " + T ("suena P%1", juce::String (engine.getPlayingPattern() + 1))
                                    : juce::String() });
    }

    //  Y AHORA SI, con el texto de la cadena ya decidido, el alto de la
    //  cabecera y el centrado de las dos bandas.
    const int cabSeq = altoCabecera (chainStr.isNotEmpty());
    tituloRow    = centraEnRenglon (tituloRow,    cabSeq);
    seqChainBand = centraEnRenglon (seqChainBand, cabSeq);

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, tituloRow, t, "titulo", false, 0.85f);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));

    //  Apuntado al pintarlo y no calculado aparte, para que la banda que se
    //  repinta sea LA MISMA que se dibuja: dos cuentas del mismo rectangulo
    //  en dos sitios distintos es como quedan renglones a medio borrar.
    //  Y SE PARA ANTES DE «1-16». En 280x653 esa tapa baja del renglon del
    //  titulo a este, y el renglon de la cadena se le metia debajo en los
    //  cuatro idiomas: catorce hallazgos en la primera corrida con el rotulo
    //  ya apuntado. Es la misma historia que el titulo del secuenciador, que
    //  solo se apartaba de la cruz.
    //  Y de la CRUZ, que mide un dedo entero -40 px- sobre un renglon de
    //  titulo de 16: en la pantalla estrecha se derrama sobre esta banda. Es
    //  exactamente el mismo caso que ya estaba escrito para el parrafo de AUTO
    //  CHOP, «el boton mide 40 px sobre una fila pintada de 32».
    //  Las TRES de la cabecera y no una: cada una que se dejaba fuera saco su
    //  propio hallazgo -«1-16», luego la cruz, luego «64»- porque las tres
    //  miden un dedo y las tres se derraman sobre esta banda.
    apunta (g, seqChainBand, chainStr, "dato");
    g.drawText (chainStr, seqChainBand, juce::Justification::centredLeft);

    //  Every control is named, over the control itself rather than over the
    //  row - two things sharing a line are two different jobs, and one label
    //  stretched across both was how NOTA came to look like part of the chain.
    //
    //  The bands come from resized(), which is the only thing that knows which
    //  page is showing. Deriving them here from each control's bounds drew the
    //  caption of every control on the card whether it was laid out or not:
    //  the moment the sheet grew a second page, PATRON / LARGO / TEMPO were
    //  still being painted - across the chain buttons of the OTHER page, at
    //  whatever coordinates they happened to hold from the last time they were
    //  visible.
    //  LOS GRUPOS, HUNDIDOS. Es lo que separa un panel de una lista.
    //
    //  Esta ficha tenia diez controles con su rotulo, uno detras de otro y
    //  todos sobre el mismo fondo: TEMPO parecia de la misma familia que
    //  PATRON y COMPAS de la misma que PADS. Lo que los agrupa es el sitio -
    //  los que van juntos ya estan juntos - pero eso no se ve si no se dibuja.
    //
    //  Los paneles NO se maquetan: se deducen de las bandas que resized() ya
    //  publica, que son exactamente las que se reservaron en esta pasada. Asi
    //  no cuestan un pixel de alto, que en esta ficha es lo unico que no
    //  sobra - la altura de un carril de la rejilla sale de lo que quede.
    {
        juce::Array<juce::Rectangle<int>> bloquesSeq;
        juce::Array<int> grupoDe;          // el `grupo` con el que nacio cada bloque

        for (const auto& lb : seqLabelBands)
        {
            if (lb.band.isEmpty()) continue;
            //  El rotulo y el control que lleva debajo son UNA cosa.
            const int filas = juce::jmax (1, lb.filas);
            const juce::Rectangle<int> b (lb.band.getX(), lb.band.getY(), lb.band.getWidth(),
                                          lb.band.getHeight()
                                            + filas * Metrics::hit + (filas - 1) * Metrics::halfGap);

            //  Se unen los de la MISMA FILA y solo esos: PATRON y LARGO
            //  comparten renglon y su banda esta partida en dos, asi que son un
            //  panel con dos nombres. Los de abajo NO se unen, que fue el
            //  primer intento - entre grupo y grupo hay exactamente el aire de
            //  Metrics::sm, asi que "unir lo que este a menos de sm" unia la
            //  pagina entera en un solo panel y no agrupaba nada.
            bool unido = false;
            for (int i = 0; i < bloquesSeq.size(); ++i)
                //  Mismo renglon, o mismo `grupo` explicito. Ver SeqLabel: la
                //  tira del paso son tres filas a cuatro pixeles y tres paneles
                //  ahi salen tocandose, que se lee igual que no dibujar
                //  ninguno.
                //  Y CON EL MISMO ALTO, que es lo que faltaba. Unir por el
                //  renglon de arriba y nada mas da un panel tan alto como el
                //  mas alto de los dos, y el de al lado no llega ahi: lo que
                //  hay debajo de la columna corta queda TAPADO por un panel
                //  que no lo envuelve. Medido en 640x360 -una de las dos
                //  pantallas que entraron en esta tanda- con la ficha PASO:
                //  PATRON se parte en tres filas porque su columna es estrecha
                //  y LARGO, a su lado, sigue en una, asi que el panel
                //  [38,128,564x146] se comia seis pixeles del mando de 270x40
                //  que empieza en y=268. En las siete pantallas de antes
                //  PATRON cabia en una fila y los dos altos coincidian, o sea
                //  que el fallo estaba escrito desde el primer dia y no habia
                //  ventana donde se viera.
                if ((lb.grupo != 0 && lb.grupo == grupoDe[i])
                    || (lb.grupo == 0 && grupoDe[i] == 0
                        && std::abs (bloquesSeq.getReference (i).getY() - b.getY()) < 3
                        && std::abs (bloquesSeq.getReference (i).getBottom() - b.getBottom()) < 3))
                {
                    bloquesSeq.getReference (i) = bloquesSeq.getReference (i).getUnion (b);
                    unido = true;
                    break;
                }
            if (! unido) { bloquesSeq.add (b); grupoDe.add (lb.grupo); }
        }

        pintaPaneles (g, bloquesSeq, "seqBloques");

        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::labelFont (Metrics::fMeta, 0.20f));

        for (const auto& lb : seqLabelBands)
        {
            auto band = lb.band;
            if (band.isEmpty()) continue;
            band.setWidth (juce::jmax (60, band.getWidth()));
            g.drawText (T (lb.key), band.translated (Metrics::aireTapa, 0), Lang::start());
        }
    }

    //  The step page acts on ONE step, and until you have tapped one there is
    //  nothing for NOTA or GOLPE to act on. Saying so is the difference between
    //  a control that looks broken and a control that is waiting.
    //  Y solo mientras esta pagina siga teniendo algo del paso: con la tira de
    //  dos filas puesta, "toca un paso en PASOS para editarlo" mandaba a la
    //  otra pagina a hacer algo que ya no se hace aqui.
    if (seqPage == seqPageStep && seqTiraFilas < 2 && ! seqFootArea.isEmpty())
    {
        g.setColour (ZatiColours::inkDim.withAlpha (selectedStep < 0 ? 0.95f : 0.75f));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        const auto pieSec = selectedStep < 0
                              ? T ("toca un paso en la rejilla y sus mandos salen debajo")
                              : T ("editando el paso %1", Lang::ltr (juce::String (selectedStep + 1)));
        pintaAyuda (g, seqFootArea, pieSec, Lang::start());
    }

    // The grid paints its own playhead and lane colours (see StepGrid).
    // Ring the bank being edited on the chain-include row.
    if (auto* b = patternButtons[selectedPattern]; b != nullptr && b->isVisible())
    {
        g.setColour (ZatiColours::ink.withAlpha (0.7f));
        //  El aro del banco en edicion SENALA un estado, asi que es `filoFoco`
        //  y no `filo`: la division de trabajo que declara Metrics. Iba a 2 px
        //  enteros, que es el unico grosor de dos de toda la app.
        g.drawRect (b->getBounds().toFloat(), Metrics::filoFoco);
    }
}

//  EL TITULO DE AJUSTES, con la pagina detras.
//
//  "AJUSTES  ·  MIDI" y no "MIDI" a secas: esta ficha tiene cuatro paginas y
//  cada una se titulaba con SU nombre -cuando se titulaba-, asi que tocabas
//  AJUSTES y aterrizabas en una tarjeta que decia "AUDIO". Es la gramatica que
//  RACK, XY y AUTO CHOP ya usan: donde estas y sobre que actuas.
void MainComponent::paintSetTitle (juce::Graphics& g)
{
    if (setSheet.sheetBounds.isEmpty()) return;

    //  Del CUERPO y no de la tarjeta: esta ficha se desplaza.
    auto banda = centraEnRenglon (setSheet.cuerpo.getLocalBounds().removeFromTop (Metrics::bandaTitulo), Metrics::bandaTitulo + Metrics::bandaSubtitulo);

    //  Y SE PARA ANTES DE LA TAPA DE CERRAR, en el lado en que este.
    //  El titulo se pintaba en la banda ENTERA y la x vive en el mismo
    //  renglon: "AJUSTES - AUDIO" pasaba por debajo de ella. En arabe la x
    //  esta a la IZQUIERDA, asi que recortar siempre por la derecha habria
    //  arreglado tres idiomas y roto el cuarto - es el mismo fallo que ya tuvo
    //  el subtitulo de PROYECTOS.
    banda = antesDe (banda, setCloseButton);
    const juce::String punto = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    const char* pag = setPage == pageAudio ? "AUDIO"
                    : setPage == pageMidi  ? "MIDI"
                    : setPage == pageAspecto ? "ASPECTO"
    //  AYUDA Y NO «GESTOS», que es lo que esta pagina de verdad es.
    //
    //  Aqui viven las tres cosas que alguien perdido busca —la tabla de gestos,
    //  el MANUAL de diez capitulos y el TOUR de quince pasos— y la pestana se
    //  llamaba por la mas pequena de las tres. El estudio lo midio asi: para
    //  llegar a la ayuda hay que entrar en AJUSTES y ADIVINAR que «GESTOS» es
    //  donde vive, que es justo lo que alguien que no produce no puede hacer.
    //
    //  Cambiar el nombre cuesta CERO pixeles, que es la razon por la que se
    //  arregla asi y no con un «?» en la cara: la fila de modulos ya esta a
    //  26 px y subirla esta medido y cerrado dos veces -deja los pads en 27-.
    //  La tabla de gestos no pierde su nombre: pasa a ser una SECCION de esta
    //  pagina, que es lo que era.
                    : "AYUDA";

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, banda, setPage == pageProjects ? T ("PROYECTOS") : T ("SET") + "  " + punto + "  " + T (pag), "titulo", true);
}

void MainComponent::paintSongSheetContent (juce::Graphics& g)
{
    if (songSheet.sheetBounds.isEmpty()) return;

    //  LOS TRES GRUPOS, sin rotulo. Ver resized(): la paleta dice QUE se pinta,
    //  las brochas COMO se pinta y las nueve herramientas que le pasa a lo que
    //  ya esta puesto, y las tres filas se leian como una escalera de tapas
    //  porque estan una debajo de otra. Ver pintaPaneles.
    pintaPaneles (g, songGrupos, "songGrupos");

    //  Y DE LA TERCERA, que es la que este renglon acaba de ganar: el zoom de
    //  compases vive aqui desde que la vista dejo de estar clavada en ocho. El
    //  banco lo canto en la primera corrida - `TAPADO 26`, la ayuda debajo de
    //  «8 COMPASES» en tres idiomas y el TITULO debajo de «8 مازورة» en arabe -
    //  que es LETRA POR LETRA el hallazgo que el parrafo de mas abajo cuenta de
    //  la tapa anterior. La cuenta estaba escrita para dos tapas y ahora son
    //  tres: se encadena una llamada mas, y `antesDe` decide el lado
    //  comparando los centros, asi que sigue valiendo en los cuatro idiomas.
    auto renglon = dejaSitio (centraEnRenglon (songSheet.sheetBounds
                                   .reduced (Metrics::margenFichaX, Metrics::margenFichaY)
                                   .removeFromTop (Metrics::bandaTitulo)),
                              { &songCloseButton, &songZoomBtn });

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Y APRIETA ANTES DE CORTARSE. Con tres tapas en el renglon, en 280x653
    //  «CANCION» pide 46 px y tiene 45: UNO. Estrecharles la zona a las tapas
    //  para devolverselo cambia un corte del titulo por un corte del ROTULO de
    //  una tapa -medido: `CORTADO 4` pasa a `TRUNC 2`- que es la vuelta atras
    //  que este proyecto ya tiene escrita dos veces: *cambiar un apreton por un
    //  corte no es un arreglo*. `drawFittedText` aprieta hasta el 0.9 y se
    //  sigue leyendo, asi que el pixel se lo come la letra.
    const auto tituloReal = pintaTitulo (g, renglon, T ("SONG"), "titulo", false, 0.9f);

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    const juce::String hint = songBrush == 0 ? T ("toca un bloque para borrarlo")
                            : songBrush < 0  ? T ("toca un compas para soltar el sonido")
                                             : T ("toca un compas para poner el patron");
    //  The close button lives in this same row, so the hint has to stop short
    //  of it - right-aligning into the full width ran the sentence underneath
    //  the X and off the card. Fitted, so a longer wording shrinks instead of
    //  losing its last word.
    //  Y LA PISTA SE APARTA TAMBIEN DEL INTERRUPTOR DE VISTA, que vive en este
    //  mismo renglon desde que la linea de tiempo tiene dos vistas. Con una
    //  sola llamada a `antesDe` se apartaba solo de la cruz y se metia debajo
    //  de la tapa: el banco lo canto en la primera corrida - 40 TAPADO, «toca
    //  un compas para poner el patron» debajo de «PATRONES» en los cuatro
    //  idiomas. Dos tapas en un renglon son dos escalones, y `antesDe` decide
    //  el lado comparando los centros, asi que encadenarlas vale en los cuatro
    //  idiomas y no solo en tres.
    //  Y DEL TITULO, que es el que faltaba y el que costo 112 hallazgos. Los dos
    //  salian de `removeFromTop (16)` del MISMO rectangulo, o sea que son la
    //  misma banda: cada uno se apartaba de las dos tapas y NINGUNO del otro,
    //  asi que «CANCION» caia encima de «toca un compas...» 46x16 px, en las
    //  cuatro lenguas por veintiocho pantallas. `antesDe` decide el lado
    //  comparando los centros, asi que vale tambien en arabe.
    auto hintRow = antesDe (renglon, tituloReal)
                     .withSizeKeepingCentre (antesDe (renglon, tituloReal).getWidth(),
                                             Metrics::bandaSubtitulo);

    //  Y DONDE NO CABE ENTERA NO SALE. Media frase de ayuda no ayuda: se lee
    //  como un fallo, y esta es SOLO ayuda -no lleva ningun dato que no se vea
    //  en la pantalla-, asi que se cae entera. La misma escalera que ya deciden
    //  BANCO, PADS y la cabecera de la cara.
    //  Sin condensar: el 0.85 que habia era el grupo mas grande de APRETADO
    //  de toda la corrida -48 de 164- y esta frase es la que MAS se lee de la
    //  ficha. La escalera de «no cabe, no sale» ya la decide la linea de
    //  arriba, asi que encogerla no compraba nada.
    pintaAyuda (g, hintRow, hint, juce::Justification::centredRight, Metrics::apretonAyuda);
}

void MainComponent::paintTourSheetContent (juce::Graphics& g)
{
    //  EL FOCO. Se oscurece la maquina entera MENOS lo que se esta explicando,
    //  con cuatro rectangulos alrededor del hueco en vez de un Path con agujero:
    //  cuatro fillRect son cuatro operaciones que cualquier GPU hace de un
    //  tiron, y un path con regla par-impar sobre una ventana entera se pinta
    //  treinta veces por segundo mientras el transporte rueda.
    auto todo = tourSheet.getLocalBounds();
    const auto foco = tourFoco;
    UiAudit::tourChapaR = {};
    g.setColour (juce::Colours::black.withAlpha (0.72f));
    if (foco.isEmpty())
    {
        g.fillRect (todo);
    }
    else
    {
        g.fillRect (todo.withBottom (foco.getY()));
        g.fillRect (todo.withTop (foco.getBottom()));
        g.fillRect (juce::Rectangle<int> (todo.getX(), foco.getY(),
                                          foco.getX() - todo.getX(), foco.getHeight()));
        g.fillRect (juce::Rectangle<int> (foco.getRight(), foco.getY(),
                                          todo.getRight() - foco.getRight(), foco.getHeight()));

        //  El anillo, en el acento: es lo unico que dice "esto de aqui" y tiene
        //  que leerse sobre cualquiera de las cuatro carcasas, asi que se elige
        //  el color del sistema y no un gris.
        g.setColour (ZatiColours::accent);
        g.drawRoundedRectangle (foco.toFloat().expanded (2.0f), Metrics::radio, Metrics::filoFoco);
    }

    //  guia#chapa: el numero del paso ya va en la cifra del titulo; la chapa pisaba controles.

    //  LA BOTONERA, cuando el muelle se fue arriba y ella se quedo abajo: su
    //  propio panel, del mismo papel que el muelle. Cuando el muelle va abajo
    //  la contiene y este panel es el suyo.
    if (! tourBotonera.isEmpty() && ! tourDock.contains (tourBotonera))
    {
        g.setColour (ZatiColours::chassisTop);
        g.fillRoundedRectangle (tourBotonera.toFloat(), Metrics::radio);
        g.setColour (ZatiColours::ink.withAlpha (0.85f));
        g.drawRoundedRectangle (tourBotonera.toFloat().reduced (0.5f), Metrics::radio, Metrics::filo);
    }

    //  EL MUELLE. Su sitio lo decidio resized(), en la mitad contraria a la del
    //  objetivo. Aqui solo se pinta.
    if (tourDock.isEmpty()) return;
    auto inner = tourDock.reduced (Metrics::margenFichaX, Metrics::margenFichaY);

    g.setColour (ZatiColours::chassisTop);
    g.fillRoundedRectangle (tourDock.toFloat(), Metrics::radio);
    g.setColour (ZatiColours::ink.withAlpha (0.85f));
    //  El muelle del tour SEPARA -es un panel sobre el chasis- asi que `filo`.
    g.drawRoundedRectangle (tourDock.toFloat().reduced (0.5f), Metrics::radio, Metrics::filo);

    auto titleRow = inner.removeFromTop (Metrics::bandaTitulo);
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Por pintaTitulo y no por drawText: era el UNICO titulo de ficha que no
    //  publicaba su banda, o sea el unico que el volcado de rotulos no veia -y
    //  por tanto invisible para la regla de «ningun rotulo pintado debajo de un
    //  control» y para `Tests/plano.py`, que llevaba avisando de dos fichas sin
    //  titulo y no podia avisar de esta tercera porque el aviso se saca de lo
    //  apuntado.
    pintaTitulo (g, titleRow, T (ZatiTour::titulos[tourPaso]), "titulo", true);

    //  Los puntos, por el otro lado del titulo: dicen cuantos quedan, que es la
    //  unica pregunta que alguien se hace en el primer paso de algo que no ha
    //  pedido. Son un indicador y no un control - para moverse estan ATRAS y
    //  SIGUIENTE, que miden lo que mide un dedo; un punto de siete pixeles no
    //  se puede acertar y fingir que si es peor que no tenerlos.
    //
    //  Y SON LOS DEL TRAMO: un capitulo ensenado tiene uno, dos o cuatro
    //  pasos, y veinticuatro puntos -9 px cada uno, 216 px- no caben al lado
    //  de un titulo en 280 de ancho. Hasta ocho van en puntos; mas, en cifra.
    {
        //  guia#corta: en el recorrido los puntos son los ocho suyos.
        const int n = tourCorto ? kTourCorto : tourHasta - tourDesde + 1;
        int voy = tourPaso - tourDesde;
        if (tourCorto) { voy = 0; while (voy < kTourCorto - 1 && kRecorrido[voy] < tourPaso) ++voy; }
        if (n <= 8)
        {
            auto marca = Lang::takeEnd (titleRow, n * 9);
            for (int i = 0; i < n; ++i)
            {
                auto pt = Lang::takeStart (marca, 9).withSizeKeepingCentre (5, 5);
                g.setColour (i == voy ? ZatiColours::accent : ZatiColours::inkDim.withAlpha (0.35f));
                g.fillEllipse (pt.toFloat());
            }
        }
        else
        {
            const auto cifra = Lang::ltr (juce::String (voy + 1) + "/" + juce::String (n));
            g.setColour (ZatiColours::inkDim);
            g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
            auto marca = Lang::takeEnd (titleRow, (int) std::ceil (juce::GlyphArrangement::getStringWidth (
                                                         ZatiColours::monoFont (Metrics::fMeta, true), cifra)) + Metrics::sm);
            g.drawText (cifra, marca, Lang::end());
        }
    }

    if (tourBodyArea.isEmpty()) return;
    //  guia#letra: tinta entera, interlinea 1.45 y el sentido de lectura del idioma.
    const auto& cuerpo = tourCuerpo (tourBodyArea.getWidth());
    cuerpo.draw (g, tourBodyArea.toFloat());
    juce::Rectangle<float> caja;
    for (int i = 0; i < cuerpo.getNumLines(); ++i)
        caja = i == 0 ? cuerpo.getLine (i).getLineBounds() : caja.getUnion (cuerpo.getLine (i).getLineBounds());
    UiAudit::tourTextoR = (caja + tourBodyArea.getPosition().toFloat()).getSmallestIntegerContainer();
    UiAudit::tourLetra  = tourBodyFont().getHeight();
    UiAudit::tourLinea  = cuerpo.getNumLines() > 1 ? cuerpo.getLine (1).lineOrigin.y - cuerpo.getLine (0).lineOrigin.y
                                                   : tourBodyFont().getHeight() + tourInterlinea();
    //  Las letras que JUCE se come (ver tourCuerpo) son siempre las primeras de la ultima
    //  linea. Solo se juzga si empieza en arabe: en una sigla el extremo pintado es su final.
    UiAudit::tourPerdidas = 0;
    if (cuerpo.getNumLines() > 0)
    {
        const auto& ultima = cuerpo.getLine (cuerpo.getNumLines() - 1);
        const int desde = ultima.stringRange.getStart();
        int primera = ultima.stringRange.getEnd();
        for (auto* run : ultima.runs) primera = juce::jmin (primera, run->stringRange.getStart());
        const auto letra = guiaTexto (ZatiTour::cuerpos[tourPaso])[desde];
        if (letra >= 0x0600 && letra <= 0x06ff) UiAudit::tourPerdidas = primera - desde;
    }
    UiAudit::tourTinta  = ZatiColours::ink.toDisplayString (false);
    UiAudit::tourFondo  = ZatiColours::chassisTop.toDisplayString (false);
}

//  LA FICHA MIDI. Dos verbos, la convencion escrita y lo ultimo que paso.
void MainComponent::paintMidiSheetContent (juce::Graphics& g)
{
    if (midiSheet.sheetBounds.isEmpty()) return;
    if (! midiPanel.isEmpty())
    {
        juce::Array<juce::Rectangle<int>> grupos;
        grupos.add (midiPanel);
        pintaPaneles (g, grupos, "midiPanel");
    }

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  EL TITULO DICE DE DONDE SALE Y A DONDE ENTRA, por campos y con la
    //  escalera de siempre: un fichero que se escribe con el patron equivocado
    //  no falla, se publica.
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    pintaTitulo (g, midiTitleArea,
                 campoAcampo (g.getCurrentFont(), midiTitleArea.getWidth(), "MIDI",
                              { "  " + dot + "  " + T ("PATRON %1", Lang::ltr (juce::String (selectedPattern + 1))),
                                "  " + dot + "  " + T ("PAD %1", etiquetaPad (selectedPad)) }),
                 "titulo", true);

    //  LA CONVENCION, escrita donde se actua: sin ella «do central» y «una
    //  semicorchea por paso» son dos cosas que se averiguan probando, y probar
    //  cuesta el patron que tenias escrito.
    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta).withExtraKerningFactor (0.08f));
    pintaAyuda (g, midiAyudaArea,
                T ("El do central es la nota del pad, y un paso es una semicorchea"),
                Lang::start(), Metrics::apretonAyuda, kRenglonesAyudaMidi);

    if (midiParte.isNotEmpty())
        pintaAyuda (g, midiParteArea, midiParte, Lang::start());
}

void MainComponent::paintVstSheetContent (juce::Graphics& g)
{
    if (vstSheet.sheetBounds.isEmpty()) return;

    auto* sb = uiSample[(size_t) juce::jlimit (0, kNumPads - 1, vstPad)].get();
    const int fam = (sb != nullptr) ? sb->familia : -1;
    const int pre = (sb != nullptr) ? sb->preset  : -1;
    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);

    //  LOS PANELES PRIMERO, que van DEBAJO de todo lo demas. Se deducen del
    //  maquetado -las tres bandas que resized() acaba de publicar- igual que
    //  los de la ficha del secuenciador, asi que no cuestan un pixel de alto:
    //  en esta ficha el alto es lo unico que no sobra, porque el teclado tiene
    //  que poder tocarse con el dedo.
    //
    //  Y POR `pintaPaneles`, que es de donde nunca debieron salir. Estaban
    //  rellenos a mano con `groove (0.16f)` y su propio aire, o sea la misma
    //  regla escrita dos veces con otro color y otro margen: `groove` es una
    //  SOMBRA -en LACA deja el panel a 5.3 de dE contra la tarjeta, por debajo
    //  del 6.0 que este proyecto exige- y ademas no publicaba `UiAudit::panel`,
    //  asi que los tres paneles de esta ficha eran INVISIBLES para
    //  `Tests/paneles.py`: la unica prueba que mide un panel.
    {
        juce::Array<juce::Rectangle<int>> grupos;
        for (const auto& r : { vstPanelCab, vstPanelPre, vstPanelTec,
                               vstPanelForma, vstPanelMandos, vstPanelRig })
            if (! r.isEmpty()) grupos.add (r);
        //  Y EL FILO LLEVA EL COLOR DEL PAD, que es lo unico que esta ficha
        //  puede decir y ninguna otra: las nueve que agrupan controles son de
        //  la maquina y esta es de UN pad. Ver pintaPaneles: el tinte es el
        //  zati que ese pad ya tiene en la cara, y el lado se mide.
        pintaPaneles (g, grupos, "vstGrupos",
                      fam >= 0 ? Zati::colour (Zati::forPad (vstPad)) : juce::Colour());
    }

    //  Y VOLVER CUENTA, que es la tapa que esta tanda subio a este renglon: sin
    //  nombrarla aqui el titulo se pinta DEBAJO de ella. `expo.py` lo canto con
    //  «SQUEEZE 28, ANATOMIA 28» —siete medidas por cuatro idiomas, o sea esta
    //  ficha en todas—. Es exactamente el fallo que `dejaSitio` existe para no
    //  tener, y solo protege de lo que se le nombra.
    auto titleRow = dejaSitio (vstTitleArea, { &vstCloseButton, &vstPadBtn, &vstVolver });
    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    pintaTitulo (g, titleRow,
                 T ("INSTRUMENTO") + "  " + dot + "  "
                     + T ("PAD %1", Lang::ltr (juce::String (vstPad + 1))),
                 "titulo", true);

    //  LA CHAPA DE LA FAMILIA. Es lo que hace que esta ficha se reconozca
    //  antes de leer nada, y es el MISMO dibujo que lleva el pad.
    //
    //  Y SU TINTE SE MIDE, que es lo que lo separa de un adorno. Iba con
    //  `ZatiColours::ink` -un token de PIEL- asi que el dibujo decia de que
    //  CARCASA es la app y no de que pad viene. Ahora la FORMA la dice la
    //  familia -los 5995 pares de `iconos.py` ya garantizan que esas dieciseis
    //  no se parecen- y el COLOR lo dice el pad, que es como se encuentra un
    //  sonido en esta maquina. Dos ejes y ninguno inventado.
    //
    //  Y el lado se elige midiendo contra el CHASIS y no contra el relleno del
    //  panel, por lo mismo que `pintaPaneles` ya tiene escrito: ese relleno es
    //  blanco o negro con alfa, asi que preguntarle su brillo daria el del
    //  blanco o el del negro y no el de la superficie.
    if (fam >= 0 && ! vstIconArea.isEmpty())
    {
        const auto frag = Zati::colour (Zati::forPad (vstPad));
        Iconos::dibuja (g, Iconos::deFamilia (fam), vstIconArea.toFloat(),
                        ZatiColours::bestOn (ZatiColours::chassisTop,
                                             frag.brighter (0.55f), frag.darker (0.55f)));
    }

    //  Y EL NOMBRE DE LA FAMILIA, solo. El del preset estaba tambien aqui y se
    //  fue a la pantalla: el mismo dato en dos sitios de la MISMA tarjeta, y
    //  uno de ellos lejos de las flechas que lo cambian.
    if (! vstNombreArea.isEmpty())
    {
        g.setColour (ZatiColours::ink);
        g.setFont (fuenteFamilia (vstNombreArea.getHeight()));
        pintaTitulo (g, vstNombreArea.withSizeKeepingCentre (vstNombreArea.getWidth(), 30),
                     fam >= 0 ? T (Sintes::tabla()[fam].nombre) : juce::String ("-"),
                     "chapa", true);
    }

    //  LA PANTALLA DEL PRESET, entre las dos flechas.
    //
    //  Con el numero delante: dieciseis nombres sin cuenta no dicen cuantos
    //  quedan, y una flecha que da la vuelta sin decirlo se lee como una que se
    //  ha quedado atascada. Y CENTRADO dentro del cristal, que es lo que hace
    //  que se lea como una pantalla y no como un rotulo suelto.
    if (! vstPreArea.isEmpty())
    {
        //  El texto y la fuente los dice `textoPreset` / `fuentePreset`, que
        //  es la MISMA pareja con la que `resized()` decide cuanto ancho le
        //  toca al cristal. Escritas aqui serian dos reglas.
        const juce::String txt = textoPreset (fam, pre);

        g.setColour (ZatiColours::screenBg);
        g.fillRoundedRectangle (vstPreArea.toFloat(), Metrics::radio);
        g.setColour (ZatiColours::lcdDim);
        g.drawRoundedRectangle (vstPreArea.toFloat().reduced (0.5f), Metrics::radio, Metrics::filo);

        g.setColour (ZatiColours::lcdFg);
        g.setFont (fuentePreset());
        //  Se APUNTA lo que el texto ocupa, como hace pintaTitulo: un rotulo
        //  pintado no es un componente y sin esto la regla que comprueba que
        //  ningun rotulo cae debajo de una tapa no lo ve. Centrado, asi que el
        //  rectangulo real es el centrado y no el de la izquierda.
        const int usado = juce::jmin (vstPreArea.getWidth(),
                                      (int) std::ceil (juce::GlyphArrangement::getStringWidth (
                                                           g.getCurrentFont(), txt)));
        //  Y PIDE CERO, porque ELIDE. Es la convencion que `pintaTitulo` ya
        //  tiene escrita -`elipsis ? 0.0f : ...`, o sea un rotulo que se corta
        //  con puntos suspensivos no publica ancho pedido- y este era el unico
        //  sitio de la app que publicaba el ancho REAL dibujando con `drawText
        //  (..., true)`. Con la escala de la tanda 33 salio por ahi: «14/16
        //  BRIGHT GT» pide 123 tiene 101 en 280x653, ocho CORTADO sobre un
        //  cristal que se lee «14/16 BRIGH…» y dice lo que tiene que decir.
        //  Es la misma falta que la ruta del navegador, arreglada en esta
        //  misma tanda.
        UiAudit::rotulo (vstPreArea.withSizeKeepingCentre (usado, vstPreArea.getHeight()),
                         txt, "cristal", 0,
                         g.getCurrentFont().getHeight());
        g.drawText (txt, vstPreArea, juce::Justification::centred, true);
    }

    //  EL MAPA DE LAS CINCO RAICES, entre OCT - y OCT +.
    //
    //  Un instrumento de esta app son diez zonas: cinco raices -una por octava-
    //  por dos capas de fuerza, y al tocar se elige la mas cercana. Eso es lo
    //  que lo separa de una muestra afinada, y no se veia por ningun sitio: la
    //  ficha decia "OCTAVA 0" y ese cero no dice contra que. Aqui se ve cual de
    //  las cinco va a sonar, que es exactamente lo que las dos flechas mueven.
    if (! vstOctArea.isEmpty())
    {
        const int base = vstTeclado.getBase();
        auto caja = vstOctArea;
        const int n = 5;
        const int w = juce::jmax (8, caja.getWidth() / n);

        //  Y DONDE NO CABE EL MAPA, EL NUMERO. Cinco celdas de menos de veinte
        //  pixeles no son un mapa: son cinco manchas con un digito recortado
        //  dentro. Es la misma escalera que ya deciden BANCO y PADS - lo que no
        //  cabe se cae, y lo que queda dice lo mismo con menos.
        if (w < 20)
        {
            g.setColour (ZatiColours::ink.withAlpha (0.9f));
            g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.10f));
            pintaTitulo (g, caja, Lang::ltr (juce::String (base / 12)), "seccion", true);
        }
        else
        {
            //  La raiz que sonaria: la mas cercana a la nota de abajo del teclado.
            int viva = 0, coste = 1 << 20;
            for (int i = 0; i < n; ++i)
            {
                const int c = std::abs (base - (i - 2) * 12);
                if (c < coste) { coste = c; viva = i; }
            }

            for (int i = 0; i < n; ++i)
            {
                auto celda = caja.removeFromLeft (w).reduced (Metrics::aireTapaDensa, 0);
                const bool on = (i == viva);
                g.setColour (on ? ZatiColours::accent : ZatiColours::groove (0.34f));
                g.fillRoundedRectangle (celda.toFloat(), Metrics::radioChip);
                g.setColour (on ? ZatiColours::textOn (ZatiColours::accent)
                                : ZatiColours::inkDim);
                g.setFont (ZatiColours::monoFont (Metrics::fMeta, on));
                g.drawText (Lang::ltr (juce::String (i - 2)), celda, juce::Justification::centred);
            }
        }
    }

    //  LOS NOMBRES DE LOS DOCE MANDOS, y salen de la FAMILIA.
    //
    //  `claveDeMando` no vale aqui, que es la tabla slider->clave con la que se
    //  pintan los del pad y los del rack: la de estos ocho no es fija - los
    //  cuatro primeros los dice la forma, y por eso hay dieciseis instrumentos
    //  y no uno con los numeros movidos. La misma cadena que `refrescaMandosVst`
    //  pone como nombre accesible: lo que se ve y lo que lee TalkBack no pueden
    //  ser dos textos mantenidos a mano.
    if (fam >= 0 && vstMandos.size() == Sintes::kMandos && ! vstPanelMandos.isEmpty())
    {
        g.setColour (ZatiColours::ink.withAlpha (Metrics::alfaSeccion));
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
        for (int i = 0; i < Sintes::kMandos; ++i)
            if (auto* k = vstMandos[i])
                if (! k->getBounds().isEmpty())
                    g.drawText (T (Sintes::mando (fam, i)),
                                bandAbove (*k, ZatiLookAndFeel::kKnobName, ZatiLookAndFeel::kKnobNameGap, ZatiLookAndFeel::kKnobNameBleed),
                                juce::Justification::centred);
    }

    if (! vstPieArea.isEmpty())
    {
        g.setColour (ZatiColours::inkDim);
        g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.06f));
        //  TRES lineas y no dos, y no cuesta un pixel: la banda mide 40 px y
        //  `fMeta` son diez unidades, o sea que tres renglones caben dentro de
        //  lo que ya se reservaba. Con dos, la frase merged -que dice el gesto
        //  del teclado Y los doce mandos- se cortaba por la mitad, y media
        //  frase de ayuda se lee como un fallo.
        //  Y CUAL DE LAS DOS FRASES lo dice `sostiene`, que es el MISMO campo
        //  con el que `triggerPad` decide si la nota se sostiene o se acaba
        //  sola: NUEVE familias de las veinticuatro no sostienen -eran siete de
        //  dieciseis antes de que entraran las ocho nuevas-, asi que «suena
        //  mientras lo tengas tocado» era falso en casi la mitad de la ficha.
        const bool sost = (fam >= 0) && Sintes::tabla()[fam].sostiene;
        pintaAyuda (g, vstPieArea,
                    sost
                      ? T ("El teclado suena mientras lo tengas tocado. Los doce mandos afinan este preset y VOLVER lo devuelve.")
                      : T ("El teclado suena y cada nota se acaba sola. Los doce mandos afinan este preset y VOLVER lo devuelve."),
                    Lang::start (juce::Justification::top), 1.0f, 3);
    }
}

//  Each row says three things: which effect, whether it is switched on at
//  all, and how much of THIS pad is going into it. The middle one matters
//  because a send at 100 into an effect whose own MIX is down makes no
//  sound, and without saying so the fader looks broken.
//  The sheet says three things, in the order you need them: what the button is
//  about to do, in words; how many pieces; and the exact list of pads it will
//  write. Nothing here is a surprise by the time the red button is reachable.
//  El titulo de la ficha XY dice las tres cosas que hay que saber sin tocar
//  nada: que efecto estas tocando, si esta sonando ahora mismo, y que hace
//  soltar el dedo. La ultima es la que decide si te atreves a usarlo en medio
//  de un tema.
void MainComponent::paintXySheetContent (juce::Graphics& g)
{
    //  El panel pinta su propia tarjeta: no hay Sheet debajo que la dibuje, y
    //  no la hay a proposito - una tarjeta con velo se traga los toques que
    //  van a los pads, que es justo lo que este panel no puede hacer.
    const auto card = xyPanel.getLocalBounds().toFloat();
    if (card.isEmpty()) return;
    constexpr float rad = Metrics::radio;

    g.setColour (ZatiColours::groove (0.55f));
    g.fillRoundedRectangle (card.translated (0.0f, 4.0f).withTrimmedBottom (4.0f), rad);
    g.setColour (ZatiColours::chassisTop);
    g.fillRoundedRectangle (card, rad);
    g.setColour (ZatiColours::ink.withAlpha (0.85f));
    g.drawRoundedRectangle (card.reduced (0.75f), rad, Metrics::filo);

    const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00B7);
    auto inner = xyPanel.getLocalBounds().reduced (Metrics::margenFichaX, Metrics::margenFichaY);

    g.setColour (ZatiColours::ink.withAlpha (0.9f));
    g.setFont (ZatiColours::labelFont (Metrics::fLabel, 0.14f));
    //  Se para antes del interruptor, que ahora comparte fila con el. Sin el
    //  tope, "XY - DLY - EN ESPERA" en arabe pasa por debajo de MOMENTANEO.
    {
        //  EL RENGLON QUE EL MAQUETADO RESERVO -`Metrics::hit`- y el titulo
        //  centrado en el, como en las otras once fichas. El pintor carvaba su
        //  propio 16 desde arriba y dejaba el texto DOCE pixeles por encima del
        //  centro de la cruz y de MOMENTANEO.
        auto row = centraEnRenglon (inner.removeFromTop (Metrics::hit)
                                        .withHeight (Metrics::bandaTitulo));
        //  Y las dos tapas se comparan TAL CUAL: cuelgan de XyPanel, o sea que
        //  sus limites ya estan en el espacio en el que este pintor dibuja.
        //  `getLocalArea (this, ...)` las llevaba a las coordenadas de la CARA
        //  -catorce pixeles a la derecha y seis mas abajo- que es justo la
        //  trampa contra la que avisa el comentario que habia aqui, escrita al
        //  reves.
        row = dejaSitio (row, { &xyLatchButton, &xyCloseButton });

        //  Y SI NO HAY EFECTO EN NINGUNA RANURA, LO DICE.
        //
        //  `xyFx` arranca en 0 -o sea FLT- y el titulo lo nombraba pasara lo
        //  que pasara, asi que con la maquina recien abierta la pagina decia
        //  «XY · FLT · EN ESPERA» con las seis ranuras a «+». Nombra un efecto
        //  que no esta puesto, y las seis tapas de debajo lo desmienten en la
        //  misma pantalla: dos verdades a la vez es como se pierde la confianza
        //  en lo que dice la maquina. Es la misma figura que el canal 31
        //  fantasma — un mando apuntando a algo que no esta.
        //
        //  Lo que se dice es lo que hay que hacer, no un hueco: «PON UN EFECTO»
        //  contesta la unica pregunta que tiene sentido en ese estado.
        const bool hayQueTocar = fxEstaPuesto (xyFx);
        //  Y ENCENDIDO SOBRE UN CANAL SIN PADS NO SUENA NADA: lo que se dice
        //  es lo que falta, con la misma cifra que la cara (ux-flujos#12).
        int entran = 0;
        for (int i = 0; i < kNumPads; ++i)
            if (padHasSample[(size_t) i] && engine.getPadCanal (i) == canalActual) ++entran;
        const auto punto = "  " + juce::String (dot) + "  ";
        const auto dice  = hayQueTocar ? T (nombreLargoFx (xyFx))
                                           + punto + (! fxEncendido (xyFx) ? T ("EN ESPERA")
                                                          : entran > 0       ? T ("SUENA")
                                                                             : T ("%1 PADS", "0"))
                                       : T ("PON UN EFECTO");
        //  LO QUE CABE ENTERO, y no el largo cortado: en 280 decia «XY . PON ...».
        juce::String titulo = T ("XY");
        for (const auto& t : { T ("XY") + punto + dice, dice, hayQueTocar ? T (nombreLargoFx (xyFx)) : T ("XY") })
            if (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) <= (float) row.getWidth()) { titulo = t; break; }
        pintaTitulo (g, row, titulo, "titulo", true);
    }

    g.setColour (ZatiColours::inkDim);
    g.setFont (ZatiColours::monoFont (Metrics::fMeta, true).withExtraKerningFactor (0.10f));
    {
        //  Y LA AYUDA, IGUAL: con las seis ranuras vacias, «entra al tocar y sale
        //  al soltar» describe algo que no va a pasar. Se dice como se llega a
        //  que pase, que es lo que hace falta en esa pantalla.
        const auto ayuda = ! fxEstaPuesto (xyFx)
                             ? T ("toca un + para poner uno")
                             : xyLatch ? T ("se queda donde lo dejes")
                                       : T ("entra al tocar y sale al soltar");
        //  Y en la banda que el maquetado le reservo DEBAJO del renglon del
        //  titulo, no dentro de el: el pintor se comia el renglon en 16 px y
        //  dibujaba esta linea a la altura de las tapas, dejando muertos los
        //  catorce de abajo. Es el mismo hallazgo que ya costo una medida en
        //  la cabecera del RACK.
        const auto banda = antesDe (inner.removeFromTop (Metrics::bandaSubtitulo),
                                    xyLatchButton);
        pintaAyuda (g, banda, ayuda, Lang::start());
    }

}
