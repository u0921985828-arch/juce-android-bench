#pragma once

#include <JuceHeader.h>
#include "Lang.h"
#include "BinaryData.h"
#include <vector>

// ============================================================================
//  ZatiLookAndFeel — ARTiFACTS design system (ZATI chassis).
//
//  The chassis is deliberately ACHROMATIC: white and greys, flat square-ish
//  caps (no gradient, no bevel), dark knobs, a dark LCD with warm grey text.
//  An active control announces itself by TONE — a near-black cap with light
//  text — never by hue.
//
//  That restraint is the point. All hue in this instrument belongs to the
//  zati fragment system (see Zati.h); if a pressed button or an armed effect
//  also glowed in a colour, it would compete with the fragments for the same
//  meaning and "one colour per zati" would stop being readable.
//
//  All components read tokens from ZatiColours — no hardcoded colour in a
//  component. Fonts: Oswald/JetBrains Mono, bundled.
// ============================================================================
#include "Iconos.h"

namespace ZatiColours
{

    // --- Chassis / structure -----------------------------------------------
    //  Paper, not plastic. The chassis was pure white and three neutral greys,
    //  which on a phone reads as a wireframe of an instrument rather than as
    //  one: nothing in the room it is held in is that colour. These are the
    //  same values warmed onto a kraft/bone axis - the substrate of the studio
    //  it belongs to - and nothing else about the system changes.
    //
    //  It costs the fragments nothing, which is the whole reason it is allowed:
    //  warm neutral is not a hue with a meaning, so it cannot compete with the
    //  zati colours for one.
    inline juce::Colour chassisTop { 0xfff4efe3 };
    inline juce::Colour chassis    { 0xffece6d8 };
    inline juce::Colour chassisBot { 0xffe0d9c8 };
    inline juce::Colour panel      { 0xffeee9dc };   // section card surface
    inline juce::Colour panelDark  { 0xffded7c6 };   // flat button cap (off state)
    inline juce::Colour panelHi    { 0xfffffdf7 };   // panel top bevel
    inline juce::Colour panelLo    { 0xffc7bfac };   // panel shadow / soft border
    inline juce::Colour key        { 0xffded7c6 };   // flat button cap (off state)
    inline juce::Colour keyLit     { 0xffcfc7b4 };
    inline juce::Colour screw      { 0xffb3ab98 };

    //  THE MISSING MIDDLE.
    //
    //  Measured, the whole face lived between luminance 197 and 253 - the
    //  chassis, the plates, every key and every pad inside fifty-six points of
    //  each other - and then jumped straight to ink at 34. Nothing in between.
    //  That is why fourteen keys and sixteen pads all read as the same object:
    //  they are the same VALUE, and value is what the eye sorts by first.
    //
    //  This is the step that was missing. Same kraft hue as the chassis, two
    //  thirds of its brightness: dark enough that a plate reads as a recess
    //  cut into the face, light enough that it is still paper and not a hole.
    inline juce::Colour plate      { 0xffb3aa93 };   // lum ~170
    inline juce::Colour plateEdge  { 0xff8f8774 };

    // --- Accent / semantic ------------------------------------------------
    //  The chassis is MONOCHROME on purpose. Hue belongs to the zati fragment
    //  system and nothing else: if a pressed button or an armed effect also
    //  glowed in a colour, that colour would compete with the fragments for
    //  the same meaning and the "one colour per zati" rule would stop reading.
    //  So an active control states itself with TONE — a near-black cap with
    //  light text — never with a hue.
    //
    //  Still mutable, because the skins shift that tone (see setSkin).
    inline juce::Colour amber       { 0xff26221b };   // = accent (name kept for compat)
    inline juce::Colour amberBright { 0xff4a4438 };
    inline juce::Colour amberDim    { 0xff14120e };
    inline juce::Colour accent      { 0xff26221b };   // preferred names
    inline juce::Colour accentBright{ 0xff4a4438 };
    inline juce::Colour accentDim   { 0xff14120e };

    //  The only two hues left in the chassis, and both are strictly semantic,
    //  never decorative: red = recording / live playhead, yellow = the step
    //  picked for editing. Neither is ever used to make something look nice.
    const juce::Colour red        { 0xffe0222c };
    const juce::Colour redLcd     { 0xffff6b6b };   // rojo de aviso sobre el cristal (accesibilidad#14)
    const juce::Colour yellow     { 0xfff0b400 };

    //  ...and the third state colour: a transport that is ROLLING. PLAY going
    //  dark said "engaged" in the same ink a focused effect uses, which on a
    //  face where six other things are also dark is not an answer. Green is
    //  the one convention nobody has to be taught, and it is the only place on
    //  the machine that wears it - so when it appears it means exactly one
    //  thing.
    const juce::Colour green      { 0xff3f9e56 };

    //  THE PLAYHEAD IS NOT A RECORDING LIGHT.
    //
    //  It was red, on a face whose whole colour rule is "red means RECORDING".
    //  So the one mark that is on screen constantly, in the sequencer and on
    //  the waveform and over the song grid, was wearing the colour reserved
    //  for the state you are least often in - and REC armed had to compete
    //  with it for meaning.
    //
    //  White is what a time marker is on every machine that has one, and it
    //  belongs to nothing else here, so it can only mean one thing. On the
    //  dark LCD it is simply white; on the light cards it carries a hairline
    //  of ink down each side, which is how a white marker stays readable on
    //  paper and how it is printed on real gear.
    inline juce::Colour playhead     { 0xfffffdf7 };
    inline juce::Colour playheadEdge { 0x6626221b };

    //  LA CARCASA DE FABRICA, en UN sitio. Estaba escrita dos veces -aqui el
    //  valor de arranque y en loadSkinPreference el defecto cuando no hay
    //  fichero- y esas son dos reglas: el dia que una cambie, lo que se pinte
    //  antes de leer las preferencias sale con la otra. Ver loadSkinPreference
    //  para POR QUE es esta y no otra.
    inline constexpr int kSkinDeFabrica = 3;   // LACA
    inline int currentSkin = kSkinDeFabrica;
    inline const char* skinName (int i)
    {
        //  FOUR CHASSIS, not four accents.
        //
        //  What used to be here were four shades of the same near-black
        //  applied to the accent alone: the machine looked identical in all
        //  four and only a pressed key changed. That is a preference, not a
        //  skin. A skin is the BODY - the paper it is printed on, the plates
        //  bolted to it, the caps, and the ink that has to stay legible on all
        //  of them. Three of them are materials - how many distinct things
        //  this instrument can be made of without stopping being itself - and
        //  the fourth is lacquer over one of them, which is the only honest
        //  way to give this face a colour. See the table.
        static const char* names[4] = { "PAPEL", "GRAFITO", "ACERO", "LACA" };
        return names[((i % 4) + 4) % 4];
    }

    //  A whole face, in one row. Every one of these is a surface or the ink
    //  that lands on it, and they are chosen together: contrast is a property
    //  of a PAIR, so picking a body colour without picking its ink is how a
    //  theme ends up with a control you can see and cannot read.
    struct Skin
    {
        juce::uint32 top, mid, bot;        // the chassis gradient
        juce::uint32 panel, panelHi, panelLo;
        juce::uint32 key, keyLit, screw;
        juce::uint32 plate, plateEdge;     // the recessed zones
        juce::uint32 ink, inkDim, inkLight, white;
        juce::uint32 padTop, padBg2, padBorder;
        juce::uint32 lcd, lcdFg, lcdDim;
        juce::uint32 accent, accentBright, accentDim;
    };

    inline const Skin& skinTable (int i)
    {
        static const Skin table[4] =
        {
            //  PAPEL — the original. Kraft and bone: the substrate this studio
            //  prints on, warm enough that nothing in the room is that colour
            //  by accident, with near-black ink on it.
            { 0xfff5eedc, 0xffede5d0, 0xffe2d8c0,
              0xffeee9dc, 0xfffffdf7, 0xffc7bfac,
              0xfffcf8ee, 0xffe6dfcd, 0xffb3ab98,
              0xffb3aa93, 0xff8f8774,
              0xff26221b, 0xff463f34, 0xfff4efe3, 0xfffffdf7,
              0xffded7c6, 0xffe9e3d4, 0xffcdc5b2,
              0xff14120f, 0xffece7d9, 0xffb8b09e,
              0xff26221b, 0xff4a4438, 0xff14120e },

            //  GRAFITO — the same machine cast in graphite instead of printed
            //  on paper. The values INVERT rather than darken: the body is the
            //  dark surface, the ink is bone, and the plates go one step
            //  lighter than the body because a recess in a dark object catches
            //  light where a recess in a pale one loses it. An active cap can
            //  no longer be near-black here, so the accent is the bone tone -
            //  the tone rule survives, it just points the other way.
            { 0xff222120, 0xff1a1a19, 0xff131313,
              0xff262421, 0xff35322d, 0xff0f0e0d,
              0xff37332f, 0xff45403a, 0xff4a4640,
              0xff383430, 0xff4d4842,
              0xffece7dc, 0xffc2bbac, 0xff1b1a17, 0xfff4efe3,
              0xff302d29, 0xff2a2724, 0xff45403a,
              0xff0c0b0a, 0xffe8e3d7, 0xffb8b09e,
              0xffe8e3d7, 0xfffffdf7, 0xffbdb7a8 },

            //  ACERO — brushed steel, cool where the other two are warm. A
            //  hue's worth of blue in every neutral, ink kept dark so the
            //  contrast story matches PAPEL, and plates a full step down so
            //  the panel reads as machined rather than printed.
            { 0xffeef0f2, 0xffe2e5e9, 0xffd2d6db,
              0xffe8ebee, 0xfffbfcfd, 0xffb4bac1,
              0xfffbfcfd, 0xffdfe3e8, 0xffa3a9b1,
              0xffa8aeb6, 0xff868c94,
              0xff1e2328, 0xff353c44, 0xffeef0f2, 0xffffffff,
              0xffd6dae0, 0xffe0e4e8, 0xffbcc2ca,
              0xff10141a, 0xffe4e9ee, 0xffb0b9c3,
              0xff1e2328, 0xff3d454e, 0xff11151a },
            //  LACA — the one that breaks the rule, on purpose and once.
            //
            //  This chassis is achromatic everywhere else because hue belongs
            //  to the zati fragments and to nothing else; a body with a colour
            //  in it would compete with the pads for the same meaning. So if
            //  there is going to be a coloured one, the colour has to go where
            //  the pads are NOT: a deep lacquered petrol for the body, and a
            //  pad plate kept almost neutral so the sixteen fragments are
            //  still the only real hue in the grid. The rule survives - it
            //  just gets a room painted around it.
            //
            //  The accent is warm amber against the cool body, which is the
            //  one pairing that makes a lit key unmistakable here: on the
            //  other three a pressed cap is a step of TONE, and on a coloured
            //  body tone alone is not enough to carry it.
            { 0xff143c43, 0xff0e2f35, 0xff0a2429,
              0xff153a40, 0xff265158, 0xff061a1d,
              //  La tapa, un paso mas clara que el cuerpo. A 0xff235055 el
              //  contraste contra la tarjeta era 1.10 a 1 - por debajo de lo
              //  que el ojo separa como dos superficies - asi que una ficha
              //  entera se leia como un plano liso con manchas ambar encima.
              //  Elegida por barrido manteniendo el matiz petroleo (azul por
              //  encima de verde, sin pasarse): tarjeta 1.53, panel 1.71,
              //  placa 2.62, LCD 2.80, y contra el acento 3.16 - que baja
              //  desde 4.40 pero sigue siendo un salto claro, y ademas aqui el
              //  encendido es ambar CALIDO contra petroleo FRIO, y esa parte
              //  no la mide un ratio de luminancia.
              0xff28565f, 0xff32656f, 0xff4d8a95,
              0xff11201f, 0xff2a4a48,
              0xfff8f0df, 0xffc4d9d7, 0xff0a2429, 0xfffffdf7,
              0xff1c2b2b, 0xff172525, 0xff35514f,
              0xff08191c, 0xffe9f2ee, 0xffa3c0bc,
              //  EL AMBAR, CON EL CROMA MEDIDO CONTRA LOS ZATIS.
              //
              //  Estaba en 0xfff0a830, o sea C* 69.7 - por encima del rojo,
              //  que es el zati mas cromatico de los ocho con 67.5. La regla
              //  escrita de esta casa es que el color pertenece al sistema de
              //  zatis, y el acento de una carcasa era la nota de color mas
              //  fuerte del producto.
              //
              //  Se baja MANTENIENDO tono y claridad (L* 74.0, h 76.0), que es
              //  lo que deja intacto el argumento por el que LACA es la de
              //  fabrica -ambar CALIDO contra petroleo FRIO- y no mueve un
              //  contraste: las trece columnas de Tests/skins.py salen iguales
              //  a dos decimales, porque todas miden luminancia o dE contra
              //  superficies acromaticas.
              //
              //  A C* 55, no a 59.4 -la media de los ocho- ni raspando el 67.5
              //  del liston: el acento se pasa de largo la mitad de los zatis
              //  si se le deja en la media, y un tope que se cumple por dos
              //  decimas no protege. `zati/acento` pasa de 0.97 a 1.23. El
              //  trio se mueve entero con el mismo factor (x0.790) o deja de
              //  ser un trio.
              0xffe7ab52, 0xfff7c576, 0xffb9843c },
        };
        return table[((i % 4) + 4) % 4];
    }

    // --- Knob body (dark — physical-instrument contrast on a white face) ---
    const juce::Colour knobEdge   { 0xff3a3a3a };
    const juce::Colour knobBody1  { 0xff3c3c3c };
    const juce::Colour knobBody2  { 0xff1e1e1e };
    const juce::Colour knobBody3  { 0xff0e0e0e };

    //  The tokens a SKIN owns. Their values here are only the state the app
    //  starts in; setSkin() below writes every one of them, and it is called
    //  before the first frame. They are mutable for exactly that reason - a
    //  chassis you can change is a chassis whose colours are not constants.
    inline juce::Colour ink        { 0xff26221b };   // primary text on the body
    inline juce::Colour inkDim     { 0xff6b6355 };   // secondary text
    inline juce::Colour inkLight   { 0xfff4efe3 };   // text on dark surfaces
    inline juce::Colour white      { 0xfffffdf7 };   // the highlight in an engraved line
    inline juce::Colour cream      { 0xfffffdf7 };   // name kept for compat
    inline juce::Colour engrave    { 0xff6b6355 };

    // --- LCD. A screen is a screen in every skin; only its tint moves.
    inline juce::Colour screenBg   { 0xff14120f };
    inline juce::Colour lcdFg      { 0xffece7d9 };
    //  Raised from 0xff5c5c56: that was 2.83:1 on the LCD, below the 4.5
    //  minimum, and it carries real information (ruler, cut lines, fragment
    //  numbers, empty-state text), not decoration. Now 5.48:1.
    inline juce::Colour lcdDim     { 0xffb8b09e };

    // --- Pads (neutral when empty; a loaded pad wears its zati colour) ---
    inline juce::Colour padTop     { 0xffded7c6 };
    inline juce::Colour padBg2     { 0xffe9e3d4 };
    inline juce::Colour padBorder  { 0xffcdc5b2 };
    inline juce::Colour padLit     { 0xff26221b };   // follows the skin tone

    //  Apply one. Every token a component reads is written here, so a skin
    //  change is one call and no component knows it happened.
    inline void setSkin (int i)
    {
        currentSkin = ((i % 4) + 4) % 4;
        const auto& k = skinTable (currentSkin);

        chassisTop = juce::Colour (k.top);
        chassis    = juce::Colour (k.mid);
        chassisBot = juce::Colour (k.bot);
        panel      = juce::Colour (k.panel);
        panelHi    = juce::Colour (k.panelHi);
        panelLo    = juce::Colour (k.panelLo);
        panelDark  = juce::Colour (k.key);
        key        = juce::Colour (k.key);
        keyLit     = juce::Colour (k.keyLit);
        screw      = juce::Colour (k.screw);
        plate      = juce::Colour (k.plate);
        plateEdge  = juce::Colour (k.plateEdge);

        ink        = juce::Colour (k.ink);
        inkDim     = juce::Colour (k.inkDim);
        inkLight   = juce::Colour (k.inkLight);
        white      = juce::Colour (k.white);
        cream      = juce::Colour (k.white);
        engrave    = juce::Colour (k.inkDim);

        padTop     = juce::Colour (k.padTop);
        padBg2     = juce::Colour (k.padBg2);
        padBorder  = juce::Colour (k.padBorder);

        screenBg   = juce::Colour (k.lcd);
        lcdFg      = juce::Colour (k.lcdFg);
        lcdDim     = juce::Colour (k.lcdDim);

        amber = accent = padLit    = juce::Colour (k.accent);
        amberBright = accentBright = juce::Colour (k.accentBright);
        amberDim = accentDim       = juce::Colour (k.accentDim);

        //  The playhead's hairline has to be the OPPOSITE of the surface it
        //  is drawn on, not a fixed ink: on GRAFITO the cards are dark and an
        //  ink outline around a white marker is invisible twice over.
        playhead     = juce::Colour (k.white);
        playheadEdge = juce::Colour (k.ink).withAlpha (0.40f);
    }

    //  acabado: brillo suave, sin ruido; cuanto, por carcasa (esmalte, goma, acero, aluminio).
    inline float brilloDelChasis (int skin) noexcept
    {
        static const float alfa[4] = { 0.35f, 0.060f, 0.50f, 0.05f };
        return alfa[((skin % 4) + 4) % 4];
    }

    //  textura: cuanto relieve lleva cada carcasa, en alfa por desviacion tipica.
    inline float relieveDelChasis (int skin) noexcept
    {
        static const float alfa[4] = { 0.024f, 0.035f, 0.035f, 0.094f };
        return alfa[((skin % 4) + 4) % 4];
    }

    //  textura: cuanto pesa la luz frente a la sombra; LACA lleva tinta clara y la luz se la come.
    inline float luzDelRelieve (int skin) noexcept
    {
        static const float luz[4] = { 1.0f, 1.0f, 1.0f, 0.27f };
        return luz[((skin % 4) + 4) % 4];
    }

    //  textura: el relieve en gris de cada carcasa, 128 la media y 40 una desviacion tipica.
    inline juce::Image relieveDeLaCarcasa (int skin)
    {
        static const juce::Image img[4] = {
            juce::ImageFileFormat::loadFrom (BinaryData::papel_png,   BinaryData::papel_pngSize),
            juce::ImageFileFormat::loadFrom (BinaryData::grafito_png, BinaryData::grafito_pngSize),
            juce::ImageFileFormat::loadFrom (BinaryData::acero_png,   BinaryData::acero_pngSize),
            juce::ImageFileFormat::loadFrom (BinaryData::laca_png,    BinaryData::laca_pngSize) };
        return img[((skin % 4) + 4) % 4];
    }

    //  acabado: el fondo horneado, degradado mas un brillo radial desde arriba a la izquierda.
    inline void pintaFondo (juce::Graphics& g, float w, float h)
    {
        const auto full = juce::Rectangle<float> (0.0f, 0.0f, w, h);
        g.setGradientFill (juce::ColourGradient (chassisTop, full.getCentreX(), 0.0f,
                                                 chassisBot, full.getCentreX(), h, false));
        g.fillRect (full);

        const float r = juce::jmax (w, h) * 0.9f;
        juce::ColourGradient brillo (juce::Colours::white.withAlpha (brilloDelChasis (currentSkin)),
                                     w * 0.2f, h * 0.05f,
                                     juce::Colours::white.withAlpha (0.0f),
                                     w * 0.2f + r, h * 0.05f, true);
        g.setGradientFill (brillo);
        g.fillRect (full);

        //  textura: la baldosa de PixelLab en mosaico, un pixel suyo por pixel, juntas en espejo para que no se vea el corte.
        const auto rel = relieveDeLaCarcasa (currentSkin);
        if (! rel.isValid()) return;
        const float amp = relieveDelChasis (currentSkin), luz = luzDelRelieve (currentSkin);
        const int iw = juce::jmax (1, (int) std::ceil (w)), ih = juce::jmax (1, (int) std::ceil (h));
        const int bw = rel.getWidth(), bh = rel.getHeight();
        const auto espejo = [] (int v, int n) { const int m = v % (2 * n); return m < n ? m : 2 * n - 1 - m; };
        juce::Image capa (juce::Image::ARGB, iw, ih, true);
        {
            const juce::Image::BitmapData src (rel, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData dst (capa, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < ih; ++y)
            {
                const int sy = espejo (y, bh);
                for (int x = 0; x < iw; ++x)
                {
                    const float d = ((float) src.getPixelColour (espejo (x, bw), sy).getBrightness() * 255.0f - 128.0f) / 40.0f;
                    const auto c = d >= 0.0f ? juce::Colours::white : juce::Colours::black;
                    dst.setPixelColour (x, y, c.withAlpha (juce::jlimit (0.0f, 1.0f, std::abs (d) * amp * (d >= 0.0f ? luz : 1.0f))));
                }
            }
        }
        g.drawImageAt (capa, 0, 0);
    }

    //  EL GRANO DEL CHASIS SE PROBO Y SE QUITO.
    //
    //  El cuerpo llevo una temporada con textura -dos octavas de ruido en una
    //  baldosa de 96 px, semilla fija por carcasa- con el argumento de que un
    //  degradado liso se lee como una app y un aparato tiene MATERIAL. Y es
    //  cierto de un aparato y no lo era de este: sobre un chasis acromatico el
    //  grano no se lee como papel prensado, se lee como suciedad.
    //
    //  Se queda lo que costo medirlo y vale igual sin textura: el fondo se
    //  HORNEA en una imagen opaca y pintarlo es una copia de filas -0.86 ms
    //  contra los 1.44 del degradado calculado en cada fotograma completo-.
    //  Ver MainComponent::reconstruyeFondo y ZATI_FONDO_VIVO.

    //  THE CHASSIS IS YOURS, NOT THE SONG'S.
    //
    //  It was stored in the project tree and applied on load, which is two
    //  mistakes in one: pick a chassis and the next launch had forgotten it
    //  (a hand-made session carries no skin, so it fell back to the first),
    //  and opening a project made on somebody else's phone repainted your
    //  machine to their taste. A body colour is a preference of the person
    //  holding the instrument, so it lives where the language lives.
    //
    //  The file is written in the app's own internal directory rather than in
    //  the library: it has to be findable before ProjectStore has decided
    //  where the library IS.
    inline juce::File skinPreferenceFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("zati-carcasa.txt");
    }

