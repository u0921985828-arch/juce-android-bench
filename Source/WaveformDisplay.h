#pragma once

#include <JuceHeader.h>
#include "SampleBuffer.h"
#include <array>
#include "ZatiLookAndFeel.h"
#include "Lang.h"

// ============================================================================
//  WaveformDisplay — the hero LCD screen: the selected pad's sample drawn as a
//  filled min/max envelope on a dark panel, with a tick ruler, blue trim
//  handles and name / sample-rate readouts. Message-thread only.
// ============================================================================
class WaveformDisplay : public juce::Component
{
public:
    //  UN VISOR SE DECLARA VISOR. Pinta su fondo entero, asi que un rotulo
    //  que caiga debajo no se ve; el volcado del banco lo saca como "visor"
    //  -ver UiAudit::kindOf- y la regla TAPADO lo trata como a una tapa.
    WaveformDisplay() { getProperties().set ("visor", true); }

    void setSample (SampleBuffer::Ptr sb)
    {
        //  OTRA MUESTRA, OTRA VISTA. El zoom y el trozo que se esta mirando
        //  son de ESTA muestra: dejarlos puestos al cambiar de pad enseñaba un
        //  sesentaicuatroavo cualquiera del sonido nuevo, sin sus asas de
        //  recorte -que quedan fuera de pantalla- y sin nada que dijese por
        //  que. Se reinicia cuando cambia el buffer, no en cada llamada: si es
        //  la misma muestra, el zoom que habias puesto se queda donde estaba.
        forgetTouches();
        if (sample != sb) { zoom = 1.0f; view0 = 0.0f; if (onZoomChanged) onZoomChanged (zoom); }
        sample = sb;
        computeMinMax();
        repaint();
    }

    //  LO QUE SE ENSEÑA NO ES SIEMPRE EL BUFFER ENTERO.
    //
    //  Un pad de instrumento no lleva UNA muestra: lleva diez zonas pegadas
    //  -cinco octavas por dos capas de fuerza- y la que suena es una. Dibujar
    //  el buffer entero enseñaba diez ataques seguidos y ponia las asas de
    //  recorte sobre la tira completa, asi que arrastrar el inicio "a la mitad"
    //  no era la mitad de lo que suena: era el principio de la sexta zona.
    //
    //  Y sobre todo, el motor aplica ese recorte como FRACCION DE LA ZONA (ver
    //  triggerPad), asi que la onda y el sonido decian cosas distintas con el
    //  mismo numero. Ahora se dibuja la zona de referencia y las asas caen
    //  sobre lo que recortan.
    //
    //  Vacia -ini >= fin- es el buffer entero, que es como nace y como se queda
    //  cualquier muestra normal.
    void setVentana (int ini, int fin)
    {
        const int i = juce::jmax (0, ini), f = juce::jmax (0, fin);
        if (i == visIni && f == visFin) return;
        visIni = i; visFin = f;
        computeMinMax();
        repaint();
    }

    void setInfo (const juce::String& name, double sampleRate, double seconds, int channels)
    {
        infoName = name;
        infoRight = (sampleRate > 0.0)
                      ? juce::String (sampleRate / 1000.0, 1) + " kHz " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7"))
                        + " " + T (channels > 1 ? "STEREO" : "MONO") + " " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " "
                        + juce::String (seconds, 2) + " s"
                      : juce::String();
        repaint();
    }

    void clear() { sample = nullptr; mins.clearQuick(); maxs.clearQuick(); infoName = {}; infoRight = {}; repaint(); }

    void setTrim (float startNorm, float endNorm)
    {
        start01 = juce::jlimit (0.0f, 1.0f, startNorm);
        end01   = juce::jlimit (0.0f, 1.0f, endNorm);
        repaint();
    }

    //  LOS FUNDIDOS DE LOS BORDES, EN FRACCION DEL FICHERO.
    //
    //  Entran en milisegundos porque es lo que dice el mando, y aqui se pasan a
    //  fraccion porque es lo que dibuja este componente: la conversion necesita
    //  la frecuencia y la longitud de la muestra, y las dos las tiene el que
    //  llama - a este no le consta cual de las dos es la buena (la del fichero
    //  o la del aparato) y adivinarlo seria dibujar una curva que no es la que
    //  suena.
    //
    //  Y EL REPARTO ES EL DE LA VOZ, llamando a la misma funcion. Estaba
    //  copiado -«acotados a un tercio cada uno, IGUAL QUE EN LA VOZ»- y una
    //  copia no es igualdad: las dos llevaban el mismo tope equivocado y el
    //  dibujo confirmaba la mentira del motor en vez de desmentirla. Ver
    //  `Fundido::reparte`.
    void setFades (float inMs, float outMs, double srcRate, int srcLen)
    {
        const double n = (srcRate > 0.0 && srcLen > 0) ? (double) srcLen : 0.0;
        if (n <= 0.0) { fadeIn01 = fadeOut01 = 0.0f; repaint(); return; }

        double entra = 0.0, sale = 0.0;
        Fundido::reparte (inMs  * 0.001 * srcRate / n,
                          outMs * 0.001 * srcRate / n,
                          juce::jmax (0.0, (double) (end01 - start01)), entra, sale);
        fadeIn01  = (float) entra;
        fadeOut01 = (float) sale;
        repaint();
    }

    // One slice of the loaded source, owned by a pad. When several pads share
    // one buffer (what auto-chop produces) the display stops being "one pad's
    // sample" and becomes the map of the whole cut: every fragment drawn in
    // its own zati colour, which is the middle link of CUT -> PAD -> WAVEFORM
    // -> KNOBS.
    struct Segment
    {
        float start01 = 0.0f, end01 = 1.0f;
        juce::Colour colour;
        int padNumber = 0;
        bool selected = false;
    };

