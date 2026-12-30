#pragma once

#include <JuceHeader.h>
#include "AccionMantener.h"
#include "SampleBuffer.h"
#include "Iconos.h"
#include "ZatiLookAndFeel.h"
#include "Zati.h"
#include "PadArt.h"

// ============================================================================
//  PadButton — a sample pad tile: big index (Oswald), sample name (mono), and
//  a mini min/max waveform. States: empty / loaded / selected / playing, with
//  a trigger flash. Original ARTiFACTS "arctic" look. UI thread only.
// ============================================================================
class PadButton : public juce::Button,
                  private juce::Timer
{
public:
    //  EL GOLPE SALE AL APOYAR EL DEDO, NO AL LEVANTARLO.
    //
    //  Un pad de percusion disparaba por `onClick`, y el click de JUCE llega
    //  al SOLTAR: cada golpe de bateria llevaba encima todo el tiempo que el
    //  dedo pasara sobre el pad -de cuarenta a ciento veinte milisegundos, sin
    //  tope- en la app cuyo argumento entero es la latencia. Este mismo fichero
    //  ya lo tenia escrito dos parrafos mas abajo para el modo tecla y lo
    //  llamaba «tolerable en percusion»: no lo es. La fuerza se captura en
    //  `mouseDown` desde el primer dia, asi que el dato ya estaba.
    //
    //  Y con esto MANTENER TAMBIEN SUENA, que es lo que el parrafo de `onHold`
    //  decia que no pasaba. Se acepta a proposito: en un sampler de pads tocar
    //  un pad suena siempre, el modo tecla de esta misma clase ya sonaba al apoyar, y
    //  la alternativa era retrasar CADA golpe 420 ms para que el gesto de
    //  mantener fuera mudo.
    explicit PadButton (int idx) : juce::Button (juce::String (idx + 1)), index (idx)
    {
        setTriggeredOnMouseDown (true);
    }

    //  HOLD A PAD TO EDIT IT.
    //
    //  Reaching a pad's own settings took a tap - which PLAYS it, in the
    //  middle of whatever you are recording - and then a second tap on PADS.
    //  Two actions, one of them audible, to answer "what is this pad doing".
    //  Holding the pad goes straight there.
    //
    //  Y SUENA IGUAL, que es lo que este parrafo prometia al reves. Decia «the
    //  press that opens the sheet is swallowed» y dejo de ser verdad el dia que
    //  el disparo se movio al `mouseDown` de abajo: el click sale al APOYAR, o
    //  sea 420 ms antes de que este `onHold` exista. Se acepta a proposito -en
    //  un sampler de pads tocar un pad suena siempre- y lo que costo fue que la
    //  ficha GESTOS y el manual siguieran diciendo «sin sonar» tres tandas.
    //
    //  Fires AT the threshold with the finger still down, like the effect
    //  keys, because a gesture you only find out about on release is one
    //  nobody believes in.
    std::function<void()> onHold;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    { return std::make_unique<AccionMantener> (*this, onHold); }   // accesibilidad#3

    // ------------------------------------------------------------------------
    //  MODO TECLA: el pad deja de ser un golpe y pasa a ser una nota.
    //
    //  Un pad de percusion suena entero y se acaba solo, asi que da igual
    //  cuando levantes el dedo. Un INSTRUMENTO sostiene: su zona da vueltas
    //  mientras la nota dure, y sin un "suelta" no se acaba NUNCA. Es decir que
    //  esto no es un adorno - sin ello un pad con un colchon se queda sonando
    //  hasta que lo pises con otro golpe.
    //
    //  Asi que la nota empieza al APRETAR y se suelta al LEVANTAR, y lo que
    //  dura es lo que tengas el dedo encima. Varios pads a la vez son varias
    //  notas a la vez: la reserva de voces ya es comun, no hace falta nada.
    //
    //  Y MANTENER SIGUE ABRIENDO SU FICHA, que es lo que este parrafo negaba.
    //
    //  Decia «en este modo no hay mantener-para-editar: una nota de mas de 420
    //  ms abriria la ficha a media frase», y de ahi salio que la puerta de un
    //  instrumento fuera solo la pestana PAD. Llego del telefono con estas
    //  palabras: «cuando mantienes el pad para entrar en ajustes, como en pad
    //  cuando es un sonido, pero cuando es un instrumento, no funciona, no es
    //  la misma logica». Y es exacto: quince pads de los dieciseis hacen una
    //  cosa y el que lleva instrumento hace otra, sin que nada lo diga.
    //
    //  Lo que NO se paga por arreglarlo, y es lo que lo hace barato: la nota no
    //  se toca. El «suelta» sigue saliendo del `mouseUp` de abajo -JUCE
    //  mantiene la captura del raton en quien recibio el `mouseDown`, asi que
    //  el levantar llega a este pad con la ficha delante-, o sea que la nota
    //  suena hasta que levantas el dedo exactamente igual que antes. Medido:
    //  mantener 500 ms deja la ficha del instrumento abierta y **0 voces vivas**
    //  al soltar.
    //
    //  Lo que SI cuesta, dicho y no escondido: una nota sostenida desde la
    //  REJILLA levanta la ficha a los 420 ms. Se acepta porque la alternativa
    //  medida es peor —dos gestos distintos para la misma tapa segun lo que
    //  lleve dentro— y porque el sitio donde se toca un instrumento con notas
    //  largas es el teclado de esa misma ficha y el piano roll, que escriben
    //  cualquier duracion.
    std::function<void (float vel)> onNotaOn;
    std::function<void()>           onNotaOff;

    void setModoNota (bool b)          { if (modoNota != b) { modoNota = b; repaint(); } }
    bool enModoNota() const noexcept   { return modoNota; }
    //  La nota salio del dedo (mouseDown); si no, el click vino del lector (accesibilidad#25).
    bool tomaNotaDeDedo() noexcept     { const bool b = notaDeDedo; notaDeDedo = false; return b; }

    //  LO QUE LEE TALKBACK, AQUI DENTRO. La tapa dibuja su numero y su onda, asi que sin nombre se anuncia «boton». Lo
    //  ponia solo `refreshPadArt`, que es uno de los quince que llaman a `setSampleInfo`: abrir, NUEVO, deshacer y trocear
    //  dejaban el de antes, y recien instalada los dieciseis decian VACIO con el kit puesto (telefono).
    void nombra()
    {
        setTitle (T ("Pad %1", juce::String (index + 1)));
        setDescription (loaded ? padName : T ("vacio"));
    }

    //  start01/end01 are the pad's own trim window. After an auto-chop all
    //  sixteen pads point at ONE buffer with sixteen windows, so a sparkline
    //  drawn from the whole buffer made every tile identical — half the tile
    //  carrying no information at all. Each pad draws only its slice.
    void setSampleInfo (SampleBuffer::Ptr sb, const juce::String& name,
                        float start01 = 0.0f, float end01 = 1.0f)
    {
        loaded = (sb != nullptr);
        padName = name;
        nombra();
        //  Y SI ES UN INSTRUMENTO, SU DIBUJO EN VEZ DE LA ONDA.
        //
        //  La onda de un instrumento no dice nada: son varias zonas pegadas, asi
        //  que el garabato que sale es el mismo para los 384 y ademas no se
        //  parece a lo que suena. El dibujo si dice cual de las veinticuatro
        //  familias es, que es lo unico que hace falta saber de un vistazo -y
        //  cabe donde el nombre no: "CUERDA PULS ENSEMBLE" en una tapa de 60 px
        //  sale cortado a la mitad.
        instr = (sb != nullptr) ? Iconos::deFamilia (sb->familia) : Iconos::Id::ninguno;
        buildSpark (sb.get(), start01, end01);
        repaint();
    }
    //  Sixteen envelopes redrawn on every flash is the one cost on this tile
    //  with no musical return, so an entry-level phone spends it on the voice
    //  pool instead (see DeviceTier). The tile keeps its number, its colour
    //  and its name.
    void setArtEnabled (bool shouldDrawArt)
    {
        if (art == shouldDrawArt) return;
        art = shouldDrawArt;
        if (! art) spark.clearQuick();
        repaint();
    }

    //  What is on this pad, for the bench (see UiAudit.h). "Did the sound
    //  survive leaving the app" is the one piece of state a layout dump has
    //  to carry, because it is the one the user keeps losing.
    bool hasSample() const noexcept { return loaded; }
    int  getIndex()  const noexcept { return index; }
    const juce::String& sampleName() const noexcept { return padName; }

    //  Parte un nombre por donde se lee -espacio, guion o subrayado- y, si no
    //  hay ninguno, por la letra que ya no cabe.
    static constexpr float kAltoRenglon = 12.0f, kAltoDosRenglones = 76.0f;
    static juce::StringArray enRenglones (const juce::String& nombre, const juce::Font& f, float ancho, int max)
    {
        auto cabe = [&] (const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t) <= ancho; };
        if (nombre.isEmpty()) return {};
        if (max < 2 || cabe (nombre)) return { nombre };
        int n = nombre.length();
        while (n > 1 && ! cabe (nombre.substring (0, n))) --n;
        const int corte = nombre.substring (0, n + 1).lastIndexOfAnyOf (" _-");
        if (corte > 0) return { nombre.substring (0, juce::jmin (n, nombre[corte] == ' ' ? corte : corte + 1)).trimEnd(),
                                nombre.substring (juce::jmin (n, corte + 1)).trimCharactersAtStart (" _-") };
        return { nombre.substring (0, n), nombre.substring (n) };
    }

    void setZati (int z) { if (zati != z) { zati = z; repaint(); } }
    int  getZati() const { return zati; }
    void setSelected (bool s) { if (selected != s) { selected = s; repaint(); } }
    void setPlaying  (bool p) { if (playing  != p) { playing  = p; repaint(); } }
    //  Solo si cambia: `refreshPad` lo pide para los 64 al elegir un pad, y
    //  sin la guarda eran dieciseis tapas repintadas por un toque en una.
    void setFlash    (float f) { if (! juce::exactlyEqual (flash, f)) { flash = f; repaint(); } }
    float getFlash() const noexcept { return flash; }

    //  CALLADO POR UN SOLO DE OTRO. Un solo se pone en la mesa, y la mesa tapa
    //  la rejilla: hasta hoy la cara no decia nada de que doce pads estuvieran
    //  mudos, asi que tocabas uno y no sonaba. Se dibuja con el mismo susurro
    //  que un pad VACIO —«este pad SERIA turquesa»— porque es exactamente lo
    //  que significa: esta puesto y no se oye.
    void setMudo (bool m) { if (mudo != m) { mudo = m; repaint(); } }

    //  Y EL MODO ARMADO, VISTO DONDE SE ACTUA. La tapa encendida esta en una
    //  fila y el dedo esta en la rejilla: con LOAD, REC o SOLO armados, tocar
    //  un pad hace algo que no es sonar, y hasta hoy eso solo se sabia mirando
    //  a otro sitio. El anillo es del color del modo y va por FUERA del borde
    //  del pad, asi que no pisa el zati -que es como se encuentra un sonido en
    //  esta maquina- ni el anillo de seleccion, que va por dentro.
    void setModo (juce::Colour c)
    {
        if (modoTinte == c) return;
        modoTinte = c;
        repaint();
    }

    //  How hard the last strike was, 0.35 to 1.
    //
    //  A touchscreen has no strike force. Pressure (MouseEvent::pressure) is
    //  the only honest source, and where the platform gives it, it is used -
    //  see mouseDown.
    //
    //  SIN PRESION, EL GOLPE ES FIJO: `kFuerzaTapeo`. Aqui se leia la ALTURA
    //  del dedo sobre el pad -arriba 1.0, abajo 0.35- con el argumento de que
    //  «asi lee un tambor su parche», y no es verdad: un parche no suena mas
    //  flojo por golpearlo mas abajo. Eran unos 9 dB de diferencia entre dos
    //  toques iguales segun donde cayera el dedo -medido en el banco: 0.97,
    //  0.68 y 0.38 en y = 0.05, 0.5 y 0.95-, y la persona lo conto asi: «los
    //  golpes tienen que ser de la misma intensidad al tapear». Ver
    //  `Tests/pasos.py`.
    static constexpr float kFuerzaTapeo = 1.0f;
    float getLastVelocity() const noexcept { return lastVelocity; }

    //  ...and where the platform DOES report a real force, use it.
    //
    //  ON ANDROID TODAY IT NEVER DOES, and that is worth writing down rather
    //  than leaving as a surprise: juce_Windowing_android.cpp hands every
    //  touch event MouseInputSource::defaultPressure, which is 0.0f, and
    //  isPressureValid() is `pressure > 0 && pressure < 1`. So on a phone this
    //  branch is dead and every tap plays at `kFuerzaTapeo`.
    //
    //  It stays because it costs one comparison, because it is correct on the
    //  platforms that do supply the figure (a stylus, a desktop tablet), and
    //  because the day JUCE passes MotionEvent.getPressure() through, this
    //  starts working with no other change. What it must not do is pretend:
    //  the announcement it triggers cannot appear on an Android build.
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = false;
        //  CON UN MODO ARMADO NO HAY GESTO DE MANTENER. Con LOAD armado, tocar un pad abre el
        //  navegador y `padClicked` se va; el temporizador seguia corriendo, asi
        //  que 420 ms despues la ficha del pad se levantaba ENCIMA del navegador
        //  que acababas de pedir. Con SOLO armado, igual: «tocar aisla y no
        //  suena» y a la mitad de un segundo aparece una ficha que nadie pidio.
        //  Un modo armado ya cambia lo que hace el dedo -eso es lo que dice el
        //  anillo-, asi que mantener seria un TERCER significado en el mismo
        //  gesto, que es lo que esta casa lleva escrito que no se puede
        //  aprender. La pregunta no se escribe otra vez: el pad ya tiene la
        //  respuesta, que es el anillo que `tinteDelModo` le acaba de poner.
        //  Y EN MODO TECLA SI LO HAY, que es la mitad que faltaba: ver el
        //  parrafo de `onHold`. La nota no se interrumpe — la suelta el
        //  `mouseUp`, que llega igual con la ficha delante.
        if (modoTinte.isTransparent()) startTimer (Metrics::pulsacion());

        if (e.isPressureValid())
        {
            //  A finger at rest on a capacitive panel reads around 0.1-0.2 and
            //  a firm strike around 0.5-0.7; full scale is almost never seen,
            //  so mapping 0..1 straight through would make every hit soft.
            //  0.08..0.65 is the range a hand actually covers.
            const float f = juce::jlimit (0.0f, 1.0f, (e.pressure - 0.08f) / (0.65f - 0.08f));
            lastVelocity = juce::jmap (f, 0.35f, 1.0f);
            usedPressure = true;
        }
        else
        {
            lastVelocity = kFuerzaTapeo;
            usedPressure = false;
        }

        //  Y AQUI, no en el click: el click de JUCE llega al LEVANTAR, asi que
        //  un pad disparado por onClick le suma al golpe todo el tiempo que el
        //  dedo pase encima. En una nota es la diferencia entre tocar y no - y
        //  en percusion tambien, que es lo que `setTriggeredOnMouseDown`
        //  arregla arriba: la fuerza ya esta puesta cuando el click sale.
        notaDeDedo = modoNota;
        if (modoNota && onNotaOn) onNotaOn (lastVelocity);

        juce::Button::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
            stopTimer();
        juce::Button::mouseDrag (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();
        //  La nota se suelta SIEMPRE, aunque el dedo haya salido del pad: un
        //  arrastre fuera y un levantar dentro tienen que acabar los dos en
        //  silencio, o queda una voz colgada que solo se apaga con el panico.
        if (modoNota && onNotaOff) onNotaOff();
        //  Y ESTO YA NO SE TRAGA NADA, pero se queda: el click salio en el
        //  `mouseDown`, asi que a estas alturas no hay disparo que evitar. Lo
        //  que si hace es devolver la tapa a su estado normal sin que JUCE
        //  vuelva a pasar por su maquinaria de click - un `held` que llegara
        //  aqui con el boton todavia «down» dejaria el pad encendido.
        if (held) { setState (buttonNormal); notaDeDedo = false; return; }
        juce::Button::mouseUp (e); notaDeDedo = false;   // accesibilidad#25
    }

    //  DOS PUERTAS PARA EL BANCO, con la misma forma que las de `EqCurve`: en
    //  un escritorio no hay bucle de mensajes que dispare un `Timer`, asi que
    //  sin esto el mantener solo se puede medir llamando a `onHold` -que es
    //  justo donde el fallo no existe, porque se salta el `startTimer` que lo
    //  decide-. La primera dice si el reloj quedo armado y la segunda lo vence
    //  como lo venceria el sistema.
    bool mantenerArmado() const noexcept { return isTimerRunning(); }
    //  Y VENCE SOLO SI ESTABA ARMADO, que es lo que hace que la cifra de la
    //  ficha diga algo: un reloj que no corre no vence nunca, asi que con el
    //  gesto quitado a proposito el banco tiene que ver lo que ve el dedo
    //  -que no se abre nada- y no una ficha abierta a mano por la prueba.
    void venceElMantener()               { if (isTimerRunning()) timerCallback(); }

    //  Which signal the last strike came from, so the app can say so once
    //  rather than leaving the player to guess why the pads got expressive.
    bool lastStrikeUsedPressure() const noexcept { return usedPressure; }

    void paintButton (juce::Graphics& g, bool /*over*/, bool down) override
    {
        //  Same construction as every other cap in the instrument: the pad is
        //  a printed plate resting on a solid block of ink, and striking it
        //  moves the plate down onto the block. Sixteen of these are the
        //  largest thing on screen, so if they stayed flat while the buttons
        //  gained depth the two would read as belonging to different machines.
        const float lift = ZatiLookAndFeel::kCapLift;
        auto r = getLocalBounds().toFloat().reduced (0.5f).withTrimmedBottom (lift);
        const float rad = Metrics::radio;   // square, not rounded — matches the flat button caps

        if (down) r = r.translated (0.0f, lift);

        // A loaded pad wears its zati colour: 30% fill, full-strength border,
        // and a solid top stripe. The stripe plus the always-drawn number are
        // the non-chromatic reinforcement the spec requires — the pad must
        // still be readable when the hue is not.
        const juce::Colour frag = Zati::colour (zati);

        //  An EMPTY pad used to be sixteen identical grey squares: the whole
        //  face went colourless the moment a project was closed, and the grid
        //  said nothing about which pad was which until something was loaded
        //  into it. It carries its own colour now, at a twelfth of the
        //  strength a loaded one does - enough for the matrix to read as a
        //  spectrum from across a table, far too little to be mistaken for a
        //  pad that has a sound in it.
        //  A LOADED pad wears its colour. It was at 30% - a wash so pale that
        //  the zati system, which is the whole way you find a sound on this
        //  grid, said almost nothing. Now that the pads sit on a kraft plate
        //  instead of on paper the same colour has something to read against,
        //  so it can carry its real weight. Empty stays a whisper: the
        //  difference between "this pad IS turquoise" and "this pad would be
        //  turquoise" has to survive a glance.
        //  Los dos colores de reposo salen de PadArt, que es de donde los coge
        //  tambien el icono del lanzador: dos escrituras del mismo pad se
        //  separan, y el sintoma seria «el icono ya no se parece a la app».
        //  Un pad callado por el solo de otro se pinta como uno vacio: no es un
        //  estado nuevo que inventar, es el que ya dice «de este color, y sin
        //  nada que suene».
        const bool suena = loaded && ! mudo;
        //  UNA SOLA TINTA EN LOS DIECISEIS, la que contrasta con el plato: el cuerpo se corre lo justo para que su numero
        //  se lea (4.5 a 1, que es letra grande) y la banda del nombre, para 7.
        const auto tintaPad = ZatiColours::textOn (ZatiColours::plate);
        juce::Colour base   = PadArt::cuerpoDe (frag, suena);
        if (suena) base = ZatiColours::aparta (ZatiColours::plate.overlaidWith (base), tintaPad, ZatiColours::kAA);
        juce::Colour edge   = PadArt::bordeDe  (frag, suena);
        //  The number on an empty pad was ink at 30%, on a tint that was barely
        //  there, on a plate the same value as everything else - three weak
        //  contrasts stacked. It is the only thing an empty pad has to say.
        //  MEDIDO CONTRA EL RELLENO QUE LLEVA DEBAJO, no contra la carcasa.
        //  Estos alfas se ajustaron con la tinta de PAPEL, que es casi negra
        //  sobre un fragmento de tono medio. En LACA la tinta es crema, y el
        //  mismo 0.92 sobre el mismo fragmento es un numero claro sobre un
        //  color claro. textOn elige el lado que contrasta y el alfa se queda
        //  diciendo lo que decia: cuanto pesa, no de que color es.
        //  Y LO QUE HAY DEBAJO ES EL CUERPO SOBRE EL PLATO, no el cuerpo solo:
        //  cargado va al 62 %, y textOn medido contra un color a medias
        //  elegia tinta oscura sobre un rojo que en pantalla es #933C36 -1,7:1
        //  en la feria (J3)-. Se mide contra el color opaco que se ve.
        const juce::Colour fondo = ZatiColours::plate.overlaidWith (base);
        juce::Colour idxCol = ZatiColours::textOn (fondo).withAlpha (loaded ? 1.0f : 0.72f);
        //  inkDim on a 30% fragment fill measured 3.25-4.02:1 across the eight
        //  colours — under the 4.5 needed for 9px text on every one of them.
        //  Ink at 0.75 clears it on the worst (5.84:1) and still reads as
        //  secondary against the pad's own numeral.
        juce::Colour nmCol  = ZatiColours::textOn (fondo);
        if (suena) idxCol = nmCol = tintaPad;
        juce::Colour sparkCol = loaded ? frag.darker (0.35f)
                                       : ZatiColours::textOn (base).withAlpha (0.30f);
        bool onAccent = false;

        if (playing || flash > 0.55f)
        {
            onAccent = true;
            base   = frag;
            edge   = frag.brighter (0.35f);
            //  Pick by measured contrast, not by a brightness threshold. The
            //  old 0.55 cut put red and violet on white at 3.6:1 and 3.9:1
            //  when ink beats white on all eight fragment colours — the
            //  threshold was simply the wrong test.
            idxCol = ZatiColours::textOn (frag);
            nmCol  = idxCol.withAlpha (0.9f);
            sparkCol = idxCol.withAlpha (0.85f);
        }
        else if (flash > 0.0f)
        {
            base = base.interpolatedWith (frag, juce::jlimit (0.0f, 1.0f, flash));
        }
        if (down) base = base.darker (0.06f);

        //  Cuerpo, bloque de profundidad y banda: los tres por PadArt. La banda
        //  la decide el estado - solida si el pad tiene sonido, de contorno si
        //  esta vacio -«el hueco esta y es de ese color, solo que no tiene nada
        //  dentro»- y ninguna si esta sonando, porque ahi el cuerpo entero YA
        //  es el color.
        PadArt::fondo (g, r, base, frag,
                       (loaded && ! onAccent) ? PadArt::Banda::solida
                                              : (! loaded ? PadArt::Banda::fantasma
                                                          : PadArt::Banda::ninguna),
                       1.0f, ! down);

        //  EL DIBUJO DEL INSTRUMENTO, donde iria la onda. Del alto de la
        //  tapa y no de un numero a mano: en un movil el pad mide 60 px y en
        //  una tableta 120, y un dibujo pensado para el primero sale perdido
        //  en el segundo. Es la misma regla que ya tiene reparteTapa.
        if (loaded && instr != Iconos::Id::ninguno)
        {
            const float lado = juce::jlimit (16.0f, 40.0f, r.getHeight() * 0.40f);
            const auto caja = juce::Rectangle<float> (lado, lado)
                                  .withCentre ({ r.getCentreX(), r.getCentreY() + 2.0f });
            Iconos::dibuja (g, instr, caja, sparkCol.withAlpha (onAccent ? 0.95f : 0.72f));
        }
        // Sparkline (behind the labels).
        else if (loaded && spark.size() > 2)
        {
            auto wr = r.reduced (9.0f, 0.0f);
            const float cy = r.getCentreY() + 2.0f;
            const float halfH = 15.0f;
            const int n = (int) spark.size() / 2;
            g.setColour (sparkCol.withAlpha (onAccent ? 0.9f : 0.5f));
            juce::Path p;
            for (int i = 0; i < n; ++i)
            {
                const float x = wr.getX() + wr.getWidth() * (float) i / (float) (n - 1);
                const float yTop = cy - spark[(size_t) (i * 2 + 1)] * halfH;
                (i == 0) ? p.startNewSubPath (x, yTop) : p.lineTo (x, yTop);
            }
            for (int i = n - 1; i >= 0; --i)
            {
                const float x = wr.getX() + wr.getWidth() * (float) i / (float) (n - 1);
                const float yBot = cy - spark[(size_t) (i * 2)] * halfH;
                p.lineTo (x, yBot);
            }
            p.closeSubPath();
            g.fillPath (p);
        }

        // Index (Oswald) top-left.
        PadArt::numero (g, r, index + 1, idxCol, 1.0f);

        // Name (mono) bottom.
        //  UNA FRANJA BAJO EL NOMBRE, de lo justo para leerlo. En amarillo,
        //  verde y turquesa el cuerpo es un tono medio y ni la tinta ni la
        //  crema llegaban a 4,5:1 (feria J3: HAT 2,6, CONGA 2,4). En vez de
        //  oscurecer el pad entero -el color es como se encuentra un sonido- se
        //  hunde solo el renglon del nombre, y lo justo: hasta que una de las
        //  dos tintas pase de 4,5:1 contra lo que queda debajo.
        //  Y EN DOS RENGLONES SI NO CABE EN UNO, donde la tapa da para ello: un
        //  proyecto de verdad ensenaba «VOCAL CHO...» en los dieciseis pads.
        const auto nombre = loaded ? padName.toUpperCase() : juce::String();
        auto cajaNombre = r.withTrimmedLeft (10.0f).withTrimmedRight (r.getWidth() < 72.0f ? 4.0f : 10.0f).reduced (0.0f, 7.0f);
        auto fuenteNombre = ZatiColours::textoFont (Metrics::fMeta).withExtraKerningFactor (0.06f);
        if (r.getHeight() < kAltoDosRenglones) fuenteNombre = ZatiColours::encajada (fuenteNombre, nombre, cajaNombre.getWidth());
        const auto renglones = enRenglones (nombre, fuenteNombre,
                                            cajaNombre.getWidth(), r.getHeight() >= kAltoDosRenglones ? 2 : 1);
        const auto rNombre = cajaNombre.removeFromBottom (kAltoRenglon * (float) juce::jmax (1, renglones.size()));
        if (loaded && ! onAccent && padName.isNotEmpty())
        {
            const auto bajo  = ZatiColours::plate.overlaidWith (base);
            nmCol = suena ? tintaPad : ZatiColours::textOn (bajo);
            const auto banda = ZatiColours::aparta (bajo, nmCol);
            if (banda != bajo)
            {
                g.setColour (banda);
                g.fillRect (r.reduced (Metrics::filo + 1.0f, 0.0f)
                             .withTop (rNombre.getY() - 4.0f)
                             .withBottom (r.getBottom() - Metrics::filo - 1.0f));
            }
        }
        g.setColour (nmCol);
        g.setFont (fuenteNombre);
        //  Nothing where there is nothing. An em dash on every empty tile was
        //  sixteen marks that carried no information: the tile already says it
        //  is empty by having no waveform and no name.
        for (int i = 0; i < renglones.size(); ++i)
            g.drawText (renglones[i], rNombre.withHeight (kAltoRenglon).translated (0.0f, kAltoRenglon * (float) i),
                        juce::Justification::bottomLeft, true);

        // Border, then focus. A loaded pad's border is its zati; focus is a
        // second, achromatic ring outside it, so selection never overwrites
        // the fragment's colour with the chassis tone.
        PadArt::borde (g, r, edge, loaded, 1.0f);

        if (selected && ! onAccent)
        {
            //  El anillo de seleccion va DENTRO del pad, asi que se mide
            //  contra el pad y no contra la carcasa: en LACA la tinta es crema
            //  y sobre un fragmento claro el anillo desaparecia justo en el
            //  pad que estabas eligiendo.
            g.setColour (ZatiColours::textOn (base).withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (2.4f), juce::jmax (1.0f, rad - 1.5f), Metrics::filoFoco);
        }

        // Playing: brighten the pad's own colour rather than adding another.
        if (playing)
        {
            g.setColour ((loaded ? frag : ZatiColours::ink).brighter (0.45f).withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.6f), rad, Metrics::filoFoco);
        }

        //  EL MODO ARMADO, EL ULTIMO Y POR FUERA. Va encima de todo porque es
        //  lo que decide que hace el dedo: si lo tapara el borde del pad o el
        //  anillo de seleccion, el aviso valdria en quince pads y no en el que
        //  estas mirando.
        if (! modoTinte.isTransparent())
        {
            g.setColour (modoTinte.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (0.9f), rad, Metrics::filoFoco);
        }
    }