    inline void saveSkinPreference()
    {
        skinPreferenceFile().getParentDirectory().createDirectory();
        skinPreferenceFile().replaceWithText (juce::String (currentSkin));
    }

    inline void loadSkinPreference()
    {
        const auto f = skinPreferenceFile();
        //  LACA ES LA DE FABRICA, y no por gusto: se eligio poniendo las cuatro
        //  al lado con la MISMA ficha y el mismo contenido, que es lo unico que
        //  las separa -una carcasa mirada sola siempre parece bien-.
        //
        //  Lo que las cuatro juntas ensenan y una sola no:
        //
        //  - La rejilla de pasos son 256 celdas y es lo que mas se mira de la
        //    ficha del secuenciador. En las dos CLARAS -PAPEL y ACERO- son
        //    celdas casi blancas sobre una tarjeta casi blanca y practicamente
        //    desaparecen; en las dos oscuras se leen.
        //  - El color de un pad es como se encuentra un sonido en esta maquina,
        //    y solo destaca sobre un cuerpo oscuro.
        //  - Y LACA es la unica con acento CALIDO -ambar- sobre cuerpo FRIO,
        //    que es el unico emparejamiento que hace inconfundible una tapa
        //    encendida: en las otras tres una tapa encendida es un escalon de
        //    TONO, y sobre un cuerpo con color el tono solo no llega.
        //
        //  No cambia un pixel de maquetado ni una medida de `Tests/skins.py`,
        //  que juzga las cuatro filas de la tabla pase lo que pase aqui. Y
        //  sigue siendo una preferencia: quien quiera PAPEL lo elige en AJUSTES
        //  y el fichero manda desde entonces.
        setSkin (f.existsAsFile() ? f.loadFileAsString().trim().getIntValue() : kSkinDeFabrica);
    }

    // Bundled typefaces (Oswald display + JetBrains Mono). Cached once.
    inline juce::Typeface::Ptr face (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    inline juce::Typeface::Ptr oswaldBold ()   { static auto t = face (BinaryData::OswaldBold_ttf,   BinaryData::OswaldBold_ttfSize);   return t; }
    inline juce::Typeface::Ptr oswaldMedium () { static auto t = face (BinaryData::OswaldMedium_ttf, BinaryData::OswaldMedium_ttfSize); return t; }
    inline juce::Typeface::Ptr monoRegular ()  { static auto t = face (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize); return t; }
    inline juce::Typeface::Ptr monoBold ()     { static auto t = face (BinaryData::JetBrainsMonoBold_ttf,    BinaryData::JetBrainsMonoBold_ttfSize);    return t; }

    // Condensed display face (Oswald) — big pad numerals / wordmark.
    //  accesibilidad#26: el tamano de letra del sistema, con tope; lo pone el arranque.
    inline constexpr float kTextoTope = 1.3f;
    inline std::atomic<float> escalaTexto { 1.0f };
    inline void ponEscalaTexto (float f) noexcept { escalaTexto = juce::jlimit (1.0f, kTextoTope, f); }

    inline juce::Font displayFont (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (bold ? oswaldBold() : oswaldMedium()).withHeight (h * escalaTexto.load()));   // estabilidad#17
    }
    //  LA LETRA MAS PEQUENA DE LA CASA: una mayuscula de 8 px, que son 11 sp de Roboto. La mide `Tests/legible.py`.
    inline constexpr float kLetraMin = 14.7f;

    // Monospaced UI/LCD face (JetBrains Mono).
    //  POR DEBAJO DE 14.5 LA MONO NO SE LEE -a 11 la mayuscula mide 6 px y un 8 es un 0- y ahi manda la condensada: a
    //  igual ancho es un 45 % mas alta, asi que crece un 25 % y aun sobra sitio.
    inline juce::Font monoFont (float h, bool bold = false)
    {
        if (h < 14.5f) return displayFont (juce::jmax (kLetraMin, h * 1.25f), bold);
        return juce::Font (juce::FontOptions (bold ? monoBold() : monoRegular()).withHeight (h * escalaTexto.load()));   // estabilidad#17
    }

    //  The NAME of a thing, as opposed to its value.
    //
    //  Everything on the face was set in the same monospaced face, titles and
    //  readouts alike, which is why it read flat: one voice saying two
    //  different kinds of thing. Names go in the condensed display face,
    //  tracked wide the way lettering is silkscreened onto a panel; values
    //  stay monospaced, where digits line up under each other and a number
    //  that changes does not move the ones beside it.
    //
    //  Oswald is condensed, so it needs a couple of pixels of height to match
    //  the mono it sits next to.
    //  LO QUE UN ROTULO DE CONTROL SUMA SOBRE EL TOKEN QUE LE DAN.
    //
    //  Estaba suelto dentro de `labelFont` -dos `h + 2.0f`- y no lo sabia
    //  nadie de fuera: quien derive la banda de un titulo tiene que sumar
    //  esto o la banda se le queda dos pixeles corta. Ver `Metrics::banda`.
    inline constexpr float labelExtra = 2.0f;

    inline juce::Font labelFont (float h, float tracking = 0.18f)
    {
        //  No tracking in Arabic. Letter-spacing is what makes Latin lettering
        //  look silkscreened, and it is what BREAKS Arabic: the script is
        //  joined, and pushing the glyphs apart cuts every join - the word for
        //  pad came out as three loose letters, which is not a spaced word, it
        //  is a different thing that does not read.
        if (Lang::isRightToLeft (Lang::current()))
            return displayFont (juce::jmax (kLetraMin, h + labelExtra), true);

        return displayFont (juce::jmax (kLetraMin, h + labelExtra), true).withExtraKerningFactor (tracking);
    }

    //  LOS TROZOS DE UN TITULO QUE CABEN ENTEROS: «RACK . CANAL 1» y no «RACK . CANAL 1 . 0 PA...».
    inline juce::String loQueCabe (const juce::Font& f, juce::String t, float ancho)
    {
        while (juce::GlyphArrangement::getStringWidth (f, t) > ancho)
        {
            const int corte = t.lastIndexOfChar ((juce::juce_wchar) 0x00B7);
            if (corte <= 0) break;
            t = t.substring (0, corte).trimEnd();
        }
        return t;
    }

    //  UN NOMBRE CORTO SE LEE ENTERO ANTES QUE CORTADO: primero cede el espaciado y luego, hasta un quinto, el ancho.
    //  La altura no se toca. En 280 de ancho SPLASH salia «SPLA...» y SNARE «SNA...».
    inline juce::Font encajada (juce::Font f, const juce::String& t, float ancho)
    {
        if (juce::GlyphArrangement::getStringWidth (f, t) <= ancho) return f;
        f = f.withExtraKerningFactor (0.0f);
        const float w = juce::GlyphArrangement::getStringWidth (f, t);
        return w <= ancho ? f : f.withHorizontalScale (juce::jmax (0.8f, (ancho - 0.5f) / w));
    }
}

// ============================================================================
//  Metrics — one scale for every screen.
//
//  The face had grown ten font sizes (8, 8.5, 9, 9.5, 10, 10.5, 11, 12, 12.5,
//  13.5) and gaps off any grid (6, 15, 18, 23, 34, 42, 92). That reads as
//  untidy even when you cannot name why. Everything here is a multiple of 4,
//  and every size comes from a closed list: if a value is not below, it is
//  wrong.
// ============================================================================
namespace Metrics
{
    // Spacing — multiples of 4 only.
    static constexpr int xs = 4, sm = 8, md = 12, lg = 16, xl = 24;

    // Controls.
    //  (knobSm/knobMd/knobLg vivieron aqui y no los leia nadie: los mandos
    //  sacan su alto de lo que la fila tiene. Una constante muerta en este
    //  fichero es peor que en otro sitio, porque este declara que "si un valor
    //  no esta abajo, esta mal" e invita a usarla creyendo que es el token
    //  vigente.)
    static constexpr int btn = 44;    // minimum comfortable touch target
    //  The floor for anything a finger has to hit inside a sheet. Rows of
    //  24 and 30 read fine on a desktop screenshot and are a coin toss on a
    //  phone; this is a phone. Where sixteen of something have to fit at
    //  once the card grows instead of the rows shrinking.
    static constexpr int hit = 40;
    static constexpr int filaPie = 52;   // una tapa con su dibujo y su nombre debajo: 39 de plastico
    static constexpr int dedoPrincipal = 44;   // visual#5: pestanas, transporte y switches de la mesa donde caben

    // ------------------------------------------------------------------
    //  LOS GESTOS. Todo numero de maquetado vive aqui y estos no vivian:
    //  estaban escritos en el fichero que los usa, que es exactamente lo que
    //  la regla de la casa prohibe - y el primero estaba escrito DOS VECES,
    //  palabra por palabra, en `PadButton` y en `HoldButton`.
    //
    //  MANTENER PARA LA SEGUNDA ACCION. Cuatrocientos veinte milisegundos: un
    //  toque normal dura menos de doscientos y una espera deliberada pasa de
    //  medio segundo, asi que el hueco es lo bastante ancho para que ninguno
    //  de los dos caiga en el otro.
    static constexpr int holdMs = 420;
    //  El de VERDAD es el del sistema (accesibilidad#31): `Sistema` lo pone al arrancar y cada dos segundos.
    inline std::atomic<int> holdMsVivo { holdMs };
    inline int pulsacion() noexcept { return holdMsVivo.load (std::memory_order_relaxed); }

    //  EL CANAL DE UNA REJILLA: la tira del borde que NO es una celda, y en la
    //  que un toque significa otra cosa. Son tres numeros y no uno a proposito,
    //  porque llevan contenido distinto -el silenciador de una pista, la
    //  columna del teclado, el silenciador de un carril- y cada uno esta medido
    //  contra su fila. Lo que hacian falta era verlos juntos: escritos cada uno
    //  en su fichero, nadie podia saber si eran tres reglas o una mal copiada.
    //  VEINTE Y NO TREINTA. Este canal lleva DOS CIFRAS -«01».. «16»- en
    //  `monoFont (fMeta)`, o sea doce pixeles de letra, y encima es el UNICO
    //  de los tres que no se toca: `StepGrid::hit` devuelve sin mirar si el
    //  dedo cae dentro. Treinta eran diez pixeles de ancho de rejilla
    //  regalados a un rotulo de dos digitos, y el ancho es justo lo que
    //  decide cuantos pasos entran con la celda cuadrada. Doce de letra, dos
    //  de aire por lado y el pixel de inset de la propia chapa: veinte.
    static constexpr int canalPasos   = 20;
    static constexpr int canalPiano   = 26;
    static constexpr int canalCancion = 26;
    //  EL SUELO DE UNA CELDA DE LA LINEA DE TIEMPO, que vivia solo en el banco
    //  (`Tests/expo.py`) y ahi bastaba mientras la vista no pudiera cambiar de
    //  tamano sola. Desde que se eligen 4, 8 o 16 compases, la app tiene que
    //  poder preguntarse si lo que le van a pedir cabe — y una regla escrita en
    //  el banco y no en el codigo es una regla que el codigo no puede cumplir.
    //  Es la misma mudanza que ya hizo el suelo de la celda del piano.
    //
    //  Veinte y no cuarenta: esto no es una tapa, es una celda de un LIENZO que
    //  se pinta con el dedo arrastrado, asi que su suelo es el de la rejilla de
    //  pasos y no el del dedo. A dieciseis compases en un movil grande la celda
    //  queda en 24 px y en uno estrecho en 15, que es donde ese paso se cae.
    static constexpr int celdaCancion = 20;

    //  Y EL SUELO DE UNA CELDA, que hasta ahora vivia SOLO en el banco
    //  (Tests/expo.py: MIN_CELL y MIN_NOTE). Ahi era suficiente mientras
    //  ninguna rejilla pudiera cambiar de tamano sola; desde que el piano tiene
    //  zoom horizontal, la app tiene que poder preguntarse si lo que le van a
    //  pedir cabe - y una regla escrita en el banco y no en el codigo es una
    //  regla que el codigo no puede cumplir.
    //
    //  Dos y no uno, por lo mismo que el piano tiene dos: a lo ancho se acierta
    //  el PASO y a lo alto la NOTA, y fallar de fila no falla el toque -escribe
    //  otro tono, suena, y no lo dice nadie-.
    static constexpr int celdaPaso = 12;
    static constexpr int celdaNota = 16;
    //  LA FILA QUE CONTIENE UN OBJETIVO DE DEDO, no el objetivo.
    //
    //  hit es el suelo de lo que se toca. Casi todas las filas de este archivo
    //  se piden de `hit` y luego encogen su contenido dos pixeles por arriba y
    //  por abajo para dejar aire - y eso deja el objetivo en 36, cuatro por
    //  debajo del suelo. Medido: 256 controles a 36 px en las 476 corridas,
    //  repartidos por CANCION, PASO, SEC y AJUSTES. Ninguno es un caso raro:
    //  es la misma resta hecha en veintiun sitios.
    //
    //  El aire sale de la FILA y no del objetivo, que es la misma regla que ya
    //  gobierna la rejilla de pads: un pixel que falta se lo come el hueco de
    //  al lado, nunca el dedo.
    static constexpr int keyAir = 2;              // el aire de cada lado
    //  (hitRow -hit + 2*keyAir- tambien se quedo sin leer: la regla acabo
    //  implementada dentro de layoutModuleBar, que es quien sabe cuanto alto
    //  hay, y la constante quedo documentando algo que no aplica nadie.)
    static constexpr int chip = 24;   // value readout

    //  ONE height for every value box, and ONE width for a stepper's keys.
    //
    //  These were being written out by hand at each control: readouts came out
    //  20 tall in one row and 22 in the next, and an IncDecButtons slider hands
    //  its two keys whatever the text box does not take - so a wide row grew
    //  sixty-pixel plus and minus keys next to forty-pixel ones two rows up.
    //  Same job, same size, wherever it is.
    static constexpr int readout = 22;   // the box a number lives in
    static constexpr int stepKey = 40;   // the - and + of a stepper

    //  EL GROSOR DEL FADER DE LA MESA, que no es el de su celda.
    //
    //  La celda sigue midiendo `hit` -lo que se toca-, pero la barra que se
    //  PINTA dentro va a este grosor, centrada: del telefono, con la barra a
    //  toda la fila, «las barras mas finas no?». Fue `readout` (22) con la
    //  cifra dentro, y del telefono otra vez: «no tan altos los faders, son
    //  muy gruesos; nada mas grueso de lo normativo ergonomico visual». Lo
    //  que se toca es la celda; lo que se ve es una pista fina con la aguja
    //  dentro, y la cifra va centrada en la celda, al lado del pomo, porque
    //  ya no cabe dentro. Fue `md` (12) y del telefono, con la foto delante:
    //  «el fader de volumen lo haria un poquito mas alto»: `lg` (16), la
    //  aguja de ocho, y sigue por debajo de la mitad de la celda, que es el
    //  techo de Tests/canales.py, regla del fader.
    //  Y OTRA VEZ DEL TELEFONO, con la foto de los 16 delante: «te he dicho
    //  que lo hagas mas alto, no menos ancho; el alto es de abajo arriba» y
    //  «tiene que ser algo mas grande, que si no, no entra». La MITAD de la
    //  celda, 20: el techo de la regla -lo normativo que pidio en la tanda
    //  de los 22- y donde la cifra de `fMeta` cabe DENTRO de la barra con
    //  tres pixeles de aire arriba y abajo, como en el master. Lo que le
    //  faltaba de tamano no era solo el alto: la barra se pintaba en 68 de
    //  sus 92 px de ancho -ver getSliderLayout- y por eso parecia un taco.
    static constexpr int grosorFader = hit / 2;
    //  Y DENTRO DE LA BARRA, LA AGUJA: el vumetro del fader, mas fino que
    //  la barra para que se lea como otra cosa -lo que PEGA, no lo que esta
    //  puesto-. La mitad del grosor, centrada.
    static constexpr int grosorAguja = grosorFader / 2;

    //  AIR BETWEEN ELEMENTS.
    //
    //  Two things that touch read as one thing. A number sitting flush against
    //  the minus key that changes it looks like a single wide button with a
    //  digit printed on its left half, and two neighbouring readouts with four
    //  pixels between them look like one box with a hairline in it. This is
    //  the gap that keeps a control separate from the control next to it, and
    //  from its own parts.
    //
    //  Neighbouring cells each take HALF of it, so two of them side by side
    //  come out exactly `gap` apart.
    static constexpr int gap     = 8;
    static constexpr int halfGap = gap / 2;
    //  EL AIRE ENTRE DOS TAPAS DE LA MISMA FILA. Dos px por lado y no cuatro:
    //  desde que la tapa se pinta tres cuartos de alta -ver capaDe- se deja su
    //  propio margen por dentro, y el de la maqueta se sumaba encima. Es el
    //  mismo numero que layoutModuleBar ya repartia por su cuenta, escrito una
    //  vez para que las filas que lo tenian a mano no puedan volver a
    //  separarse de el.
    static constexpr int aireTapa = halfGap / 2;

    //  Y EL AIRE DE UNA TAPA EN UNA REJILLA DENSA, que es la MITAD y no es
    //  aflojar la regla: es una excepcion que este proyecto ya midio y ya
    //  documento, escrita a mano en siete sitios desde entonces.
    //
    //  Ocho tapas en una fila -la paleta de patrones de CANCION- o dieciseis en
    //  una rejilla de cuatro por cuatro -el selector de pad, el del rack, el de
    //  canales, los dieciseis instrumentos- no pueden gastar dos pixeles por
    //  lado cada una: medido, ponerle `aireTapa` a las ocho de la paleta las
    //  deja en 39x40 y `expo.py` saco 28 TOUCH nuevos. *Cambiar un desliz de un
    //  pixel por un objetivo que no se puede tocar no es un arreglo.*
    //
    //  Lo que faltaba es que ese uno tuviera NOMBRE: escrito a mano en siete
    //  rejillas, nadie podia saber si eran siete reglas o una mal copiada. Y va
    //  con la otra mitad de aquel parrafo, que tambien estaba escrita a mano:
    //  el pixel de fuera se lo come la FILA una sola vez -`expanded` antes de
    //  repartir- para que el filo exterior quede donde el de cualquier otra
    //  fila y `FILA` no dispare.
    static constexpr int aireTapaDensa = aireTapa / 2;

    //  LO QUE SOBRA AL CENTRAR UN CONTROL DE DEDO EN UNA FILA COMODA.
    //
    //  No es `aireTapa` aunque hoy valga lo mismo: aquel es el aire ENTRE dos
    //  tapas de la misma fila y este es lo que deja un `hit` dentro de un
    //  `btn`. Dos papeles distintos con el mismo numero son dos tokens, o el
    //  dia que uno de los dos se mueva se lleva al otro por delante — que es
    //  la misma razon por la que `margenFichaY` existe aunque valga `md`.
    //
    //  Estaba escrito `(Metrics::btn - Metrics::hit) / 2` en cuatro sitios de
    //  la mesa, tres de ellos seguidos.
    static constexpr int centraDedo = (btn - hit) / 2;

    //  LA CRUZ DE CERRAR, escrita UNA vez.
    //
    //  Estaba escrita DIECISEIS y en DOS caracteres distintos: catorce fichas
    //  con el signo de multiplicar y dos -MANUAL y RACK- con una equis normal.
    //  Se lee igual y no es el mismo control, que es la version mas pequena de
    //  «una funcion, un dueño». Lo llevaba cantando `Tests/desglose.py` -«la
    //  cruz de cerrar se escribe de 2 formas»- y no lo miraba nadie porque esa
    //  prueba terminaba en `return 0` pasara lo que pasara.
    //
    //  No pasa por `T()`: es el mismo caracter en los cuatro idiomas, como el
    //  signo de un par que sube y baja.
    inline constexpr const char* cruz = "\xc3\x97";   // U+00D7