    void setSegments (juce::Array<Segment> segs)
    {
        segments = std::move (segs);
        repaint();
    }

    //  Trim by dragging the handles, which is the gesture the drawn handles
    //  have been promising all along. Editing the start of a sound by typing
    //  0.062 is the wrong instrument: you want to grab it and listen.
    std::function<void (float start01, float end01)> onTrimDragged;

    //  LO MAS ESTRECHO QUE PUEDE QUEDAR LA VENTANA, y lo dice quien sabe cuanto
    //  dura la muestra. Aqui estaba escrito 0.005 y en los mandos 0.01: la
    //  misma regla con dos numeros, y los dos en PORCENTAJE del fichero entero,
    //  que es lo que la hacia inservible en una muestra larga - el 1% de un
    //  tema de 235 s son 2.35 SEGUNDOS, asi que aislar el primer golpe de un
    //  disco era imposible por mucho que ampliaras.
    void setMinTrim (float m) { minVentana = juce::jlimit (1.0e-6f, 0.5f, m); }

    //  Tap anywhere that is not a handle and hear the sound from there. A
    //  waveform you can only look at is a picture; this is the difference
    //  between finding the downbeat by eye and finding it by ear.
    std::function<void (float pos01)> onAudition;

    //  EL MODO MARCAS, que es lo que hizo desaparecer a `ChopPreview`.
    //
    //  CORTAR tenia su propio visor de 201 lineas —onda con una marca por corte
    //  y las marcas arrastrables— y ese visor NO tenia zoom, ni pellizco, ni
    //  arrastre de la vista, ni audicion, y dibujaba solo el canal 0. Este los
    //  tiene los cuatro desde hace tandas. Era *una funcion, dos duenos*: el
    //  mismo trabajo hecho dos veces y una de las dos a medias, con el sintoma
    //  de que en una muestra de veinte segundos en un movil ajustar una marca a
    //  la muestra era imposible.
    //
    //  Es un MODO y no un visor aparte porque lo unico que cambia es que agarra
    //  el dedo: con recorte agarra las dos asas, con marcas agarra las marcas.
    //  Todo lo demas —onda, zoom, pellizco, arrastre, audicion al soltar— es
    //  identico y no se escribe dos veces.
    enum Modo { recorte = 0, marcas };
    void setModo (Modo m)
    {
        if (modo == m) return;
        modo = m;
        repaint();
    }

    //  Los cortes, EN MUESTRAS y en coordenadas del buffer entero, que es como
    //  los tiene quien manda (`chopCortes`). Aqui no se guarda una segunda
    //  lista que mantener al dia: se dibuja la suya.
    void setMarcas (const std::vector<int>& m) { marcasSrc = m; repaint(); }

    //  Se avisa al dueno y NO se toca la lista aqui, que era ya la regla del
    //  visor que esto sustituye: los cortes son suyos -los usa `applyAutoChop`-
    //  y dos copias de la misma lista son dos sitios donde una se queda vieja.
    std::function<void (int idx, int muestra)> onMarcaMueve;
    std::function<void (int muestra)>          onMarcaAnade;
    std::function<void (int idx)>              onMarcaQuita;

    //  Lo que un trozo no puede bajar: por debajo de esto no es un corte, es un
    //  click. Es el mismo numero que el recorte minimo de un pad, y viene del
    //  visor que esto sustituye.
    static constexpr int kMinTrozo = 256;

    //  Y LO QUE EL MODO MARCAS NO TIENE: la AUDICION al soltar. En modo recorte
    //  un toque en aguas abiertas suena; aqui un toque en aguas abiertas ANADE
    //  UNA MARCA, que es el gesto que traia el visor anterior. Los dos no caben
    //  en el mismo dedo -seria la cuarta cosa que significa soltar- asi que
    //  CORTAR gana zoom, pellizco, arrastre de la vista y los dos canales, y no
    //  gana audicion. Se dice aqui para que nadie lo cuente de mas.

    //  EL ZOOM, HASTA x64.
    //
    //  La pantalla mide unos 300 px y una muestra de cinco segundos son 220500
    //  numeros: cada columna de pixeles resume 735 muestras. A esa escala un
    //  chasquido de dos milisegundos es medio pixel y el principio exacto de
    //  un golpe no se puede ver, asi que el recorte se pone de oido y a la
    //  tercera. Con x64 una columna son once muestras y el ataque se ve.
    //
    //  El zoom NO cambia el recorte ni lo que suena: cambia que trozo se
    //  dibuja. start01 y end01 siguen siendo del fichero entero, que es como
    //  los guarda el pad; lo unico que hay que traducir es donde cae cada uno
    //  en pantalla.
    //  CIENTO VEINTIOCHO Y NO SESENTA Y CUATRO. Con x64 sobre un break de
    //  cuatro minutos se sigue viendo medio segundo por pantalla: para poner el
    //  inicio justo en el ataque hace falta bajar hasta el nivel de la muestra.
    static constexpr float kMaxZoom = 128.0f;
    float minVentana = 0.005f;      // ver setMinTrim

    void setZoom (float z, float centre01)
    {
        const float old = zoom;
        zoom = juce::jlimit (1.0f, kMaxZoom, z);
        if (zoom <= 1.0f) { view0 = 0.0f; }
        else
        {
            //  Se amplia alrededor de un punto, no del borde izquierdo: al
            //  ampliar desde el borde, lo que estabas mirando se va de la
            //  pantalla y hay que buscarlo otra vez.
            const float w = 1.0f / zoom;
            view0 = juce::jlimit (0.0f, 1.0f - w, centre01 - w * 0.5f);
        }
        if (! juce::approximatelyEqual (old, zoom)) computeMinMax();
        repaint();
        if (onZoomChanged) onZoomChanged (zoom);
    }