private:
    void timerCallback() override
    {
        stopTimer();
        held = true;
        if (onHold) onHold();
    }

    bool held = false;
    bool modoNota = false;
    bool notaDeDedo = false;
    Iconos::Id instr = Iconos::Id::ninguno;

    void buildSpark (const SampleBuffer* sb, float start01, float end01)
    {
        spark.clearQuick();
        if (sb == nullptr || ! art) return;
        const int len = sb->buffer.getNumSamples();
        if (len < 4) return;

        const int a = juce::jlimit (0, len - 2, (int) (juce::jlimit (0.0f, 1.0f, start01) * (float) len));
        const int b = juce::jlimit (a + 1, len, (int) (juce::jlimit (0.0f, 1.0f, end01)   * (float) len));
        const int n = b - a;
        if (n < 2) return;

        // Normalise each slice to its own peak: a quiet tail slice would
        // otherwise draw as a flat line next to a loud transient one, and the
        // point of the tile art is telling them apart.
        const float* d = sb->buffer.getReadPointer (0);
        float peak = 0.0f;
        for (int i = a; i < b; ++i) peak = juce::jmax (peak, std::abs (d[i]));
        const float norm = peak > 1.0e-4f ? 0.95f / peak : 1.4f;

        //  La cuenta la hace `Onda::envolvente` y aqui solo se intercala: era
        //  el mismo bucle que el del visor grande escrito por segunda vez, con
        //  dos diferencias que ademas eran fallos -centinelas en cero, que
        //  dibujan media onda de mas en una señal con continua, y ninguna
        //  guarda para la columna vacia-.
        const int cols = 44;
        juce::Array<float> mn, mx;
        Onda::envolvente (d, b, a, n, cols, mn, mx, norm);
        for (int c = 0; c < mn.size(); ++c) { spark.add (mn[c]); spark.add (mx[c]); }
    }

    int index = 0;
    int zati = 0;                 // fragment colour, assigned by cut order
    bool  loaded = false, selected = false, playing = false;
    float lastVelocity = 1.0f;   // set by mouseDown, read by padClicked
    bool  usedPressure = false;  // ...and whether the panel gave a real force
    float flash = 0.0f;
    bool  mudo  = false;
    juce::Colour modoTinte { juce::Colours::transparentBlack };
    juce::String padName;
    juce::Array<float> spark;   // interleaved min,max per column
    bool art = true;            // whether this tile draws its waveform at all
};