    //  EL MARGEN DE DENTRO DE UNA TAPA, y es UNO.
    //
    //  Era `jlimit (3, 5, ancho / 14)`, o sea una proporcion del ancho, y de
    //  ahi salia que dos tapas de la MISMA FILA tuvieran marcos distintos: en
    //  393x851 la fila de pestanas de la cara da PAD 46 px -margen 3- y
    //  AJUSTES 73 -margen 5-, asi que lo que cada una lleva dentro empieza a
    //  distinta distancia de su filo. El margen de dentro es una propiedad de
    //  la tapa y no de lo ancha que le haya tocado ser.
    //
    //  Y es TRES y no cinco, que es el que ya tienen casi todas -toda tapa por
    //  debajo de 70 px de ancho- : subirlo a cinco le quitaria dos pixeles por
    //  lado a las estrechas, que son justo las que no los tienen. Con este
    //  numero ninguna tapa pierde sitio y las anchas ganan cuatro.
    //
    //  Escrito UNA vez, que estaba escrito CUATRO: aqui, en `moduleBarFits`
    //  como un `2 * 5` literal, en `layoutModuleBar` igual y en `setTabsFit`
    //  como un comentario que citaba la formula. Un margen que se dibuja con
    //  una cuenta y se presupuesta con otra es como una fila cabe en la cuenta
    //  y no en la pantalla.
    static constexpr int margenTapa = 3;

    //  Y EL MARCO DE DENTRO DE UNA TARJETA, que estaba escrito de TRES maneras.
    //
    //  `sheetFromBottom` y diez pintores decian `reduced (Metrics::lg,
    //  Metrics::md)`; la mesa y EL PAD decian `reduced (14, 12)` y CANCION
    //  `reduced (14, 10)`, todos a mano. Eso no es una preferencia de cada
    //  ficha: es que el MAQUETADO y el PINTOR de la misma tarjeta empezaban en
    //  sitios distintos —dos pixeles en x en las tres y dos mas en y en
    //  CANCION—, que es exactamente como se acaba pintando un titulo encima de
    //  una tapa. Once tarjetas se leen como una familia porque su marco es el
    //  mismo, y para eso el numero tiene que estar escrito una vez.
    //  Y EL CANALON DEL ROTULO DE UNA FILA DE CHIPS, que estaba escrito DOS
    //  veces: un 44 en `chipRow` -quien reparte la fila- y otro 44 en cada uno
    //  de los siete pintores. La misma regla en dos sitios, y la que se quedara
    //  vieja dejaria los chips empezando donde el rotulo no acaba.
    //
    //  VALIA 44 Y AHORA VALE 58, y las dos veces por una MEDIDA.
    //
    //  Decia aqui: pedirlo con el texto puesto -«MOVIMIENTO» pide 58,
    //  «LANGUAGE» 46 y «المراقبة» 45- quita catorce pixeles a los chips y
    //  sale PEOR, 3492 incumplimientos del dedo contra 3498, asi que se aprieta
    //  el ROTULO: *entre un rotulo apretado y uno cortado no hay duda*.
    //
    //  Esa cuenta se hizo con la escala vieja, donde el rotulo era
    //  `labelFont (fMeta = 10)`, o sea DOCE pixeles, y el apreton de 0.75 lo
    //  dejaba justo en 44. Con la escala de la tanda 33 son QUINCE, y el mismo
    //  0.75 pide 57: el canalon dejo de tener las dos salidas y solo le quedaba
    //  la mala. `expo.py` lo canto con 45 hallazgos de CORTADO -«MOVIMIENTO»
    //  pide 57 tiene 44, «LANGUAGE» 45, «التسجيلات» 53-.
    //
    //  58 es el numero que esa misma medida ya habia calculado: lo que pide
    //  «MOVIMIENTO» con el texto puesto. Lo que cambio no es la cuenta sino el
    //  otro lado de la balanza: entonces comparaba 3492 contra 3498 con el
    //  rotulo legible en los dos casos; ahora la alternativa es un rotulo
    //  cortado, y catorce pixeles de chip valen menos que eso.
    static constexpr int canalonSeccion = 58;

    //  Y SE INTENTO `lg + halfGap` PARA QUE LA LOSA NO CRUZARA EL MARGEN, y
    //  el banco lo tumbo. El razonamiento era bueno -la losa de grupo era el
    //  unico elemento de la app que se salia del margen de su propia tarjeta-
    //  pero el remedio lo pagaba la app ENTERA: ocho pixeles de ancho util en
    //  las 55 fichas para arreglar cuatro en una. Medido: expo.py paso de cero
    //  a CATORCE `CORTADO` -«BRIGHT GT» pide 97 y tiene 93, el subtitulo del
    //  manual 176 contra 173- todos en 280x653, y `CELDA` se duplico de 20 a
    //  40, con la rejilla de pasos a 7x7 px por celda en 412x480. El aire se
    //  da donde falta, no restandoselo a todo el mundo: ver `panelAireX`, que
    //  es quien lo tenia mal.
    static constexpr int margenFichaX = lg;
    static constexpr int margenFichaY = md;

    //  Y EL MARGEN DE UN INQUILINO DEL PLATO DE LA CARA, que eran TRES numeros
    //  para un solo filo.
    //
    //  En esa fila viven la curva del EQ, el visor de los otros diez y los tres
    //  mandos, y cada uno se metia lo que le parecia: `reduced (6, 2)` la
    //  curva, `reduced (4, 6)` el visor y `reduced (10, 0)` los mandos —o sea,
    //  medidos desde el filo del plato, a 10, 8 y 14 pixeles—. El visor y los
    //  mandos son vecinos de fila y sus margenes de dentro se separaban SEIS
    //  pixeles; ninguna de las catorce reglas del banco puede ver eso, porque
    //  un margen no solapa, no se sale, no corta un rotulo y no mide cero.
    //
    //  Y con el, `cellMin` deja de ser `hit + 20`: ese veinte ERA el
    //  `reduced (10, 0)` de la celda del mando contado a mano dos parrafos mas
    //  abajo, o sea la misma regla escrita dos veces. Sale del token, asi que
    //  el dia que el margen cambie el suelo del visor va detras.
    static constexpr int margenPlato = halfGap;

    //  EL APRETON DE UN RENGLON DE AYUDA, escrito UNA vez.
    //
    //  `pintaAyuda` lo traia por defecto en 0.75 y las dos cabeceras que
    //  preguntan ANTES de colocar -el rack y el navegador- lo preguntaban a
    //  1.0: la misma regla con dos numeros, que es el fallo que esta casa lleva
    //  contando desde `moduleBarFits`. El sintoma salio en el banco y es
    //  exacto: `cabeEntero` decia que no cabia, la cabecera se colocaba de UNA
    //  linea -doce pixeles de desplazamiento en vez de cinco- y `pintaAyuda` la
    //  dibujaba igual, porque a 0.75 si cabe. Diecisiete hallazgos de CABECERA,
    //  siete pixeles cada uno.
    //  EL APRETON DEL RENGLON DE AYUDA, QUE YA NO APRIETA. Valia 0.75, o sea
    //  que un renglon declarado a 10 px se dibujaba a 7.5 de ancho real, y
    //  encoger la letra es literalmente hacerla menos legible: era la mitad
    //  del tamano de un rotulo y no la veia ninguna regla porque el volcado
    //  solo publicaba `pide`, que la lleva MULTIPLICADA. Con `APRETADO` en
    //  `Tests/expo.py` ya se ve, y lo que hacia era esconder los CORTADO:
    //  un texto que no cabe se condensaba en vez de fallar. Se queda el token
    //  -es quien dice «este renglon se lee»- y su valor es 1.0: lo que no
    //  quepa tiene que salir en el banco y arreglarse en la maqueta.
    static constexpr float apretonAyuda = 1.0f;


    //  LA ESCALA SUBIO ENTERA EN LA TANDA 33, y la peticion fue literal:
    //  «texto mas grande no? y mas legible», sobre una captura de AJUSTES -
    //  AYUDA con el muelle de la GUIA abierto. La captura mide 900 px para un
    //  maquetado de 412 dp -2.18 px por dp- asi que lo que ahi se ve pequeno
    //  se ve pequeno en el telefono.
    //
    //  MEDIDO, la queja senalaba el sitio exacto: lo que menos se lee de toda
    //  la app era justo lo que la captura ensenaba. La 2.ª columna de GESTOS
    //  se declaraba a `fFine` 9, se pintaba con `inkDim` PELADO y encima
    //  `drawFittedText` la apretaba a 0.85, o sea 7.7 px reales. Y la
    //  referencia del sistema sobre el que corre esto: Material 3 pone su
    //  escalon mas pequeno -`label-small`- en 11 sp y SOLO para rotulos, y lo
    //  que alguien LEE empieza en 12, con 14 de tamano normal. CUATRO de los
    //  seis escalones caian por debajo de ese suelo.
    //
    //  Los dos que NO se tocan, y por que: `fTitle` es la marca serigrafiada
    //  y ya es grande -crecerla solo le quita sitio a lo que si se lee mal- y
    //  las TAPAS no salen de aqui sino de `letraDeTapa`, que es
    //  `jlimit (10, 14.5, altoTapa * 0.38)` y con `hit = 40` satura en 14.5:
    //  AUDIO, MIDI, ASPECTO y AYUDA ya se leian, y moverlas habria arrastrado
    //  los cien iconos, que salen de `letraDeTapa().getHeight()`.
    //
    //  Dos acoplamientos que hay que tener delante al leer estos numeros:
    //  `labelFont` SUMA 2 px en silencio (ver arriba), asi que un
    //  `labelFont (fLabel)` se pinta a 16; y `getLabelFont` devuelve
    //  `monoFont (fValue)`, o sea que ese token manda en TODO `juce::Label`.
    static constexpr float fTiny = 11.0f;   // rotulo en sitio estrecho. No se LEE
    static constexpr float fFine = 12.0f;   // nota al pie, ruta, texto de celda
    static constexpr float fMeta = 13.0f;   // unidad, dato secundario
    static constexpr float fLabel = 14.0f;  // nombre de control
    //  EL ESCALON QUE FALTABA, y no es un tamano mas. El cuerpo del manual era
    //  `fMeta` -el MISMO token que las unidades- y el del muelle de la guia era
    //  `fLabel + 3`, un token con un tres sumado a mano: dos parrafos con dos
    //  tamanos que no eligio nadie. Es letra por letra lo que `Tests/maqueta.md`
    //  cuenta del papel `titulo` con cuatro alturas.
    static constexpr float fBody = 15.0f;   // lo que se lee SEGUIDO
    static constexpr float fValue = 16.0f;  // lectura

    //  Y LA LECTURA DE UN MANDO SE QUEDA EN TRECE, que es el UNICO escalon de
    //  la tanda 33 que no subio, y con su medida al lado.
    //
    //  `getLabelFont` devuelve la fuente de TODO `juce::Label` de la app, y la
    //  caja de texto de un `juce::Slider` es un Label: subir ese token de 13 a
    //  16 ensancho cada lectura un 23 % sobre unas cajas cuyo ancho esta
    //  escrito en pixeles en veinticinco `setTextBoxStyle`. `expo.py` lo canto
    //  con 81 `SQUEEZE` juzgados -de CERO- y todos son Labels: «مازورة واحدة»
    //  pide 93 con 78, «file:» 36 con 30, «0.0 dB» 44 con 42, «straight» 58
    //  con 52.
    //
    //  El techo que esas cajas dejan es el peor de esos cocientes: 78/93, o
    //  sea 16 x 0.839 = 13.4. TRECE es lo que cabe, y subir el token sin tocar
    //  las cajas es escribir la letra con una cuenta y el hueco con otra —la
    //  figura que esta tanda lleva arreglada en cuatro sitios—.
    //
    //  Lo que falta para que esta linea pueda subir es DERIVAR el ancho de una
    //  caja de lectura de su fuente, en vez de los veinticinco literales de
    //  hoy; es una tanda con su propia matriz y no una linea de esta.
    static constexpr float fLectura = 13.0f;
    static constexpr float fTitle = 26.0f;

    //  LA BANDA QUE LE HACE FALTA A UNA LETRA, en vez de cuatro constantes que
    //  no sabian de que letra eran.
    //
    //  `bandaFina` valia 11 para una letra de 9, `bandaSubtitulo` 14 para una
    //  de 10 y `bandaTitulo` 16 para una de 13: tres proporciones distintas
    //  porque cada una se escribio un dia distinto. Subir la letra sin esto la
    //  mete en una banda que no le llega, que es la mitad de los CORTADO de
    //  esta tanda.
    //
    //  El 1.25 es la interlinea: `Font::getHeight` en JUCE es ascendente mas
    //  descendente y no incluye el hueco entre renglones. Y se redondea a PAR
    //  porque media banda impar deja el texto medio pixel descentrado en todo
    //  lo que usa `centraEnRenglon`.
    constexpr int banda (float h) noexcept
    {
        return ((int) (h * 1.25f + 0.999f) + 1) & ~1;
    }

    //  LO QUE `labelFont` SUMA, CITADO y no copiado: vive en `ZatiColours`,
    //  que es quien lo suma. Escrito dos veces seria el numero que un dia se
    //  queda viejo en uno de los dos sitios.
    static constexpr float labelExtra = ZatiColours::labelExtra;

    //  EL ALFA DE LO SECUNDARIO -el rotulo de seccion, el titulo de capitulo,
    //  el nombre de un control apagado-, que estaba escrito A MANO en NUEVE
    //  sitios con el mismo 0.55.
    //
    //  Y ese 0.55 no era un estilo: era una decision de CONTRASTE disfrazada
    //  de estilo. Medido con `Tests/skins.py`, daba 3.52 a 1 en PAPEL y ACERO
    //  y 3.63 en LACA, por debajo del 4.50 de WCAG AA para texto; el liston
    //  viejo de la prueba era 3.00 y se justificaba con la excepcion de TEXTO
    //  GRANDE, que pide 24 px en redonda y este rotulo se pinta a 12 y a 13.
    //  A 0.70 las cuatro carcasas pasan: 5.46, 6.85, 5.48 y 4.87.
    static constexpr float alfaSeccion = 0.92f;   // sobre el panel de la caja 0.70 daba 3.40 en LACA (visual#3)
    static constexpr float alfaAyuda   = 1.00f;   // ayudas a tinta plena: a 0.75 daban 3.15-3.56 (accesibilidad#15)
    static constexpr float alfaCapitulo = 1.00f;  // capitulo sobre el panel del grupo: a 0.70 LACA daba 3.40 (accesibilidad#16)


    //  LA CABECERA DE UNA FICHA: el alto del titulo y el de su subtitulo.
    //
    //  Estaban escritos a mano en los pintores y con CUATRO valores -16, 14,
    //  18 y 12- para una banda que el maquetado ya reserva una sola vez con
    //  `Metrics::hit`. Ver `centraEnRenglon`, que es quien la centra.
    static constexpr int bandaTitulo    = banda (fLabel + labelExtra);
    static constexpr int bandaSubtitulo = banda (fMeta);
    //  Y LA BANDA DE PIE DE PAGINA, que estaba escrita a mano. Los renglones
    //  de `fFine` -las notas del recuadro de AUDIO, los seis intentos de la
    //  sonda del carril rapido- pedian `removeFromTop (11)` con el 11 suelto,
    //  que es exactamente el numero que se queda viejo en un sitio de tres.
    static constexpr int bandaFina      = banda (fFine);
    //  Y LA BANDA DE UN RENGLON DE CUERPO -el parrafo de la GUIA-, que
    //  estaba escrita a mano en `kManualLineH = 30` y no la nombraba nadie.
    //  Hizo falta al apuntar el cuerpo de la guia: sus renglones salian con
    //  el papel `dato`, que el contrato de `Tests/maqueta.md` ata a
    //  `bandaSubtitulo` (14), y `ANATOMIA` saco 3060 incumplimientos de una
    //  tacada. No era un fallo de maqueta: era un papel prestado. Un renglon
    //  que se LEE no es el pie de una ficha, y una banda sin nombre no se
    //  puede meter en un contrato.
    //  DOS renglones, que es lo que `drawFittedText` tiene permitido partir
    //  ahi dentro: una banda de un solo renglon cortaria la mitad de las
    //  frases del manual por la mitad.
    static constexpr int bandaParrafo   = 2 * banda (fBody);

    //  EL AIRE QUE UN PANEL DE GRUPO DEJA ALREDEDOR DE LO QUE ENVUELVE, y por
    //  que NO es el mismo por los cuatro lados.
    //
    //  ESTE NUMERO HA VALIDO YA TRES COSAS y las dos primeras eran la misma
    //  equivocacion por los dos lados. Fue `halfGap` «como cualquier celda
    //  vecina», y la frase escondia que un panel no tiene celda vecina a los
    //  lados: tiene el MARGEN DE LA TARJETA. Los grupos ocupan el ancho del
    //  contenido, asi que expandir cuatro pixeles sacaba la losa cuatro FUERA
    //  del margen -medido en 412x915, ficha del pad: tarjeta 17..396, contenido
    //  33..380 y panel 29..384, o sea a DOCE del filo contra los dieciseis de
    //  todo lo demas, y no un caso sino 225 de 225 paneles-.
    //
    //  Se puso a CERO y la losa cayo clavada en la columna de contenido... y
    //  encima de sus propios hijos: en la misma pantalla la fila de CHOKE
    //  ocupa 33..380 y el panel tambien, asi que «off» y «NORMALIZAR» nacian
    //  PEGADOS al filo del color, sin un pixel de fondo alrededor. La queja es
    //  la misma de antes -«por los lados tiene que tener mas aire sino queda
    //  feo»- y el aire que faltaba resulto ser el de DENTRO, no el de fuera.
    //  Alinear la losa con el margen era condicion necesaria y se leyo como
    //  suficiente.
    //
    //  Asi que vuelve a ser una expansion, ahora con su nombre correcto: es el
    //  RELLENO del panel, el fondo que se ve entre el filo y lo primero que
    //  lleva dentro. Y para que crecer por dentro no lo saque otra vez del
    //  margen, quien paga es el CONTENIDO: las filas de un grupo se colocan
    //  metidas `panelSangria` y el panel las expande de vuelta, con lo que su
    //  filo cae CLAVADO en la columna de contenido - 33..380 en 412x915, los
    //  mismos dieciseis del filo que las pestanas, el titulo y los mandos.
    //
    //  A lo alto SI hay algo distinto: entre grupo y grupo la maqueta deja
    //  exactamente `Metrics::sm`, asi que dos paneles con `halfGap` arriba y
    //  abajo se comen los ocho pixeles enteros y quedan TOCANDOSE - que se lee
    //  igual que no dibujar ninguno, y es el intento fallido que ya esta
    //  contado en la ficha del secuenciador. El aire vertical es la MITAD del
    //  horizontal por esa razon y no por gusto, y sale de `sm` en vez de estar
    //  escrito a mano: el dia que la separacion entre grupos cambie, lo sigue.
    static constexpr int panelAireX = sm;
    static constexpr int panelAireY = sm / 4;

    //  LO QUE UNA FILA DE GRUPO SE METE PARA QUE EL PANEL QUEPA A SU ALREDEDOR.
    //
    //  Es `panelAireX` y nada mas, y el hecho de que sea el mismo numero es el
    //  contrato: la fila se mete lo que el panel va a expandir, asi que el filo
    //  del panel acaba exactamente donde habria acabado la fila sin meterse -en
    //  la columna de contenido- y el relleno sale del ancho de la fila y no del
    //  margen de la tarjeta.
    //
    //  Se probo `halfGap + panelAireX`, para que el filo cayera en la columna
    //  VISIBLE de los mandos -37..376 y no 33..380, porque `placeKnobRow` le
    //  quitaba `halfGap` a cada celda por los dos lados-. Se descarto por caro
    //  y porque el problema era otro: esos cuatro pixeles eran aire de vecino
    //  puesto en un filo que no tiene vecino. Arreglado en `placeKnobRow`, la
    //  columna de mandos ya llega a 33..380 sola y la sangria no tiene que
    //  pagar nada por alinearse con ella.
    static constexpr int panelSangria = panelAireX;