    float getZoom() const noexcept { return zoom; }

    //  El centro de lo que se esta viendo, que es el punto natural sobre el
    //  que ampliar cuando nadie ha dicho otra cosa.
    float viewCentre() const noexcept { return view0 + 0.5f / zoom; }

    std::function<void (float zoom)> onZoomChanged;

    //  DONDE CAE LA MARCA DEL CABEZAL, con margen para el suavizado de los
    //  bordes. Vacio cuando no hay nada sonando o cae fuera de lo que se ve,
    //  que es justo lo que hace falta para que el que llama pida el fotograma
    //  entero en ese caso. Es la hermana de `StepGrid::marcaDe`, y publica por
    //  lo mismo: el banco compara pixel a pixel contra ella.
    juce::Rectangle<int> marcaDe (float pos01) const
    {
        if (pos01 < 0.0f) return {};
        const auto  w  = waveArea();
        const float px = normToX (pos01);
        if (px < w.getX() - 8.0f || px > w.getRight() + 8.0f) return {};
        return juce::Rectangle<float> (px - 5.0f, w.getY() - 6.0f,
                                       10.0f, w.getHeight() + 10.0f)
                   .getSmallestIntegerContainer();
    }

    //  Where the read head is, 0..1, or negative for nothing sounding.
    void setPlayhead (float pos01)
    {
        const float p = (pos01 >= 0.0f && pos01 <= 1.0f) ? pos01 : -1.0f;
        if (std::abs (p - playhead) < 0.0005f && (p < 0.0f) == (playhead < 0.0f)) return;

        //  Y SOLO LO QUE SE MUEVE. Esto pedia la ONDA ENTERA en cada tick
        //  mientras un pad sonara con la ficha del PAD abierta, y la ficha
        //  ocupa la ventana y lleva velo: o sea el chasis, los dieciseis pads
        //  y los cuarenta controles de debajo, treinta veces por segundo, por
        //  una marca de diez pixeles. Es el mismo derroche que ya se arreglo
        //  en la rejilla de pasos, en la ultima de las tres rejillas que
        //  llevan cabezal. Medido con la maquina sonando: 41 fotogramas en 8 s.
        //
        //  El RASTRO que va detras del cabezal crece entre la marca vieja y la
        //  nueva, asi que cabe en la union de las dos. Lo que no cabe es
        //  aparecer o desaparecer: ahi el rastro entero -desde el inicio del
        //  recorte- se pinta o se borra de golpe, y eso pide el fotograma.
        const float viejo = playhead;
        const auto  antes = marcaDe (viejo);
        playhead = p;

        if (viejo >= 0.0f && p >= 0.0f)
        {
            const auto zona = antes.getUnion (marcaDe (p));
            if (! zona.isEmpty()) { repaint (zona); return; }
        }
        repaint();
    }

    //  PELLIZCAR PARA AMPLIAR.
    //
    //  Tres tapas y un arrastre bastan para llegar a x64, pero no es el gesto
    //  que la mano hace: en un telefono, ampliar es separar dos dedos, y
    //  cualquiera lo intenta antes de buscar un boton. Sin esto, el primer
    //  intento de ampliar movia el asa de recorte que hubiera debajo del
    //  segundo dedo - el gesto que se espera hacia algo distinto de lo que se
    //  espera, que es peor que no hacer nada.
    //
    //  JUCE reparte los toques por FUENTE, no por evento: cada dedo llega como
    //  su propio mouseDown/mouseDrag/mouseUp con e.source.getIndex() distinto.
    //  Asi que se guardan las dos posiciones y el gesto es la razon entre la
    //  distancia de ahora y la de cuando empezo.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (sample == nullptr) return;

        touchDown (e);
        if (numTouches() >= 2) { beginPinch(); dragging = 0; return; }

        const float t  = xToNorm ((float) e.x);
        const float ds = std::abs (t - start01), de = std::abs (t - end01);
        // Grab whichever handle is nearer, but only within a finger's width;
        // a tap in open water should not yank an edge across the sample.
        //  En pantalla, no en el fichero: con x64 dos asas separadas por una
        //  centesima estan a 190 px, y con el margen medido sobre el fichero
        //  entero cualquier toque cerca del centro agarraba una de las dos.
        const float grab = 24.0f / juce::jmax (1.0f, (float) waveArea().getWidth() * zoom);

        //  EN MODO MARCAS EL DEDO AGARRA MARCAS Y NO ASAS. El margen es el
        //  mismo `grab`, o sea VEINTICUATRO PIXELES DE PANTALLA y no una
        //  fraccion del fichero: es la razon escrita tres lineas mas arriba y
        //  vale igual aqui —con x64, dos marcas separadas por una centesima
        //  estan a 190 px—. El visor que esto sustituye lo media en pixeles por
        //  lo mismo, asi que la cuenta no cambia de casa.
        if (modo == marcas)
        {
            marcaViva = marcaEn (t, grab);
            marcaMovida = false;
            dragging = 0;
            panFrom = t;
            panView = view0;
            panned  = false;
            return;
        }

