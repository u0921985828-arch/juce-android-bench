#include "AudioEngine.h"
#include <thread>
#include <cmath>
#include <limits>

//  `fastTanh` VIVE AHORA EN LA CABECERA (`AudioEngine::fastTanh`).
//
//  Estaba en un namespace anonimo aqui, que es correcto mientras el unico
//  cliente sea esta unidad. Desde que el visor del plato DIBUJA la curva de
//  DRV hay un segundo, y dibujarla con `std::tanh` seria dibujar una curva que
//  el motor no hace: este es un Pade acotado en +-5, y esa cota es una de las
//  cuatro barreras que impiden que una muestra de 1e30 apague la maquina.
using juce::jlimit;


// ============================================================================
//  AudioEngine implementation. See AudioEngine.h for the threading contract.
// ============================================================================

AudioEngine::AudioEngine()
{
    ultimaNota.fill (-999);   // LS6
    //  Y CUANTOS INSERTOS HAY LO CUENTA `fxSustituye`, que es la unica linea
    //  que separa las dos familias. La comprobacion vive AQUI -dentro del
    //  cuerpo de una funcion miembro- y no al lado de `kNumIns`, porque el
    //  cuerpo de una funcion miembro es un contexto de clase COMPLETA y el
    //  cuerpo de la clase no lo es: `kNumBuses` necesita el numero antes de
    //  que la clase acabe. El dia que un tipo nuevo entre como inserto y a
    //  `kNumIns` se le olvide subir, esto deja de compilar en vez de dejar
    //  quince canales sin bus.
    static_assert (contarInsertos() == kNumIns,
                   "kNumIns se ha quedado por detras de fxSustituye");
    //  Y la hermana, por lo mismo: el dia que un tipo nuevo sea de su canal y a
    //  `kNumPorCanal` se le olvide subir, esto deja de compilar en vez de dejar
    //  treinta y un canales indexando el bus de otro.
    static_assert (contarPorCanal() == kNumPorCanal,
                   "kNumPorCanal se ha quedado por detras de fxPorCanal");
    static_assert (insertoImplicaCanal(),
                   "un inserto tiene que ser de su canal: su estado en el motor es uno");

    //  LOS PARAMETROS DE LOS EFECTOS, DE SU TABLA. Estaban en diecinueve
    //  llaves de inicializacion repartidas por la cabecera mas dos arrays de
    //  cuatro, y ahora son una tabla al lado de `fxP`, que es lo que hace que
    //  un tipo nuevo sea una fila. Y aqui y no en `prepareToPlay`: esa se
    //  vuelve a llamar en cada cambio de ruta, asi que devolver un efecto a su
    //  valor de fabrica ahi significaria que enchufar unos cascos deshace el
    //  ecualizador en mitad de una sesion.
    for (auto& fila : fxP)
        for (int f = 0; f < kNumFx; ++f)
        {
            for (int par = 0; par < 3; ++par)
                fila[(size_t) f][(size_t) par].store (kFxDef[f][par], std::memory_order_relaxed);
            //  Y los cuatro de la tanda 32 nacen en la constante que sustituyen.
            for (int par = 4; par < kNumParFx; ++par)
                fila[(size_t) f][(size_t) par].store (defectoFx (f, par), std::memory_order_relaxed);
            //  Y EL CUARTO NACE EN CERO, o sea LIBRE. `kFxDef` sigue teniendo
            //  tres columnas a proposito: el enganche no es un valor de fabrica
            //  del efecto -no lo ensena ningun mando de los tres- y darle una
            //  fila alli obligaria a `Tests/ranuras.py` a comparar contra un
            //  cuarto `spec` que la cara no tiene.
            fila[(size_t) f][3].store (0.0f, std::memory_order_relaxed);
        }
    //  Y el EQ, que ademas los APLICA: ver setFxParam. En los DIECISEIS, que
    //  un inserto es de un canal y los quince que nadie ha tocado todavia
    //  tienen que nacer donde nace el cero.
    for (auto& I : ins)
    {
        I.eqFx.ponAncho  (kFxDef[kFxEq][0]);
        I.eqFx.ponSalida (kFxDef[kFxEq][1]);
    }

    for (auto& l : patternLength) l.store (kLargoPorDefecto, std::memory_order_relaxed);

    //  -1 is "silent". Zero-initialised would mean "parked at the very start",
    //  and the UI would draw a read head on a pad that has never played.
    for (auto& p : padPos) p.store (-1.0f, std::memory_order_relaxed);

    //  AUTOCUT on, on every pad. Retriggering a pad over its own tail is the
    //  exception, not the rule: it is what a held chord wants and what a hat,
    //  a stab or a vocal played fast does not. The switch is still there to
    //  turn it off per pad.
    for (auto& c : padSelfCut) c.store (true, std::memory_order_relaxed);

    //  ANCHO a uno, o sea "como viene la muestra". Aqui y no en prepareToPlay:
    //  esa se llama otra vez cada vez que el telefono cambia de ruta, y con
    //  esto dentro, enchufar unos cascos devolveria los sesenta y cuatro pads a
    //  su ancho de fabrica en mitad de una sesion. Cero -que es lo que deja un
    //  array de atomicos- seria peor todavia: la maquina entera en mono.
    for (auto& w : padAncho) w.store (1.0f, std::memory_order_relaxed);

    //  NINGUN PAD MANDA A NINGUN EFECTO, y el cero es el sitio del que se sale.
    //
    //  Estaba al reves - los 64 pads a tope en los seis envios - con el
    //  argumento de que asi encender un efecto se oye en todo el kit. Y se oye:
    //  en TODO el kit, que es justo el problema. Abrir el delay metia en la cola
    //  el bombo, la caja y los sesenta y dos sonidos restantes, asi que la
    //  primera media hora con la maquina se iba en BAJAR cinco envios por cada
    //  uno que querias. Una mezcla se hace subiendo lo que quieres, no apagando
    //  lo que no.
    //
    //  Y de paso sale gratis en CPU: con la mascara a cero el camino de envios
    //  por pad no se recorre hasta que alguien sube el primero.
    //  Y AHORA EL DUEÑO ES EL CANAL, asi que el cero vive en `canalSend`. El
    //  recorte del pad nace en UNO —neutro—, que es lo que hace que un fichero
    //  SIN la propiedad `sends` -o sea uno nuevo- suene por lo que el canal
    //  diga y nada mas. Un cero aqui dejaria la maquina muda pasara lo que
    //  pasara con el canal, que es un valor por defecto que ademas es valido:
    //  el mismo fallo que el `brillo` del `Recipe` y el cero de `padAncho`.
    for (auto& pad : padRecorte) for (auto& s : pad) s.store (1.0f, std::memory_order_relaxed);
    //  SIN CANAL y no en el cero, que es lo que pidio el telefono y lo que
    //  arregla un fallo de verdad: con los 64 en el canal 0, la mesa arrancaba
    //  con TODO en una tira -mover ese fader movia los sesenta y cuatro y su
    //  mute callaba la maquina entera- y «canal 1» decia una agrupacion que
    //  nadie habia hecho. Ver AudioEngine::kSinCanal.
    for (auto& c : padCanal)   c.store ((juce::uint8) kSinCanal, std::memory_order_relaxed);
    for (auto& ch : canalSend) for (auto& s : ch) s.store (0.0f, std::memory_order_relaxed);
    for (auto& g : canalGain)  g.store (1.0f, std::memory_order_relaxed);
    //  El pan nace CENTRADO y el ancho en UNO: un canal recien creado no puede
    //  mover de sitio lo que le echen.
    for (auto& p : canalPan)   p.store (0.0f, std::memory_order_relaxed);
    for (auto& a : canalAncho) a.store (1.0f, std::memory_order_relaxed);
    for (auto& m : canalMute)  m.store (false, std::memory_order_relaxed);
    clearCanalSolo();
    padSendMask.store (0, std::memory_order_relaxed);
    //  The SMOOTHER, though, starts closed. What it follows is the pad send
    //  times the effect's own MIX, and every MIX starts at zero - starting it
    //  at the pad value instead opened all six sends for the first 20 ms of
    //  the app's life, which with the tone effects meant the dry path was
    //  nearly muted for exactly as long.
    for (auto& pad : smSend)   pad.fill (0.0f);
    //  Este si arranca en UNO y no en cero, que es lo contrario que el envio:
    //  es un fader, y un fader que arranca cerrado deja la maquina muda los
    //  primeros 20 ms de cada arranque.
    smCanalDePad.fill (1.0f);

    //  El filtro de cada pad, abierto del todo. Cero seria 0 Hz - los 64 pads
    //  mudos en el arranque - que es lo que pasa cuando un parametro cuyo
    //  valor neutro NO es cero se deja con el cero del constructor.
    for (auto& c : padCutoff)  c.store (kFiltOpenHz, std::memory_order_relaxed);
    //  Negativo es "ningun paso ha bloqueado esto": el cero seria 0 Hz, o sea
    //  un pad mudo, que es como un valor por defecto que ademas es valido apaga
    //  sesenta sonidos de golpe -ya paso con `brillo` en la fabrica-.
    for (auto& c : pasoCutoff) c.store (-1.0f, std::memory_order_relaxed);
    for (auto& r : padReso)   r.store (0.0f, std::memory_order_relaxed);

    //  Y el estado de las etapas que RETIENEN un valor. Un cambio de ruta
    //  vuelve a pasar por aqui con el motor cargado, y dejar la muestra
    //  retenida del dispositivo anterior es un escalon de continua en la
    //  primera muestra del nuevo.
    for (auto& I : ins)
    {
        I.drvLp[0] = I.drvLp[1] = 0.0f;   I.drvWasActive = false;
        I.drvOs[0].limpia(); I.drvOs[1].limpia();
        I.crHold[0] = I.crHold[1] = 0.0f; I.crPhase = 0.0f; I.crWasActive = false;
    }
}

AudioEngine::~AudioEngine()
{
    for (auto*& p : padSample)
        if (p != nullptr) { p->decReferenceCount(); p = nullptr; }
    for (auto& slot : pendingPad)
        if (auto* p = slot.exchange (nullptr)) p->decReferenceCount();
    retired.drain ([] (SampleBuffer* p) { if (p) p->decReferenceCount(); });
    //  Y las tres tablas publicadas, que hasta aqui nadie soltaba al morir el
    //  motor: los clips con sus referencias, la automatizacion y los bloques.
    //  Sin hilo de audio ya, asi que aqui si se puede.
    clipsRetiradas.drain ([] (TablaClips* t) { sueltaTabla (t); });
    sueltaTabla (clips);
    sueltaTabla (pendingClips.exchange (nullptr));
    autoRetiradas.drain ([] (TablaAuto* t) { delete t; });
    delete autom;
    delete pendingAuto.exchange (nullptr);
    bloquesRetiradas.drain ([] (TablaBloques* t) { delete t; });
    delete bloques;
    delete pendingBloques.exchange (nullptr);
}

// ---------------------------------------------------------------------------
//  Audio thread
// ---------------------------------------------------------------------------

void AudioEngine::prepareToPlay (double sampleRate, int maxBlockSize, int inputChannels) noexcept
{
    systemSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    maxBlock         = (maxBlockSize > 0) ? maxBlockSize : 512;

    //  LA TABLA DEL SOBREMUESTREADOR SE HACE AQUI Y NO EN EL BUCLE. Dentro hay
    //  `sin`, `sqrt` y la serie de Bessel, que es exactamente la clase de cosa
    //  que no entra en el hilo de audio. `prepara()` se protege sola con un
    //  `listo`, asi que los cambios de ruta - que vuelven a pasar por aqui - no
    //  la recalculan.
    Sobre2x::prepara();

    //  The record buffer, allocated here and never in the callback. This is
    //  the only moment it can safely change size: JUCE calls prepareToPlay
    //  before the stream starts, so no callback is inside it.
    //
    //  It used to be twenty seconds of mono, which is a hit and not a phrase.
    //  Now it is a minute, and it keeps both channels when the device actually
    //  gives us two - most phones have one microphone and hand back one, and
    //  the take is mono then, honestly rather than by duplication.
    //
    //  A bounce clone never records, so it does not pay for any of it.
    if (! offlineMode)
    {
        recordChannels = juce::jlimit (1, recordAllowStereo ? 2 : 1,
                                       inputChannels > 0 ? inputChannels : 1);

        //  A minute of stereo float at 48 kHz is 23 MB. If the allocation
        //  fails, fall back to something small rather than leaving the
        //  microphone with nowhere to write.
        try
        {
            recordBuffer.setSize (recordChannels, (int) (recordSeconds * systemSampleRate));
        }
        catch (const std::bad_alloc&)
        {
            recordChannels = 1;
            recordBuffer.setSize (1, (int) (5.0 * systemSampleRate));
        }

        recordBuffer.clear();
        //  Y LA POSICION CON EL. El buffer se acaba de vaciar -o de rehacer
        //  con otro tamano-, asi que una posicion que no sea cero apunta a
        //  silencio, o fuera: la toma siguiente tras volver del fondo empezaba
        //  donde se quedo la anterior y perdia su principio (Tribunal 2026-09,
        //  1.3). Aqui no hay callback dentro: JUCE prepara con el flujo parado.
        recordPos.store (0, std::memory_order_relaxed);
        //  Y LO QUE SE TOCO CON EL FLUJO PARADO NO SALE TODO JUNTO. Ver el
        //  drenado de la cola en renderNextBlock (Tribunal 2026-09, 1.2).
        recienPreparado.store (true, std::memory_order_release);

        //  Y EL BUFFER DEL MONITOR, por lo mismo y aqui mismo: la entrada hay
        //  que guardarla en la etapa 0 porque el `out.clear` de la etapa 2 la
        //  destruye, y la suma ocurre nueve etapas mas abajo. Un bloque, no un
        //  minuto: esto no guarda nada, solo cruza la funcion.
        monitorInChans = juce::jlimit (0, 2, inputChannels);
        monitorBuf.setSize (juce::jmax (1, monitorInChans), maxBlock);
        monitorBuf.clear();
        smMonitor = 0.0f;
    }

    //  How many frames one silhouette column covers. The earlier project put the
    //  analyser's whole window on screen at 1x, and its window is fftSize -
    //  32768 frames, about 0.74 s at 44.1 kHz. Same span here, expressed as a
    //  duration so it holds at any device rate.
    scopeColLen = juce::jmax (1, (int) (0.74 * systemSampleRate / (double) kScopeCols));

    juce::dsp::ProcessSpec spec { systemSampleRate, (juce::uint32) juce::jmax (1, maxBlock), 2 };


    //  One buffer per effect bus plus the scratch a single pad is rendered
    //  into before it is split between the dry path and its sends. Allocated
    //  here for the same reason as everything else in this function: the
    //  callback is not allowed to.
    padScratch.setSize (2, juce::jmax (1, maxBlock));
    padScratch.clear();
    for (auto& b : fxBus) { b.setSize (2, juce::jmax (1, maxBlock)); b.clear(); }
    for (auto& b : secoDeCanal) { b.setSize (2, juce::jmax (1, maxBlock)); b.clear(); }
    for (auto& b : salidaDeCanal) { b.setSize (2, juce::jmax (1, maxBlock)); b.clear(); }
    entradaRet.setSize (2, juce::jmax (1, maxBlock));
    busRinging.fill (false);
    canalSuena = 0;
    despiertaTodo();   // cpu#vela

    //  LA LINEA DEL DELAY, LA DEL AMBIENTE, LA DEL PING-PONG Y LA SALA ya no
    //  se preparan aqui para todos: son de cada canal y se reservan cuando un
    //  canal las pide. Ver `reservaMesa` y el final de esta funcion.

    //  Y EL RELOJ DE LA MODULACION ARRANCA EN CERO. Es lo unico que hay que
    //  poner: las fases NO se guardan, se calculan a partir de aqui, asi que un
    //  `prepare` que se olvidara de reiniciar una de las noventa y seis no
    //  puede existir. Ver `pasoMod`.
    relojSeg  = 0.0;
    relojPaso = 0.0;
    for (auto& fila : modFase) for (auto& f : fila) f.store (0.0f, std::memory_order_relaxed);

    //  Y LOS DIECISEIS INSERTOS, en un bucle y no dieciseis veces a mano.
    //  Es la razon entera por la que `Inserto` existe: cada uno de estos
    //  `prepare` y cada uno de estos `reset` se escribia UNA vez cuando habia
    //  un solo juego, y multiplicarlos a mano por dieciseis multiplica por
    //  dieciseis la probabilidad de que a uno se le olvide el suyo — que es lo
    //  que el comentario de `copyStateFrom` ya dice que ha pasado tres veces.
    for (auto& I : ins)
    {
        I.fltLp.reset();
        I.fltHp.reset();
        I.fltA = 0.0f;
        I.hpFilter.reset();

        I.trmWasActive = false;

        //  Y LAS DOS LINEAS DE LA FAMILIA DE MODULACION, que desde esta tanda
        //  son de cada canal. Cortas a proposito: 30 ms de coro y 10 de
        //  flanger. Son 11.3 KiB y 3.8 KiB por canal, o sea 468 KiB mas en los
        //  treinta y dos — un 2.2 % sobre lo que este `prepare` ya reservaba.
        I.choLine.prepare (spec);
        I.choLine.setMaximumDelayInSamples ((int) (systemSampleRate * 0.030) + 4);
        I.choLine.reset();
        I.flaLine.prepare (spec);
        I.flaLine.setMaximumDelayInSamples ((int) (systemSampleRate * 0.010) + 4);
        I.flaLine.reset();
        for (auto& fila : I.phaZ) for (auto& z : fila) z = 0.0f;
        I.flaFbZ[0] = I.flaFbZ[1] = 0.0f;
        I.modWasActive.fill (false);

        //  La familia de CARACTER. La linea de PIT se dimensiona al grano mas
        //  largo por DOS -las dos cabezas van desfasadas medio grano y la de
        //  atras lee hasta un grano entero por detras-, y la ventana de FRZ al
        //  tope de su mando: reservar en el hilo de audio esta prohibido, asi
        //  que se reserva aqui y el mando solo mueve CUANTO se usa.
        I.pitLine.prepare (spec);
        I.pitLine.setMaximumDelayInSamples ((int) (systemSampleRate * kPitGranoMax * 2.0) + 4);
        I.pitLine.reset();
        I.pitFase = 0.0f;
        I.rngFase = 0.0f;
        for (auto& fila : I.widAlta) for (auto& st : fila) st = {};
        for (auto& fila : I.widBaja) for (auto& st : fila) st = {};
        for (auto& fila : I.excAlta) for (auto& st : fila) st = {};
        for (auto& fila : I.excBaja) for (auto& st : fila) st = {};
        I.trnRapido = I.trnLento = 0.0f;
        for (auto& c : I.frzVent) c.assign ((size_t) (systemSampleRate * kFrzVentanaMax) + 4, 0.0f);
        I.frzEscritas = 0; I.frzLee = 0.0f; I.frzLlena = false; I.frzOyo = false;
        I.frzLargo = (int) (systemSampleRate * 0.180);
        I.carWasActive.fill (false);

        //  Y LOS CINCO INSERTOS NUEVOS, por lo mismo: lo que se reserva se
        //  reserva AQUI. La ventana de REP al tope de su trozo -250 ms, ver
        //  `kRepMaxSeg`- y los filtros de FRM y ROT a cero, que es lo que hace
        //  que un cambio de ruta no arrastre la cola de la ruta anterior.
        for (auto& st : I.frmUno) st = {};
        for (auto& st : I.frmDos) st = {};
        for (auto& fila : I.rotAlta) for (auto& st : fila) st = {};
        for (auto& fila : I.rotBaja) for (auto& st : fila) st = {};
        I.fldLp[0] = I.fldLp[1] = 0.0f;
        I.fldOs[0].limpia(); I.fldOs[1].limpia();
        for (auto& c : I.repVent) c.assign ((size_t) (systemSampleRate * kRepMaxSeg) + 4, 0.0f);
        I.stpFx.prepara (systemSampleRate);   // sampling#: la cinta del freno, 0.5 s en 16 bits
        I.smpWasActive = I.clpWasActive = I.vinWasActive = I.gluWasActive = I.ottWasActive = I.stpWasActive = false;
        I.repLargo = (int) (systemSampleRate * 0.125);
        I.repEscritas = 0; I.repLee = 0.0f; I.repFaseAnt = 0.0f;
        I.repColaN = I.repColaI = 0; I.repRepite = false; I.repTrunca = false;
        I.frmWasActive = I.fldWasActive = I.rotWasActive = false;
        I.ducWasActive = I.repWasActive = false;
        I.ducGan.store (1.0f, std::memory_order_relaxed);

        //  El EQ toma la frecuencia nueva y limpia sus diez estados; las bandas
        //  NO se tocan, que esto corre en cada cambio de ruta. Ver Eq5::prepare.
        I.eqFx.prepare (systemSampleRate);
        //  Y los cuatro de dinamica. `prepare` aqui SI vacia el estado -es una
        //  envolvente y una ganancia suavizada, o sea el pasado de la señal- a
        //  diferencia de `Eq5::prepare`, que no toca las bandas: alli lo que
        //  sobreviviria a un cambio de ruta es el ajuste de la persona, y aqui
        //  lo que sobreviviria seria la cola de un detector que ya no vale.
        for (auto& d : I.dyn) d.prepare (systemSampleRate);
    }

    //  Y LA MESA DE LOS CANALES QUE LA PIDIERON, con la tasa de ahora. Aqui el
    //  flujo esta parado -JUCE prepara antes de arrancar-, asi que rehacer una
    //  mesa que ya estaba lista no pisa a nadie: es lo que hace falta en cada
    //  cambio de ruta, porque una linea de un segundo a 44.1 kHz es mas corta
    //  que un segundo a 48. Y es tambien donde se cumple lo que se pidio antes
    //  de que hubiera dispositivo, que es el caso normal al abrir un proyecto.
    {
        const std::lock_guard<std::mutex> cierre (mesaCerrojo);
        mesaFs     = systemSampleRate;
        mesaBloque = juce::jmax (1, maxBlock);
        for (int c = 0; c < kNumCanales; ++c)
        {
            auto& I = ins[(size_t) c];
            if (! mesaPedida[(size_t) c] && ! I.mesaLista.load (std::memory_order_relaxed)) continue;
            mesaPedida[(size_t) c] = true;
            I.mesaLista.store (preparaMesa (c), std::memory_order_release);
        }
    }
}

//  RESERVAR LA MESA DE UN CANAL. Ver `Inserto::mesaLista`.
//
//  Con el cerrojo cogido y el flujo en marcha: lo que se toca aqui es de un
//  canal cuya `mesaLista` es falsa, y el hilo de audio no lo mira hasta que la
//  linea de `store` lo publica. Por eso el orden es preparar TODO y publicar
//  al final, y no al reves.
void AudioEngine::reservaMesa (int canal) noexcept
{
    if (! juce::isPositiveAndBelow (canal, kNumCanales)) return;
    auto& I = ins[(size_t) canal];
    if (I.mesaLista.load (std::memory_order_acquire)) return;

    const std::lock_guard<std::mutex> cierre (mesaCerrojo);
    mesaPedida[(size_t) canal] = true;
    if (mesaFs <= 0.0 || I.mesaLista.load (std::memory_order_relaxed)) return;
    I.mesaLista.store (preparaMesa (canal), std::memory_order_release);
}

//  Las cuatro piezas de un canal, dimensionadas por el TOPE de su mando y no
//  por lo que el mando dice hoy: redimensionar al mover TIME seria reservar
//  con el efecto sonando. Si la memoria no llega, la mesa se queda sin
//  reservar y la etapa deja pasar el seco: un efecto que no suena es un fallo
//  que se ve, y una excepcion que sale de aqui mata la app.
bool AudioEngine::preparaMesa (int canal) noexcept
{
    auto& I = ins[(size_t) canal];
    const double fs = mesaFs;
    juce::dsp::ProcessSpec spec { fs, (juce::uint32) mesaBloque, 2 };
    try
    {
        //  El delay y el ping-pong llegan a un segundo, que es el tope de
        //  su mando.
        I.dlyLine.prepare (spec);
        I.dlyLine.setMaximumDelayInSamples (juce::jmax (1, (int) (fs * 1.0)));
        I.dlyLine.reset();
        I.pngLine.prepare (spec);
        I.pngLine.setMaximumDelayInSamples (juce::jmax (1, (int) (fs * 1.0)));
        I.pngLine.reset();

        //  Y EL AMBIENTE, con otro tope: lo mas largo que se le pide son 120
        //  ms de previo mas los 98.7 de la ultima toma. Se pide medio segundo
        //  y se limita a lo que la linea tiene: a 96 kHz medio segundo son
        //  48000 muestras y la linea son 32768.
        I.ambLine.prepara ((int) spec.numChannels, juce::jmin (32767, juce::jmax (1, (int) (fs * 0.5))));

        //  La FDN reserva sus cuatro lineas y sus dos difusores aqui: en el
        //  render no se toca memoria.
        I.reverb.prepare (fs, 2);
        I.reverb.reset();
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    I.cebaMesa (fxP[(size_t) canal], fs);
    return true;
}

void AudioEngine::releaseResources() noexcept
{
    for (auto& v : voices)
        v.kill();

    //  A tap that arrived while the stream was going away must not fire into
    //  the one that replaces it, seconds later and out of nowhere.
    fallbackTriggers.store (0, std::memory_order_relaxed);
}

std::pair<int, int> AudioEngine::ventanaDe (int slot, const SampleBuffer* sb) noexcept
{
    //  estabilidad#31: la ventana vale si es de ESTA muestra, leida entre dos miradas al dueno; si no, la ultima buena.
    const int len = sb->buffer.getNumSamples();
    auto& viva = ventanaViva[(size_t) slot];
    const auto q0 = ventanaSeq[(size_t) slot].load();
    if ((q0 & 1u) == 0 && ventanaPara[(size_t) slot].load() == sb)
    {
        const int s0 = padStart[(size_t) slot].load(), e0 = padEnd[(size_t) slot].load();
        if (ventanaSeq[(size_t) slot].load() == q0 && ventanaPara[(size_t) slot].load() == sb) viva = { s0, e0 };   // ventana#par
    }
    int st = viva.first, en = viva.second;
    if (en <= 0 || en > len) en = len;
    if (st < 0 || st >= en)  st = 0;
    return { st, en };
}

double AudioEngine::estiraDe (const Voice& v, float tiempos) const noexcept
{
    //  tempo#sincro: la ventana de `largoTempo` muestras tiene que durar `tiempos` negras al tempo de ahora.
    const double paso = std::abs (v.timeStep) * systemSampleRate;   // muestras de fuente por segundo
    if (tiempos <= 0.0f || paso <= 0.0 || v.largoTempo <= 0) return 1.0;
    return (double) v.largoTempo * getBpm() / (paso * 60.0 * (double) tiempos);
}

std::pair<int, int> AudioEngine::ventanaQueSuena (int slot) noexcept
{
    if (! juce::isPositiveAndBelow (slot, kNumPads) || padSample[(size_t) slot] == nullptr) return { 0, 0 };
    const int len = padSample[(size_t) slot]->buffer.getNumSamples();   // ventana#solo: lee la que recogio el audio, sin escribirla
    int st = ventanaViva[(size_t) slot].first, en = ventanaViva[(size_t) slot].second;
    if (en <= 0 || en > len) en = len;
    if (st < 0 || st >= en)  st = 0;
    return { st, en };
}

void AudioEngine::triggerPad (int slot, int extraSemis, float vel, float from01, bool cortaSuCola,
                              int gate, std::uint32_t plock, bool glide) noexcept
{
    if (slot < 0 || slot >= kNumPads)
        return;
    auto* sb = padSample[(size_t) slot];
    if (sb == nullptr)
        return;

    //  LA NOTA SALE DE AQUI Y NO DE OTRO SITIO.
    //
    //  triggerPad es el embudo por el que pasan TODOS los disparos - el dedo,
    //  el secuenciador, la cadena, una celda de la cancion, el MIDI que entra -
    //  asi que poner el envio aqui es lo unico que garantiza que no haya un
    //  camino que suene por dentro y no salga por el cable. Ponerlo en
    //  handleCommand, que es donde apetece, se habria dejado fuera al
    //  secuenciador, que es justo lo que la gente quiere mandar al hardware.
    //
    //  Va DESPUES de comprobar que el pad tiene sonido, a proposito: un pad
    //  vacio no suena, y mandar su nota haria que el aparato de al lado tocara
    //  algo que en esta app no se oye.
    //
    //  Y aqui no se envia nada. Se deja escrito - cuatro bytes en una cola sin
    //  cerrojos - y sigue. Enviar reserva memoria y habla con el sistema; esto
    //  es el hilo de audio.
    if (midiOutOn.load (std::memory_order_relaxed))
        midiOut.push ({ (std::uint8_t) slot,
                        (std::uint8_t) juce::jlimit (1, 127, (int) std::lround (vel * 127.0f)),
                        true, (std::int8_t) juce::jlimit (-48, 48, extraSemis),
                        (std::uint16_t) (gate > 0 ? juce::jlimit (1, 60000, (int) std::lround (gate * 1000.0 / systemSampleRate)) : 0) });   // secuenciador#11

    // Choke group: fade out any other pad's voices sharing this pad's group.
    const int group = padChoke[(size_t) slot].load (std::memory_order_relaxed);
    if (group > 0)
        for (auto& v : voices)
            if (v.active && v.slot >= 0 && v.slot != slot
                && padChoke[(size_t) v.slot].load (std::memory_order_relaxed) == group)
                //  steal y no release: ahogar es CORTAR. Con la suelta del pad
                //  un hat abierto de 600 ms seguia a -5 dB a los 50 ms del
                //  cerrado (auditoria 2026-10, audio-dsp#6); el robo es el
                //  fundido antichasquido de 1.5 ms, igual que AUTOCUT.
                v.steal (systemSampleRate);

    //  AUTOCUT: this pad cuts its own tail. steal() rather than release() -
    //  the point is that the previous hit is GONE by the time the new one
    //  speaks, so it gets the 1.5 ms declick fade and not the pad's musical
    //  release, which on a long tail would leave the two overlapping for as
    //  long as the release lasts and defeat the whole thing.
    if (cortaSuCola && padSelfCut[(size_t) slot].load (std::memory_order_relaxed))
        for (auto& v : voices)
            if (v.active && v.slot == slot)
                v.steal (systemSampleRate);

    //  LOS CUATRO BLOQUEOS DEL PASO, desempaquetados. Cero en un byte es "este
    //  paso no toca eso" y entonces manda el pad, que es lo que hace que un
    //  patron escrito antes de que esto existiera suene exactamente igual.
    const auto plockPct = [plock] (int cual) noexcept
    {
        const int b = (int) ((plock >> (cual * 8)) & 0xffu);
        return b <= 0 ? kNoPLock : b - 1;
    };
    const int pctAtaque = plockPct (plockAtaque);
    const int pctCaida  = plockPct (plockCaida);
    const int pctInicio = plockPct (plockInicio);
    const int pctPan    = plockPct (plockPan);

    const int len = sb->buffer.getNumSamples();
    auto [st, en] = ventanaDe (slot, sb);
    const int largoPad = en - st;   // tempo#sincro: los tiempos son de la ventana entera, aunque el golpe entre a medias

    // ------------------------------------------------------------------------
    //  UN PAD QUE LLEVA INSTRUMENTO. Ver SampleBuffer::Zona y Sintes.h.
    //
    //  El mapa viaja DENTRO de la muestra, asi que esto no es una tabla nueva
    //  por pad ni un modo que haya que encender: si la muestra trae zonas, es
    //  un instrumento, y si no, todo sigue exactamente como estaba.
    //
    //  Se elige por CAPA primero y por raiz despues, y no al reves. La capa la
    //  decide la fuerza del golpe -es lo que hace que el instrumento responda
    //  al toque- y dentro de ella se coge la raiz que menos hay que estirar:
    //  con raices cada doce semitonos, seis es lo peor que puede tocar, contra
    //  los veinticuatro de una muestra sola.
    //
    //  Y aqui no se reserva, ni se bloquea, ni se toca un contador de
    //  referencias: es aritmetica sobre un array fijo que ya estaba en memoria.
    //  CUANTO RESPONDE AL TOQUE, y se calcula AQUI ARRIBA porque decide dos
    //  cosas y no una: el nivel de la nota y QUE CAPA suena. Ver
    //  `SampleBuffer::leyDeFuerza` - hasta aqui los 384 presets llevaban la
    //  misma ley clavada, `jlimit(0.10, 1.0, vel)`.
    //
    //  Y la capa tambien, no solo el nivel: un instrumento que no responde al
    //  toque tampoco cambia de TIMBRE al tocarlo flojo. Dejar la capa colgando
    //  de `vel` crudo daria un organo que suena igual de fuerte pero mas
    //  oscuro, que es la mitad de un mando y peor que ninguno.
    const float  velEf   = SampleBuffer::leyDeFuerza (vel, sb->toque.sens);

    const int    zonas   = sb->nZonas;
    const bool   instrum = (zonas > 0);

    //  Y LO QUE LA ZONA ELEGIDA LLEVE HORNEADO DE NIVEL, para deshacerlo.
    //  Ver `SampleBuffer::Zona::fuerza`. 1.0 mientras no haya zona.
    float        fuerzaZ = 1.0f;
    float        semis   = padPitch[(size_t) slot].load (std::memory_order_relaxed) + (float) extraSemis;
    bool         bucle   = padLoop[(size_t) slot].load (std::memory_order_relaxed);
    int          vuelta  = -1;

    if (instrum)
    {
        //  LA CAPA: TRES, y los cortes en 0.33 y 0.66.
        //
        //  Con dos y el corte a la mitad, el salto medido era de **2.0 dB y
        //  x1.12 de agudos de golpe** en mitad del recorrido de fuerza: una
        //  rampa sonaba a escalon. Con tres entre los mismos extremos el
        //  escalon se REPARTE, que es lo que la tercera capa compra.
        //
        //  Aqui decia «cada escalon vale ~1.0 dB», repitiendo la cifra vieja
        //  de `Sintes.h`, y esta medida por tres de mas: el recorrido real va
        //  de **5.4 dB en BAJOS a 11.0 en CUERDA PULS** -`Tests/instr.py:128-137`-
        //  o sea 2.7 y 5.5 por escalon. Lo que lo quita no es una capa mas
        //  -no caben- sino deshacerlo al disparar: ver `Zona::fuerza` y la
        //  compensacion que va a `Voice::start` unas lineas mas abajo.
        //
        //  Y CUANTAS CAPAS HAY SE LE PREGUNTA A LA MUESTRA, no a `Sintes`.
        //
        //  Escrito contra la constante, el motor y el generador serian dos
        //  reglas: el dia que la gama baja rinda menos capas -o que vuelva un
        //  proyecto guardado con las de antes- el motor pediria una capa que ese
        //  buffer no tiene y la puntuacion de abajo la cobraria como error de
        //  mil. Derivado, cada muestra reparte el recorrido entre LAS SUYAS.
        //
        //  Un cruce entre capas seria aun mas suave y necesita dos voces por
        //  nota, o sea el doble de pool por un matiz - y este motor tiene
        //  dieciseis voces en un telefono flojo.
        int capasHay = 1;
        for (int z = 0; z < zonas && z < SampleBuffer::kMaxZonas; ++z)
            capasHay = juce::jmax (capasHay, sb->zonas[(size_t) z].capa + 1);
        const int capaQuiere = juce::jlimit (0, capasHay - 1,
                                             (int) (velEf * (float) capasHay));

        int mejor = 0; int coste = 1 << 30;
        for (int z = 0; z < zonas && z < SampleBuffer::kMaxZonas; ++z)
        {
            const auto& Z = sb->zonas[(size_t) z];
            //  La capa pesa mas que la raiz: mil por capa equivocada contra
            //  como mucho veinticuatro de estiramiento, asi que nunca se coge
            //  la capa contraria por estar mas cerca de nota.
            const int c = std::abs ((int) std::lround (semis) - Z.raiz)
                        + (Z.capa != capaQuiere ? 1000 : 0);
            if (c < coste) { coste = c; mejor = z; }
        }

        const auto& Z = sb->zonas[(size_t) mejor];
        semis -= (float) Z.raiz;
        fuerzaZ = Z.fuerza;

        //  EL RECORTE DE UN INSTRUMENTO ES RELATIVO A SU ZONA.
        //
        //  Antes se ignoraba, con este argumento: "una zona no se recorta". Es
        //  falso desde el dedo - INICIO y FIN son de la MUESTRA que el pad
        //  toca, y lo que la persona pide al acortar es exactamente lo que
        //  cualquier sampler hace: si acorto el sonido, lo que da vueltas es
        //  el sonido acortado. Ignorarlo dejaba dos mandos que se movian y no
        //  hacian nada, que es peor que no tenerlos.
        //
        //  En FRACCION y no en muestras porque un pad de instrumento son diez
        //  zonas pegadas: el mismo numero absoluto cae dentro de la primera
        //  octava y fuera de la quinta. Asi el mismo recorte significa lo
        //  mismo toque la nota que toque.
        const int zLen = juce::jmax (4, Z.fin - Z.ini);
        const double f0 = (double) st / (double) juce::jmax (1, len);
        const double f1 = (double) en / (double) juce::jmax (1, len);
        st = Z.ini + (int) (f0 * (double) zLen);
        en = Z.ini + (int) (f1 * (double) zLen);
        if (en <= st + 4) en = juce::jmin (Z.fin, st + 4);

        bucle = (Z.bucleFin > Z.bucleIni);

        //  Y EL BUCLE VIVE DENTRO DEL RECORTE. La zona vuelve a su punto de
        //  bucle -que es donde acaba el ataque, para no repetir la pua en cada
        //  vuelta- pero si el recorte se ha comido ese punto, lo que se repite
        //  es el trozo entero: es lo unico que "hazme un bucle de ESTO" puede
        //  significar. La costura de ahi la suaviza SUAVE IN/OUT, que por esto
        //  vuelve a estar viva en un pad de instrumento.
        vuelta = bucle ? ((Z.bucleIni >= st && Z.bucleIni < en) ? Z.bucleIni : st)
                       : -1;

        //  `from01` si se ignora: audicionar desde un punto de la onda es de
        //  una muestra, y la onda de un instrumento son varias zonas pegadas.
        from01 = -1.0f;
    }

    //  EL LARGO QUE NADIE DIJO. Ver kGateAuto.
    //
    //  Solo donde hace falta, que son las zonas que DAN VUELTAS: esas no
    //  terminan nunca, y un paso -lo que dura una casilla- es lo que un
    //  secuenciador escribe cuando no dice otra cosa. Las NUEVE familias que no
    //  sostienen -piano electrico, plucks, campanas, cuerda pulsada, mazos,
    //  claves, arpas, pianos y sitar- se acaban solas como una muestra
    //  cualquiera, y ponerles un paso habria cortado una campana de dos
    //  segundos a los 125 ms.
    //
    //  Aqui decia SIETE y las nombraba, y era verdad hasta que entraron las
    //  ocho familias nuevas: faltaban PIANO ELEC y SITAR. Contado sobre
    //  `SintesTabla.inc`, **quince sostienen y nueve no**. Una lista que no se
    //  vuelve a contar cuando la tabla crece deja de ser una lista. En percusion, igual:
    //  aqui no cambia nada de lo que habia.
    if (gate == kGateAuto || gate == kGateAudicion)
        gate = (instrum && bucle)
                 ? (gate == kGateAuto ? juce::jmax (32, (int) samplesPerStepNow())
                                      : juce::jmax (32, (int) (kAudicionSeg * systemSampleRate)))
                 : kGateSuelta;

    //  EL BLOQUEO DEL INICIO entra por la misma puerta que la audicion desde
    //  la onda -empezar en un punto y conservar el final del pad- porque es
    //  literalmente lo mismo. Solo si nadie ha pedido ya un punto: un toque
    //  sobre la onda es de la persona y manda sobre lo que diga el paso.
    if (from01 < 0.0f && pctInicio != kNoPLock)
        from01 = (float) pctInicio / 100.0f;

    //  Auditioning from a point in the waveform: start there and keep the
    //  pad's end, so a tap plays the rest of the sound and not a slice of it.
    //  A tap past the end would start a voice with nothing left to read.
    if (from01 >= 0.0f)
    {
        const int at = (int) (juce::jlimit (0.0f, 1.0f, from01) * (float) len);
        if (at < en - 2) st = juce::jmax (0, at);
    }

    triggeredMask.fetch_or ((std::uint64_t) 1u << slot, std::memory_order_relaxed);

    //  Pick a voice out of the shared pool. A free one if there is one, and
    //  otherwise the oldest - by serial, so "oldest" means the one that has
    //  been sounding longest rather than whichever slot the counter happens
    //  to be pointing at. Two caps decide when we steal: the pad's own share
    //  of the pool, so one held pad cannot starve the other fifteen, and the
    //  pool itself.
    //
    //  A stolen voice gets steal(), which is a fast fade rather than a cut -
    //  it keeps the same voice alive for a few milliseconds while the new
    //  note starts elsewhere. Only when the WHOLE pool is busy does the new
    //  note have to land on the voice being taken, and then the fade has
    //  nowhere to happen in that Voice: it happens in `kColaRobo`, see below.
    //  Decia «at 48 voices that is rare»; la gama baja tiene 16 y un
    //  proyecto denso con colas largas lo pisa en cada nota.
    Voice* chosen  = nullptr;
    Voice* oldest  = nullptr;
    Voice* oldestOnPad = nullptr;
    int    onPad   = 0;

    //  Only as far as the device's pool goes. The array is always 64; a
    //  low-tier phone plays the first sixteen of it and never pays for the
    //  rest, which is the whole point of the tier.
    for (int vi = 0; vi < voiceLimit; ++vi)
    {
        auto& v = voices[(size_t) vi];

        if (! v.active)
        {
            if (chosen == nullptr) chosen = &v;
            continue;
        }

        if (oldest == nullptr || v.serial < oldest->serial)
            oldest = &v;

        if (v.slot == slot)
        {
            ++onPad;
            if (oldestOnPad == nullptr || v.serial < oldestOnPad->serial)
                oldestOnPad = &v;
        }
    }

    Voice* victima = nullptr;
    if (onPad >= maxVoicesOnPad && oldestOnPad != nullptr)
    {
        oldestOnPad->steal (systemSampleRate);
        if (chosen == nullptr) victima = oldestOnPad;
    }
    else if (chosen == nullptr && oldest != nullptr)
    {
        oldest->steal (systemSampleRate);
        victima = oldest;
    }

    //  EL POOL ENTERO ESTA LLENO y la nueva tiene que caer en la robada. Su
    //  fundido de 1.5 ms se iria con el start() de la linea siguiente -gain a
    //  cero, releasing a falso- y lo que sonaba desapareceria de golpe: un
    //  escalon del tamaño de la voz. Medido en StressTest con el pool de la
    //  gama baja lleno: x29.5 sobre la pendiente del seno robado. Asi que la
    //  robada, ya en fundido, se copia a una Voice de la cola de robo, detras
    //  de voiceLimit, donde el render la deja apagarse; y la nueva arranca
    //  en el hueco que deja. Es una copia de un struct de valores por robo
    //  con el pool lleno, que es un caso raro, y nada mas. Si las cuatro de
    //  la cola estan ocupadas -cuatro robos en 1.5 ms con el pool lleno- se
    //  corta como antes, que es el ultimo recurso y no la regla.
    if (victima != nullptr)
    {
        for (int vi = voiceLimit; vi < voiceLimit + kColaRobo; ++vi)
        {
            auto& cola = voices[(size_t) vi];
            if (! cola.active) { cola = *victima; break; }
        }
        chosen = victima;
    }

    if (chosen == nullptr)
        return;

    //  El pad del bombeo abre la envolvente de golpe. Aqui, en triggerPad, y
    //  no en el secuenciador: asi vale igual tocado a dedo que disparado por
    //  un paso, que es lo que un sidechain tiene que hacer.
    if (slot == duckPad.load (std::memory_order_relaxed))
        duckSube = true;

    //  LA SUELTA DE ESTA NOTA, y por que se decide aqui y no al cargar el pad.
    //
    //  Decidirla al montar el instrumento -escribir su `rel` en padRelease una
    //  vez- deja fuera el caso que esta tanda arregla: mover el mando SUELTA de
    //  la ficha re-sintetiza la muestra, y la muestra nueva trae otro `rel` que
    //  nadie volveria a leer. Por eso se lee del buffer que esta sonando, que
    //  es el unico sitio que siempre esta al dia.
    //
    //  ORDEN: el bloqueo del paso gana siempre -es una decision explicita de
    //  ESE paso-, despues el preset si el pad dice que manda, y al final
    //  padRelease, que es lo de antes y lo que vale para todo lo que no sea un
    //  instrumento.
    const float sueltaMs =
        (pctCaida != kNoPLock)
            ? plockCaidaMs (pctCaida)
            : ((sb->toque.sueltaS > 0.0f
                && padSueltaPreset[(size_t) slot].load (std::memory_order_relaxed) != 0)
                   ? sb->toque.sueltaS * 1000.0f
                   : padRelease[(size_t) slot].load (std::memory_order_relaxed));

    //  Y LA ESCALA, que es la firma de una libreria de verdad: en un piano la
    //  nota aguda se apaga antes que la grave, y eso no lo hace el tono - la
    //  cuerda aguda es corta y tiene menos energia que soltar-. Una octava
    //  arriba con escala 1.0 son la mitad de suelta.
    //
    //  Con `extraSemis` y no con `semis`: el segundo ya lleva restada la raiz
    //  de la zona, o sea que dos teclas a dos octavas de distancia pueden
    //  llegar aqui con el mismo numero. Lo que escala es la NOTA.
    //
    //  Una `pow` por nota y ninguna por muestra. A cero -que es lo que vale
    //  toda muestra que no salga de `Sintes`- ni se entra.
    const float escala = sb->toque.escala;
    const float sueltaFinal = (escala > 0.0f)
        ? sueltaMs * std::pow (2.0f, -(float) extraSemis * escala / 24.0f)
        : sueltaMs;

    chosen->serial = ++voiceSerial;
    chosen->start (slot,
                   semis,
                   effectiveGain (slot),
                   sb->sourceSampleRate, systemSampleRate,
                   st, en,
                   bucle,
                   ! instrum && padReverse[(size_t) slot].load (std::memory_order_relaxed),
                   len,
                   pctPan    != kNoPLock ? plockPanPos  (pctPan)
                                         : padPan[(size_t) slot].load (std::memory_order_relaxed),
                   pctAtaque != kNoPLock ? plockAtaqueMs (pctAtaque)
                                         : padAttack[(size_t) slot].load (std::memory_order_relaxed),
                   sueltaFinal,
                   ! instrum && padKeepLength[(size_t) slot].load (std::memory_order_relaxed),
                   velEf,
                   //  LOS DOS SUAVE VALEN TAMBIEN EN UN INSTRUMENTO desde que
                   //  el recorte lo recorta: la zona trae su cruce horneado
                   //  para SU bucle, y en cuanto la persona mueve INICIO o FIN
                   //  la costura pasa a ser suya y ese cruce ya no la tapa.
                   padFadeIn[(size_t) slot].load (std::memory_order_relaxed),
                   padFadeOut[(size_t) slot].load (std::memory_order_relaxed),
                   vuelta,
                   padAncho[(size_t) slot].load (std::memory_order_relaxed),
                   //  Y la S y la D de la nota. Uno y cero -los defectos del
                   //  `Toque`- son "mantener a tope", que es lo de antes.
                   sb->toque.sosten,
                   sb->toque.caeEn,
                   //  Y EL ESCALON DE CAPA, DESHECHO. Una division por nota, y
                   //  solo si la zona trae algo que deshacer: el nivel del
                   //  toque ya lo pone `velEf`, que es continuo, y encima se le
                   //  sumaba el salto de la capa - 2.7 dB en BAJOS y 5.5 en
                   //  CUERDA PULS entre dos velocidades contiguas, medidos en
                   //  `Tests/instr.py:128-137`. El TIMBRE de la capa se queda:
                   //  lo que se quita es el escalon de volumen, no la capa.
                   (fuerzaZ > 0.0f) ? 1.0f / fuerzaZ : 1.0f);

    //  DESPUES de start, por lo mismo que el gate: la pone a false y el
    //  bloqueo de pan es del PASO. Sin esto el pan bloqueado dura un bloque -
    //  retarget vuelve a leer el del pad en el siguiente.
    //  tempo#sincro: DESPUES de start, que la deja libre; un instrumento nunca se estira.
    if (const float tiempos = padTiempos[(size_t) slot].load (std::memory_order_relaxed); ! instrum && tiempos > 0.0f)
        { chosen->largoTempo = largoPad; chosen->ponTempo (true, estiraDe (*chosen, tiempos)); }
    chosen->panPropio = (pctPan != kNoPLock);

    //  DESPUES de start, que la pone a -1: el largo lo trae el paso y no el
    //  pad, asi que el mismo pad puede sonar corto en un sitio y largo en otro
    //  dentro del mismo patron. Es lo que separa una caja de ritmos de un
    //  instrumento.
    chosen->gate = gate;

    //  Y QUE TECLA FUE. `extraSemis` y no `semis`: el segundo ya lleva restada
    //  la raiz de la zona -y sumada la afinacion del pad-, o sea que dos
    //  teclas distintas pueden acabar con el mismo numero. Lo que identifica a
    //  la tecla es lo que pidio quien disparo.
    chosen->nota = extraSemis;

    if (glide && ultimaNota[(size_t) slot] > -999)   // LS6
    {
        const int dur = (int) (kGlideMs * 0.001 * systemSampleRate);
        chosen->glide ((double) (ultimaNota[(size_t) slot] - extraSemis), gate > 0 ? juce::jmin (dur, gate) : dur);
    }
    if (cortaSuCola) ultimaNota[(size_t) slot] = extraSemis;
}

void AudioEngine::renderNextBlock (juce::AudioBuffer<float>& out,
                                   int startSample, int numSamples) noexcept
{
    juce::ScopedNoDenormals noDenormals;

    //  00. UN BLOQUE MAS LARGO QUE EL PREPARADO SE PARTE. `padScratch`, `fxBus`
    //      y `secoDeCanal` miden `maxBlock`, y todo lo de abajo escribe
    //      `numSamples` en ellos sin mirar: un driver que entregue mas de lo
    //      que dijo -Oboe lo permite tras un cambio de ruta- escribia fuera del
    //      buffer (Tribunal 2026-09, 1.1). Partido en trozos del tamano
    //      preparado suena igual, y se cuenta para que la caja negra diga si
    //      pasa en algun telefono.
    //
    //      Cada trozo como un bloque que EMPIEZA EN CERO, sobre una vista de
    //      `out` y no con `startSample + o`: los buffers de trabajo se indexan
    //      con el mismo `startSample` que la salida, asi que el trozo cuarto
    //      escribia en `fxBus` desde la muestra 1536 de 512 -el mismo fallo, en
    //      otro sitio-; el banco lo vio con el ultimo cuarto en silencio. La
    //      vista no reserva: por debajo de 32 canales JUCE usa su tabla interna.
    if (maxBlock > 0 && numSamples > maxBlock)
    {
        bloquesGrandes.fetch_add (1, std::memory_order_relaxed);
        for (int o = 0; o < numSamples; o += maxBlock)
        {
            const int n = juce::jmin (maxBlock, numSamples - o);
            juce::AudioBuffer<float> trozo (out.getArrayOfWritePointers(), out.getNumChannels(),
                                            startSample + o, n);
            renderNextBlock (trozo, 0, n);
        }
        return;
    }

    //  0a. One renderer at a time. A phone changes audio route by tearing the
    //      stream down and building a new one, and the old callback thread can
    //      still be in here when the new one arrives. Everything below assumes
    //      it is alone: the command queue is single-consumer by contract, and
    //      two consumers do not glitch it, they WEDGE it - permanently, for
    //      the life of the process. This is the whole bug behind "I unplugged
    //      my headphones and the pads went dead while TEST still beeped": the
    //      test tone is a lone atomic and survived, the pads went through the
    //      queue and did not.
    //
    //      Losing one block during a route change is inaudible. Losing the
    //      transport is the app.
    if (inRender.exchange (true, std::memory_order_acquire))
    {
        out.clear (startSample, numSamples);
        return;
    }

    //  carga#: el presupuesto de ESTE bloque y lo que acaba costando. La cuenta
    //  va en el destructor para que cuente igual por todas las salidas.
    struct RenderGuard
    {
        AudioEngine& e;
        std::atomic<bool>& flag;
        juce::int64 t0;
        double presupuestoMs;
        ~RenderGuard()
        {
            flag.store (false, std::memory_order_release);
            if (presupuestoMs <= 0.0) return;
            const double ms = juce::Time::highResolutionTicksToSeconds
                                  (juce::Time::getHighResolutionTicks() - t0) * 1000.0;
            const float pc = (float) (100.0 * ms / presupuestoMs);
            e.cargaBloques.fetch_add (1, std::memory_order_relaxed);
            if (pc > 100.0f) e.cargaPasados.fetch_add (1, std::memory_order_relaxed);
            if (pc > e.cargaPeorPc.load (std::memory_order_relaxed))
                e.cargaPeorPc.store (pc, std::memory_order_relaxed);
            //  Media deslizante de unos cincuenta bloques: con la media de toda
            //  la sesion, un minuto tranquilo tapa el apuro de ahora.
            const float m = e.cargaMediaPc.load (std::memory_order_relaxed);
            e.cargaMediaPc.store (m <= 0.0f ? pc : m + 0.02f * (pc - m), std::memory_order_relaxed);
        }
    } renderGuard { *this, inRender, juce::Time::getHighResolutionTicks(),
                    systemSampleRate > 0.0 ? 1000.0 * (double) numSamples / systemSampleRate : 0.0 };

    // 0. Capture mic input BEFORE clearing (input is in channel 0 on entry).
    //    Only when the take is coming from the microphone: a resample reads
    //    the master at the bottom of this function instead.
    escribiendoToma.store (true, std::memory_order_seq_cst);   // estabilidad#9
    if (recording.load (std::memory_order_seq_cst)
        && ! recordFromMaster.load (std::memory_order_acquire)
        && out.getNumChannels() > 0)
    {
        const int cap = recordBuffer.getNumSamples();
        int rp = recordPos.load (std::memory_order_relaxed);
        const int n = juce::jmin (numSamples, cap - rp);
        if (n > 0)
        {
            //  However many channels the device is giving us, up to what the
            //  buffer was sized for. On a phone with one microphone that is
            //  one, and the take stays mono.
            const int chans = juce::jmin (recordBuffer.getNumChannels(), out.getNumChannels());
            for (int ch = 0; ch < chans; ++ch)
                recordBuffer.copyFrom (ch, rp, out.getReadPointer (ch, startSample), n);

            apuntaPicos (rp, rp + n);
            rp += n;
            recordPos.store (rp, std::memory_order_release);
        }
        if (rp >= cap)
            recording.store (false, std::memory_order_release);   // full -> auto stop
    }
    escribiendoToma.store (false, std::memory_order_release);

    //  0-mon. Y LA COPIA PARA EL MONITOR, aqui y no mas abajo: la entrada vive
    //        en `out` hasta la etapa 2, que la borra. La suma se hace en 5d-mon
    //        -antes del master- y para entonces esto ya no existe.
    //
    //        Se copia si el monitor esta pedido O si todavia se esta apagando:
    //        sin la segunda mitad, apagarlo cortaria la rampa a la mitad y eso
    //        es un click, que es justo lo que la rampa existe para no dar.
    const bool monPedido = monitorTarget.load (std::memory_order_relaxed) > 0.0f
                           || smMonitor > 1.0e-6f;
    if (monPedido && monitorInChans > 0)
    {
        const int chans = juce::jmin (monitorInChans, out.getNumChannels());
        const int n     = juce::jmin (numSamples, monitorBuf.getNumSamples());
        for (int ch = 0; ch < chans; ++ch)
            monitorBuf.copyFrom (ch, 0, out.getReadPointer (ch, startSample), n);
    }

    // 0b. Latency probe: arm on the first block after the request, so the
    //     record index and the click's frame share one timeline (the capture
    //     above and this counter both advance by numSamples per callback).
    if (probeArm.exchange (false, std::memory_order_acq_rel))
    {
        probeCounter = 0;
        probeClickAt = (int) (0.30 * systemSampleRate);   // let the stream settle first
        probeLength  = (int) (1.20 * systemSampleRate);
        recordPos.store (0, std::memory_order_relaxed);
        recording.store (true, std::memory_order_release);
        probing.store (true, std::memory_order_release);
    }

    // 1. Adopt freshly published per-pad samples, and let go of cleared ones.
    //    A clear is consumed FIRST so that "empty this pad, then load a new
    //    sound into it" in the same block ends with the new sound rather than
    //    with nothing.
    if (const int lim = limitePedido.load (std::memory_order_relaxed); lim != voiceLimit)   // voces#limite
    {
        for (size_t v = (size_t) lim; v < voices.size(); ++v) voices[v].kill();
        voiceLimit = lim;
    }
    maxVoicesOnPad = porPadPedido.load (std::memory_order_relaxed);

    for (int slot = 0; slot < kNumPads; ++slot)
    {
        if (pendingClear[(size_t) slot].exchange (false, std::memory_order_acquire))
        {
            for (auto& v : voices)
                if (v.active && v.slot == slot)
                    v.kill();

            retired.push (padSample[(size_t) slot]);
            padSample[(size_t) slot] = nullptr;
            ventanaViva[(size_t) slot] = { 0, 0 };   // estabilidad#31: la ventana compartida ya no la toca este hilo
        }

        if (auto* incoming = pendingPad[(size_t) slot].exchange (nullptr, std::memory_order_acquire))
        {
            retired.push (padSample[(size_t) slot]);
            padSample[(size_t) slot] = incoming;
            ventanaViva[(size_t) slot] = { 0, incoming->buffer.getNumSamples() };
        }

        if (padSample[(size_t) slot] != nullptr) ventanaDe (slot, padSample[(size_t) slot]);   // estabilidad#31: recoge el recorte de la que suena
    }

    //  Y LA TABLA DE CLIPS, por el mismo camino y por la misma razon: un
    //  intercambio de puntero, la vieja a retirar, y el hilo de audio sin
    //  reservar ni soltar nada. Ver publicaClips.
    if (auto* nueva = pendingClips.exchange (nullptr, std::memory_order_acquire))
    {
        //  La que sale va a la cola: soltarla aqui seria un `delete` en el hilo
        //  de audio, que es lo unico que este hilo no puede hacer.
        clipsRetiradas.push (clips);
        clips = nueva;
        clipsVivos.store (nueva->n, std::memory_order_relaxed);
    }

    //  Y LA DE AUTOMATIZACION, por el mismo camino y con la misma cola: la que
    //  sale se retira para que la suelte el hilo de mensajes, porque `delete`
    //  aqui es lo unico que este hilo no puede hacer. Una cola y no un hueco
    //  por lo mismo que la de clips - dos publicaciones adoptadas dentro del
    //  mismo tic del temporizador perderian una tabla entera.
    if (auto* nueva = pendingAuto.exchange (nullptr, std::memory_order_acquire))
    {
        autoRetiradas.push (autom);
        autom = nueva;
        autoVivos.store (nueva->n, std::memory_order_relaxed);
    }

    //  Y LA DE BLOQUES DE LA CANCION, que desde la tanda de la playlist por
    //  pasos es una tabla como las otras dos y no una rejilla de atomicos.
    if (auto* nueva = pendingBloques.exchange (nullptr, std::memory_order_acquire))
    {
        bloquesRetiradas.push (bloques);
        bloques = nueva;
        bloquesVivos.store (nueva->n, std::memory_order_relaxed);
    }

    // 2. Clear output.
    out.clear (startSample, numSamples);

    Mezcla mz;   // codigo#22: lo que las fases comparten, en la pila como antes
    mz.out = &out; mz.startSample = startSample; mz.numSamples = numSamples;

    // 2b. Work out, once per block, where each pad's signal is going: how
    //     much of it into each effect bus, and how much is left for the dry
    //     path. The tone effects take a pad off dry by the same amount they
    //     take it on to their own bus, so a fully-sent filter replaces the
    //     sound instead of sitting beside it. Delay and reverb add on top.
    //
    //     Sends are smoothed per block for the same reason every other knob
    //     here is: a raw jump in a gain that is being summed is a click.
    mz.busChans = juce::jmin (2, out.getNumChannels());
    mz.kSend = 1.0f - std::exp ((float) -numSamples / (0.020f * (float) systemSampleRate));
    //  Lo que el CANAL escala, aparte del seco: el medidor mide lo que pasa por
    //  el canal y no lo que le queda al pad despues de que los insertos se
    //  lleven su parte -con `dryGain` un inserto al 100% dejaria el medidor a
    //  cero justo cuando el canal mas trabaja-.
    //  El pan y el ancho QUE EL CANAL APORTA, resueltos por pad y por bloque
    //  igual que su ganancia: multiplicar o sumar algo que ya se calculaba no
    //  es una etapa nueva.
    //  ALIMENTADOS POR BUS Y NO POR TIPO, que es el cambio entero de esta
    //  tanda visto desde aqui: un inserto tiene un bus por canal. Ver `busDe`.
    //  Y EL CANAL DEL PAD SE RECUERDA. El bucle que acumula en los buses corre
    //  por SEGMENTO -el transporte parte el bloque en los bordes de paso- asi
    //  que volver a leer el atomico alli seria leerlo varias veces por bloque
    //  y, peor, poder leer dos valores distintos dentro del mismo bloque si la
    //  cara mueve el pad de canal entre dos segmentos: la mitad del pad se iria
    //  a un bus y la otra mitad a otro.

    //  Quien decide si un pad se salta el bucle largo es la MASCARA: si el pad
    //  no manda a nadie, `setPadSend` garantiza que sus envios valen cero y el
    //  producto de mas abajo sale cero pase lo que pase con las mezclas. Aqui
    //  vivia ademas un `anyFxOpen` que sumaba las siete mezclas, y salio de la
    //  condicion hace tandas por lo que dice el parrafo de abajo: se quedo
    //  calculado y sin leer, o sea una cuenta por bloque que no decide nada.
    mz.sendMask = padSendMask.load (std::memory_order_relaxed);
    //  Y la de los filtros, que decide lo mismo: un pad filtrado tiene que
    //  renderizarse APARTE aunque no mande a ningun efecto, porque no se puede
    //  filtrar una senal que ya se sumo con otras quince.
    mz.filtMask = padFiltMask.load (std::memory_order_relaxed);
    //  UNA vez por bloque, no una por pad: es un atomico que la cara mueve con
    //  el dedo y el bucle lo consulta sesenta y cuatro veces.
    mz.miraCan = canalMirado.load (std::memory_order_relaxed);
    //  Y si la MESA esta a la vista, los sesenta y cuatro: ver `miraMesa`.
    mz.miraMesa = mesaMirada.load (std::memory_order_relaxed);
    for (auto& x : mz.picoPad) x = 0.0f;

    //  codigo#22: cada fase se cronometra solo si el banco lo pide (midePorFases)
    auto t = porFases ? juce::Time::getHighResolutionTicks() : 0;
    int fase = 0;
    const auto marca = [this, &t, &fase] () noexcept
    {
        if (porFases)
        {
            const auto a = juce::Time::getHighResolutionTicks();
            tFase[fase] += a - t; ++nFase[fase]; t = a;
        }
        ++fase;
    };

    //  cpu#cadena: las dieciseis listas de la cadena, una vez por bloque.
    if (cadenaTocada.exchange (false, std::memory_order_acquire)) recalculaCadenas();   // cpu#vela
    faseGanancias (mz); marca();
    faseEventos(); marca();
    faseSecuenciador (mz); marca();
    faseBuses (mz); marca();
    faseMonitor (mz); marca();
    faseLimitador (mz); marca();
    faseBombeoYVivo (mz); marca();
    faseToma (mz); marca();
    faseNivelMaster (mz); marca();
    faseSonda (mz); marca();
    faseOsciloscopio (mz); marca();
    faseTono (mz); marca();
    faseCabezales(); marca();
    faseVu (mz); marca();
}

const char* AudioEngine::nombreFase (int f) noexcept
{
    static const char* const n[kFases] = { "ganancias", "eventos", "secuenciador", "buses", "monitor",
                                           "limitador", "bombeo y vivo", "toma", "nivel master", "sonda",
                                           "osciloscopio", "tono", "cabezales", "vu" };
    return juce::isPositiveAndBelow (f, kFases) ? n[f] : "";
}

void AudioEngine::faseGanancias (Mezcla& mz) noexcept
{
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    const float kSend = mz.kSend;
    const std::uint64_t sendMask = mz.sendMask;
    const std::uint64_t filtMask = mz.filtMask;
    const int miraCan = mz.miraCan;
    const bool miraMesa = mz.miraMesa;
    auto& sendGain = mz.sendGain;
    auto& dryGain = mz.dryGain;
    auto& canGain = mz.canGain;
    auto& canPan = mz.canPan;
    auto& canAnc = mz.canAnc;
    auto& busFed = mz.busFed;
    auto& canalDePad = mz.canalDePad;
    auto& padSplit = mz.padSplit;
    //  efectos#rutas: las rutas vivas del bloque, con su rampa, y la pasada de cada canal: la de quien le manda, mas uno. Sin ninguna todo queda como estaba, bit a bit.
    hayEnvios = false;
    numRutas = 0;
    profMax = 0;
    enviaCanal.fill (false);
    profCanal.fill (0);
    const float kBlock = 1.0f - std::exp ((float) -numSamples / (0.020f * (float) systemSampleRate));
    //  cpu#vela: la tabla entera solo cuando alguien toca una ruta; quieta y sin ninguna viva no hay nada que leer.
    const bool miraRutas = envioTocado.exchange (false, std::memory_order_acquire) || rutasVivas;
    if (miraRutas)
    for (int c = 0; c < kNumCanales; ++c)
        for (int d = 0; d < kNumCanales; ++d)
        {
            const float obj = canalEnvio[(size_t) c][(size_t) d].load (std::memory_order_relaxed);
            float& sm = smEnv[(size_t) c][(size_t) d];
            if (obj <= 0.0f && sm <= 0.0f) continue;
            const float g0 = sm;
            float g1 = g0 + kBlock * (obj - g0);
            if (std::abs (g1 - obj) < 1.0e-4f) g1 = obj;
            sm = g1;
            rutas[(size_t) numRutas++] = { c, d, g0, g1 };
            enviaCanal[(size_t) c] = true;
        }
    rutasVivas = numRutas > 0;
    if (numRutas > 0)
    {
        hayEnvios = true;
        for (int c = 0; c < kNumCanales; ++c)
            if (enviaCanal[(size_t) c])
                for (int ch = 0; ch < 2; ++ch) salidaDeCanal[(size_t) c].clear (ch, startSample, numSamples);
        //  Un circulo -un envio que se cierra mientras otro aun se apaga- no cuelga: la pasada topa en la ultima y esa ruta calla ese bloque.
        for (int vuelta = 0; vuelta < kNumCanales; ++vuelta)
        {
            bool cambia = false;
            for (int i = 0; i < numRutas; ++i)
            {
                const auto& r = rutas[(size_t) i];
                const int p = profCanal[(size_t) r.desde] + 1;
                if (p < kNumCanales && p > profCanal[(size_t) r.hacia]) { profCanal[(size_t) r.hacia] = p; cambia = true; }
            }
            if (! cambia) break;
        }
        for (int c = 0; c < kNumCanales; ++c)
        {
            profMax = juce::jmax (profMax, profCanal[(size_t) c]);
            if (profCanal[(size_t) c] == 0) retVivo[(size_t) c] = false;   // el que deja de recibir arranca su fader de cero la proxima vez
        }
    }
    else retVivo.fill (false);
    for (int p = 0; p < kNumPads; ++p)
    {
        const bool filtered = (filtMask >> (unsigned) p) & 1ull;
        //  ...y el suavizado tiene que TERMINAR de bajar antes de saltarse el
        //  pad, o un envio que se cierra se queda congelado a medio camino en
        //  vez de irse a cero: silencio a medias que no se va nunca. Por eso
        //  el corte mira tambien smSendHot, que es el pad que aun se mueve.
        //  Y SIN `anyFxOpen`, que sobraba y ademas deshacia justo lo que la
        //  mascara existe para hacer. Si el pad no esta en la mascara,
        //  `setPadSend` garantiza que sus seis envios valen cero, asi que el
        //  producto de mas abajo vale cero pase lo que pase con las mezclas -
        //  y con el termino puesto bastaba abrir UN efecto para que los
        //  sesenta y cuatro pads volvieran al bucle largo: 384 cargas
        //  atomicas y 384 pasos de suavizado por bloque. Medido con la fila
        //  nueva de Tests/Cpu.cpp, que es la que faltaba para verlo.
        const bool listed = (sendMask >> (unsigned) p) & 1ull;

        //  EL CANAL DEL PAD, y su ganancia y su mute. Se leen una vez por pad y
        //  por bloque, como el pan y el ancho: multiplican lo que ya se
        //  calculaba -el seco y los envios- asi que no hay una etapa nueva.
        //
        //  Y el suavizado es el MISMO `kSend` de 20 ms que los envios: un fader
        //  sin suavizar da un salto de nivel en el borde del bloque, que es
        //  exactamente el chasquido que la constante existe para no tener.
        //  Y EL SOLO DEL CANAL, por la misma puerta que el mute y por la misma
        //  razon: cae dentro de `gCan`, o sea del fader que ya se suaviza con
        //  `kSend`, asi que no hay etapa nueva, ni rama en el bucle de
        //  muestras, ni un salto de nivel en el borde del bloque. Un solo que
        //  chasquea al pulsarlo no sirve para lo que sirve un solo.
        const int  canal = (int) padCanal[(size_t) p].load (std::memory_order_relaxed);
        //  Y UN PAD PUEDE NO TENER CANAL, que es como nacen los sesenta y
        //  cuatro. Va derecho al maestro: ganancia uno, sin mute, sin solo y
        //  sin envios -la mascara ya lo deja fuera en `refrescaSendMask`-. La
        //  guarda es ademas lo que impide indexar `canalGain[255]`.
        const bool en   = AudioEngine::tieneCanal (canal);
        const float gCan  = destinoCanal (canal);
        float& smCan = smCanalDePad[(size_t) p];
        smCan += kSend * (gCan - smCan);
        const bool canalHot = std::abs (smCan - gCan) > 0.0005f;
        //  Y si es el canal que la cara esta MIRANDO, el pad se aparta aunque
        //  no mande a nadie: no se puede medir lo que ya se sumo con otros
        //  quince. Ver `miraCanal` — son los pads de UN canal, no los 64.
        const bool medido = (canal == miraCan) || miraMesa;
        canGain[p] = smCan;
        canPan[p]  = en ? canalPan[(size_t) canal].load (std::memory_order_relaxed)   : 0.0f;
        canAnc[p]  = en ? canalAncho[(size_t) canal].load (std::memory_order_relaxed) : 1.0f;

        if (! listed && ! smSendHot[(size_t) p] && ! medido)
        {
            dryGain[p]  = smCan;
            //  Un canal con el fader en uno y sin mute no obliga a nada: el pad
            //  sigue yendo entero al master por el camino corto, que es el que
            //  la mascara existe para proteger. Solo se aparta si el canal lo
            //  esta MOVIENDO o lo ha bajado.
            //  Y «distinto de uno» por los DOS lados, que es el mismo fallo
            //  que el guardia del master tenia y por el mismo motivo: el
            //  camino corto renderiza las voces DIRECTAMENTE en la salida y no
            //  multiplica por `dryGain`, asi que solo vale cuando el canal
            //  esta en la unidad clavada. Con `smCan < 0.9995f` un canal por
            //  ENCIMA de 0 dB tomaba el camino corto y su ganancia no se
            //  aplicaba nunca: bajar el fader se oia y subirlo no.
            padSplit[p] = filtered || canalHot || std::abs (smCan - 1.0f) > 0.0005f
                            || (en && enviaCanal[(size_t) canal]);
            canalDePad[p] = canal;
            for (int f = 0; f < kNumFx; ++f) sendGain[p][f] = 0.0f;
            continue;
        }

        float dry = 1.0f;
        bool  any = false;
        bool  hot = canalHot;
        //  Y SIN CANAL NO SE INDEXA NADA, que era un desbordamiento de verdad y
        //  no una hipotesis: aqui abajo se lee `canalSend[canal]`, y `canal`
        //  vale `kSinCanal` -o sea 255-
        //  para un pad que no esta en ninguna tira. El `continue` de arriba tapa
        //  el caso normal, pero no el de un pad al que se le acaba de QUITAR el
        //  canal: `smSendHot` sigue puesto mientras el envio baja, y por ahi se
        //  entra con 255. Un pad sin canal no manda a nadie, que ademas es la
        //  respuesta correcta y no solo la segura.
        if (! en)
        {
            for (int f = 0; f < kNumFx; ++f)
            {
                float& sm = smSend[(size_t) p][(size_t) f];
                sm += kSend * (0.0f - sm);
                const float g = (sm < 0.0005f) ? 0.0f : sm;
                sendGain[p][f] = g * smCan;
                if (! juce::exactlyEqual (sm, 0.0f)) hot = true;
            }
            dryGain[p]  = smCan;
            canalDePad[p] = canal;
            //  Y MEDIDO TAMBIEN AQUI: un pad sin canal -como nacen los
            //  sesenta y cuatro- va derecho al master, y con la mesa a la
            //  vista su barra tiene que decir lo que pone igual que las demas.
            //  Sin `medido` tomaba el camino corto y su vumetro se quedaba en
            //  el suelo con el pad sonando.
            padSplit[p] = filtered || canalHot || std::abs (smCan - 1.0f) > 0.0005f || medido;
            smSendHot[(size_t) p] = hot;
            continue;
        }
        //  EL PAD ENTRA ENTERO EN EL PRIMER ESLABON, que es la cadena.
        //
        //  Antes este bucle daba a CADA efecto su fraccion del pad y le restaba
        //  esa fraccion al camino seco: correcto para un efecto y falso para
        //  dos, porque los dos recibian el pad y sus salidas se sumaban. Ahora
        //  el pad va completo al primero de la cadena de su canal, cada eslabon
        //  se lo pasa al siguiente -ver `returnBus`- y el MIX de cada ranura se
        //  aplica ALLI, alrededor de su etapa, que es donde significa algo.
        //
        //  Y SIN EXCEPCIONES desde la Tanda 30. Los de la mesa -DLY, REV, AMB
        //  y PNG- recibian aqui su copia del pad cuando el canal no tenia
        //  cadena; ahora son eslabones de su tira como los demas -ver
        //  `fxEsEnvio`- y la copia la toman del final de la cadena siempre.
        const int primero = sigCadena (canal, -1);   // cpu#cadena

        for (int f = 0; f < kNumFx; ++f)
        {
            float target = 0.0f;
            if (f == primero)
            {
                //  El primer eslabon recibe el pad ENTERO. El recorte del pad
                //  -el envio por pad de los ficheros viejos- se queda como lo
                //  que siempre fue, un factor heredado, y no puede recortar un
                //  inserto: el aparato es del canal, no del pad.
                target = 1.0f;
            }
            float& sm = smSend[(size_t) p][(size_t) f];
            sm += kSend * (target - sm);
            const float g = (sm < 0.0005f && target < 0.0005f) ? 0.0f : sm;
            sendGain[p][f] = g * smCan;
            if (sendGain[p][f] > 0.0f) { any = true; busFed[(size_t) busDe (canal, f)] = true; mz.canalFed |= 1u << (unsigned) canal; }
            if (! juce::exactlyEqual (sm, 0.0f)) hot = true;      // aun no ha terminado de bajar
            //  Y EL SECO SE LO LLEVA LA CADENA ENTERA: lo que entra en el primer
            //  eslabon deja de ir por el camino seco, porque va a salir por el
            //  ultimo. Con un canal sin cadena, `dry` se queda en uno.
            if (f == primero) dry *= (1.0f - g);
        }
        dryGain[p]  = dry * smCan;
        canalDePad[p] = canal;
        padSplit[p] = any || filtered || canalHot || enviaCanal[(size_t) canal]
                          || std::abs (smCan - 1.0f) > 0.0005f || medido;
        smSendHot[(size_t) p] = hot;
    }

    //  cpu#vela: solo los canales con algo dentro; los buses de los demas nadie los lee.
    const std::uint32_t conAlgo = mz.canalFed | canalSuena;
    for (int c = 0; c < kNumCanales; ++c)
        if ((conAlgo >> (unsigned) c) & 1u)
            for (int f = 0; f < kNumFx; ++f)
            {
                const auto b = (size_t) busDe (c, f);
                if (busFed[b] || busRinging[b]) fxBus[b].clear (startSample, numSamples);
            }
}

void AudioEngine::renderVoices (Mezcla& mz, int s, int nn) noexcept
{
    auto& out = *mz.out;
    const int busChans = mz.busChans;
    const std::uint64_t filtMask = mz.filtMask;
    const int miraCan = mz.miraCan;
    const bool miraMesa = mz.miraMesa;
    auto& sendGain = mz.sendGain;
    auto& dryGain = mz.dryGain;
    auto& canGain = mz.canGain;
    auto& canPan = mz.canPan;
    auto& canAnc = mz.canAnc;
    auto& canalDePad = mz.canalDePad;
    auto& padSplit = mz.padSplit;
    auto& picoCan = mz.picoCan;
    auto& picoPad = mz.picoPad;
    //  One pass over the pool: bucket the live voices by pad, and read
    //  each pad's gain and pan ONCE instead of once per voice that
    //  happens to be on it.
    padFirstVoice.fill (-1);

    float padGainNow[kNumPads], padPanNow[kNumPads], padAnchoNow[kNumPads];
    bool  padTouched[kNumPads] = {};

    //  Hasta el final de la cola de robo y no solo del pool: las voces de
    //  detras de voiceLimit son las robadas con el pool lleno, que se
    //  estan apagando y tienen que sonar sus 72 muestras.
    for (int v = voiceLimit + kColaRobo - 1; v >= 0; --v)
    {
        auto& vc = voices[(size_t) v];
        if (! vc.active || vc.slot < 0 || vc.slot >= kNumPads) continue;

        if (! padTouched[vc.slot])
        {
            padTouched[vc.slot] = true;
            padGainNow[vc.slot] = effectiveGain (vc.slot);
            //  EL DEL PAD MAS EL DEL CANAL. El pad dice donde esta dentro
            //  del grupo y el canal mueve el grupo entero; acotado porque
            //  dos mandos al maximo no pueden sacar la señal del estereo.
            padPanNow [vc.slot] = juce::jlimit (-1.0f, 1.0f,
                                    padPan[(size_t) vc.slot].load (std::memory_order_relaxed)
                                      + canPan[vc.slot]);
            padAnchoNow[vc.slot] = juce::jlimit (0.0f, 2.0f,
                                    padAncho[(size_t) vc.slot].load (std::memory_order_relaxed)
                                      * canAnc[vc.slot]);
        }

        // Control-rate retarget: a looping or long voice keeps following
        // its pad's VOLUME and PAN instead of freezing start()'s values.
        vc.retarget (padGainNow[vc.slot], padPanNow[vc.slot], padAnchoNow[vc.slot]);
        //  tempo#sincro: si el tempo se mueve con la nota sonando, la nota lo sigue.
        if (vc.sincro)
            if (const float tiempos = padTiempos[(size_t) vc.slot].load (std::memory_order_relaxed); tiempos > 0.0f)
                vc.ponTempo (true, estiraDe (vc, tiempos));

        voiceNextInPad[(size_t) v] = padFirstVoice[(size_t) vc.slot];
        padFirstVoice[(size_t) vc.slot] = v;
    }

    //  A pad that sends nowhere goes straight to the master, exactly as
    //  before. One that does is rendered on its own first, because you
    //  cannot take a share of a signal that has already been summed with
    //  fifteen others.
    for (int p = 0; p < kNumPads; ++p)
    {
        if (padFirstVoice[(size_t) p] < 0)      // nothing of this pad is sounding
            continue;

        if (! padSplit[p])
        {
            for (int v = padFirstVoice[(size_t) p]; v >= 0; v = voiceNextInPad[(size_t) v])
                voices[(size_t) v].render (out, s, nn, padSample[(size_t) p]);
            continue;
        }

        for (int ch = 0; ch < 2; ++ch)
            padScratch.clear (ch, s, nn);

        for (int v = padFirstVoice[(size_t) p]; v >= 0; v = voiceNextInPad[(size_t) v])
            voices[(size_t) v].render (padScratch, s, nn, padSample[(size_t) p]);

        //  EL FILTRO DEL PAD, sobre lo que el pad acaba de sonar y antes
        //  de repartirlo: el seco y los seis envios salen todos del mismo
        //  sitio, asi que filtrar aqui filtra las siete rutas de una vez.
        //  Filtrar despues habria querido decir siete filtros por pad.
        if ((filtMask >> (unsigned) p) & 1ull)
        {
            //  Coeficientes UNA VEZ POR BLOQUE, no por muestra: la tangente
            //  cuesta lo que cuesta y el corte lo mueve un dedo, no el
            //  audio. Y en float por muestra, en double por bloque.
            const float hz = juce::jlimit (20.0f, (float) (0.45 * systemSampleRate),
                                           corteVivo (p));
            const float rs = padReso[(size_t) p].load (std::memory_order_relaxed);
            //  Q de 0.707 (Butterworth, sin pico) a 8. Mas arriba el filtro
            //  se pone a oscilar solo, que es un sintetizador y no un
            //  sampler: 8 son unos 18 dB de realce, suficiente para que un
            //  barrido cante y poco para que se desmande.
            const float q = 0.707f + rs * (8.0f - 0.707f);
            const float g = (float) std::tan (juce::MathConstants<double>::pi * (double) hz / systemSampleRate);
            const float k = 1.0f / q;
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1;
            const float a3 = g * a2;

            for (int ch = 0; ch < busChans; ++ch)
            {
                auto& st = padFiltState[(size_t) p][(size_t) juce::jmin (ch, 1)];
                float ic1 = st.ic1, ic2 = st.ic2;
                float* d = padScratch.getWritePointer (ch, s);

                for (int i = 0; i < nn; ++i)
                {
                    const float x  = d[i];
                    const float v3 = x - ic2;
                    const float v1 = a1 * ic1 + a2 * v3;
                    const float v2 = ic2 + a2 * ic1 + a3 * v3;
                    ic1 = 2.0f * v1 - ic1;
                    ic2 = 2.0f * v2 - ic2;
                    d[i] = v2;                    // paso bajo
                }

                //  Los integradores, no las muestras: si uno se va a NaN
                //  -una muestra envenenada entrando con Q alta- se queda
                //  ahi para siempre y el pad enmudece hasta reiniciar,
                //  porque el estado se realimenta. La barrera del master
                //  limpia la SALIDA y no puede limpiar esto.
                if (! std::isfinite (ic1) || ! std::isfinite (ic2)) ic1 = ic2 = 0.0f;
                st.ic1 = ic1; st.ic2 = ic2;
            }
        }

        //  EL PICO DEL CANAL MIRADO, aqui y no en el master: aqui el pad
        //  suena SOLO -para eso existe padScratch- y por el fader del canal
        //  ya ha pasado. Un barrido por pad medido y por bloque, y solo de
        //  los pads de UN canal. Ver `miraCanal`.
        //  Y EL DE CADA PAD si la mesa mira, con el mismo barrido: se
        //  hace UNA vez y sirve a los dos. Ver `miraMesa`.
        const bool delCanal = miraCan >= 0
                           && (int) padCanal[(size_t) p].load (std::memory_order_relaxed) == miraCan;
        if (delCanal || miraMesa)
        {
            float mn = 0.0f, mx = 0.0f;
            for (int ch = 0; ch < busChans; ++ch)
            {
                const auto r = juce::FloatVectorOperations::findMinAndMax (
                                   padScratch.getReadPointer (ch, s), nn);
                mn = juce::jmin (mn, r.getStart());
                mx = juce::jmax (mx, r.getEnd());
            }
            const float pico = juce::jmax (std::abs (mn), std::abs (mx)) * canGain[p];
            if (delCanal) picoCan = juce::jmax (picoCan, pico);
            if (miraMesa) picoPad[p] = juce::jmax (picoPad[p], pico);
        }

        if (dryGain[p] > 0.0005f)
            for (int ch = 0; ch < busChans; ++ch)
                out.addFrom (ch, s, padScratch, ch, s, nn, dryGain[p]);
        //  efectos#retorno: el seco de un canal que manda se apunta tambien en su salida.
        if (dryGain[p] > 0.0005f && tieneCanal (canalDePad[p]) && enviaCanal[(size_t) canalDePad[p]])
            for (int ch = 0; ch < busChans; ++ch)
                salidaDeCanal[(size_t) canalDePad[p]].addFrom (ch, s, padScratch, ch, s, nn, dryGain[p]);

        for (int f = 0; f < kNumFx; ++f)
            if (sendGain[p][f] > 0.0f)
            {
                auto& bus = fxBus[(size_t) busDe (canalDePad[p], f)];
                for (int ch = 0; ch < busChans; ++ch)
                    bus.addFrom (ch, s, padScratch, ch, s, nn, sendGain[p][f]);
            }
    }
}

void AudioEngine::faseEventos() noexcept
{
    // 3. Drain UI trigger commands (taps fire at block start — human jitter
    //    dwarfs one block; the sequencer below is the sample-accurate path).
    //  Y CADA COLA CON SU PRESUPUESTO.
    //
    //  Las dos vaciaban en el MISMO array y con la MISMA n, asi que la de la
    //  interfaz se comia el cubo entero: con 255 comandos de dedo en un bloque,
    //  a MIDI le quedaba UNO y el resto se CONSUMIA -finishedRead avanza- y se
    //  perdia en silencio, sin pasar siquiera por droppedCommands. Dos colas
    //  por contrato y un solo cubo entre las dos es media cola.
    //
    //  Sesenta y cuatro huecos para MIDI: son mas que las voces que caben, o
    //  sea mas de los que pueden sonar a la vez.
    constexpr int kMaxCmds  = 256;
    constexpr int kCupoMidi = 64;
    constexpr int kTopeUi   = kMaxCmds - kCupoMidi;
    Command local[kMaxCmds];
    int n = 0;
    int tirados = 0;
    commands.drain ([&local, &n, &tirados] (const Command& c) noexcept
                    { if (n < kTopeUi) local[n++] = c; else ++tirados; });
    //  ...y la de MIDI, en el mismo sitio y con el mismo trato: un teclado no
    //  es un ciudadano de segunda, dispara igual que un dedo. Dos colas, un
    //  consumidor.
    midiCommands.drain ([&local, &n, &tirados] (const Command& c) noexcept
                        { if (n < kMaxCmds) local[n++] = c; else ++tirados; });
    //  Y LO TIRADO SE CUENTA. Un tope que se supera en silencio no protege,
    //  esconde - es la misma frase que ya costo la novena tapa de
    //  layoutModuleBar.
    if (tirados > 0) droppedCommands.fetch_add (tirados, std::memory_order_relaxed);

    //  CUANTIZAR EL DISPARO EN DIRECTO. Ver setLiveQuantise.
    //
    //  Al SIGUIENTE paso, no al mas cercano: el mas cercano puede estar en el
    //  pasado y no hay forma de disparar hacia atras. Con una ventana en la
    //  mitad del paso - si acabas de pasar uno, suena ya; si estas llegando al
    //  siguiente, espera - que es lo que redondear al mas cercano significa
    //  cuando solo se puede esperar.
    const bool quantiseNow = liveQuant.load (std::memory_order_relaxed)
                          && playing.load (std::memory_order_relaxed);

    //  EL PRIMER BLOQUE TRAS PREPARAR: los golpes que esperaban en la cola
    //  mientras el flujo estaba parado -una llamada, la app al fondo, un cambio
    //  de ruta- salian TODOS en este bloque, en el mismo instante: ocho pads
    //  tocados durante una llamada sonaban como un solo golpe de ocho
    //  (Tribunal 2026-09, 1.2). Se queda el ULTIMO, que es el que despierta el
    //  audio cuando es un toque el que lo reabre, y el resto se tira y se
    //  cuenta. Solo los NoteOn: un NoteOff, un Panic o un cambio de estado se
    //  aplican siempre.
    int golpeQueQueda = -1;
    const bool tiraViejos = recienPreparado.load (std::memory_order_acquire);
    if (tiraViejos)
    {
        recienPreparado.store (false, std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            if (local[i].type == Command::Type::NoteOn) golpeQueQueda = i;
    }

    for (int i = 0; i < n; ++i)
    {
        if (tiraViejos && local[i].type == Command::Type::NoteOn && i != golpeQueQueda)
        {
            golpesViejos.fetch_add (1, std::memory_order_relaxed);
            continue;
        }
        if (quantiseNow && local[i].type == Command::Type::NoteOn && numPending < (int) pending.size())
        {
            const double sps = samplesPerStepNow();
            if (sps > 1.0)
            {
                //  `stepAccum` son las muestras desde el ULTIMO borde, asi que
                //  la primera mitad del paso es "acabas de pasar uno" y suena
                //  ya. La condicion estaba al reves: lo tocado a tiempo
                //  esperaba casi un paso entero y lo tocado tarde sonaba sin
                //  cuantizar (auditoria 2026-10, secuenciador#0).
                //  secuenciador#fase: un borde aplazado a este bloque es "acabas de pasar uno".
                const double acc = stepAccum >= sps - 1.0e-9 ? stepAccum - sps : stepAccum;
                const double toNext = sps - acc;
                if (acc >= sps * 0.5)
                {
                    pending[(size_t) numPending++] = { (int) toNext, local[i].slot,
                                                       (int) local[i].semitones, local[i].velocity };
                    continue;
                }
            }
        }
        handleCommand (local[i]);
    }

    //  3b. The lifeboat. Anything the queue refused arrives here instead, as
    //      one bit per pad. It fires at the pad's own settings because that is
    //      all a bit can carry, which is exactly enough to keep playing.
    if (const auto mask = fallbackTriggers.exchange (0, std::memory_order_acquire))
        for (int p = 0; p < kNumPads; ++p)
            if ((mask & ((std::uint64_t) 1u << p)) != 0)
                triggerPad (p);
}

void AudioEngine::faseSecuenciador (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 4+5. Sequencer transport + voice rendering, sample-accurate: the block
    //      is split at step boundaries, each step fires exactly on its frame
    //      (the old version quantised every step to frame 0 of the block —
    //      up to ~12 ms of jitter and flams at high BPM/large blocks).
    const bool isPlaying = playing.load (std::memory_order_relaxed);
    if (isPlaying && ! wasPlaying)
    {
        currentStep = -1; stepAccum = 0.0; chainPos = 0; numPending = 0;
        numAdelantos = numAdelantosAhora = 0; pasosRodados = 0;
        for (auto& t : tocados) t.store (-1, std::memory_order_relaxed);
        relojPaso = 0.0;   // el LFO a tempo arranca con el bombo (audio-dsp#18)
        songStep = -1; songBar.store (-1, std::memory_order_relaxed);
        for (auto& av : arpVivo) av.quedan = 0;   // LS5
        ultimaNota.fill (-999);   // LS6
        //  Y el paso de la automatizacion, que si no quien graba seguiria
        //  escribiendo en el ultimo paso que sono antes de parar.
        pasoAuto.store (-1, std::memory_order_relaxed);
        for (auto& u : ultimoDisparo) u.store (-1, std::memory_order_relaxed);
        playStep.store (-1, std::memory_order_relaxed);
        //  Y EL CLIC EMPIEZA EN EL PRIMER TIEMPO. Sin esto, el tono fuerte cae
        //  donde lo dejo la vez anterior y el metronomo dice que el compas
        //  empieza en un sitio que no es - que es peor que no tenerlo.
        clicPaso = 0;
        //  Y si hay cuenta atras armada, la cancion espera al borde de compas.
        arranqueEnBorde = cuentaPasos.load (std::memory_order_relaxed) > 0;
        relojMidi = 0.0;   // secuenciador#11
        if (midiOutOn.load (std::memory_order_relaxed))
            midiOut.push ({ 0, 0, false, 0, 0, MidiIo::NoteEvent::Tipo::Arranca });
    }
    else if (! isPlaying && wasPlaying)
    {
        if (midiOutOn.load (std::memory_order_relaxed))   // secuenciador#11
            midiOut.push ({ 0, 0, false, 0, 0, MidiIo::NoteEvent::Tipo::Para });
        playStep.store (-1, std::memory_order_relaxed);
        //  Parar cancela la cuenta atras: si no, volver a dar a PLAY se comeria
        //  los pasos que quedaran de la anterior sin que nadie los hubiera
        //  pedido.
        cuentaPasos.store (0, std::memory_order_relaxed);
        grabarTrasCuenta.store (false, std::memory_order_relaxed);   // tomas#cuenta: sin esto la toma se arma sola al volver a PLAY
        //  Y AL PARAR, EL PAD VUELVE A SER EL PAD. El bloqueo de corte dura
        //  hasta que otro paso diga otra cosa, y con el transporte parado no va
        //  a decirlo nadie: sin esto, parar en mitad de un barrido dejaba el
        //  pad filtrado a 200 Hz y el mando CORTE diciendo 8 kHz.
        for (int p = 0; p < kNumPads; ++p)
            if (pasoCutoff[(size_t) p].load (std::memory_order_relaxed) > 0.0f)
            {
                pasoCutoff[(size_t) p].store (-1.0f, std::memory_order_relaxed);
                refreshFiltMask (p);
            }
    }
    wasPlaying = isPlaying;

    //  secuenciador#11: 24 relojes por negra mientras suena.
    if (isPlaying)
    {
        const double porReloj = juce::jmax (1.0, 60.0 / juce::jmax (20.0, (double) bpm.load (std::memory_order_relaxed))
                                                     / 24.0 * systemSampleRate);
        const bool manda = midiOutOn.load (std::memory_order_relaxed);
        for (; relojMidi < (double) numSamples; relojMidi += porReloj)
            if (manda) midiOut.push ({ 0, 0, false, 0, 0, MidiIo::NoteEvent::Tipo::Reloj,
                                       (float) (relojMidi * 1000.0 / systemSampleRate) });   // midi#reloj
        relojMidi -= (double) numSamples;
    }

    if (! isPlaying)
    {
        renderVoices (mz, startSample, numSamples);
    }
    else
    {
        const int chainLen = chainLength.load (std::memory_order_relaxed);
        if (chainLen <= 0) chainPos = 0;
        int patternIdx = chainLen > 0 ? chainSlots[(size_t) chainPos].load (std::memory_order_relaxed)
                                      : (currentStep < 0 || patronSonando < 0) ? editPattern.load (std::memory_order_relaxed)
                                                                             : patronSonando;
        playingPattern.store (patternIdx, std::memory_order_relaxed);

        //  Cuanto dura un paso, en negras. Era 0.25 fijo - semicorcheas - y por
        //  eso no habia forma de escribir un tresillo ni de bajar a fusas: el
        //  patron entero estaba clavado a la rejilla de 1/16.
        const double beatsPerStep   = (double) stepBeats.load (std::memory_order_relaxed);
        const double secPerStep     = (60.0 / juce::jmax (20.0, (double) bpm.load (std::memory_order_relaxed))) * beatsPerStep;
        const double samplesPerStep = juce::jmax (1.0, secPerStep * systemSampleRate);

        //  A step no longer speaks once, on the beat. Swing pushes it late and
        //  a roll makes it speak several times, so what a step produces is a
        //  little list of hits with sample offsets, and the render loop below
        //  stops at each of them.
        auto retraso = [this, samplesPerStep, beatsPerStep] (int stepInPattern) noexcept
        {
            const float sw = swing.load (std::memory_order_relaxed);
            const int u = juce::jmax (1, (int) std::lround (beatsPerStep * kUnidadesPorPulso));
            const bool fina = 12 % u == 0;   // swing#rejilla: en 1/8 y tresillos, el paso impar como antes
            const bool tarde = fina ? (stepInPattern * u) % 24 == 12 : (stepInPattern & 1) != 0;   // secuenciador#3
            return tarde ? (int) ((double) (sw - 0.5f) * 2.0 * samplesPerStep * (fina ? 12.0 / (double) u : 1.0))   // audio-dsp#5
                         : 0;
        };

        auto encolaArp = [this, samplesPerStep] (ArpVivo& av, int p, int base) noexcept   // LS5
        {
            const int k = juce::jmin (av.div, av.quedan);
            for (int i = 0; i < k; ++i)
            {
                if (numPending >= (int) pending.size() || av.n <= 0)
                    { droppedCommands.fetch_add (1, std::memory_order_relaxed); break; }
                int idx = av.pos % av.n;
                if (av.modo == kArpAzar)
                {
                    auto h = (std::uint32_t) av.semilla * 2654435761u + (std::uint32_t) av.pos * 40503u;
                    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                    idx = (int) (h % (std::uint32_t) av.n);
                }
                const int at = base + (int) (samplesPerStep * (double) i / (double) av.div);
                pending[(size_t) numPending++] = { at, p, (int) av.notas[idx], av.vel, true, av.gate, av.plock };
                ++av.pos; --av.quedan;
            }
        };

        auto sigueArps = [this, &encolaArp, &retraso] () noexcept   // LS5 la nota larga sigue arpegiando
        {
            for (int p = 0; p < kNumPads; ++p)
            {
                auto& av = arpVivo[(size_t) p];
                if (av.quedan > 0 && av.desde != pasosDados) encolaArp (av, p, retraso (currentStep));
            }
        };

        //  Con `anticipo` solo salen los pads que tienen que sonar ANTES de la
        //  raya de este paso, y se llama un paso antes. Ver `adelantos`.
        auto firePatternStep = [this, samplesPerStep, &retraso, &encolaArp] (int bank, int stepInPattern, bool anticipo = false) noexcept
        {
            const std::uint64_t mask = patternBank[(size_t) bank][(size_t) stepInPattern].load (std::memory_order_relaxed);
            if (mask == 0) return;

            //  Swing: the odd sixteenths arrive late by a fraction of a step.
            //  The even ones never move - that is what keeps the bar where it
            //  was while the feel changes.
            const int lateBy = retraso (stepInPattern);

            std::uint64_t yaSonaron = 0;
            if (! anticipo)
                for (int i = 0; i < numAdelantosAhora; ++i)
                    if (adelantosAhora[(size_t) i].bank == bank && adelantosAhora[(size_t) i].paso == stepInPattern)
                        yaSonaron |= adelantosAhora[(size_t) i].pads;
            //  Y lo que toco el dedo con REC. Se consume en su raya, y lo que
            //  quede de un paso que no llego -cambio el patron- se tira aqui.
            if (! anticipo)
                for (auto& t : tocados)
                    if (const int clave = t.load (std::memory_order_relaxed); clave >= 0)
                    {
                        if ((clave >> 16) == bank && ((clave >> 6) & 1023) == stepInPattern)
                            yaSonaron |= (std::uint64_t) 1u << (clave & 63);
                        if ((clave >> 16) == bank) t.store (-1, std::memory_order_relaxed);
                    }
            if (anticipo)
            {
                if (numAdelantos >= (int) adelantos.size()) return;
                adelantos[(size_t) numAdelantos++] = { bank, stepInPattern, 0 };
            }

            for (int p = 0; p < kNumPads; ++p)
            {
                if ((mask & ((std::uint64_t) 1u << p)) == 0) continue;
                if ((yaSonaron & ((std::uint64_t) 1u << p)) != 0) continue;

                const int semis = (int) stepNote[(size_t) bank][(size_t) stepInPattern][(size_t) p].load (std::memory_order_relaxed);

                //  Zero means "never set", which is every pattern made before
                //  these existed - so zero reads as full and as a single hit.
                const int rawV = (int) stepVel [(size_t) bank][(size_t) stepInPattern][(size_t) p].load (std::memory_order_relaxed);
                const int rawR = (int) stepRoll[(size_t) bank][(size_t) stepInPattern][(size_t) p].load (std::memory_order_relaxed);
                const float vel  = rawV <= 0 ? 1.0f : juce::jlimit (0.02f, 1.0f, (float) rawV / 127.0f);
                const int   hits = rawR <= 0 ? 1    : juce::jlimit (1, 8, rawR);

                //  LAS NOTAS DE MAS DEL ACORDE, leidas una vez por paso y no
                //  por repeticion: un redoble de ocho golpes sobre un acorde
                //  de ocho notas son sesenta y cuatro disparos, y la cola tiene
                //  512 huecos para los sesenta y cuatro pads. Una sola lectura
                //  atomica de 64 bits, que en arm64 es una instruccion.
                const std::uint64_t acorde = stepChord[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                                 .load (std::memory_order_relaxed);

                //  EL EMPUJON DE ESTE PASO, encima del swing. El swing retrasa la
                //  segunda semicorchea de cada corchea; esto separa a ESTE golpe
                //  de la rejilla, y va sumado. Hacia atras se anota un paso
                //  antes (`anticipo`); solo el primer paso tras PLAY y el arpegio
                //  se quedan en la raya, que antes de ella no hay donde ponerlos.
                const int empuje = (int) ((double) stepNudge[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                              .load (std::memory_order_relaxed)
                                          * samplesPerStep / 100.0);

                //  EL BLOQUEO DEL CORTE, aplicado AQUI y no al disparar: el
                //  filtro se calcula una vez por bloque sobre lo que el pad
                //  acaba de sonar, asi que ponerlo cuando el paso se anota es
                //  lo que hace que el bloque que trae el golpe ya lo lleve.
                //  Ponerlo al consumir la cola lo habria dejado un bloque
                //  tarde - cinco milisegundos y medio a 128 muestras, que en
                //  un barrido rapido se oye como un escalon.
                const int cierre = (int) stepLock[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                       .load (std::memory_order_relaxed);
                const int arp   = (int) padArp[(size_t) p].load (std::memory_order_relaxed);
                const int total = lateBy + empuje;
                if (anticipo)
                {
                    if (total >= 0 || (arp & 7) != kArpNo) continue;
                    adelantos[(size_t) (numAdelantos - 1)].pads |= (std::uint64_t) 1u << p;
                }
                const int raya = anticipo ? juce::jmax (0, (int) samplesPerStep + total) : juce::jmax (0, total);
                if (cierre > 0 && ! anticipo)
                {
                    pasoCutoff[(size_t) p].store (lockToHz (cierre - 1), std::memory_order_relaxed);
                    //  Y LA MASCARA CON EL. Un pad sin filtro no pasa por el
                    //  camino separado, asi que escribir el corte y no encender
                    //  la mascara habria guardado el numero y no filtrado nada.
                    //  Son dos operaciones atomicas: vale para el hilo de audio.
                    refreshFiltMask (p);
                }

                //  EL LARGO DE LA NOTA, en muestras. Ver setStepLen: se guarda
                //  en cuartos de paso, asi que una nota puede durar menos que
                //  la casilla sin tocar la rejilla del patron. Cero es suelta,
                //  que es como suena un pad de percusion y como sonaba todo
                //  hasta ahora. Y si el paso REPITE, el largo es el de cada
                //  golpe y no el del paso: cuatro repeticiones de una nota
                //  larga se pisarian unas a otras.
                const int cuartos = (int) stepLen[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                       .load (std::memory_order_relaxed);
                const int gate = cuartos > 0
                                   ? juce::jmax (32, (int) (samplesPerStep * (double) cuartos
                                                            / (4.0 * (double) juce::jmax (1, hits))))
                                   : kGateAuto;

                //  Y LOS OTROS CUATRO BLOQUEOS, que a diferencia del corte NO
                //  se escriben en el pad: viajan con el disparo hasta
                //  Voice::start. Ver setStepPLock.
                const std::uint32_t plock = stepPLock[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                                .load (std::memory_order_relaxed);

                const int marcas = (int) stepMarcas[(size_t) bank][(size_t) stepInPattern][(size_t) p]
                                       .load (std::memory_order_relaxed);
                const int flam = (marcas & kMarcaFlam) != 0
                                   ? (int) juce::jmin (kFlamMs * 0.001 * systemSampleRate,
                                                       samplesPerStep / (2.0 * (double) hits))
                                   : 0;

                if ((arp & 7) != kArpNo)   // LS5
                {
                    auto& av = arpVivo[(size_t) p];
                    av.modo = juce::jlimit (1, kModosArp - 1, arp & 7);
                    av.div  = ((arp >> 3) & 3) + 1;
                    const int oct = juce::jlimit (1, kArpOctMax, ((arp >> 5) & 3) + 1);
                    int base[kExtraNotes + 1]; int nb = 0;
                    base[nb++] = semis;
                    for (int e = 0; e < kExtraNotes; ++e)
                        if ((acorde & ((std::uint64_t) 1u << (56u + (unsigned) e))) != 0)
                            base[nb++] = (int) (std::int8_t) ((acorde >> ((unsigned) e * 8u)) & 0xFFu);
                    std::sort (base, base + nb);
                    nb = (int) (std::unique (base, base + nb) - base);
                    int sube[(kExtraNotes + 1) * kArpOctMax]; int ns = 0;
                    for (int o = 0; o < oct; ++o)
                        for (int i = 0; i < nb; ++i) sube[ns++] = juce::jlimit (-60, 60, base[i] + 12 * o);
                    av.n = 0;
                    if (av.modo == kArpBaja)
                        for (int i = ns - 1; i >= 0; --i) av.notas[av.n++] = (std::int8_t) sube[i];
                    else
                    {
                        for (int i = 0; i < ns; ++i) av.notas[av.n++] = (std::int8_t) sube[i];
                        if (av.modo == kArpVaiven)
                            for (int i = ns - 2; i >= 1 && av.n < (int) std::size (av.notas); --i)
                                av.notas[av.n++] = (std::int8_t) sube[i];
                    }
                    const double pasos = cuartos > 0 ? (double) cuartos / 4.0 : 1.0;
                    av.quedan  = juce::jlimit (1, 64 * kArpDivMax, (int) std::lround (pasos * av.div));
                    av.pos     = 0;
                    av.vel     = vel;
                    av.plock   = plock;
                    av.gate    = juce::jmax (32, (int) (samplesPerStep / (double) av.div * 0.85));
                    av.semilla = bank * 1009 + stepInPattern * 131 + p * 7;
                    av.desde   = pasosDados;
                    encolaArp (av, p, raya);
                    continue;
                }

                for (int h = 0; h < hits; ++h)
                {
                    if (numPending >= (int) pending.size())
                        { droppedCommands.fetch_add (1, std::memory_order_relaxed); break; }
                    int at = raya + (int) (samplesPerStep * (double) h / (double) hits);
                    if (flam > 0 && h == 0 && numPending + 1 < (int) pending.size())
                    {
                        pending[(size_t) numPending++] = { at, p, semis, vel * 0.5f, true, gate, plock, false,
                                                           anticipo ? cierre : 0 };   // LS3 gracia
                        at += flam;
                    }
                    pending[(size_t) numPending++] = { at, p, semis, vel, true, gate, plock,
                                                       h == 0 && (marcas & kMarcaGlide) != 0,
                                                       anticipo ? cierre : 0 };   // LS6

                    //  El acorde suena en el MISMO instante que su raiz: si se
                    //  repartieran, seria un arpegio, y el arpegio se escribe
                    //  en la rejilla poniendo las notas en pasos distintos.
                    for (int e = 0; e < kExtraNotes; ++e)
                    {
                        if ((acorde & ((std::uint64_t) 1u << (56u + (unsigned) e))) == 0) continue;
                        if (numPending >= (int) pending.size())
                            { droppedCommands.fetch_add (1, std::memory_order_relaxed); break; }
                        const int extra = (int) (std::int8_t) ((acorde >> ((unsigned) e * 8u)) & 0xFFu);
                        //  Sin cortar: el autocorte del pad esta puesto por
                        //  defecto y con el las notas de mas mueren antes
                        //  de sonar. Medido: cuatro notas daban UNA voz viva.
                        pending[(size_t) numPending++] = { at, p, extra, vel, false, gate, plock };
                    }
                }
            }
        };

        auto fireStep = [this, chainLen, &patternIdx, &firePatternStep, &sigueArps]() noexcept
        {
            //  EL CLIC SE REDISPARA AQUI, en el borde de paso y ANTES de la
            //  puerta de la cuenta atras: durante la cuenta el transporte no
            //  avanza y el metronomo tiene que sonar igual - es justo para lo
            //  que existe.
            //
            //  Y con DOS tonos: el primer tiempo del compas mas agudo que los
            //  otros tres. Un metronomo de un solo tono dice que hay pulso y no
            //  dice DONDE estas, que es la mitad para la que se enciende antes
            //  de grabar.
            //  Y EL PULSO SALE DE LA REJILLA GUARDADA, no de un cuatro. Con
            //  el paso en 1/16 un pulso son cuatro pasos; con el paso en 1/48
            //  de pulso son doce, y el metronomo escrito con el 4 sonaba doce
            //  veces por pulso. Es la misma correccion que el compas.
            if (clickOn.load (std::memory_order_relaxed))
            {
                const int pasosCompas = pasosPorCompas();
                const int pasosPulso  = juce::jmax (1, pasosCompas / getPulsosCompas());
                if (clicPaso % pasosPulso == 0)
                {
                    clickHz    = (clicPaso % pasosCompas == 0) ? 1600.0f : 1050.0f;
                    clickPhase = 0.0f;
                    clickEnv   = 0.42f;
                }
            }
            ++clicPaso;

            //  LA CUENTA ATRAS: mientras dura, el clic suena y la cancion NO
            //  avanza. Ni songStep, ni los pasos del patron, ni los clips.
            //
            //  Aqui y no en la cara: un temporizador del hilo de mensajes late
            //  cada 60 ms, asi que la cuenta acabaria hasta 60 ms antes o
            //  despues de donde el clic dijo - en la app cuyo argumento entero
            //  es la latencia, y justo en el instante que decide si la toma
            //  entra a tiempo.
            if (int q = cuentaPasos.load (std::memory_order_relaxed); q > 0)
            {
                cuentaPasos.store (q - 1, std::memory_order_relaxed);
                //  Y al gastar el ultimo, la cancion NO arranca aqui sino en el
                //  borde siguiente: este paso todavia es de la cuenta. Soltar
                //  la espera es lo que deja que el proximo borde caiga por el
                //  camino normal, o sea exactamente en la linea de compas.
                if (q == 1) arranqueEnBorde = false;
                return;
            }

            ++pasosDados;   // LS5
            ++pasosRodados;
            adelantosAhora    = adelantos;
            numAdelantosAhora = numAdelantos;
            numAdelantos      = 0;
            //  Un rebote no anticipa el paso que ya no va a escribir.
            const bool hayDespues = ! offlineMode || pasosRodados < lengthInSteps();

            //  Y LA TOMA EMPIEZA AQUI: en el primer paso que ya no es de la
            //  cuenta, o sea exactamente en la linea de compas. Es un store y
            //  nada mas - `recordBuffer` se reserva en prepareToPlay y nunca
            //  aqui - asi que el hilo de audio sigue sin reservar.
            if (grabarTrasCuenta.exchange (false, std::memory_order_acquire))
            {
                //  El compas que ESTE paso va a estrenar. La rama de cancion lo
                //  calcula igual dos lineas mas abajo, y aqui hace falta antes
                //  porque quien pregunta -la cara, al parar- necesita saber
                //  donde empezo y no donde acabo.
                const int bars  = juce::jlimit (1, kSongBars, songBars.load (std::memory_order_relaxed));
                const int pasosCompas = pasosPorCompas();
                const int total = bars * pasosCompas;
                compasGrabado.store (((songStep + 1) % total) / pasosCompas, std::memory_order_relaxed);
                recordPos.store (0, std::memory_order_relaxed);
                recording.store (true, std::memory_order_release);
            }

            //  Song mode: the timeline drives everything. Several lanes run at
            //  once, so a pattern, a break and a one-shot can all land on the
            //  same bar — which a single queue of banks could never express.
            if (songMode.load (std::memory_order_relaxed))
            {
                const int bars = juce::jlimit (1, kSongBars, songBars.load (std::memory_order_relaxed));
                //  Una sola vez por borde de paso: la cuenta es una division y
                //  un redondeo, y aqui dentro se necesita seis veces.
                const int pasosCompas = pasosPorCompas();
                const int total = bars * pasosCompas;

                //  EL BUCLE DE UN TRAMO. Ver setSongLoop. Se aplica sobre el
                //  paso YA avanzado y no sobre el compas: saltar al principio
                //  del tramo en cuanto el compas se sale dejaria sonar el
                //  primer paso del compas siguiente antes de volver, que es un
                //  golpe de mas en cada vuelta - justo el que se oye.
                const int previo = songStep;
                songStep = (songStep + 1) % total;
                bool pausa = false;
                songStep = aplicaMarcadores (previo, songStep, total, pasosCompas, pausa);
                if (pausa) return;   // LS4 la PAUSA no suena: para justo antes

                const int la = songLoopA.load (std::memory_order_relaxed);
                const int lb = songLoopB.load (std::memory_order_relaxed);
                if (lb > la)
                {
                    const int desde = juce::jmin (la, bars - 1) * pasosCompas;
                    const int hasta = juce::jmin (lb, bars)     * pasosCompas;
                    if (hasta > desde && (songStep < desde || songStep >= hasta))
                    {
                        songStep = desde;
                    }
                }

                const int bar = songStep / pasosCompas;
                songBar.store (bar, std::memory_order_relaxed);
                //  tomas#lista: una toma sin cuenta atras empieza en el compas de su primer paso
                if (recording.load (std::memory_order_relaxed) && compasGrabado.load (std::memory_order_relaxed) < 0)
                    compasGrabado.store (bar, std::memory_order_relaxed);

                //  LA AUTOMATIZACION, EN EL BORDE DE PASO y no por bloque: si
                //  se aplicara al consumir la cola llegaria un bloque tarde -
                //  5.5 ms a 128 muestras- que en un barrido rapido se oye como
                //  un escalon. Es la misma razon por la que el bloqueo de corte
                //  se aplica donde el paso se ANOTA.
                //
                //  Y el paso se publica aqui, que es el unico sitio que lo
                //  sabe: quien graba necesita en QUE paso poner el evento, y
                //  preguntarselo al temporizador de la cara -que late cada
                //  60 ms- lo dejaria hasta medio paso corrido.
                pasoAuto.store (songStep, std::memory_order_relaxed);
                aplicaAutomacion (songStep);

                //  CADA PASO RECORRE LA TABLA DE BLOQUES. Antes el carril
                //  leia su celda al empezar el compas y contaba desde ahi; con
                //  bloques por pasos no hay «cabeza de compas»: un bloque
                //  empieza en el paso que diga, dura los pasos que diga y
                //  arranca por el paso del patron que diga (`offset`). Un
                //  bloque mas largo que su patron da la vuelta dentro del
                //  bloque, que es lo unico que puede significar un bloque de
                //  ocho compases con un patron de cuatro.
                //
                //  Un carril silenciado no dispara, y un bloque silenciado
                //  tampoco; ninguno de los dos «cuenta» nada porque ya no hay
                //  nada que contar - al quitar el silencio el bloque suena por
                //  el paso que toque, que es lo que hace un DAW.
                for (auto& u : ultimoDisparo) u.store (-1, std::memory_order_relaxed);
                //  El cursor es el paso DEL PATRON que suena, el que se edita si suena (secuenciador#2).
                const int editado = editPattern.load (std::memory_order_relaxed);
                int pasoVisto = -1, bancoVisto = -1;
                if (bloques != nullptr)
                {
                    for (int i = 0; i < bloques->n; ++i)
                    {
                        const auto& b = bloques->b[(size_t) i];
                        if (b.mudo || b.lane < 0 || b.lane >= kSongLanes) continue;
                        if (songLaneMute[(size_t) b.lane].load (std::memory_order_relaxed)) continue;
                        const int desde = b.compas * pasosCompas + b.paso;
                        const int off   = songStep - desde;
                        if (off < 0 || off >= b.largo) continue;

                        if (b.bank < 0)
                        {
                            //  Golpe suelto: dispara en su paso y no ocupa
                            //  el carril mas alla de eso.
                            if (off == 0) triggerPad (-b.bank - 1);
                            continue;
                        }
                        if (b.bank >= kNumPatterns) continue;
                        const int len = juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) b.bank].load (std::memory_order_relaxed));
                        const int pasoPatron = (off + b.offset) % len;
                        firePatternStep (b.bank, pasoPatron);
                        ultimoDisparo[(size_t) b.lane].store ((b.bank << 16) | pasoPatron, std::memory_order_relaxed);
                        if (bancoVisto != editado && (b.bank == editado || bancoVisto < 0))
                        { pasoVisto = pasoPatron; bancoVisto = b.bank; }
                    }
                }
                if (bancoVisto >= 0) playingPattern.store (bancoVisto, std::memory_order_relaxed);

                currentStep = songStep % pasosCompas;
                patronSonando = -1;
                sigueArps();

                if (hayDespues && bloques != nullptr)
                {
                    bool parara = false;
                    int  sig = aplicaMarcadores (songStep, (songStep + 1) % total, total, pasosCompas, parara, true);
                    if (lb > la)
                    {
                        const int desde = juce::jmin (la, bars - 1) * pasosCompas;
                        const int hasta = juce::jmin (lb, bars)     * pasosCompas;
                        if (hasta > desde && (sig < desde || sig >= hasta)) sig = desde;
                    }
                    if (! parara)
                        for (int i = 0; i < bloques->n; ++i)
                        {
                            const auto& b = bloques->b[(size_t) i];
                            if (b.mudo || b.bank < 0 || b.bank >= kNumPatterns || b.lane < 0 || b.lane >= kSongLanes) continue;
                            if (songLaneMute[(size_t) b.lane].load (std::memory_order_relaxed)) continue;
                            const int off = sig - (b.compas * pasosCompas + b.paso);
                            if (off < 0 || off >= b.largo) continue;
                            firePatternStep (b.bank, (off + b.offset) % juce::jlimit (kMinPatLen, kMaxPatLen,
                                                          patternLength[(size_t) b.bank].load (std::memory_order_relaxed)), true);
                        }
                }
                playStep.store (pasoVisto >= 0 ? pasoVisto : currentStep, std::memory_order_relaxed);
                return;
            }

            const int prevStep = currentStep;
            const int len = juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) patternIdx].load (std::memory_order_relaxed));
            currentStep = (currentStep + 1) % len;

            //  patron#compas: el patron elegido en marcha entra en la barra siguiente y por
            //  su paso cero, no a mitad del que suena.
            if (chainLen <= 0)
            {
                const int elegido = editPattern.load (std::memory_order_relaxed);
                if (elegido != patternIdx && currentStep % pasosPorCompas() == 0)
                {
                    patternIdx  = elegido;
                    currentStep = 0;
                    playingPattern.store (patternIdx, std::memory_order_relaxed);
                }
            }
            // This bank's pattern (its own length, not always 16) just
            // completed a full loop — advance the chain.
            if (currentStep == 0 && prevStep >= 0 && chainLen > 0)
            {
                chainPos   = (chainPos + 1) % chainLen;
                patternIdx = chainSlots[(size_t) chainPos].load (std::memory_order_relaxed);
                playingPattern.store (patternIdx, std::memory_order_relaxed);
            }

            firePatternStep (patternIdx, currentStep);
            sigueArps();
            if (hayDespues)
            {
                int sig = (currentStep + 1) % juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) patternIdx].load (std::memory_order_relaxed));
                const int elegido = editPattern.load (std::memory_order_relaxed);
                const bool cambia = chainLen <= 0 && elegido != patternIdx && sig % pasosPorCompas() == 0;
                if (cambia) sig = 0;
                firePatternStep (cambia ? elegido : sig == 0 && chainLen > 0
                                     ? chainSlots[(size_t) ((chainPos + 1) % chainLen)].load (std::memory_order_relaxed)
                                     : patternIdx,
                                 sig, true);
            }
            patronSonando = patternIdx;
            playStep.store (currentStep, std::memory_order_relaxed);
        };

        //  EL PRIMER PASO, EN EL ARRANQUE DEL TRANSPORTE - salvo si hay cuenta
        //  atras, que entonces la cancion empieza en la linea de compas.
        //
        //  Esta linea corre una vez por BLOQUE mientras no haya sonado el
        //  primer paso, no una vez por paso: sin la guarda, la cuenta atras se
        //  gastaba a razon de un paso por bloque -medido: los dieciseis en
        //  8192 muestras, 0.17 s- y el metronomo zumbaba en vez de marcar.
        if (currentStep < 0 && ! arranqueEnBorde)
            fireStep();   // first step exactly at transport start

        //  Anything already due speaks before a sample is rendered.
        //
        //  Y SALE EN EL ORDEN EN QUE ENTRO, que no es un detalle de estilo:
        //  ESTA COLA ESTA ORDENADA EN EL TIEMPO Y REORDENARLA ROMPE LOS
        //  ACORDES.
        //
        //  firePatternStep encola la raiz y detras sus tres notas de mas, y las
        //  extras van con `corta = false` a proposito - el autocorte del pad
        //  esta puesto por defecto y con el mueren antes de sonar. Eso solo se
        //  sostiene si la raiz sale PRIMERA.
        //
        //  Esto sacaba el hueco cambiandolo por el ULTIMO elemento
        //  -pending[i] = pending[--numPending]-, que es lo barato y reordena.
        //  Con un pad solo en el paso la raiz seguia saliendo primera y no se
        //  notaba, que es exactamente el caso que medía el banco. Con otro pad
        //  de indice menor en el mismo paso -un acorde encima de un bombo, o
        //  sea lo normal- la traza era:
        //
        //      cola  [bombo, raiz, e0, e1, e2]   (los cinco con countdown 0)
        //       i=0  sale bombo  -> pending[0] = e2   [e2, raiz, e0, e1]
        //       i=0  sale e2     -> suena una extra ANTES que la raiz
        //       i=0  sale e1, luego e0
        //       i=0  sale la RAIZ -> corta = true -> se lleva las tres
        //
        //  Las notas de mas arrancaban y morian 1.5 ms despues, que es el
        //  fundido de steal(): el acorde sonaba a UNA nota, y solo cuando tenia
        //  compania. Medido: pad 0 mas un acorde de cuatro en el pad 1 daban
        //  2 voces donde tienen que salir 5.
        //
        //  Se compacta en su sitio: el indice de escritura nunca adelanta al de
        //  lectura, asi que no hay copia ni reserva - noventa y seis huecos como
        //  mucho, y vale para el hilo de audio.
        auto fireDueHits = [this]() noexcept
        {
            int w = 0;
            for (int i = 0; i < numPending; ++i)
            {
                if (pending[(size_t) i].countdown <= 0)
                {
                    const auto h = pending[(size_t) i];
                    if (h.cierre > 0)   // el corte de un golpe adelantado, al sonar y no un paso antes
                    {
                        pasoCutoff[(size_t) h.pad].store (lockToHz (h.cierre - 1), std::memory_order_relaxed);
                        refreshFiltMask (h.pad);
                    }
                    triggerPad (h.pad, h.semis, h.vel, -1.0f, h.corta, h.gate, h.plock, h.glide);
                }
                else
                    pending[(size_t) w++] = pending[(size_t) i];
            }
            numPending = w;
        };

        auto nextHitIn = [this]() noexcept
        {
            int best = std::numeric_limits<int>::max();
            for (int i = 0; i < numPending; ++i)
                best = juce::jmin (best, pending[(size_t) i].countdown);
            return best;
        };

        if (stepAccum >= samplesPerStep - 1.0e-9)   // el borde que cayo al final del bloque anterior (producto#3)
        {
            stepAccum -= samplesPerStep;
            fireStep();
        }
        fireDueHits();

        int offset    = startSample;
        int remaining = numSamples;
        while (remaining > 0)
        {
            //  Stop at whichever comes first: the next step boundary, or the
            //  next hit inside the step this one already queued.
            const double toBoundary = samplesPerStep - stepAccum;
            int seg = juce::jlimit (1, remaining, (int) std::ceil (toBoundary));
            seg = juce::jlimit (1, seg, nextHitIn());

            renderVoices (mz, offset, seg);

            //  Y LOS CLIPS DE LA LINEA DE TIEMPO, en el MISMO segmento.
            //
            //  Aqui dentro y no una vez por bloque: el bucle ya parte en los
            //  bordes de paso y ahi es donde `songStep` salta -al dar la vuelta
            //  o al entrar en el tramo en bucle-, asi que una posicion por
            //  bloque se comeria el salto y el clip sonaria corrido.
            //
            //  `songStep` vale -1 hasta que suena el primer paso, que es el
            //  mismo instante en que empieza el compas 0: un clip puesto ahi
            //  arranca con el patron y no antes.
            if (songMode.load (std::memory_order_relaxed) && songStep >= 0)
                renderClips (out, offset, seg,
                             (double) songStep * samplesPerStep + stepAccum,
                             samplesPerStep * (double) pasosPorCompas());

            //  Y EL METRONOMO, en el mismo segmento y por la misma razon: se
            //  redispara en el borde de paso, asi que pintarlo una vez por
            //  bloque lo dejaria hasta un bloque tarde - 2.7 ms a 128 muestras,
            //  que es exactamente lo que un clic existe para no tener.
            renderClick (out, offset, seg);

            stepAccum += seg;
            offset    += seg;
            remaining -= seg;

            for (int i = 0; i < numPending; ++i)
                pending[(size_t) i].countdown -= seg;

            if (remaining > 0 && stepAccum >= samplesPerStep - 1.0e-9)   // en la raya del bloque espera al siguiente (producto#3)
            {
                stepAccum -= samplesPerStep;
                fireStep();   // voices started here render from the next segment on
            }

            fireDueHits();
        }
        stepPhase.store (juce::jmin (0.99999f, (float) (stepAccum / samplesPerStep)), std::memory_order_relaxed);   // secuenciador#fase: el borde aplazado no publica 1.0
    }
}

void AudioEngine::faseBuses (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    const int busChans = mz.busChans;
    auto& busFed = mz.busFed;
    // 5b. The six effect buses: FLT, HPF, DRV, DLY, BIT, REV - the order of
    //     the fxDefs table, which is the one the face shows.
    //     Each one runs on its own input, made upstream out of the pads that
    //     were sent to it, and returns into the master at full level. The
    //     wet/dry balance that used to live here now lives in the send, which
    //     is what lets a single pad be soaked in delay while the rest stay
    //     dry - impossible while the effects were inserts across everything.
    //
    //     A bus runs while it is being fed AND for as long as it keeps making
    //     sound after the feed stops. That is the whole point of a send: shut
    //     it and the delay repeats already inside the line still come out and
    //     die away on their own, instead of being cut off mid-tail. When a
    //     bus finally falls silent it is left alone entirely, so effects
    //     nobody is using cost nothing.
    {
        const int chans = busChans;

        //  cpu#vela: lo que despierta a un canal. Lo compartido se compara, que asi
        //  no hay que acordarse de avisar en cada sitio que mueve el tempo.
        {
            const int cal = calidad.load (std::memory_order_relaxed);
            const double negra = negrasPorMuestraInv();
            const bool todos = numSamples != velaBloque || cal != velaCalidad || ! juce::exactlyEqual (negra, velaNegra);
            velaBloque = numSamples; velaCalidad = cal; velaNegra = negra;
            for (int c = 0; c < kNumCanales; ++c)
                if (canalTocado[(size_t) c].exchange (false, std::memory_order_acquire) || todos)
                    canalVela[(size_t) c] = (int) (kVelaSeg * systemSampleRate);
        }

        // Block-rate smoothing coefficient for a ~20 ms time constant.
        const float kBlock = 1.0f - std::exp ((float) -numSamples / (0.020f * (float) systemSampleRate));
        //  Y el de ~20 ms POR MUESTRA, para el tiempo de DLY y PNG. Uno y no
        //  treinta y dos: ahora esas etapas corren en el bucle de canales.
        const float kSamp  = 1.0f - std::exp (-1.0f / (0.020f * (float) systemSampleRate));
        const float nyq    = (float) (systemSampleRate * 0.45);

        //  EL CANAL QUE LA ETAPA ESTA PROCESANDO. Las tres funciones de abajo
        //  siguen recibiendo un TIPO -que es lo que las once etapas escriben-
        //  y resuelven el bus con `busDe`. Asi el bucle de canal de mas abajo
        //  mueve una variable y no reescribe once etapas, y con el canal en
        //  cero -que es donde nace- el motor lee exactamente los mismos
        //  buffers que leia: la fila de control del banco sale bit a bit.
        int canalEtapa = 0;

        //  EL SECO DEL PRIMER ESLABON, que es lo que los pads acaban de meterle.
        //
        //  Cada eslabon mezcla su salida contra LO QUE LE ENTRO, y al primero le
        //  entra la suma de los pads de su canal. Se copia aqui, con las voces ya
        //  renderizadas y antes de que ninguna etapa toque nada: hacerlo dentro
        //  de una etapa seria copiar lo que esa etapa ya escribio.
        for (int c = 0; c < kNumCanales; ++c)
        {
            const int pf = sigCadena (c, -1);   // cpu#cadena
            if (pf < 0) continue;
            const auto& src = fxBus[(size_t) busDe (c, pf)];
            auto& dst = secoDeCanal[(size_t) c];
            for (int ch = 0; ch < chans; ++ch)
                dst.copyFrom (ch, startSample, src, ch, startSample, numSamples);
        }

        //  EL RELOJ AVANZA UNA VEZ POR BLOQUE, y aqui y no dentro de una etapa:
        //  las cuatro de modulacion leen la MISMA marca de tiempo, que es lo que
        //  hace que un coro a 0.25 Hz y otro a 4 Hz sean dos funciones del mismo
        //  reloj y no dos osciladores que empezaron juntos. Avanzarlo por etapa
        //  las separaria un bloque, que es el fallo en pequeño.
        relojSeg  += (double) numSamples / juce::jmax (8000.0, systemSampleRate);
        relojPaso += (double) numSamples / juce::jmax (1.0, negrasPorMuestraInv());

        auto busIdx = [&canalEtapa] (int f) noexcept { return (size_t) busDe (canalEtapa, f); };

        //  EL PARAMETRO DEL CANAL QUE SE ESTA PROCESANDO. Las etapas no
        //  indexan `fxP`: preguntan aqui y `fxParamDe` decide si el canal
        //  cuenta -un inserto si, un envio no-. Escrita en cada lectura, esa
        //  condicion serian cincuenta copias de la misma regla.
        auto P = [this, &canalEtapa] (int f, int par) noexcept
        { return fxParamDe (canalEtapa, f, par).load (std::memory_order_relaxed); };

        //  modulacion#: el TIPO de CHO, FLA y PHA, leido como CUANTO color
        //  -0 o 1-, y el coeficiente de un polo. Las dos aqui por lo mismo que
        //  `P`: son la misma cuenta en las tres etapas.
        auto tipoMod = [] (float v) noexcept
        {
            return std::isfinite (v) && (int) std::lround (v) == kModAnalogico ? 1.0f : 0.0f;
        };
        auto polo1 = [this] (float hz) noexcept
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz
                                      / (float) juce::jmax (8000.0, systemSampleRate));
        };

        //  LO QUE ENTRA AL BUS MIRADO, Y AQUI Y NO ANTES DE LAS ETAPAS.
        //
        //  Se leia UNA vez, antes de que ninguna etapa tocara nada, con este
        //  argumento: «en este punto los once buses llevan exactamente lo que
        //  los pads les mandaron, asi que una sola linea vale para los once».
        //  Con una CADENA deja de ser verdad: a un eslabon no le entra lo que
        //  los pads mandaron, le entra lo que le paso el anterior — y a DLY y
        //  REV, que ahora se alimentan del final de la tira, en ese punto no les
        //  ha entrado nada todavia.
        //
        //  Lo canto `Tests/rack.py`: «6 de 22 capas vivas no se mueven con
        //  señal», y los seis eran DLY, REV, CMP, GTE, DSS y LIM. La capa no
        //  estaba rota: estaba leyendo un bus vacio porque se leia demasiado
        //  pronto. Ahora se lee cuando la etapa PIDE su bloque, que es
        //  literalmente el instante en que «lo que entra» existe.
        //  Si el bus MIRADO ha llegado a correr este bloque. Lo levanta `pre`,
        //  que es lo unico que se llama con el bus vivo Y siendo el mirado.
        bool miradoVivo = false;
        //  Y SI EL BUS MIRADO NO SACA NADA ESTE BLOQUE, hay que escribirlo.
        //  Ver el vaciado al final de esta seccion.
        bool miradoSalida = false;

        auto pre = [&] (int f) noexcept
        {
            if (f != mirado.load (std::memory_order_relaxed)) return;
            //  UNA SOLA VEZ POR BLOQUE. `live` se llama mas de una vez para el
            //  mismo tipo -la familia de caracter resuelve sus seis de golpe y
            //  el tremolo pregunta dos veces-, y una segunda foto tomada despues
            //  de que la etapa haya escrito ya no es «lo que entra»: es lo que
            //  sale, y entonces el visor compara una cosa consigo misma.
            if (miradoVivo) return;
            miradoVivo = true;
            const auto& bus = fxBus[busIdx (f)];
            const float* l = bus.getReadPointer (0, startSample);
            const float* r = chans > 1 ? bus.getReadPointer (1, startSample) : l;
            const int wi = mirWrite.load (std::memory_order_relaxed);
            for (int i = 0; i < numSamples; ++i)
                mirPre[(size_t) ((wi + i) & (kFxScope - 1))] = 0.5f * (l[i] + r[i]);
        };

        //  calidad#: EL CARRIL DE LAS SATURACIONES, Y POR QUE CAMBIA EN SILENCIO.
        //
        //  El peldano BAJO evalua las curvas a 1x. Los dos caminos no retrasan
        //  lo mismo -el de 2x, cinco muestras y media; el directo, seis- asi
        //  que cambiar de carril con señal dentro mueve la fase media muestra y
        //  eso, en una saturacion, es un chasquido pequeno pero real. Se cambia
        //  cuando el bus de ese efecto esta CALLADO, que en un patron pasa
        //  entre golpe y golpe; mientras suena, la peticion espera. Un peldano
        //  que tarda dos golpes en aplicarse es exactamente igual de util y no
        //  se oye llegar.
        auto carril1x = [&] (int f, bool& usa, bool recien = false) noexcept
        {
            //  Y SOLO DONDE EL SOBREMUESTREO NO ESTA PAGANDO NADA, que es lo
            //  que dijo la medida y no el plan. Con los cinco a 1x, la sonda de
            //  pliegue del banco canto: DRV pasa de -89.5 a **-38.3 dB** -por
            //  encima del tope de -60 que el propio banco exige, o sea rojo-,
            //  PRE de -119.7 a -106.5 y CIN de -118.6 a -100.9. FLD y CLP, en
            //  cambio, miden LO MISMO a 1x que a 2x (-119.7 dB en 4646 Hz):
            //  sus curvas son triangulo y rodilla, no un tanh, y a 1x no
            //  ensucian mas. Asi que el peldano bajo les quita el 2x a esas dos
            //  -gratis- y a las otras tres no se lo quita: un bajon de calidad
            //  que mete alias audible no es un peldano, es otra app.
            const bool quiere = calidad.load (std::memory_order_relaxed) >= 2
                                  && (f == kFxFld || f == kFxClp);
            //  Y AL ENCENDERSE, SIN ESPERAR: el estado acaba de vaciarse, asi
            //  que no hay fase que mover ni nada que chasquear. Sin esto, un
            //  efecto que no para de sonar nunca llegaba a cambiar de carril.
            if (recien) { usa = quiere; return usa; }
            if (usa != quiere)
            {
                const auto& bus = fxBus[busIdx (f)];
                float pk = 0.0f;
                for (int ch = 0; ch < chans; ++ch)
                    pk = juce::jmax (pk, bus.getMagnitude (ch, startSample, numSamples));
                if (pk < 1.0e-5f) usa = quiere;
            }
            return usa;
        };

        auto live = [&] (int f) noexcept
        {
            const auto b = busIdx (f);
            const bool vivo = busFed[b] || busRinging[b];
            //  Y AQUI SE FOTOGRAFIA LO QUE ENTRA, porque `live` es lo unico que
            //  TODA etapa llama antes de escribir una muestra. Ver `pre`.
            if (vivo) pre (f);
            return vivo;
        };



        //  Return the bus to the master and decide whether it is still alive.
        //  The threshold is far below anything audible; it exists so a reverb
        //  tail is not processed forever after it has decayed to nothing.
        //  efectos#mezcla: la mezcla de la ranura se desliza ~20 ms; a saltos cada bloque era un chasquido al encender o mover el MIX.
        auto rampaMix = [&] (int f, float objetivo) noexcept
        {
            float& sm = ins[(size_t) juce::jlimit (0, kNumCanales - 1, canalEtapa)].mixSm[f];
            const float m0 = sm < 0.0f ? objetivo : sm;
            float m1 = m0 + kBlock * (objetivo - m0);
            if (std::abs (m1 - objetivo) < 1.0e-4f) m1 = objetivo;
            sm = m1;
            return std::pair<float, float> { m0, m1 };
        };

        //  efectos#retorno: todo lo que un canal devuelve al master pasa por aqui, y si el canal manda a un retorno se apunta tambien en su salida.
        auto alMaster = [&] (const juce::AudioBuffer<float>& src, float g0, float g1) noexcept
        {
            const int c = juce::jlimit (0, kNumCanales - 1, canalEtapa);
            for (int ch = 0; ch < chans; ++ch)
                out.addFromWithRamp (ch, startSample, src.getReadPointer (ch, startSample), numSamples, g0, g1);
            if (enviaCanal[(size_t) c])
                for (int ch = 0; ch < chans; ++ch)
                    salidaDeCanal[(size_t) c].addFromWithRamp (ch, startSample, src.getReadPointer (ch, startSample), numSamples, g0, g1);
        };

        auto returnBus = [&] (int f) noexcept
        {
            auto& bus = fxBus[busIdx (f)];

            //  LOS DOS CORTES DE SALIDA (p6 GRAVES, p7 AGUDOS), antes del visor
            //  y de la mezcla: lo que se ve y lo que se oye es ya lo cortado.
            //  En su tope no corren -un proyecto viejo sale bit a bit igual- y
            //  el estado se vacia, para que al volver no salga lo que se quedo
            //  guardado: la misma figura que `drvLp`. Dos polos (Butterworth,
            //  `cruceEn`) y no uno: a 6 dB por octava quitarle los graves a una
            //  reverb no se los quita.
            if (f != kFxEq && f != kFxGeq)   // analogico#: el grafico no lleva cortes
            {
                Inserto& Ic = ins[(size_t) juce::jlimit (0, kNumCanales - 1, canalEtapa)];
                const float nyqC = 0.45f * (float) systemSampleRate;
                const float gr = P (f, kParGraves), ag = P (f, kParAgudos);
                const bool conGrave = std::isfinite (gr) && gr > kGravesOff;
                const bool conAgudo = std::isfinite (ag) && ag < juce::jmin (kAgudosOff, nyqC);
                //  efectos#corte: el corte entra y sale fundido en 10 ms; encendido o apagado de golpe chasqueaba al cambiar de preset.
                if (conGrave) Ic.retGrHz[f] = gr;
                if (conAgudo) Ic.retAgHz[f] = ag;
                const bool correG = conGrave || Ic.retGrMix[f] > 0.0f, correA = conAgudo || Ic.retAgMix[f] > 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    if (! correG) Ic.retGrave[f][ch] = {};
                    if (! correA) Ic.retAgudo[f][ch] = {};
                }
                if (correG || correA)
                {
                    const auto cg = Dinamica::cruceEn (juce::jlimit (kGravesOff, nyqC, Ic.retGrHz[f]), systemSampleRate);
                    const auto ca = Dinamica::cruceEn (juce::jlimit (kGravesOff, nyqC, Ic.retAgHz[f]), systemSampleRate);
                    const float paso = 1.0f / (0.010f * (float) systemSampleRate);
                    const float objG = conGrave ? 1.0f : 0.0f, objA = conAgudo ? 1.0f : 0.0f;
                    const float g0 = Ic.retGrMix[f], a0 = Ic.retAgMix[f];
                    float g = g0, a = a0;
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* w = bus.getWritePointer (ch, startSample);
                        g = g0; a = a0;
                        for (int i = 0; i < numSamples; ++i)
                        {
                            g = objG > g ? juce::jmin (objG, g + paso) : juce::jmax (objG, g - paso);
                            a = objA > a ? juce::jmin (objA, a + paso) : juce::jmax (objA, a - paso);
                            float x = w[i], lp = 0.0f, hp = 0.0f, bp = 0.0f;
                            if (correG)
                            {
                                Dinamica::svf (x, Ic.retGrave[f][ch], cg.a1, cg.a2, cg.a3, cg.k, lp, hp, bp);
                                x += g * (hp - x);
                            }
                            if (correA)
                            {
                                Dinamica::svf (x, Ic.retAgudo[f][ch], ca.a1, ca.a2, ca.a3, ca.k, lp, hp, bp);
                                x += a * (lp - x);
                            }
                            w[i] = std::isfinite (x) ? x : 0.0f;
                        }
                    }
                    Ic.retGrMix[f] = g;
                    Ic.retAgMix[f] = a;
                }
            }

            //  LO QUE SALE DEL BUS MIRADO, y AQUI porque es el unico sitio por
            //  el que pasan los once. Escrito en cada etapa serian once copias
            //  de la misma regla, y la que se quedara vieja seria un visor que
            //  dibuja la señal de otro efecto.
            //
            //  Con el MISMO indice de escritura que la entrada: dos indices son
            //  dos relojes, y lo que se dibuja delante saldria corrido respecto
            //  a lo de detras justo donde se comparan.
            if (f == mirado.load (std::memory_order_relaxed))
            {
                const float* l = bus.getReadPointer (0, startSample);
                const float* r = chans > 1 ? bus.getReadPointer (1, startSample) : l;
                const int wi = mirWrite.load (std::memory_order_relaxed);
                float pico = 0.0f;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float m = 0.5f * (l[i] + r[i]);
                    mirPost[(size_t) ((wi + i) & (kFxScope - 1))] = m;
                    pico = juce::jmax (pico, std::abs (m));
                }
                miradoSalida = true;
                mirWrite.store ((wi + numSamples) & (kFxScope - 1), std::memory_order_release);

                //  Vivo mientras haya señal, y a la baja: un booleano se
                //  apagaria en el primer bloque de silencio entre dos golpes y
                //  el dibujo parpadearia. Cien bloques a 128 muestras son
                //  0.27 s, o sea lo que dura un hueco entre semicorcheas.
                const int h = mirHot.load (std::memory_order_relaxed);
                mirHot.store (pico > 1.0e-5f ? 100 : juce::jmax (0, h - 1),
                              std::memory_order_relaxed);
            }

            //  ============================================================
            //  Y AQUI ES DONDE LA CADENA ES UNA CADENA
            //  ============================================================
            //
            //  Esta linea hacia UN `out.addFrom` y ya esta: cada etapa volvia al
            //  master por su cuenta, o sea que seis ranuras eran seis caminos en
            //  PARALELO y no una cadena. EQ en la 1 y CMP en la 2, los dos al
            //  100 %, daban `EQ(pad) + CMP(pad)` en vez de `CMP(EQ(pad))`.
            //
            //  Ahora un tipo DE CANAL no vuelve: se mezcla con su seco segun el
            //  MIX de su ranura y se lo pasa al siguiente eslabon. Solo el
            //  ULTIMO de la cadena vuelve al master.
            //  ============================================================
            //  LOS CUATRO QUE SE PORTAN COMO UN ENVIO. Ver `fxEsEnvio`.
            //  ============================================================
            //
            //  El bus trae SOLO lo humedo -las cuatro etapas escriben la cola y
            //  no el directo-, sacado de lo que salio de los insertos. Vuelve
            //  al master YA, escalado por la mezcla de la ranura y el envio del
            //  canal, que es exactamente lo que la mesa hacia con su copia:
            //  `env x humedo(x)` es `humedo(env x x)` porque los cuatro son
            //  lineales. Y el seco NO se toca: el siguiente de los cuatro recibe
            //  el mismo `x` -en paralelo, como dos envios del mismo punto- y el
            //  ultimo lo devuelve una vez.
            //
            //  Solo si le ENTRO algo este bloque: una sala que solo suena por
            //  su cola no tiene seco que devolver, y el `secoDeCanal` de un
            //  canal callado es lo que quedo del bloque anterior.
            if (fxEsEnvio[f])
            {
                const int c = juce::jlimit (0, kNumCanales - 1, canalEtapa);
                const float mix = juce::jlimit (0.0f, 1.0f, P (f, 2))
                                    * juce::jlimit (0.0f, 1.0f,
                                        canalSend[(size_t) c][(size_t) f].load (std::memory_order_relaxed));
                busRinging[busIdx (f)] = (bus.getMagnitude (startSample, numSamples) > 1.0e-5f);
                const auto [m0, m1] = rampaMix (f, mix);
                if (m0 > 0.0f || m1 > 0.0f)
                    alMaster (bus, m0, m1);
                if (! busFed[busIdx (f)]) return;

                auto& sec = secoDeCanal[(size_t) c];
                const int sig = sigCadena (c, f);   // cpu#cadena
                if (sig >= 0)
                {
                    auto& dst = fxBus[(size_t) busDe (c, sig)];
                    for (int ch = 0; ch < chans; ++ch)
                        dst.copyFrom (ch, startSample, sec, ch, startSample, numSamples);
                    busFed[(size_t) busDe (c, sig)] = true;
                }
                else
                {
                    alMaster (sec, 1.0f, 1.0f);
                }
                return;
            }

            if (fxPorCanal[f])
            {
                //  EL MIX DE LA RANURA, alrededor de la etapa. Antes se aplicaba
                //  mandando una fraccion del pad al bus y restandosela al seco;
                //  eso es correcto con un efecto y falso con dos, porque el
                //  segundo recibia el pad y no la salida del primero.
                //  Y EL FADER DE LA RANURA SIGUE SIENDO UN FADER. `canalSend`
                //  era «cuanto manda este canal a este bus» y en una cadena
                //  podria haberse quedado en un interruptor —presente o no—,
                //  que es lo que la primera version hacia: el fader del RACK
                //  dejaba de mover nada y solo contaba el MIX. Un mando que no
                //  hace nada no es informacion, es ruido. Va DENTRO de la
                //  mezcla del eslabon, o sea «cuanto de este eslabon».
                //  Y LA MEZCLA SE HACE SIEMPRE, con cadena y sin ella.
                //
                //  Aqui hubo una guarda que se saltaba la mezcla cuando el canal
                //  tenia un solo eslabon, con el argumento de que `secoDeCanal`
                //  se quedaba rancio. NO se queda: se siembra arriba para TODO
                //  canal que tenga un primer eslabon, tenga uno o seis. Y
                //  saltarsela costaba lo que el banco canto —«FLA peine 12.62 dB»
                //  y «PHA muescas 0.00 dB»—: un eslabon suelto que SUMA se
                //  quedaba sin su seco, porque el reparto ya se lo habia quitado
                //  al camino directo (`dry *= 1 - g`) y nadie se lo devolvia. Un
                //  flanger sin seco con el que interferir no tiene peine, y un
                //  phaser sin el no tiene muescas.
                const float mix = juce::jlimit (0.0f, 1.0f, P (f, 2))
                                    * juce::jlimit (0.0f, 1.0f,
                                        canalSend[(size_t) juce::jlimit (0, kNumCanales - 1, canalEtapa)]
                                          [(size_t) f].load (std::memory_order_relaxed));
                auto& sec = secoDeCanal[(size_t) juce::jlimit (0, kNumCanales - 1, canalEtapa)];

                //  Y AQUI `fxSustituye` HACE EXACTAMENTE SU TRABAJO, que es para
                //  lo que se separo de `fxPorCanal`:
                //
                //    · un INSERTO se FUNDE con su seco —`mix x humedo +
                //      (1 - mix) x seco`— porque su resultado ES la señal.
                //    · uno que SUMA se AÑADE —`seco + mix x humedo`— porque su
                //      resultado es material nuevo encima del original.
                //
                //  La primera version fundia los dos y lo canto el banco en el
                //  acto: PHA con «muescas 0.00 dB» y FLA con el peine de 13.95 a
                //  12.62. Las muescas de un phaser y el peine de un flanger SALEN
                //  de sumar la copia procesada con la seca; fundidas a mezcla uno
                //  no queda seco con el que interferir y lo que sale es un
                //  allpass puro, que no suena a nada. Estaba escrito tres parrafos
                //  mas arriba, en `fxSustituye`, desde antes de esta tanda.
                const auto [m0, m1] = rampaMix (f, mix);
                const float dm = (m1 - m0) / (float) juce::jmax (1, numSamples);
                if (fxSustituye[f])
                {
                    if (m0 < 0.9995f || m1 < 0.9995f)
                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = bus.getWritePointer (ch, startSample);
                            const float* d = sec.getReadPointer (ch, startSample);
                            for (int i = 0; i < numSamples; ++i)
                            {
                                const float g = m0 + dm * (float) (i + 1);
                                w[i] = g * w[i] + (1.0f - g) * d[i];
                            }
                        }
                }
                else
                {
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* w = bus.getWritePointer (ch, startSample);
                        const float* d = sec.getReadPointer (ch, startSample);
                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float g = m0 + dm * (float) (i + 1);
                            w[i] = (d[i] + g * w[i]) * nivelSuma (f, g);
                        }
                    }
                }

                const int sig = sigCadena (canalEtapa, f);   // cpu#cadena
                if (sig >= 0)
                {
                    //  Al siguiente, y su seco es LO QUE LE ENTRA: cada eslabon
                    //  mezcla contra lo que recibio, no contra lo que el pad
                    //  tenia. Es la diferencia entre una cadena y seis copias.
                    auto& dst = fxBus[(size_t) busDe (canalEtapa, sig)];
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        dst.copyFrom (ch, startSample, bus, ch, startSample, numSamples);
                        sec.copyFrom (ch, startSample, bus, ch, startSample, numSamples);
                    }
                    busFed[(size_t) busDe (canalEtapa, sig)] = true;
                    busRinging[busIdx (f)] = (bus.getMagnitude (startSample, numSamples) > 1.0e-5f);
                    return;
                }

                //  Aqui el ultimo eslabon derivaba su copia a los buses de la
                //  mesa. Ya no hay mesa aparte: DLY, REV, AMB y PNG son los
                //  ultimos eslabones de la tira y la toman ellos -ver la rama
                //  de arriba-.
            }

            alMaster (bus, 1.0f, 1.0f);
            busRinging[busIdx (f)] = (bus.getMagnitude (startSample, numSamples) > 1.0e-5f);
        };

        //  LO QUE ENTRA AL BUS MIRADO, antes de que ninguna etapa lo toque.
        //
        //  Y aqui y no dentro de cada etapa por lo mismo que la salida: en
        //  este punto los once buses llevan exactamente lo que los pads les
        //  mandaron, asi que una sola linea vale para los once.
        //
        //  MONO -la media de los dos canales- porque nada de lo que se dibuja
        //  aqui habla de la imagen estereo, y dos anillos por lado serian el
        //  doble de memoria y el doble de analisis para pintar lo mismo.


        //  === LOS DIECISEIS CANALES. ===================================
        //
        //  Un inserto es de UN canal, asi que su etapa corre dieciseis veces:
        //  el bucle mueve `canalEtapa`, `busIdx` resuelve el bus con `busDe` y
        //  `P` el parametro con `fxParamDe`. Ninguna de las once etapas sabe
        //  que existe un canal.
        //
        //  Y LOS QUINCE VACIOS NO CUESTAN NADA: `live` es falso en cuanto
        //  nadie les manda -no hay `busFed` ni `busRinging`- asi que el cuerpo
        //  no se ejecuta y la secuencia de `out.addFrom` es identica muestra a
        //  muestra a la de antes. Esa es la fila de control del banco.
        //  efectos#rutas: con algun envio, una pasada por nivel; en cada una corren los canales de ese nivel con lo que les mandaron los de antes ya sumado.
        for (int pasada = 0; pasada < (hayEnvios ? profMax + 1 : 1); ++pasada)
        {
        if (pasada > 0)
            for (int R = 0; R < kNumCanales; ++R)
            {
                if (profCanal[(size_t) R] != pasada) continue;
                for (int ch = 0; ch < chans; ++ch) entradaRet.clear (ch, startSample, numSamples);
                bool algo = false;
                for (int i = 0; i < numRutas; ++i)
                {
                    const auto& ru = rutas[(size_t) i];
                    if (ru.hacia != R || profCanal[(size_t) ru.desde] >= pasada) continue;
                    if (ru.g0 <= 0.0f && ru.g1 <= 0.0f) continue;
                    algo = true;
                    for (int ch = 0; ch < chans; ++ch)
                        entradaRet.addFromWithRamp (ch, startSample, salidaDeCanal[(size_t) ru.desde].getReadPointer (ch, startSample), numSamples, ru.g0, ru.g1);
                }
                //  El fader y el mute del retorno; el solo de otro canal no lo calla, que es donde suena su sala.
                const float objR = canalMute[(size_t) R].load (std::memory_order_relaxed) ? 0.0f
                                 : canalGain[(size_t) R].load (std::memory_order_relaxed);
                if (! retVivo[(size_t) R]) smRetCan[(size_t) R] = objR;   // efectos#retorno: si no le entraba nada no hay rampa que oir
                retVivo[(size_t) R] = algo;
                if (! algo) continue;
                const float r0 = smRetCan[(size_t) R];
                float r1 = r0 + kBlock * (objR - r0);
                if (std::abs (r1 - objR) < 1.0e-4f) r1 = objR;
                smRetCan[(size_t) R] = r1;
                for (int ch = 0; ch < chans; ++ch) entradaRet.applyGainRamp (ch, startSample, numSamples, r0, r1);
                if (mz.miraMesa)
                {
                    float pk = 0.0f;
                    for (int ch = 0; ch < chans; ++ch) pk = juce::jmax (pk, entradaRet.getMagnitude (ch, startSample, numSamples));
                    if (pk > envioPico[(size_t) R].load (std::memory_order_relaxed)) envioPico[(size_t) R].store (pk, std::memory_order_relaxed);
                }
                const int pf = sigCadena (R, -1);   // cpu#cadena
                if (pf < 0)
                {
                    for (int ch = 0; ch < chans; ++ch) out.addFrom (ch, startSample, entradaRet, ch, startSample, numSamples);
                    if (enviaCanal[(size_t) R])   // efectos#rutas: un retorno sin efectos que manda a otro le pasa lo que le llega
                        for (int ch = 0; ch < chans; ++ch) salidaDeCanal[(size_t) R].addFrom (ch, startSample, entradaRet, ch, startSample, numSamples);
                    continue;
                }
                const size_t b = (size_t) busDe (R, pf);
                for (int ch = 0; ch < chans; ++ch)
                {
                    if (busFed[b]) fxBus[b].addFrom (ch, startSample, entradaRet, ch, startSample, numSamples);
                    else           fxBus[b].copyFrom (ch, startSample, entradaRet, ch, startSample, numSamples);
                    secoDeCanal[(size_t) R].copyFrom (ch, startSample, fxBus[b], ch, startSample, numSamples);
                }
                busFed[b] = true;
                mz.canalFed |= 1u << (unsigned) R;
            }
        //  cpu#vela: quien corre en esta pasada. Ver `kVelaSeg`.
        std::uint32_t despiertos = mz.canalFed | canalSuena;
        for (int c = 0; c < kNumCanales; ++c)
            if (canalVela[(size_t) c] > 0) despiertos |= 1u << (unsigned) c;
        for (int canal = 0; canal < kNumCanales; ++canal)
        {
            if (((despiertos >> (unsigned) canal) & 1u) == 0) continue;       // cpu#vela
            if (hayEnvios && profCanal[(size_t) canal] != pasada) continue;   // efectos#rutas: cada canal en la pasada de su nivel
            canalEtapa = canal;
            Inserto& I = ins[(size_t) canal];
            // --- 1. FLT: el barrido, en las dos direcciones. -------------------
            //
            //  Ver setFltSweep. -1 cierra por arriba, +1 abre por abajo, y el
            //  centro no procesa: en la zona muerta la etapa se salta entera, que
            //  es lo unico que hace que "neutro" sea de verdad neutro y no un paso
            //  bajo a 20 kHz con su fase y su resonancia puestas encima.
            {
                const float swT  = juce::jlimit (-1.0f, 1.0f, P (kFxFlt, 0));
                const float resT = juce::jlimit (0.1f, 4.0f, P (kFxFlt, 1));
                I.smSweep += kBlock * (swT - I.smSweep);
                I.smReso  += kBlock * (resT - I.smReso);

                //  Exponencial, no lineal: el oido oye octavas. Repartido lineal,
                //  la mitad del recorrido se gasta entre 10 y 20 kHz, donde no pasa
                //  nada, y todo lo que importa cae en el ultimo centimetro.
                //  Ver AudioEngine::barridoDe: el reparto vive alli desde que la
                //  fila del rack lo dibuja, o serian dos reglas.
                const auto  barr  = barridoDe (I.smSweep);
                const float fs    = (float) systemSampleRate;
                const float ka    = 1.0f / juce::jmax (0.1f, I.smReso);
                //  efectos#flt: un paso bajo y un paso alto en serie que no se apagan; el centro funde a seco.
                const float aObj  = juce::jlimit (0.0f, 1.0f, std::abs (I.smSweep) / 0.06f);
                const float kNeu  = 1.41421356f;
                const float kFlt  = kNeu + aObj * (ka - kNeu);
                const float gLp   = gDe (barr.activo && ! barr.alto ? barr.hz : 0.45f * fs, systemSampleRate);
                const float gHp   = gDe (barr.activo &&   barr.alto ? barr.hz : 20.0f, systemSampleRate);
                const float kLp   = barr.alto ? kNeu : kFlt;
                const float kHp   = barr.alto ? kFlt : kNeu;
                const bool fed = live (0);
                if (fed)
                {
                    const float gl0 = I.fltLp.g < 0.0f ? gLp : I.fltLp.g, kl0 = I.fltLp.k;
                    const float gh0 = I.fltHp.g < 0.0f ? gHp : I.fltHp.g, kh0 = I.fltHp.k;
                    const float a0  = I.fltA;
                    const float inv = 1.0f / (float) juce::jmax (1, numSamples);
                    //  efectos#flt: el lado que no corta se funde a seco en ~20 ms; dejado puesto, su esquina restaba 2.8 dB a 20 Hz.
                    const float wlObj = barr.alto ? 0.0f : 1.0f;
                    if (I.fltWl < 0.0f) I.fltWl = wlObj;
                    float wl = I.fltWl;
                    //  efectos#tipos: PENDIENTE 24 dB pone otra etapa igual detras (Butterworth, sin resonancia doble); se funde en 20 ms.
                    const float w24Obj = P (kFxFlt, 4) >= 0.5f ? 1.0f : 0.0f;
                    if (I.fltW24 < 0.0f) I.fltW24 = w24Obj;
                    if (I.fltW24 <= 0.0f && w24Obj <= 0.0f) { I.fltLp2.reset(); I.fltHp2.reset(); }
                    float w24 = I.fltW24;
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* d = fxBus[busIdx (0)].getWritePointer (ch, startSample);
                        wl = I.fltWl;
                        w24 = I.fltW24;
                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float t = (float) (i + 1) * inv;
                            const float x = d[i];
                            wl += kSamp * (wlObj - wl);
                            const float lv = I.fltLp.tick (ch, x, gl0 + t * (gLp - gl0), kl0 + t * (kLp - kl0), 0);
                            const float l  = x + wl * (lv - x);
                            const float hv = I.fltHp.tick (ch, l, gh0 + t * (gHp - gh0), kh0 + t * (kHp - kh0), 1);
                            float y  = l + (1.0f - wl) * (hv - l);
                            w24 += kSamp * (w24Obj - w24);
                            if (w24 > 1.0e-4f)
                            {
                                const float lv2 = I.fltLp2.tick (ch, y, gl0 + t * (gLp - gl0), kNeu, 0);
                                const float l2  = y + wl * (lv2 - y);
                                const float hv2 = I.fltHp2.tick (ch, l2, gh0 + t * (gHp - gh0), kNeu, 1);
                                y += w24 * (l2 + (1.0f - wl) * (hv2 - l2) - y);
                            }
                            const float w = a0 + t * (aObj - a0);
                            d[i] = x + w * (y - x);
                        }
                    }
                    I.fltWl = wl;
                    I.fltW24 = w24;
                    returnBus (0);
                }
                else
                {
                    I.fltLp.reset();
                    I.fltHp.reset();
                    I.fltLp2.reset(); I.fltHp2.reset(); I.fltW24 = -1.0f;
                }
                I.fltLp.g = gLp; I.fltLp.k = kLp;
                I.fltHp.g = gHp; I.fltHp.k = kHp;
                I.fltA    = fed ? aObj : 0.0f;
            }

            // --- 2. HPF: its own filter, so ISO + HPF = band-pass. ------------
            {
                const float frqT = juce::jlimit (20.0f, nyq, P (kFxHpf, 0));
                const float resT = juce::jlimit (0.1f, 4.0f, P (kFxHpf, 1));
                I.smHpFreq += kBlock * (frqT - I.smHpFreq);
                I.smHpReso += kBlock * (resT - I.smHpReso);

                const float g1 = gDe (I.smHpFreq, systemSampleRate);
                const float k1 = 1.0f / juce::jmax (0.1f, I.smHpReso);
                if (live (1))
                {
                    //  efectos#flt: corte y Q por muestra, sin reiniciar al encender.
                    const float g0 = I.hpFilter.g < 0.0f ? g1 : I.hpFilter.g, k0 = I.hpFilter.k;
                    const float inv = 1.0f / (float) juce::jmax (1, numSamples);
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* d = fxBus[busIdx (1)].getWritePointer (ch, startSample);
                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float t = (float) (i + 1) * inv;
                            d[i] = I.hpFilter.tick (ch, d[i], g0 + t * (g1 - g0), k0 + t * (k1 - k0), 1);
                        }
                    }
                    returnBus (1);
                }
                else I.hpFilter.reset();
                I.hpFilter.g = g1; I.hpFilter.k = k1;
            }

            // --- 3. DRIVE: tanh, then a tone control. -------------------------
            {
                const float drvT  = juce::jlimit (0.0f, 1.0f, P (kFxDrv, 0));
                const float toneT = juce::jlimit (200.0f, 20000.0f, P (kFxDrv, 1));
                I.smDrive   += kBlock * (drvT  - I.smDrive);
                I.smDrvTone += kBlock * (toneT - I.smDrvTone);

                //  ESTADO QUE SOBREVIVE A UN BUS MUERTO ES UN GOLPE ESPERANDO.
                //
                //  `I.drvLp` es el estado del paso bajo de salida y no se reiniciaba
                //  nunca: ni en prepareToPlay - que solo limpiaba smSend - ni al
                //  volver a encenderse. Un bus se declara muerto (busRinging
                //  falso), la etapa deja de correr, pasan diez segundos, se vuelve
                //  a mandar un pad: la primera muestra sale del valor que se quedo
                //  guardado, que es DC. Un escalon de continua entrando al master,
                //  o sea un golpe seco cada vez que se reactiva el efecto. Y
                //  sobrevivia a un cambio de ruta de audio, que es cuando mas se
                //  nota porque coincide con enchufar los cascos.
                //
                //  Se limpia AL ENTRAR y no al preparar, porque cambiar un envio
                //  no pasa por prepareToPlay.
                const bool drvNow = live (2);
                //  El anillo del sobremuestreador entra en la MISMA limpieza que
                //  `drvLp`, y por la misma razon: veintitres muestras guardadas de
                //  hace diez segundos son veintitres muestras de continua colandose
                //  por el filtro de bajar en cuanto el bus revive.
                if (drvNow && ! I.drvWasActive)
                    { I.drvLp[0] = I.drvLp[1] = 0.0f; I.drvOs[0].limpia(); I.drvOs[1].limpia();
                      I.drvDc[0] = I.drvDc[1] = I.drvDcX[0] = I.drvDcX[1] = 0.0f; }
                //  efectos#tipos: un tipo nuevo se funde en 20 ms con el que estaba; el salto de curva chasquea.
                const int drvTipoT = drvTipoDe (P (kFxDrv, 4));
                if (drvTipoT != I.drvTipo)
                {
                    I.drvTipoViejo = drvNow && I.drvWasActive ? I.drvTipo : drvTipoT;
                    I.drvTipo = drvTipoT;
                    I.drvFunde = I.drvTipoViejo == drvTipoT ? 1.0f : 0.0f;
                }
                const bool drvRecien = drvNow && ! I.drvWasActive;   // calidad#
                I.drvWasActive = drvNow;

                if (drvNow)
                {
                    //  Ver AudioEngine::driveDe: los dos numeros viven alli desde
                    //  que el visor del plato dibuja esta misma curva. `mk`
                    //  compensa por la ganancia que ENTRA y no por el techo del
                    //  tanh, que para cualquier k util vale ~1.
                    const auto  dr = driveDe (I.smDrive, I.drvTipo);
                    const bool  drv1x = carril1x (kFxDrv, I.drv1x, drvRecien);   // calidad#
                    const bool  drvCruza = I.drvFunde < 1.0f;
                    const auto  drV = driveDe (I.smDrive, I.drvTipoViejo);
                    const float drvPaso = 1.0f / (0.02f * (float) systemSampleRate);
                    const float drvF0 = I.drvFunde;
                    const float a  = juce::jlimit (0.0f, 1.0f,
                                        1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi
                                                         * I.smDrvTone / (float) systemSampleRate));
                    //  efectos#tipos: VALVULA es asimetrica y deja continua; un polo a 10 Hz la quita en todos los tipos.
                    const float rDc = 1.0f - juce::MathConstants<float>::twoPi * 10.0f / (float) systemSampleRate;
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* w = fxBus[busIdx (kFxDrv)].getWritePointer (ch, startSample);
                        float lp = I.drvLp[ch], dc = I.drvDc[ch], dcX = I.drvDcX[ch];
                        auto& os = I.drvOs[ch];
                        float fu = drvF0;
                        for (int i = 0; i < numSamples; ++i)
                        {
                            //  EL `tanh` SE EVALUA A 2x Y EL TONO SIGUE A 1x, y
                            //  ese reparto es el arreglo entero: lo que ensucia es
                            //  la no linealidad, no el polo. Bajar tambien el paso
                            //  bajo al doble no quitaria un solo decibelio de alias
                            //  y costaria el doble de multiplicaciones.
                            float sat;
                            if (! drvCruza)
                            {
                                const auto cur = [dr] (float v) noexcept { return saturaDe (v, dr); };
                                sat = drv1x ? Sobre2x::pasoA1x (os, w[i], cur) : Sobre2x::paso (os, w[i], cur);
                            }
                            else
                            {
                                fu = juce::jmin (1.0f, fu + drvPaso);
                                const auto cur = [dr, drV, fu] (float v) noexcept
                                    { return saturaDe (v, drV) + fu * (saturaDe (v, dr) - saturaDe (v, drV)); };
                                sat = drv1x ? Sobre2x::pasoA1x (os, w[i], cur) : Sobre2x::paso (os, w[i], cur);
                            }
                            lp += a * (sat - lp);
                            dc = lp - dcX + rDc * dc;
                            dcX = lp;
                            w[i] = dc;
                        }
                        I.drvLp[ch] = lp; I.drvDc[ch] = dc; I.drvDcX[ch] = dcX;
                        if (ch == chans - 1) I.drvFunde = fu;
                    }
                    returnBus (2);
                }
            }

            // --- 4. CRUSH: bit depth and sample-and-hold, the two halves of lo-fi.
            {
                //  Mismo agujero que DRV, y aqui peor: `I.crHold` es literalmente la
                //  muestra retenida, asi que al reactivarse el bus salia el ultimo
                //  valor cuantizado de hace diez segundos, mantenido hasta que la
                //  fase volviera a disparar - con crRate alto, cientos de muestras
                //  de continua seguidas.
                const bool crNow = live (4);
                if (crNow && ! I.crWasActive) { I.crHold[0] = I.crHold[1] = 0.0f; I.crPhase = 0.0f; }
                I.crWasActive = crNow;

                if (crNow)
                {
                    //  Ver AudioEngine::nivelesDe y AudioEngine::crush: las dos
                    //  mitades de un crusher -la amplitud y el TIEMPO- viven alli
                    //  desde que el visor las dibuja.
                    const float levels = nivelesDe (P (kFxBit, 0));
                    const float step   = juce::jmax (1.0f, P (kFxBit, 1));

                    //  El canal por FUERA y la muestra por dentro. Estaba al reves,
                    //  con un `w = (ch == 0) ? w0 : w1` que es una rama por muestra
                    //  y por canal dentro del bucle mas caliente de la etapa: nada
                    //  de eso se puede vectorizar, y el compilador no puede saber
                    //  que los dos punteros no se solapan.
                    //
                    //  La fase es del EFECTO y no del canal, asi que se avanza una
                    //  sola vez: se guarda al terminar el primer canal y los demas
                    //  la reproducen desde el mismo sitio, que es lo que hacia el
                    //  bucle anterior y lo que mantiene los dos canales retenidos
                    //  a la vez - que es de donde sale el sonido de un crusher y
                    //  no de dos.
                    const float phase0 = I.crPhase;
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        float* w    = fxBus[busIdx (kFxBit)].getWritePointer (ch, startSample);
                        float phase = phase0;
                        float hold  = I.crHold[ch];

                        crush (w, numSamples, levels, step, phase, hold);

                        I.crHold[ch] = hold;
                        if (ch == 0) I.crPhase = phase;
                    }
                    returnBus (4);
                }
            }

        }
        canalEtapa = 0;
        //  === LOS DIECISEIS CANALES. ===================================
        //
        //  Un inserto es de UN canal, asi que su etapa corre dieciseis veces:
        //  el bucle mueve `canalEtapa`, `busIdx` resuelve el bus con `busDe` y
        //  `P` el parametro con `fxParamDe`. Ninguna de las once etapas sabe
        //  que existe un canal.
        //
        //  Y LOS QUINCE VACIOS NO CUESTAN NADA: `live` es falso en cuanto
        //  nadie les manda -no hay `busFed` ni `busRinging`- asi que el cuerpo
        //  no se ejecuta y la secuencia de `out.addFrom` es identica muestra a
        //  muestra a la de antes. Esa es la fila de control del banco.
        for (int canal = 0; canal < kNumCanales; ++canal)
        {
            if (((despiertos >> (unsigned) canal) & 1u) == 0) continue;       // cpu#vela
            if (hayEnvios && profCanal[(size_t) canal] != pasada) continue;   // efectos#rutas: cada canal en la pasada de su nivel
            canalEtapa = canal;
            Inserto& I = ins[(size_t) canal];
            // --- 7. EQ: cinco biquads por canal sobre su propio bus. -----------
            //
            //  Es la etapa mas barata de las siete cuando la curva esta plana, y
            //  eso no es una casualidad: `Eq5::procesa` se salta la banda que vale
            //  0 dB, y a 0 dB el biquad del cookbook es paso directo EXACTO. Un EQ
            //  recien puesto no cuesta nada hasta que alguien mueve un nodo.
            //
            //  Y AQUI NO HAY `WasActive` que limpiar, a diferencia de DRV y de los
            //  dos filtros. `Eq5::reset` solo se llama en `prepare`, asi que el
            //  estado de los diez biquads sobrevive a que el bus se declare muerto.
            //  No es un descuido: lo que se queda ahi es la cola de un filtro, o
            //  sea muestras de audio de verdad -no continua, como el paso bajo de
            //  DRV, que era lo que hacia falta limpiar-. Con la curva plana el
            //  estado ni siquiera se toca.
            {
                if (live (6))
                {
                    //  La captura de lo que entra y de lo que sale ya no vive aqui:
                    //  el analizador del EQ era una respuesta a la misma pregunta
                    //  que ahora se le hace a los once -«que esta pasando por este
                    //  bus»- asi que la hace `returnBus` y el bloque de arriba.
                    I.eqFx.procesa (fxBus[busIdx (kFxEq)].getArrayOfWritePointers(), chans, startSample, numSamples);
                    returnBus (6);
                }
            }

            // --- 8. DINAMICA: CMP, GTE, DSS y LIM, cuatro buses y una pieza. ----
            //
            //  Un bucle y no cuatro bloques copiados: las cuatro son un detector y
            //  un calculador de ganancia, y lo unico que cambia es la curva. Ver
            //  Source/Dinamica.h.
            for (int d = 0; d < 4; ++d)
            {
                const int f = kFxCmp + d;
                if (! live (f)) continue;

                I.dyn[(size_t) d].procesa (fxBus[busIdx (f)].getArrayOfWritePointers(), chans,
                                         startSample, numSamples,
                                         (Dinamica::Modo) d,
                                         P (f, 0),
                                         P (f, 1),
                                         P (f, 4),
                                         P (f, 5));
                //  Y lo que baja, para la casilla de lectura. Un compresor que no
                //  dice cuanto comprime es un compresor invisible.
                I.dynRed[(size_t) d].store (I.dyn[(size_t) d].reduccionDb(),
                                          std::memory_order_relaxed);
                returnBus (f);
            }

        }
        canalEtapa = 0;
        // --- 9. MODULACION: CHO, FLA, PHA y TRM. ---------------------------
        //
        //  Cuatro topologias distintas y por eso cuatro bloques y no un bucle
        //  -al reves que la dinamica, que si son la misma pieza-. Lo que SI
        //  comparten es el oscilador (`Source/Lfo.h`), y de ahi sale la unica
        //  regla que no puede estar escrita dos veces: el visor dibuja con
        //  `Lfo::valorEn`, o sea con esta misma funcion.
        //
        //  Y EL LFO SOLO AVANZA CON EL BUS VIVO, dentro del `if (live)`. Es lo
        //  que hace que la capa viva del visor se quede quieta sin señal, que
        //  es la mitad que `Tests/rack.py` exige -una capa que se mueve sin
        //  señal esta dibujando ruido-.
        //  Y LOS CUATRO EN EL BUCLE DE CANALES, que es el cambio de esta
        //  tanda. Antes CHO, FLA y PHA corrian UNA vez con `canalEtapa` en cero
        //  —un coro para toda la mesa— y solo TRM tenia su bucle. La tabla que
        //  decidia eso era `fxSustituye`, o sea la pregunta equivocada: lo que
        //  manda para tener aparato propio es de QUIEN es, no si resta seco.
        //  Ver `fxPorCanal`.
        for (int canal = 0; canal < kNumCanales; ++canal)
        {
            if (((despiertos >> (unsigned) canal) & 1u) == 0) continue;       // cpu#vela
            if (hayEnvios && profCanal[(size_t) canal] != pasada) continue;   // efectos#rutas: cada canal en la pasada de su nivel
            canalEtapa = canal;
            Inserto& I = ins[(size_t) canal];
            const float fsF = (float) systemSampleRate;

            //  Y AL CALLARSE, LA FASE VUELVE A CERO. El LFO solo avanza con el
            //  bus vivo -eso es lo que hace que el punto del visor se pare sin
            //  señal- y sin esto se queda parado DONDE LA MUSICA LO DEJO, que
            //  es un punto a media curva sin nada pasando. Lo canto el banco:
            //  `4 de 14 capas vivas se mueven sin señal`, comparando la lectura
            //  de antes de sonar con la de despues de callar. No dibujaban
            //  ruido — las dos estaban quietas y en sitios distintos.
            //
            //  Cada arranque empieza en cero de todas formas -lo hace el flanco
            //  de subida- asi que esto no cambia como suena: cambia lo que el
            //  visor dice mientras no pasa nada, que es «el LFO esta en su
            //  sitio» en vez de «esta a mitad de vuelta».
            //  ¿ENTRA ALGO EN CADA UNO? Y se mide en el bus ANTES de que su
            //  etapa escriba: despues, lo que el bus lleva es lo que ella puso.
            //
            //  `live` dejo de valer para esta pregunta con la cadena. Contesta
            //  «este bus esta enrutado» —`busFed`—, y para el PRIMER eslabon de
            //  un canal eso es cierto en cuanto la ranura esta puesta, suene
            //  algo o no, porque el pad entra ENTERO. El punto del visor seguia
            //  entonces dando vueltas con la maquina parada: `Tests/rack.py`,
            //  «18 de 22 quietos sin señal» —CHO, FLA, PHA y TRM— con la fase
            //  en 0.0000 antes de sonar y en 0.4813 despues de callar.
            //
            //  Y se gobierna lo que se PUBLICA, no el reloj: el reloj tiene que
            //  correr siempre o los canales dejan de ir sincronizados, que es
            //  justo lo que esta tanda vino a arreglar.
            //  efectos#fasemod: cada uno se mira al llegarle su turno; la foto de antes no veia lo que el de delante le pasaba y su punto se quedaba en cero.
            auto entra = [&] (int f) noexcept
            {
                return live (f) && fxBus[busIdx (f)].getMagnitude (startSample, numSamples) > 1.0e-5f;
            };
            bool modEntra[kNumModEnvio] = {};
            for (int m = 0; m < kNumModEnvio; ++m)
                if (! live (modIdx (m)))
                    modFase[(size_t) canal][(size_t) m].store (0.0f, std::memory_order_relaxed);
            // --- CHO: retardo corto barrido, sin realimentacion. -----------
            {
                const int m = modDe (kFxCho);
                const float prof = juce::jlimit (0.0f, 1.0f,
                                     P (kFxCho, 1));
                I.smChoProf += (live (kFxCho) ? 0.0f : kBlock) * (prof - I.smChoProf);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.

                const bool ahora = live (kFxCho);
                //  El flanco limpia la linea: sin esto, volver a abrir el coro
                //  suena con la cola de la vez anterior. Es lo mismo que hacen
                //  DRV con su paso bajo y BIT con su retenedor.
                if (ahora && ! I.modWasActive[(size_t) m])
                {
                    I.choLine.reset();
                    I.modHp[(size_t) m][0] = I.modHp[(size_t) m][1] = 0.0f;   // modulacion#
                    I.modLp[(size_t) m][0] = I.modLp[(size_t) m][1] = 0.0f;
                }
                I.modWasActive[(size_t) m] = ahora;

                if (ahora)
                {
                    modEntra[(size_t) m] = entra (kFxCho);
                    auto fm = pasoMod (canal, kFxCho);
                    //  Centro y recorrido en MILISEGUNDOS y convertidos aqui:
                    //  doce milisegundos es un coro en cualquier aparato, y en
                    //  muestras seria un numero que cambia con la ruta.
                    //  p4 CENTRO y p5 RECORRIDO (tanda 32): eran 0.012f y 0.005f
                    //  escritos aqui. `ms / 1000.0f` da el mismo flotante que el
                    //  literal, porque la division de coma flotante redondea bien.
                    const float cenT = juce::jlimit (1.0f, 30.0f, P (kFxCho, 4)) / 1000.0f * fsF;
                    const float recT = juce::jlimit (0.0f, 10.0f, P (kFxCho, 5)) / 1000.0f * fsF;
                    if (I.smChoCen < 0.0f) { I.smChoCen = cenT; I.smChoRec = recT; }
                    //  modulacion#: el color del BBD. Ver `AudioEngine::modColorea`.
                    const float choObj = tipoMod (P (kFxCho, kParTipoMod));
                    const float choHp = polo1 (kModHpHz), choLp = polo1 (kModLpHz);
                    float* w0 = fxBus[busIdx (kFxCho)].getWritePointer (0, startSample);
                    float* w1 = (chans > 1) ? fxBus[busIdx (kFxCho)].getWritePointer (1, startSample) : w0;

                    for (int i = 0; i < numSamples; ++i)
                    {
                        I.smChoProf += kSamp * (prof - I.smChoProf);
                        I.smChoCen  += kSamp * (cenT - I.smChoCen);
                        I.smChoRec  += kSamp * (recT - I.smChoRec);
                        const float centro = I.smChoCen, amp = I.smChoRec * I.smChoProf;
                        const float v = Lfo::valorEn (fm.fase); fm.fase += fm.paso;
                        const float q = (chans > 1) ? Lfo::valorEn (fm.fase + Lfo::kCuadratura) : v;
                        const float x0 = w0[i], x1 = w1[i];

                        I.modColor[(size_t) m] += kSamp * (choObj - I.modColor[(size_t) m]);
                        const float cc = I.modColor[(size_t) m];

                        I.choLine.pushSample (0, std::isfinite (x0) ? x0 : 0.0f);
                        I.choLine.setDelay (juce::jmax (1.0f, centro + amp * v));
                        float d0 = I.choLine.popSample (0);
                        if (cc > 1.0e-6f && std::isfinite (d0))
                            d0 = modColorea (d0, cc, I.modHp[(size_t) m][0], I.modLp[(size_t) m][0],
                                             choHp, choLp, true);

                        if (chans > 1)
                        {
                            I.choLine.pushSample (1, std::isfinite (x1) ? x1 : 0.0f);
                            I.choLine.setDelay (juce::jmax (1.0f, centro + amp * q));
                            float d1 = I.choLine.popSample (1);
                            if (cc > 1.0e-6f && std::isfinite (d1))
                                d1 = modColorea (d1, cc, I.modHp[(size_t) m][1], I.modLp[(size_t) m][1],
                                                 choHp, choLp, true);
                            w1[i] = std::isfinite (d1) ? d1 : 0.0f;
                        }
                        w0[i] = std::isfinite (d0) ? d0 : 0.0f;
                    }
                    modFase[(size_t) canal][(size_t) m].store (
                        modEntra[(size_t) m] ? fm.fase - std::floor (fm.fase) : 0.0f,
                        std::memory_order_relaxed);
                    returnBus (kFxCho);
                }
            }

            // --- FLA: retardo mas corto, con realimentacion con signo. -----
            {
                const int m = modDe (kFxFla);
                const float fb = juce::jlimit (-kFlaFbMax, kFlaFbMax,
                                   (P (kFxFla, 1) * 2.0f - 1.0f) * kFlaFbMax);
                I.smFlaFb += (live (kFxFla) ? 0.0f : kBlock) * (fb - I.smFlaFb);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.

                const bool ahora = live (kFxFla);
                if (ahora && ! I.modWasActive[(size_t) m])
                {
                    I.flaLine.reset(); I.flaFbZ[0] = I.flaFbZ[1] = 0.0f;
                    I.modHp[(size_t) m][0] = I.modHp[(size_t) m][1] = 0.0f;   // modulacion#
                    I.modLp[(size_t) m][0] = I.modLp[(size_t) m][1] = 0.0f;
                }
                I.modWasActive[(size_t) m] = ahora;

                if (ahora)
                {
                    modEntra[(size_t) m] = entra (kFxFla);
                    auto fm = pasoMod (canal, kFxFla);
                    //  De 0.5 a 6 ms: por debajo de un milisegundo la primera
                    //  muesca se va por encima de la banda y el peine deja de
                    //  oirse; por encima de seis ya es un coro.
                    const float cenT = juce::jlimit (0.5f, 10.0f, P (kFxFla, 4)) / 1000.0f * fsF;
                    const float recT = juce::jlimit (0.0f,  5.0f, P (kFxFla, 5)) / 1000.0f * fsF;
                    if (I.smFlaCen < 0.0f) { I.smFlaCen = cenT; I.smFlaRec = recT; }
                    //  modulacion#: el color va DENTRO del lazo, que es donde
                    //  esta el chip en el aparato: asi cada vuelta sale un poco
                    //  mas oscura y un poco mas apretada, igual que en CINTA de
                    //  DLY, en vez de repetirse identica para siempre.
                    const float flaObj = tipoMod (P (kFxFla, kParTipoMod));
                    const float flaHp = polo1 (kModHpHz), flaLp = polo1 (kModLpHz);
                    float* w0 = fxBus[busIdx (kFxFla)].getWritePointer (0, startSample);
                    float* w1 = (chans > 1) ? fxBus[busIdx (kFxFla)].getWritePointer (1, startSample) : w0;

                    for (int i = 0; i < numSamples; ++i)
                    {
                        I.smFlaFb  += kSamp * (fb - I.smFlaFb);
                        I.smFlaCen += kSamp * (cenT - I.smFlaCen);
                        I.smFlaRec += kSamp * (recT - I.smFlaRec);
                        const float v = Lfo::valorEn (fm.fase); fm.fase += fm.paso;
                        const float dl = juce::jmax (1.0f, I.smFlaCen + I.smFlaRec * v);
                        I.modColor[(size_t) m] += kSamp * (flaObj - I.modColor[(size_t) m]);
                        const float cc = I.modColor[(size_t) m];

                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = (ch == 0) ? w0 : w1;
                            const float in = w[i] + I.smFlaFb * I.flaFbZ[ch];
                            I.flaLine.pushSample (ch, std::isfinite (in) ? in : 0.0f);
                            I.flaLine.setDelay (dl);
                            float d = I.flaLine.popSample (ch);
                            if (cc > 1.0e-6f && std::isfinite (d))
                                d = modColorea (d, cc, I.modHp[(size_t) m][ch & 1], I.modLp[(size_t) m][ch & 1],
                                                flaHp, flaLp, true);
                            I.flaFbZ[ch] = std::isfinite (d) ? d : 0.0f;
                            w[i] = I.flaFbZ[ch];
                        }
                    }
                    modFase[(size_t) canal][(size_t) m].store (
                        modEntra[(size_t) m] ? fm.fase - std::floor (fm.fase) : 0.0f,
                        std::memory_order_relaxed);
                    returnBus (kFxFla);
                }
            }

            // --- PHA: cuatro allpass de primer orden con la esquina barrida.
            //
            //  De PRIMER orden y no el allpass de retardo de `Fdn.h`: aquel
            //  desplaza en el tiempo -es un difusor- y este gira la FASE con la
            //  frecuencia, que es lo unico que puede producir muescas al
            //  sumarse con el seco.
            {
                const int m = modDe (kFxPha);
                const float prof = juce::jlimit (0.0f, 1.0f,
                                     P (kFxPha, 1));
                I.smPhaProf += kBlock * (prof - I.smPhaProf);

                const bool ahora = live (kFxPha);
                if (ahora && ! I.modWasActive[(size_t) m])
                {
                    for (auto& fila : I.phaZ) for (auto& z : fila) z = 0.0f;
                    I.modHp[(size_t) m][0] = I.modHp[(size_t) m][1] = 0.0f;   // modulacion#
                    I.modLp[(size_t) m][0] = I.modLp[(size_t) m][1] = 0.0f;
                }
                I.modWasActive[(size_t) m] = ahora;

                if (ahora)
                {
                    modEntra[(size_t) m] = entra (kFxPha);
                    auto fm = pasoMod (canal, kFxPha);
                    //  p4 BASE y p5 RANGO (tanda 32): eran 300 Hz y x8.
                    const float phaBase  = juce::jlimit (50.0f, 2000.0f, P (kFxPha, 4));
                    const float phaRango = juce::jlimit (1.0f, 16.0f, P (kFxPha, 5));
                    //  modulacion#: en el phaser SIN paso bajo. Lo que ensucia
                    //  son los OTAs de las etapas y el acoplo que les quita los
                    //  graves; un phaser es de banda entera, asi que un filtro
                    //  de reconstruccion ahi seria un corte que nadie pidio.
                    const float phaObj = tipoMod (P (kFxPha, kParTipoMod));
                    const float phaHp = polo1 (kModHpHz);
                    for (int i = 0; i < numSamples; ++i)
                    {
                        I.modColor[(size_t) m] += kSamp * (phaObj - I.modColor[(size_t) m]);
                        const float cc = I.modColor[(size_t) m];
                        const float v = Lfo::valorEn (fm.fase); fm.fase += fm.paso;
                        //  La esquina se barre en OCTAVAS y no en Hz: 300 Hz
                        //  arriba de 300 son una octava y 300 arriba de 3000
                        //  no se oyen, que es la misma razon por la que
                        //  `barridoDe` reparte el filtro exponencialmente.
                        const float hz = phaBase * std::pow (phaRango, 0.5f * I.smPhaProf * (v + 1.0f));
                        const float t  = std::tan (juce::MathConstants<float>::pi
                                                     * juce::jlimit (20.0f, fsF * 0.45f, hz) / fsF);
                        const float a  = (t - 1.0f) / (t + 1.0f);

                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = fxBus[busIdx (kFxPha)].getWritePointer (ch, startSample);
                            float x = w[i];
                            for (int e = 0; e < kPhaEtapas; ++e)
                            {
                                const float y = a * x + I.phaZ[ch][e];
                                I.phaZ[ch][e] = x - a * y;
                                x = y;
                            }
                            if (cc > 1.0e-6f && std::isfinite (x))
                                x = modColorea (x, cc, I.modHp[(size_t) m][ch & 1], I.modLp[(size_t) m][ch & 1],
                                                phaHp, phaHp, false);
                            w[i] = std::isfinite (x) ? x : 0.0f;
                        }
                    }
                    modFase[(size_t) canal][(size_t) m].store (
                        modEntra[(size_t) m] ? fm.fase - std::floor (fm.fase) : 0.0f,
                        std::memory_order_relaxed);
                    returnBus (kFxPha);
                }
            }

            // --- TRM: ganancia por muestra. --------------------------------
            //
            //  Ya no abre bucle: esta DENTRO del de sus tres hermanos, que es
            //  donde tenia que estar desde que los cuatro son de su canal.
            {
                //  Y AL CALLARSE, LA FASE VUELVE A CERO, igual que los tres de
                //  arriba: sin esto el punto del visor se queda parado DONDE LA
                //  MUSICA LO DEJO, que es a media curva sin nada pasando.
                const bool trmEntra = entra (kFxTrm);
                if (! trmEntra)
                    I.trmFase.store (0.0f, std::memory_order_relaxed);
                {
                    const float prof = juce::jlimit (0.0f, 1.0f,
                                         P (kFxTrm, 1));
                    I.smTrmProf += (live (kFxTrm) ? 0.0f : kBlock) * (prof - I.smTrmProf);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.

                    const bool ahora = live (kFxTrm);
                    //  efectos#tipos: una forma nueva se funde en 30 ms con la que estaba.
                    const int formaT = Lfo::formaDe (P (kFxTrm, 4));
                    if (formaT != I.trmForma)
                    {
                        I.trmFormaVieja = ahora && I.trmWasActive ? I.trmForma : formaT;
                        I.trmForma = formaT;
                        I.trmFunde = I.trmFormaVieja == formaT ? 1.0f : 0.0f;
                    }
                    I.trmWasActive = ahora;
                    const float trmPaso = 1.0f / (0.03f * (float) systemSampleRate);

                    if (ahora)
                    {
                        auto fm = pasoMod (canal, kFxTrm);
                        for (int i = 0; i < numSamples; ++i)
                        {
                            //  Solo hacia ABAJO: la ganancia va de 1 a 1-prof y
                            //  nunca por encima de uno. Subirla metería golpes por
                            //  encima de lo que la persona puso y el margen del
                            //  master no es nuestro para gastarlo -es la misma
                            //  regla que ya tiene HUMANIZAR con la fuerza-.
                            I.smTrmProf += kSamp * (prof - I.smTrmProf);
                            float forma = Lfo::formaEn (fm.fase, I.trmForma);
                            if (I.trmFunde < 1.0f)
                            {
                                I.trmFunde = juce::jmin (1.0f, I.trmFunde + trmPaso);
                                const float vieja = Lfo::formaEn (fm.fase, I.trmFormaVieja);
                                forma = vieja + I.trmFunde * (forma - vieja);
                            }
                            //  nivel#mod: y la media de potencia devuelta, que un tremolo hondo bajaba 3,65 dB.
                            const float g = (1.0f - I.smTrmProf * 0.5f * (1.0f - forma)) * (Lfo::compensa (I.smTrmProf, I.trmFormaVieja) * (1.0f - I.trmFunde)
                                                                                             + Lfo::compensa (I.smTrmProf, I.trmForma) * I.trmFunde);
                            fm.fase += fm.paso;
                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = fxBus[busIdx (kFxTrm)].getWritePointer (ch, startSample);
                                w[i] *= g;
                            }
                        }
                        I.trmFase.store (trmEntra ? fm.fase - std::floor (fm.fase) : 0.0f,
                                         std::memory_order_relaxed);
                        returnBus (kFxTrm);
                    }
                }
            }
            canalEtapa = 0;
        }

        //  === LOS DIECISEIS CANALES. ===================================
        //
        //  Un inserto es de UN canal, asi que su etapa corre dieciseis veces:
        //  el bucle mueve `canalEtapa`, `busIdx` resuelve el bus con `busDe` y
        //  `P` el parametro con `fxParamDe`. Ninguna de las once etapas sabe
        //  que existe un canal.
        //
        //  Y LOS QUINCE VACIOS NO CUESTAN NADA: `live` es falso en cuanto
        //  nadie les manda -no hay `busFed` ni `busRinging`- asi que el cuerpo
        //  no se ejecuta y la secuencia de `out.addFrom` es identica muestra a
        //  muestra a la de antes. Esa es la fila de control del banco.
        for (int canal = 0; canal < kNumCanales; ++canal)
        {
            if (((despiertos >> (unsigned) canal) & 1u) == 0) continue;       // cpu#vela
            if (hayEnvios && profCanal[(size_t) canal] != pasada) continue;   // efectos#rutas: cada canal en la pasada de su nivel
            canalEtapa = canal;
            Inserto& I = ins[(size_t) canal];
            // --- 10. CARACTER: RNG, PIT, WID, EXC, TRN y FRZ. ------------------
            //
            //  Seis topologias y por eso seis bloques, como la modulacion. Lo que
            //  las agrupa no es una pieza compartida sino lo contrario: TRES son
            //  extracciones de codigo que ya existia -`Estereo::ancho` salia de
            //  dos copias en linea de `Voice.h`, y `Dinamica::cruceEn` y
            //  `Dinamica::cruza` eran privadas- y tres se escriben de cero.
            //
            //  Las SEIS SUSTITUYEN, y es una decision y no una copia: un ancho, un
            //  excitador o un moldeador de transitorios que deja el original al
            //  lado no hace absolutamente nada -la suma devuelve lo que habia-, y
            //  un afinador o un congelador con el seco encima suenan a las dos
            //  cosas a la vez. Ver `fxSustituye`.
            {
                const float fsF = (float) systemSampleRate;
                const float kBlockC = kBlock;

                //  El flanco de los seis, igual que `modWasActive`: lo que se
                //  limpia va en cada bloque porque un efecto que se reabre con la
                //  cola de la vez anterior suena a otra cosa.
                //  Y FRZ PREGUNTA POR `busFed` Y NO POR `live`, que es lo unico
                //  de los seis que no se sostiene solo.
                //
                //  Un congelador que da vueltas escribe en su bus, asi que
                //  `busRinging` se queda puesto por su propia salida y `live`
                //  vuelve a ser cierto: el efecto no se apaga NUNCA — ni cerrando
                //  el envio, ni parando la maquina, ni quitando el pad— y el bus
                //  se queda vivo para siempre con su coste por bloque. Lo canto el
                //  banco: `1 de 20 capas vivas se mueven sin señal`, y no dibujaba
                //  ruido: seguia sonando. Se congela lo que ENTRA mientras entra
                //  algo, que ademas es lo que un pedal de freeze hace con el pie
                //  encima.
                //  efectos#apagado: cada uno se vuelve a mirar al llegarle su turno; la foto de arriba no veia lo que el de delante le pasaba y la cadena se cortaba.
                bool carVivo[6] = { live (kFxRng), live (kFxPit), live (kFxWid),
                                          live (kFxExc), live (kFxTrn), live (kFxFrz) };

                // --- RNG: modulador en anillo. ----------------------------------
                //
                //  Su oscilador NO es un `Lfo`: `ponPaso` acota a 40 Hz a proposito
                //  y aqui el recorrido llega a 4 kHz. Lo que se reutiliza es la
                //  FORMA -`Lfo::valorEn`, la misma que dibuja el visor-, que es
                //  para lo que nacio estatica.
                {
                    const int c = carDe (kFxRng);
                    carVivo[c] = live (kFxRng);
                    const float an = juce::jlimit (0.0f, 1.0f,
                                       P (kFxRng, 1));
                    I.smRngAnillo += (carVivo[c] ? 0.0f : kBlockC) * (an - I.smRngAnillo);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.

                    if (carVivo[c] && ! I.carWasActive[(size_t) c]) I.rngFase = 0.0f;
                    I.carWasActive[(size_t) c] = carVivo[c];

                    if (carVivo[c])
                    {
                        const float hz   = juce::jlimit (20.0f, 4000.0f,
                                             P (kFxRng, 0));
                        const float paso = hz / fsF;
                        //  efectos#nivel: el anillo se escala a la potencia de la entrada; sin esto encenderlo bajaba 4 dB.
                        for (int i = 0; i < numSamples; ++i)
                        {
                            I.smRngAnillo += kSamp * (an - I.smRngAnillo);
                            const float ani = I.smRngAnillo;
                            const float pot = 0.25f * (1.0f - ani) * (1.0f - ani) + 0.5f * (0.5f + 0.5f * ani) * (0.5f + 0.5f * ani);
                            const float nrm = 1.0f / std::sqrt (juce::jmax (0.1f, pot));
                            const float p = Lfo::valorEn (I.rngFase);
                            //  ANILLO es lo que separa un anillo de una amplitud
                            //  modulada, que es el mismo aparato con la portadora
                            //  desplazada: a 1 la portadora cruza el cero -el tono
                            //  original desaparece y quedan las dos bandas
                            //  laterales, que es la definicion- y a 0 no lo cruza
                            //  nunca, o sea que el original sigue ahi con un
                            //  temblor encima.
                            const float g = nrm * (ani * p + (1.0f - ani) * (0.5f + 0.5f * p));
                            for (int ch = 0; ch < chans; ++ch)
                                fxBus[busIdx (kFxRng)].getWritePointer (ch, startSample)[i] *= g;

                            I.rngFase += paso;
                            if (I.rngFase >= 1.0f) I.rngFase -= 1.0f;
                        }
                        returnBus (kFxRng);
                    }
                }

                // --- PIT: afinador por granos, con DOS cabezas. -----------------
                //
                //  Una sola cabeza da un salto audible cada vez que da la vuelta
                //  -eso es un glitch y no un afinador-. Las dos van desfasadas
                //  MEDIO grano y se cruzan con una ventana de Hann, que sumada a
                //  si misma medio periodo mas alla vale exactamente uno: la
                //  costura no cambia el nivel.
                {
                    const int c = carDe (kFxPit);
                    carVivo[c] = live (kFxPit);
                    const float semis = juce::jlimit (-12.0f, 12.0f,
                                          P (kFxPit, 0));
                    I.smPitSemis += kBlockC * (semis - I.smPitSemis);

                    if (carVivo[c] && ! I.carWasActive[(size_t) c]) { I.pitLine.reset(); I.pitFase = 0.0f; I.pitOff[0] = I.pitOff[1] = 0.0f; }
                    I.carWasActive[(size_t) c] = carVivo[c];

                    if (carVivo[c])
                    {
                        const float ratio = std::pow (2.0f, I.smPitSemis / 12.0f);
                        const float granT = juce::jlimit (0.010f, (float) kPitGranoMax,
                                              P (kFxPit, 1) * 0.001f) * fsF;
                        //  efectos#pit: el grano se desliza muestra a muestra; a saltos, la cabeza saltaba con el.
                        const float gran0 = I.smPitGran < 0.0f ? granT : I.smPitGran;
                        const float gran1 = gran0 + kBlockC * (granT - gran0);
                        I.smPitGran = gran1;
                        const float inv = 1.0f / (float) juce::jmax (1, numSamples);

                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float gran = gran0 + (gran1 - gran0) * (float) (i + 1) * inv;
                            //  El retardo avanza a `1 - ratio` por muestra: la fuente
                            //  se recorre a `ratio`, que es la definicion de afinar.
                            const float dp = (1.0f - ratio) / juce::jmax (1.0f, gran);
                            const float pA = I.pitFase;
                            const float pB = (I.pitFase >= 0.5f) ? I.pitFase - 0.5f : I.pitFase + 0.5f;
                            //  Hann por cabeza. La de atras entra mientras la de
                            //  delante sale, y las dos suman uno.
                            const float wA = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * pA);
                            const float wB = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * pB);

                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = fxBus[busIdx (kFxPit)].getWritePointer (ch, startSample);
                                const float x = w[i];
                                I.pitLine.pushSample (ch, std::isfinite (x) ? x : 0.0f);
                                I.pitLine.setDelay (juce::jmax (1.0f, 1.0f + pA * gran + I.pitOff[0]));
                                const float a = I.pitLine.popSample (ch, -1.0f, false);
                                I.pitLine.setDelay (juce::jmax (1.0f, 1.0f + pB * gran + I.pitOff[1]));
                                const float b = I.pitLine.popSample (ch, -1.0f, true);
                                const float y = wA * a + wB * b;
                                w[i] = std::isfinite (y) ? y : 0.0f;
                            }

                            I.pitFase += dp;
                            while (I.pitFase >= 1.0f) I.pitFase -= 1.0f;
                            while (I.pitFase <  0.0f) I.pitFase += 1.0f;

                            //  efectos#pit: la cabeza que vuelve a empezar (peso cero) se cala en fase con la otra; desfasadas, la suma trinaba.
                            const float qA = I.pitFase, qB = qA >= 0.5f ? qA - 0.5f : qA + 0.5f;
                            const int nueva = std::abs (qA - pA) > 0.5f ? 0 : (std::abs (qB - pB) > 0.5f ? 1 : -1);
                            if (nueva >= 0)
                            {
                                const float qn = nueva == 0 ? qA : qB, qo = nueva == 0 ? qB : qA;
                                const float dn = 1.0f + qn * gran, dOtra = 1.0f + qo * gran + I.pitOff[1 - nueva];
                                const int rango = juce::jmin ((int) (gran * 0.25f), (int) (0.012f * fsF));
                                const int largo = juce::jmin (128, juce::jmax (16, (int) (gran * 0.25f)));
                                const int base = (int) dOtra;
                                const int l0 = (int) std::lround (dn);
                                const auto corr = [&] (int o, int paso)
                                {
                                    float cc = 0.0f;
                                    for (int ch = 0; ch < chans; ++ch)
                                        for (int j = 0; j < largo; j += paso)
                                            cc += I.pitLine.atras (ch, base + j) * I.pitLine.atras (ch, l0 + o + j);
                                    return cc;
                                };
                                //  pit#coste: de cuatro en cuatro a trazo grueso y luego fino alrededor; la busqueda entera costaba 74k MAC en una muestra.
                                float mejor = -1.0e30f; int mejorO = 0;
                                for (int o = 0; o <= rango; o += 4)
                                    if (const float cc = corr (o, 4); cc > mejor) { mejor = cc; mejorO = o; }
                                const int grueso = mejorO;
                                mejor = -1.0e30f;
                                for (int o = juce::jmax (0, grueso - 3); o <= juce::jmin (rango, grueso + 3); ++o)
                                    if (const float cc = corr (o, 2); cc > mejor) { mejor = cc; mejorO = o; }
                                I.pitOff[nueva] = (float) mejorO + (dOtra - (float) base) - (dn - std::round (dn));
                            }
                        }
                        returnBus (kFxPit);
                    }
                }

                // --- WID: ancho estereo con los graves en MONO. -----------------
                //
                //  `Estereo::ancho` es la misma funcion que usa un pad, que es por
                //  lo que salio de las dos copias en linea de `Voice.h`. Lo que
                //  esta etapa anade es el CRUCE: sin el, abrir el ancho de una
                //  mezcla con bajo desplaza el bajo, y el sub es lo unico que no
                //  puede moverse -en un sistema grande es mono por construccion-.
                {
                    const int c = carDe (kFxWid);
                    carVivo[c] = live (kFxWid);
                    const float anc = juce::jlimit (0.0f, 2.0f,
                                        P (kFxWid, 0));
                    I.smWidAncho += kBlockC * (anc - I.smWidAncho);

                    if (carVivo[c] && ! I.carWasActive[(size_t) c])
                    {
                        for (auto& fila : I.widAlta) for (auto& st : fila) st = {};
                        for (auto& fila : I.widBaja) for (auto& st : fila) st = {};
                    }
                    I.carWasActive[(size_t) c] = carVivo[c];

                    if (carVivo[c] && chans > 1)
                    {
                        const auto cr = Dinamica::cruceEn (
                            P (kFxWid, 1), systemSampleRate);
                        float* w0 = fxBus[busIdx (kFxWid)].getWritePointer (0, startSample);
                        float* w1 = fxBus[busIdx (kFxWid)].getWritePointer (1, startSample);

                        for (int i = 0; i < numSamples; ++i)
                        {
                            float bL = 0.0f, aL = 0.0f, bR = 0.0f, aR = 0.0f;
                            Dinamica::cruza (w0[i], I.widAlta[0], I.widBaja[0], cr.a1, cr.a2, cr.a3, cr.k, bL, aL);
                            Dinamica::cruza (w1[i], I.widAlta[1], I.widBaja[1], cr.a1, cr.a2, cr.a3, cr.k, bR, aR);
                            //  El grave se suma a mono ANTES de nada; el agudo es
                            //  el unico que se abre.
                            const float mono = 0.5f * (bL + bR);
                            Estereo::ancho (aL, aR, I.smWidAncho);
                            w0[i] = mono + aL;
                            w1[i] = mono + aR;
                        }
                        returnBus (kFxWid);
                    }
                    else if (carVivo[c])
                    {
                        //  Una fuente MONO no tiene lado que abrir ni cerrar, que
                        //  es la misma regla que ya tiene el ancho de un pad.
                        returnBus (kFxWid);
                    }
                }

                // --- EXC: excitador de agudos. ----------------------------------
                //
                //  El MISMO cruce, y el mismo argumento que el de-esser: se satura
                //  la banda alta SOLA y se vuelve a sumar con la baja intacta.
                //  Saturar la mezcla entera es DRV, que ya existe.
                {
                    const int c = carDe (kFxExc);
                    carVivo[c] = live (kFxExc);
                    const float fue = juce::jlimit (0.0f, 1.0f,
                                        P (kFxExc, 1));
                    I.smExcFuerza += kBlockC * (fue - I.smExcFuerza);

                    if (carVivo[c] && ! I.carWasActive[(size_t) c])
                    {
                        for (auto& fila : I.excAlta) for (auto& st : fila) st = {};
                        for (auto& fila : I.excBaja) for (auto& st : fila) st = {};
                        I.excGrave[0] = I.excGrave[1] = I.excEnv[0] = I.excEnv[1] = 0.0f;
                    }
                    I.carWasActive[(size_t) c] = carVivo[c];

                    if (carVivo[c])
                    {
                        const auto cr = Dinamica::cruceEn (
                            P (kFxExc, 0), systemSampleRate);
                        //  Los armonicos que salen son lo que se anade; el nivel de la
                        //  banda BAJA no se toca, que es lo que separa un
                        //  excitador de una distorsion.
                        const float gHp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * P (kFxExc, 0) / (float) systemSampleRate);
                        const float kEnv = 1.0f - std::exp (-1.0f / (0.02f * (float) systemSampleRate));
                        //  efectos#exc: los armonicos a 0.1 de la banda alta no se oian; los presets salian iguales que el efecto apagado.
                        constexpr float kExcArm = 1.5f;

                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = fxBus[busIdx (kFxExc)].getWritePointer (ch, startSample);
                            for (int i = 0; i < numSamples; ++i)
                            {
                                float b = 0.0f, a = 0.0f;
                                Dinamica::cruza (w[i], I.excAlta[ch], I.excBaja[ch],
                                                 cr.a1, cr.a2, cr.a3, cr.k, b, a);
                                //  efectos#exc: Chebyshev sobre la banda sin saturar y con la amplitud eficaz; el pico rizaba y sus productos plegaban.
                                I.excEnv[ch] += kEnv * (a * a - I.excEnv[ch]);
                                const float env = std::sqrt (2.0f * I.excEnv[ch]) + 1.0e-6f;
                                const float x = juce::jlimit (-1.0f, 1.0f, a / env);   // exc#armonicos: Chebyshev, la 2a y la 3a sin tocar la propia nota
                                const float t2 = env * (2.0f * x * x - 1.0f);
                                const float t3 = env * x * (4.0f * x * x - 3.0f);
                                I.excGrave[ch] += gHp * (t2 - I.excGrave[ch]);
                                const float y = b + a + I.smExcFuerza * (kExcArm * (t2 - I.excGrave[ch]) - kExcArm * t3);   // suma armonicos, no resta el agudo (audio-dsp#17)
                                w[i] = std::isfinite (y) ? y : 0.0f;
                            }
                        }
                        returnBus (kFxExc);
                    }
                }

                // --- TRN: moldeador de transitorios. ----------------------------
                //
                //  DOS seguidores de envolvente y su DIFERENCIA. El rapido sube
                //  con el golpe y el lento no llega, asi que mientras dura el
                //  ataque el rapido va por encima; en la cola es al reves. Por eso
                //  un solo mando no bastaria: son dos tramos distintos del mismo
                //  sonido y cada uno tiene el suyo.
                //
                //  Y ENLAZADOS, o sea sobre el maximo de los dos canales: con un
                //  detector por canal el lado que pega sube y el otro se queda, y
                //  la imagen estereo se mueve con cada golpe. Es la misma leccion
                //  que la deteccion de `Dinamica`.
                {
                    const int c = carDe (kFxTrn);
                    carVivo[c] = live (kFxTrn);
                    const float at = juce::jlimit (-1.0f, 1.0f,
                                       P (kFxTrn, 0));
                    const float ca = juce::jlimit (-1.0f, 1.0f,
                                       P (kFxTrn, 1));
                    I.smTrnAtaque += kBlockC * (at - I.smTrnAtaque);
                    I.smTrnCaida  += kBlockC * (ca - I.smTrnCaida);

                    if (carVivo[c] && ! I.carWasActive[(size_t) c]) I.trnRapido = I.trnLento = 0.0f;
                    I.carWasActive[(size_t) c] = carVivo[c];

                    if (carVivo[c])
                    {
                        //  Los cuatro coeficientes salen de `Dinamica::coefDe`, que
                        //  es la misma cuenta que usan los cuatro de dinamica: una
                        //  constante de tiempo escrita dos veces son dos reglas.
                        const float aRap = Dinamica::coefDe (1.0f,   systemSampleRate);
                        const float rRap = Dinamica::coefDe (juce::jlimit (5.0f, 200.0f, P (kFxTrn, 4)), systemSampleRate);
                        const float aLen = Dinamica::coefDe (35.0f,  systemSampleRate);
                        const float rLen = Dinamica::coefDe (juce::jlimit (50.0f, 2000.0f, P (kFxTrn, 5)), systemSampleRate);

                        float* w0 = fxBus[busIdx (kFxTrn)].getWritePointer (0, startSample);
                        float* w1 = (chans > 1) ? fxBus[busIdx (kFxTrn)].getWritePointer (1, startSample) : w0;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float pico = juce::jmax (std::abs (w0[i]), std::abs (w1[i]));
                            I.trnRapido = (pico > I.trnRapido) ? aRap * I.trnRapido + (1.0f - aRap) * pico
                                                           : rRap * I.trnRapido + (1.0f - rRap) * pico;
                            I.trnLento  = (pico > I.trnLento)  ? aLen * I.trnLento  + (1.0f - aLen) * pico
                                                           : rLen * I.trnLento  + (1.0f - rLen) * pico;

                            const float dif = juce::Decibels::gainToDecibels (I.trnRapido, -100.0f)
                                            - juce::Decibels::gainToDecibels (I.trnLento,  -100.0f);
                            //  Positiva es ataque y negativa es cola, asi que cada
                            //  mando actua sobre SU tramo y en el otro vale cero.
                            const float dB = juce::jlimit (-18.0f, 18.0f,
                                                I.smTrnAtaque * juce::jmax (0.0f,  dif)
                                              + I.smTrnCaida  * juce::jmax (0.0f, -dif));
                            const float g = juce::Decibels::decibelsToGain (dB);
                            for (int ch = 0; ch < chans; ++ch)
                                fxBus[busIdx (kFxTrn)].getWritePointer (ch, startSample)[i] *= g;
                        }
                        returnBus (kFxTrn);
                    }
                }

                // --- FRZ: congelador. -------------------------------------------
                //
                //  CAPTURA EN EL FLANCO y despues da vueltas. Es lo unico que
                //  «congelar» puede significar: capturar continuamente seria un
                //  retardo, y capturar al cerrar seria capturar lo que ya no esta.
                //  El flanco ya existe para limpiar estado y aqui ademas ARMA.
                //
                //  Y SUAVE es el cruce de la costura, que es la misma leccion que
                //  el bucle de un instrumento: un bucle sin fundido chasquea en
                //  cada vuelta, y aqui la vuelta llega ocho veces por segundo.
                {
                    const int c = carDe (kFxFrz);
                    carVivo[c] = live (kFxFrz);
                    const float suave = juce::jlimit (0.0f, 1.0f,
                                          P (kFxFrz, 1));
                    I.smFrzSuave += kBlockC * (suave - I.smFrzSuave);

                    if (carVivo[c] && ! I.carWasActive[(size_t) c])
                    {
                        I.frzEscritas = 0;
                        I.frzLee      = 0.0f;
                        I.frzLlena    = false;
                        I.frzOyo      = false;
                        I.frzPrimera  = true;
                        I.frzCruce    = 0;
                        I.frzLargo    = juce::jlimit (1, (int) I.frzVent[0].size() - 1,
                                        (int) (fsF * juce::jlimit (0.020f, (float) kFrzVentanaMax,
                                                 P (kFxFrz, 0) * 0.001f)));
                    }
                    I.carWasActive[(size_t) c] = carVivo[c];

                    //  Y SIN NADA QUE ENTRE, EL BUS SE APAGA — que es lo unico de
                    //  los seis que no se apagaria solo.
                    //
                    //  Un congelador que da vueltas escribe en su propio bus, asi
                    //  que `returnBus` deja `busRinging` puesto por su propia
                    //  salida y `live` vuelve a ser cierto: el efecto no se apaga
                    //  NUNCA —ni cerrando el envio, ni parando la maquina— y el bus
                    //  se queda vivo para siempre con su coste por bloque. Lo canto
                    //  el banco, y no dibujaba ruido: seguia sonando. Se congela lo
                    //  que ENTRA mientras entra algo, que ademas es lo que un pedal
                    //  de freeze hace con el pie encima.
                    //
                    //  Y se DEVUELVE el bus vacio en vez de saltarse la etapa: sin
                    //  eso `busRinging` se queda en el valor de la ultima vuelta y
                    //  el bus no muere, que es el mismo fallo por la puerta de
                    //  atras. Ademas es lo que escribe el silencio en el anillo del
                    //  visor.
                    if (carVivo[c] && ! busFed[busIdx (kFxFrz)])
                    {
                        I.carWasActive[(size_t) c] = false;
                        returnBus (kFxFrz);
                    }
                    else if (carVivo[c])
                    {
                        //  El cruce mide como mucho un cuarto de la ventana: mas
                        //  alla el trozo que se oye dos veces es mayor que el que
                        //  se oye una y deja de ser un bucle.
                        const int cruceNuevo = juce::jlimit (1, I.frzLargo / 4,
                                            (int) (I.smFrzSuave * (float) I.frzLargo * 0.25f) + 1);
                        //  efectos#frz: el fundido se fija por vuelta; cambiarlo a media vuelta movia la costura.
                        if (! I.frzLlena || I.frzCruce < 1) I.frzCruce = cruceNuevo;
                        const int cruce = I.frzCruce;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = fxBus[busIdx (kFxFrz)].getWritePointer (ch, startSample);
                                const float x = std::isfinite (w[i]) ? w[i] : 0.0f;

                                if (! I.frzLlena)
                                {
                                    I.frzVent[(size_t) ch][(size_t) I.frzEscritas] = x;
                                    w[i] = x;
                                    if (std::abs (x) > 1.0e-5f && ! I.frzOyo)
                                    {
                                        //  efectos#frz: la entrada tarda ~100 ms en abrirse del todo; grabar antes metia esa rampa en cada vuelta.
                                        I.frzOyo = true;
                                        I.frzEspera = (int) (0.1f * fsF);
                                    }
                                }
                                else
                                {
                                    const int p = (int) I.frzLee;
                                    float y = I.frzVent[(size_t) ch][(size_t) p];
                                    //  El final se cruza con el principio: en la
                                    //  costura las dos mitades son la MISMA
                                    //  ventana, asi que no hay salto.
                                    //  efectos#frz: la primera vuelta entra fundiendose con lo vivo, y las demas siguen en `cruce`.
                                    if (I.frzPrimera && p < cruce)
                                    {
                                        const float t = cosenoDe ((float) (p + 1) / (float) (cruce + 1));
                                        y = (1.0f - t) * x + t * y;
                                    }
                                    else if (p >= I.frzLargo - cruce)
                                    {
                                        const float t = cosenoDe ((float) (p - (I.frzLargo - cruce)) / (float) cruce);
                                        y = (1.0f - t) * y + t * I.frzVent[(size_t) ch][(size_t) (p - (I.frzLargo - cruce))];
                                    }
                                    w[i] = y;
                                }
                            }

                            //  Y LA CAPTURA NO EMPIEZA HASTA QUE LLEGA SEÑAL.
                            //
                            //  El flanco ARMA y el primer sonido llena, que no es
                            //  lo mismo: un envio se abre antes de que suene nada
                            //  -en la app, tocando la ranura entre dos golpes; en
                            //  el banco, los treinta bloques de asentado- y sin
                            //  esta guarda el congelador captura SILENCIO y lo da
                            //  vueltas para siempre. Lo canto la primera corrida:
                            //  `al segundo 0.00000` con la etapa entera correcta.
                            if (! I.frzLlena && I.frzOyo && I.frzEspera > 0)
                                --I.frzEspera;
                            else if (! I.frzLlena && I.frzOyo)
                            {
                                if (++I.frzEscritas >= I.frzLargo)
                                {
                                    I.frzLlena = true; I.frzEscritas = I.frzLargo;
                                    I.frzLargo = frzCostura (I.frzVent, I.frzLargo, cruce, chans, fsF);
                                    I.frzVuelta = I.frzLargo - cruce;
                                }
                            }
                            else if (I.frzLlena)
                            {
                                I.frzLee += 1.0f;
                                if (I.frzLee >= (float) I.frzLargo)
                                {
                                    I.frzLee = juce::jmax (0.0f, I.frzLee + (float) (cruce - I.frzLargo));
                                    I.frzPrimera = false;
                                    I.frzCruce = juce::jlimit (1, I.frzEscritas / 4,
                                                   (int) (I.smFrzSuave * (float) I.frzEscritas * 0.25f) + 1);
                                    //  efectos#frz: la vuelta medida por la costura se conserva; con otro fundido, el bucle cambiaba de largo y de fase.
                                    I.frzLargo = juce::jmin (I.frzEscritas, I.frzVuelta + I.frzCruce);
                                    I.frzCruce = juce::jmin (I.frzCruce, I.frzLargo - I.frzVuelta);
                                }
                            }
                        }
                        returnBus (kFxFrz);
                    }
                }
            }

            // --- 7f. WAH Y OCT. ------------------------------------------
            //
            //  Los dos SUSTITUYEN y los dos son de CANAL, como los dieciseis de
            //  arriba. Van en su propio bloque y no dentro del de caracter
            //  porque no comparten con ellos ni una pieza: `carVivo` es un array
            //  de seis y meterlos ahi seria un array de ocho con dos filas que
            //  no significan lo que dice el comentario de encima.
            {
                const float kBlockC = kBlock;

                // --- WAH: la banda que la abre lo que entra. -------------
                //
                //  Es el unico de los veintitres cuyo mando lo mueve la SEÑAL.
                //  Un wah de LFO seria FLT con un barrido automatico -o sea lo
                //  que FLT ya hace, con un mando distinto- y lo que separa un
                //  auto-wah de eso es que responde a como tocas: cada golpe abre
                //  su propia vocal, que es por lo que suena a funk en una caja y
                //  no en un colchon.
                //
                //  Y ES UNA BANDA Y NO UN PASO BAJO, que es la otra mitad: lo
                //  que hace la vocal es que por debajo del centro tambien cae.
                //  Con un paso bajo barrido saldria un filtro barrido, que es
                //  FLT otra vez.
                {
                    const bool vivo = live (kFxWah);
                    const float se = juce::jlimit (0.0f, 1.0f, P (kFxWah, 0));
                    const float ba = juce::jlimit (200.0f, 1200.0f, P (kFxWah, 1));
                    I.smWahSens += kBlockC * (se - I.smWahSens);
                    I.smWahBase += kBlockC * (ba - I.smWahBase);

                    //  El flanco limpia el filtro Y el seguidor: sin el, al
                    //  reabrirlo la banda arranca donde la dejo la vez anterior
                    //  y el primer golpe suena con el barrido de hace un minuto.
                    if (vivo && ! I.wahWasActive)
                    {
                        I.wahEnv = 0.0f;
                        I.wahSt[0] = {};
                        I.wahSt[1] = {};
                    }
                    I.wahWasActive = vivo;

                    if (vivo)
                    {
                        //  Los dos coeficientes salen de `Dinamica::coefDe`, que
                        //  es la misma cuenta que usan los cuatro de dinamica y
                        //  el moldeador de transitorios: una constante de tiempo
                        //  escrita dos veces son dos reglas. Cinco milisegundos
                        //  de ataque -el wah tiene que llegar con el golpe- y
                        //  ochenta de caida, que es lo que dura la vocal.
                        const float aEnv = Dinamica::coefDe (5.0f,  systemSampleRate);
                        const float rEnv = Dinamica::coefDe (juce::jlimit (10.0f, 1000.0f, P (kFxWah, 5)), systemSampleRate);
                        const float wahQ = juce::jlimit (0.7f, 12.0f, P (kFxWah, 4));

                        float* w0 = fxBus[busIdx (kFxWah)].getWritePointer (0, startSample);
                        float* w1 = (chans > 1) ? fxBus[busIdx (kFxWah)].getWritePointer (1, startSample) : w0;
                        float hz = I.smWahBase;
                        const float wahG = bandaCompensa (wahQ);
                        if (I.wahG < 0.0f) I.wahG = wahG;
                        if (I.smWahQ < 0.0f) I.smWahQ = wahQ;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            //  ENLAZADO sobre el maximo de los dos canales, por
                            //  lo mismo que la deteccion de `Dinamica`: con un
                            //  seguidor por canal el lado que pega abre su banda
                            //  y el otro no, y el barrido se oye desplazandose.
                            const float pico = juce::jmax (std::abs (w0[i]), std::abs (w1[i]));
                            I.wahEnv = (pico > I.wahEnv) ? aEnv * I.wahEnv + (1.0f - aEnv) * pico
                                                         : rEnv * I.wahEnv + (1.0f - rEnv) * pico;

                            I.wahG += kSamp * (wahG - I.wahG);
                            I.smWahQ += kSamp * (wahQ - I.smWahQ);
                            hz = wahCentro (I.smWahBase, I.smWahSens, I.wahEnv);
                            const auto c = Dinamica::polosEn (hz, 1.0f / I.smWahQ, systemSampleRate);

                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = fxBus[busIdx (kFxWah)].getWritePointer (ch, startSample);
                                float lp = 0.0f, hp = 0.0f, bp = 0.0f;
                                Dinamica::svf (w[i], I.wahSt[ch], c.a1, c.a2, c.a3, c.k, lp, hp, bp);
                                //  Por `k`, o sea por 1/Q: la banda de un SVF
                                //  sale con pico Q y el visor la dibuja
                                //  normalizada a uno. Sin esto el efecto sonaria
                                //  diez decibelios por encima de lo que dibuja.
                                w[i] = bp * c.k * I.wahG;
                            }
                        }
                        //  Donde quedo la banda, para la capa viva del visor.
                        I.wahHz.store (hz, std::memory_order_relaxed);
                        returnBus (kFxWah);
                    }
                }

                // --- OCT: rectificador y divisor, no un remuestreo. ------
                //
                //  Esto NO es PIT con el mando en -12. Un afinador granular lee
                //  la linea a otra velocidad y conserva el timbre; un octavador
                //  de pedal hace dos cosas que no se parecen a eso: RECTIFICA la
                //  onda entera -lo que dobla la frecuencia y se lleva la
                //  fundamental por delante- y DIVIDE por flanco, que es un
                //  cuadrado clavado a la mitad. Dos algoritmos y dos sonidos.
                //
                //  Y LA ENTRADA ES LA SUMA MONO. Un octavador necesita UNA
                //  fundamental que seguir: con un biestable por canal, dos
                //  cruces por cero que no coinciden dan dos cuadrados en
                //  contrafase y una imagen que baila con cada nota. Es la misma
                //  leccion que la deteccion enlazada de `Dinamica`, llevada al
                //  extremo que un conmutador duro obliga.
                {
                    const bool vivo = live (kFxOct);
                    const float ar = juce::jlimit (0.0f, 1.0f, P (kFxOct, 0));
                    const float ab = juce::jlimit (0.0f, 1.0f, P (kFxOct, 1));
                    I.smOctArriba += (vivo ? 0.0f : kBlockC) * (ar - I.smOctArriba);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.
                    I.smOctAbajo  += (vivo ? 0.0f : kBlockC) * (ab - I.smOctAbajo);

                    if (vivo && ! I.octWasActive) I.oct = {};
                    I.octWasActive = vivo;

                    if (vivo)
                    {
                        //  El detector filtra a un cuarto de milisegundo -unos
                        //  640 Hz-, que es donde vive la fundamental de un bajo
                        //  o de una linea grave. Los dos seguidores, por
                        //  `Dinamica::coefDe` como todo lo demas.
                        const float cLp = 1.0f - Dinamica::coefDe (0.25f, systemSampleRate);
                        const float aEnv = Dinamica::coefDe (2.0f,  systemSampleRate);
                        const float rEnv = Dinamica::coefDe (40.0f, systemSampleRate);

                        float* w0 = fxBus[busIdx (kFxOct)].getWritePointer (0, startSample);
                        float* w1 = (chans > 1) ? fxBus[busIdx (kFxOct)].getWritePointer (1, startSample) : w0;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            I.smOctArriba += kSamp * (ar - I.smOctArriba);
                            I.smOctAbajo  += kSamp * (ab - I.smOctAbajo);
                            const float mono = 0.5f * (w0[i] + w1[i]);
                            const float y = octava (mono, I.oct, I.smOctArriba, I.smOctAbajo,
                                                    cLp, aEnv, rEnv, (float) systemSampleRate);
                            for (int ch = 0; ch < chans; ++ch)
                                fxBus[busIdx (kFxOct)].getWritePointer (ch, startSample)[i] = y;
                        }
                        returnBus (kFxOct);
                    }
                }
            }

            // --- 7g. LOS CINCO INSERTOS QUE CIERRAN EL REPARTO. -----------
            //
            //  FRM, FLD, ROT, DUC y REP. Los cinco SUSTITUYEN y los cinco son
            //  de su canal, asi que su sitio es este. Bloque propio por lo
            //  mismo que 7f: no comparten estado con los de arriba, y meterlos
            //  dentro seria un array de banderas que ya no dice lo que su
            //  comentario promete.
            {
                const float kBlockG = kBlock;

                // --- FRM: la vocal. -------------------------------------
                //
                //  Dos bandas y no un paso banda barrido: lo que hace que suene
                //  a alguien y no a un filtro es que hay DOS resonancias y su
                //  distancia cambia con la vocal. Con una sola sale WAH.
                //
                //  El mando barre ENTRE las cinco -ver `frmHz`- y no salta: el
                //  salto se oye como cinco ajustes y el barrido como una boca.
                {
                    const bool vivo = live (kFxFrm);
                    const float vo = juce::jlimit (0.0f, 1.0f, P (kFxFrm, 0));
                    const float re = juce::jlimit (0.3f, 4.0f, P (kFxFrm, 1));
                    I.smFrmVocal += kBlockG * (vo - I.smFrmVocal);
                    I.smFrmReso  += kBlockG * (re - I.smFrmReso);

                    if (vivo && ! I.frmWasActive)
                    {
                        for (int ch = 0; ch < 2; ++ch) { I.frmUno[ch] = {}; I.frmDos[ch] = {}; }
                        I.frmC0 = false;
                    }
                    I.frmWasActive = vivo;

                    if (vivo)
                    {
                        float f1 = 0.0f, f2 = 0.0f;
                        frmHz (I.smFrmVocal, f1, f2);
                        const auto c1 = Dinamica::polosEn (f1, 1.0f / I.smFrmReso, systemSampleRate);
                        const auto c2 = Dinamica::polosEn (f2, 1.0f / I.smFrmReso, systemSampleRate);
                        //  efectos#frm: los coeficientes se deslizan dentro del bloque; a saltos, mover la RESO chasqueaba.
                        const auto p1 = I.frmC0 ? I.frmUlt[0] : c1;
                        const auto p2 = I.frmC0 ? I.frmUlt[1] : c2;
                        I.frmUlt[0] = c1; I.frmUlt[1] = c2; I.frmC0 = true;
                        const float inv = 1.0f / (float) juce::jmax (1, numSamples);
                        const float frmG = bandaCompensa (I.smFrmReso, kFrmSuma2);
                        const float frmG0 = I.frmG < 0.0f ? frmG : I.frmG;
                        I.frmG = frmG;
                        auto mezcla = [] (const Dinamica::Cruce& a, const Dinamica::Cruce& b, float t) noexcept
                        {
                            return Dinamica::Cruce { a.a1 + t * (b.a1 - a.a1), a.a2 + t * (b.a2 - a.a2),
                                                     a.a3 + t * (b.a3 - a.a3), a.k  + t * (b.k  - a.k) };
                        };

                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = fxBus[busIdx (kFxFrm)].getWritePointer (ch, startSample);
                            for (int i = 0; i < numSamples; ++i)
                            {
                                const float t = (float) (i + 1) * inv;
                                const auto q1 = mezcla (p1, c1, t), q2 = mezcla (p2, c2, t);
                                float lp = 0.0f, hp = 0.0f, b1 = 0.0f, b2 = 0.0f;
                                Dinamica::svf (w[i], I.frmUno[ch], q1.a1, q1.a2, q1.a3, q1.k, lp, hp, b1);
                                Dinamica::svf (w[i], I.frmDos[ch], q2.a1, q2.a2, q2.a3, q2.k, lp, hp, b2);
                                //  Por `k`, o sea por 1/Q, igual que WAH: la
                                //  banda de un SVF sale con pico Q y sin esto el
                                //  efecto sonaria muy por encima de lo que
                                //  dibuja. El segundo formante pesa menos que el
                                //  primero, que es lo que mide una voz.
                                w[i] = (b1 * q1.k + 0.62f * b2 * q2.k) * (frmG0 + t * (frmG - frmG0));
                            }
                        }
                        returnBus (kFxFrm);
                    }
                }

                // --- FLD: el plegador. ----------------------------------
                //
                //  NO ES DRV CON MAS GANANCIA. Un recortador aplana lo que pasa
                //  del techo -y a partir de ahi todo suena igual de fuerte-;
                //  un plegador lo REFLEJA hacia dentro, asi que subir el mando
                //  no satura mas: cambia el timbre entero, y por eso es lo que
                //  se usa en sintesis y no en una mesa.
                //
                //  El pliegue es un triangulo exacto -`x` reflejado en +-1- y
                //  se hace con un `floor` y un `abs`, sin una sola
                //  transcendental por muestra.
                {
                    const bool vivo = live (kFxFld);
                    const float pl = juce::jlimit (0.0f, 1.0f, P (kFxFld, 0));
                    const float to = juce::jlimit (200.0f, 20000.0f, P (kFxFld, 1));
                    I.smFldPliegue += kBlockG * (pl - I.smFldPliegue);
                    I.smFldTono    += kBlockG * (to - I.smFldTono);

                    if (vivo && ! I.fldWasActive)
                        { I.fldLp[0] = I.fldLp[1] = 0.0f;
                          I.fldOs[0].limpia(); I.fldOs[1].limpia(); }
                    const bool fldRecien = vivo && ! I.fldWasActive;   // calidad#
                    I.fldWasActive = vivo;

                    if (vivo)
                    {
                        //  De uno a ocho pliegues. Con ganancia uno no dobla
                        //  nada -el triangulo es la identidad en +-1- asi que el
                        //  mando a cero deja la señal como estaba, que es lo que
                        //  un mando a cero tiene que hacer.
                        const float g = fldGanancia (I.smFldPliegue);
                        const bool  fld1x = carril1x (kFxFld, I.fld1x, fldRecien);   // calidad#
                        const float cLp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                                           * I.smFldTono / (float) systemSampleRate);

                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = fxBus[busIdx (kFxFld)].getWritePointer (ch, startSample);
                            auto& os = I.fldOs[ch];
                            for (int i = 0; i < numSamples; ++i)
                            {
                                const auto cur = [g] (float v) noexcept { return pliega (v, g); };
                                const float y = fld1x ? Sobre2x::pasoA1x (os, w[i], cur)
                                                      : Sobre2x::paso    (os, w[i], cur);
                                I.fldLp[ch] += cLp * (y - I.fldLp[ch]);
                                w[i] = I.fldLp[ch];
                            }
                        }
                        returnBus (kFxFld);
                    }
                }

                // --- ROT: la bocina y el tambor. ------------------------
                //
                //  NO ES TRM CON PANORAMICA. Lo que hace que una Leslie suene a
                //  Leslie es que son DOS altavoces: la bocina de arriba lleva
                //  los agudos y gira rapido, el tambor de abajo lleva los graves
                //  y gira mas despacio -ver `kRotTambor`-, asi que el sonido se
                //  descompone en dos capas que no van juntas. Con un solo
                //  altavoz saldria un balanceo entero, que es TRM y WID a la vez
                //  y ya se puede hacer con lo que hay.
                //
                //  El cruce es el MISMO Linkwitz-Riley de WID y EXC, que es la
                //  tercera vez que sirve.
                {
                    const bool vivo = live (kFxRot);
                    const float pr = juce::jlimit (0.0f, 1.0f, P (kFxRot, 1));
                    I.smRotProf += kBlockG * (pr - I.smRotProf);

                    if (vivo && ! I.rotWasActive)
                    {
                        for (auto& fila : I.rotAlta) for (auto& st : fila) st = {};
                        for (auto& fila : I.rotBaja) for (auto& st : fila) st = {};
                    }
                    I.rotWasActive = vivo;

                    if (vivo && chans > 1)
                    {
                        auto fm = pasoMod (canal, kFxRot);
                        float fase = fm.fase;
                        const auto cX = Dinamica::polosEn (kRotCruceHz, juce::MathConstants<float>::sqrt2,
                                                           systemSampleRate);

                        float* w0 = fxBus[busIdx (kFxRot)].getWritePointer (0, startSample);
                        float* w1 = fxBus[busIdx (kFxRot)].getWritePointer (1, startSample);

                        for (int i = 0; i < numSamples; ++i)
                        {
                            const float ang  = juce::MathConstants<float>::twoPi * fase;
                            //  La bocina y el tambor, cada uno a lo suyo y en
                            //  contrafase: cuando una viene, el otro se va.
                            const float gB = std::sin (ang);
                            const float gT = std::sin (ang * kRotTambor
                                                       + juce::MathConstants<float>::pi);

                            for (int ch = 0; ch < 2; ++ch)
                            {
                                float* w = (ch == 0) ? w0 : w1;
                                float lp = 0.0f, hp = 0.0f, bp = 0.0f;
                                Dinamica::svf (w[i], I.rotAlta[ch][0], cX.a1, cX.a2, cX.a3, cX.k, lp, hp, bp);
                                float lp2 = 0.0f, hp2 = 0.0f, bp2 = 0.0f;
                                Dinamica::svf (hp,   I.rotAlta[ch][1], cX.a1, cX.a2, cX.a3, cX.k, lp2, hp2, bp2);
                                const float alta = hp2;

                                float lb = 0.0f, hb = 0.0f, bb = 0.0f;
                                Dinamica::svf (w[i], I.rotBaja[ch][0], cX.a1, cX.a2, cX.a3, cX.k, lb, hb, bb);
                                float lb2 = 0.0f, hb2 = 0.0f, bb2 = 0.0f;
                                Dinamica::svf (lb,   I.rotBaja[ch][1], cX.a1, cX.a2, cX.a3, cX.k, lb2, hb2, bb2);
                                const float baja = lb2;

                                //  El lado decide el signo: la bocina que se
                                //  acerca por la izquierda se aleja por la
                                //  derecha. Es la misma figura que el ancho de
                                //  Kits, sin un solo retardo entre canales.
                                const float lado = (ch == 0) ? 1.0f : -1.0f;
                                w[i] = alta * (1.0f + I.smRotProf * lado * gB)
                                     + baja * (1.0f + 0.60f * I.smRotProf * lado * gT);
                            }
                            fase += fm.paso;
                            if (fase >= 1.0f) fase -= std::floor (fase);
                        }
                        I.rotFase.store (fase, std::memory_order_relaxed);
                        returnBus (kFxRot);
                    }
                }

                // --- DUC: el bombeo. ------------------------------------
                //
                //  Es el sidechain de toda la electronica y no se podia hacer:
                //  ni comprimiendo -CMP baja con lo que ENTRA, no con el compas-
                //  ni con TRM, que sube y baja igual de rapido en las dos
                //  mitades. Lo que hace un bombeo es caer de golpe en el uno y
                //  volver despacio, y eso es una funcion del RELOJ.
                //
                //  Por eso la fase sale de `pasoMod`, exactamente como la de los
                //  cuatro de modulacion: con el enganche al tempo cae en cada
                //  figura, y en libre cae a los hercios que diga el mando.
                //
                //  La forma es fija -cuadratica- y no un mando, por lo mismo que
                //  el ataque y la caida de CMP: con MIX ocupando uno de los tres
                //  no entra, y lo que se pide de un bombeo es cuanto y cada
                //  cuanto, no de que curva.
                {
                    const bool vivo = live (kFxDuc);
                    const float pr = juce::jlimit (0.0f, 1.0f, P (kFxDuc, 1));
                    I.smDucProf += (vivo ? 0.0f : kBlockG) * (pr - I.smDucProf);   // efectos#preset: vivo se alisa por muestra; por bloque el escalon chasquea.
                    I.ducWasActive = vivo;

                    if (vivo)
                    {
                        auto fm = pasoMod (canal, kFxDuc);
                        float fase = fm.fase;
                        float g = 1.0f;

                        //  LA CAIDA DURA DOS MILISEGUNDOS Y NO UNA MUESTRA. En
                        //  fase cero la ganancia pasaba de 1 a 1-prof de una
                        //  muestra a la siguiente, y eso con un tono es un
                        //  chasquido en cada vuelta: medido x24 sobre la
                        //  pendiente del propio tono (auditoria 2026-10,
                        //  audio-dsp#8). Un sidechain de verdad tampoco cae en
                        //  cero: tiene un ataque de un par de milisegundos, que
                        //  de oido sigue siendo «de golpe» y en la onda no deja
                        //  escalon. Se escala la profundidad por `fase / fAtaque`
                        //  hasta llegar a uno, asi que es funcion de la fase
                        //  como todo lo demas y el re-anclaje por bloque no lo
                        //  mueve. Con paso cero la fase no avanza y no hay
                        //  vuelta que suavizar: se deja como estaba.
                        const float invAtaque = (fm.paso > 0.0f)
                            ? 1.0f / (fm.paso * (float) juce::jmax (1.0, 0.002 * systemSampleRate))
                            : 0.0f;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            //  Cae en el uno y vuelve: en fase cero la ganancia
                            //  es 1 - profundidad, y al llegar al final del ciclo
                            //  ha vuelto a uno.
                            const float q = 1.0f - fase;
                            const float caida = (invAtaque > 0.0f) ? juce::jmin (1.0f, fase * invAtaque) : 1.0f;
                            I.smDucProf += kSamp * (pr - I.smDucProf);
                            g = 1.0f - I.smDucProf * caida * q * q;
                            for (int ch = 0; ch < chans; ++ch)
                                fxBus[busIdx (kFxDuc)].getWritePointer (ch, startSample)[i] *= g;
                            fase += fm.paso;
                            if (fase >= 1.0f) fase -= std::floor (fase);
                        }
                        I.ducGan.store (g, std::memory_order_relaxed);
                        returnBus (kFxDuc);
                    }
                }

                // --- REP: el repetidor. ---------------------------------
                //
                //  NO ES FRZ AL TEMPO. El congelador captura UNA vez cuando se
                //  le dice y repite esa ventana para siempre; esto vuelve a
                //  capturar en cada vuelta del reloj, asi que lo que se repite
                //  es siempre lo que acaba de pasar. Es la diferencia entre un
                //  colchon y un tartamudeo.
                //
                //  El mando CANTIDAD dice que parte de la vuelta se repite: a
                //  cero pasa todo de largo -el efecto puesto y sin tocar nada- y
                //  a uno se repite desde el principio. En medio es el gesto que
                //  se usa de verdad: el ultimo tercio del compas repitiendo.
                {
                    const bool vivo = live (kFxRep);
                    const float ca = juce::jlimit (0.0f, 1.0f, P (kFxRep, 1));
                    I.smRepCantidad += kBlockG * (ca - I.smRepCantidad);

                    if (vivo && ! I.repWasActive)
                    {
                        I.repEscritas = 0; I.repLee = 0.0f; I.repFaseAnt = 1.0f;
                        I.repColaN = I.repColaI = 0; I.repRepite = false; I.repTrunca = false;
                        for (auto& c : I.repVent) std::fill (c.begin(), c.end(), 0.0f);
                    }
                    I.repWasActive = vivo;

                    if (vivo)
                    {
                        auto fm = pasoMod (canal, kFxRep);
                        float fase = fm.fase;
                        const int tope = (int) I.repVent[0].size() - 1;

                        //  LAS TRES COSTURAS, FUNDIDAS. El trozo saltaba de su
                        //  final a su principio, lo vivo saltaba al trozo y el
                        //  trozo saltaba a lo vivo en la vuelta del reloj, todo
                        //  sin fundido: con un tono, x53 sobre su pendiente
                        //  (auditoria 2026-10, audio-dsp#9). Cuatro
                        //  milisegundos de coseno en cada una, asi:
                        //  - Al empezar a repetir se siguen GRABANDO `nFund`
                        //    muestras vivas detras del trozo: son lo que venia
                        //    despues de su final, y en cada vuelta el principio
                        //    se funde con ellas. La primera vuelta es la misma
                        //    cuenta -lo vivo fundiendose con el trozo- porque
                        //    esas muestras se escriben justo antes de leerse.
                        //  - En la vuelta del reloj, lo que el trozo iba a
                        //    seguir sonando se aparta en `repCola` antes de que
                        //    la grabacion nueva lo pise, y se funde con lo vivo.
                        //  La rampa no toca ni el cero ni el uno: la muestra
                        //  anterior a la costura ya era entera de un lado y la
                        //  de despues lo es del otro, asi que repartirla en n+1
                        //  tramos es lo que no deja escalon en ninguna punta.
                        const int nFund = juce::jmin (kRepCola, (int) (0.004 * systemSampleRate));
                        auto rampa = [] (int k, int tramos) noexcept
                        {
                            return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi
                                                           * (float) (k + 1) / (float) (tramos + 1));
                        };
                        //  Lo que el trozo suena en su muestra k. `colaOk` es
                        //  cuantas muestras de detras del final estan ya
                        //  escritas: solo con esas se funde, y si no hay
                        //  -el trozo llena la ventana- se lee tal cual.
                        auto trozo = [&] (int ch, int k, int colaOk) noexcept -> float
                        {
                            const auto& vent = I.repVent[(size_t) ch];
                            const int largo = juce::jmax (1, I.repLargo);
                            const int pos = k % largo;
                            const int costura = juce::jmin (nFund, largo);
                            if (pos < costura && pos < colaOk && largo + pos < tope)
                            {
                                const float r = rampa (pos, costura);
                                return vent[(size_t) pos] * r + vent[(size_t) (largo + pos)] * (1.0f - r);
                            }
                            return vent[(size_t) pos];
                        };

                        for (int i = 0; i < numSamples; ++i)
                        {
                            //  LA VUELTA SE DETECTA POR EL SALTO DE FASE y no
                            //  por un contador propio: el reloj se re-ancla en
                            //  cada bloque -ver `pasoMod`- asi que un contador
                            //  se separaria de el, que es justo lo que esa
                            //  funcion existe para no tener.
                            if (fase < I.repFaseAnt)
                            {
                                if (I.repRepite)
                                {
                                    const int lee = (int) I.repLee;
                                    const int colaOk = I.repTrunca ? nFund : juce::jmin (nFund, lee);
                                    for (int ch = 0; ch < chans; ++ch)
                                        for (int k = 0; k < nFund; ++k)
                                            I.repCola[(size_t) ch][(size_t) k] = trozo (ch, lee + k, colaOk);
                                    I.repColaN = nFund; I.repColaI = 0;
                                }
                                I.repEscritas = 0; I.repLee = 0.0f;
                                I.repRepite = false;
                            }
                            I.repFaseAnt = fase;

                            //  Cuanto de la vuelta se graba antes de empezar a
                            //  repetir. Con cantidad a cero se graba entera y no
                            //  se repite nunca.
                            const float vivo01 = 1.0f - I.smRepCantidad;
                            //  efectos#rep: una vez repitiendo, la vuelta acaba repitiendo; bajar CANTIDAD no corta en seco.
                            const bool grabando = (! I.repRepite && fase <= vivo01) || I.repEscritas == 0;
                            const int lee = (int) I.repLee;
                            //  efectos#rep: si la vuelta no cabe en la ventana se repite lo que cabe, y la entrada se funde con lo vivo.
                            if (! grabando && ! I.repRepite)
                            {
                                I.repLargo = juce::jmin (I.repEscritas, tope - nFund);
                                I.repTrunca = I.repEscritas > I.repLargo;
                            }
                            I.repRepite = ! grabando;

                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = fxBus[busIdx (kFxRep)].getWritePointer (ch, startSample);
                                if (grabando)
                                {
                                    if (I.repEscritas < tope)
                                        I.repVent[(size_t) ch][(size_t) I.repEscritas] = w[i];
                                }
                                else
                                {
                                    if (I.repTrunca)
                                    {
                                        const float t = trozo (ch, lee, nFund);
                                        w[i] = lee < nFund ? t + (w[i] - t) * (1.0f - rampa (lee, nFund)) : t;
                                    }
                                    else
                                    {
                                        if (lee < nFund && I.repEscritas + lee < tope)
                                            I.repVent[(size_t) ch][(size_t) (I.repEscritas + lee)] = w[i];
                                        w[i] = trozo (ch, lee, juce::jmin (nFund, lee + 1));
                                    }
                                }
                                if (I.repColaI < I.repColaN)
                                {
                                    const float r = rampa (I.repColaI, I.repColaN);
                                    w[i] = w[i] * r + I.repCola[(size_t) ch][(size_t) I.repColaI] * (1.0f - r);
                                }
                            }
                            if (I.repColaI < I.repColaN) ++I.repColaI;
                            if (grabando) { if (I.repEscritas < tope) ++I.repEscritas; }
                            else          { I.repLee += 1.0f; }

                            fase += fm.paso;
                            if (fase >= 1.0f) fase -= std::floor (fase);
                        }
                        returnBus (kFxRep);
                    }

                // --- analogico#: GEQ, PRE y CIN, la septima familia. -----
                //
                //  DESPUES DE REP: la cadena va por indice (`siguienteFxDe`) y estos son el 30, 31 y 32.
                //  Los tres son insertos y se escriben como FLD: entra el bus
                //  del canal, se procesa en sitio y vuelve por returnBus. Al
                //  encenderse se vacia el estado, para que no salga la cola de
                //  la ultima vez que sonaron.
                {
                    float* wv[2] {};
                    auto escribe = [&] (int f) noexcept
                    {
                        for (int ch = 0; ch < 2; ++ch)
                            wv[ch] = fxBus[busIdx (f)].getWritePointer (juce::jmin (ch, chans - 1), startSample);
                        return wv;
                    };

                    const bool vGeq = live (kFxGeq);
                    if (vGeq && ! I.geqWasActive) I.geqFx.limpia();
                    I.geqWasActive = vGeq;
                    if (vGeq)
                    {
                        I.geqFx.prepara (systemSampleRate, P (kFxGeq, 1));
                        auto* w = escribe (kFxGeq);
                        I.geqFx.procesa (w, chans, numSamples);
                        //  La salida, en rampa dentro del bloque: a saltos chasqueaba al mover el mando.
                        const float sal = juce::Decibels::decibelsToGain (juce::jlimit (-12.0f, 12.0f, P (kFxGeq, 0)));
                        const float sal0 = I.geqSalida > 0.0f ? I.geqSalida : sal;
                        I.geqSalida = sal;
                        for (int ch = 0; ch < chans; ++ch)
                            fxBus[busIdx (kFxGeq)].applyGainRamp (ch, startSample, numSamples, sal0, sal);
                        returnBus (kFxGeq);
                    }

                    const bool vPre = live (kFxPre);
                    if (vPre && ! I.preWasActive) I.preFx.limpia();
                    const bool preRecien = vPre && ! I.preWasActive;   // calidad#
                    I.preWasActive = vPre;
                    if (vPre)
                    {
                        I.preFx.procesa (escribe (kFxPre), chans, numSamples, systemSampleRate,
                                         P (kFxPre, 0), P (kFxPre, 1), carril1x (kFxPre, I.pre1x, preRecien));
                        returnBus (kFxPre);
                    }

                    const bool vCin = live (kFxCin);
                    if (vCin && ! I.cinWasActive) I.cinFx.limpia();
                    const bool cinRecien = vCin && ! I.cinWasActive;   // calidad#
                    I.cinWasActive = vCin;
                    if (vCin)
                    {
                        I.cinFx.procesa (escribe (kFxCin), chans, numSamples, systemSampleRate,
                                         P (kFxCin, 0), P (kFxCin, 1), carril1x (kFxCin, I.cin1x, cinRecien));
                        returnBus (kFxCin);
                    }

                    // --- sampling#: SMP CLP VIN GLU OTT STP, por indice detras de CIN y del mismo molde. ---
                    //  calidad#: `recien` sale por referencia para que el carril de las
                    //  saturaciones pueda cambiar justo cuando el estado se vacia.
                    bool recienFx = false;
                    auto enciende = [&recienFx] (bool v, bool& antes, auto& fx) noexcept
                    { recienFx = v && ! antes; if (recienFx) fx.limpia(); antes = v; return v; };
                    if (enciende (live (kFxSmp), I.smpWasActive, I.smpFx))
                    {
                        I.smpFx.procesa (escribe (kFxSmp), chans, numSamples, systemSampleRate, P (kFxSmp, 0), P (kFxSmp, 1));
                        returnBus (kFxSmp);
                    }
                    if (enciende (live (kFxClp), I.clpWasActive, I.clpFx))
                    {
                        I.clpFx.procesa (escribe (kFxClp), chans, numSamples, P (kFxClp, 0), P (kFxClp, 1),
                                         carril1x (kFxClp, I.clp1x, recienFx));
                        returnBus (kFxClp);
                    }
                    if (enciende (live (kFxVin), I.vinWasActive, I.vinFx))
                    {
                        I.vinFx.procesa (escribe (kFxVin), chans, numSamples, systemSampleRate, P (kFxVin, 0), P (kFxVin, 1));
                        returnBus (kFxVin);
                    }
                    if (enciende (live (kFxGlu), I.gluWasActive, I.gluFx))
                    {
                        I.gluFx.procesa (escribe (kFxGlu), chans, numSamples, systemSampleRate,
                                         P (kFxGlu, 0), P (kFxGlu, 1), P (kFxGlu, 4), P (kFxGlu, 5));
                        returnBus (kFxGlu);
                    }
                    if (enciende (live (kFxOtt), I.ottWasActive, I.ottFx))
                    {
                        I.ottFx.procesa (escribe (kFxOtt), chans, numSamples, systemSampleRate, P (kFxOtt, 0), P (kFxOtt, 1));
                        returnBus (kFxOtt);
                    }
                    if (enciende (live (kFxStp), I.stpWasActive, I.stpFx))
                    {
                        const auto fm = pasoMod (canal, kFxStp);
                        I.stpFx.procesa (escribe (kFxStp), chans, numSamples, fm.fase, fm.paso, P (kFxStp, 1));
                        returnBus (kFxStp);
                    }
                }
                }
            }

            //  === LOS CUATRO QUE ERAN DE LA MESA, AHORA DE CADA CANAL =======
            //
            //  DLY, REV, AMB y PNG corrian UNA vez, fuera de este bucle, sobre
            //  un bus que sumaba lo que le mandaban todos los canales. La reverb
            //  del canal 10 -la que recoge el Skank- y la del 4 -la de la caja-
            //  eran el mismo aparato: apagar una apagaba la otra y mover una
            //  movia la otra, que es exactamente lo que la persona conto. Ahora
            //  corren aqui, una vez por canal, con la memoria del canal
            //  (`Inserto`) y la fila de mandos del canal (`P`).
            //
            //  VAN AL FINAL DE LA TIRA por lo mismo que iban al final del motor:
            //  la reverb oye el canal ya ecualizado y ya paneado. Es el orden
            //  que da `siguienteFxDe` -primero los insertos, luego estos cuatro
            //  en este orden- y tiene que ser el del codigo: un eslabon que corre
            //  antes que el que lo alimenta lee un bus vacio.
            //
            //  LA MEMORIA ES PEREZOSA: 897 KiB por canal a 48 kHz, 28 MiB si se
            //  reservaran los 32, en un motor de 21.7 MB y una gama baja de 64.
            //  La reserva `reservaMesa`, fuera de este hilo, cuando el canal
            //  enciende uno de los cuatro, y `mesaLista` la publica. Hasta
            //  entonces la etapa deja pasar el seco y no toca una linea vacia.
            //
            //  Y CON EL MANDO ABAJO NO ENTRA NADA. La mesa escalaba lo que le
            //  entraba, asi que con la mezcla a cero su linea no se llenaba y al
            //  subirla el eco empezaba desde ese instante. Aqui el bus trae el
            //  canal entero y la mezcla se aplica a la salida -ver `returnBus`-,
            //  asi que sin este corte una linea con el mando a cero se llenaria
            //  en silencio y al subirlo sonaria de golpe lo de hace un segundo.
            //  Se vacia la entrada y la etapa corre SOLO mientras suene su cola.
            {
                const bool lista = I.mesaLista.load (std::memory_order_acquire);

                //  Devuelve si la etapa procesa. Si no -sin memoria, o con el
                //  mando abajo y la cola ya muerta- vacia el bus y `returnBus`
                //  pasa el seco al siguiente eslabon, que es lo que un envio
                //  apagado hace en una mesa.
                auto entra = [&] (int f, bool suena) noexcept
                {
                    const float oido = juce::jlimit (0.0f, 1.0f, P (f, 2))
                                     * juce::jlimit (0.0f, 1.0f,
                                           canalSend[(size_t) canal][(size_t) f].load (std::memory_order_relaxed));
                    //  efectos#mezcla: la entrada se abre y se cierra en ~20 ms; de golpe, el eco repetia el corte.
                    float& gs = I.entSm[f];
                    const float obj = oido < 0.0005f ? 0.0f : 1.0f;
                    const float g0 = gs < 0.0f ? obj : gs;
                    float g1 = g0 + kBlock * (obj - g0);
                    if (std::abs (g1 - obj) < 1.0e-3f) g1 = obj;
                    gs = g1;
                    const bool mudo = g0 <= 0.0f && g1 <= 0.0f;
                    const bool procesa = lista && (suena || ! mudo || I.mixSm[f] > 0.0005f);
                    if (mudo || ! procesa)
                        for (int ch = 0; ch < chans; ++ch)
                            fxBus[busIdx (f)].clear (ch, startSample, numSamples);
                    else if (g0 < 1.0f || g1 < 1.0f)
                        for (int ch = 0; ch < chans; ++ch)
                            fxBus[busIdx (f)].applyGainRamp (ch, startSample, numSamples, g0, g1);
                    if (! procesa) returnBus (f);
                    return procesa;
                };

                // --- 5. DELAY. El tiempo se suaviza POR MUESTRA: un salto por
                //        bloque a traves de una linea interpolada es una
                //        discontinuidad dura, un chasquido en cada movimiento.
                {
                    const float fbT = juce::jlimit (0.0f, 0.95f, P (kFxDly, 1));
                    const float dsT = juce::jlimit (1.0f, (float) (systemSampleRate - 1.0),
                                                    retardoDe (canal, kFxDly, systemSampleRate - 1.0));
                    I.smDlyFb += (live (kFxDly) ? 0.0f : kBlock) * (fbT - I.smDlyFb);
                    if (I.smDlySamp <= 0.0f) I.smDlySamp = dsT;
                    //  efectos#preset: un salto grande de tiempo se cruza entre dos lecturas; deslizarlo es una cinta a 12x.
                    if (I.dlyObj >= 0.0f && std::abs (dsT - I.dlyObj) > 0.02f * (float) systemSampleRate) I.dlyPend = true;
                    I.dlyObj = dsT;
                    const float dlyPasoXf = 1.0f / (0.03f * (float) systemSampleRate);      // primer bloque: sin barrido desde 0

                    if (live (kFxDly) && entra (kFxDly, busRinging[busIdx (kFxDly)]))
                    {
                        float* w0 = fxBus[busIdx (kFxDly)].getWritePointer (0, startSample);
                        float* w1 = (chans > 1) ? fxBus[busIdx (kFxDly)].getWritePointer (1, startSample) : w0;
                        //  p4 TONO (tanda 32): un polo de paso bajo DENTRO del lazo,
                        //  asi cada vuelta sale mas oscura, que es lo que separa una
                        //  cinta de un eco digital. En 20 kHz no corre.
                        const float dlyTono = P (kFxDly, 4);
                        const bool  dlyOsc  = std::isfinite (dlyTono) && dlyTono < kAgudosOff;
                        const float dlyA    = dlyOsc ? 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                                   * juce::jlimit (200.0f, 20000.0f, dlyTono) / (float) systemSampleRate)
                                                     : 1.0f;
                        if (! dlyOsc) I.dlyTonoZ[0] = I.dlyTonoZ[1] = 0.0f;
                        //  efectos#tipos: CINTA vaiven de 0.7 Hz y 2.8 kHz en el lazo; ANALOGICO banda de 150 Hz a 1.6 kHz; los dos saturan cada vuelta.
                        const float dlyTipoV = P (kFxDly, 5);
                        const int   dlyTipo  = std::isfinite (dlyTipoV) ? juce::jlimit (0, kDlyTipos - 1, (int) std::lround (dlyTipoV)) : 0;
                        const float cObj = dlyTipo == kDlyCinta ? 1.0f : 0.0f, aObjD = dlyTipo == kDlyAnalogico ? 1.0f : 0.0f;
                        const float fsD = (float) systemSampleRate;
                        const float aCol = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 2800.0f / fsD);
                        const float aAna = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 1600.0f / fsD);
                        const float aAnH = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 150.0f / fsD);
                        const float wowPaso = 0.7f / fsD, wowAmp = 0.004f * fsD;
                        if (I.dlyCinta + I.dlyAnal <= 0.0f && cObj + aObjD <= 0.0f)
                            I.dlyColC[0] = I.dlyColC[1] = I.dlyColA[0] = I.dlyColA[1] = I.dlyColH[0] = I.dlyColH[1] = 0.0f;
                        for (int i = 0; i < numSamples; ++i)
                        {
                            I.dlyCinta += kSamp * (cObj - I.dlyCinta);
                            I.dlyAnal  += kSamp * (aObjD - I.dlyAnal);
                            const float colorea = I.dlyCinta + I.dlyAnal;
                            const float wow = I.dlyCinta * wowAmp * (1.0f + std::sin (juce::MathConstants<float>::twoPi * I.dlyWow));
                            I.dlyWow += wowPaso; I.dlyWow -= std::floor (I.dlyWow);
                            if (I.dlyPend && I.dlyXf <= 0.0f) { I.dlyViejo = I.smDlySamp; I.smDlySamp = dsT; I.dlyXf = 1.0f; I.dlyPend = false; }
                            I.smDlyFb += kSamp * (fbT - I.smDlyFb);
                            const bool  dlyCruza = I.dlyXf > 0.0f;
                            const float dlyGn = std::sin (juce::MathConstants<float>::halfPi * (1.0f - I.dlyXf));
                            const float dlyGv = std::cos (juce::MathConstants<float>::halfPi * (1.0f - I.dlyXf));
                            if (dlyCruza) I.dlyXf = juce::jmax (0.0f, I.dlyXf - dlyPasoXf);
                            else          I.smDlySamp += kSamp * (dsT - I.smDlySamp);
                            auto dlyLee = [&] (int ch) noexcept
                            {
                                const float lim = (float) systemSampleRate - 2.0f;
                                if (! dlyCruza) return I.dlyLine.popSample (ch, juce::jmin (lim, I.smDlySamp + wow));
                                const float n = I.dlyLine.popSample (ch, juce::jmin (lim, I.smDlySamp + wow), false);
                                return n * dlyGn + I.dlyLine.popSample (ch, juce::jmin (lim, I.dlyViejo + wow)) * dlyGv;
                            };
                            for (int ch = 0; ch < chans; ++ch)
                            {
                                float* w = (ch == 0) ? w0 : w1;
                                const float in = w[i];
                                float d  = dlyLee (ch);
                                if (colorea > 1.0e-6f && std::isfinite (d))
                                {
                                    I.dlyColC[ch] += aCol * (d - I.dlyColC[ch]);
                                    I.dlyColA[ch] += aAna * (d - I.dlyColA[ch]);
                                    I.dlyColH[ch] += aAnH * (I.dlyColA[ch] - I.dlyColH[ch]);
                                    const float col = d + I.dlyCinta * (I.dlyColC[ch] - d) + I.dlyAnal * (I.dlyColA[ch] - I.dlyColH[ch] - d);
                                    d = col + colorea * (fastTanh (1.6f * col) * 0.625f - col);
                                }
                                //  LA CUARTA BARRERA: esta linea se realimenta,
                                //  asi que un NaN que entre una vez da vueltas
                                //  para siempre y el delay se queda mudo hasta
                                //  que alguien cambie de ruta. Un estado con
                                //  memoria se protege por dentro. Se pregunta por
                                //  lo finito porque comparar con NaN siempre es
                                //  falso.
                                float vuelta = d;
                                if (dlyOsc)
                                {
                                    I.dlyTonoZ[ch] += dlyA * (d - I.dlyTonoZ[ch]);
                                    vuelta = I.dlyTonoZ[ch];
                                }
                                const float realim = in + vuelta * I.smDlyFb;
                                I.dlyLine.pushSample (ch, std::isfinite (realim) ? realim : 0.0f);
                                w[i] = std::isfinite (d) ? d : 0.0f;
                            }
                        }
                        returnBus (kFxDly);
                    }
                }

                // --- 6. REVERB. Solo lo humedo: el seco ya vuelve por la tira,
                //        y sumarlo dos veces solo haria un peine.
                //
                //  live O la energia interna de la FDN, y no dentro del if:
                //  poner al dia busRinging solo cuando ya se procesa es un
                //  candado -en cuanto el bus se declara muerto una vez no vuelve
                //  a procesarse y no puede volver a declararse vivo-.
                if ((live (kFxRev) || (lista && I.reverb.ringing()))
                    && entra (kFxRev, I.reverb.ringing()))
                {
                    //  calidad#: la cuenta de lineas del peldano. La reverb la
                    //  aplica cuando su cola calla, asi que pedirla cada bloque
                    //  no cuesta nada ni corta nada.
                    I.reverb.pideLineas (calidad.load (std::memory_order_relaxed) >= 1 ? 8 : 16);
                    I.reverb.setTipo (P (kFxRev, 4), P (kFxRev, 5));
                    I.reverb.setEstiron (P (kFxRev, kParEstiron));   // muelle#
                    I.reverb.setParameters (P (kFxRev, 0), P (kFxRev, 1));
                    I.reverb.process (fxBus[busIdx (kFxRev)], startSample, numSamples);
                    returnBus (kFxRev);
                    //  ...y la reverb manda sobre lo que returnBus acaba de
                    //  deducir: la cola esta dentro de las lineas antes de estar
                    //  en la salida. Ver Fdn::ringing.
                    busRinging[busIdx (kFxRev)] = busRinging[busIdx (kFxRev)] || I.reverb.ringing();
                }

                // --- 6b. AMBIENTE. Las primeras reflexiones y nada mas: ocho
                //         ecos sueltos por lado, sin una sola realimentacion.
                //
                //  NO ES UNA REVERB PEQUEÑA: son ocho tomas de una linea que no
                //  se realimenta, asi que la cola dura exactamente lo que la
                //  ultima toma -99 ms con el tamano al maximo- y ni una muestra
                //  mas. Es lo que dice de que tamano es la sala ANTES de la cola.
                //
                //  Sin realimentacion no hace falta la cuarta barrera: un NaN
                //  que entre sale por la ultima toma. Lo que no puede es entrar
                //  en la linea, asi que se limpia lo que se escribe.
                //
                //  LAS TOMAS SON PRIMAS ENTRE SI -11.3, 19.7, 28.1 ms...- y las
                //  del lado derecho estan corridas: cada lado tiene sus PROPIAS
                //  reflexiones del MISMO directo, sin un retardo entre lados,
                //  que es un peine en cuanto alguien escucha en mono.
                if (live (kFxAmb) && entra (kFxAmb, busRinging[busIdx (kFxAmb)]))
                {
                    //  Las ocho tomas, sus ganancias y la escala viven en la
                    //  cabecera: las comparte el VISOR. Ver `kAmbMsL`.
                    constexpr int kTomas = kAmbTomas;
                    const float tamT   = juce::jlimit (0.0f, 1.0f, P (kFxAmb, 0));
                    const float preT   = juce::jlimit (0.0f, 120.0f, P (kFxAmb, 1));
                    //  efectos#amb: tamano y predelay se deslizan; las tomas leen entre muestras y no saltan.
                    const bool  nuevo  = I.smAmbTam < 0.0f;
                    if (nuevo) { I.smAmbTam = tamT; I.smAmbPre = preT; }
                    I.smAmbTam += kBlock * (tamT - I.smAmbTam);
                    I.smAmbPre += kBlock * (preT - I.smAmbPre);
                    const float tam    = I.smAmbTam;
                    const float preMs  = I.smAmbPre;
                    const float escala = ambEscala (tam);
                    const float porMs  = (float) systemSampleRate / 1000.0f;
                    const float preMu  = preMs * porMs;
                    const float tope   = (float) (I.ambLine.maximoRetardo() - 1);

                    float* w0 = fxBus[busIdx (kFxAmb)].getWritePointer (0, startSample);
                    float* w1 = (chans > 1) ? fxBus[busIdx (kFxAmb)].getWritePointer (1, startSample) : w0;

                    //  rendimiento#1: las tomas no cambian dentro del bloque; se cuentan una vez.
                    float toma[2][kTomas], paso[2][kTomas];
                    bool  quieto = true;
                    const float inv = 1.0f / (float) juce::jmax (1, numSamples);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int t = 0; t < kTomas; ++t)
                        {
                            const float d1 = juce::jlimit (1.0f, tope - 1.0f,
                                                 preMu + (ch == 0 ? kAmbMsL : kAmbMsR)[t] * escala * porMs);
                            const float d0 = nuevo ? d1 : I.ambToma[ch][t];
                            toma[ch][t] = d0;
                            paso[ch][t] = (d1 - d0) * inv;
                            quieto = quieto && juce::exactlyEqual (d0, d1);
                            I.ambToma[ch][t] = d1;
                        }
                    const int mask = I.ambLine.mascara();

                    for (int i = 0; i < numSamples; ++i)
                    {
                        const int pos = I.ambLine.posicion();
                        for (int ch = 0; ch < chans; ++ch)
                        {
                            float* w = (ch == 0) ? w0 : w1;
                            float* linea = I.ambLine.canal (ch);
                            linea[pos] = std::isfinite (w[i]) ? w[i] : 0.0f;

                            float suma = 0.0f;
                            for (int t = 0; t < kTomas; ++t)
                            {
                                const float d = quieto ? toma[ch][t] : toma[ch][t] + paso[ch][t] * (float) (i + 1);
                                const int   e = (int) d;
                                const float fr = d - (float) e;
                                const float a = linea[(pos + e) & mask], b = linea[(pos + e + 1) & mask];
                                suma += kAmbGan[t] * (a + fr * (b - a));
                            }
                            w[i] = suma;
                        }
                        I.ambLine.avanza();
                    }
                    returnBus (kFxAmb);
                }

                // --- 6c. PING-PONG. El eco que rebota de un lado al otro.
                //
                //  NO ES DLY EN ESTEREO. Un delay con dos lados son dos ecos
                //  paralelos; esto es UNA cola que cruza: lo que sale por la
                //  izquierda vuelve a entrar por la derecha. El tiempo se suaviza
                //  POR MUESTRA, por lo mismo que en DLY.
                {
                    const float fbT = juce::jlimit (0.0f, 0.95f, P (kFxPng, 1));
                    const float dsT = juce::jlimit (1.0f, (float) (systemSampleRate - 1.0),
                                                    retardoDe (canal, kFxPng, systemSampleRate - 1.0));
                    I.smPngFb += (live (kFxPng) ? 0.0f : kBlock) * (fbT - I.smPngFb);
                    if (I.smPngSamp <= 0.0f) I.smPngSamp = dsT;
                    //  efectos#preset: un salto grande de tiempo se cruza entre dos lecturas; deslizarlo es una cinta a 12x.
                    if (I.pngObj >= 0.0f && std::abs (dsT - I.pngObj) > 0.02f * (float) systemSampleRate) I.pngPend = true;
                    I.pngObj = dsT;
                    const float pngPasoXf = 1.0f / (0.03f * (float) systemSampleRate);

                    if (live (kFxPng) && entra (kFxPng, busRinging[busIdx (kFxPng)]))
                    {
                        float* w0 = fxBus[busIdx (kFxPng)].getWritePointer (0, startSample);
                        float* w1 = (chans > 1) ? fxBus[busIdx (kFxPng)].getWritePointer (1, startSample) : w0;
                        const float pngTono = P (kFxPng, 4);
                        const bool  pngOsc  = std::isfinite (pngTono) && pngTono < kAgudosOff;
                        const float pngA    = pngOsc ? 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                                   * juce::jlimit (200.0f, 20000.0f, pngTono) / (float) systemSampleRate)
                                                     : 1.0f;
                        if (! pngOsc) I.pngTonoZ[0] = I.pngTonoZ[1] = 0.0f;

                        for (int i = 0; i < numSamples; ++i)
                        {
                            if (I.pngPend && I.pngXf <= 0.0f) { I.pngViejo = I.smPngSamp; I.smPngSamp = dsT; I.pngXf = 1.0f; I.pngPend = false; }
                            I.smPngFb += kSamp * (fbT - I.smPngFb);
                            const bool  pngCruza = I.pngXf > 0.0f;
                            const float pngGn = std::sin (juce::MathConstants<float>::halfPi * (1.0f - I.pngXf));
                            const float pngGv = std::cos (juce::MathConstants<float>::halfPi * (1.0f - I.pngXf));
                            if (pngCruza) I.pngXf = juce::jmax (0.0f, I.pngXf - pngPasoXf);
                            else          I.smPngSamp += kSamp * (dsT - I.smPngSamp);
                            auto pngLee = [&] (int ch) noexcept
                            {
                                if (! pngCruza) return I.pngLine.popSample (ch, I.smPngSamp);
                                const float n = I.pngLine.popSample (ch, I.smPngSamp, false);
                                return n * pngGn + I.pngLine.popSample (ch, I.pngViejo) * pngGv;
                            };

                            const float dL = pngLee (0);
                            const float dR = (chans > 1) ? pngLee (1) : dL;

                            //  EL CRUCE, y la misma barrera que DLY: esta linea
                            //  se realimenta.
                            float vL = dL, vR = dR;
                            if (pngOsc)
                            {
                                I.pngTonoZ[0] += pngA * (dL - I.pngTonoZ[0]); vL = I.pngTonoZ[0];
                                I.pngTonoZ[1] += pngA * (dR - I.pngTonoZ[1]); vR = I.pngTonoZ[1];
                            }
                            //  Entra la suma por un solo lado: rebota tambien con fuente centrada (audio-dsp#15).
                            const float aL = (chans > 1 ? (w0[i] + w1[i]) * 0.5f + vR * I.smPngFb : w0[i] + vL * I.smPngFb);
                            I.pngLine.pushSample (0, std::isfinite (aL) ? aL : 0.0f);
                            if (chans > 1)
                            {
                                const float aR = vL * I.smPngFb;
                                I.pngLine.pushSample (1, std::isfinite (aR) ? aR : 0.0f);
                            }

                            w0[i] = std::isfinite (dL) ? dL : 0.0f;
                            if (chans > 1) w1[i] = std::isfinite (dR) ? dR : 0.0f;
                        }
                        returnBus (kFxPng);
                    }
                }
            }
        }
        canalEtapa = 0;
        }

        //  cpu#vela: quien sigue sonando de cola, y cuanta vela le queda a cada uno.
        for (int c = 0; c < kNumCanales; ++c)
        {
            const std::uint32_t bit = 1u << (unsigned) c;
            const bool conAlgo = ((mz.canalFed | canalSuena) & bit) != 0;
            if (! conAlgo)
            {
                canalVela[(size_t) c] = juce::jmax (0, canalVela[(size_t) c] - numSamples);
                continue;
            }
            canalVela[(size_t) c] = (int) (kVelaSeg * systemSampleRate);
            bool suena = false;
            for (int f = 0; f < kNumFx && ! suena; ++f) suena = busRinging[(size_t) busDe (c, f)];
            if (suena) canalSuena |= bit; else canalSuena &= ~bit;
        }

        //  EL ANILLO DEL VISOR SE VACIA CUANDO EL EFECTO MIRADO NO SACA NADA.
        //
        //  `mirPre` y `mirPost` solo se escriben mientras la etapa corre, y el
        //  indice solo avanza en `returnBus`. Cuando un bus muere, la ventana se
        //  queda CONGELADA con lo ultimo que salio — para siempre, hasta que
        //  vuelva a sonar. En la cara eso es un dibujo clavado; en el banco lo
        //  canto `Tests/rack.py` con «20 de 22 quietos sin señal», FRZ y WAH.
        //
        //  Antes no se veia porque el bus no moria de golpe: lo mataba el fader de
        //  envio bajando, y `smSend` tarda decenas de bloques en llegar a cero, asi
        //  que la etapa seguia corriendo y llenaba el anillo de lo que quedaba.
        //  Con la cadena el pad entra ENTERO en el primer eslabon y el bus se
        //  declara muerto en UN bloque: media ventana se quedaba con el ultimo
        //  golpe, y de ahi el 0.157 de RMS que el diagnostico midio con el pad
        //  callado y el 0.4095 de diferencia de curva entre dos lecturas que
        //  tenian que ser identicas.
        //
        //  Cuesta un bucle de `numSamples` sobre dos anillos de 1024, y solo
        //  cuando el mirado esta callado. Ni una reserva ni un cerrojo.
        if (! miradoSalida)
        {
            const int wi = mirWrite.load (std::memory_order_relaxed);
            for (int i = 0; i < numSamples; ++i)
            {
                const size_t k = (size_t) ((wi + i) & (kFxScope - 1));
                mirPre [k] = 0.0f;
                mirPost[k] = 0.0f;
            }
            mirWrite.store ((wi + numSamples) & (kFxScope - 1), std::memory_order_release);
            mirHot.store (juce::jmax (0, mirHot.load (std::memory_order_relaxed) - 1),
                          std::memory_order_relaxed);
        }
    }
}

void AudioEngine::faseMonitor (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    const float kSend = mz.kSend;
    //  5d-mon. EL MONITOR, justo encima de la barrera y del limitador.
    //
    //  Ver `setMonitor`: aqui es donde se decide que un NaN que entre por el
    //  aparato no salga por los altavoces, porque la etapa de abajo lo filtra.
    //  Un monitor colgado DESPUES del master -que es lo corto- se salta las
    //  dos cosas.
    //
    //  Con rampa por bloque y no con el valor crudo, que es la misma razon por
    //  la que la lleva cualquier otra ganancia que se suma aqui: un salto en
    //  una ganancia sumada es un click. La constante es la de los envios.
    {
        const float objetivo = monitorTarget.load (std::memory_order_relaxed);
        const float previo   = smMonitor;
        smMonitor += (objetivo - smMonitor) * kSend;
        if (smMonitor < 1.0e-6f && objetivo <= 0.0f) smMonitor = 0.0f;

        if ((previo > 0.0f || smMonitor > 0.0f) && monitorInChans > 0)
        {
            const int salidas = juce::jmin (2, out.getNumChannels());
            const int nMon    = juce::jmin (numSamples, monitorBuf.getNumSamples());
            for (int ch = 0; ch < salidas; ++ch)
            {
                //  Un microfono de telefono da UN canal, y ese uno va a los
                //  dos: repartirlo dejaria la voz pegada al oido izquierdo.
                const int src = juce::jmin (ch, monitorInChans - 1);
                out.addFromWithRamp (ch, startSample, monitorBuf.getReadPointer (src), nMon,
                                     previo, smMonitor);
            }
        }
    }
}

void AudioEngine::faseLimitador (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5d. Master safety. Sixteen pads at full level plus a delay with
    //     feedback and a reverb tail will pass 0 dBFS, and what comes out of
    //     an integer DAC then is hard clipping: the ugliest sound a sampler
    //     can make, and one the user cannot see coming.
    //
    //     This is NOT a loudness stage. Below -0.5 dBFS it is mathematically
    //     transparent — the branch does nothing at all — and above it the
    //     signal is bent rather than cut, which is audible as saturation
    //     instead of as tearing. The export already measured and compensated;
    //     the thing you actually listen to had nothing.
    {
        //  LA BARRERA NO ES EL LIMITADOR, Y ATARLAS FUE UN AGUJERO.
        //
        //  Esto eran dos decisiones metidas en un solo `if`: el limitador es
        //  de SONIDO y es una preferencia; el filtro de no-finitos es de
        //  INTEGRIDAD y no lo es. Con las dos juntas, `outCh` valia cero
        //  cuando el limitador estaba apagado - y Exporter.h lo apaga a
        //  proposito en el motor del rebote, para poder medir el pico de
        //  verdad antes de compensarlo. O sea que el unico camino en el que
        //  un NaN se ESCRIBE A DISCO era exactamente el que se quedaba sin
        //  guardia.
        //
        //  Y no se notaba mirando: `bufferPeak` devuelve NaN, `(peak > 1.0f)`
        //  con NaN es falso, asi que el rebote decidia que no habia que bajar
        //  nada y escribia el fichero entero envenenado sin decir una palabra.
        //  El banco tampoco lo veia, porque solo ejercia el motor VIVO, que
        //  siempre lleva el limitador puesto.
        constexpr float thresh = 0.944f;      // -0.5 dBFS
        const int  guardCh = juce::jmin (2, out.getNumChannels());
        const bool limit   = safetyLimiter.load (std::memory_order_relaxed);
        float recorte = 1.0f;     // cuanto mas grande entra que sale, el peor del bloque
        for (int ch = 0; ch < guardCh; ++ch)
        {
            float* w = out.getWritePointer (ch, startSample);
            for (int i = 0; i < numSamples; ++i)
            {
                const float v = w[i];

                //  AQUI NO SALE UN NaN, VENGA DE DONDE VENGA.
                //
                //  Un NaN no se atenua ni se satura: se propaga. Entra por una
                //  muestra y sale por el bus, por el delay - que se realimenta
                //  y ya no vuelve nunca -, por la reverb y por el master, y la
                //  app se queda MUDA hasta que se reinicia. Y entra facil: un
                //  WAV de coma flotante corrupto trae NaN dentro, y un valor
                //  de 1e30 se convierte en infinito en cuanto se multiplica
                //  por algo, y el saturador de un infinito da NaN.
                //
                //  Medido en Tests/StressTest: de ocho muestras hostiles,
                //  CUATRO apagaban la maquina entera. Este if cuesta una
                //  comparacion por muestra - dos por bloque estereo de 512 - y
                //  convierte "la app se queda muda" en "ese pad no suena".
                if (! std::isfinite (v)) { w[i] = 0.0f; continue; }

                if (limit && (v > thresh || v < -thresh))
                {
                    const float sign = (v < 0.0f) ? -1.0f : 1.0f;
                    const float over = (v * sign - thresh) / (1.0f - thresh);
                    w[i] = sign * (thresh + (1.0f - thresh) * fastTanh (over));
                    recorte = juce::jmax (recorte, v / w[i]);
                }
            }
        }
        notaRecorte (recorte);
    }
}

void AudioEngine::faseBombeoYVivo (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5c-bombeo. El sidechain del pad elegido, antes del ducking del sistema
    //  y antes de las tomas: el bombeo es musica y se imprime (audio-dsp#12).
    //
    //  Va aqui y no en 5b porque tiene que agachar el MASTER entero, colas de
    //  delay y reverb incluidas - un bombeo que deja la reverb a tope no abre
    //  ningun hueco. Y va antes del saturador por la misma razon que el duck
    //  del sistema: bajar lo que ENTRA al limitador, no lo que sale.
    //  Y SOLO CON ENVOLVENTE. Estaba tambien con «o hay un pad armado», y con
    //  el pad armado y quieto la envolvente vale CERO: la ganancia sale 1.0 y
    //  se recorria la salida entera, los dos canales, multiplicando por uno.
    //  Quien arma el bombeo lo deja armado toda la sesion, asi que era en cada
    //  bloque y para siempre. Lo que el pad armado decide es si la envolvente
    //  se DISPARA, y eso pasa en triggerPad, no aqui.
    if (duckSube || duckEnv > 0.0001f)
    {
        const float amt = juce::jlimit (0.0f, 1.0f, duckAmt.load (std::memory_order_relaxed));
        const float rel = juce::jmax (20.0f, duckRel.load (std::memory_order_relaxed));
        //  Recuperacion exponencial: es la forma de una envolvente de
        //  compresor y la que no deja escalon al volver.
        const float k = 1.0f - std::exp (-1000.0f / (rel * (float) juce::jmax (8000.0, systemSampleRate)));
        const int   outCh = juce::jmin (2, out.getNumChannels());

        float* w[2] = { nullptr, nullptr };
        for (int ch = 0; ch < outCh; ++ch) w[ch] = out.getWritePointer (ch, startSample);

        //  Y BAJA EN MILISEGUNDO Y MEDIO, no en una muestra: de golpe era un
        //  escalon del tamano de la bajada en cada bombo (audio-dsp#11).
        const float sal = 1.0f / (float) juce::jmax (1.0, 0.0015 * juce::jmax (8000.0, systemSampleRate));
        bool  sube = duckSube;
        float env = duckEnv;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = 1.0f - amt * env;
            for (int ch = 0; ch < outCh; ++ch) w[ch][i] *= g;
            if (sube)
            {
                env += sal;
                if (env >= 1.0f) { env = 1.0f; sube = false; }
            }
            else
                env -= k * env;
        }
        duckEnv = (! sube && env < 1.0e-5f) ? 0.0f : env;
        duckSube = sube;
    }

    //  5e-vivo. EL REBOTE EN VIVO, en el MISMO sitio que el remuestreo y por
    //           la misma razon: despues de los efectos y del saturador, antes
    //           del fader del master y del ducking. Ver `vivoArma`.
    //
    //           El hilo de audio EMPUJA y se va. Si el anillo esta lleno -el
    //           hilo escritor no ha vuelto- se cuenta y no se bloquea: parar
    //           aqui a esperar un disco es exactamente lo que este hilo no
    //           puede hacer, y lo tirado se dice en vez de esconderse.
    //  Y LA CUENTA ATRAS NO ENTRA EN EL FICHERO, que es la mitad que se
    //  olvida: el clic es una referencia para tocar, no parte de la cancion.
    //  El anillo se arma antes de que el transporte ruede -si no, los primeros
    //  bloques se pierden- asi que quien tiene que callarse es la captura y no
    //  el armado. Es el mismo argumento por el que el remuestreo se escribe
    //  ANTES del fader del master: lo que se manda no lleva dentro lo que solo
    //  servia para tocarlo.
    if (vivoOn.load (std::memory_order_acquire) && ! enCuentaAtras()
        && out.getNumChannels() > 0)
    {
        int i1 = 0, n1 = 0, i2 = 0, n2 = 0;
        vivoFifo.prepareToWrite (numSamples, i1, n1, i2, n2);
        const int chans = juce::jmin (2, out.getNumChannels());
        for (int ch = 0; ch < 2; ++ch)
        {
            //  Un solo canal de salida se copia a los dos: el fichero es
            //  estereo pase lo que pase, como el del rebote offline.
            const int src = juce::jmin (ch, chans - 1);
            if (n1 > 0) vivoRing.copyFrom (ch, i1, out.getReadPointer (src, startSample), n1);
            if (n2 > 0) vivoRing.copyFrom (ch, i2, out.getReadPointer (src, startSample + n1), n2);
        }
        vivoFifo.finishedWrite (n1 + n2);
        if (n1 + n2 < numSamples)
            vivoPerdidas.fetch_add (numSamples - n1 - n2, std::memory_order_relaxed);
    }
}

void AudioEngine::faseToma (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5e. RESAMPLE. The master, after everything, which is the whole point:
    //     what lands on the pad is what you just heard - the effects and the
    //     master saturation, printed. Written before the probe click so a
    //     latency measurement never ends up inside a take.
    //
    //     Y NO EL NIVEL DEL MASTER, que este comentario decia y hace tiempo
    //     que no es verdad: el fader se movio a 5c-duck, DESPUES de aqui, para
    //     que un aviso del sistema no imprimiera su bache dentro de la toma.
    //     Al moverlo se dejo esta linea diciendo "el nivel, todo impreso", y
    //     un comentario que va por detras del codigo es peor que no tenerlo -
    //     el codigo se lee una vez y el comentario se cree siempre. Que no se
    //     imprima es ademas lo correcto: bajar el master para no despertar a
    //     nadie es monitorizacion y dura un segundo; el remuestreo se queda.
    escribiendoToma.store (true, std::memory_order_seq_cst);   // estabilidad#9
    if (recording.load (std::memory_order_seq_cst)
        && recordFromMaster.load (std::memory_order_acquire)
        && out.getNumChannels() > 0)
    {
        const int cap = recordBuffer.getNumSamples();
        int rp = recordPos.load (std::memory_order_relaxed);
        const int nRec = juce::jmin (numSamples, cap - rp);
        if (nRec > 0)
        {
            //  A mono record buffer fed by a stereo master must print the
            //  AVERAGE of the two, not the left plus half the right: measured,
            //  that came back a ratio of 1.487 against what was heard, which
            //  is a resample that arrives louder than the thing it copied and
            //  clips a layer earlier every time round.
            if (recordBuffer.getNumChannels() == 1 && out.getNumChannels() > 1)
            {
                recordBuffer.copyFrom (0, rp, out.getReadPointer (0, startSample), nRec, 0.5f);
                recordBuffer.addFrom  (0, rp, out.getReadPointer (1, startSample), nRec, 0.5f);
            }
            else
            {
                const int chans = juce::jmin (recordBuffer.getNumChannels(), out.getNumChannels());
                for (int ch = 0; ch < chans; ++ch)
                    recordBuffer.copyFrom (ch, rp, out.getReadPointer (ch, startSample), nRec);
            }

            apuntaPicos (rp, rp + nRec);
            rp += nRec;
            recordPos.store (rp, std::memory_order_release);
        }
        if (rp >= cap)
            recording.store (false, std::memory_order_release);
    }
    escribiendoToma.store (false, std::memory_order_release);
}

void AudioEngine::faseNivelMaster (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5c-duck. The master level, ramped.
    //
    //  DESPUES del saturador Y del remuestreo, no antes.
    //
    //  Estaba antes para que el limitador viera menos señal mientras se atenua.
    //  El precio era que el remuestreo, que captura el master en 5e, imprimia
    //  la atenuacion DENTRO de la toma: llega una notificacion mientras
    //  remuestreas y te llevas su bache de medio segundo grabado para siempre.
    //  Atenuar es monitorizacion y dura un segundo; la toma se queda.
    {
        const float target = masterTarget.load (std::memory_order_relaxed);

        //  Y LA MITAD DE ARRIBA DEL FADER NO SE APLICABA NUNCA.
        //
        //  Aqui ponia `target < 0.99999f || masterGain < 0.99999f`, y esa
        //  condicion era CORRECTA el dia que se escribio: `masterTarget` solo
        //  valia 0.28 -la atenuacion de un aviso del sistema- o 1.0, asi que
        //  «distinto de uno» y «menor que uno» eran lo mismo. Dejo de serlo el
        //  dia que el fader de la persona entro en el producto y nadie volvio
        //  a mirar el guardia: de 0 dB a +12 el fader se movia, la casilla
        //  decia «+12.0 dB» y **el audio salia intacto**. Es el mismo fallo de
        //  siempre -un control y su lectura contando cosas distintas- por el
        //  camino mas barato que tiene: una condicion que se quedo vieja.
        //
        //  Se pregunta por lo que se quiere decir -«no es la unidad»- y no por
        //  un lado solo. El coste de equivocarse hacia el otro lado es cero:
        //  con el master en su sitio el bloque se salta igual que antes.
        if (std::abs (target - 1.0f) > 1.0e-5f || std::abs (masterGain - 1.0f) > 1.0e-5f)
        {
            //  A 12 ms time constant: settled in about forty milliseconds,
            //  which is fast enough to be under the chime it is making room
            //  for and a hundred times too slow to click. Measured: 0.271 of
            //  level at the bottom, back to 1.000, over 13 blocks of 128.
            const float k = 1.0f - std::exp (-1.0f / (0.012f * (float) juce::jmax (8000.0, systemSampleRate)));
            const int outCh = juce::jmin (2, out.getNumChannels());

            float* w[2] = { nullptr, nullptr };
            for (int ch = 0; ch < outCh; ++ch) w[ch] = out.getWritePointer (ch, startSample);

            //  Y EL TECHO OTRA VEZ, DETRAS DEL FADER. El limitador de arriba
            //  deja la señal en 1.0 y este fader la subia hasta x3.98: un
            //  patron de fabrica de 0.566 de pico salia a 2.25, +7 dB sobre
            //  el DAC, y recortaba DURO desde +4.9 dB de fader - el limitador
            //  prometia justo lo contrario (Tribunal 2026-09, 2.1). No se
            //  mueve el de arriba: el remuestreo y el rebote en vivo capturan
            //  antes del fader, y eso tiene que seguir siendo asi. El mismo
            //  codo, solo si hay limitador y solo en esta etapa, que ya se
            //  salta entera con el master en la unidad.
            constexpr float techo = 0.944f;       // el mismo -0.5 dBFS de arriba
            const bool limitar = safetyLimiter.load (std::memory_order_relaxed);

            float gain = masterGain;
            float recorte = 1.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                gain += (target - gain) * k;
                for (int ch = 0; ch < outCh; ++ch)
                {
                    float v = w[ch][i] * gain;
                    if (limitar && (v > techo || v < -techo))
                    {
                        const float sign = (v < 0.0f) ? -1.0f : 1.0f;
                        const float over = (v * sign - techo) / (1.0f - techo);
                        const float antes = v;
                        v = sign * (techo + (1.0f - techo) * fastTanh (over));
                        recorte = juce::jmax (recorte, antes / v);
                    }
                    w[ch][i] = v;
                }
            }
            masterGain = gain;
            notaRecorte (recorte);
        }
    }
}

void AudioEngine::faseSonda (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5b-probe. The click, written AFTER the effects so nothing colours or
    //     delays it. A single sample would never leave a phone speaker, so it
    //     is a short decaying 3 kHz burst: a hard onset the microphone can
    //     find, and high enough to sit clear of room rumble.
    if (probing.load (std::memory_order_acquire))
    {
        const int outCh = juce::jmin (2, out.getNumChannels());
        constexpr int burst = 192;
        for (int i = 0; i < numSamples; ++i)
        {
            const int t = probeCounter + i - probeClickAt;
            if (t >= 0 && t < burst)
            {
                const float env = std::exp (-(float) t / 45.0f);
                const float v = 0.9f * env * std::sin (2.0f * juce::MathConstants<float>::pi
                                                       * 3000.0f * (float) t / (float) systemSampleRate);
                for (int ch = 0; ch < outCh; ++ch)
                    out.getWritePointer (ch, startSample)[i] = v;
            }
        }

        probeCounter += numSamples;
        if (probeCounter >= probeLength)
        {
            recording.store (false, std::memory_order_release);
            probing.store (false, std::memory_order_release);
        }
    }
}

void AudioEngine::faseOsciloscopio (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 5c. Feed the scope ring (post-FX mono sum) for the LCD.
    //
    //     Two rings, because the screen wants two different things. The plain
    //     sample ring is 2048 frames - 43 ms, an instant - and that is all the
    //     old display ever needed.
    //
    //     The waveform silhouette wants nearly a second of signal on screen at
    //     once, which is 35000 frames. Copying THAT to the message thread every
    //     tick would be 140 KB a frame, and it is the largest recurring cost in
    //     the whole UI. So the audio thread decimates as it goes: a running
    //     min/max per column, one column emitted every scopeColLen frames. The
    //     UI copies 256 columns instead of 35000 samples, and re-bucketing
    //     columns into however many the screen is wide is exact - the min of
    //     mins is the min.
    {
        int wi = scopeWrite.load (std::memory_order_relaxed);
        const int outCh = out.getNumChannels();
        const float* l = out.getReadPointer (0, startSample);
        const float* r = (outCh > 1) ? out.getReadPointer (1, startSample) : l;

        int   ci = scopeColWrite.load (std::memory_order_relaxed);
        float mn = colMin, mx = colMax;
        int   ct = colCount;

        for (int i = 0; i < numSamples; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]);
            scope[(size_t) wi] = m;
            wi = (wi + 1) & (kScopeSize - 1);

            mn = juce::jmin (mn, m);
            mx = juce::jmax (mx, m);

            if (++ct >= scopeColLen)
            {
                scopeColMin[(size_t) ci] = mn;
                scopeColMax[(size_t) ci] = mx;
                ci = (ci + 1) & (kScopeCols - 1);
                mn =  1.0e9f; mx = -1.0e9f; ct = 0;
            }
        }

        colMin = mn; colMax = mx; colCount = ct;
        scopeWrite.store (wi, std::memory_order_release);
        scopeColWrite.store (ci, std::memory_order_release);
    }
}

void AudioEngine::faseTono (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    // 6. Diagnostic test tone.
    int tt = testToneRemaining.load (std::memory_order_relaxed);
    if (tt > 0)
    {
        const int total = juce::jmax (1, (int) (0.4 * systemSampleRate));
        const int fade  = juce::jmax (1, (int) (0.005 * systemSampleRate));
        const double inc = 2.0 * juce::MathConstants<double>::pi * 440.0 / systemSampleRate;
        const int outCh = out.getNumChannels();
        float* dL = out.getWritePointer (0);
        float* dR = (outCh > 1) ? out.getWritePointer (1) : dL;
        const int nOut = juce::jmin (tt, numSamples);
        for (int i = 0; i < nOut; ++i)
        {
            const int done = total - tt;
            float amp = 0.2f;
            if (done < fade)    amp *= (float) done / (float) fade;
            else if (tt < fade) amp *= (float) tt   / (float) fade;
            const float s = amp * (float) std::sin (testPhase);
            dL[startSample + i] += s;
            if (outCh > 1) dR[startSample + i] += s;
            testPhase += inc;
            if (testPhase > 2.0 * juce::MathConstants<double>::pi) testPhase -= 2.0 * juce::MathConstants<double>::pi;
            --tt;
        }
        testToneRemaining.store (tt, std::memory_order_relaxed);
    }
}

void AudioEngine::faseCabezales() noexcept
{
    //  Where each pad's read head is, as a fraction of its whole source. The
    //  UI draws it over the waveform, so what you hear and what you see are
    //  the same thing moving. Sixteen relaxed stores a block; nothing reads
    //  back, so there is no ordering to get wrong.
    {
        float p[(size_t) kNumPads];
        for (auto& x : p) x = -1.0f;

        for (const auto& v : voices)
        {
            if (! v.active || v.slot < 0 || v.slot >= kNumPads) continue;

            if (auto* sb = padSample[(size_t) v.slot])
            {
                const int srcLen = sb->buffer.getNumSamples();
                if (srcLen > 1)
                    p[(size_t) v.slot] = juce::jmax (p[(size_t) v.slot],
                                                     (float) (v.pos / (double) srcLen));
            }
        }

        for (int i = 0; i < kNumPads; ++i)
            padPos[(size_t) i].store (p[(size_t) i], std::memory_order_relaxed);
    }
}

void AudioEngine::faseVu (Mezcla& mz) noexcept
{
    auto& out = *mz.out;
    const int startSample = mz.startSample;
    const int numSamples = mz.numSamples;
    const bool miraMesa = mz.miraMesa;
    auto& picoCan = mz.picoCan;
    auto& picoPad = mz.picoPad;
    // 7. Output peaks for the VU (max-hold until the UI reads) — last stage,
    //    after every contributor including the test tone.
    {
        const int outCh = out.getNumChannels();
        const float pl = out.getMagnitude (0, startSample, numSamples);
        const float pr = (outCh > 1) ? out.getMagnitude (1, startSample, numSamples) : pl;
        float prev = outPeakL.load (std::memory_order_relaxed);
        if (pl > prev) outPeakL.store (pl, std::memory_order_relaxed);
        prev = outPeakR.load (std::memory_order_relaxed);
        if (pr > prev) outPeakR.store (pr, std::memory_order_relaxed);

        //  Y el del canal mirado, con el mismo trato -max-hold hasta que la
        //  cara lo lea- pero medido MUCHO antes: alli el canal suena solo, y
        //  aqui ya se ha sumado con los otros quince y ha pasado el master.
        if (picoCan > 0.0f)
        {
            prev = canalPico.load (std::memory_order_relaxed);
            if (picoCan > prev) canalPico.store (picoCan, std::memory_order_relaxed);
        }
        //  Y los de la mesa, pad a pad y solo los que han sonado: un pad en
        //  silencio no escribe nada, y la aguja de la cara ya sabe caer sola.
        if (miraMesa)
            for (int p = 0; p < kNumPads; ++p)
                if (picoPad[p] > 0.0f)
                {
                    prev = padPico[(size_t) p].load (std::memory_order_relaxed);
                    if (picoPad[p] > prev) padPico[(size_t) p].store (picoPad[p], std::memory_order_relaxed);
                }
    }
}

void AudioEngine::handleCommand (const Command& c) noexcept
{
    switch (c.type)
    {
        //  El semitono del comando SE USA. Estaba clavado a cero, asi que el
        //  campo que la cola ya llevaba - y que la rama de cuantizar SI leia -
        //  se perdia en el camino corto: el piano roll no podia oir una nota
        //  sin desafinar el pad. Cero sigue siendo el valor por defecto, asi
        //  que un dedo en un pad suena exactamente igual que antes.
        case Command::Type::NoteOn:
        {
            //  EL LARGO VIAJA EN EL COMANDO. -1 la sostiene quien la disparo y
            //  mandara su NoteOff -un dedo en un pad, una tecla del teclado de
            //  la ficha-; -2 que la decida el motor. Sin esto, cualquier puerta
            //  de la interfaz que se olvide del NoteOff deja una nota de
            //  instrumento sonando para siempre, que es lo que le pasaba a la
            //  audicion de presets: se cambiaba de preset y se acumulaban.
            triggerPad (c.slot, (int) c.semitones, c.velocity, c.from01, true, c.gate);
            break;
        }
        //  SE SUELTA LA TECLA, NO EL PAD.
        //
        //  Esto soltaba TODAS las voces del pad. Con un dedo en un pad eso es
        //  exacto -y por eso `postNoteOff` manda la centinela y sigue haciendo
        //  lo mismo-, pero con un teclado tocando un acorde sobre un pad de
        //  instrumento, levantar UN dedo apagaba las tres notas: medido, 0 de
        //  4 voces vivas donde tienen que quedar 3.
        //
        //  Y EL PEDAL. Si esta pisado la voz no se suelta: se MARCA, y al
        //  levantarlo se sueltan todas las marcadas. Marcar y no ignorar,
        //  porque una nota cuya tecla ya se levanto no se puede volver a
        //  soltar: sin la marca, pisar el pedal dejaria esa nota sonando para
        //  siempre.
        case Command::Type::NoteOff:
            if (c.slot >= 0 && c.slot < kNumPads)
            {
                const int quien = (int) c.semitones;
                const bool todas = (quien == Command::kTodasLasNotas);
                for (auto& v : voices)
                    if (v.active && v.slot == c.slot && (todas || v.nota == quien))
                    {
                        if (pedalAbajo) v.retenida = true;
                        else            v.release();
                    }
            }
            break;
        case Command::Type::Pedal:
            pedalAbajo = c.abajo;
            if (! pedalAbajo)
                for (auto& v : voices)
                    if (v.active && v.retenida) { v.retenida = false; v.release(); }
            break;
        //  Y el panico levanta el pedal: dejarlo pisado con todas las voces
        //  muertas haria que la siguiente nota no se pudiera soltar.
        case Command::Type::Panic:
            pedalAbajo = false;
            for (auto& v : voices) { v.retenida = false; v.kill(); }
            break;
    }
}

// ---------------------------------------------------------------------------
//  Message thread
// ---------------------------------------------------------------------------

//  A refused trigger used to be a trigger that never happened: push() has
//  always returned false when the queue cannot take it, and nobody has ever
//  looked at the answer. So the one failure the transport can actually have
//  was also the one it reported to nobody - the pad simply made no sound, and
//  the app looked broken with nothing in it to see.
//
//  Now a refusal falls back to a single atomic word (see fallbackTriggers).
//  It loses the velocity and the audition point, which is the right thing to
//  lose: a pad that speaks at its own level beats a pad that does not speak.
void AudioEngine::postNoteOn (int slot, float vel) noexcept
{
    Command c; c.type = Command::Type::NoteOn; c.slot = slot; c.velocity = vel;
    //  Un dedo en un pad que NO esta en modo tecla no manda "suelta": es un
    //  golpe. Con una zona que da vueltas debajo, eso seria una nota eterna.
    c.gate = kGateAudicion;
    if (! commands.push (c))
        noteOnByLifeboat (slot);
}

void AudioEngine::postNoteOnAt (int slot, int semis, float vel, int gate) noexcept
{
    Command c; c.type = Command::Type::NoteOn; c.slot = slot; c.velocity = vel;
    c.semitones = (float) semis;
    c.gate      = gate;
    if (! commands.push (c))
        noteOnByLifeboat (slot);      // el bote solo lleva el pad; mejor la nota del pad que nada
}

void AudioEngine::postNoteOnFrom (int slot, float from01, float vel) noexcept
{
    Command c; c.type = Command::Type::NoteOn; c.slot = slot; c.velocity = vel;
    c.from01 = from01;
    c.gate   = kGateAudicion;
    if (! commands.push (c))
        noteOnByLifeboat (slot);
}

void AudioEngine::noteOnByLifeboat (int slot) noexcept
{
    if (slot < 0 || slot >= kNumPads)
        return;

    droppedCommands.fetch_add (1, std::memory_order_relaxed);
    fallbackTriggers.fetch_or ((std::uint64_t) 1u << slot, std::memory_order_release);
}

//  ENTRADA MIDI. Su propia cola, por el contrato de un solo productor - ver
//  el comentario de midiCommands. El bote salvavidas es el mismo: una nota que
//  no cabe suena igual, solo que al nivel del pad y sin dinamica, que es lo
//  correcto que perder.
void AudioEngine::postNoteOnFromMidi (int slot, int semis, float vel) noexcept
{
    Command c; c.type = Command::Type::NoteOn; c.slot = slot; c.velocity = vel;
    //  EL SEMITONO VIAJA, que es lo que hace que un teclado pueda tocar un
    //  instrumento. Es la misma puerta que `postNoteOnAt` usa desde el piano
    //  roll y desde el teclado de la ficha; lo unico que faltaba era que la
    //  entrada MIDI llegara a ella.
    c.semitones = (float) semis;
    //  El MIDI manda su propio NoteOff, asi que esta la sostiene el teclado.
    c.gate = kGateSuelta;
    if (! midiCommands.push (c))
        noteOnByLifeboat (slot);
}

void AudioEngine::postNoteOffFromMidi (int slot, int semis) noexcept
{
    Command c; c.type = Command::Type::NoteOff; c.slot = slot;
    c.semitones = (float) semis;
    midiCommands.push (c);
}

void AudioEngine::postPedalFromMidi (bool abajo) noexcept
{
    Command c; c.type = Command::Type::Pedal; c.abajo = abajo;
    midiCommands.push (c);
}

void AudioEngine::postNoteOff (int slot) noexcept
{
    Command c; c.type = Command::Type::NoteOff; c.slot = slot;
    //  TODAS las del pad, que es lo de siempre: quien llama aqui es un dedo en
    //  un pad, el teclado de la ficha o el secuenciador, y ninguno de los tres
    //  sabe de notas sueltas. Escrito y no heredado del valor por defecto de
    //  `semitones`, que es CERO y significaria «solo la nota 0».
    c.semitones = (float) Command::kTodasLasNotas;
    commands.push (c);
}

void AudioEngine::postPanic() noexcept
{
    Command c; c.type = Command::Type::Panic;
    if (! commands.push (c))
        droppedCommands.fetch_add (1, std::memory_order_relaxed);
}

void AudioEngine::postTestTone() noexcept
{
    testToneRemaining.store ((int) (0.4 * systemSampleRate), std::memory_order_relaxed);
}

int AudioEngine::getSampleLength (int slot) const noexcept
{
    if (slot < 0 || slot >= kNumPads) return 0;
    auto* sb = padSample[(size_t) slot];
    return sb != nullptr ? sb->buffer.getNumSamples() : 0;
}

void AudioEngine::publishSample (int slot, SampleBuffer::Ptr newBuffer) noexcept
{
    if (slot < 0 || slot >= kNumPads || newBuffer == nullptr)
        return;

    // Reset this pad's trim window to the full new sample, stamped with its owner (estabilidad#31).
    ventanaPara[(size_t) slot].store (nullptr);
    setPadVentana (slot, 0, newBuffer->buffer.getNumSamples());
    ventanaPara[(size_t) slot].store (newBuffer.get());
    padSrcSr[(size_t) slot].store ((float) newBuffer->sourceSampleRate, std::memory_order_relaxed);

    newBuffer->incReferenceCount();
    if (auto* old = pendingPad[(size_t) slot].exchange (newBuffer.get(), std::memory_order_release))
        old->decReferenceCount();
}

//  LOS CLIPS QUE CAEN DENTRO DE ESTE SEGMENTO.
//
//  Un clip suena a velocidad 1.0 - no hay estirado ni afinacion - asi que esto
//  es una copia con ganancia y no una voz: ni acumulador de fase, ni Hermite,
//  ni interpolacion. Cuesta lo que cuesta leer memoria, que es la razon por la
//  que cuatro pistas no mueven la aguja del banco de CPU.
//  EL METRONOMO: un seno que decae, y nada mas.
//
//  Sin tabla y sin fichero, por lo mismo que los iconos y la fabrica: cero
//  bytes de instalacion y el tono se elige con un numero en vez de con un WAV
//  que alguien tendria que licenciar.
//
//  La caida es exponencial y corta -unos 35 ms- porque un clic largo se
//  solapa con el siguiente a tempos rapidos y deja de leerse como un pulso.
void AudioEngine::renderClick (juce::AudioBuffer<float>& out, int offset, int n) noexcept
{
    if (clickEnv <= 1.0e-4f) return;

    const float sr    = (float) juce::jmax (8000.0, systemSampleRate);
    const float paso  = juce::MathConstants<float>::twoPi * clickHz / sr;
    //  35 ms hasta caer a 1/e, contado en MUESTRAS y no en bloques: cuantos
    //  bloques sean lo decide el aparato, que es el fallo que este fichero ya
    //  tiene documentado tres veces con los ticks.
    const float caida = std::exp (-1.0f / (0.035f * sr));

    const int canales = out.getNumChannels();
    for (int i = 0; i < n; ++i)
    {
        const float v = std::sin (clickPhase) * clickEnv;
        clickPhase += paso;
        if (clickPhase > juce::MathConstants<float>::twoPi)
            clickPhase -= juce::MathConstants<float>::twoPi;
        clickEnv *= caida;

        for (int ch = 0; ch < canales; ++ch)
            out.addSample (ch, offset + i, v);

        if (clickEnv <= 1.0e-4f) { clickEnv = 0.0f; break; }
    }
}

void AudioEngine::renderClips (juce::AudioBuffer<float>& out, int offset, int n,
                               double pos, double porCompas) noexcept
{
    if (clips == nullptr || clips->n <= 0) return;

    const int canales = out.getNumChannels();
    const auto ini = (std::int64_t) pos;
    const auto fin = ini + n;

    //  LO QUE DURA UN PASO, para el desfase dentro del compas. Se saca de
    //  `porCompas` y de `pasosPorCompas()` y no de `samplesPerStepNow()`: son
    //  la misma cifra, pero derivarla de la que ya llego es lo que garantiza
    //  que el clip suene EXACTAMENTE donde el dibujo lo pone -que es la cuenta
    //  que `refreshSong` hace con las mismas dos- en vez de a un redondeo de
    //  distancia. Fuera del bucle porque no depende del clip.
    const double porPaso = porCompas / (double) juce::jmax (1, pasosPorCompas());

    std::int64_t inis[kMaxClips], fins[kMaxClips];
    for (int i = 0; i < clips->n; ++i)
    {
        const ClipAudio& c = clips->c[(size_t) i];
        inis[i] = (std::int64_t) ((double) c.compas * porCompas + (double) c.paso * porPaso);
        fins[i] = inis[i] + (c.fuente != nullptr ? juce::jmax (0, c.largo) : 0);
    }

    for (int i = 0; i < clips->n; ++i)
    {
        const ClipAudio& c = clips->c[(size_t) i];
        if (c.fuente == nullptr || c.largo <= 0) continue;
        if (pistaMute[(size_t) juce::jlimit (0, kAudioTracks - 1, c.pista)]
                .load (std::memory_order_relaxed)) continue;

        const auto cIni = inis[i];
        const auto cFin = fins[i];
        if (fin <= cIni || ini >= cFin) continue;          // no toca este segmento

        //  LS1 lo pisado con el vecino de la pista se funde a potencia igual.
        std::int64_t entra = 0, sale = 0;
        for (int j = 0; j < clips->n; ++j)
        {
            if (j == i || clips->c[(size_t) j].pista != c.pista || fins[j] <= inis[j]) continue;
            if (inis[j] < cIni && fins[j] > cIni && fins[j] < cFin) entra = juce::jmax (entra, fins[j] - cIni);
            if (inis[j] > cIni && inis[j] < cFin && fins[j] > cFin) sale  = juce::jmax (sale,  cFin - inis[j]);
        }

        //  El trozo que se solapa, en coordenadas de la cancion y de la fuente.
        const auto desdeCancion = juce::jmax (ini, cIni);
        const auto hastaCancion = juce::jmin (fin, cFin);
        const int  cuantas      = (int) (hastaCancion - desdeCancion);
        if (cuantas <= 0) continue;

        const auto  enFuente = (std::int64_t) c.desde + (desdeCancion - cIni);
        const auto& src      = c.fuente->buffer;
        const int   srcLen   = src.getNumSamples();
        if (enFuente < 0 || enFuente >= srcLen) continue;

        const int  copiar  = juce::jmin (cuantas, (int) (srcLen - enFuente));
        const int  destino = offset + (int) (desdeCancion - ini);
        const int  srcCh   = juce::jmax (1, src.getNumChannels());

        const auto dentro = desdeCancion - cIni;          // muestra del clip donde empieza
        if ((entra <= 0 || dentro >= entra) && (sale <= 0 || dentro + copiar <= c.largo - sale))
        {
            for (int ch = 0; ch < canales; ++ch)
                out.addFrom (ch, destino, src, juce::jmin (ch, srcCh - 1),
                             (int) enFuente, copiar, c.gain);
            continue;
        }

        constexpr float medioPi = juce::MathConstants<float>::halfPi;
        for (int k = 0; k < copiar; ++k)
        {
            const auto m = dentro + k;
            float g = c.gain;
            if (entra > 0 && m < entra)
                g *= std::sin (medioPi * ((float) m + 0.5f) / (float) entra);
            if (sale > 0 && m >= c.largo - sale)
                g *= std::cos (medioPi * ((float) (m - (c.largo - sale)) + 0.5f) / (float) sale);
            for (int ch = 0; ch < canales; ++ch)
                out.addSample (ch, destino + k,
                               g * src.getSample (juce::jmin (ch, srcCh - 1), (int) enFuente + k));
        }
    }
}

//  LOS PARAMETROS DE UN EFECTO, EN UN SOLO SITIO — y ahora de verdad.
//
//  Esta funcion era un `switch (fx * 3 + par)` con TREINTA Y TRES casos
//  escritos uno a uno, bajo una cabecera que decia «los veintiun parametros» y
//  ya mentia. Con veintiun tipos serian sesenta y tres, y lo que hace caro ese
//  numero no es escribirlo: es que un caso que falte cae en el `default` y
//  entonces el mando se mueve y no pasa nada, sin un aviso de nadie.
//
//  Con `fxP` es una escritura. Quedan DOS excepciones y las dos son reales:
//
//   · El EQ guarda su ANCHO y su SALIDA dentro de `Eq5` porque alli no son un
//     numero sino un estado — `ponAncho` marca los coeficientes por recalcular
//     y `ponSalida` a proposito no lo hace—. `fxP` sigue siendo el dueno del
//     valor (es lo que se guarda y lo que viaja al rebote); `eqFx` es donde se
//     APLICA. Lo dice ya el comentario de `Eq5::ponAncho`: «los dos viven en
//     fxParams como los de cualquier otro efecto; aqui solo se aplican».
//   · La mezcla se acota a 0..1 en la puerta, como hacia `setDynMix`.
void AudioEngine::setFxParam (int canal, int fx, int par, float v) noexcept
{
    //  CUATRO Y NO TRES, y esto era un parametro que NO SE PODIA ESCRIBIR.
    //
    //  El cuarto -el enganche del modulador- se anadio con el reloj derivado:
    //  el motor le hizo sitio en `fxP`, el fichero de proyecto pasó a guardar
    //  cuatro por tipo y `getFxParam` ya contestaba por los cuatro. Esta
    //  guarda se quedó en tres, asi que TODO el que intentaba escribirlo
    //  -incluido `applyState` al abrir un proyecto- se iba por el `return` sin
    //  que nada fallara: el enganche estaba vivo, medido y era de solo
    //  lectura. Lo canto `Tests/presets.py` con «PHA repite los numeros de
    //  CORCHEA»: dos presets que solo se diferencian en la division del compas
    //  salian identicos, con el cuarto en 0.000000 en los dos.
    if (! juce::isPositiveAndBelow (fx, kNumFx)
        || ! juce::isPositiveAndBelow (par, kNumParFx)) return;

    //  Y UN NO-FINITO NO ENTRA, que es la guarda que faltaba y costaba un
    //  SEGMENTATION FAULT. Medido: `setFxParam (canal, kFxDly, 0, NaN)` mata
    //  la app. El camino entero, que es corto: el tiempo de DLY se guarda tal cual;
    //  el bloque lo pasa por `juce::jlimit (1.0f, sr-1, t)` y **jlimit no
    //  atrapa un NaN** -son dos comparaciones y las dos son falsas con NaN,
    //  asi que devuelve el NaN intacto-; el suavizado lo arrastra a
    //  `Inserto::smDlySamp`; y `juce::dsp::DelayLine::setDelay` convierte eso a un
    //  indice entero, que con NaN es basura, y `popSample` lee fuera del
    //  array. No es un ruido raro: es la app cerrandose.
    //
    //  Y LA CASA YA LO SABIA A MEDIAS. Cuatro lineas debajo de ese `jlimit`
    //  esta escrito *«se pregunta por lo finito porque comparar con NaN
    //  siempre es falso»*, y era para la REALIMENTACION. La misma frase valia
    //  para el tiempo y nadie la aplico ahi: la regla estaba dicha y no puesta.
    //
    //  SE ATRAPA EN LA PUERTA Y NO EN CADA ETAPA. Por aqui entran los noventa
    //  parametros -la cara, la automatizacion, el fichero de proyecto y los
    //  presets-, asi que un `isfinite` aqui cubre los treinta efectos; el
    //  mismo arreglo repartido por las etapas serian noventa sitios donde
    //  acordarse. Cuesta una comparacion por movimiento de mando, que es cosa
    //  del hilo de mensajes y no del de audio.
    //
    //  Y un no-finito no se guarda como cero, que seria inventarse un valor:
    //  se DESCARTA, o sea que el mando se queda donde estaba. Un fichero
    //  corrupto no puede mover un mando a ningun sitio.
    if (! std::isfinite (v)) return;

    //  `fxParamDe` es quien sabe que un envio ignora el canal, asi que aqui no
    //  hay una segunda copia de esa condicion.
    fxParamDe (canal, fx, par).store (par == 2 ? juce::jlimit (0.0f, 1.0f, v) : v,
                                      std::memory_order_relaxed);
    tocaCanal (canalDeParam (canal, fx));   // cpu#vela

    if (fx == kFxEq)
    {
        if (par == 0) insDe (canal).eqFx.ponAncho  (v);
        else if (par == 1) insDe (canal).eqFx.ponSalida (v);
    }
}

//  LOS EVENTOS DE ESTE PASO, del hilo de audio. Un barrido lineal de la tabla
//  entera y no un cursor: un cursor hay que re-buscarlo en cada salto -el
//  bucle de un tramo, volver al compas cero, el arranque- y un cursor mal
//  colocado deja la automatizacion muda sin que nada falle. Cuatro mil enteros
//  comparados ocho veces por segundo es lo que cuesta no tener ese fallo.
void AudioEngine::aplicaAutomacion (int paso) noexcept
{
    if (autom == nullptr || autom->n <= 0) return;
    if (autoEscribe.load (std::memory_order_relaxed)) return;   // escribir apaga leer

    for (int i = 0; i < autom->n; ++i)
    {
        const auto& ev = autom->e[(size_t) i];
        if (ev.paso == paso) setFxParam (ev.canal, ev.fx, ev.par, ev.valor);
    }
}

//  Se publica igual que la de clips y por lo mismo. Sin referencias que
//  contar: los eventos son POD.
void AudioEngine::publicaAutomacion (const EventoAuto* entrada, int cuantos) noexcept
{
    auto* t = new TablaAuto();
    t->n = juce::jlimit (0, kMaxAuto, cuantos);
    for (int i = 0; i < t->n; ++i) t->e[(size_t) i] = entrada[i];
    {
        const juce::SpinLock::ScopedLockType sl (autoCopiaLock);
        *autoCopia = *t;
    }

    //  Y se recoge lo anterior ANTES de publicar, como con los clips.
    autoRetiradas.drain ([] (TablaAuto* v) { delete v; });
    if (auto* anterior = pendingAuto.exchange (t, std::memory_order_release)) delete anterior;
}

//  LA TABLA SE CONSTRUYE ENTERA Y SE PUBLICA DE UNA VEZ. Modificarla en su
//  sitio seria una lectura rota a medio bloque; un cerrojo esta prohibido.
void AudioEngine::publicaClips (const ClipAudio* entrada, int cuantos) noexcept
{
    auto* t = new TablaClips();
    t->n = juce::jlimit (0, kMaxClips, cuantos);
    for (int i = 0; i < t->n; ++i)
    {
        t->c[(size_t) i] = entrada[i];
        //  La tabla se queda una referencia de cada fuente MIENTRAS VIVA: sin
        //  esto, soltar el pad del que salio el clip dejaria al hilo de audio
        //  leyendo memoria liberada.
        if (t->c[(size_t) i].fuente != nullptr)
            t->c[(size_t) i].fuente->incReferenceCount();
    }

    //  Y SE RECOGE ANTES DE PUBLICAR, no solo en el temporizador: asi la cola
    //  de retiradas esta vacia casi siempre y la unica forma de llenarla es
    //  publicar dieciseis veces dentro de un mismo bloque de audio.
    clipsRetiradas.drain ([] (TablaClips* v) { sueltaTabla (v); });

    {
        const juce::SpinLock::ScopedLockType sl (clipsCaraLock);
        clipsCara = *t;
    }
    if (auto* anterior = pendingClips.exchange (t, std::memory_order_release))
        sueltaTabla (anterior);          // nadie llego a adoptarla: es nuestra
}

//  LS2 bajo el cerrojo de `s`: mientras se tiene, la tabla que nombra su cara
//  sigue viva, y `publicaClips` se queda sus referencias antes de soltarlo.
void AudioEngine::copiaClipsDe (const AudioEngine& s, int pista) noexcept
{
    std::array<ClipAudio, kMaxClips> sel {};
    const juce::SpinLock::ScopedLockType sl (s.clipsCaraLock);
    int n = 0;
    for (int i = 0; i < s.clipsCara.n; ++i)
        if (pista < 0 || s.clipsCara.c[(size_t) i].pista == pista)
            sel[(size_t) n++] = s.clipsCara.c[(size_t) i];
    publicaClips (sel.data(), n);
}

int AudioEngine::clipsPublicados (int pista) const noexcept
{
    const juce::SpinLock::ScopedLockType sl (clipsCaraLock);
    int n = 0;
    for (int i = 0; i < clipsCara.n; ++i)
        if (clipsCara.c[(size_t) i].fuente != nullptr && clipsCara.c[(size_t) i].largo > 0
            && (pista < 0 || clipsCara.c[(size_t) i].pista == pista)) ++n;
    return n;
}

//  Suelta una tabla y las referencias que se quedo. SIEMPRE en el hilo de
//  mensajes: `decReferenceCount` puede acabar en un `delete`, que es lo que el
//  hilo de audio no puede hacer.
void AudioEngine::sueltaTabla (TablaClips* t) noexcept
{
    if (t == nullptr) return;
    for (int i = 0; i < t->n; ++i)
        if (t->c[(size_t) i].fuente != nullptr)
            t->c[(size_t) i].fuente->decReferenceCount();
    delete t;
}

//  LOS BLOQUES DE LA CANCION, por el mismo camino que los clips y sin
//  referencias que contar: un bloque son siete enteros. La copia de mensajes
//  (`bloquesCara`) se queda para quien pregunta desde fuera del audio.
void AudioEngine::publicaBloques (const BloqueSong* entrada, int cuantos) noexcept
{
    //  SI NO HA CAMBIADO NADA, NO SE PUBLICA. `refreshSong` corre treinta veces
    //  por segundo con la ficha delante, y publicar por fotograma seria una
    //  tabla nueva -y una retirada- cada 33 ms: la cola de retiradas tiene
    //  dieciseis huecos y se drena en el temporizador, asi que llenarla es
    //  perder tablas. Es la misma comparacion que ya hacen `setSource` y
    //  `setAudio` de la rejilla, y por lo mismo.
    {
        const int n = juce::jlimit (0, kMaxBloques, cuantos);
        if (n == bloquesCara.n
            && (n == 0 || std::memcmp (bloquesCara.b.data(), entrada,
                                       (size_t) n * sizeof (BloqueSong)) == 0))
            return;
    }

    auto* t = new TablaBloques (bloquesCara);   // LS4 con los marcadores que ya hubiera
    t->n = juce::jlimit (0, kMaxBloques, cuantos);
    for (int i = 0; i < t->n; ++i) t->b[(size_t) i] = entrada[i];
    bloquesCara = *t;

    bloquesRetiradas.drain ([] (TablaBloques* v) { delete v; });
    if (auto* anterior = pendingBloques.exchange (t, std::memory_order_release)) delete anterior;
}

void AudioEngine::publicaMarcadores (const MarcadorSong* entrada, int cuantas) noexcept
{
    const int n = juce::jlimit (0, kMaxMarcadores, cuantas);
    if (n == bloquesCara.nm
        && (n == 0 || std::memcmp (bloquesCara.m.data(), entrada, (size_t) n * sizeof (MarcadorSong)) == 0))
        return;

    auto* t = new TablaBloques (bloquesCara);
    t->nm = n;
    for (int i = 0; i < n; ++i) t->m[(size_t) i] = entrada[i];
    bloquesCara = *t;

    bloquesRetiradas.drain ([] (TablaBloques* v) { delete v; });
    if (auto* anterior = pendingBloques.exchange (t, std::memory_order_release)) delete anterior;
}

//  LS4 lo que los marcadores le hacen al paso que acaba de avanzar. Hilo de audio.
int AudioEngine::aplicaMarcadores (int previo, int paso, int total, int pc, bool& pausa, bool soloMira) noexcept
{
    pausa = false;
    if (bloques == nullptr || bloques->nm <= 0) { reanudaEn = -1; return paso; }
    const auto& t = *bloques;
    const bool vivo = marcadoresEnVivo.load (std::memory_order_relaxed);
    auto pos = [&] (int i) { return t.m[(size_t) i].compas * pc + t.m[(size_t) i].paso; };
    auto busca = [&] (int tipo)
    {
        for (int i = 0; i < t.nm; ++i)
            if (t.m[(size_t) i].tipo == tipo && pos (i) < total) return pos (i);
        return -1;
    };

    if (previo < 0)
    {
        if (vivo && reanudaEn >= 0 && reanudaEn < total) { const int r = reanudaEn; reanudaEn = -1; return r; }
        reanudaEn = -1;
        const int ini = busca (kMarcaInicio);
        return ini >= 0 ? ini : paso;
    }

    if (paso == 0 && previo == total - 1)
    {
        const int b = vivo ? busca (kMarcaBucle) : -1;
        const int ini = busca (kMarcaInicio);
        paso = b >= 0 ? b : (ini >= 0 ? ini : paso);
    }

    for (int i = 0; i < t.nm; ++i)
    {
        if (pos (i) != paso) continue;
        if (t.m[(size_t) i].tipo == kMarcaSalto)
        {
            int sig = -1;
            for (int j = 0; j < t.nm; ++j)
                if (pos (j) > paso && pos (j) < total && (sig < 0 || pos (j) < sig)) sig = pos (j);
            if (sig >= 0) return sig;
        }
        else if (t.m[(size_t) i].tipo == kMarcaPausa && vivo)
        {
            pausa = true;
            if (soloMira) continue;
            reanudaEn = paso;
            playing.store (false, std::memory_order_relaxed);
            pausaMarcador.store (true, std::memory_order_relaxed);
        }
    }
    return paso;
}

//  LS4 cuantos pasos suenan de 0 a `fin` con INICIO y SALTO, igual que los recorre el motor.
int AudioEngine::pasosTocados (int fin, int pc) const noexcept
{
    const auto& t = bloquesCara;
    if (t.nm <= 0 || fin <= 0) return fin;
    auto pos = [&] (int i) { return t.m[(size_t) i].compas * pc + t.m[(size_t) i].paso; };
    int p = 0;
    for (int i = 0; i < t.nm; ++i)
        if (t.m[(size_t) i].tipo == kMarcaInicio && pos (i) < fin) { p = pos (i); break; }
    int n = 0;
    while (p < fin && n <= fin)
    {
        ++n;
        int q = p + 1;
        for (int i = 0; i < t.nm; ++i)
        {
            if (t.m[(size_t) i].tipo != kMarcaSalto || pos (i) != q) continue;
            int sig = -1;
            for (int j = 0; j < t.nm; ++j)
                if (pos (j) > q && (sig < 0 || pos (j) < sig)) sig = pos (j);
            if (sig >= 0) q = sig;
            break;
        }
        p = q;
    }
    return n;
}

void AudioEngine::collectRetiredSamples() noexcept
{
    retired.drain ([] (SampleBuffer* p) { if (p) p->decReferenceCount(); });
    clipsRetiradas.drain ([] (TablaClips* t) { sueltaTabla (t); });
    bloquesRetiradas.drain ([] (TablaBloques* t) { delete t; });
}

//  The silhouette's columns, oldest first. Cosmetic like copyScope: a torn
//  column while the audio thread writes one is a pixel, not a fault.
int AudioEngine::copyScopeColumns (float* dstMin, float* dstMax, int n) noexcept
{
    n = juce::jlimit (0, kScopeCols, n);
    const int ci = scopeColWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
    {
        const int k = (ci - n + i) & (kScopeCols - 1);
        dstMin[i] = scopeColMin[(size_t) k];
        dstMax[i] = scopeColMax[(size_t) k];
    }
    return n;
}

void AudioEngine::copyScope (float* dst, int n) noexcept
{
    const int wi = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dst[i] = scope[(size_t) ((wi - n + i) & (kScopeSize - 1))];
}

//  Los dos del efecto MIRADO, del hilo de mensajes y por el mismo camino que
//  copyScope. Ver AudioEngine::miraFx.
void AudioEngine::copyFxScope (float* pre, float* post, int n) noexcept
{
    const int wi = mirWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
    {
        const size_t k = (size_t) ((wi - n + i) & (kFxScope - 1));
        pre[i]  = mirPre[k];
        post[i] = mirPost[k];
    }
}

void AudioEngine::setStep (int patternIdx, int step, int pad, bool on) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return;
    const std::uint64_t bit = (std::uint64_t) 1u << pad;
    std::uint64_t cur = patternBank[(size_t) patternIdx][(size_t) step].load (std::memory_order_relaxed);
    cur = on ? (cur | bit) : (cur & ~bit);
    patternBank[(size_t) patternIdx][(size_t) step].store (cur, std::memory_order_relaxed);
}

void AudioEngine::clearPattern (int patternIdx) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns) return;
    for (auto& m : patternBank[(size_t) patternIdx]) m.store (0, std::memory_order_relaxed);
    //  Y las notas de mas del acorde: vaciar un patron y que siguiera sonando
    //  un acorde encima de nada es lo que pasaba sin esto.
    for (auto& fila : stepChord[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepNudge[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepMarcas[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepLock[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepLen[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepPLock[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    //  Y LA NOTA, LA FUERZA Y LA REPETICION, que faltaban.
    //
    //  Un paso son NUEVE campos -la lista canonica esta en copiarFila- y esta
    //  funcion vaciaba seis: la nota, la fuerza y el redoble se quedaban
    //  puestos. No se oye mientras la casilla esta apagada, y por eso duro:
    //  el dia que vuelves a encender ese paso suena con la nota del patron que
    //  borraste. VACIAR tiene que dejar el patron como uno recien nacido.
    for (auto& fila : stepNote[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (0, std::memory_order_relaxed);
    for (auto& fila : stepVel[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (127, std::memory_order_relaxed);
    for (auto& fila : stepRoll[(size_t) patternIdx])
        for (auto& celda : fila) celda.store (1, std::memory_order_relaxed);
}

void AudioEngine::setPatternLength (int patternIdx, int len) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns) return;
    patternLength[(size_t) patternIdx].store (juce::jlimit (kMinPatLen, kMaxPatLen, len), std::memory_order_relaxed);
}

int AudioEngine::getPatternLength (int patternIdx) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns) return kLargoPorDefecto;
    return patternLength[(size_t) patternIdx].load (std::memory_order_relaxed);
}

void AudioEngine::setStepNote (int patternIdx, int step, int pad, int semis) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return;
    stepNote[(size_t) patternIdx][(size_t) step][(size_t) pad].store ((std::int8_t) juce::jlimit (-24, 24, semis), std::memory_order_relaxed);
}

//  EL EMPUJON DE CADA PASO. Ver setStepNudge.
void AudioEngine::setStepNudge (int patternIdx, int step, int pad, int centesimas) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    //  Acotado a media casilla: mas que eso no es un empujon, es escribir el
    //  paso en otro sitio, y para eso esta la rejilla.
    stepNudge[(size_t) patternIdx][(size_t) step][(size_t) pad]
        .store ((std::int8_t) juce::jlimit (-50, 50, centesimas), std::memory_order_relaxed);
}

//  EL LARGO DE LA NOTA. Ver la cabecera: en CUARTOS de paso, y cero es
//  "suelta", que es lo que vale un patron escrito antes de que esto existiera.
void AudioEngine::setStepLen (int patternIdx, int step, int pad, int cuartos) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    stepLen[(size_t) patternIdx][(size_t) step][(size_t) pad]
        .store ((std::uint16_t) juce::jlimit (0, kLenMax, cuartos), std::memory_order_relaxed);
}

int AudioEngine::getStepLen (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return kLenSuelto;
    return (int) stepLen[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
}

void AudioEngine::setStepMarcas (int patternIdx, int step, int pad, int v) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    stepMarcas[(size_t) patternIdx][(size_t) step][(size_t) pad]
        .store ((std::uint8_t) (v & (kMarcaFlam | kMarcaGlide)), std::memory_order_relaxed);
}

void AudioEngine::setPadArp (int pad, int modo, int div, int octavas) noexcept
{
    if (pad < 0 || pad >= kNumPads) return;
    const int m = juce::jlimit (0, kModosArp - 1, modo);
    const int d = juce::jlimit (1, kArpDivMax, div) - 1;
    const int o = juce::jlimit (1, kArpOctMax, octavas) - 1;
    padArp[(size_t) pad].store ((std::uint8_t) (m | (d << 3) | (o << 5)), std::memory_order_relaxed);
}

int AudioEngine::getPadArpModo (int pad) const noexcept
{ return pad >= 0 && pad < kNumPads ? juce::jlimit (0, kModosArp - 1, padArp[(size_t) pad].load (std::memory_order_relaxed) & 7) : 0; }
int AudioEngine::getPadArpDiv (int pad) const noexcept
{ return pad >= 0 && pad < kNumPads ? ((padArp[(size_t) pad].load (std::memory_order_relaxed) >> 3) & 3) + 1 : 1; }
int AudioEngine::getPadArpOct (int pad) const noexcept
{ return pad >= 0 && pad < kNumPads ? juce::jlimit (1, kArpOctMax, ((padArp[(size_t) pad].load (std::memory_order_relaxed) >> 5) & 3) + 1) : 1; }

int AudioEngine::getStepMarcas (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return 0;
    return (int) stepMarcas[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
}

void AudioEngine::setStepMarca (int patternIdx, int step, int pad, int marca, bool on) noexcept
{
    const int v = getStepMarcas (patternIdx, step, pad);
    setStepMarcas (patternIdx, step, pad, on ? (v | marca) : (v & ~marca));
}

bool AudioEngine::getStepMarca (int patternIdx, int step, int pad, int marca) const noexcept
{
    return (getStepMarcas (patternIdx, step, pad) & marca) != 0;
}

int AudioEngine::getStepNudge (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return 0;
    return (int) stepNudge[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
}

//  EL BLOQUEO DEL CORTE. Ver setStepLock. Guardado desplazado un uno, que el
//  cero es lo que vale un patron escrito antes de que esto existiera y tiene
//  que seguir queriendo decir "este paso no toca el filtro".
void AudioEngine::setStepLock (int patternIdx, int step, int pad, int porCiento) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    const int v = porCiento < 0 ? 0 : juce::jlimit (0, 100, porCiento) + 1;
    stepLock[(size_t) patternIdx][(size_t) step][(size_t) pad]
        .store ((std::int8_t) v, std::memory_order_relaxed);
}

int AudioEngine::getStepLock (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return kNoLock;
    const int v = (int) stepLock[(size_t) patternIdx][(size_t) step][(size_t) pad]
                      .load (std::memory_order_relaxed);
    return v <= 0 ? kNoLock : v - 1;
}

//  LOS OTROS CUATRO BLOQUEOS. Ver setStepPLock: un byte por bloqueo dentro de
//  un uint32, desplazados un uno por la misma razon que el del corte.
std::uint32_t AudioEngine::getStepPLockRaw (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return 0;
    return stepPLock[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
}

void AudioEngine::setStepPLockRaw (int patternIdx, int step, int pad, std::uint32_t v) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    stepPLock[(size_t) patternIdx][(size_t) step][(size_t) pad].store (v, std::memory_order_relaxed);
}

void AudioEngine::setStepPLock (int patternIdx, int step, int pad, int cual, int porCiento) noexcept
{
    if (cual < 0 || cual >= kNumPLocks) return;
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return;
    const std::uint32_t byte = (std::uint32_t) (porCiento < 0 ? 0 : juce::jlimit (0, 100, porCiento) + 1);
    const int desp = cual * 8;
    auto& celda = stepPLock[(size_t) patternIdx][(size_t) step][(size_t) pad];
    //  Lectura, modificacion y escritura de un atomico que solo escribe el
    //  hilo de mensajes: el de audio SOLO lee este paquete, asi que no hay
    //  carrera que resolver y no hace falta un CAS.
    const std::uint32_t v = celda.load (std::memory_order_relaxed);
    celda.store ((v & ~((std::uint32_t) 0xff << desp)) | (byte << desp), std::memory_order_relaxed);
}

int AudioEngine::getStepPLock (int patternIdx, int step, int pad, int cual) const noexcept
{
    if (cual < 0 || cual >= kNumPLocks) return kNoPLock;
    const std::uint32_t v = getStepPLockRaw (patternIdx, step, pad);
    const int byte = (int) ((v >> (cual * 8)) & 0xff);
    return byte <= 0 ? kNoPLock : byte - 1;
}

//  LAS SIETE NOTAS DE MAS. Ver stepChord: un byte por nota en los bits 0..55 y
//  un bit de presencia por nota en los bits 56..62, porque el cero es un
//  semitono valido -la nota tal cual- y no puede significar "ninguna".
void AudioEngine::setStepExtra (int patternIdx, int step, int pad, int indice, int semis, bool puesta) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads || indice < 0 || indice >= kExtraNotes) return;

    auto& celda = stepChord[(size_t) patternIdx][(size_t) step][(size_t) pad];
    std::uint64_t v = celda.load (std::memory_order_relaxed);
    const unsigned sh = (unsigned) indice * 8u;
    v &= ~((std::uint64_t) 0xFFu << sh);
    v |= ((std::uint64_t) (std::uint8_t) (std::int8_t) juce::jlimit (-24, 24, semis)) << sh;
    const std::uint64_t bit = (std::uint64_t) 1u << (56u + (unsigned) indice);
    if (puesta) v |= bit; else v &= ~bit;
    celda.store (v, std::memory_order_relaxed);
}

int AudioEngine::getStepExtra (int patternIdx, int step, int pad, int indice) const noexcept
{
    if (indice < 0 || indice >= kExtraNotes) return -128;
    const auto v = getStepChordRaw (patternIdx, step, pad);
    if ((v & ((std::uint64_t) 1u << (56u + (unsigned) indice))) == 0) return -128;
    return (int) (std::int8_t) ((v >> ((unsigned) indice * 8u)) & 0xFFu);
}

void AudioEngine::clearStepExtras (int patternIdx, int step, int pad) noexcept
{
    setStepChordRaw (patternIdx, step, pad, 0);
}

//  UN PASO VACIO, EN UN SOLO SITIO.
//
//  Un paso son NUEVE campos y habia TRES sitios vaciando tres subconjuntos
//  distintos: clearPattern se dejaba nota, fuerza y redoble; el VACIAR del
//  piano se dejaba fuerza, redoble, largo, empujon, bloqueo y los cuatro
//  empaquetados; y EUCLIDES reescribia la fila sin tocar largo, bloqueo,
//  acorde ni empaquetados - bajo un comentario que dice que dejar pasos a
//  medias convierte "cinco golpes" en "cinco golpes y lo que hubiera".
//
//  La lista canonica ya existia en copiarFila, que es quien tiene que llevarse
//  el paso entero para que una copia siga siendo la misma figura. Aqui esta
//  escrita una vez y la usan los tres.
//
//  No apaga la casilla: quien llama decide si el paso suena. EUCLIDES enciende
//  justo despues y el VACIAR del piano apaga; mezclarlo aqui obligaria a los
//  dos a deshacer la mitad de lo que esto hace.
void AudioEngine::vaciaPaso (int patternIdx, int step, int pad) noexcept
{
    setStepNote    (patternIdx, step, pad, 0);
    setStepVel     (patternIdx, step, pad, 127);
    setStepRoll    (patternIdx, step, pad, 1);
    setStepLen     (patternIdx, step, pad, kLenSuelto);
    setStepNudge   (patternIdx, step, pad, 0);
    setStepLock    (patternIdx, step, pad, kNoLock);
    setStepChordRaw (patternIdx, step, pad, 0);
    setStepPLockRaw (patternIdx, step, pad, 0);
    setStepMarcas   (patternIdx, step, pad, 0);
}

//  LEER Y ESCRIBIR UN PASO ENTERO. Ver el comentario de `Paso` en la cabecera:
//  los que VACIABAN ya tenian su lista en un sitio y los que COPIAN seguian
//  con una propia -tres campos COPIAR PATRON, cuatro DESPLAZAR y DOBLAR- y
//  ninguna prueba los ejecutaba.
//
//  `escribePaso` escribe tambien el "suena", al reves que `vaciaPaso`: alli
//  quien llama decide si el paso suena porque EUCLIDES enciende justo despues,
//  y aqui lo que se pega ES el paso de origen, encendido incluido. Eso es lo
//  que hace que pegar deje el destino limpio en vez de una capa encima.
AudioEngine::Paso AudioEngine::leePaso (int patternIdx, int step, int pad) const noexcept
{
    Paso s;
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps
        || pad < 0 || pad >= kNumPads) return s;

    const std::uint64_t bit = (std::uint64_t) 1u << pad;
    s.on       = (patternBank[(size_t) patternIdx][(size_t) step].load (std::memory_order_relaxed) & bit) != 0;
    s.nota     = (std::int8_t)   getStepNote  (patternIdx, step, pad);
    s.empujon  = (std::int8_t)   getStepNudge (patternIdx, step, pad);
    s.corte    = (std::int8_t)   getStepLock  (patternIdx, step, pad);
    s.vel      = (std::uint8_t)  getStepVel   (patternIdx, step, pad);
    s.roll     = (std::uint8_t)  getStepRoll  (patternIdx, step, pad);
    s.largo    = (std::uint16_t) getStepLen   (patternIdx, step, pad);
    s.acorde   = getStepChordRaw (patternIdx, step, pad);
    s.bloqueos = getStepPLockRaw (patternIdx, step, pad);
    s.marcas   = (std::uint8_t) getStepMarcas (patternIdx, step, pad);
    return s;
}

void AudioEngine::escribePaso (int patternIdx, int step, int pad, const Paso& s) noexcept
{
    setStep         (patternIdx, step, pad, s.on);
    setStepNote     (patternIdx, step, pad, s.nota);
    setStepVel      (patternIdx, step, pad, s.vel);
    setStepRoll     (patternIdx, step, pad, s.roll);
    setStepLen      (patternIdx, step, pad, s.largo);
    setStepNudge    (patternIdx, step, pad, s.empujon);
    setStepLock     (patternIdx, step, pad, s.corte);
    setStepChordRaw (patternIdx, step, pad, s.acorde);
    setStepPLockRaw (patternIdx, step, pad, s.bloqueos);
    setStepMarcas   (patternIdx, step, pad, s.marcas);
}

//  EL MAXIMO COMUN DIVISOR DE TODO LO ESCRITO. Ver `mcdOcupacion` en la
//  cabecera: dice hasta donde se puede ENGORDAR el paso guardado sin perder
//  nada. El indice 0 no se mira porque el mcd con cero es el otro numero, o
//  sea que un patron que solo tiene el golpe del uno diria «cualquiera», que
//  es justo lo que es.
int AudioEngine::mcdOcupacion() const noexcept
{
    int g = 0;

    for (int p = 0; p < kNumPatterns; ++p)
    {
        //  EL LARGO CUENTA IGUAL QUE UN GOLPE. Un patron de 12 pasos con todo
        //  en indices pares no se puede engordar al doble: el bucle acabaria
        //  en el paso 6, que es el mismo sitio, pero un largo IMPAR en pasos
        //  nuevos no existe. Dejarlo fuera fue el primer borrador y partia el
        //  bucle por la mitad en las rejillas de tresillo.
        g = mcd (g, getPatternLength (p));

        for (int s = 1; s < kNumSteps; ++s)
            for (int pad = 0; pad < kNumPads; ++pad)
                if (leePaso (p, s, pad).on) { g = mcd (g, s); break; }
    }

    return g > 0 ? g : 1;
}

//  EL REMAPEO DEL PASO GUARDADO. Ver `remapeaPaso` en la cabecera.
//
//  DOS RECORRIDOS Y NO UNO: el primero no escribe NADA y solo comprueba que
//  todas las cuentas salen enteras y que el resultado cabe en `kNumSteps`. La
//  version anterior mezclaba comprobar y escribir, asi que cuando algo no
//  cabia ya habia medio patron movido y lo que sobraba se tiraba en silencio -
//  el mismo fallo que el acorde que cargaba solo la tonica. Ahora, o entra
//  entero o no se ha tocado un byte.
//
//  Y SE LEE LA COLUMNA ENTERA DE UN PAD, SE VACIA, Y SE VUELVE A ESCRIBIR. La
//  otra forma -mover paso a paso en el sitio- tiene que ir de atras hacia
//  delante al afinar y al reves al engordar, porque si no un paso pisa a otro
//  que aun no se ha leido; son dos recorridos, dos razones para equivocarse y
//  cero motivo, porque la columna de un pad son 192 pasos y cabe en la pila.
AudioEngine::RemapeoPaso AudioEngine::midePaso (int unidadesViejas, int unidadesNuevas) const noexcept
{
    RemapeoPaso r;
    if (unidadesViejas <= 0 || unidadesNuevas <= 0) return r;
    if (unidadesViejas == unidadesNuevas) { r.cabe = true; return r; }

    //  Y LA CUENTA SE TERMINA AUNQUE YA SE SEPA QUE NO VALE. Devolver en
    //  cuanto una division no salia entera dejaba `pasosPedidos` en cero, y
    //  el renglon de estado decia «pediria 0 pasos», que no es un numero: es
    //  la ausencia de uno. Lo canto una rotura a proposito.
    int  pedidos = 0;
    bool exacto  = true;

    for (int p = 0; p < kNumPatterns; ++p)
    {
        const long long largo = (long long) getPatternLength (p) * unidadesViejas;
        if (largo % unidadesNuevas != 0) exacto = false;
        pedidos = juce::jmax (pedidos, (int) ((largo + unidadesNuevas - 1) / unidadesNuevas));

        for (int s = 0; s < kNumSteps; ++s)
            for (int pad = 0; pad < kNumPads; ++pad)
                if (leePaso (p, s, pad).on)
                {
                    const long long sitio = (long long) s * unidadesViejas;
                    if (sitio % unidadesNuevas != 0) exacto = false;
                    pedidos = juce::jmax (pedidos, (int) (sitio / unidadesNuevas) + 1);
                }
    }

    r.pasosPedidos = pedidos;
    r.cabe = (exacto && pedidos <= kNumSteps && pedidos >= kMinPatLen);
    return r;
}

AudioEngine::RemapeoPaso AudioEngine::remapeaPaso (int unidadesViejas, int unidadesNuevas) noexcept
{
    RemapeoPaso r = midePaso (unidadesViejas, unidadesNuevas);
    if (! r.cabe || unidadesViejas == unidadesNuevas) return r;

    for (int p = 0; p < kNumPatterns; ++p)
    {
        for (int pad = 0; pad < kNumPads; ++pad)
        {
            //  La columna de un pad cabe en la pila: 192 pasos por 24 bytes.
            Paso col[kNumSteps];
            bool hay = false;
            for (int s = 0; s < kNumSteps; ++s)
            {
                col[s] = leePaso (p, s, pad);
                hay = hay || col[s].on;
            }
            if (! hay) continue;

            //  `vaciaPaso` no apaga la casilla a proposito -lo dice su
            //  comentario-, asi que el apagado va aparte: sin el, un golpe
            //  que se muda deja encendido el paso de origen y el patron sale
            //  con el doble de golpes, todos mudos menos uno.
            for (int s = 0; s < kNumSteps; ++s)
                if (col[s].on)
                {
                    vaciaPaso (p, s, pad);
                    setStep (p, s, pad, false);
                }

            for (int s = 0; s < kNumSteps; ++s)
            {
                if (! col[s].on) continue;
                //  Exacto por construccion: el recorrido de arriba ya se nego
                //  si esta division no era entera.
                const int d = (int) (((long long) s * unidadesViejas) / unidadesNuevas);

                //  EL LARGO Y EL EMPUJON SE MIDEN EN PASOS, ASI QUE TAMBIEN SE
                //  ESCALAN. `largo` son cuartos de paso y `empujon` centesimas
                //  de paso: si el paso se parte en dos y el numero se queda
                //  igual, una nota de dos pasos pasa a durar uno y el empujon
                //  de un golpe humanizado se queda en la mitad de milisegundos.
                //  Dejarlo asi fue el primer borrador y era la deformacion de
                //  siempre escrita en otro sitio.
                //
                //  Y EL EMPUJON TIENE TECHO -media casilla-, asi que al afinar
                //  puede no caber. Se recorta y SE CUENTA: negarse a cambiar
                //  de rejilla porque un golpe va muy empujado seria peor que
                //  el golpe, y callarlo es cambiar la musica en silencio.
                //
                //  El largo YA NO se cuenta: tenia techo de 63 cuartos y era el
                //  fallo que hacia que una redonda escrita a 1/8 (32 cuartos)
                //  durase 63 en vez de 128 al pasar a 1/32 - la mitad. Con
                //  kLenMax en un patron entero (768) lo mas largo que se puede
                //  escribir cabe en cualquier rejilla.
                //
                //  Y ESE PARRAFO DECIA «y `Tests/arr.py` lo mide» CUANDO NO LO
                //  MEDIA NADIE: la regla no existia, y `recortados` -que el
                //  mismo renglon citaba- solo cuenta el empujon desde este
                //  cambio, asi que ni siquiera era la cifra. Un comentario que
                //  promete una medida que no existe es peor que no tener
                //  ninguna, porque el que pase despues no la escribe. Ahora
                //  existe y se llama por su nombre: `arr.py` · «rejilla largo»
                //  -32 en 1/8, 128 en 1/32 y 32 de vuelta-, y la rotura a
                //  proposito es devolver `kLenMax` a 63, que da 63.
                //
                //  Lo que sigue sin medir, y se dice: la `escala` de aqui abajo
                //  TRUNCA, asi que un largo que no sea multiplo del factor
                //  pierde un cuarto por el camino sin que nadie lo cuente. La
                //  regla usa una pareja de division exacta a proposito.
                Paso nuevo = col[s];
                const auto escala = [unidadesViejas, unidadesNuevas] (int v)
                { return (int) (((long long) v * unidadesViejas) / unidadesNuevas); };

                const int largoPedido = escala ((int) col[s].largo);
                const int empujePedido = escala ((int) col[s].empujon);
                if (empujePedido > 50 || empujePedido < -50)
                    ++r.recortados;
                nuevo.largo   = (std::uint16_t) juce::jlimit (0, kLenMax, largoPedido);
                nuevo.empujon = (std::int8_t)  juce::jlimit (-50, 50, empujePedido);

                escribePaso (p, d, pad, nuevo);
            }
        }

        setPatternLength (p, (int) (((long long) getPatternLength (p) * unidadesViejas)
                                        / unidadesNuevas));
    }

    setPasoUnidades (unidadesNuevas);
    r.cabe = true;
    return r;
}

//  Velocity and roll, same shape as the note. Zero means "never set" in both,
//  which is what every pattern written before they existed says - and it has
//  to keep meaning full level and one hit, or old patterns would come back
//  silent or stuttering.
void AudioEngine::setStepVel (int patternIdx, int step, int pad, int vel) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return;
    stepVel[(size_t) patternIdx][(size_t) step][(size_t) pad].store ((std::uint8_t) juce::jlimit (1, 127, vel), std::memory_order_relaxed);
}

void AudioEngine::setStepRoll (int patternIdx, int step, int pad, int hits) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return;
    stepRoll[(size_t) patternIdx][(size_t) step][(size_t) pad].store ((std::uint8_t) juce::jlimit (1, 8, hits), std::memory_order_relaxed);
}

int AudioEngine::getStepVel (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return 127;
    const int v = (int) stepVel[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
    return v <= 0 ? 127 : v;
}

int AudioEngine::getStepRoll (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return 1;
    const int r = (int) stepRoll[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
    return r <= 0 ? 1 : r;
}

int AudioEngine::getStepNote (int patternIdx, int step, int pad) const noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns || step < 0 || step >= kNumSteps || pad < 0 || pad >= kNumPads) return 0;
    return stepNote[(size_t) patternIdx][(size_t) step][(size_t) pad].load (std::memory_order_relaxed);
}

bool AudioEngine::addToChain (int patternIdx) noexcept
{
    if (patternIdx < 0 || patternIdx >= kNumPatterns) return false;
    const int len = chainLength.load (std::memory_order_relaxed);
    if (len >= kMaxChain) return false;
    chainSlots[(size_t) len].store (patternIdx, std::memory_order_relaxed);
    chainLength.store (len + 1, std::memory_order_relaxed);
    return true;
}

// ---------------------------------------------------------------------------
//  Recording (message thread)
// ---------------------------------------------------------------------------

void AudioEngine::startRecording (int slot, bool fromMaster) noexcept
{
    if (slot < 0 || slot >= kNumPads) return;
    recordSlot = slot;
    recordPos.store (0, std::memory_order_relaxed);
    //  Set the SOURCE before arming, or a block that lands between the two
    //  records the wrong thing.
    recordFromMaster.store (fromMaster, std::memory_order_release);
    compasGrabado.store (-1, std::memory_order_relaxed);   // tomas#lista: lo apunta el primer paso
    recording.store (true, std::memory_order_release);
}

void AudioEngine::apuntaPicos (int desde, int hasta) noexcept
{
    if (desde == 0)
    {
        picoParcial = 0.0f; picoCuenta = 0; picoSalto = kPicoHop;
        picosN.store (0, std::memory_order_relaxed);
    }
    const float* d = recordBuffer.getReadPointer (0);
    int k = picosN.load (std::memory_order_relaxed);
    for (int i = desde; i < hasta; ++i)
    {
        picoParcial = juce::jmax (picoParcial, std::abs (d[i]));
        if (++picoCuenta < picoSalto) continue;
        if (k == kPicosMax)   // PP2 lleno a los 175 s: se juntan de dos en dos y el salto dobla
        {
            for (int j = 0; j < kPicosMax / 2; ++j)
                picos[(size_t) j] = juce::jmax (picos[(size_t) (2 * j)], picos[(size_t) (2 * j + 1)]);
            k = kPicosMax / 2;
            picoSalto *= 2;
            if (picoCuenta < picoSalto) continue;
        }
        picos[(size_t) k++] = picoParcial;
        picoParcial = 0.0f;
        picoCuenta = 0;
    }
    picosN.store (k, std::memory_order_release);
}

SampleBuffer::Ptr AudioEngine::finishRecording (bool publica) noexcept
{
    grabarTrasCuenta.store (false, std::memory_order_seq_cst);   // tomas#cuenta
    recording.store (false, std::memory_order_seq_cst);
    //  estabilidad#9: el bloque que ya vio la toma armada acaba antes de leerla.
    for (int i = 0; escribiendoToma.load (std::memory_order_seq_cst) && i < 200000; ++i)
        std::this_thread::yield();
    SampleBuffer::Ptr sb;
    const int len = recordPos.load (std::memory_order_acquire);
    if (len > 4)
    {
        //  Two channels that are bit-for-bit identical are one channel that
        //  the device duplicated, which is what a single microphone routed
        //  into a stereo stream looks like. Keeping both would double the
        //  file, the project and the memory to say the same thing twice.
        int chans = juce::jmax (1, recordBuffer.getNumChannels());

        if (chans == 2)
        {
            const float* l = recordBuffer.getReadPointer (0);
            const float* r = recordBuffer.getReadPointer (1);
            bool identical = true;

            for (int i = 0; i < len && identical; ++i)
                identical = juce::exactlyEqual (l[i], r[i]);

            if (identical) chans = 1;
        }

        sb = new SampleBuffer();
        sb->buffer.setSize (chans, len);
        for (int ch = 0; ch < chans; ++ch)
            sb->buffer.copyFrom (ch, 0, recordBuffer, ch, 0, len);

        sb->sourceSampleRate = systemSampleRate;
        if (publica) publishSample (recordSlot, sb);
    }
    return sb;
}

float AudioEngine::getRecordSeconds() const noexcept
{
    return (float) (recordPos.load (std::memory_order_relaxed) / systemSampleRate);
}

// ---------------------------------------------------------------------------
//  Offline bounce (message thread)
// ---------------------------------------------------------------------------

void AudioEngine::copyStateFrom (const AudioEngine& s) noexcept
{
    // Straight atomic-to-atomic copies. Both engines are touched from the
    // message thread here; the source may be sounding, which only means a
    // knob moved mid-copy could land on either side of the export. Nothing
    // tears — every field is an independent atomic.
    auto copyArr = [] (auto& dst, const auto& src)
    {
        for (size_t i = 0; i < dst.size(); ++i)
            dst[i].store (src[i].load (std::memory_order_relaxed), std::memory_order_relaxed);
    };

    copyArr (padPitch,   s.padPitch);
    copyArr (padGain,    s.padGain);
    copyArr (padStart,   s.padStart);
    copyArr (padEnd,     s.padEnd);
    copyArr (padLoop,    s.padLoop);
    copyArr (padReverse, s.padReverse);
    copyArr (padKeepLength, s.padKeepLength);
    copyArr (padTiempos, s.padTiempos);   // tempo#sincro
    copyArr (padChoke,   s.padChoke);
    copyArr (padPan,     s.padPan);
    copyArr (padAncho,   s.padAncho);   // LS9 la exportacion perdia el ancho
    copyArr (padAttack,  s.padAttack);
    copyArr (padRelease, s.padRelease);
    copyArr (padSueltaPreset, s.padSueltaPreset);
    //  Y el filtro CON SU MASCARA, por lo mismo que los envios: el motor del
    //  rebote no pasa por setPadCutoff, se le copia el estado entero, y sin la
    //  mascara exportaria la cancion con los 64 pads sin filtrar.
    copyArr (padFadeIn,  s.padFadeIn);
    copyArr (padFadeOut, s.padFadeOut);
    copyArr (padCutoff,  s.padCutoff);
    copyArr (padReso,    s.padReso);
    padFiltMask.store (s.padFiltMask.load (std::memory_order_relaxed), std::memory_order_relaxed);
    copyArr (padMute,    s.padMute);
    copyArr (padSolo,    s.padSolo);
    for (size_t i = 0; i < padRecorte.size(); ++i) copyArr (padRecorte[i], s.padRecorte[i]);
    for (size_t i = 0; i < smSend.size();     ++i) smSend[i] = s.smSend[i];
    //  Y LA MESA ENTERA, que es lo que decide cuanto llega a cada bus desde que
    //  el envio es del CANAL: sin `padCanal` los 64 pads del rebote caerian en
    //  el canal 0 y la cancion saldria con los efectos de un canal que nadie
    //  uso, y sin `canalSend` saldria sin ninguno.
    copyArr (padCanal,  s.padCanal);
    for (size_t i = 0; i < canalSend.size(); ++i) copyArr (canalSend[i], s.canalSend[i]);
    //  Y LO QUE UN CANAL MANDA A OTRO, que no viajaba: la exportacion salia sin
    //  los retornos, o sea sin la reverb de quien la tuviera en uno. El suavizado
    //  va con ella, que el rebote no puede empezar abriendo un envio.
    for (size_t i = 0; i < canalEnvio.size(); ++i) copyArr (canalEnvio[i], s.canalEnvio[i]);
    for (size_t i = 0; i < canalEnvio.size(); ++i)
        for (size_t j = 0; j < canalEnvio[i].size(); ++j)
            smEnv[i][j] = canalEnvio[i][j].load (std::memory_order_relaxed);
    despiertaTodo();
    copyArr (canalGain, s.canalGain);
    copyArr (canalMute, s.canalMute);
    copyArr (canalSolo, s.canalSolo);
    //  Y LA MASCARA CON ELLOS. El motor del rebote no pasa nunca por
    //  setCanalSend - se le copia el estado entero de golpe - asi que sin esta
    //  linea arrancaba con la mascara a cero, se saltaba los 64 pads y
    //  exportaba la cancion sin un solo efecto. Todo dato que decida si algo
    //  se PROCESA tiene que viajar con el que dice cuanto.
    smSendHot = s.smSendHot;
    padSendMask.store (s.padSendMask.load (std::memory_order_relaxed), std::memory_order_relaxed);
    //  LOS DOS BITS CACHEADOS DE SOLO SE RECALCULAN, y los dos AQUI.
    //
    //  `refreshSolo` ya estaba y el del canal se pone a su lado, que es lo que
    //  esta linea tuvo que aprender a golpes: la primera version lo escribio
    //  junto a su `copyArr`, veinte lineas mas arriba, y ademas anadio un
    //  segundo `refreshSolo` alli con un comentario que afirmaba un fallo — «el
    //  rebote salia con los sesenta y cuatro sonando». **Era falso**, y lo dijo
    //  la rotura a proposito: quitar el `refreshSolo` nuevo no cambiaba una
    //  muestra, porque el de aqui abajo seguia corriendo. Una afirmacion sin
    //  medida y la misma regla escrita dos veces, en el mismo parrafo.
    //
    //  Se recalculan y no se copian porque son DERIVADOS de sus arrays —copiar
    //  los dos serian dos verdades que un dia se separan— y `effectiveGain` lee
    //  `soloActive` mientras el bucle de canal lee `canalSoloActive`, asi que
    //  sin ellos el rebote tendria el estado y no la pregunta que lo usa.
    refreshSolo();
    refreshCanalSolo();
    for (int p = 0; p < kNumPads; ++p)   // el suavizado es del hilo de audio: arranca en su destino (estabilidad#25)
        smCanalDePad[(size_t) p] = destinoCanal ((int) padCanal[(size_t) p].load (std::memory_order_relaxed));

    bpm.store (s.bpm.load (std::memory_order_relaxed), std::memory_order_relaxed);
    stepBeats.store (s.stepBeats.load (std::memory_order_relaxed), std::memory_order_relaxed);
    editPattern.store (s.editPattern.load (std::memory_order_relaxed), std::memory_order_relaxed);
    copyArr (patternLength, s.patternLength);
    copyArr (chainSlots,    s.chainSlots);
    chainLength.store (s.chainLength.load (std::memory_order_relaxed), std::memory_order_relaxed);

    //  The three things a step SAYS, not just which steps exist.
    //
    //  Velocity, rolls and swing were never copied, so a bounce came out
    //  straight, at full level on every step and with every roll dropped -
    //  a different performance from the one you had been listening to. Same
    //  for AUTOCUT, which the clone's constructor defaults to true, so a pad
    //  deliberately left to stack was cut in the export and nowhere else.
    copyArr (padSelfCut, s.padSelfCut);
    copyArr (padArp, s.padArp);   // LS5
    swing.store (s.swing.load (std::memory_order_relaxed), std::memory_order_relaxed);
    pulsosCompas.store (s.pulsosCompas.load (std::memory_order_relaxed), std::memory_order_relaxed);

    for (size_t b = 0; b < patternBank.size(); ++b)
    {
        copyArr (patternBank[b], s.patternBank[b]);
        for (size_t st = 0; st < stepNote[b].size(); ++st)
        {
            copyArr (stepNote[b][st], s.stepNote[b][st]);
            copyArr (stepVel [b][st], s.stepVel [b][st]);
            copyArr (stepRoll[b][st], s.stepRoll[b][st]);
        }
    }

    songMode.store (s.songMode.load (std::memory_order_relaxed), std::memory_order_relaxed);
    songBars.store (s.songBars.load (std::memory_order_relaxed), std::memory_order_relaxed);
    for (size_t b2 = 0; b2 < stepChord.size(); ++b2)
        for (size_t s2 = 0; s2 < stepChord[b2].size(); ++s2)
        {
            copyArr (stepChord[b2][s2], s.stepChord[b2][s2]);
            copyArr (stepNudge[b2][s2], s.stepNudge[b2][s2]);
            copyArr (stepLen[b2][s2],   s.stepLen[b2][s2]);
            copyArr (stepLock[b2][s2],  s.stepLock[b2][s2]);
            copyArr (stepPLock[b2][s2], s.stepPLock[b2][s2]);
            copyArr (stepMarcas[b2][s2], s.stepMarcas[b2][s2]);
        }

    //  Los bloques de la cancion: la copia de mensajes del motor de escucha,
    //  publicada en este. Sin esto el rebote de una cancion sale VACIO.
    if (s.bloquesCara.n > 0) publicaBloques (s.bloquesCara.b.data(), s.bloquesCara.n);
    publicaMarcadores (s.bloquesCara.m.data(), s.bloquesCara.nm);   // LS4
    copiaClipsDe (s);   // LS2 sin esto el rebote salia sin los clips de audio
    //  Y el silenciado de carriles y el tramo en bucle, que son estado de la
    //  cancion igual que los bloques: sin esto, exportar una mezcla que se
    //  monta con un motor aparte sonaria con los cuatro carriles y la cancion
    //  entera, que no es lo que la persona esta oyendo.
    copyArr (songLaneMute, s.songLaneMute);
    songLoopA.store (s.songLoopA.load (std::memory_order_relaxed), std::memory_order_relaxed);
    songLoopB.store (s.songLoopB.load (std::memory_order_relaxed), std::memory_order_relaxed);

    auto copyOne = [] (auto& dst, const auto& src)
    {
        dst.store (src.load (std::memory_order_relaxed), std::memory_order_relaxed);
    };
    //  LOS PARAMETROS DE LOS EFECTOS, EN UN BUCLE.
    //
    //  Aqui habia VEINTIDOS pares escritos a mano, y el comentario que estaba
    //  en medio contaba que eso ya se habia olvidado tres veces -los recortes,
    //  el swing con la velocidad y los redobles, y `fltSweep`- y que las tres
    //  el rebote salio siendo una interpretacion distinta de la que se estaba
    //  escuchando. Con `fxP` no hay nada que olvidar: un tipo nuevo entra sin
    //  tocar esta funcion.
    for (int f = 0; f < kNumFx; ++f)
        for (int par = 0; par < 3; ++par)
            for (size_t c = 0; c < fxP.size(); ++c)
                copyOne (fxP[c][(size_t) f][(size_t) par], s.fxP[c][(size_t) f][(size_t) par]);

    //  Y el ducking, que no es de ningun efecto.
    copyOne (duckAmt, s.duckAmt);
    copyOne (duckRel, s.duckRel);

    //  Y LA AUTOMATIZACION, que es la mitad de por que existe: el rebote tiene
    //  que sonar como lo tocaste, y sin esta linea sale con el numero que
    //  estuviera puesto al exportar - o sea justo lo que la automatizacion
    //  existe para arreglar. Y la ultima PUBLICADA, no la adoptada: puede no
    //  haberse adoptado todavia si nadie ha renderizado un bloque desde el
    //  ultimo cambio.
    {
        //  De la COPIA, bajo su cerrojo, y no de las dos tablas vivas: ver
        //  `autoCopia` (Tribunal 2026-09, 1.4). La publicada es la mas nueva
        //  por definicion, se haya adoptado o no.
        auto fuente = std::make_unique<TablaAuto>();
        {
            const juce::SpinLock::ScopedLockType sl (s.autoCopiaLock);
            *fuente = *s.autoCopia;
        }
        if (fuente->n > 0)
            publicaAutomacion (fuente->e.data(), fuente->n);
    }
    //  Y el modo de ESCRITURA no viaja: un rebote no graba automatizacion, la
    //  reproduce. Con el armado, `aplicaAutomacion` se rinde y el fichero
    //  saldria plano - que es el fallo mas caro posible aqui, porque solo se
    //  descubre escuchando lo exportado.
    setAutoEscribe (false);

    //  Y LAS CINCO BANDAS DEL EQ, que no son atomicos sueltos sino la tabla de
    //  `Eq5`: sin esto el rebote sale con la curva PLANA mientras la persona
    //  esta oyendo el EQ puesto, que es exactamente el fallo que ya se pago
    //  tres veces aqui -los recortes, el swing, el barrido del filtro-. Y con
    //  los dos mandos que la curva no dice, que sin ellos el ancho y la salida
    //  volverian a su valor de fabrica en el fichero que se manda.
    for (size_t c = 0; c < ins.size(); ++c)
    {
        for (int b = 0; b < Eq5::kBands; ++b)
        {
            ins[c].eqFx.ponBanda (b, s.ins[c].eqFx.freqDe (b), s.ins[c].eqFx.gainDe (b));
            //  Y el TIPO y la Q de cada banda: sin ellos el rebote sale con
            //  campanas donde la persona puso pasos, o sea con la mitad del
            //  ecualizador cambiada de sitio.
            ins[c].eqFx.ponTipo (b, (int) s.ins[c].eqFx.tipoDe (b));
            ins[c].eqFx.ponQ    (b, s.ins[c].eqFx.qDe (b));
        }
        ins[c].eqFx.ponAncho  (s.ins[c].eqFx.anchoDe());
        ins[c].eqFx.ponSalida (s.ins[c].eqFx.salidaDe());
        //  Y LOS SIETE FADERS DEL GRAFICO, que faltaban: el fichero salia con el GEQ puesto y plano (demo#mezcla).
        for (int b = 0; b < Analogico::Geq7::kBandas; ++b) ins[c].geqFx.ponBanda (b, s.ins[c].geqFx.banda (b));
    }

    //  Los cuatro de DINAMICA ya han viajado en el bucle de `fxP` de arriba,
    //  que es la mitad de lo que esa tabla existe para arreglar. Lo que NO se
    //  copia sigue siendo el ESTADO del detector: el rebote empieza en
    //  silencio y una envolvente heredada le meteria una compresion de la nada
    //  en el primer bloque.

    // Start the FX smoothers already AT their targets. A live engine glides
    // over ~20 ms because a knob just moved; a bounce has no such history,
    // and gliding from the defaults would fade the filter in over the first
    // bar of every export.
    //
    //  Los de INSERTO los ceba su dueño -`Inserto::cebaSuavizados`- y no esta
    //  lista escrita a mano: es el sitio cuyo propio comentario dice que ya se
    //  olvido tres veces, y con dieciseis copias esa probabilidad se multiplica
    //  por dieciseis.
    for (size_t c = 0; c < ins.size(); ++c) ins[c].cebaSuavizados (fxP[c]);

    duckPad.store (s.duckPad.load (std::memory_order_relaxed), std::memory_order_relaxed);
    //  Y LOS CUATRO QUE ERAN DE LA MESA, tambien por canal: eran tres lineas
    //  que cebaban UN delay con la fila del canal cero. Un canal que el rebote
    //  va a usar reserva aqui su memoria -este no es el hilo de audio- y
    //  arranca con sus mandos; uno que no los usa no paga nada, igual que en
    //  directo.
    for (int c = 0; c < kNumCanales; ++c)
    {
        for (int f : { kFxDly, kFxRev, kFxAmb, kFxPng })
            if (canalSend[(size_t) c][(size_t) f].load (std::memory_order_relaxed) > 0.0f)
            {
                reservaMesa (c);
                break;
            }
        ins[(size_t) c].cebaMesa (fxP[(size_t) c], systemSampleRate);
    }
    //  Y LOS TRES DE MODULACION SE CEBAN POR CANAL, que es donde viven desde
    //  esta tanda. Antes eran tres lineas leyendo el canal cero —cuando el coro
    //  era uno para toda la mesa— y dejarlas asi habria cebado los treinta y dos
    //  con el ajuste del cero: el rebote arrancaria con la profundidad de otro
    //  canal hasta que el suavizado alcanzara la suya.
    for (int c = 0; c < kNumCanales; ++c)
    {
        Inserto& I = ins[(size_t) c];
        I.smChoProf = fxParamDe (c, kFxCho, 1).load (std::memory_order_relaxed);
        I.smFlaFb   = (fxParamDe (c, kFxFla, 1).load (std::memory_order_relaxed) * 2.0f - 1.0f) * kFlaFbMax;
        I.smPhaProf = fxParamDe (c, kFxPha, 1).load (std::memory_order_relaxed);
        I.smChoCen = I.smFlaCen = -1.0f;
    }
}

int AudioEngine::lengthInSteps(bool cancion) const noexcept
{
    if (cancion)
    {
        // The song is as long as its LAST occupied bar, not as long as the
        // slider says: exporting eight bars of silence after the track ends
        // is the kind of thing you only notice once the file is uploaded.
        const int bars = juce::jlimit (1, kSongBars, songBars.load (std::memory_order_relaxed));
        const int pc   = pasosPorCompas();
        int last = -1;
        for (int i = 0; i < bloquesCara.n; ++i)
        {
            const auto& b = bloquesCara.b[(size_t) i];
            const int hasta = b.compas * pc + b.paso + juce::jmax (1, b.largo);   // exclusivo
            last = juce::jmax (last, (hasta - 1) / pc);
        }
        {
            //  LS4 y lo que suenan los clips: una cancion de solo audio medía cero pasos.
            const juce::SpinLock::ScopedLockType l (clipsCaraLock);
            const double sps = juce::jmax (1.0, samplesPerStepNow());
            for (int i = 0; i < clipsCara.n; ++i)
            {
                const auto& c = clipsCara.c[(size_t) i];
                if (c.fuente == nullptr || c.largo <= 0) continue;
                const int hasta = c.compas * pc + c.paso + (int) std::ceil ((double) c.largo / sps);
                last = juce::jmax (last, (hasta - 1) / pc);
            }
        }
        last = juce::jmin (last, bars - 1);
        return (last < 0) ? 0 : pasosTocados ((last + 1) * pc, pc);
    }

    const int chainLen = chainLength.load (std::memory_order_relaxed);
    if (chainLen > 0)
    {
        int total = 0;
        for (int i = 0; i < chainLen; ++i)
        {
            const int bank = juce::jlimit (0, kNumPatterns - 1, chainSlots[(size_t) i].load (std::memory_order_relaxed));
            total += juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) bank].load (std::memory_order_relaxed));
        }
        return total;
    }

    const int bank = juce::jlimit (0, kNumPatterns - 1, editPattern.load (std::memory_order_relaxed));
    return juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) bank].load (std::memory_order_relaxed));
}

bool AudioEngine::hasContentToRender(bool cancion) const noexcept
{
    auto bankHasNotes = [this] (int bank) noexcept
    {
        const int len = juce::jlimit (kMinPatLen, kMaxPatLen, patternLength[(size_t) bank].load (std::memory_order_relaxed));
        for (int s = 0; s < len; ++s)
            if (patternBank[(size_t) bank][(size_t) s].load (std::memory_order_relaxed) != 0)
                return true;
        return false;
    };

    if (cancion)
    {
        if (clipsPublicados() > 0) return true;   // LS2
        for (int i = 0; i < bloquesCara.n; ++i)
        {
            const auto& b = bloquesCara.b[(size_t) i];
            if (b.mudo || b.largo <= 0) continue;
            if (b.bank < 0) return true;                                   // a one-shot always sounds
            if (b.bank < kNumPatterns && bankHasNotes (b.bank)) return true;
        }
        return false;
    }

    const int chainLen = chainLength.load (std::memory_order_relaxed);
    if (chainLen > 0)
    {
        for (int i = 0; i < chainLen; ++i)
            if (bankHasNotes (juce::jlimit (0, kNumPatterns - 1, chainSlots[(size_t) i].load (std::memory_order_relaxed))))
                return true;
        return false;
    }

    return bankHasNotes (juce::jlimit (0, kNumPatterns - 1, editPattern.load (std::memory_order_relaxed)));
}

// ---------------------------------------------------------------------------
//  Latency probe (message thread)
// ---------------------------------------------------------------------------

void AudioEngine::startLatencyProbe() noexcept
{
    probeArm.store (true, std::memory_order_release);
}

//  Find the click in what the microphone heard. The threshold is derived from
//  the room's own noise in the 300 ms BEFORE the click rather than being a
//  constant: a quiet room and a busy street need different bars, and a fixed
//  one would either miss the click or trigger on a passing car.
float AudioEngine::finishLatencyProbe() const noexcept
{
    if (probing.load (std::memory_order_acquire)) return -1.0f;

    const int captured = recordPos.load (std::memory_order_acquire);
    const int emitted  = probeClickAt;
    if (captured <= emitted + 64 || recordBuffer.getNumSamples() <= emitted) return -1.0f;

    const float* r = recordBuffer.getReadPointer (0);

    double noise = 0.0;
    const int noiseTo = juce::jmax (1, emitted - 1024);
    for (int i = 0; i < noiseTo; ++i) noise += (double) r[i] * r[i];
    const float floorRms = (float) std::sqrt (noise / (double) noiseTo);
    const float thresh   = juce::jmax (8.0f * floorRms, 0.02f);

    // A round trip past half a second is not a measurement, it is a car door.
    const int limit = juce::jmin (captured, emitted + (int) (0.5 * systemSampleRate));
    for (int i = emitted; i < limit; ++i)
        if (std::abs (r[i]) > thresh)
            return (float) ((double) (i - emitted) * 1000.0 / systemSampleRate);

    return -1.0f;
}