    //  Y CUANTO SE SEPARA DEL FONDO. Es el numero que Tests/skins.py vigila
    //  como PANEL_ALPHA contra el mismo liston que el hueco de una celda, asi
    //  que vive aqui y no dentro del pintor. Ver ZatiColours::groupOn.
    //  EL GROSOR DE UN FILO DE CHASIS, UNO PARA TODA LA APP.
    //
    //  `Metrics` tenia cuarenta tokens de espacio, tamano y tipografia y NI UNO
    //  de trazo, asi que el grosor se escribia a mano en cada pintor. Contado
    //  sobre el arbol entero: NUEVE grosores distintos en 53 sitios de doce
    //  ficheros -1.0 x23, 1.2 x8, 1.4 x7, 1.5 x5, 1.6 x4, 1.8 x2, 2.0 x2,
    //  3.0 x1 y 1.1 x1-. Nadie los decidio: cada uno se escribio el dia que se
    //  escribio su pintor, y por eso la misma tapa se ve mas marcada en una
    //  ficha que en otra. Es la queja «hay zonas donde exageras el borde».
    //
    //  DOS y no uno, porque un filo hace dos trabajos distintos: o SEPARA dos
    //  superficies -y entonces basta con que se vea- o SENALA un estado -foco,
    //  seleccion, cabezal- y entonces tiene que ganarle al de al lado. Un solo
    //  numero para los dos obliga a elegir entre un chasis duro y una seleccion
    //  que no se ve.
    //
    //  1.0 y no 0.8: el 1.0 es el que ya estaba en 23 de los 53 sitios -la
    //  mitad larga-, asi que ningun filo se ENGORDA y los siete que pasaban de
    //  el adelgazan. Bajarlo mas era la otra mitad de un cambio que se rechazo
    //  entero, y el filo no era lo que sobraba de aquel: era el radio.
    static constexpr float filo     = 1.0f;
    static constexpr float filoFoco = 1.6f;

    //  ...Y EL RADIO, QUE ES LO QUE SOBRABA DE AQUEL CAMBIO.
    //
    //  Misma figura que el filo y peor: el chasis tenia CUATRO radios para la
    //  misma cosa -una caja con borde- y ninguno salia de la tabla. El panel de
    //  grupo se redondeaba a OCHO, los dos platos de la cara a cuatro, una tapa
    //  a tres y la tarjeta de una ficha a dos. Contados en el arbol: 2.0f x24,
    //  3.0f x20, 4.0f x4 y 1.5f x3, cada uno escrito el dia que se escribio su
    //  pintor. Es la queja «los bordes y los filos no son iguales entre si»:
    //  no es el grosor -ese ya se unifico- es la esquina, y se ve porque dos de
    //  esas superficies estan una DENTRO de la otra en la misma pantalla.
    //
    //  Y el ocho del panel era `Metrics::sm`, o sea un token de ESPACIADO usado
    //  como radio. Que es el fallo entero en una linea: cuando no hay token
    //  para algo se coge el que suena parecido, y a partir de ahi mover el aire
    //  entre filas cambiaria la esquina de las losas de las 55 fichas.
    //
    //  DOS Y NO UNO, por lo mismo que el filo son dos: una caja del chasis y lo
    //  que va DENTRO de ella no pueden llevar la misma esquina o la de dentro
    //  se ve mas redonda que la de fuera a igualdad de numero. Tres y dos, que
    //  son los dos valores que ya estaban en 44 de los 51 sitios, asi que casi
    //  nada se mueve: la tapa y la chapa se quedan como estan y lo que cambia
    //  es el plato (4 a 3), la tarjeta (2 a 3) y el panel (8 a 3).
    static constexpr float radio     = 3.0f;   // una tarjeta, un plato, una tapa
    static constexpr float radioChip = 2.0f;   // la chapa de una cifra, una celda

    static constexpr float panelHondura = 0.10f;

    //  ...y EL BORDE. Un panel relleno y nada mas se lee como una mancha; con
    //  un filo de un pixel se lee como una placa, que es lo que es. Va en la
    //  MISMA direccion que el relleno y no en la contraria: `groupOn` escoge el
    //  lado que tiene sitio, y el otro es justo por donde LACA se quedaba sin
    //  recorrido -su cuerpo es oscuro y cromatico- asi que un borde "hacia el
    //  chasis" seria invisible en la carcasa de fabrica.
    //
    //  El 0.12 sale de medir y no de elegir: en dE contra el relleno del panel
    //  da PAPEL 8.83, GRAFITO 9.42, ACERO 8.75 y LACA 7.69, y el peor sigue por
    //  encima del 6.0 que Tests/skins.py le exige al hueco de una celda contra
    //  su tarjeta - el liston de una prueba no se reinventa en la de al lado. A
    //  0.10 LACA se queda en 6.39, que es pasar raspando.
    //
    //  Y NO CUESTA AIRE: el trazo va centrado en un camino metido medio pixel,
    //  asi que pinta exactamente el anillo de pixeles de fuera del panel. Ni lo
    //  agranda ni le come el margen de dentro.
    static constexpr float panelBorde = 0.12f;

    //  EL DIBUJO CRECE CON LA PALABRA Y NO CON LA TAPA.
    //
    //  `reparteTapa` sacaba el lado del icono del ALTO de la tapa acotado a 18,
    //  y la letra sale de otro sitio -`tapa.getHeight() * 0.38` acotada entre
    //  10 y 14.5-. Los dos topes se alcanzan en sitios distintos, asi que el
    //  dibujo pesaba lo mismo en todas las filas y la palabra no: medido con
    //  `ZATI_TAPA`, la caja del icono valia 3.2 alturas de letra en una pestana
    //  de 26 px y 2.5 en una tapa de 44. Es la MISMA regla que ya gobierna el
    //  interior de un icono -«todos ocupan la misma caja, o en una fila se leen
    //  como si el pequeno estuviera mas lejos»- sin aplicar entre filas.
    //
    //  El 1.45 no se elige: es lo que hoy vale la fila mas grande -18 sobre una
    //  letra de 12.54- asi que las tapas altas no se mueven un pixel y las
    //  bajas bajan hasta la misma proporcion.
    //
    //  Y DESDE QUE EL LADO ES UNO, esta proporcion se evalua una sola vez y
    //  sobre la tapa mas pequena que se puede tocar: ver iconoLado. Lo que
    //  gobierna es la misma idea -un dibujo pesa lo mismo que su palabra- y lo
    //  que cambia es que la respuesta ya no depende de en que fila caiga.
    static constexpr float iconoPorLetra = 1.07f;

    //  LA PESTANA DE UNA FICHA TAMBIEN SE TOCA.
    //
    //  Valia 32 con el argumento de que una pestana abre una pagina y no actua,
    //  asi que podia ser mas discreta. Cierto de intencion y falso desde el
    //  dedo: el minimo son 40 y esto medía 32 en DIEZ de las veintiuna fichas -
    //  las tres del secuenciador, las cuatro de ajustes y las cuatro de la
    //  mesa-, que es la causa mas repetida de todo el banco. Lo que impedia
    //  subirlo era que el alto de una ficha era escaso; con las de controles
    //  desplazandose, ya no lo es. Ver Sheet::hazDesplazable.
    static constexpr int tab = 44;
    static constexpr int row = 44;    // list row

    //  LA ESCALA DE TIPO YA NO ESTA AQUI: subio a antes de las bandas, que es
    //  quien la usa (`banda (fLabel + labelExtra)` no compila si el token
    //  todavia no existe). Buscar `LA ESCALA SUBIO ENTERA EN LA TANDA 33`.
}

//  UNA REJILLA QUE SE PINTA ENTERA DICE CUANTAS CELDAS TIENE.
//
//  Las tres -la de pasos, la del piano y la linea de tiempo- son un LIENZO y no
//  botones, asi que el dedo minimo pasa de largo por encima y la unica regla
//  que las mide es la de la CELDA: ancho util entre columnas, alto entre filas.
//
//  El banco llevaba esos numeros ESCRITOS -16x16, 8x4 y 16x13, en `expo.py` y
//  otra vez en `planos.py`- y eso valia mientras ninguna pudiera cambiar de
//  tamano sola. Desde que las tres tienen ventana continua y zoom, medir con la
//  cuenta de ayer es medir OTRA rejilla: la de pasos ensena las columnas que
//  entren a celda cuadrada, el piano cambia de ocho a treinta y dos y la linea
//  de tiempo de cuatro a dieciseis compases. Lo dice quien lo sabe, que es la
//  misma regla por la que `Iconos::kLadoMin` y la marca `valor` viajan en el
//  volcado en vez de escribirse en Python.
struct Rejilla
{
    virtual ~Rejilla() = default;
    virtual int celdasAncho() const = 0;   //  columnas que se dibujan
    virtual int celdasAlto()  const = 0;   //  filas que se dibujan
    virtual int canalIzq()    const = 0;   //  lo que se lleva la columna de nombres

    //  Y LO QUE MIDE UNA CELDA, EN PIXELES Y DIBUJADA.
    //
    //  No es `(ancho - canal) / columnas`: la rejilla de pasos dibuja celdas
    //  CUADRADAS y deja lo que sobra sin usar -para eso esta la barra-, asi
    //  que la division da un numero que nadie pinta. El banco medía asi y
    //  sacaba «19.9x18.9 no es cuadrada» con la celda dibujada a 18.9x18.9.
    //  Lo dice quien la dibuja.
    virtual float celdaAnchoPx() const = 0;
    virtual float celdaAltoPx()  const = 0;
};

namespace ZatiColours
{

    //  Real WCAG contrast, not a brightness proxy. Perceived brightness is a
    //  different curve and it disagrees with the standard exactly where it
    //  matters — picking text over mid-tone fragment colours.
    inline float relativeLuminance (juce::Colour c)
    {
        auto ch = [] (float v)
        {
            v /= 255.0f;
            return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f);
        };
        return 0.2126f * ch ((float) c.getRed())
             + 0.7152f * ch ((float) c.getGreen())
             + 0.0722f * ch ((float) c.getBlue());
    }

    inline float contrastRatio (juce::Colour a, juce::Colour b)
    {
        const float la = relativeLuminance (a), lb = relativeLuminance (b);
        return (juce::jmax (la, lb) + 0.05f) / (juce::jmin (la, lb) + 0.05f);
    }

    //  THE INK THAT ACTUALLY READS ON A SURFACE.
    //
    //  Every caller used to write `dark ? inkLight : ink`, which quietly
    //  assumes ink is the dark one - true on PAPEL and false on GRAFITO,
    //  where the body is dark and `ink` IS the pale tone. On that chassis the
    //  test picked near-black for a near-black cap: a control you can see and
    //  cannot read, on every key at once.
    //
    //  The two tokens are ROLES, not values - text on the body, and text on
    //  whatever is the opposite of the body - so the choice has to be made by
    //  measuring, not by assuming. This is the only test that survives a skin.
    inline juce::Colour textOn (juce::Colour surface);

    //  WCAG: AA en letra corriente (y AAA en la grande), y AAA.
    inline constexpr float kAA = 4.5f, kAAA = 7.0f;

    //  The legible one of two candidates against a background.
    inline juce::Colour bestOn (juce::Colour bg, juce::Colour a, juce::Colour b)
    {
        return contrastRatio (a, bg) >= contrastRatio (b, bg) ? a : b;
    }

    inline juce::Colour textOn (juce::Colour surface)
    {
        //  Si ninguna tinta llega a AA -el rojo de grabar-, blanco o negro (accesibilidad#13).
        const auto c = bestOn (surface, ink, inkLight);
        return contrastRatio (c, surface) >= kAA ? c : bestOn (surface, juce::Colours::white, juce::Colours::black);
    }

    //  LA SUPERFICIE SE APARTA DE SU TINTA hasta que el rotulo pasa. Un color que manda la casa -un zati, el rojo de
    //  grabar- no siempre deja sitio para 7 a 1: se corre lo justo hacia el lado contrario y sigue siendo ese color.
    inline juce::Colour aparta (juce::Colour superficie, juce::Colour tinta, float pide = kAAA)
    {
        const auto hacia = contrastRatio (tinta, juce::Colours::black) > contrastRatio (tinta, juce::Colours::white)
                             ? juce::Colours::black : juce::Colours::white;
        for (float k = 0.0f; k < 1.0f; k += 0.02f)
        {
            const auto c = superficie.interpolatedWith (hacia, k);
            if (contrastRatio (tinta, c) >= pide + 0.05f) return c;
        }
        return hacia;
    }
    //  Un zati que lleva un rotulo encima.
    inline juce::Colour conRotulo (juce::Colour c) { return aparta (c, textOn (c)); }

    //  HUNDIR UNA SUPERFICIE. Estructura, no tinta.
    //
    //  La linea de un compas, la retícula de una rejilla, el hueco de una celda
    //  vacia, el bloque de profundidad de una tapa: todo eso se escribia con
    //  ZatiColours::ink y un alfa, y la tinta de una carcasa oscura es CLARA -
    //  asi que en GRAFITO y en LACA cada hueco salia siendo un realce. Una
    //  celda vacia mas clara que la tarjeta no se lee como un hueco, se lee
    //  como una celda encendida a medias, y por eso en LACA no se apreciaba
    //  que paso estaba puesto y cual no.
    //
    //  "Mas oscuro" tampoco vale a secas: el cuerpo de GRAFITO ya esta a 0.015
    //  de luminancia y no le queda recorrido hacia abajo - medido, un hueco
    //  negro sobre el separaba 4 de dE, que es "no se ve". Asi que el hueco se
    //  separa HACIA DONDE HAY SITIO: hacia negro casi siempre, y hacia blanco
    //  cuando la superficie ya es practicamente negra. Medido en dE con los
    //  alfas que usa la rejilla: PAPEL 24, GRAFITO 28, ACERO 24, LACA 9.
    inline juce::Colour recess (juce::Colour surface, float depth)
    {
        const auto target = surface.getPerceivedBrightness() < 0.18f
                              ? juce::Colours::white : juce::Colours::black;
        return target.withAlpha (depth);
    }

    //  ...y el caso corriente: hundir sobre el cuerpo de la maquina, que es la
    //  superficie que hay detras de casi todo lo que dibuja este proyecto.
    inline juce::Colour groove (float alpha) { return recess (chassisTop, alpha); }

    //  LA SUPERFICIE DE UN GRUPO, que NO es una sombra y por eso no puede usar
    //  recess. Una sombra va DEBAJO de un objeto y tiene que ser mas oscura -
    //  el bloque bajo una tarjeta dibujado hacia el blanco es un halo, que es
    //  lo contrario de estar apoyada sobre algo -, asi que recess corta en 0.18
    //  y solo se va hacia arriba cuando el cuerpo ya esta practicamente en
    //  negro y no le queda recorrido hacia abajo. Un panel de grupo va DETRAS
    //  de varios controles y no debajo de ninguno: lo unico que se le pide es
    //  separarse de la tarjeta, asi que se va hacia el lado que tenga mas sitio
    //  y el corte es la MITAD, que no es un numero elegido a ojo.
    //
    //  La diferencia la paga entera LACA, que es la de fabrica: su cuerpo es
    //  oscuro Y CROMATICO -un verde azulado con 0.057 de luminancia- pero
    //  getPerceivedBrightness pesa el verde con 0.691 y le saca 0.26, o sea por
    //  encima del 0.18 de recess, asi que caia del lado del negro y ahi no
    //  queda sitio. Medido en dE contra la tarjeta con el 0.16 que dibuja
    //  pintaPaneles: PAPEL 13.5, GRAFITO 16.5, ACERO 13.5 y LACA **5.3** con la
    //  regla de la sombra, 12.4 con esta. Cinco de dE esta por debajo del 6.0
    //  que este mismo proyecto le exige al hueco de una celda contra su tarjeta
    //  (Tests/skins.py, MIN_WELL): la ficha del secuenciador llevaba sus
    //  paneles dibujados desde hace tandas y en la carcasa de fabrica no
    //  agrupaban nada.
    inline juce::Colour groupOn (juce::Colour surface, float depth)
    {
        //  SIEMPRE HACIA ABAJO, y mas hondo en las oscuras: un panel que aclara se come la tapa que lleva encima (LACA
        //  se quedaba en 1.1 a 1) y a su rotulo, que daba 3.2. Hundido, la tapa sale y el rotulo pasa de 7.
        return juce::Colours::black.withAlpha (surface.getPerceivedBrightness() < 0.5f ? depth * 4.0f : depth);
    }

    //  ...y una MARCA neutra sobre una superficie si es tinta, asi que se mide
    //  contra esa superficie en vez de suponerla. Es textOn con un alfa: clara
    //  sobre un cuerpo oscuro, oscura sobre uno claro, sin que quien la llame
    //  tenga que saber cual de las cuatro carcasas esta puesta.
    inline juce::Colour markOn (juce::Colour surface, float alpha)
    {
        return textOn (surface).withAlpha (alpha);
    }

    // A recessed screw head with a slot.
    inline void drawScrew (juce::Graphics& g, float cx, float cy, float r)
    {
        g.setColour (juce::Colour (0xff0e0f10));
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        juce::ColourGradient grad (juce::Colour (0xff3a3b3e), cx - r, cy - r,
                                   juce::Colour (0xff1a1b1d), cx + r, cy + r, false);
        g.setGradientFill (grad);
        g.fillEllipse (cx - r + 1.0f, cy - r + 1.0f, r * 2.0f - 2.0f, r * 2.0f - 2.0f);
        g.setColour (juce::Colour (0xff09090a));
        g.drawLine (cx - r * 0.5f, cy - r * 0.12f, cx + r * 0.5f, cy + r * 0.12f, 1.1f);
    }
}

class ZatiLookAndFeel : public juce::LookAndFeel_V4
{
public:
    //  How far a cap sits above the solid block it is printed on, and how far
    //  it travels when pressed. Everything that draws a cap or a label on one
    //  reads this, so the press stays a single number.
    static constexpr float kCapLift = 3.0f;

    //  Breathing room on the main face. These are the three numbers that
    //  decide whether the instrument looks like it is sitting on the screen or
    //  bursting out of it, so they are named rather than sprinkled: the margin
    //  to the glass, the gap between the big sections, and the gap between
    //  pads. All of it comes out of the LCD, which absorbs whatever is left.
    static constexpr int kFaceMargin = 14;
    static constexpr int kAir        = 10;
    static constexpr int kPadGap     = 8;

    //  How far a recessed plate is drawn OUTSIDE the grid bolted to it. It is a
    //  painted edge, not a layout box, so nothing was booking it - and the four
    //  bank chips that ride in the seam directly above the pad plate ended up
    //  with eight pixels of air over them and two under, because the plate's
    //  lip had quietly climbed five pixels into their seam. A cap's bottom is
    //  its shadow block (see kCapLift): it ends where the bounds end, so those
    //  two pixels were all there was between the shadow and the plate.
    static constexpr int kPlateLip   = 5;

    //  The vertical margin is NOT the horizontal one.
    //
    //  It used to be kFaceMargin plus another ten on each side - twenty-four
    //  above the wordmark and twenty-four under the status line - and all of
    //  that ON TOP of what the system bars already reserve. The clock and the
    //  gesture pill are the phone's, drawn over our window since targetSdk 35,
    //  and safeArea() already keeps the face clear of them; adding a second
    //  margin behind a margin only pushed the instrument into the middle of
    //  its own screen.
    //
    //  Six is enough to keep the wordmark off the clock. The other eighteen go
    //  where they are worth something: the LCD and the seams between sections.
    static constexpr int kEdgeV      = 6;

    //  The height of every band on the face, in one place. The rule they
    //  follow: what you WATCH and what you NAVIGATE with are as small as they
    //  can be read at, and every pixel that saves goes to what you PLAY with -
    //  the pads, the three knobs and the screen. A module bar as tall as a
    //  transport key is a menu claiming to be an instrument.
    static constexpr int kHeader    = 24;   // the wordmark strip
    static constexpr int kModule    = 26;   // PADS / SEC / SONG / MIX / SET - they open windows
    //  CUARENTA Y NO TREINTA Y SEIS. Son las tres teclas que se pulsan
    //  TOCANDO -cargar, grabar, arrancar- y estaban cuatro pixeles por debajo
    //  del suelo del dedo: 68 incumplimientos en las 476 corridas, mas que
    //  ninguna otra tapa de la cara. Cuatro pixeles de alto salen del aire de
    //  la cara, que es donde tienen que salir.
    static constexpr int kTransport = Metrics::hit;   // LOAD / REC / PLAY - they act
    //  Y LA FILA DE DEBAJO, por lo mismo y seis anos tarde. Cuando se subio
    //  el transporte a cuarenta se dejo esta en 34, que es la misma tapa con
    //  el mismo dedo una fila mas abajo: los seis efectos de la cara salian a
    //  34 px de alto en las SIETE pantallas -de un Fold de 280 a una tableta
    //  de 800x1280- porque no es un reparto que se quede corto, es una
    //  constante que nadie comparo nunca con Metrics::hit. 1512 casos en las
    //  756 corridas, la fila mas incumplida de la app.
    static constexpr int kFxRow     = Metrics::hit;   // the six effects
    static constexpr int kStatus    = 16;   // the line at the foot
    //  Text needs room above and below it or it reads as pinched against
    //  whatever is next to it. This is the padding inside every band that
    //  holds nothing but words: the status line, the section names in the
    //  sheets, the label over a control.
    static constexpr int kTextPad   = 3;
    static constexpr int kCtrlName  = 16;   // ...of which the name above
    static constexpr int kCtrlChip  = 18;   // ...and the readout below. The rest is knob.
    //  EL DIAL, que hasta ahora era «lo que sobre». `kCtrlPlate` valia 86 a
    //  secas y el mando salia de restarle el nombre, la chapa y el hueco que
    //  `getSliderLayout` se lleva: 86 - 16 - 22 - 4 = 44. Escrito asi, cada
    //  vez que uno de esos cuatro se movia el dial encogia en silencio -que es
    //  justo lo que iba a pasar al dar aire al conjunto- y nadie lo veia
    //  porque el numero de arriba no cambiaba. Ahora el dial es el dato y el
    //  plato la suma, que es el orden que dice la verdad.
    static constexpr int kCtrlDial  = 44;   // el circulo que se agarra