        dragging = (juce::jmin (ds, de) > grab) ? 0 : (ds <= de ? 1 : 2);
        panFrom = t;
        panView = view0;
        panned  = false;
    }

    //  Cual esta debajo del dedo, o -1. LA CERO NO SE AGARRA, que es la regla
    //  que traia el visor anterior con su razon escrita: no es un corte que
    //  alguien haya puesto, es donde empieza la muestra. Moverla o quitarla
    //  dejaria la cabeza del sonido fuera de todos los pads.
    int marcaEn (float t01, float grab) const
    {
        const int len = largoFuente();
        if (len < 2) return -1;
        int mejor = -1;
        float dm = grab;
        for (size_t i = 1; i < marcasSrc.size(); ++i)
        {
            const float d = std::abs (t01 - (float) marcasSrc[i] / (float) len);
            if (d <= dm) { dm = d; mejor = (int) i; }
        }
        return mejor;
    }

    int largoFuente() const noexcept
    {
        return sample != nullptr ? sample->buffer.getNumSamples() : 0;
    }

    int muestraDe (float t01) const noexcept
    {
        const int len = largoFuente();
        return len < 2 ? 0 : juce::jlimit (0, len - 1, (int) (t01 * (float) len));
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (sample == nullptr) return;

        touchMove (e);
        if (numTouches() >= 2)
        {
            updatePinch();
            return;
        }

        //  Un pellizco al que se le levanta un dedo NO se convierte en un
        //  arrastre: el ancla del arrastre se tomo en el mouseDown del primer
        //  dedo, hace un gesto entero, y usarla ahora daria un salto de la
        //  vista del tamano de todo lo que el pellizco haya movido. El gesto
        //  termina cuando se levantan los dos.
        if (pinching) return;

        //  Aguas abiertas y ampliado: el dedo ARRASTRA LA VISTA. Es el gesto
        //  que ya hace la rejilla de pads para cambiar de banco, y es el unico
        //  que no gasta pantalla en barras de desplazamiento.
        //  Arrastrar una marca. Antes que el arrastre de la vista, que es lo
        //  que hace que una marca agarrada no pasee la onda.
        if (modo == marcas && marcaViva > 0)
        {
            if (std::abs ((float) e.x - (float) e.getMouseDownX()) > 4.0f) marcaMovida = true;
            if (marcaMovida && onMarcaMueve)
                onMarcaMueve (marcaViva, muestraDe (xToNorm ((float) e.x)));
            return;
        }

        if (dragging == 0)
        {
            if (zoom <= 1.0f) return;
            const auto w = waveArea();
            const float moved = ((float) e.x - (float) e.getMouseDownX())
                                  / juce::jmax (1.0f, w.getWidth()) / zoom;
            if (std::abs (moved) > 0.0005f) panned = true;
            view0 = juce::jlimit (0.0f, 1.0f - 1.0f / zoom, panView - moved);
            computeMinMax();
            repaint();
            return;
        }

        const float t = xToNorm ((float) e.x);
        float s = start01, en = end01;
        if (dragging == 1) s  = juce::jlimit (0.0f, en - minVentana, t);
        else               en = juce::jlimit (s + minVentana, 1.0f, t);
        setTrim (s, en);
        if (onTrimDragged) onTrimDragged (s, en);
    }

    //  El toque suena AL SOLTAR y no al pulsar, porque el mismo dedo que suena
    //  es el que arrastra la vista: sonando en el mousedown, cada arrastre
    //  disparaba el pad antes de mover nada.
    //
    //  Open water: audition. On a chopped source the fragments are what is
    //  drawn, and the pad that owns the fragment under the finger is the one
    //  that should speak - so the tap is reported and the owner decides,
    //  rather than being assumed to be the selected pad.
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool wasPinch = (numTouches() >= 2) || pinching;
        touchUp (e);

        //  Levantar UN dedo de un pellizco no es un toque: si sonara aqui, cada
        //  ampliacion terminaria disparando el pad. Y el dedo que se queda no
        //  hereda el arrastre - la vista ya esta donde el pellizco la dejo -,
        //  asi que el segundo levantamiento tampoco suena.
        if (wasPinch)
        {
            //  El pellizco termina en cuanto quedan menos de dos dedos, no
            //  cuando se levantan los dos. Si un mouseUp se pierde - y se
            //  pierde: basta con que la ficha se cierre a media pinza, o que
            //  Android cancele el gesto - la marca se quedaba puesta para
            //  siempre y la onda dejaba de responder a los arrastres, sin nada
            //  que lo explicara y sin forma de recuperarla salvo reiniciar.
            if (numTouches() < 2) pinching = false;
            dragging = 0;
            panned = false;
            return;
        }

        //  En modo marcas, soltar SIN mover es la otra mitad del gesto: sobre
        //  una marca la quita, en aguas abiertas anade una. Las dos cosas las
        //  decide el dueno de la lista, que aqui solo se avisa.
        if (modo == marcas)
        {
            if (! marcaMovida && ! panned)
            {
                if (marcaViva > 0)      { if (onMarcaQuita) onMarcaQuita (marcaViva); }
                else if (marcaViva < 0) { if (onMarcaAnade) onMarcaAnade (muestraDe (xToNorm ((float) e.x))); }
            }
            marcaViva = -1;
            marcaMovida = false;
            dragging = 0;
            panned = false;
            return;
        }

        if (dragging == 0 && ! panned && sample != nullptr && onAudition)
            onAudition (xToNorm ((float) e.x));
        dragging = 0;
        panned = false;
    }

    //  La rueda amplia en el escritorio. En el telefono no existe, pero el
    //  banco se maqueta en el escritorio y probar el zoom sin ella es probarlo
    //  a traves de los tres botones y nada mas.
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wd) override
    {
        if (sample == nullptr || std::abs (wd.deltaY) < 1.0e-4f) return;
        setZoom (zoom * (wd.deltaY > 0.0f ? 1.25f : 0.8f), xToNorm ((float) e.x));
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        // LCD panel.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff112232), b.getCentreX(), b.getY(),
                                                 ZatiColours::screenBg, b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, Metrics::radio);

        const auto lcdFg = ZatiColours::lcdFg, lcdDim = ZatiColours::lcdDim;
        // Fallback trace when nothing carries a zati yet: the LCD's own
        // foreground, so an un-chopped sample stays achromatic like the rest
        // of the chassis instead of borrowing a hue it has not earned.
        const auto accent = ZatiColours::lcdFg;

        if (sample == nullptr || mins.isEmpty())
        {
            g.setColour (lcdDim);
            g.setFont (ZatiColours::monoFont (Metrics::fLabel, true).withExtraKerningFactor (0.18f));
            g.drawText (T ("TAP A PAD TO LOAD ITS WAVEFORM"), getLocalBounds(), juce::Justification::centred);
            g.setColour (ZatiColours::knobEdge.withAlpha (0.25f));
            g.drawRoundedRectangle (b.reduced (1.0f), Metrics::radio, Metrics::filo);
            return;
        }

        // Waveform region (between readout rows).
        auto wave = b.reduced (10.0f, 0.0f);
        wave.removeFromTop (22.0f);
        wave.removeFromBottom ((float) kPie);
        const float midY = wave.getCentreY();
        const float h    = wave.getHeight() * 0.5f - 2.0f;
        const int   W    = mins.size();

        // baseline
        g.setColour (activeColour (accent).withAlpha (0.28f));
        g.fillRect (wave.getX(), midY - 0.5f, wave.getWidth(), 1.0f);

        // filled envelope
        juce::Path top;
        for (int x = 0; x < W; ++x)
        {
            const float px = wave.getX() + (float) x / (float) (W - 1) * wave.getWidth();
            (x == 0 ? top.startNewSubPath (px, midY - maxs[x] * h) : top.lineTo (px, midY - maxs[x] * h));
        }
        for (int x = W - 1; x >= 0; --x)
        {
            const float px = wave.getX() + (float) x / (float) (W - 1) * wave.getWidth();
            top.lineTo (px, midY - mins[x] * h);
        }
        top.closeSubPath();

        if (segments.size() > 1)
        {
            // Chopped source: paint the envelope once per fragment, clipped to
            // that fragment's x range, so each slice carries its zati colour.
            for (const auto& s : segments)
            {
                const float x0 = normToX (s.start01);
                const float x1 = normToX (s.end01);
                if (x1 - x0 < 0.5f) continue;

                juce::Graphics::ScopedSaveState clip (g);
                g.reduceClipRegion (juce::Rectangle<float> (x0, wave.getY(),
                                                            x1 - x0, wave.getHeight()).toNearestInt());
                g.setColour (s.colour.withAlpha (s.selected ? 0.30f : 0.16f));
                g.fillPath (top);
                g.setColour (s.colour.withAlpha (s.selected ? 1.0f : 0.75f));
                g.strokePath (top, juce::PathStrokeType (s.selected ? 1.6f : 1.2f));
            }

            // Cut lines, in a neutral colour so they read as structure rather
            // than as another fragment.
            g.setColour (lcdDim.withAlpha (0.5f));
            for (int i = 1; i < segments.size(); ++i)
            {
                const float cx = normToX (segments[i].start01);
                for (float y = wave.getY(); y < wave.getBottom(); y += 5.0f)
                    g.fillRect (cx, y, 1.0f, 2.5f);
            }

            // Non-chromatic reinforcement: a 4px bar per fragment under the
            // wave, plus the pad number. Colour alone is never the signal.
            const float barY = wave.getBottom() + 1.0f;
            g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
            for (const auto& s : segments)
            {
                const float x0 = normToX (s.start01);
                const float x1 = normToX (s.end01);
                if (x1 - x0 < 1.5f) continue;
                const float bx0 = juce::jlimit (wave.getX(), wave.getRight(), x0);
                const float bx1 = juce::jlimit (wave.getX(), wave.getRight(), x1);
                if (bx1 - bx0 < 1.0f) continue;

                g.setColour (s.colour.withAlpha (s.selected ? 1.0f : 0.7f));
                g.fillRect (bx0 + 0.5f, barY, juce::jmax (1.0f, bx1 - bx0 - 1.0f), 4.0f);

                if (bx1 - bx0 > 16.0f)
                {
                    g.setColour (s.selected ? lcdFg : lcdDim);
                    g.drawText (juce::String (s.padNumber).paddedLeft ('0', 2),
                                juce::Rectangle<float> (bx0, barY + 5.0f, bx1 - bx0, 9.0f),
                                juce::Justification::centred);
                }
            }
        }
        else
        {
            const juce::Colour one = segments.size() == 1 ? segments[0].colour : accent;
            g.setColour (one.withAlpha (0.18f));
            g.fillPath (top);
            g.setColour (one);
            g.strokePath (top, juce::PathStrokeType (1.3f));

            // dim trimmed-out regions
            //  Recortadas al area visible: ampliado, un asa cae a miles de
            //  pixeles fuera y la sombra que la acompana se dibujaria con
            //  ancho negativo o por encima de los rotulos.
            const float sx = normToX (start01);
            const float ex = normToX (end01);
            const float sxV = juce::jlimit (wave.getX(), wave.getRight(), sx);
            const float exV = juce::jlimit (wave.getX(), wave.getRight(), ex);
            g.setColour (ZatiColours::screenBg.withAlpha (0.62f));
            g.fillRect (wave.getX(), wave.getY(), sxV - wave.getX(), wave.getHeight());
            g.fillRect (exV, wave.getY(), wave.getRight() - exV, wave.getHeight());

            //  LA CURVA DE LOS BORDES, encima de la onda y debajo de las asas.
            //
            //  Un mando que dice "5 ms" no dice nada: cinco milisegundos son
            //  medio trozo en un charles y una milesima en un break, y lo que
            //  la persona necesita ver es CUANTO DE ESTE TROZO se come el
            //  fundido. Asi que se dibuja sobre la onda y a su escala.
            //
            //  Y se dibuja la curva de VERDAD -el mismo coseno alzado que
            //  aplica la voz, muestreado- y no una recta entre las dos puntas.
            //  Una recta diria que el fundido entra deprisa al principio, que
            //  es justo lo que el coseno no hace y la razon de haberlo elegido:
            //  entra y sale con pendiente cero. Un dibujo que no es la curva
            //  que suena es un adorno.
            if (fadeIn01 > 0.0f || fadeOut01 > 0.0f)
            {
                constexpr int kPasos = 24;      // por rampa: suficiente para que no se vean esquinas
                const float arriba = (float) wave.getY();
                const float bot = (float) wave.getBottom();
                auto yFor = [arriba, bot] (float g01) { return bot - g01 * (bot - arriba); };

                juce::Path curva;
                bool empezada = false;
                auto punto = [&] (float t, float g01)
                {
                    const float x = normToX (t);
                    if (! empezada) { curva.startNewSubPath (x, yFor (g01)); empezada = true; }
                    else            curva.lineTo (x, yFor (g01));
                };

                if (fadeIn01 > 0.0f)
                    for (int k = 0; k <= kPasos; ++k)
                    {
                        const float u = (float) k / (float) kPasos;
                        punto (start01 + u * fadeIn01,
                               0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * u));
                    }
                else
                    punto (start01, 1.0f);

                //  El llano de en medio: sin el, dos rampas sueltas parecen dos
                //  cosas y no una envolvente.
                punto (end01 - fadeOut01, 1.0f);

                if (fadeOut01 > 0.0f)
                    for (int k = 0; k <= kPasos; ++k)
                    {
                        const float u = (float) k / (float) kPasos;
                        punto (end01 - fadeOut01 + u * fadeOut01,
                               0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (1.0f - u)));
                    }
                else
                    punto (end01, 1.0f);

                //  Recortado al hueco de la onda: ampliado, un borde cae a
                //  miles de pixeles fuera y la curva se dibujaria por encima de
                //  los rotulos.
                juce::Graphics::ScopedSaveState clip (g);
                g.reduceClipRegion (wave.toNearestInt());

                //  Relleno tenue bajo la curva ANTES del trazo, para que lo que
                //  el fundido quita se lea como area y no haya que deducirlo de
                //  una linea. Se cierra por abajo contra el suelo del hueco.
                juce::Path bajo (curva);
                bajo.lineTo (normToX (end01), bot);
                bajo.lineTo (normToX (start01), bot);
                bajo.closeSubPath();
                g.setColour (one.withAlpha (0.10f));
                g.fillPath (bajo);

                g.setColour (one.withAlpha (0.85f));
                g.strokePath (curva, juce::PathStrokeType (1.4f));
            }

            // trim handles
            g.setColour (one);
            for (float hx : { sx, ex })
            {
                if (hx < wave.getX() - 2.0f || hx > wave.getRight() + 2.0f) continue;
                g.drawLine (hx, wave.getY(), hx, wave.getBottom(), 1.6f);
                g.fillRect (hx - 3.0f, wave.getY(), 6.0f, 5.0f);
                g.fillRect (hx - 3.0f, wave.getBottom() - 5.0f, 6.0f, 5.0f);
            }
        }

        //  LAS MARCAS DE CORTE, y el numero del trozo encima de cada una.
        //
        //  Las dos cosas vienen del visor que esto sustituye y las dos tenian
        //  su razon escrita: la marca CERO se dibuja mas apagada porque no se
        //  puede agarrar -no es un corte que nadie haya puesto, es donde
        //  empieza-, y el numero esta porque sin el la vista dice donde se
        //  corta y no QUE PAD sale de cada corte.
        //
        //  Lo que es nuevo es que se dibujan con `normToX`, o sea a traves del
        //  zoom y de la vista: por eso ahora se puede ampliar x128 y poner una
        //  marca en la muestra exacta, que es lo que antes no se podia.
        if (modo == marcas && ! marcasSrc.empty())
        {
            const int len = largoFuente();
            if (len >= 2)
                for (size_t i = 0; i < marcasSrc.size(); ++i)
                {
                    const float mx = normToX ((float) marcasSrc[i] / (float) len);
                    if (mx < wave.getX() - 2.0f || mx > wave.getRight() + 2.0f) continue;

                    const bool fija = (i == 0);
                    g.setColour (ZatiColours::playhead.withAlpha (fija ? 0.40f : 0.95f));
                    g.fillRect (mx - (fija ? 0.5f : 1.0f), wave.getY(),
                                fija ? 1.0f : 2.0f, wave.getHeight());

                    if (i < 99)
                    {
                        g.setColour (ZatiColours::textOn (ZatiColours::screenBg).withAlpha (0.75f));
                        g.setFont (ZatiColours::monoFont (Metrics::fMeta - 1.0f, false));
                        g.drawText (juce::String ((int) i + 1),
                                    (int) mx + 3, wave.getY() + 2, 22, 12,
                                    juce::Justification::topLeft);
                    }
                }
        }

        //  The read head, and behind it the ground it has covered. A line
        //  alone says where; the trail says how far through, which is what
        //  "progress" means and what a bare cursor never showed.
        if (playhead >= 0.0f)
        {
            const float px   = juce::jlimit (wave.getX(), wave.getRight(), normToX (playhead));
            const float from = juce::jlimit (wave.getX(), wave.getRight(),
                                             normToX (juce::jmin (start01, playhead)));

            g.setColour (lcdFg.withAlpha (0.16f));
            g.fillRect (from, wave.getY(), juce::jmax (0.0f, px - from), wave.getHeight());

            if (normToX (playhead) >= wave.getX() - 2.0f && normToX (playhead) <= wave.getRight() + 2.0f)
            {
                g.setColour (ZatiColours::playhead);
                g.fillRect (px - 1.0f, wave.getY() - 3.0f, 2.0f, wave.getHeight() + 6.0f);
                g.fillRect (px - 3.5f, wave.getY() - 5.0f, 7.0f, 3.0f);
            }
        }

        // tick ruler — only when the source is not already carrying the
        // per-fragment bars, which occupy the same strip.
        if (segments.size() <= 1)
        {
            //  La regla EMPIEZA DONDE ACABA EL ROTULO. Los dos se dibujaban en
            //  la misma franja - la de abajo mide 12 px y el hueco entre la
            //  onda y ella son 2 - y las marcas pasaban por encima de
            //  "TRIM 0.00 -> 1.00" letra por letra. Medir la cadena y arrancar
            //  despues cuesta una llamada y deja las dos cosas legibles.
            const float lx = wave.getX() + trimTextWidth() + 10.0f;
            g.setColour (lcdDim.withAlpha (0.45f));
            for (int k = 0; k <= 32; ++k)
            {
                const float tx = wave.getX() + wave.getWidth() * (float) k / 32.0f;
                if (tx < lx) continue;
                const float th = (k % 4 == 0) ? 4.0f : 2.0f;
                g.fillRect (tx, wave.getBottom() + 6.0f, 1.0f, th);
            }
        }

        // readouts
        const auto infoFont = ZatiColours::monoFont (Metrics::fLabel, true).withExtraKerningFactor (0.08f);
        g.setFont (infoFont);
        auto top2 = b.reduced (11.0f, 7.0f).removeFromTop (13.0f);
        g.setColour (activeColour (accent));
        g.fillEllipse (top2.getX(), top2.getCentreY() - 3.0f, 6.0f, 6.0f);

        //  These two used to be drawn into the same strip, one flush left and
        //  one flush right, which works right up until the sample is called
        //  something long - and then the file name runs straight through the
        //  channel count and both become unreadable. Measure the right-hand
        //  readout, give it its room, and let the name have what is left.
        auto nameRow = top2.withTrimmedLeft (12.0f);
        if (infoRight.isNotEmpty())
        {
            //  Donde no caben los dos cede la ficha y no el nombre: queda la duracion, que es lo que se mira al recortar.
            auto ancho = [&infoFont] (const juce::String& t) { return juce::GlyphArrangement::getStringWidth (infoFont, t) + 8.0f; };
            const auto dato = ancho (infoName) + ancho (infoRight) <= nameRow.getWidth() ? infoRight
                                : infoRight.fromLastOccurrenceOf (juce::String::charToString ((juce::juce_wchar) 0x00B7), false, false).trim();
            auto rightRow = nameRow.removeFromRight (ancho (dato));
            g.setColour (lcdDim);
            g.drawText (Lang::ltr (dato), rightRow, juce::Justification::topRight);
        }

        g.setColour (lcdFg);
        g.drawFittedText (infoName, nameRow.toNearestInt(), juce::Justification::topLeft, 1, 0.7f);

        // TRIM only makes sense for a single window; on a chopped source each
        // fragment carries its own, and the text would collide with their
        // numbers in the same strip.
        if (segments.size() <= 1)
        {
            auto bot = b.reduced (11.0f, 6.0f).removeFromBottom (12.0f);
            g.setColour (lcdDim);
            g.setFont (ZatiColours::monoFont (Metrics::fMeta, true));
            g.drawText (T ("TRIM") + " " + Lang::ltr (juce::String (start01, 2)
                                                + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 "))
                                                + juce::String (end01, 2)),
                        bot, juce::Justification::bottomLeft);
            //  Y a que aumento se esta mirando. Sin decirlo, una muestra
            //  ampliada y una muestra corta se dibujan igual, y no hay forma
            //  de saber cual de las dos se tiene delante.
            if (zoom > 1.005f)
                g.drawText (Lang::ltr ("x" + juce::String ((int) std::round (zoom))),
                            bot, juce::Justification::bottomRight);
        }

        g.setColour (ZatiColours::knobEdge.withAlpha (0.25f));
        g.drawRoundedRectangle (b.reduced (1.0f), Metrics::radio, Metrics::filo);
    }

    void resized() override { computeMinMax(); repaint(); }

    //  Cambiar de pagina, cerrar la ficha o girar el telefono son tres formas
    //  de que un dedo desaparezca sin soltar. Cualquiera de ellas borra el
    //  gesto: lo que no puede pasar es que el componente vuelva convencido de
    //  que sigue habiendo dos dedos encima.
    void visibilityChanged() override { forgetTouches(); }

    void forgetTouches() noexcept
    {
        for (auto& t : touches) { t.down = false; t.id = -1; }
        pinching = false;
        dragging = 0;
        panned   = false;
    }

    //  LA FRANJA DE ABAJO -el rotulo TRIM y la regla-, para quien pone cosas
    //  encima de la onda: las tapas del zoom tapaban "TRIM 0.00 -> 1.00".
    static constexpr int kPie = 20;

    juce::Rectangle<float> waveArea() const
    {
        auto w = getLocalBounds().toFloat().reduced (10.0f, 0.0f);
        w.removeFromTop (22.0f);
        w.removeFromBottom ((float) kPie);
        return w;
    }
    //  Pantalla -> fichero y fichero -> pantalla. Las dos pasan por la vista,
    //  y son las unicas dos que lo hacen: si alguna cuenta se salta estas dos
    //  funciones, dibuja bien a x1 y mal a cualquier otro zoom.
    float xToNorm (float x) const
    {
        auto w = waveArea();
        return juce::jlimit (0.0f, 1.0f,
                             view0 + (x - w.getX()) / juce::jmax (1.0f, w.getWidth()) / zoom);
    }
    float normToX (float t) const
    {
        auto w = waveArea();
        return w.getX() + (t - view0) * zoom * w.getWidth();
    }

