#include <thread>
#include <JuceHeader.h>
#include "MainComponent.h"
#include "Lang.h"
#include "ProjectStore.h"
#include "UiAudit.h"
#include "StoreArt.h"
#include "StepGrid.h"
#include "Bitacora.h"
#include "Sistema.h"
#include <ctime>

//  Storage for the two Oboe dials declared in AudioPath.h. They live here so
//  that the patched JUCE module finds them at link time on Android, and so
//  that every other platform links a pair of harmless zeroes.
//  Dentro de un bloque y no uno a uno: `extern "C" int x = 0;` es una
//  definicion disfrazada de declaracion y GCC lo avisa en cada compilacion.
extern "C"
{
    int zatiOboeUsage    = 0;
    int zatiOboeForceI16 = 0;
    //  Y la de la ENTRADA: 9 es UNPROCESSED, que apaga el control automatico
    //  de ganancia, la supresion de ruido y el cancelador de eco. Ver
    //  AudioPath.h.
    int zatiOboeInputPreset = 9;
}

// ============================================================================
//  Application entry — standard JUCEApplication + a resizable DocumentWindow
//  hosting MainComponent.
// ============================================================================
//  Todo lo que se puede tocar sin abrir un dialogo del sistema. Los botones
//  que llaman a FileChooser quedan fuera a proposito: en un banco sin pantalla
//  un dialogo nativo no vuelve, y la sesion se quedaria colgada ahi para
//  siempre en vez de medir nada.
//
//  QUIENES SON lo dice la MARCA y no el rotulo. Esto descartaba por subcadena
//  del texto -«CARGAR», «LOAD», «EXPORT», «MIC», «REC»- y esa lista fallaba por
//  los dos lados a la vez: en chino y en arabe no acierta ninguna, «RECORTE» y
//  «RECORTAR» caian por contener «REC» sin tener nada que ver, y SISTEMA -la
//  UNICA que abre un dialogo nativo- no contenia ninguna de las cinco. Ver
//  `sinBanco` en `UiAudit.h`.
static void recogeControles (juce::Component& c,
                             juce::Array<juce::Button*>& botones,
                             juce::Array<juce::Slider*>& mandos)
{
    if (! c.isVisible()) return;

    if (auto* b = dynamic_cast<juce::Button*> (&c))
    {
        if (tapaDeBanco (*b))
            botones.add (b);
    }
    else if (auto* s = dynamic_cast<juce::Slider*> (&c))
    {
        mandos.add (s);
    }

    for (auto* k : c.getChildren()) recogeControles (*k, botones, mandos);
}

static void fuzz (MainComponent& mc, int semilla, int sesiones, int acciones)
{
    static const char* kFichas[] = { "pads", "pad2", "pad3", "sec", "secp", "paso", "song",
                                     "piano", "pianod", "mix", "xy", "set", "asp", "proj", "gest",
                                     "midi", "mixc", "cannom", "canal", "rack", "ranura", "chop",
                                     "manual", "expo", "" };
    static const int kAnchos[] = { 280, 320, 360, 393, 412, 480, 653, 915 };

    int peorSolapes = 0, peorFuera = 0, estados = 0;
    juce::String culpableSolape, culpableFuera;

    for (int ses = 0; ses < sesiones; ++ses)
    {
        juce::Random r (semilla * 7919 + ses);

        const int w = kAnchos[r.nextInt (juce::numElementsInArray (kAnchos))];
        const int h = kAnchos[r.nextInt (juce::numElementsInArray (kAnchos))];
        mc.setSize (juce::jmax (280, w), juce::jmax (280, h));
        Lang::set ((Lang::Id) r.nextInt (4));
        ZatiColours::setSkin (r.nextInt (4));
        //  Sin applySkin ni retranslateUi: son privados y no hace falta
        //  llamarlos aqui - auditOpen y resized vuelven a maquetar, que es lo
        //  que mide esta prueba. La carcasa y el idioma se cambian igual, y
        //  el siguiente repintado los coge.
        mc.auditOpen (kFichas[r.nextInt (juce::numElementsInArray (kFichas))]);

        for (int a = 0; a < acciones; ++a)
        {
            juce::Array<juce::Button*> botones;
            juce::Array<juce::Slider*> mandos;
            recogeControles (mc, botones, mandos);

            if (r.nextInt (5) == 0)
            {
                mc.auditOpen (kFichas[r.nextInt (juce::numElementsInArray (kFichas))]);
            }
            else if (! mandos.isEmpty() && r.nextBool())
            {
                auto* s = mandos[r.nextInt (mandos.size())];
                const auto lo = s->getMinimum(), hi = s->getMaximum();
                s->setValue (lo + r.nextDouble() * (hi - lo), juce::sendNotificationSync);
            }
            else if (! botones.isEmpty())
            {
                //  `pulsaTapa` y no `triggerClick()`: aquel es
                //  `postCommandMessage` y el bucle de mensajes no vuelve hasta
                //  que este fuzz entero ha terminado, asi que esta rama -una de
                //  cada tres acciones- no apretaba NADA y las dos reglas de
                //  abajo juzgaban el estado anterior a la accion.
                pulsaTapa (botones[r.nextInt (botones.size())]);
            }

            mc.resized();

            const auto hal = UiAudit::check (mc);
            ++estados;
            if (hal.solapes > peorSolapes)
            {
                peorSolapes = hal.solapes;
                culpableSolape = juce::String (semilla * 7919 + ses) + " " + juce::String (w) + "x" + juce::String (h)
                               + " accion " + juce::String (a);
            }
            if (hal.fuera > peorFuera)
            {
                peorFuera = hal.fuera;
                culpableFuera = juce::String (semilla * 7919 + ses) + " " + juce::String (w) + "x" + juce::String (h)
                              + " accion " + juce::String (a);
            }
        }
    }

    std::cout << "{\"fuzz\":1,\"estados\":" << estados
              << ",\"solapes\":" << peorSolapes
              << ",\"fuera\":" << peorFuera
              << ",\"solape_en\":\"" << culpableSolape << "\""
              << ",\"fuera_en\":\"" << culpableFuera << "\"}" << std::endl;
}

class ArtifactsApplication : public juce::JUCEApplication
{
public:
    ArtifactsApplication() = default;