    //  Y LOS OTROS DOS NUMEROS DEL TITULO DE UN MANDO, que estaban escritos a
    //  mano en los CUATRO pintores que lo dibujan. `bandAbove (c, alto, hueco,
    //  desborde)` recibia `(kKnobName, 2, 6)` en tres sitios -la curva del EQ,
    //  los nueve mandos de la ficha del pad y los de la cara- y `(kKnobName, 3,
    //  6)` en el cuarto, que es MODO. Un pixel de diferencia que nadie decidio:
    //  es el del dia que se escribio ese pintor. Aqui valen lo mismo los
    //  cuatro, que es la peticion «que en todo lugar el tema de diseno sea el
    //  mismo».
    //
    //  El DESBORDE existe porque el rotulo es mas ancho que su mando -«GANANCIA»
    //  pide mas que el dial- y sin el se truncaba; no es aire, es sitio para la
    //  palabra, y por eso no sale de la escala de espaciado.
    //
    //  Y EL HUECO, CUATRO, no dos. «Todo el conjunto» aprieta, dicho mirando la ficha del
    //  pad: medido en 412x915 el rotulo quedaba a 2 px de su dial, el dial a 4
    //  de su chapa y la chapa a 6 del rotulo de la fila de abajo. Tres huecos
    //  de un digito para tres cosas distintas: lo que se lee no es un mando
    //  con su nombre y su numero, es un bloque. El nombre se separa lo que
    //  dice la escala -`xs`- y no lo que cupo.
    static constexpr int kKnobNameGap   = Metrics::xs;
    static constexpr int kKnobNameBleed = 6;
    //  Y EL HUECO DE ABAJO, que era `halfGap` escrito dentro de
    //  `getSliderLayout` y CERO en la fila de la cara -alli los tres mandos
    //  llevan NoTextBox y la celda se parte a mano, asi que el dial acababa
    //  donde empezaba la chapa-. Un mismo conjunto con dos huecos distintos
    //  segun quien lo maquetase. Ocho, que es `sm`, y en los dos sitios.
    static constexpr int kKnobChipGap   = Metrics::sm;
    //  EL PLATO ES LA SUMA DE LO QUE LLEVA, no un numero redondo del que se
    //  resta. 16 + 4 + 44 + 8 + 22 = 94, ocho mas que los 86 de antes, y esos
    //  ocho son exactamente el aire que se ha dado: si manana el dial cambia o
    //  la chapa engorda, el plato lo sabe.
    static constexpr int kCtrlPlate = kCtrlName + kKnobNameGap + kCtrlDial
                                    + kKnobChipGap + Metrics::readout;

    //  Y LOS MISMOS TRES NUMEROS PARA LA FICHA DEL PAD, que los tenia escritos
    //  a mano - 86 en tres sitios, 16 en cuatro, 34 en dos y 64 en uno. La
    //  regla de la casa es que un numero de maquetado vive aqui o en Metrics,
    //  y no por pulcritud: la fila de mandos de la cara y la de la ficha son
    //  LA MISMA proporcion - nombre, dial, numero - y con el numero repetido
    //  en cinco sitios se separaron sin que nadie lo decidiera.
    //  LO QUE UN ROTULO NO ESCRIBE DE SU PROPIO ANCHO, y lo que la base le
    //  guarda a la pista de un deslizador. Los dos son ajenos -uno es el
    //  borde por defecto de una `juce::Label`, {1, 5, 1, 5}, que `drawLabel`
    //  resta antes de escribir; el otro es el recorte mudo de
    //  `LookAndFeel_V2::getSliderLayout`, que corta la caja de texto a
    //  `ancho - 30` sin avisar- y los dos hay que contarlos donde se REPARTE
    //  un renglon entre dos deslizadores.
    //
    //  Sin ellos la cuenta sale por el filo y se descubre en el idioma mas
    //  ancho: en 280x653/ar el renglon PATRON|LARGO da 209 px, a mitades
    //  cada uno se lleva 104, la caja de LARGO sale de 71 -no de los 88 que
    //  pidio- y «مازورة واحدة» pide 75.3 sobre 61 utiles. Cuatro corridas
    //  de SQUEEZE por dos numeros que nadie habia escrito.
    static constexpr int kRotuloMargen = 10;
    static constexpr int kPistaMin     = 30;

    static constexpr int kKnobRow   = kCtrlPlate;   // mando + nombre + numero
    static constexpr int kKnobName  = kCtrlName;    // ...de los cuales el nombre
    //  CUARENTA, no 34. Una regla de recorte es un deslizador horizontal de
    //  ancho completo y 34 px de alto: cuatro por debajo del dedo minimo, y
    //  el banco las cazo las cuatro -START, END, SUAVE IN y SUAVE OUT- con el
    //  telefono girado. Un control que se ajusta ARRASTRANDO es el que menos
    //  puede permitirse ser fino: fallar el agarre no es fallar un toque, es
    //  mover otra cosa.
    static constexpr int kTrimRow   = 40;   // una regla de recorte, START o END
    static constexpr int kTrimLabel = 64;   // la columna donde va su nombre