private:
    //  Hasta dos dedos: el tercero y los siguientes no cambian nada. Un
    //  pellizco de tres dedos es un pellizco de dos con un dedo apoyado, y
    //  tratarlo de otra forma solo daria saltos.
    static constexpr int kMaxTouch = 2;
    struct Touch { int id = -1; float x = 0.0f, y = 0.0f; bool down = false; };
    std::array<Touch, kMaxTouch> touches {};
    bool  pinching = false;
    float pinchDist0 = 1.0f, pinchZoom0 = 1.0f, pinchCentre0 = 0.5f;

    int numTouches() const noexcept
    {
        int n = 0;
        for (const auto& t : touches) if (t.down) ++n;
        return n;
    }

    void touchDown (const juce::MouseEvent& e)
    {
        const int id = e.source.getIndex();
        for (auto& t : touches) if (t.down && t.id == id) { t.x = (float) e.x; t.y = (float) e.y; return; }
        for (auto& t : touches) if (! t.down) { t = { id, (float) e.x, (float) e.y, true }; return; }
    }

    void touchMove (const juce::MouseEvent& e)
    {
        const int id = e.source.getIndex();
        for (auto& t : touches) if (t.down && t.id == id) { t.x = (float) e.x; t.y = (float) e.y; return; }
    }

    void touchUp (const juce::MouseEvent& e)
    {
        const int id = e.source.getIndex();
        for (auto& t : touches) if (t.down && t.id == id) { t.down = false; t.id = -1; return; }
    }

    //  La distancia entre los dos dedos, en las dos direcciones y no solo en
    //  la horizontal: con dos dedos casi en vertical la separacion horizontal
    //  es de pocos pixeles y la razon entre ella y la del principio pega
    //  saltos de un factor diez con un temblor de la mano. El suelo de 8 px es
    //  lo mismo, por si los dos dedos caen casi encima.
    //  Lo que ocupa el rotulo de recorte, para que la regla no lo pise.
    float trimTextWidth() const
    {
        const auto f = ZatiColours::monoFont (Metrics::fMeta, true);
        return juce::GlyphArrangement::getStringWidth (
                   f, T ("TRIM") + " " + Lang::ltr (juce::String (start01, 2)
                        + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 "))
                        + juce::String (end01, 2)));
    }

    float touchSpan() const noexcept
    {
        const float dx = touches[0].x - touches[1].x;
        const float dy = touches[0].y - touches[1].y;
        return juce::jmax (8.0f, std::sqrt (dx * dx + dy * dy));
    }

    void beginPinch()
    {
        pinching     = true;
        pinchDist0   = touchSpan();
        pinchZoom0   = zoom;
        //  El punto entre los dos dedos, EN EL FICHERO: es lo que tiene que
        //  quedarse quieto mientras los dedos se separan, igual que en un mapa.
        pinchCentre0 = xToNorm ((touches[0].x + touches[1].x) * 0.5f);
    }

    void updatePinch()
    {
        if (! pinching) { beginPinch(); return; }
        setZoom (pinchZoom0 * touchSpan() / pinchDist0, pinchCentre0);
    }

    int dragging = 0;   // 0 none, 1 start, 2 end
    float panFrom = 0.0f, panView = 0.0f;
    bool  panned = false;

    //  El modo marcas y su gesto en curso. `marcaViva` es el indice que se
    //  arrastra, -1 ninguno; `marcaMovida` separa arrastrar de tocar, que es lo
    //  unico que distingue mover una marca de quitarla.
    Modo modo = recorte;
    std::vector<int> marcasSrc;
    int  marcaViva = -1;
    bool marcaMovida = false;
    float zoom = 1.0f;      // 1 = el fichero entero
    float view0 = 0.0f;     // borde izquierdo de lo que se ve, 0..1
    int   visIni = 0, visFin = 0;   // ver setVentana

    void computeMinMax()
    {
        mins.clearQuick(); maxs.clearQuick();
        if (sample == nullptr) return;
        auto& buf = sample->buffer;
        const int total = buf.getNumSamples();
        if (total < 1 || buf.getNumChannels() < 1) return;

        //  La ventana visible. Ver setVentana: para un pad de instrumento es
        //  UNA zona de las diez, y para todo lo demas el buffer entero.
        const int desde = (visFin > visIni && visFin <= total) ? visIni : 0;
        const int len   = (visFin > visIni && visFin <= total) ? (visFin - visIni) : total;

        const int W = juce::jmax (1, getWidth() > 0 ? getWidth() - 20 : 320);
        const float* d = buf.getReadPointer (0) + desde;

        //  Solo el trozo que se ve, y RESUMIENDOLO OTRA VEZ. Dibujar la
        //  envolvente del fichero entero y estirarla seria un zoom de imagen:
        //  los mismos 300 valores mas gordos. Con el resumen hecho de nuevo
        //  sobre la ventana, a x64 cada columna son once muestras de verdad.
        const juce::int64 from = (juce::int64) (view0 * (float) len);
        const juce::int64 span = juce::jmax ((juce::int64) W,
                                             (juce::int64) ((float) len / zoom));

        //  La cuenta la hace `Onda::envolvente`, que es la unica dueña: la
        //  hacian tres bucles distintos -este, el de la tapa del pad y, desde
        //  esta tanda, el del bloque de clip- y tres copias de una cuenta son
        //  tres reglas.
        Onda::envolvente (d, len, from, span, W, mins, maxs);
    }

    juce::Colour activeColour (juce::Colour fallback) const
    {
        for (const auto& s : segments)
            if (s.selected) return s.colour;
        return segments.size() == 1 ? segments[0].colour : fallback;
    }

    juce::Array<Segment> segments;
    SampleBuffer::Ptr sample;
    juce::Array<float> mins, maxs;
    float start01 = 0.0f, end01 = 1.0f;
    float fadeIn01 = 0.0f, fadeOut01 = 0.0f;
    float playhead = -1.0f;
    juce::String infoName, infoRight;
};