    //  El nombre que se lee: "Zati Sampler". El del PROYECTO sigue siendo Zati
    //  -da nombre a las rutas de compilacion- y el identificador de Android
    //  sigue siendo com.artifacts.zati, que ES la app y no se puede tocar sin
    //  convertirla en otra distinta.
    //
    //  Estuvo una corrida diciendo "ARTiFACTS ZATI" porque una pregunta sobre
    //  como se llamaba el fichero de la release se leyo como una correccion
    //  del nombre de la app. ARTiFACTS es el estudio y firma esto; el nombre
    //  de la app es Zati Sampler.
    const juce::String getApplicationName() override       { return "Zati Sampler"; }
    const juce::String getApplicationVersion() override    { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override             { return true; }

    void initialise (const juce::String&) override
    {
        //  Before the window: every caption the interface builds is read
        //  through the table, and a component built in one language and then
        //  retranslated flickers on the first frame.
        ProjectStore::ensureTree();
        //  La caja negra, antes que nada: si algo de lo de abajo se cae, la
        //  linea que lo dice tiene que estar ya escribible. Ver Bitacora.h.
       #if JUCE_ANDROID
        //  EN LA CARPETA PRIVADA, y no en ZATI/. Lo publico pasa por FUSE y por
        //  MediaProvider, y si eso se atasca se atascan a la vez el hilo de
        //  mensajes leyendo los WAV y el vigilante escribiendo el parte: la
        //  captura del telefono traia el «no responde» y DETRAS de la ultima
        //  linea («ATASCO 1081 ms en pads/cargar») nada, ni un «ATASCO >=»,
        //  que el vigilante escribe al primer segundo de cualquier parada.
        //  Una caja negra que se para con el avion no es una caja negra.
        {
            const auto privada = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
            privada.createDirectory();
            const auto vieja = ProjectStore::home().getChildFile ("zati-bitacora.txt");
            const auto nueva = privada.getChildFile ("zati-bitacora.txt");
            //  La primera vez con esta APK, la de la vez anterior esta en ZATI/.
            if (! nueva.existsAsFile() && vieja.existsAsFile())
                vieja.copyFileTo (nueva);
            Bitacora::instalar (privada);

            //  Y la de la vez anterior se deja en ZATI/ para poder mandarla,
            //  desde una hebra: escribir en lo publico es justo lo que puede
            //  tardar sin tope.
            if (Bitacora::textoPrevio.isNotEmpty())
            {
                copiaBitacora.destino = vieja; copiaBitacora.texto = Bitacora::textoPrevio + "\n";
                copiaBitacora.startThread();   // con dueno: shutdown la espera (estabilidad#30)
            }
        }
       #else
        Bitacora::instalar (ProjectStore::home());
       #endif
        Lang::loadPreference();
        //  Before the window: every component captures colours as it is built,
        //  so a chassis applied afterwards would leave half the face on the
        //  previous one until something forced a restyle.
        ZatiColours::loadSkinPreference();

        //  The audit run picks its own language: a dump is comparable across
        //  the four only if the language is an input, not whatever the last
        //  session happened to leave in the preferences file.
        if (UiAudit::enabled())
        {
            //  Y la CARCASA, por lo mismo que el idioma: una foto solo es
            //  comparable si la piel es una ENTRADA y no lo que dejaran las
            //  preferencias de la ultima sesion. Hacia falta ademas para poder
            //  medir lo que solo falla en las oscuras - la lista de proyectos
            //  se pintaba con el chasis claro en las cuatro.
            if (const auto piel = UiAudit::env ("ZATI_SKIN"); piel.isNotEmpty())
                ZatiColours::setSkin (juce::jlimit (0, 3, piel.getIntValue()));

            const auto want = UiAudit::env ("ZATI_LANG");
            for (int i = 0; i < Lang::numLanguages; ++i)
                if (want == Lang::code ((Lang::Id) i))
                    Lang::set ((Lang::Id) i);
        }

        mainWindow = std::make_unique<MainWindow> (getApplicationName());

        //  El banner de la ficha no necesita ni ventana ni maquetado: se
        //  dibuja, se escribe y se sale.
        if (const auto banner = UiAudit::env ("ZATI_BANNER"); banner.isNotEmpty())
        {
            const auto size = UiAudit::env ("ZATI_BANNER_SIZE");
            const int bw = size.contains ("x") ? size.upToFirstOccurrenceOf ("x", false, false).getIntValue() : 1024;
            const int bh = size.contains ("x") ? size.fromFirstOccurrenceOf ("x", false, false).getIntValue() : 500;
            ZatiColours::setSkin (ZatiColours::kSkinDeFabrica);
            StoreArt::writeFeature (banner, juce::jmax (16, bw), juce::jmax (16, bh));
            quit();
            return;
        }

        //  EL ICONO DEL SPLASH, por la misma puerta: se dibuja, se escribe y
        //  se sale. Ver StoreArt::splashIcon.
        //
        //      ZATI_SPLASH=ci/splash.png ./Zati
        if (const auto sp = UiAudit::env ("ZATI_SPLASH"); sp.isNotEmpty())
        {
            const auto piel = UiAudit::env ("ZATI_SKIN");
            ZatiColours::setSkin (piel.isNotEmpty() ? juce::jlimit (0, 3, piel.getIntValue())
                                                    : ZatiColours::kSkinDeFabrica);
            const auto lado = UiAudit::env ("ZATI_SPLASH_LADO");
            StoreArt::writeSplash (sp, lado.isNotEmpty() ? lado.getIntValue() : 1024);
            quit();
            return;
        }

        //  acabado: el fondo horneado de una carcasa, para Tests/acabado.py.
        if (const auto fondo = UiAudit::env ("ZATI_FONDO"); fondo.isNotEmpty())
        {
            ZatiColours::setSkin (juce::jlimit (0, 3, UiAudit::env ("ZATI_SKIN").getIntValue()));
            juce::Image img (juce::Image::RGB, 400, 800, false);
            {
                juce::Graphics g (img);
                ZatiColours::pintaFondo (g, 400.0f, 800.0f);
            }
            juce::File f (fondo);
            f.deleteFile();
            juce::FileOutputStream out (f);
            juce::PNGImageFormat().writeImageToStream (img, out);
            out.flush();
            quit();
            return;
        }

        //  Y EL ICONO DEL LANZADOR, por la misma puerta y por la misma razon.
        //
        //  Projucer lo necesita como fichero en tiempo de compilacion, asi que
        //  `ci/icon.png` se genera con esto y se COMMITEA - igual que los .flac
        //  de Tools/fabrica.py: el fichero esta en el repositorio porque hace
        //  falta ahi, y el codigo esta para que se sepa de donde sale.
        //
        //      ZATI_ICONO=ci/icon.png ZATI_SKIN=0 ./Zati
        if (const auto icono = UiAudit::env ("ZATI_ICONO"); icono.isNotEmpty())
        {
            //  Y LA CARCASA SE ELIGE AQUI, no se hereda.
            //
            //  loadSkinPreference ya ha corrido mas arriba, asi que sin esta
            //  linea el icono que se commitea saldria en la carcasa en la que
            //  dejo la app la ultima persona que la abrio en esa maquina: el
            //  mismo comando daria cuatro dibujos distintos y ninguno diria por
            //  que. Por defecto la DE FABRICA, que es con la que la maquina se
            //  instala - un dibujo horneado tiene que elegir una, y la que
            //  toca es la que vera quien acabe de instalarla.
            //  Y por defecto la DE FABRICA -LACA-, que es con la que la
            //  maquina se instala: el icono es lo que hay dentro, y quien lo
            //  toque abre exactamente eso. Un dibujo horneado tiene que elegir
            //  una carcasa y la que toca es la que se va a ver al abrir.
            const auto piel = UiAudit::env ("ZATI_SKIN");
            ZatiColours::setSkin (piel.isNotEmpty() ? juce::jlimit (0, 3, piel.getIntValue())
                                                    : ZatiColours::kSkinDeFabrica);

            const auto lado = UiAudit::env ("ZATI_ICONO_LADO");
            //  Sin variable, EL DE FABRICA y no el cero: el banco tiene que
            //  medir el icono que se publica, y `getIntValue()` de una cadena
            //  vacia da 0, que es otro estilo. Ver StoreArt::kEstiloDeFabrica.
            const auto estv = UiAudit::env ("ZATI_ICONO_ESTILO");
            const auto est = estv.isNotEmpty()
                               ? (StoreArt::Estilo) juce::jlimit (0, 10, estv.getIntValue())
                               : StoreArt::kEstiloDeFabrica;

            //  Que sonido se ve por el hueco de la Z (solo el estilo 8). Ver
            //  StoreArt::sonidoDeLaMarca.
            if (const auto snd = UiAudit::env ("ZATI_ICONO_SONIDO"); snd.isNotEmpty())
                StoreArt::sonidoDeLaMarca = juce::jlimit (0, Kits::kNumSounds - 1, snd.getIntValue());
            const int ladoPx = lado.isNotEmpty() ? lado.getIntValue() : 1024;
            StoreArt::writeIcon (icono, ladoPx,
                                 UiAudit::env ("ZATI_ICONO_NUM") == "1",
                                 est);

            //  Y la mascara de la marca al lado, si la piden: es lo unico que
            //  le dice al banco que pixel del PNG es HUECO de la Z. Ver
            //  StoreArt::mascaraMarca.
            if (const auto msk = UiAudit::env ("ZATI_ICONO_MASCARA"); msk.isNotEmpty())
                StoreArt::writeMask (msk, ladoPx);

            //  Y lo unico que el PNG no puede decir: si la Z del icono y la de
            //  la marca de la cabecera siguen siendo la misma. Ver
            //  StoreArt::desacuerdoMarca.
            std::cout << "{\"icono\":\"z\",\"desacuerdo\":" << StoreArt::desacuerdoMarca()
                      << ",\"celdas\":\"";
            for (int f = 0; f < Iconos::kLadoMarca; ++f)
                for (int c = 0; c < Iconos::kLadoMarca; ++c)
                    std::cout << (Iconos::marcaCelda (f, c) ? 1 : 0);
            std::cout << "\"";
            //  Los dos materiales que se ven por el hueco de la Z, para que el
            //  banco pueda separar «esto es onda» de «esto es cristal» sin
            //  inventarse los colores: los da la app con sus propios tokens,
            //  que es lo mismo que ya hace con los pads de la cara.
            //  La tinta de la letra de `marcaPad`, para que el banco pueda
            //  buscar sus pixeles en el PNG sin repetir la cuenta del dibujo:
            //  es `bestOn` de dos tonos del zati, y quien la sabe es la app.
            //  La letra y el CUERPO de la tapa de `marcaPad`. El cuerpo hace
            //  falta para que el banco sepa donde acaba la TAPA: por debajo
            //  hay sombra, y sombra y fondo son los dos el zati oscurecido, asi
            //  que «lo que no es el fondo» se comia la sombra y daba la tapa 64
            //  px mas alta de lo que es.
            {
                const auto fr = Zati::colour (Zati::forPad (0));
                std::cout << ",\"marca_letra\":\""
                          << StoreArt::tintaDeLaMarca().toDisplayString (false)
                          << "\",\"marca_pad_cuerpo\":\""
                          << fr.darker (0.45f).overlaidWith (PadArt::cuerpoDe (fr, true))
                               .toDisplayString (false)
                          << "\",\"marca_pad_zati\":\"" << fr.toDisplayString (false) << "\"";
            }
            std::cout << ",\"marca_caja\":[" << StoreArt::ultimaCaja.getX() << ","
                      << StoreArt::ultimaCaja.getY() << "," << StoreArt::ultimaCaja.getRight()
                      << "," << StoreArt::ultimaCaja.getBottom() << "]"
                      << ",\"marca_recuadro\":[" << StoreArt::ultimoRecuadro.getX() << ","
                      << StoreArt::ultimoRecuadro.getY() << "," << StoreArt::ultimoRecuadro.getRight()
                      << "," << StoreArt::ultimoRecuadro.getBottom() << "]";
            std::cout << ",\"estilo\":" << (int) est
                      << ",\"marca_tapa\":\"" << ZatiColours::accent.toDisplayString (false)
                      << "\",\"marca_cuerpo\":[\"" << ZatiColours::chassisTop.toDisplayString (false)
                      << "\",\"" << ZatiColours::chassisBot.toDisplayString (false) << "\"]"
                      << ",\"marca_zatis\":[";
            for (int z = 0; z < Zati::kNumColours; ++z)
                std::cout << (z ? ",\"" : "\"") << Zati::colour (z).toDisplayString (false) << "\"";
            std::cout << "],\"sonido\":" << StoreArt::sonidoDeLaMarca;
            StoreArt::pintaPadsDeLaCara (std::cout);
            std::cout << "}" << std::endl;

            quit();
            return;
        }

        if (UiAudit::enabled())
            startAudit();
    }

    //  Lay out at the size asked for, open the sheet asked for, let the
    //  message loop settle the two, then measure and leave. Two ticks rather
    //  than one because opening a sheet triggers its own resized().
    void startAudit()
    {
        auto* c = content();
        if (c == nullptr) { quit(); return; }

        const auto size = UiAudit::env ("ZATI_SIZE");
        if (size.contains ("x"))
        {
            const int w = size.upToFirstOccurrenceOf ("x", false, false).getIntValue();
            const int h = size.fromFirstOccurrenceOf ("x", false, false).getIntValue();
            if (w > 0 && h > 0)
            {
                mainWindow->setSize (w, h);
                c->setSize (w, h);
            }
        }

        //  LEAVE THE APP AND COME BACK, n times, before measuring anything.
        //
        //  "I go out of the app for a while, or I lock the phone, and when I
        //  come back the sounds are no longer on the pads" is not a thing you
        //  can catch by looking at one launch. It is the suspend/resume pair,
        //  and it is exactly two calls.
        //
        //  But NOT YET: the session is restored on the first timer tick, and
        //  appSuspended autosaves whatever the machine holds. Suspending from
        //  here, before that tick, wrote an EMPTY state over the session's own
        //  state.xml - the bench destroying the thing it was built to measure,
        //  and reporting a clean pass while doing it. So the cycles wait for
        //  the same settle everything else waits for.
        const int cycles = UiAudit::env ("ZATI_CYCLE").getIntValue();

        juce::Timer::callAfterDelay (400, [this, cycles]
        {
            auto* cc = content();
            if (cc == nullptr) { quit(); return; }

            //  LA FABRICA, PUESTA ANTES DE MEDIR NADA.
            //
            //  Desde que se rinde fuera del hilo de mensajes -ver FabricaJob,
            //  eran 1691 ms de este hilo- los sesenta y cuatro sonidos van
            //  llegando por el temporizador, y estos 400 ms no dan para los
            //  cuatro bancos. Sin esto, TODAS las entradas del banco que miden
            //  con sonido dentro medirian un banco a medio llenar, que es la
            //  clase de fallo que pone las pruebas en verde midiendo otra cosa.
            cc->esperaFabrica();

            for (int i = 0; i < cycles; ++i)
            {
                cc->appSuspended();
                cc->appResumed();
            }

            //  El trabajo de mentira ANTES de abrir la ficha: cargar doce
            //  pads mueve la seleccion y vuelve a maquetar, y hacerlo despues
            //  dejaba la ficha abierta sobre un estado que ya no era el suyo.
            if (UiAudit::env ("ZATI_DEMO").isNotEmpty())
                cc->auditDemo();

            cc->auditOpen (UiAudit::env ("ZATI_OPEN"));

            juce::Timer::callAfterDelay (400, [this]
            {
                if (auto* c2 = content())
                {
                    c2->resized();

                    //  UNA FOTO, si la piden. Se saca del componente y no de
                    //  la pantalla del sistema: en el banco no hay pantalla, y
                    //  una captura del escritorio traeria el marco de la
                    //  ventana y el fondo del gestor.
                    //  Y CON ZATI_SPIN DELANTE, LA FOTO SE SACA AL FINAL del
                    //  giro y no antes: es la unica forma de fotografiar lo
                    //  que solo existe con la maquina sonando -las agujas de
                    //  la mesa-, que con la foto a la entrada salen a cero.
                    const auto shot = UiAudit::env ("ZATI_SHOT");
                    if (shot.isNotEmpty() && UiAudit::env ("ZATI_SPIN").isEmpty())
                    {
                        //  Y LA TINTA ANTES DE LA FOTO cuando se piden los
                        //  contornos. La lamina pinta en rojo la banda vacia
                        //  que `UiAudit::mideTinta` encuentra, y esa medida la
                        //  hace `dump`, que corre DESPUES: sin esto la lamina
                        //  saldria con los contornos y sin una sola banda
                        //  marcada, o sea sin lo que se ha venido a ver. Es la
                        //  misma figura que el `celdas.clear()` que estuvo en
                        //  `paint()` un rato: el orden de las dos pasadas es
                        //  parte de la medida.
                        if (UiAudit::contornosOn())
                            UiAudit::mideTodaLaTinta (*c2);

                        const double s = UiAudit::env ("ZATI_SHOT_SCALE").getDoubleValue();
                        UiAudit::snapshot (*c2, shot, s > 0.05 ? (float) s : 1.0f);
                    }
                    //  MUCHA GENTE TOCANDO, no un estado escogido.
                    //
                    //  ZATI_FUZZ=semilla,sesiones,acciones. Cada sesion sortea
                    //  un tamano, un idioma, una carcasa y una tirada de
                    //  acciones - abrir fichas, mover mandos, cambiar de banco
                    //  y de pagina - y despues de CADA una se comprueban las
                    //  dos reglas que no dependen del idioma. Un estado por
                    //  repintado en vez de uno por arranque de proceso: expo.py
                    //  mide 476 combinaciones fijas y esto mide las que a nadie
                    //  se le ocurrieron.
                    //  La misma comprobacion sobre el estado FIJO que pide
                    //  ZATI_SIZE/ZATI_OPEN, para poder contrastarla con lo que
                    //  dice expo.py del mismo estado. Una regla escrita dos
                    //  veces -aqui en C++ y alli en Python- que no se contrasta
                    //  es dos reglas.
                    //  LO QUE CUESTA PINTAR ESTO, por piezas. ZATI_PAINT=n
                    //  pinta el arbol n veces y despues cada hijo directo, y
                    //  saca la mediana de cada uno. Es la otra mitad de la
                    //  CPU: el motor se mide corriendo bloques y la cara no
                    //  se mide sola porque no la ejecuta nadie.
                    else if (const auto np = UiAudit::env ("ZATI_PAINT"); np.isNotEmpty())
                    {
                        UiAudit::paintCost (*c2, np.getIntValue());
                    }
                    else if (UiAudit::env ("ZATI_CHECK").isNotEmpty())
                    {
                        const auto h = UiAudit::check (*c2);
                        std::cout << "{\"check\":1,\"mirados\":" << h.mirados
                                  << ",\"solapes\":" << h.solapes
                                  << ",\"fuera\":" << h.fuera << "}" << std::endl;
                    }
                    else if (const auto fz = UiAudit::env ("ZATI_FUZZ"); fz.isNotEmpty())
                    {
                        juce::StringArray part;
                        part.addTokens (fz, ",", "");
                        const int semilla  = part.size() > 0 ? part[0].getIntValue() : 1;
                        const int sesiones = part.size() > 1 ? juce::jmax (1, part[1].getIntValue()) : 200;
                        const int acciones = part.size() > 2 ? juce::jmax (1, part[2].getIntValue()) : 30;
                        fuzz (*c2, semilla, sesiones, acciones);
                    }
                    //  CUANTA CPU GASTA ESTA APP SIN QUE NADIE LA TOQUE.
                    //
                    //  ZATI_SPIN=segundos deja la cara abierta y el transporte
                    //  rodando, y al terminar dice el tiempo de CPU de usuario
                    //  que se ha gastado el proceso. Es la unica medida que
                    //  incluye TODO a la vez - temporizador, repintados, el
                    //  motor - y la unica con la que se puede comparar un
                    //  antes y un despues sin discutir que etapa era cual.
                    //
                    //  Vuelve por otro camino porque no puede cerrar aqui: el
                    //  bucle de mensajes tiene que seguir corriendo o no hay
                    //  nada que medir.
                    //  QUE EL REPINTADO PARCIAL DEL CABEZAL NO SE DEJE NADA.
                    //
                    //  La rejilla de pasos ya no se repinta entera cuando el
                    //  cabezal se mueve: se repinta la union de donde estaba y
                    //  donde esta. Eso es correcto solo si TODO lo que cambia
                    //  de un fotograma al siguiente cae dentro de esa union, y
                    //  eso no se juzga leyendo el codigo - se pinta la rejilla
                    //  dos veces entera y se comparan los pixeles. Un fallo
                    //  aqui deja un rastro de marcas por la rejilla, que es el
                    //  tipo de fallo que solo se ve en un video.
                    //  LAS SEIS OPERACIONES DE ARREGLO. Ver auditArrange.
                    //  TODAS LAS PAGINAS, EN EL MISMO PROCESO.
                    //
                    //  El banco abre UNA ficha por arranque, y por eso no vio
                    //  que las tres tapas de la pagina PASO se quedaban con
                    //  sus coordenadas al volver a PASOS - dibujadas encima de
                    //  la fila de COMPAS. Un control que no se maqueta en la
                    //  pagina que se ve conserva el sitio de la anterior, y eso
                    //  solo aparece si CAMBIAS de pagina, que es lo que hace
                    //  una persona y lo que ningun arranque limpio hace.
                    //
                    //  Se recorre la lista entera, ida y vuelta, y despues de
                    //  CADA cambio se miran las dos reglas que no dependen del
                    //  idioma. Ida y vuelta porque el fallo es de residuo: solo
                    //  se ve al VOLVER a una pagina que ya se habia dejado.
                    else if (UiAudit::env ("ZATI_PAGES").isNotEmpty())
                    {
                        static const char* kFichas[] =
                        { "pads", "pad2", "pad3", "sec", "secp", "paso", "song", "piano",
                          "pianod", "mix", "mixc", "cannom", "canal", "set", "proj", "midi", "midf", "gest",
                          "rack", "ranura", "chop",
                          "inst", "manual", "expo", "browse", "xy" };
                        const int n2 = juce::numElementsInArray (kFichas);

                        int peorSolapes = 0, peorFuera = 0, mirados = 0;
                        juce::String culpable;

                        //  Ida, vuelta, y otra vez ida: el residuo de la
                        //  primera pasada solo se nota en la segunda.
                        for (int vuelta = 0; vuelta < 3; ++vuelta)
                            for (int k = 0; k < n2; ++k)
                            {
                                const int i = (vuelta % 2 == 0) ? k : (n2 - 1 - k);
                                c2->auditOpen (kFichas[i]);
                                c2->resized();

                                const auto h = UiAudit::check (*c2);
                                ++mirados;
                                if (h.solapes > 0 || h.fuera > 0)
                                    std::cout << "{\"ficha\":\"" << kFichas[i]
                                              << "\",\"vuelta\":" << (vuelta + 1)
                                              << ",\"solapes\":" << h.solapes
                                              << ",\"fuera\":" << h.fuera
                                              << ",\"quien\":\"" << UiAudit::esc (h.quien)
                                              << "\"}" << std::endl;
                                if (h.solapes > peorSolapes || h.fuera > peorFuera)
                                    culpable = juce::String (kFichas[i]) + " (vuelta "
                                             + juce::String (vuelta + 1) + "): " + h.quien;
                                peorSolapes = juce::jmax (peorSolapes, h.solapes);
                                peorFuera   = juce::jmax (peorFuera,   h.fuera);
                            }

                        std::cout << "{\"paginas\":" << mirados
                                  << ",\"solapes\":" << peorSolapes
                                  << ",\"fuera\":" << peorFuera
                                  << ",\"culpable\":\"" << UiAudit::esc (culpable) << "\"}"
                                  << std::endl;
                    }
                    else if (UiAudit::env ("ZATI_PROJ").isNotEmpty())
                    {
                        c2->auditProject();
                    }
                    //  PROYECTOS DE OTRA EPOCA, congelados en Tests/proyectos.
                    //  Ver auditViejos: es la unica forma de comprobar que "lo
                    //  que no esta en el fichero vale su defecto ANTIGUO", que
                    //  esta escrito ocho veces en comentarios y no lo media
                    //  nadie porque todos los caminos del banco guardan y leen
                    //  con el binario de hoy.
                    else if (const auto v = UiAudit::env ("ZATI_VIEJO"); v.isNotEmpty())
                    {
                        c2->auditViejos (v);
                    }
                    else if (UiAudit::env ("ZATI_ARR").isNotEmpty())
                    {
                        c2->auditArrange();
                    }
                    //  LA DECISION DEL CARRIL RAPIDO. Ver Tests/audio.py.
                    else if (UiAudit::env ("ZATI_AUDIO").isNotEmpty())
                    {
                        c2->auditAudio();
                    }
                    //  LO QUE CUESTA GUARDAR EL ESTADO. Ver Tests/atasco.py.
                    else if (UiAudit::env ("ZATI_ESTADO").isNotEmpty())
                    {
                        c2->auditEstado();
                    }
                    //  Y LO QUE CUESTA CADA TAPA Y CADA MANDO, uno por uno. La
                    //  otra mitad de Tests/atasco.py: ZATI_ESTADO mide una
                    //  lista escrita a mano y esto no enumera nada. Ver
                    //  auditTapas.
                    else if (UiAudit::env ("ZATI_TAPAS").isNotEmpty())
                    {
                        c2->auditTapas();
                    }
                    //  ABRIR EL DISPOSITIVO: cuantas aperturas cuesta volver
                    //  del fondo y cuantas veces se pregunta al driver por la
                    //  rafaga al pintar AJUSTES · AUDIO. Ver auditRevive.
                    else if (UiAudit::env ("ZATI_REVIVE").isNotEmpty())
                    {
                        c2->auditRevive();
                    }
                    //  GUARDAR SIN HUECOS. Ver Tests/guardado.py.
                    else if (UiAudit::env ("ZATI_GUARDADO").isNotEmpty())
                    {
                        c2->auditGuardado();
                    }
                    //  LA FERIA, HALLAZGO POR HALLAZGO. Ver Tests/feria.py.
                    else if (UiAudit::env ("ZATI_FERIA").isNotEmpty())
                    {
                        c2->auditFeria();
                    }
                    //  LAS DOS SELECCIONES DE RANGO, en una sola corrida. Ver
                    //  Tests/sel.py y auditSelecciones.
                    else if (UiAudit::env ("ZATI_SEL").isNotEmpty())
                    {
                        c2->auditSelecciones();
                    }
                    else if (UiAudit::env ("ZATI_NUEVO").isNotEmpty())
                    {
                        c2->auditNuevo();
                    }
                    //  CUANTO CUESTA EL PRIMER SONIDO. Ver Tests/carga.py.
                    else if (UiAudit::env ("ZATI_PRIMER").isNotEmpty())
                    {
                        c2->auditPrimerSonido();
                    }
                    //  GUARDAR EL BANCO COMO KIT, y volcar lo que quedo en el
                    //  disco. Ver Tests/kit.py.
                    else if (const auto kit = UiAudit::env ("ZATI_KIT"); kit.isNotEmpty())
                    {
                        c2->auditKit (kit);
                    }
                    else if (UiAudit::env ("ZATI_PIANO").isNotEmpty())
                    {
                        c2->auditPiano();
                    }
                    //  LAS SEIS RANURAS. Ver Tests/ranuras.py.
                    else if (UiAudit::env ("ZATI_RANURAS").isNotEmpty())
                    {
                        c2->auditRanuras();
                    }
                    //  LA MESA ENTRE LOS PADS Y LOS EFECTOS. Ver
                    //  Tests/canales.py.
                    else if (UiAudit::env ("ZATI_CANALES").isNotEmpty())
                    {
                        c2->auditCanales();
                    }
                    //  LOS PASOS NO SE PISAN Y EL TAPEO ES PLANO. Ver
                    //  Tests/pasos.py.
                    else if (UiAudit::env ("ZATI_PASOS").isNotEmpty())
                    {
                        c2->auditPasos();
                    }
                    //  LA FILA DEL RACK: inserto contra envio, y la miniatura.
                    //  Ver Tests/rack.py.
                    else if (UiAudit::env ("ZATI_RACK").isNotEmpty())
                    {
                        c2->auditRack();
                    }
                    //  tempo#sincro: AL TEMPO en la ficha del pad. Ver Tests/tempo.py.
                    else if (UiAudit::env ("ZATI_TEMPO").isNotEmpty())
                    {
                        c2->auditTempo();
                    }
                    //  LOS PRESETS DE CADA EFECTO. Ver Tests/presets.py.
                    else if (UiAudit::env ("ZATI_PRESETS").isNotEmpty())
                    {
                        c2->auditFxPresets();
                    }
                    //  LOS MODOS ARMADOS: SOLO desde la cara, y que el LIENZO
                    //  diga que hay un modo puesto. Ver Tests/modos.py.
                    else if (UiAudit::env ("ZATI_MODOS").isNotEmpty())
                    {
                        c2->auditModos();
                    }
                    //  EL EQ Y SU CURVA. Ver Tests/eq.py.
                    else if (UiAudit::env ("ZATI_EQ").isNotEmpty())
                    {
                        c2->auditEq();
                    }
                    //  LA FAMILIA DE DINAMICA. Ver Tests/dinamica.py.
                    else if (UiAudit::env ("ZATI_DYN").isNotEmpty())
                    {
                        c2->auditDinamica();
                    }
                    //  LA AUTOMATIZACION. Ver Tests/auto.py.
                    else if (UiAudit::env ("ZATI_AUTO").isNotEmpty())
                    {
                        c2->auditAuto();
                    }
                    //  LA GUIA: textos, capitulos y el patron. Ver Tests/tour.py.
                    else if (UiAudit::env ("ZATI_GUIA").isNotEmpty())
                    {
                        c2->auditGuia();
                    }
                    //  EL PLATO QUE SE ELIGE. Ver Tests/plato.py.
                    else if (UiAudit::env ("ZATI_PLATO").isNotEmpty())
                    {
                        c2->auditPlato();
                    }
                    //  EL MIDI DEL PIANO ROLL. Ver Tests/midi.py.
                    else if (UiAudit::env ("ZATI_MIDI").isNotEmpty())
                    {
                        c2->auditMidi();
                    }
                    //  EL BANCO DE TOMAS. Ver Tests/tomas.py.
                    else if (UiAudit::env ("ZATI_TOMAS").isNotEmpty())
                    {
                        c2->auditTomas();
                    }
                    //  LA CUENTA ATRAS Y EL METRONOMO. Ver Tests/cuenta.py.
                    else if (UiAudit::env ("ZATI_CUENTA").isNotEmpty())
                    {
                        c2->auditCuenta();
                    }
                    //  QUE LA APP SE VEA IGUAL A 60 QUE A 120. Ver Tests/fps.py.
                    else if (UiAudit::env ("ZATI_BALISTICA").isNotEmpty())
                    {
                        c2->auditBalistica();
                    }
                    //  LA BANDA DE AUDIO DE LA CANCION. Ver Tests/clips.py.
                    else if (UiAudit::env ("ZATI_CLIPS").isNotEmpty())
                    {
                        c2->auditClips();
                    }
                    //  EL CATALOGO DE CONTENIDO Y EL CANDADO. Ver Tests/dlc.py.
                    else if (UiAudit::env ("ZATI_DLC").isNotEmpty())
                    {
                        c2->auditDlc();
                    }
                    //  16 NIVELES. Ver Tests/niveles.py.
                    else if (UiAudit::env ("ZATI_NIVELES").isNotEmpty())
                    {
                        c2->auditNiveles();
                    }
                    //  LOS 384 INSTRUMENTOS. Ver Tests/instr.py. La variable
                    //  lleva LA CARPETA donde dejar los ficheros, no un uno:
                    //  son 66 MB de temporales y el banco quiere ponerlos donde
                    //  los va a borrar.
                    else if (UiAudit::env ("ZATI_INSTR").isNotEmpty())
                    {
                        c2->auditInstr();
                    }
                    //  LOS OCHO KITS POR ESTILOS, que no se cargan solos al abrir
                    //  y por eso no salen en la sesion. Ver Tests/kits.py. Lleva
                    //  la carpeta donde dejarlos, igual que la de arriba.
                    else if (UiAudit::env ("ZATI_KITS").isNotEmpty())
                    {
                        const auto kd = juce::File (UiAudit::env ("ZATI_KITS"));
                        kd.createDirectory();
                        for (int k = 64; k < Kits::kNumSounds; ++k)
                            if (auto sb = Kits::render (k))
                            {
                                auto kf = kd.getChildFile ("kit" + juce::String (k).paddedLeft ('0', 3) + ".wav");
                                juce::WavAudioFormat wf;
                                std::unique_ptr<juce::AudioFormatWriter> kw (wf.createWriterFor (new juce::FileOutputStream (kf), Kits::kRate,
                                                                             (unsigned int) sb->buffer.getNumChannels(), 24, {}, 0));
                                if (kw != nullptr) kw->writeFromAudioSampleBuffer (sb->buffer, 0, sb->buffer.getNumSamples());
                            }
                    }
                    //  EL JUEGO DE ICONOS. Ver Tests/iconos.py: los tres
                    //  numeros de un dibujo -que quepa, que tenga tinta y que
                    //  no sea otro- y no una captura de pantalla.
                    else if (const auto ic = UiAudit::env ("ZATI_ICONOS"); ic.isNotEmpty())
                    {
                        UiAudit::volcadoIconos (juce::jlimit (8, 64, ic.getIntValue() > 1 ? ic.getIntValue() : 24));
                    }
                    else if (const auto tp = UiAudit::env ("ZATI_TAPA"); tp.isNotEmpty())
                    {
                        UiAudit::volcadoTapa (tp.getIntValue() > 1 ? tp.getIntValue() : 8);
                    }
                    else if (UiAudit::env ("ZATI_VIVO").isNotEmpty())
                    {
                        c2->auditVivo();
                    }
                    else if (const auto ex = UiAudit::env ("ZATI_EXPORT"); ex.isNotEmpty())
                    {
                        //  asinc / cancel se van por el camino de verdad - hilo
                        //  aparte y temporizador - y cierran ellos la app.
                        if (ex == "asinc" || ex == "cancel")
                        {
                            c2->auditExportAsync (ex == "cancel");
                            return;
                        }
                        c2->auditExport();
                    }
                    else if (UiAudit::env ("ZATI_HEAD").isNotEmpty())
                    {
                        StepGrid rejilla;
                        rejilla.setSize (380, 320);

                        bool celdas[StepGrid::kLanes * 64] = {};
                        signed char notas[StepGrid::kLanes * 64] = {};
                        int  zatis[StepGrid::kLanes];
                        bool cargados[StepGrid::kLanes];
                        for (int i = 0; i < StepGrid::kLanes; ++i) { zatis[i] = i % 8; cargados[i] = (i % 3) != 0; }
                        for (int st = 0; st < 64; ++st)
                            for (int p = 0; p < StepGrid::kLanes; ++p)
                                celdas[st * StepGrid::kLanes + p] = ((st + p) % 5) == 0;

                        auto pinta = [&rejilla] (juce::Image& img)
                        {
                            img.clear (img.getBounds());
                            juce::Graphics g (img);
                            rejilla.paintEntireComponent (g, false);
                        };

                        juce::Image a (juce::Image::ARGB, 380, 320, true);
                        juce::Image b (juce::Image::ARGB, 380, 320, true);

                        int fuera = 0, comparados = 0;
                        //  Barrido completo de un compas, en pasos de fase de
                        //  0.05: dentro de una celda y saltando de una a la
                        //  siguiente, que son los dos casos distintos.
                        for (int k = 0; k <= 16 * 20; ++k)
                        {
                            const int   paso = juce::jmin (15, k / 20);
                            const float fase = (float) (k % 20) / 20.0f;

                            rejilla.setSource (celdas, zatis, cargados, notas, 16, 0, paso, 3, fase, 0);
                            pinta (a);

                            const int   paso2 = juce::jmin (15, (k + 1) / 20);
                            const float fase2 = (float) ((k + 1) % 20) / 20.0f;
                            const auto  zona  = rejilla.marcaDe (paso);

                            rejilla.setSource (celdas, zatis, cargados, notas, 16, 0, paso2, 3, fase2, 0);
                            const auto zona2 = rejilla.marcaDe (paso2);
                            pinta (b);

                            const auto union_ = zona.getUnion (zona2);
                            for (int y = 0; y < 320; ++y)
                                for (int x = 0; x < 380; ++x)
                                {
                                    ++comparados;
                                    if (a.getPixelAt (x, y) == b.getPixelAt (x, y)) continue;
                                    if (! union_.contains (x, y)) ++fuera;
                                }
                        }

                        std::cout << "{\"cabezal\":1,\"pixeles\":" << comparados
                                  << ",\"fuera_de_la_zona\":" << fuera << "}" << std::endl;

                        //  Y LA ONDA, que es la tercera rejilla con cabezal y
                        //  la ultima en dejar de repintarse entera. Aqui el
                        //  cabezal arrastra ademas un RASTRO que crece detras
                        //  de el, asi que la union de las dos marcas tiene que
                        //  cubrir tambien el trozo de rastro que aparece entre
                        //  ellas: eso no se juzga leyendo el codigo.
                        {
                            WaveformDisplay onda;
                            onda.setSize (380, 120);
                            onda.setSample (Kits::render (0));
                            onda.setTrim (0.1f, 0.9f);

                            auto pintaOnda = [&onda] (juce::Image& img)
                            {
                                img.clear (img.getBounds());
                                juce::Graphics g (img);
                                onda.paintEntireComponent (g, false);
                            };

                            juce::Image oa (juce::Image::ARGB, 380, 120, true);
                            juce::Image ob (juce::Image::ARGB, 380, 120, true);
                            int fueraO = 0, compO = 0;

                            //  Doscientos pasos de 0 a 1: el cabezal cruza la
                            //  onda entera con saltos de menos de dos pixeles,
                            //  que es el tamano de salto que da un tick.
                            for (int k = 0; k < 200; ++k)
                            {
                                const float p0 = (float) k / 200.0f;
                                const float p1 = (float) (k + 1) / 200.0f;

                                onda.setPlayhead (p0);
                                pintaOnda (oa);
                                const auto z0 = onda.marcaDe (p0);
                                onda.setPlayhead (p1);
                                pintaOnda (ob);
                                const auto zona = z0.getUnion (onda.marcaDe (p1));

                                for (int y = 0; y < 120; ++y)
                                    for (int x = 0; x < 380; ++x)
                                    {
                                        ++compO;
                                        if (oa.getPixelAt (x, y) == ob.getPixelAt (x, y)) continue;
                                        if (! zona.contains (x, y)) ++fueraO;
                                    }
                            }

                            std::cout << "{\"cabezal\":\"onda\",\"pixeles\":" << compO
                                      << ",\"fuera_de_la_zona\":" << fueraO << "}" << std::endl;
                        }
                    }
                    else if (const auto sp = UiAudit::env ("ZATI_SPIN"); sp.isNotEmpty())
                    {
                        c2->auditPlay (true);
                        const int ventana = c2->getWidth() * c2->getHeight();
                        const auto t0 = std::clock();
                        UiAudit::fondosPintados = 0;
                        UiAudit::pixelesPintados = 0;
                        UiAudit::cuadrosPintados = 0;
                        UiAudit::vblanksVistos   = 0;
                        UiAudit::cuadrosSaltados = 0;
                        UiAudit::cadenciaCambios = 0;
                        UiAudit::huecoPeorMs     = 0.0;
                        UiAudit::huecoCubos.fill (0);
                        juce::Timer::callAfterDelay (juce::jmax (1, sp.getIntValue()) * 1000,
                                                     [t0, ventana, c2]
                        {
                            const double ms = 1000.0 * (double) (std::clock() - t0) / (double) CLOCKS_PER_SEC;
                            //  La foto del final del giro, si la piden: ver arriba.
                            if (const auto foto = UiAudit::env ("ZATI_SHOT"); foto.isNotEmpty())
                            {
                                const double esc = UiAudit::env ("ZATI_SHOT_SCALE").getDoubleValue();
                                UiAudit::snapshot (*c2, foto, esc > 0.05 ? (float) esc : 1.0f);
                            }
                            std::cout << "{\"spin\":1,\"cpu_ms\":" << ms
                                      << ",\"fondos\":" << UiAudit::fondosPintados
                                      << ",\"pixeles\":" << UiAudit::pixelesPintados
                                      << ",\"cuadros\":" << UiAudit::cuadrosPintados
                                      << ",\"ventana\":" << ventana
                                      << ",\"piano_ticks\":" << UiAudit::pianoTicks
                                      << ",\"cabezal_piano\":" << UiAudit::cabezalPiano
                                      //  Y EL PICO DEL ESPECTRO DEL CRISTAL, que es lo
                                      //  unico que separa una capa que DIBUJA de una que
                                      //  esta ahi: se lee sonando y callada, y las dos
                                      //  cifras son la medida. Ver SpectrumDisplay.
                                      << ",\"espectro_db\":" << c2->auditPicoEspectro()
                                      //  LA FLUIDEZ, que es la pregunta que la media
                                      //  de cuadros no puede contestar. Ver UiAudit.
                                      << ",\"vblanks\":" << UiAudit::vblanksVistos
                                      << ",\"saltados\":" << UiAudit::cuadrosSaltados
                                      << ",\"cadencia_cambios\":" << UiAudit::cadenciaCambios
                                      << ",\"hueco_peor_ms\":" << UiAudit::huecoPeorMs
                                      << ",\"huecos\":[";
                            for (size_t i = 0; i < UiAudit::huecoCubos.size(); ++i)
                                std::cout << (i ? "," : "") << UiAudit::huecoCubos[i];
                            std::cout << "]";
                            //  EL CUADRO DEL TELEFONO, despues del giro y con
                            //  la maquina todavia sonando. Ver
                            //  `auditCuadroTelefono`. `ZATI_CUADRO` es la
                            //  escala: 2.625 es la de un 412x915 de verdad.
                            if (const auto ce = UiAudit::env ("ZATI_CUADRO"); ce.isNotEmpty())
                            {
                                //  Y antes, lo que dejo el giro DE VERDAD: los
                                //  temporizadores sonando invalidan lo suyo y
                                //  la ventana lo pinta por la imagen. A la
                                //  escala de la ventana, que con la del
                                //  telefono la imagen se rehace entera y no
                                //  queda nada viejo que ver.
                                juce::Rectangle<int> cajaVivo;
                                juce::String quienVivo;
                                double miradoVivo = 0.0;
                                const int vivo = c2->auditCaraVieja (
                                    (float) juce::Component::getApproximateScaleFactorForComponent (c2),
                                    cajaVivo, quienVivo, miradoVivo);
                                std::cout << ",\"cuadro_vivo\":" << vivo
                                          << ",\"cuadro_vivo_mirado\":" << miradoVivo
                                          << ",\"cuadro_vivo_caja\":[" << cajaVivo.getX() << ","
                                          << cajaVivo.getY() << "," << cajaVivo.getWidth() << ","
                                          << cajaVivo.getHeight() << "]"
                                          << ",\"cuadro_vivo_en\":\"" << UiAudit::esc (quienVivo) << "\"";
                                double ventanasCuadro = -1.0, miradoCuadro = 0.0;
                                int distintosCuadro = -1, movidosCuadro = 0;
                                auto orden = c2->auditCuadroTelefono (
                                                 juce::jlimit (0.5f, 4.0f, (float) ce.getDoubleValue()),
                                                 60, ventanasCuadro, distintosCuadro, movidosCuadro,
                                                 miradoCuadro);
                                std::sort (orden.begin(), orden.end());
                                std::cout << ",\"cuadro_ventanas\":" << ventanasCuadro
                                          << ",\"cuadro_distintos\":" << distintosCuadro
                                          << ",\"cuadro_movidos\":" << movidosCuadro
                                          << ",\"cuadro_mirado\":" << miradoCuadro
                                          << ",\"cuadro_muestras\":" << orden.size();
                                if (! orden.empty())
                                    std::cout << ",\"cuadro_ms_mediana\":" << orden[orden.size() / 2]
                                              << ",\"cuadro_ms_p95\":" << orden[(orden.size() * 95) / 100];
                            }
                            //  Y LOS OPACOS. Ver `auditOpacos`: uno que no
                            //  cubre su caja deja lo de debajo a medio mezclar
                            //  en la imagen de la cara, y nada lo repinta.
                            //  Al final: pintar la cara pasa por la imagen y
                            //  la pone al dia, y lo de arriba mira lo que el
                            //  giro dejo tal cual.
                            {
                                int opacos = 0;
                                const int huecos = c2->auditOpacos (opacos);
                                std::cout << ",\"opacos\":" << opacos
                                          << ",\"opacos_huecos\":" << huecos;
                            }
                            std::cout << "}" << std::endl;
                            quit();
                        });
                        return;
                    }
                    else
                    {
                        UiAudit::dump (*c2);
                    }
                }
                quit();
            });
        });
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        UiAudit::lienzo = {};   // estabilidad#28
        //  La ultima linea. Sin ella, "el ultimo paso" no significa nada: es la
        //  que separa cerrarse a la mitad de cerrarse bien.
        copiaBitacora.stopThread (1500);   // estabilidad#30
        Bitacora::finLimpio();
        //  Y el vigilante de atascos, que mira el descriptor que esto acaba de
        //  dejar de usar. Ver Bitacora::para.
        Bitacora::para();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    //  Android calls these from the activity's onPause/onResume. Without them
    //  the audio stream, the microphone and the unsaved session all survived
    //  into the background, where none of the three does anything useful.
    //  ATRAS cierra la ficha de arriba, y sin nada abierto manda la tarea al
    //  fondo. Ver cierraLoDeArriba y Sistema::alFondo.
    bool backButtonPressed() override
    {
        if (auto* c = content(); c != nullptr && c->cierraLoDeArriba()) return true;
        return Sistema::alFondo();
    }

    void suspended() override   { if (auto* c = content()) c->appSuspended(); }
    void resumed()   override   { if (auto* c = content()) c->appResumed(); }

    // ---- Top-level window ----
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (juce::String name)
            : DocumentWindow (name,
                              juce::Desktop::getInstance().getDefaultLookAndFeel()
                                  .findColour (juce::ResizableWindow::backgroundColourId),
                              DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);

           #if JUCE_IOS || JUCE_ANDROID
            setFullScreen (true);
           #else
            setResizable (true, true);
            centreWithSize (getWidth(), getHeight());
           #endif

            setVisible (true);
        }

        //  Y ESCAPE, lo mismo. Llega aqui subiendo desde lo que tenga el foco,
        //  o directo cuando no lo tiene nadie, que es lo normal en esta app.
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey)
                if (auto* c = dynamic_cast<MainComponent*> (getContentComponent()))
                    return c->cierraLoDeArriba();
            return DocumentWindow::keyPressed (k);
        }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    struct CopiaBitacora final : juce::Thread
    {
        CopiaBitacora() : juce::Thread ("zati-copia-bitacora") {}
        void run() override { destino.replaceWithText (texto); }
        juce::File destino; juce::String texto;
    } copiaBitacora;

    MainComponent* content() const
    {
        return mainWindow != nullptr
                 ? dynamic_cast<MainComponent*> (mainWindow->getContentComponent())
                 : nullptr;
    }

    std::unique_ptr<MainWindow> mainWindow;
};

#if JUCE_ANDROID
//  JUCE la busca por NOMBRE en la biblioteca (juce_Messaging_android.cpp). Con
//  -fvisibility=hidden y --gc-sections el enlazador la tiraba, y con ella la app entera.
extern "C" __attribute__ ((visibility ("default"), used)) juce::JUCEApplicationBase* juce_CreateApplication();
#endif
START_JUCE_APPLICATION (ArtifactsApplication)