    ZatiLookAndFeel()
    {
        // Value readouts as little dark LCD chips (guaranteed contrast on a white face).
        setColour (juce::Slider::textBoxTextColourId, ZatiColours::lcdFg);
        setColour (juce::Slider::textBoxBackgroundColourId, ZatiColours::screenBg);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::trackColourId, ZatiColours::amber);
        //  A scroll bar is furniture, not an accent: JUCE's default is a
        //  saturated blue that belongs to no palette this app has.
        setColour (juce::ScrollBar::thumbColourId,      ZatiColours::ink.withAlpha (0.35f));
        setColour (juce::ScrollBar::trackColourId,      juce::Colours::transparentBlack);
        setColour (juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::backgroundColourId, pistaSlider());
        setColour (juce::Slider::thumbColourId, ZatiColours::amber);
        setColour (juce::Label::textColourId, ZatiColours::ink.withAlpha (0.9f));
        setColour (juce::TextButton::textColourOffId, ZatiColours::ink.withAlpha (0.92f));
        setColour (juce::TextButton::textColourOnId, ZatiColours::ink);
        applyBrowserColours();
    }

    // The in-app sample browser reads these; re-applied on every skin change.
    //  La pista mas suave que da 3:1 contra la tarjeta y la tecla (visual#1).
    static juce::Colour pistaSlider()
    {
        juce::Colour mejor = ZatiColours::chassisTop;
        float m = 0.0f;
        for (float d = 0.30f; d <= 1.001f; d += 0.05f)
            for (auto t : { juce::Colours::black, juce::Colours::white })
            {
                const auto c = ZatiColours::chassisTop.overlaidWith (t.withAlpha (d));
                const float peor = juce::jmin (ZatiColours::contrastRatio (c, ZatiColours::chassisTop), ZatiColours::contrastRatio (c, ZatiColours::key));
                if (peor >= 3.0f) return c;
                if (peor > m) { m = peor; mejor = c; }
            }
        return mejor;
    }

    void applyBrowserColours()
    {
        setColour (juce::Slider::backgroundColourId, pistaSlider());
        setColour (juce::FileBrowserComponent::currentPathBoxBackgroundColourId, ZatiColours::key);
        setColour (juce::FileBrowserComponent::currentPathBoxTextColourId,       ZatiColours::ink);
        setColour (juce::FileBrowserComponent::currentPathBoxArrowColourId,      ZatiColours::ink);
        setColour (juce::FileBrowserComponent::filenameBoxBackgroundColourId,    ZatiColours::screenBg);
        setColour (juce::FileBrowserComponent::filenameBoxTextColourId,          ZatiColours::lcdFg);
        setColour (juce::DirectoryContentsDisplayComponent::highlightColourId,       ZatiColours::accent);
        setColour (juce::DirectoryContentsDisplayComponent::textColourId,            ZatiColours::ink);
        setColour (juce::DirectoryContentsDisplayComponent::highlightedTextColourId,
                   ZatiColours::accent.getPerceivedBrightness() < 0.5f ? ZatiColours::inkLight : ZatiColours::ink);
        setColour (juce::ListBox::backgroundColourId, ZatiColours::chassisTop);
        setColour (juce::ListBox::outlineColourId,    ZatiColours::panelLo);
        setColour (juce::ComboBox::backgroundColourId, ZatiColours::key);
        setColour (juce::ComboBox::textColourId,       ZatiColours::ink);
        setColour (juce::ComboBox::arrowColourId,      ZatiColours::ink);
        setColour (juce::ComboBox::outlineColourId,    ZatiColours::panelLo);
        setColour (juce::TextEditor::backgroundColourId,     ZatiColours::screenBg);   // visual#2
        setColour (juce::TextEditor::textColourId,           ZatiColours::lcdFg);
        setColour (juce::TextEditor::outlineColourId,        ZatiColours::ink.withAlpha (0.35f));
        setColour (juce::TextEditor::focusedOutlineColourId, ZatiColours::ink);
        setColour (juce::TextEditor::highlightColourId,      ZatiColours::accent.withAlpha (0.35f));
    }

    //  La flecha de subir con la tinta de la carcasa, no el negro al 40 de V2 (visual#2).
    juce::Button* createFileBrowserGoUpButton() override
    {
        auto* b = new juce::DrawableButton ("up", juce::DrawableButton::ImageOnButtonBackground);
        juce::Path flecha;
        flecha.addArrow ({ 50.0f, 100.0f, 50.0f, 0.0f }, 40.0f, 100.0f, 50.0f);
        juce::DrawablePath dibujo;
        dibujo.setFill (ZatiColours::ink);
        dibujo.setPath (flecha);
        b->setImages (&dibujo);
        b->setColour (juce::TextButton::buttonColourId,   ZatiColours::key);
        b->setColour (juce::TextButton::buttonOnColourId, ZatiColours::key);
        return b;
    }

    //  EL NAVEGADOR EN DEDOS Y A TODO EL ANCHO. La maqueta de JUCE es de raton:
    //  la ruta y la tecla de subir median 22 px de alto -la mitad de lo que
    //  pide un dedo, en lo primero que se toca para cambiar de carpeta- y todo
    //  iba metido veinte pixeles hacia dentro, sin casar con las tapas de abajo.
    //  Y la caja del nombre no se ensena: era de solo lectura y repetia la fila
    //  que ya esta marcada en la lista (auditoria 2026-10, ux-flujos#13).
    void layoutFileBrowserComponent (juce::FileBrowserComponent& browser,
                                     juce::DirectoryContentsDisplayComponent* lista,
                                     juce::FilePreviewComponent*,
                                     juce::ComboBox* ruta, juce::TextEditor* nombre,
                                     juce::Button* subir) override
    {
        auto b = browser.getLocalBounds();

        auto arriba = b.removeFromTop (Metrics::hit);
        if (subir != nullptr) subir->setBounds (Lang::takeEnd (arriba, Metrics::hit + Metrics::gap));
        Lang::takeEnd (arriba, Metrics::gap);
        if (ruta != nullptr) ruta->setBounds (arriba);
        b.removeFromTop (Metrics::xs);

        if (nombre != nullptr) nombre->setVisible (false);
        if (auto* l = dynamic_cast<juce::Component*> (lista)) l->setBounds (b);
    }

    // ---- Browser row: flat, mono type, a coloured tick for directories.
    void drawFileBrowserRow (juce::Graphics& g, int w, int h,
                             const juce::File&, const juce::String& filename,
                             juce::Image* /*icon*/, const juce::String& fileSizeDescription,
                             const juce::String& /*fileTimeDescription*/,
                             bool isDirectory, bool isItemSelected,
                             int itemIndex, juce::DirectoryContentsDisplayComponent&) override
    {
        auto r = juce::Rectangle<int> (0, 0, w, h);

        if (isItemSelected)
        {
            g.setColour (ZatiColours::accent);
            g.fillRect (r);
        }
        else if (itemIndex % 2)
        {
            g.setColour (ZatiColours::ink.withAlpha (0.035f));
            g.fillRect (r);
        }

        const bool onAccent = isItemSelected;
        const juce::Colour fg = onAccent
            ? (ZatiColours::accent.getPerceivedBrightness() < 0.5f ? ZatiColours::inkLight : ZatiColours::ink)
            : ZatiColours::ink;

        // Kind marker: a filled square for folders, a hollow one for files.
        auto mark = r.removeFromLeft (h).reduced ((h - 9) / 2);
        g.setColour (isDirectory ? (onAccent ? fg : ZatiColours::accent) : fg.withAlpha (0.45f));
        if (isDirectory) g.fillRect (mark);
        else             g.drawRect (mark, Metrics::filo);

        // Size on the right for files (folders have none).
        auto sizeArea = r.removeFromRight (72);
        if (! isDirectory && fileSizeDescription.isNotEmpty())
        {
            g.setColour (fg.withAlpha (0.55f));
            g.setFont (ZatiColours::monoFont (Metrics::fMeta));
            g.drawText (fileSizeDescription, sizeArea.reduced (kEdgeV, 0), juce::Justification::centredRight);
        }

        g.setColour (fg);
        g.setFont (ZatiColours::monoFont (Metrics::fValue, isDirectory).withExtraKerningFactor (0.02f));
        g.drawFittedText (filename, r.reduced (kEdgeV, 0), juce::Justification::centredLeft, 1, 0.9f);
    }

    //  EL BLOQUE DEL PAN DE LA MESA: la L, su aire, el dial, su aire y la R,
    //  medidos por la TINTA de cada letra -el camino de su glifo- y no por la
    //  caja de la fuente. Lo usan el ramal "pan" de drawRotarySlider para
    //  pintar y `anchoCeldaPan` para pedir la celda: UNA cuenta, o el hueco
    //  que la maqueta deja no seria el que se ve.
    struct BloquePan
    {
        juce::Path pL, pR;
        juce::Rectangle<float> tL, tR;
        float R = 0.0f;
        int   aire = 0, wL = 0, wR = 0, ancho = 0;
    };

    static BloquePan bloquePan()
    {
        BloquePan b;
        //  El dial mide lo que la banda del fader y el aire hasta cada letra
        //  lo que su linea pinta: dos pixeles.
        b.R    = (float) Metrics::grosorFader * 0.5f;
        b.aire = 2;
        const auto fuente = ZatiColours::monoFont ((float) Metrics::fMeta, true);
        { juce::GlyphArrangement ga; ga.addLineOfText (fuente, "L", 0.0f, 0.0f); ga.createPath (b.pL); }
        { juce::GlyphArrangement ga; ga.addLineOfText (fuente, "R", 0.0f, 0.0f); ga.createPath (b.pR); }
        b.tL = b.pL.getBounds();
        b.tR = b.pR.getBounds();
        //  EN PIXELES ENTEROS, que lo que se mide son pixeles. Cada letra se
        //  lleva su tinta redondeada hacia arriba y se pega al aire por el
        //  lado del dial: con el bloque centrado a medias -su ancho de 33 y
        //  pico en una celda de 34- la L quedaba a dos pixeles del circulo y
        //  la R a uno, porque el pixel que la R empezaba a medias ya es tinta
        //  (medido en 393x851 antes de esto: 2 y 1).
        //  Menos de un cuarto de pixel no se ve, y reservarlo era un hueco de cinco entre cuatro de cuatro.
        b.wL    = (int) std::ceil (b.tL.getWidth() - 0.25f);
        b.wR    = (int) std::ceil (b.tR.getWidth() - 0.25f);
        b.ancho = b.wL + b.aire + (int) (b.R * 2.0f) + b.aire + b.wR;
        return b;
    }

    //  LA CELDA DEL PAN MIDE LO QUE SU TINTA: ni un pixel de aire propio. Fue
    //  un dedo y su aire -44- con el dial de 20 centrado dentro, o sea doce
    //  pixeles de hueco a cada lado del dial que se sumaban al aire de la
    //  fila; del telefono: «la distancia que quiero que guarden es la que hay
    //  entre los botones M y S». Ese aire lo pone ahora la maqueta, con el
    //  mismo `halfGap` para todos los huecos de la fila. Lo que se toca no
    //  cambia: el knob se gira arrastrando desde cualquier punto de su celda,
    //  como los mandos de EL PAD.
    static int anchoCeldaPan()
    {
        return bloquePan().ancho;
    }

    //  EL SWITCH DE LA MESA: una ranura del grosor de la banda del fader -lo
    //  mismo que mide el dial del pan, que la fila se lee por una sola
    //  proporcion- y dentro una paleta que corre `kSwitchRecorrido` de un
    //  lado al otro: apagado a la izquierda, encendido a la derecha. Ver el
    //  ramal "switch" de drawButtonBackground. Las tres cuentas estan aqui
    //  porque las piden tres sitios: el dibujo, `reparteTapa` -donde cae el
    //  rotulo, que es lo que el banco mide- y `aireDeBoton`, el aire que la
    //  ranura deja en su celda para la regla PEGADO.
    static constexpr int kSwitchAlto      = Metrics::grosorFader;
    static constexpr int kSwitchRecorrido = Metrics::md;
    static constexpr int kSwitchAire      = Metrics::aireTapa;   // de la ranura a la paleta

    //  La ranura empieza en un pixel entero, como la banda del fader: en una
    //  celda de alto impar, centrada a medias se pintaria en 21 filas.
    static juce::Rectangle<float> ranuraDeSwitch (juce::Rectangle<float> celda)
    {
        const float alto = juce::jmin (celda.getHeight(), (float) kSwitchAlto);
        return { celda.getX(), std::floor (celda.getY() + (celda.getHeight() - alto) * 0.5f),
                 celda.getWidth(), alto };
    }

    //  La paleta mide la celda menos el recorrido y el aire: en la celda de
    //  32 -el suelo de la escalera de la mesa- son 16, y «ST» con la letra
    //  de la tapa mas baja de la casa pide 13. Nunca mas estrecha que alta.
    static juce::Rectangle<int> paletaDeSwitch (juce::Rectangle<int> celda, bool encendido)
    {
        auto      ranura = ranuraDeSwitch (celda.toFloat()).getSmallestIntegerContainer().reduced (kSwitchAire);
        const int ancho  = juce::jmax (ranura.getHeight(), ranura.getWidth() - kSwitchRecorrido);
        return encendido ? ranura.removeFromRight (ancho) : ranura.removeFromLeft (ancho);
    }

    //  Y CUANTO AIRE DEJA UNA TAPA EN SU CELDA, segun lo que sea: una tapa
    //  corriente deja el de `capaDe` (ver aireTapaVertical) y un switch, lo
    //  que su ranura no ocupa.
    static int aireDeBoton (const juce::Button& b)
    {
        if ((bool) b.getProperties().getWithDefault ("switch", false))
            return juce::jmax (0, (b.getHeight() - kSwitchAlto) / 2);
        return aireTapaVertical (b.getHeight());
    }

    // ---- Flat dark knob: plain rim, subtle body shade, white needle, blue tip dot.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float pos, float startAng, float endAng,
                           juce::Slider& s) override
    {
        //  EL PAN DE LA MESA ES UN KNOB, con la L a la izquierda y la R a la
        //  derecha. Era un deslizador horizontal con el pomo redondo de JUCE
        //  y, con los doce pixeles que `getSliderLayout` le quitaba por cada
        //  lado, un recorrido de DIECINUEVE en una celda de 43: un punto que
        //  apenas se movia sobre una raya. Del telefono, con la foto: «eso no
        //  es un knob, es como un joystick; yo quiero un knob: a la izquierda
        //  la L y a la derecha la R. Es sencillo».
        //
        //  Es sencillo: un dial hueco como los demas mandos de la casa, con
        //  su aguja y su punta, una marca arriba -el centro, donde descansa-
        //  y las dos letras debajo, la L bajo el lado izquierdo y la R bajo
        //  el derecho. Sin la corona de once marcas del mando grande: en 40
        //  px no se leen, y un pan no se lee por marcas sino contra el
        //  centro. La celda no crece porque el dial es redondo: ver
        //  MainComponent_Layout.cpp, la celda del pan.
        //
        //  Y EL DIAL MIDE LO QUE LA BANDA DEL FADER, `grosorFader` (20). Fue
        //  de 28 -lo que cabia en la celda menos cinco por lado- y del
        //  telefono, con la foto: «muy grande el knob, no? como que no pega
        //  las proporciones». La proporcion de la fila la pone la barra de al
        //  lado: el knob tan grueso como ella, con el aro de 1.6 pintado por
        //  DENTRO del radio, que lo que se mide es lo que se pinta
        //  (canales.py, la regla trece: el dial no es mas grueso que la
        //  banda).
        //
        //  Y LAS LETRAS SON DEL KNOB, no de la celda. Estuvieron en las
        //  esquinas de abajo de la celda, a seis pixeles del circulo y a seis
        //  de sus bordes, y del telefono: «no esta centrado el texto LR o el
        //  knob», «no hay necesidad de tanto hueco: donde termina el circulo
        //  podria ser la linea de arriba de la L y la R»; y con las letras
        //  pegadas al circulo: «asi me gusta, pero un pelin: el grosor que
        //  tiene la linea del circulo, eso quiero que sea de aire». Entre el
        //  circulo y cada letra hay tanto aire como grosor tiene la linea
        //  del circulo -dos pixeles pintados-, y todo por la TINTA de cada
        //  letra, el camino de su glifo, y no por la caja de la fuente: la
        //  caja lleva aire alrededor y centrarla no centra la letra, que la L
        //  carga a la izquierda (canales.py, la regla catorce).
        //
        //  Y VAN A LOS LADOS, la L a la izquierda del dial y la R a la
        //  derecha, que es lo que el telefono dijo la primera vez -«a la
        //  izquierda la L y a la derecha la R»- y lo unico que la fila deja:
        //  con las dieciseis filas dentro de la ficha, la fila del movil mide
        //  32 (ver la mesa en MainComponent_Layout.cpp), y debajo de un dial
        //  de 20 con sus dos de aire no quedan los diez de una letra. El
        //  bloque -L, aire, dial, aire, R- se centra en la celda a lo ancho,
        //  el dial a lo alto, y la tinta de cada letra a la altura del centro
        //  del dial. Y LA CELDA MIDE LO QUE EL BLOQUE: `anchoCeldaPan` lo
        //  cuenta con la misma fuente y los mismos glifos -`bloquePan`, una
        //  sola cuenta-, que es lo que deja el hueco entre el fader y el pan
        //  en los mismos cuatro pixeles que hay entre M y S (canales.py, la
        //  regla dieciseis).
        if ((bool) s.getProperties().getWithDefault ("pan", false))
        {
            const auto  celda = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const auto  bl    = bloquePan();
            const float R     = bl.R;
            const float ang   = startAng + pos * (endAng - startAng);

            //  El aro: 1.6 a caballo del radio R - 1, que pintado son dos
            //  pixeles -el de fuera y el de dentro, con el suavizado-; y esos
            //  dos pixeles son el aire hasta las letras.
            const float grosorAro = 1.6f;

            //  Todo en pixeles enteros -ver bloquePan-: la celda mide lo que el
            //  bloque, asi que x0 es su borde; el centro del dial cae en un
            //  pixel entero para que el dial de 20 ocupe 20 columnas y 20
            //  filas, y cada letra acaba o empieza justo donde su aire.
            const float x0   = (float) ((int) celda.getX() + juce::jmax (0, ((int) celda.getWidth() - bl.ancho) / 2));
            const float cx   = x0 + (float) (bl.wL + bl.aire) + R;
            const float cy   = std::floor (celda.getCentreY());
            const auto  dial = juce::Rectangle<float> (cx - R, cy - R, R * 2.0f, R * 2.0f).reduced (1.0f);

            g.setColour (ZatiColours::panel);
            g.fillEllipse (dial);
            g.setColour (ZatiColours::ink.withAlpha (0.85f));
            g.drawEllipse (dial, grosorAro);

            //  La marca del centro, del borde hacia dentro.
            g.setColour (ZatiColours::ink.withAlpha (0.75f));
            g.fillRect (cx - 1.0f, cy - R + 1.0f, 2.0f, 3.0f);

            //  La L a la izquierda del dial y la R a la derecha, cada una a
            //  `aire` del circulo y con su tinta centrada en el centro del dial.
            g.setColour (ZatiColours::inkDim);
            g.fillPath (bl.pL, juce::AffineTransform::translation ((x0 + (float) bl.wL) - bl.tL.getRight(),
                                                                   cy - bl.tL.getCentreY()));
            g.fillPath (bl.pR, juce::AffineTransform::translation ((cx + R + (float) bl.aire) - bl.tR.getX(),
                                                                   cy - bl.tR.getCentreY()));

            juce::Path aguja;
            aguja.addRectangle (-1.0f, -R + 2.0f, 2.0f, R - 2.0f);
            aguja.applyTransform (juce::AffineTransform::rotation (ang).translated (cx, cy));
            g.setColour (ZatiColours::ink);
            g.fillPath (aguja);
            const auto punta = juce::Point<float> (0.0f, -R + 4.0f)
                                 .transformedBy (juce::AffineTransform::rotation (ang).translated (cx, cy));
            g.setColour (s.isColourSpecified (juce::Slider::rotarySliderFillColourId)
                           ? s.findColour (juce::Slider::rotarySliderFillColourId) : ZatiColours::amber);
            g.fillEllipse (punta.x - 2.5f, punta.y - 2.5f, 5.0f, 5.0f);
            return;
        }

        auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r  = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float ang = startAng + pos * (endAng - startAng);

        //  A knob drawn rather than shaded: a ring, a dial ruled with ticks,
        //  and a straight pointer. The old one was a dark radial gradient with
        //  a needle on it - a photograph of a knob. This is the drawing of
        //  one, which is what the rest of the instrument now looks like, and
        //  it also says more: the ticks give the eye something to read the
        //  position against instead of the needle alone.
        const float br = r - 2.0f;

        //  mesa#aro: el knob de envio lleva un aro en vez de marcas: hueco de fondo y lleno hasta donde manda.
        const bool aro = (bool) s.getProperties().getWithDefault ("aro", false);
        if (aro)
        {
            const float ra = r - 2.0f;
            juce::Path fondo, lleno;
            fondo.addCentredArc (cx, cy, ra, ra, 0.0f, startAng, endAng, true);
            g.setColour (ZatiColours::groove (0.42f));
            g.strokePath (fondo, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (pos > 0.0f)
            {
                lleno.addCentredArc (cx, cy, ra, ra, 0.0f, startAng, ang, true);
                g.setColour (s.isColourSpecified (juce::Slider::rotarySliderOutlineColourId)
                               ? s.findColour (juce::Slider::rotarySliderOutlineColourId) : ZatiColours::amber);
                g.strokePath (lleno, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
        constexpr int kTicks = 11;
        for (int i = 0; i < (aro ? 0 : kTicks); ++i)
        {
            const float t  = (float) i / (float) (kTicks - 1);
            const float a  = startAng + t * (endAng - startAng);
            const bool  key = (i == 0 || i == kTicks - 1 || i == kTicks / 2);
            const float len = key ? 5.0f : 3.0f;

            const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
            const auto p1  = juce::Point<float> (cx, cy) + dir * r;
            const auto p2  = juce::Point<float> (cx, cy) + dir * (r - len);

            g.setColour (ZatiColours::ink.withAlpha (key ? 0.75f : 0.35f));
            g.drawLine ({ p1, p2 }, key ? 1.4f : 1.0f);
        }

        //  The dial face: hollow, so the chassis shows through and the knob
        //  stops being a dark blob in a light panel.
        const float dial = br - 6.0f;
        g.setColour (ZatiColours::panel);
        g.fillEllipse (cx - dial, cy - dial, dial * 2.0f, dial * 2.0f);
        g.setColour (ZatiColours::ink.withAlpha (0.85f));
        g.drawEllipse (cx - dial, cy - dial, dial * 2.0f, dial * 2.0f, 1.6f);

        // Pointer: a ruled line from the centre out to the rim.
        juce::Path p;
        p.addRectangle (-1.0f, -dial, 2.0f, dial);
        p.applyTransform (juce::AffineTransform::rotation (ang).translated (cx, cy));
        g.setColour (ZatiColours::ink);
        g.fillPath (p);

        auto tip = juce::Point<float> (0.0f, -dial + 1.0f)
                     .transformedBy (juce::AffineTransform::rotation (ang).translated (cx, cy));
        // The look-and-feel owns the SHAPE; the pointer colour is injected by
        // the component via rotarySliderFillColourId. That split is what stops
        // a new skin from ever being able to break the zati colour system.
        const auto tipCol = s.isColourSpecified (juce::Slider::rotarySliderFillColourId)
                              ? s.findColour (juce::Slider::rotarySliderFillColourId)
                              : ZatiColours::amber;
        g.setColour (tipCol);
        g.fillEllipse (tip.x - 3.0f, tip.y - 3.0f, 6.0f, 6.0f);
    }

    //  The +/- caps JUCE builds for an IncDecButtons slider are plain
    //  TextButtons wearing whatever the base look-and-feel last set, which
    //  here came out as a dark slate cap with dark text on it - a control you
    //  can see and cannot read. They sit against a value chip, so they take
    //  the chip's palette and read as one unit with it.
    //  THE GAP BETWEEN A NUMBER AND WHAT CHANGES IT.
    //
    //  JUCE lays the text box flush against the rest of the slider: on a
    //  stepper the readout's edge IS the minus key's edge, and the pair reads
    //  as one wide button with a digit printed on its left half rather than as
    //  a value and the keys that move it. On a linear slider the number sits
    //  hard against the end of its own track.
    //
    //  Same fix for both: take the box out of the slider's bounds, then take
    //  `Metrics::gap` more off the side that faces it. The box keeps the width
    //  the caller asked for - that width is what sizes a stepper's keys, so
    //  shrinking it here would undo the "one size per job" work - and the gap
    //  comes out of the track or the keys, which have it to spare.
    //  EL FADER DE LA MESA PINTA SU CELDA ENTERA, no 68 de sus 92 px.
    //
    //  `LookAndFeel_V4::getSliderLayout` mete la pista `getSliderThumbRadius`
    //  por cada lado -doce, el radio del pomo redondo de JUCE, que aqui no
    //  existe- y `Slider::resized` recorta el recorrido otro tanto. Con la
    //  barra pintada sobre esos limites, en una celda de 92 la barra media 68
    //  y a cada lado quedaban doce pixeles de nada: del telefono, con la foto,
    //  «demasiado hueco entre el titulo del pad y el fader, y entre el fader
    //  y el pan». El pomo de la barra es una linea de dos pixeles, asi que su
    //  radio es UNO: la barra ocupa la celda y la linea no se sale de ella.
    //  Tests/canales.py, regla del fader: lo pintado contra los bordes.
    int getSliderThumbRadius (juce::Slider& s) override
    {
        if ((bool) s.getProperties().getWithDefault ("fader", false)) return 1;
        return juce::LookAndFeel_V4::getSliderThumbRadius (s);
    }

    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        auto layout = juce::LookAndFeel_V4::getSliderLayout (s);

        if ((bool) s.getProperties().getWithDefault ("fader", false))
        {
            layout.sliderBounds = s.getLocalBounds();
            return layout;
        }

        if (s.getTextBoxPosition() == juce::Slider::NoTextBox || s.isBar())
            return layout;

        switch (s.getTextBoxPosition())
        {
            case juce::Slider::TextBoxLeft:   layout.sliderBounds.removeFromLeft   (Metrics::gap); break;
            case juce::Slider::TextBoxRight:  layout.sliderBounds.removeFromRight  (Metrics::gap); break;
            case juce::Slider::TextBoxAbove:  layout.sliderBounds.removeFromTop    (Metrics::halfGap); break;
            case juce::Slider::TextBoxBelow:  layout.sliderBounds.removeFromBottom (kKnobChipGap); break;
            case juce::Slider::NoTextBox:
            default: break;
        }

        return layout;
    }

    //  LA BARRA LATERAL DE UNA LISTA QUE SE DESPLAZA ARRASTRANDO.
    //
    //  En un movil nadie agarra la barra: la lista se mueve con el dedo encima
    //  de las filas y la barra solo DICE donde se esta. Asi que es un indicio
    //  y no un mando: una ranura tenue y un pulgar de tinta, sin flechas, del
    //  grosor que le pida el Viewport -el manual y las fichas que se
    //  desplazan-. La de JUCE pintaba un pulgar gris con borde. La MESA ya no
    //  pasa por aqui: su barra es `BarraVista`, la de la casa, que se agarra
    //  -del telefono: «deberia ser hecha en la app, como alguna barra mas que
    //  aparece por ahi»-.
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int w, int h,
                        bool vertical, int thumbStart, int thumbSize,
                        bool /*mouseOver*/, bool /*mouseDown*/) override
    {
        juce::ignoreUnused (bar);
        const auto pista = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float rad = juce::jmin (pista.getWidth(), pista.getHeight()) * 0.5f;
        g.setColour (ZatiColours::groove (0.30f));
        g.fillRoundedRectangle (pista, rad);
        if (thumbSize <= 0) return;
        const auto pulgar = vertical ? pista.withY ((float) thumbStart).withHeight ((float) thumbSize)
                                     : pista.withX ((float) thumbStart).withWidth ((float) thumbSize);
        g.setColour (ZatiColours::inkDim.withAlpha (0.85f));
        g.fillRoundedRectangle (pulgar, rad);
    }

    //  A pan control is not a level: its rest position is the middle, not the
    //  left end, so a bar that fills from the left says the wrong thing about
    //  every value it shows. Sliders marked "pan" fill OUT FROM CENTRE and
    //  keep a centre mark drawn over the track, so how far off-centre a
    //  channel sits is readable without a number next to it.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        //  EL FADER DE LA MESA ES UNA BARRA A TODA LA FILA, CON SU CIFRA DENTRO.
        //
        //  Era el carril de JUCE: cuatro pixeles de pista y un pomo redondo de
        //  once en una celda de cuarenta y dos de alto, y la cifra en una
        //  casilla aparte de 46 px que la maqueta tiraba en cuanto la fila
        //  apretaba —en un movil de 412 la pagina de PADS no ensenaba NINGUN
        //  decibelio. Llego del telefono tal cual: «el fader tampoco es muy
        //  especifico con los decibelios que tocas, ni tactil». Las dos cosas
        //  son la misma: la celda ya medía 42 px de dedo, pero lo que se VEIA
        //  tocable eran cuatro, y lo que se leia era nada.
        //
        //  La barra se pinta del alto entero de la celda —lo que se toca es lo
        //  que se ve—, se llena de la izquierda al valor con el color del zati,
        //  y la cifra va DENTRO, a la derecha, en el mono de la casa: no cuesta
        //  ni un pixel de recorrido y no hay casilla que tirar. El color de la
        //  letra lo decide `bestOn` contra lo que tenga debajo, que a -60 es la
        //  ranura vacia y a +6 es el relleno.
        if ((bool) s.getProperties().getWithDefault ("fader", false))
        {
            //  La barra, centrada en la celda y de `grosorFader`: lo que se
            //  toca sigue siendo la celda entera -el Slider no cambia de
            //  limites- y lo que se ve es una barra fina con la cifra dentro.
            //  Del telefono, tras verla a toda la fila: «las barras mas finas
            //  no?». En una celda mas baja que el grosor, la celda manda.
            //  Y EMPIEZA EN UN PIXEL ENTERO: en una celda de alto impar -31 en
            //  400x900, desde que las dieciseis filas entran en la ficha- el
            //  centro cae a medio pixel y la banda de 20 se pintaba en 21
            //  filas, con los dos bordes a medias (medido: banda 21).
            const float grosor = (float) juce::jmin (h, Metrics::grosorFader);
            const auto  cell   = juce::Rectangle<float> ((float) x, std::floor ((float) y + ((float) h - grosor) * 0.5f),
                                                         (float) w, grosor);
            const float rad = Metrics::radioChip;
            //  EL RELLENO A MEDIA OPACIDAD Y LA AGUJA ENCIMA. Del telefono:
            //  «que se vea el relleno menos, con menos opacidad y que se vea
            //  constante el vumetro en cada canal, como pega». El relleno dice
            //  donde esta puesto el fader y la aguja lo que el pad pone de
            //  verdad, en el mismo color y por la misma escala -ver
            //  MainComponent::mideMesa-, asi que una aguja que llega al pomo
            //  es un pad que pega a lo que el fader marca. Dos opacidades
            //  para que se lean como dos cosas: la aguja, mas fina y mas
            //  densa, se ve sobre el relleno y sobre la ranura vacia.
            const auto color   = s.findColour (juce::Slider::trackColourId);
            const auto relleno = color.withAlpha (0.38f);
            const auto aguja   = color.withAlpha (0.90f);
            const auto ranura  = ZatiColours::groove (0.55f);
            const float pos = juce::jlimit (cell.getX(), cell.getRight(), sliderPos);
            const int agujaPx = (int) s.getProperties().getWithDefault ("aguja", 0);

            g.setColour (ranura);
            g.fillRoundedRectangle (cell, rad);
            if (pos > cell.getX() + 1.0f)
            {
                g.setColour (relleno);
                g.fillRoundedRectangle (cell.withRight (pos), rad);
            }
            if (agujaPx > 1)
            {
                const auto banda = cell.withSizeKeepingCentre (cell.getWidth(), (float) Metrics::grosorAguja);
                g.setColour (aguja);
                g.fillRoundedRectangle (banda.withRight (juce::jmin (cell.getRight(),
                                                                     (float) x + (float) agujaPx)),
                                        rad * 0.5f);
            }
            //  El borde del valor, una linea de tinta: es el pomo, y con la
            //  barra llena hasta el es lo unico que hace falta para verlo.
            g.setColour (ZatiColours::ink);
            g.fillRect (pos - 1.0f, cell.getY(), 2.0f, cell.getHeight());
            g.setColour (ZatiColours::ink.withAlpha (0.25f));
            g.drawRoundedRectangle (cell.reduced (0.5f), rad, Metrics::filo);

            if (h >= Metrics::fMeta + 4 && w >= 48)
            {
                const auto fuente = ZatiColours::monoFont ((float) Metrics::fMeta, true);
                g.setFont (fuente);
                //  A UN LADO DEL POMO, NUNCA ENCIMA. La cifra vive a la derecha,
                //  en la ranura vacia; cuando el valor sube hasta ahi -a 0 dB el
                //  pomo esta a tres cuartos- se pasa a la izquierda del pomo,
                //  dentro del relleno. Medido en 412x915 con la cifra siempre a
                //  la derecha: el pomo cruzaba el «0.0» de los dieciseis
                //  faders. El color lo decide `bestOn` contra lo que tenga
                //  debajo en cada lado.
                //
                //  Y SE ACORTA ANTES QUE CORTARSE. Del telefono, con la foto:
                //  «-5.», «+» y «-» en tres faders, que eran «-5.0 dB»,
                //  «+0.0 dB» y «-0.0 dB» recortados por su caja -«tiene que
                //  ser algo mas grande, que si no, no entra»-. En 92 px con el
                //  pomo por el medio no caben ocho caracteres a ningun lado, y
                //  una cifra cortada no es una cifra. Tres formas, de mas a
                //  menos: con unidad, sin unidad y el entero; se pinta la
                //  primera que cabe, al lado que tenga sitio, y si no cabe
                //  ninguna se pinta el entero igual, que es la que menos
                //  miente. `cabe` y `cifra` los publica para Tests/canales.py.
                const double v = s.getValue();
                const auto conUnidad = s.getTextFromValue (v);
                const auto sinUnidad = conUnidad.replace (" dB", "");
                const auto entero    = sinUnidad.containsChar ((juce::juce_wchar) 0x221e)
                                         ? sinUnidad
                                         : Lang::ltr ((v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)));
                const float libreDer = cell.getRight() - 6.0f - (pos + 4.0f);
                const float libreIzq = (pos - 4.0f) - (cell.getX() + 6.0f);
                auto cabeEn = [&fuente] (float libre, const juce::String& t)
                {
                    return libre >= juce::GlyphArrangement::getStringWidth (fuente, t) + 2.0f;
                };
                juce::String txt = entero;
                bool aLaDerecha = libreDer >= libreIzq, cabe = false;
                for (const auto& t : { conUnidad, sinUnidad, entero })
                {
                    if (cabeEn (libreDer, t)) { txt = t; aLaDerecha = true;  cabe = true; break; }
                    if (cabeEn (libreIzq, t)) { txt = t; aLaDerecha = false; cabe = true; break; }
                }
                s.getProperties().set ("cabe", cabe ? 1 : 0);
                s.getProperties().set ("cifra", txt);
                //  Y el fondo contra el que se elige la letra es el que HAY:
                //  el relleno ya no es opaco, asi que a la izquierda del pomo
                //  lo que se ve es el chasis con el color del pad por encima a
                //  su opacidad, no el color del pad.
                //  Y DEBAJO ESTA LA RANURA, que se pinta antes que el relleno:
                //  elegir contra el chasis a secas dejaba blanco sobre el MASTER
                //  de GRAFITO a 2.05:1 y tinta sobre el de PAPEL a 1.96:1
                //  (auditoria 2026-10, visual#0).
                const auto base  = ZatiColours::chassisTop.overlaidWith (ranura);
                const auto fondo = aLaDerecha ? base : base.overlaidWith (relleno);
                //  Y LA CAJA DE LA CIFRA ES LA CELDA, no la pista: con la
                //  pista de `md` la letra de `fMeta` ya no cabe dentro, asi
                //  que va centrada en la fila, por encima de la pista, con
                //  la misma linea media. Ver Metrics::grosorFader.
                const auto caja = aLaDerecha
                                    ? juce::Rectangle<float> (pos + 4.0f, (float) y,
                                                              juce::jmax (0.0f, cell.getRight() - 6.0f - (pos + 4.0f)), (float) h)
                                    : juce::Rectangle<float> (cell.getX() + 6.0f, (float) y,
                                                              juce::jmax (0.0f, pos - 4.0f - (cell.getX() + 6.0f)), (float) h);
                //  Y EN UNA CARCASA OSCURA LAS DOS SON CLARAS: la tinta de
                //  GRAFITO y el blanco no llegan sobre un relleno claro
                //  (FFFFFF sobre F2A49E, 1.99:1). Si ninguna llega a 4.5, la
                //  casi negra.
                auto tinta = ZatiColours::textOn (fondo);
                if (ZatiColours::contrastRatio (tinta, fondo) < 4.5f)
                    tinta = ZatiColours::bestOn (fondo, tinta, juce::Colour (0xff141414));
                //  Para el banco: la tinta y un punto de la caja sin letra -la
                //  cifra va a la derecha-, que es donde se lee el fondo de verdad.
                s.getProperties().set ("tinta", (juce::int64) tinta.getARGB());
                s.getProperties().set ("fondoX", (int) caja.getX() + 1);
                s.getProperties().set ("fondoY", (int) caja.getCentreY());
                g.setColour (tinta);
                g.drawText (txt, caja, juce::Justification::centredRight, false);
            }
            return;
        }

        if (! (bool) s.getProperties().getWithDefault ("pan", false))
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
            return;
        }

        const auto track = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 2.0f,
                                                   (float) w, 4.0f);
        g.setColour (s.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (track, Metrics::radioChip);

        const float centre = (float) x + (float) w * 0.5f;
        g.setColour (s.findColour (juce::Slider::trackColourId));
        g.fillRect (juce::Rectangle<float> (juce::jmin (centre, sliderPos), track.getY(),
                                            std::abs (sliderPos - centre), track.getHeight()));

        g.setColour (ZatiColours::inkDim.withAlpha (0.75f));
        g.fillRect (centre - 0.5f, (float) y + 1.0f, 1.0f, (float) h - 2.0f);

        const float r = juce::jmin (5.5f, (float) h * 0.42f);
        g.setColour (ZatiColours::ink);
        g.fillEllipse (sliderPos - r, track.getCentreY() - r, r * 2.0f, r * 2.0f);
    }

    juce::Button* createSliderButton (juce::Slider&, bool isIncrement) override
    {
        auto* b = new juce::TextButton (isIncrement ? "+" : "-", juce::String());
        //  Una tapa como las demas: del negro de la pantalla se leian como dos huecos.
        b->setColour (juce::TextButton::buttonColourId,  ZatiColours::key);
        b->setColour (juce::TextButton::textColourOffId, ZatiColours::textOn (ZatiColours::key));
        b->setColour (juce::TextButton::textColourOnId,  ZatiColours::textOn (ZatiColours::key));
        b->getProperties().set ("deSlider", 1);   // applySkin las vuelve a vestir: no pasan por styleButton
        return b;
    }

    // ---- Flat button cap: solid fill, thin hairline border, no gradient/bevel.
    //  LA TAPA SE PINTA MAS BAJA QUE SU BLANCO.
    //
    //  Una tapa mide Metrics::hit -cuarenta- porque eso es lo que mide un dedo,
    //  y esa cuenta no se toca: es la que costo toda una tanda de medidas subir
    //  en la fila de efectos, en los chips de banco y en las pestanas de
    //  modulo. Pero cuarenta pixeles de dedo no obligan a pintar cuarenta
    //  pixeles de PLASTICO: el componente conserva sus limites -y con ellos el
    //  toque, que es lo que el banco mide- y lo que se dibuja dentro es una
    //  tapa tres cuartos de alta, centrada, con su aire arriba y abajo.
    //
    //  Es la unica forma de tener las dos cosas: una cara mas ligera y un
    //  aparato que se sigue tocando con el pulgar. Un boton pintado a treinta y
    //  tocable a cuarenta acierta igual que uno de cuarenta; uno MAQUETADO a
    //  treinta no.
    //
    //  Con suelo, porque no todo mide cuarenta: un chip de 24 y una pestana de
    //  26 en las pantallas cortas ya nacen bajos, y quitarles otro cuarto los
    //  deja en 18 - donde el rotulo ya no cabe y la tapa deja de leerse como
    //  tapa. Por debajo de kCapMinH se pinta entera.
    static constexpr float kCapFill = 0.75f;
    static constexpr int   kCapMinH = 26;

    //  LO QUE LA TAPA DEJA VACIO POR LADO, que la maqueta tiene que descontar.
    //
    //  Desde que la tapa se pinta tres cuartos de alta y centrada, una fila de
    //  40 px se VE de 30: hay cinco vacios arriba y cinco abajo. La maqueta
    //  sigue reservando los cuarenta, asi que cada hueco entre una fila y lo
    //  que tenga al lado salia cinco pixeles mas grande de lo escrito - y solo
    //  en un sitio se compenso, entre las dos filas de tapas de la cara.
    //
    //  El resultado era un ritmo distinto en cada borde: medido en 412x915, del
    //  cristal a las pestanas 15 px vistos, de las pestanas al transporte 10, y
    //  del transporte a CONTROL otros 15. Las dos filas de tapas parecian
    //  pegadas y todo lo demas suelto, que fue la queja.
    //
    //  Se descuenta DONDE SE COLOCA y no en quien pide el alto: el que reserva
    //  sabe cuanta fila quiere, y solo aqui se sabe cuanto de esa fila se
    //  pinta. Por debajo de kCapMinH la tapa se pinta entera y esto vale cero,
    //  que es lo correcto y no un caso especial.
    static int aireTapaVertical (int altoFila) noexcept
    {
        const float pintada = juce::jmax ((float) kCapMinH, (float) altoFila * kCapFill);
        return juce::jmax (0, (int) ((altoFila - pintada) * 0.5f));
    }

    static juce::Rectangle<float> capaDe (juce::Rectangle<float> full)
    {
        const float alto = juce::jmax ((float) kCapMinH, full.getHeight() * kCapFill);
        return alto >= full.getHeight() ? full
                                        : full.withSizeKeepingCentre (full.getWidth(), alto);
    }

    //  CON QUE LETRA SE ESCRIBE UNA TAPA DE ESTE ALTO.
    //
    //  Estaba escrita a mano en DOS sitios -aqui abajo, en reparteTapa, y en
    //  MainComponent::setTabsFit- con los mismos cuatro numeros copiados, que
    //  es la forma mas barata que tiene esta casa de acabar con dos reglas: el
    //  dia que el 0.38 cambie, la pestana se presupuesta con la letra de ayer
    //  y se parte en dos filas donde cabia en una. Ese fallo exacto ya se pago
    //  una vez ahi -«PROYECTOS pide 56 y tiene 42»- por medir con OTRA fuente.
    //  El tercer sitio que mide texto, `moduleBarFits`, se queda con su 11.0
    //  a proposito y con su medida al lado: igualarlo salio PEOR.
    static juce::Font letraDeTapa (float altoTapa)
    {
        const auto f = ZatiColours::displayFont (juce::jlimit (ZatiColours::kLetraMin, 18.5f, altoTapa * 0.56f), false);
        return Lang::isRightToLeft (Lang::current()) ? f : f.withExtraKerningFactor (0.05f);
    }

    //  Con la que se presupuesta una FILA de tapas antes de saber su alto: la de una tapa de 28.
    static juce::Font letraDeFila() { return letraDeTapa (28.0f); }

    //  UN SOLO LADO DE ICONO EN TODA LA APP.
    //
    //  Habia SIETE. Medido tapa por tapa en las siete pantallas: 13, 14, 15,
    //  16, 17, 18 y 26 -las tapas sin rotulo se llevaban la banda entera-,
    //  porque el lado se pedia del alto de CADA tapa y luego se recortaba
    //  contra el hueco que quedara. Cada uno de esos numeros es defendible por
    //  separado y el conjunto no: dos filas de la misma ficha dibujaban el
    //  mismo trazo a dos tamanos, que es exactamente lo que `Iconos::dibuja` ya
    //  prohibe DENTRO de un icono -«todos ocupan la misma caja, o en una fila
    //  se leen como si el pequeno estuviera mas lejos»- sin aplicar entre
    //  tapas.
    //
    //  Y sale de la tapa mas PEQUENA que esta casa deja tocar -Metrics::hit- y
    //  no de un numero escrito: 40 de fila son 30 de tapa (capaDe), 11.4 px de
    //  letra y 17 px de lado. Asi cabe de alto en cualquier fila que cumpla el
    //  dedo, que es la unica garantia que hace posible un lado unico. Lo que
    //  NO cambia es la escalera: donde el rotulo y el dibujo no caben los dos a
    //  lo ancho, sigue saliendo la palabra.
    static int iconoLado() noexcept
    {
        const auto tapa = capaDe (juce::Rectangle<float> (0.0f, 0.0f, 10.0f, (float) Metrics::hit));
        return (int) std::lround (letraDeTapa (tapa.getHeight()).getHeight() * Metrics::iconoPorLetra);
    }

    //  EL REPARTO DE UNA TAPA: con que letra se escribe, donde cae el rotulo y
    //  si hay sitio para un icono.
    //
    //  Escrito UNA vez porque estaba escrito DOS y con dos numeros distintos.
    //  drawButtonText saca el cuerpo de letra del alto de la TAPA -capaDe, o
    //  sea max(26, alto*0.75)- y UiAudit::captionOf lo sacaba del alto del
    //  COMPONENTE, con un comentario encima diciendo que era "EXACTLY what
    //  ZatiLookAndFeel::drawButtonText will use". En una tapa de 44 px eso son
    //  14.5 px de letra medidos contra 12.5 px dibujados: el banco pedia un
    //  22% mas de sitio del que el rotulo ocupa, y cada apreton que contaba
    //  podia no existir. Una regla duplicada que no se contrasta son dos
    //  reglas - y esta llevaba el comentario que juraba que no.
    struct Reparto
    {
        juce::Rectangle<int> icono, texto;
        //  EL NOMBRE DEBAJO DEL DIBUJO, en una fila de `Metrics::filaPie`: un icono solo hay que aprenderselo.
        juce::Rectangle<int> pie;
        //  LA COLA: la banda de abajo de la tapa que NO es del rotulo.
        //
        //  La pide la ficha de presets, donde cada celda dice dos cosas —el
        //  nombre del preset y la curva que va a poner— y las dos tienen que
        //  caber en UN objetivo: partir la celda en dos controles dejaria la
        //  mitad de abajo sin gesto, y la mitad de abajo es justo la que la
        //  persona apunta cuando lo que esta mirando es el dibujo.
        //
        //  Se reparte AQUI y no en quien coloca, por lo mismo que la letra y el
        //  icono: `UiAudit::captionOf` mide el rotulo por esta funcion, asi que
        //  una banda descontada por fuera seria un rotulo que el banco cree mas
        //  alto de lo que es. *Una regla duplicada que no se contrasta son dos
        //  reglas.*
        juce::Rectangle<int> cola;
        Iconos::Id id = Iconos::Id::ninguno;
        juce::Font fuente { juce::FontOptions {} };
    };

    //  accesibilidad#26: la letra grande del sistema crece hasta la caja, nunca por debajo de la normal.
    static juce::Font cabeEn (juce::Font f, const juce::String& t, int ancho)
    {
        const float e = ZatiColours::escalaTexto.load();
        if (e <= 1.0f || t.isEmpty() || ancho <= 0) return f;
        const float w = juce::GlyphArrangement::getStringWidth (f, t);
        if (w <= (float) ancho) return f;
        return f.withHeight (juce::jmax (f.getHeight() / e, f.getHeight() * (float) ancho / w));
    }

    //  menu#justo: lo que una tapa necesita de ancho para su rotulo (y su icono) mas su aire, y no mas. Del telefono:
    //  «que no ocupe el boton mas de lo que ocupa el texto, pero respetando el aire que aporta tranquilidad».
    static int anchoJusto (const juce::TextButton& b, int alto)
    {
        const auto caja = juce::Rectangle<float> (0.0f, 0.0f, 400.0f, (float) alto);
        const auto tapa = capaDe (caja);
        const int borde = (int) std::ceil (caja.getWidth() - tapa.getWidth());
        int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (letraDeTapa (tapa.getHeight()), b.getButtonText()))
                  + 2 * Metrics::margenTapa + borde + 2 * Metrics::sm;
        const auto id = (Iconos::Id) (int) b.getProperties().getWithDefault ("icono", 0);
        if (id != Iconos::Id::ninguno && id != Iconos::Id::kNum && (int) b.getProperties().getWithDefault ("sinIcono", 0) == 0)
            w += iconoLado() + Metrics::halfGap;
        return juce::jmax (Metrics::hit, w);
    }

    static constexpr int kPieAlto = 13;
    static juce::Font letraDePie() { return ZatiColours::displayFont (ZatiColours::kLetraMin, false); }

    static Reparto reparteTapa (const juce::TextButton& b)
    {
        Reparto r;
        const auto texto = b.getButtonText();

        //  EN UN SWITCH EL ROTULO VA EN LA PALETA, con la letra de la tapa mas
        //  baja de la casa -la de `kCapMinH`, que es la que una tapa de 26
        //  llevaria- y sin icono: la paleta mide 16 en la celda de 32. Ver el
        //  ramal "switch" de drawButtonBackground.
        if ((bool) b.getProperties().getWithDefault ("switch", false))
        {
            r.fuente = letraDeTapa ((float) kCapMinH);
            r.texto  = paletaDeSwitch (b.getLocalBounds(), b.getToggleState()).reduced (Metrics::aireTapaDensa, 0);
            r.fuente = cabeEn (r.fuente, texto, r.texto.getWidth());
            return r;
        }

        //  Ver drawButtonText: el rotulo pertenece a la TAPA, no al componente.
        const auto tapa = capaDe (b.getLocalBounds().toFloat());
        r.fuente = letraDeTapa (tapa.getHeight());
        //  La letra que eligio su FILA para que salgan todos los dibujos. Ver filaConDibujo.
        if (const float de = (float) (double) b.getProperties().getWithDefault ("letraFila", 0.0); de > 0.0f)
        {
            r.fuente = r.fuente.withHeight (r.fuente.getHeight() * de);
            if (const float w = (float) (double) b.getProperties().getWithDefault ("sinAire", 0.0); w > 0.0f)
                r.fuente = r.fuente.withExtraKerningFactor (0.0f).withHorizontalScale (w);
        }

        r.texto = tapa.getSmallestIntegerContainer().reduced (Metrics::margenTapa, Metrics::keyAir);

        //  Y LA COLA SE APARTA ANTES QUE NADA, que es lo que la convierte en
        //  sitio de otro: el rotulo se centra en lo que QUEDA, y el icono —que
        //  se pide despues y sobre `r.texto`— se cae solo donde ya no cabe.
        if (const int cola = (int) b.getProperties().getWithDefault ("cola", 0); cola > 0)
            r.cola = r.texto.removeFromBottom (juce::jmin (cola, r.texto.getHeight()));
        r.fuente = cabeEn (r.fuente, texto, r.texto.getWidth());
        //  El espaciado es adorno: cede antes de que la palabra se apriete.
        if (juce::GlyphArrangement::getStringWidth (r.fuente, texto) > (float) r.texto.getWidth())
            r.fuente = r.fuente.withExtraKerningFactor (0.0f);

        const auto id = (Iconos::Id) (int) b.getProperties().getWithDefault ("icono", 0);
        if (id == Iconos::Id::ninguno || id == Iconos::Id::kNum) return r;

        //  Y si una hermana de la fila se quedo sin el suyo, esta tampoco lo
        //  lleva: una barra con cinco iconos y un hueco se lee como una tapa
        //  rota, no como una que no tenia sitio. Lo decide layoutModuleBar,
        //  que es quien sabe cuales son hermanas.
        //  Y SIN ROTULO EL DIBUJO SE QUEDA: en arabe y a 280 tres herramientas del arreglo salian en blanco.
        if ((int) b.getProperties().getWithDefault ("sinIcono", 0) != 0 && texto.isNotEmpty()) return r;
        //  Y NO HAY VUELTA A ESTO POR EL OTRO LADO.
        //
        //  Hubo un "soloIcono" que hacia justo lo contrario -quedarse con el
        //  dibujo y soltar la palabra- y lo usaba una sola rejilla, la de
        //  instrumentos: dieciseis dibujos y ni una palabra, con la queja
        //  escrita al lado - "no se cual es el nombre de cada uno". La cuenta
        //  decia ademas que ni siquiera hacia falta: en 412x915 esa celda
        //  media 82 px y su caja 72, "CUERDA PULS" pide 64.5 y cabia. Lo que
        //  no cabia eran los dos, y en esta casa lo que se cae es el adorno.
        //  Se arreglo donde tocaba - dos columnas en vez de cuatro - y la
        //  regla se borro, que una salida que contradice a la de al lado se
        //  acaba usando. Ver MainComponent::rejillaDeIconos.

        //  EL LADO ES UNO Y ES EL MISMO EN TODA LA APP. Ver iconoLado.
        //
        //  Antes se pedia del alto de ESTA tapa, y de ahi salian los siete
        //  tamanos: la caja del icono cambiaba de fila en fila y el mismo trazo
        //  se leia mas cerca o mas lejos segun donde estuviera dibujado.
        const int lado0 = iconoLado();

        //  El suelo sigue existiendo y ahora protege al lado UNICO: por debajo
        //  de el un trazo con antialias es una mancha, asi que no sale en
        //  ningun sitio en vez de salir mal en todos. Hoy no dispara -17 contra
        //  13- y el dia que `Metrics::hit` baje, esto es lo que lo dice.
        if (lado0 < Iconos::kLadoMin) return r;

        //  Y DE ALTO TIENE QUE CABER. Con el lado sacado del dedo minimo, esto
        //  solo puede fallar en una tapa que ya esta por debajo de el.
        if (r.texto.getHeight() < lado0) return r;

        //  Una tapa SIN ROTULO se llevaba la banda entera -26 px medidos en la
        //  tapa de apagar del rack-, que es el septimo tamano y el mas grande
        //  de todos. Cuadrado y centrado, del mismo lado que los demas: lo que
        //  la tapa no tiene es palabra, no es que su dibujo sea otro.
        if (texto.isEmpty())
        {
            r.id = id;
            if (b.getProperties().contains ("pie") && r.texto.getHeight() >= lado0 + kPieAlto + (int) kCapLift)
            {
                auto caja = r.texto.withTrimmedBottom ((int) kCapLift);
                r.pie    = caja.removeFromBottom (kPieAlto).expanded (Metrics::margenTapa - 1, 0);
                r.icono  = caja.withSizeKeepingCentre (lado0, lado0);
                r.fuente = letraDePie();
            }
            else r.icono = r.texto.withSizeKeepingCentre (lado0, lado0);
            r.texto = {};
            return r;
        }

        //  Y SOLO SI EL ROTULO SIGUE CABIENDO ENTERO.
        //
        //  Un icono que aprieta la palabra cambia una tapa que se lee por una
        //  que no, y ese cambio ya se deshizo dos veces en este proyecto: la
        //  regla es que un apreton no se cambia por un corte. Aqui es mas
        //  barato todavia - lo que se pierde es el dibujo, que es el adorno,
        //  no la palabra, que es la funcion. Donde no cabe, no sale.
        //  Y EL ICONO NO SE ENCOGE PARA CABER, que es lo que hacia y lo que
        //  producia los cuatro tamanos pequenos -13, 14, 15 y 16-: donde
        //  sobraban catorce pixeles salia un dibujo de catorce, mas pequeno que
        //  el de su hermana de fila. Esa regla decia «se pide lo que hay» y es
        //  la correcta para una CELDA, que tiene que llenar su hueco; un icono
        //  es una unidad de lectura y se lee contra los de al lado. O cabe
        //  entero al lado del rotulo, o sale la palabra sola.
        const float necesita = juce::GlyphArrangement::getStringWidth (r.fuente, texto);
        const int ancho = (int) std::ceil (necesita);
        const int libre = r.texto.getWidth() - ancho - Metrics::halfGap;
        const int lado  = lado0;
        if (libre >= lado0)
        {
            //  EL DIBUJO Y LA PALABRA SE CENTRAN JUNTOS.
            //
            //  El icono se llevaba el borde de la tapa y el rotulo se centraba
            //  en LO QUE QUEDABA, asi que la pareja salia descentrada hacia la
            //  derecha y cuanto mas corta la palabra, peor: en una fila de
            //  tapas anchas -PLAY, CARGAR- el dibujo quedaba pegado al filo y
            //  la palabra en mitad del hueco. Se centra el GRUPO y el rotulo
            //  se pega al icono; ver drawButtonText, que por eso deja de
            //  centrar el texto cuando hay dibujo.
            const int grupo = lado + Metrics::halfGap + ancho;
            const int sobra = juce::jmax (0, r.texto.getWidth() - grupo);
            r.texto.removeFromLeft (sobra / 2);
            r.texto.removeFromRight (sobra - sobra / 2);

            r.id = id;
            //  Y LA CAJA QUE SE DEVUELVE ES LA QUE SE DIBUJA.
            //
            //  Salia de 17x26 -el ancho del icono por el alto de la banda- y
            //  `Iconos::dibuja` la cuadraba y la centraba por dentro, asi que
            //  el dibujo era correcto y lo que el volcado publicaba no: la
            //  regla del banco leia un lado que nadie pinta. Cuadrada aqui, la
            //  cuenta se hace una vez y en el sitio que la sabe.
            //  Al principio de la lectura, o sea a la derecha en arabe.
            r.icono = Lang::takeStart (r.texto, lado).withSizeKeepingCentre (lado, lado);
            Lang::takeStart (r.texto, Metrics::halfGap);
            return r;
        }

        //  Y SI AL LADO NO CABE, NO CABE.
        //
        //  Se probo ponerlo ENCIMA del rotulo, que es como se dibuja una barra
        //  de pestanas en cualquier aparato y que ademas no cuesta ancho, que
        //  es lo que aqui falta. Se quito despues de medirlo y de mirarlo:
        //
        //   - la tapa se pinta al 75% de su fila -ver capaDe-, asi que en una
        //     pestana de 40 px hay 30 de tapa, y once son de letra: al dibujo
        //     le quedan doce contra un suelo de trece. Por UN pixel.
        //   - con el aire de dentro repartido para dos renglones en vez de uno
        //     si entra, y entonces el rotulo cae por debajo del filo de la
        //     tapa - kCapLift se lo come - o sea que se arregla una fila
        //     rompiendo la tapa.
        //   - y sobre todo, obligaria a que la fila eligiera MODO y no solo si
        //     hay iconos: cinco pestanas con el dibujo al lado y una con el
        //     dibujo encima se lee peor que seis sin ninguno. Ver
        //     layoutModuleBar.
        //
        //  El resultado medido es que las seis pestanas de la cara llevan
        //  icono en tableta y son palabras en un telefono. Eso no es un fallo:
        //  es que "CANCION" se come los 56 px que le tocan de los 412 que se
        //  reparten seis.
        return r;
    }

    //  LA TAPA APAGADA, en un sitio: la pinta el fondo y la mide el rotulo.
    //  CON QUE TINTA SE ESCRIBE UNA TAPA de este color. La saben los dos: quien pinta la tapa y quien pinta el rotulo.
    static juce::Colour tintaDeTapa (const juce::Button& b, juce::Colour tapa)
    {
        const auto col = b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
        return ZatiColours::contrastRatio (col, tapa) < ZatiColours::kAA ? ZatiColours::textOn (tapa) : col;
    }

    static juce::Colour tapaInerte (juce::Colour c)
    {
        return c.withSaturation (c.getSaturation() * 0.25f).interpolatedWith (ZatiColours::chassis, 0.55f);
    }

    //  Lo que pesa la letra de una tapa apagada: menos que una viva y todavia
    //  se lee -a 0.45 daban 2.3:1, y hay tapas apagadas que dicen por que-.
    static constexpr float kTintaInerte = 0.60f;

    void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                               const juce::Colour& backgroundColour,
                               bool over, bool down) override
    {
        //  A cap is a printed shape sitting on the face, not a soft plastic
        //  key: the depth is a SOLID offset block underneath it, no blur and
        //  no bevel, and pressing moves the cap down onto it. Blurred shadows
        //  read as a phone app; a hard offset reads as an object that was
        //  screen-printed, which is the whole C40 idea.
        const float lift = kCapLift;
        const float rad  = Metrics::radio;                        // drawn, not rounded off
        const bool  on   = b.getToggleState();

        //  UN SWITCH NO ES UNA TAPA. Del telefono, con la mesa a la vista:
        //  «tres switch, de hecho; que no sean botones, el mute y el solo; y
        //  uno que sea mono o estereo, por la abertura». Un interruptor de
        //  corredera, como los de un aparato: una RANURA hundida -del grosor
        //  de la banda del fader, ver kSwitchAlto- a lo ancho de la celda
        //  entera, y dentro una PALETA que corre de un lado al otro: apagado
        //  a la izquierda, encendido a la derecha, con el rotulo impreso en
        //  la paleta, que es lo que se empuja. La ranura que queda a la vista
        //  con la paleta a la derecha es la LAMPARA: se enciende con el color
        //  de encendido de la tapa -rojo el mute, amarillo el solo-. El de
        //  estereo no lleva lampara (`sinLampara`): encendido es su estado
        //  normal, y dieciseis luces encendidas no dicen nada; lo dice la
        //  paleta, que en la fila de las dieciseis es la unica a la izquierda.
        //  Sin bloque de sombra ni filo claro: lo hundido es la ranura y lo
        //  que sobresale es la paleta, como en el aparato.
        if ((bool) b.getProperties().getWithDefault ("switch", false))
        {
            const auto celda   = b.getLocalBounds();
            const auto ranura  = ranuraDeSwitch (celda.toFloat());
            const auto paleta  = paletaDeSwitch (celda, on).toFloat();
            const bool lampara = on && b.isEnabled()
                                 && ! (bool) b.getProperties().getWithDefault ("sinLampara", false);

            //  La paleta lleva el color de la tapa apagada siempre: lo que
            //  cambia de color al encender es la ranura, no lo que se toca.
            auto tapa = b.findColour (juce::TextButton::buttonColourId);
            if (over && ! down) tapa = tapa.brighter (0.05f);
            if (! b.isEnabled())
                tapa = tapaInerte (tapa);

            //  La ranura: hundida como la del fader de al lado, o encendida.
            g.setColour (lampara ? backgroundColour : ZatiColours::groove (0.55f));
            g.fillRoundedRectangle (ranura, rad);
            g.setColour (ZatiColours::groove (0.42f));
            g.drawRoundedRectangle (ranura.reduced (0.5f), rad, Metrics::filo);

            //  La paleta, con su sombra hacia el fondo de la ranura.
            g.setColour (ZatiColours::groove (0.42f));
            g.fillRoundedRectangle (paleta.translated (0.0f, 1.0f), Metrics::radioChip);
            g.setColour (tapa);
            g.fillRoundedRectangle (paleta, Metrics::radioChip);
            g.setColour (ZatiColours::groove (0.42f));
            g.drawRoundedRectangle (paleta.reduced (0.5f), Metrics::radioChip, Metrics::filo);
            return;
        }

        //  Ver capaDe: el blanco del dedo es el componente entero y la tapa se
        //  pinta dentro, centrada.
        auto full = capaDe (b.getLocalBounds().toFloat().reduced (0.5f));
        auto r    = full.withTrimmedBottom (lift);

        auto base = backgroundColour;
        if (over && ! down) base = base.brighter (0.05f);
        if (b.isEnabled() && b.getButtonText().isNotEmpty())
            base = ZatiColours::aparta (base, tintaDeTapa (b, backgroundColour));
        // A disabled cap reads as inert: desaturated and washed toward the face.
        if (! b.isEnabled())
            base = tapaInerte (base);

        if (down)
        {
            r = r.translated (0.0f, lift);          // pressed onto the block
        }
        else if (b.isEnabled())
        {
            //  UNA SOMBRA ES OSCURA. SIEMPRE.
            //
            //  Este bloque se dibujaba con ZatiColours::ink, que es la TINTA de
            //  la carcasa - y en un chasis oscuro la tinta es clara. En PAPEL y
            //  ACERO daba casi negro y funcionaba; en GRAFITO y en LACA daba
            //  hueso y crema al 42%, o sea un HALO CLARO debajo de cada tapa.
            //  No separaba la tapa de la tarjeta, la fundia con ella: medido en
            //  LACA, tapa contra tarjeta 1.10 a 1 - por debajo de lo que el ojo
            //  distingue como dos superficies distintas.
            //
            //  Y se hunde contra la superficie que hay DETRAS de la tapa, que
            //  es el cuerpo de la maquina - recess sabe hacia donde queda sitio
            //  en cada una de las cuatro.
            g.setColour (ZatiColours::groove (0.42f));
            g.fillRoundedRectangle (r.translated (0.0f, lift), rad);
        }

        g.setColour (base);
        g.fillRoundedRectangle (r, rad);

        //  EL COLOR DE LO QUE LA TAPA NOMBRA -un pad, un canal, un patron-, en
        //  una franja al pie: el mismo que lleva en la cara, en la mesa y en la
        //  rejilla. Encendida no hace falta: ya va entera de acento.
        if (b.getProperties().contains ("franja") && ! on)
        {
            const juce::Colour c ((juce::uint32) (juce::int64) b.getProperties()["franja"]);
            juce::Graphics::ScopedSaveState clip (g);
            juce::Path capa;
            capa.addRoundedRectangle (r, rad);
            g.reduceClipRegion (capa);
            g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
            g.fillRect (r.withTop (r.getBottom() - 4.0f));
        }

        //  THE LAMP UNDER THE CAP.
        //
        //  An effect that is running but does not hold the three knobs had
        //  nothing to say for itself: it wore the same near-black cap as the
        //  focused one and the same near-black cap it would wear if it were
        //  simply the one you last pressed. Switch the knobs to the delay and
        //  the reverb goes quiet on screen while it is still very much on.
        //
        //  A halo around the cap would say it, and it would say it wrong: a
        //  glow on the OUTSIDE reads as selection - the thing the seam wedge
        //  already means - and it would bleed onto the chassis, which on this
        //  face is paper. This is a bulb INSIDE the key: a soft pool of warm
        //  light rising from just below centre, clipped to the cap so not one
        //  pixel of it escapes onto the panel, the way a lit switch on real
        //  gear glows through its own legend rather than around its edge.
        //
        //  Driven by a "pulse" property (0..1) the app breathes at the
        //  project's tempo, so six lit effects blink together and the row
        //  reads as one machine keeping time rather than six blinking parts.
        const float pulse = (float) b.getProperties().getWithDefault ("pulse", 0.0);
        if (pulse > 0.001f && b.isEnabled())
        {
            juce::Graphics::ScopedSaveState clip (g);
            juce::Path capPath;
            capPath.addRoundedRectangle (r, rad);
            g.reduceClipRegion (capPath);

            //  The bulb sits low, like a lamp behind the bottom half of a
            //  legend plate, and its reach is a little wider than the key is
            //  tall so the light fades out inside the cap and never at a hard
            //  edge.
            const float cx = r.getCentreX();
            const float cy = r.getCentreY() + r.getHeight() * 0.16f;
            //  Tight, not diffuse. Spread across the whole cap it read as the
            //  key changing shade; concentrated into a pool a little wider
            //  than the key is tall it reads as a bulb behind the legend,
            //  which is the thing being imitated.
            const float rr = juce::jmax (r.getWidth() * 0.40f, r.getHeight() * 0.85f);

            //  Warm, and light or dark to suit the cap it is inside: on the
            //  near-black cap of an active key this is a filament; on a pale
            //  one it would have to be a shadow to read at all.
            const bool darkCap = base.getPerceivedBrightness() < 0.5f;
            const auto lampCol = darkCap ? ZatiColours::inkLight : ZatiColours::ink;
            const float a = (darkCap ? 0.46f : 0.20f) * pulse;

            juce::ColourGradient lamp (lampCol.withAlpha (a), cx, cy,
                                       lampCol.withAlpha (0.0f), cx, cy - rr, true);
            //  Steep: most of the light in the middle third, then gone. A
            //  linear falloff is a gradient; this is a lamp.
            lamp.addColour (0.35, lampCol.withAlpha (a * 0.52f));
            lamp.addColour (0.70, lampCol.withAlpha (a * 0.12f));
            g.setGradientFill (lamp);
            g.fillRoundedRectangle (r, rad);
        }

        // Border. The old test sniffed the cap's HUE to decide whether it was
        // "accented" — meaningless now that the accent is monochrome, so it
        // compares against the accent tone directly. And the border must
        // contrast with the cap it sits on: for an active (near-black) cap
        // that means a LIGHT hairline, not a darker one.
        const bool accented = (base == ZatiColours::accent || base == ZatiColours::accentDim);
        if (on || accented)
        {
            const bool darkCap = base.getPerceivedBrightness() < 0.5f;
            g.setColour (darkCap ? ZatiColours::inkLight.withAlpha (0.55f)
                                 : juce::Colours::black.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (0.6f), rad, Metrics::filo);
        }
        else
        {
            //  UNA TAPA APAGADA LLEVA UNA RANURA, NO UN FILO.
            //
            //  Este borde tambien salia de ZatiColours::ink, asi que en GRAFITO
            //  y en LACA era crema al 55% - el mismo filo claro que lleva una
            //  tapa ENCENDIDA. Con eso, las dieciseis tapas de una ficha se leen
            //  todas como activas y el cambio de estado deja de apreciarse, que
            //  es exactamente lo que pasa en las dos capturas de LACA.
            //
            //  La jerarquia ahora es literal y vale para las cuatro carcasas:
            //  apagado = una linea GRABADA, mas oscura que todo lo que tiene
            //  alrededor; encendido = un filo claro sobre el acento. Y como el
            //  borde tiene que separar la tapa de la SUPERFICIE que hay detras
            //  - no de si misma - oscurecer es lo unico que funciona sobre las
            //  cuatro: dos son claras y dos son oscuras, pero en las cuatro la
            //  tapa es mas clara que su propia sombra.
            g.setColour (ZatiColours::groove (0.42f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, Metrics::filo);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto t = b.getButtonText();
        const auto off = b.findColour (juce::TextButton::textColourOffId);
        const auto on  = b.findColour (juce::TextButton::textColourOnId);

        //  EL ROTULO DE UN SWITCH VA EN LA PALETA y con la tinta de la tapa
        //  apagada, que la paleta no cambia de color al encender: lo que se
        //  enciende es la ranura. Ver el ramal "switch" de drawButtonBackground
        //  y reparteTapa, que es quien dice donde cae.
        if ((bool) b.getProperties().getWithDefault ("switch", false))
        {
            if (t.isEmpty()) return;
            const auto rep  = reparteTapa (b);
            const auto tapa = b.findColour (juce::TextButton::buttonColourId);
            auto col = off;
            if (std::abs (tapa.getPerceivedBrightness() - col.getPerceivedBrightness()) < 0.30f)
                col = ZatiColours::textOn (tapa);
            g.setColour (col.withMultipliedAlpha (b.isEnabled() ? 1.0f : kTintaInerte));
            g.setFont (rep.fuente);
            g.drawFittedText (t, rep.texto, juce::Justification::centred, 1, 0.9f);
            return;
        }

        // Pads: big Oswald numeral top, sample name (mono) along the bottom.
        if ((bool) b.getProperties().getWithDefault ("pad", false))
        {
            auto area = b.getLocalBounds();
            auto strip = area.removeFromBottom (16);
            g.setColour (off);
            const auto fPad = ZatiColours::displayFont (juce::jmin (48.0f, (float) b.getHeight() * 0.44f));
            g.setFont (fPad);
            //  LA CHAPA DEL PAD, CON EL JUEGO PROPIO. Es la cifra mas grande de
            //  la app y la que mas se mira, asi que es la primera que gana
            //  dibujo. Ver Cifras::dibuja: el ancho lo sigue diciendo la fuente,
            //  o sea que el banco mide lo mismo que se pinta.
            if (Cifras::soloCifras (t) && (float) area.getHeight() >= Cifras::kAltoMin)
                Cifras::dibuja (g, t, area.toFloat(), fPad, juce::Justification::centred, off);
            else
                g.drawText (t, area, juce::Justification::centred);

            const auto fn = b.getProperties().getWithDefault ("fn", juce::String()).toString();
            if (fn.isNotEmpty())
            {
                g.setColour (ZatiColours::inkDim);
                g.setFont (ZatiColours::monoFont (Metrics::fLabel).withExtraKerningFactor (0.02f));
                g.drawFittedText (fn, strip.reduced (kEdgeV, 0), juce::Justification::centred, 1, 0.85f);
            }
            return;
        }

        //  Ver reparteTapa: la letra, el rotulo y el icono salen de una sola
        //  cuenta, que es la misma que mide el banco.
        const auto rep = reparteTapa (b);
        g.setFont (rep.fuente);
        //  Text colour is chosen when a button is built, but the cap it lands
        //  on can change afterwards - a button styled for a light cap and then
        //  given a dark one for its ON state ends up with dark text on dark,
        //  which is a label you cannot read at exactly the moment it matters.
        //  Decide against the cap that is actually being painted.
        const bool lit = b.getToggleState();
        auto col = lit ? on : off;
        auto cap = b.findColour (lit ? juce::TextButton::buttonOnColourId
                                     : juce::TextButton::buttonColourId);
        //  Y UNA TAPA APAGADA SE PINTA LAVADA: se elige contra lo que se ve. El
        //  blanco del rojo de CORTAR quedaba sobre rosa palo (visual#29).
        if (! b.isEnabled()) cap = tapaInerte (cap);

        col = tintaDeTapa (b, cap);

        const float peso = b.isEnabled() ? 1.0f : kTintaInerte;
        g.setColour (col.withMultipliedAlpha (peso));

        //  LA × DE CERRAR SE DIBUJA. Como letra median 3.5 pt en una tapa de
        //  38: la tapa que mas se busca era la mas pequena (visual#13).
        //  El menos y el mas, dibujados como la cruz: el signo de la fuente mide 5 px y es lo unico que dice la tapa.
        if (t == Metrics::cruz || t == "+" || t == "-")
        {
            const auto c = capaDe (b.getLocalBounds().toFloat().reduced (0.5f)).withTrimmedBottom (kCapLift)
                               .translated (0.0f, b.isDown() ? kCapLift : 0.0f).getCentre();
            const float m = 4.5f;
            juce::Path x;
            if (t == Metrics::cruz)
            {
                x.startNewSubPath (c.x - m, c.y - m); x.lineTo (c.x + m, c.y + m);
                x.startNewSubPath (c.x + m, c.y - m); x.lineTo (c.x - m, c.y + m);
            }
            else
            {
                x.startNewSubPath (c.x - m - 1.0f, c.y); x.lineTo (c.x + m + 1.0f, c.y);
                if (t == "+") { x.startNewSubPath (c.x, c.y - m - 1.0f); x.lineTo (c.x, c.y + m + 1.0f); }
            }
            g.strokePath (x, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        }

        //  The label belongs to the cap, not to the component: the cap sits
        //  kCapLift above the block it is printed on and travels down onto it
        //  when pressed, so text centred on the full bounds would float low at
        //  rest and stay put during the press - which reads as a wobble.
        const float sube = b.isDown() ? kCapLift * 0.5f : -kCapLift * 0.5f;

        //  EL ICONO SE PINTA CON LA TINTA DEL ROTULO y no con un color propio.
        //  Un juego de sprites horneado sobre la carcasa clara sale invisible
        //  sobre GRAFITO; esto se dibuja, asi que hereda el color que ya se
        //  eligio midiendo contra la tapa que se esta pintando. Ver Iconos.h.
        if (rep.id != Iconos::Id::ninguno)
            //  Medio pixel abajo con palabra al lado: las mayusculas de Oswald caen ahi (iconos.py, renglon).
            Iconos::dibuja (g, rep.id, rep.icono.toFloat().translated (0.0f, sube + (t.isEmpty() ? 0.0f : 0.5f)),
                            col.withMultipliedAlpha (peso));

        if (! rep.pie.isEmpty())
        {
            g.setColour (col.withMultipliedAlpha (peso));
            g.drawText (b.getProperties()["pie"].toString(), rep.pie.toFloat().translated (0.0f, sube), juce::Justification::centred, false);
        }
        if (t.isEmpty()) return;

        auto area = b.isDown() ? rep.texto.withTrimmedTop ((int) kCapLift)
                               : rep.texto.withTrimmedBottom ((int) kCapLift);

        //  Con dibujo, el rotulo se pega a EL y no se centra en el hueco: el
        //  grupo ya viene centrado de reparteTapa, y volver a centrar el texto
        //  dentro de su mitad separaria los dos otra vez.
        const auto just = rep.id != Iconos::Id::ninguno ? Lang::start()
                                                        : juce::Justification::centred;
        //  Y SI EL ROTULO ES SOLO CIFRAS, se dibuja con el juego propio.
        //
        //  «Las letras si que sean de texto, pero los numeros no»: una sola
        //  letra y esto se cae al texto entero, que es lo correcto — mezclar
        //  una cifra dibujada con una palabra de fuente en el mismo rotulo
        //  serian dos alfabetos en una tapa.
        //
        //  Y con SUELO, como los iconos: por debajo de `kAltoMin` un trazo con
        //  antialias es una mancha y la fuente lee mejor. *Donde no cabe, no
        //  sale* — la misma decision que `reparteTapa` toma con el dibujo.
        if (Cifras::soloCifras (t) && (float) area.getHeight() >= Cifras::kAltoMin)
            Cifras::dibuja (g, t, area.toFloat(), rep.fuente, just, col);
        else
            g.drawFittedText (t, area, just, 2, 0.9f);
    }

    juce::Font getLabelFont (juce::Label& l) override
    {
        //  `fLectura` y no `fValue`: ver el comentario del token. Las cajas de
        //  texto de los sliders llevan su ancho escrito en pixeles.
        return cabeEn (ZatiColours::monoFont (Metrics::fLectura, true), l.getText(),   // accesibilidad#26
                       getLabelBorderSize (l).subtractedFrom (l.getLocalBounds()).getWidth());
    }
};
