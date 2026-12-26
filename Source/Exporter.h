#pragma once

#include <JuceHeader.h>
#include "AudioEngine.h"
#include "SampleBuffer.h"
#include "Lang.h"
#include "Bitacora.h"
#include "ProjectStore.h"

// ============================================================================
//  Exporter — the bounce. Where the music finally leaves ZATI.
//
//  Everything up to here happens inside the app: you chop, you sequence, you
//  arrange. None of it is a file anyone else can hear. This turns the song (or
//  the chain, or the single pattern you are on) into a WAV in ZATI/Exports.
//
//  How it renders, and why:
//
//  · Through a SECOND engine, not the live one. A clone gets the whole machine
//    copied into it — every pad parameter, every pattern, every note, the
//    chain, the song, the FX — and the same ref-counted sample buffers, so the
//    bounce costs no extra audio memory. The live engine keeps playing
//    untouched, and the render is not tied to real time: three minutes of
//    music writes in a couple of seconds.
//
//  · On a background thread, in blocks, into one buffer. The audio callback is
//    never involved, so none of the RT rules apply here — this is the one
//    place in the codebase that may allocate freely.
//
//  Two products:
//    MASTER  one stereo file: the session at unity gain. The MASTER fader is
//            the listening volume -it shares the knob with ducking- and does
//            not print (audio-dsp#13).
//    PISTAS  the master plus one file per pad that has a sample — the same
//            render with everything else muted, so the stems sum back to the
//            master. That is what a mixing engineer asks for.
//
//  Clipping is handled by measuring, not guessing: if the master peaks over
//  0 dBFS the whole bounce is scaled down by exactly that much and the amount
//  is reported. Stems get the SAME scaling, or they would no longer sum.
//
//  · Y SE ESCRIBE POR BLOQUES, sin la cancion entera en memoria.
//
//    La version anterior reservaba un AudioBuffer del largo COMPLETO del
//    rebote: 64 compases a 120 BPM son 128 s, o sea 49 MB de una sola pieza, y
//    la misma cancion con la rejilla en 1/8 y el tempo abajo pide 1.2 GB. Eso
//    no cerraba la app - medido: juce::AudioBuffer usa HeapBlock<char,true>,
//    que SI lanza, y el try/catch daba "Sin memoria para 130 s" en vez de
//    reventar - pero convertia en imposible lo que la maquina puede tocar. Un
//    telefono con la memoria justa no puede exportar su propia cancion.
//
//    Ahora se renderiza en trozos de 512 y cada trozo se escribe al vuelo, asi
//    que la memoria del rebote es constante -unos 4 KB- y no depende del largo.
//    Medido con la cancion mas larga que la app admite, 130 s: el proceso llega
//    a 32 MB de pico y el rebote sale entero con el monton limitado a 64 MB,
//    donde el codigo anterior contestaba que no habia memoria.
//
//    El precio es una pasada mas: el pico manda la ganancia y hay que conocerlo
//    ANTES de escribir la primera muestra, asi que se mide en una pasada aparte
//    y se vuelve a renderizar para escribir. Es determinista - un motor propio,
//    fuera de tiempo real - asi que las dos pasadas dan exactamente lo mismo:
//    el master salio con los mismos 1152104 bytes que antes, al byte.
// ============================================================================
//  Las opciones del escritor en la forma nueva de JUCE 8: la llamada de seis
//  argumentos esta marcada como vieja y avisaba en cada compilacion. Los mismos
//  numeros de siempre -dos canales, 16 bits en OGG y 24 en WAV, calidad 5 de
//  10 en OGG-; el diccionario pasa de StringPairArray al mapa que pide la API.
//  Y el flujo se cede en un unique_ptr: si el escritor nace se lo queda, y si
//  no, sigue en manos de quien llama y se cierra solo al salir, que es lo que
//  hacia el `release` de antes. Una funcion para los dos que escriben -el
//  rebote offline y el que graba en vivo-, que son la misma regla.
static inline juce::AudioFormatWriterOptions opcionesDeEscritor (double sampleRate, bool ogg,
                                                                 const juce::StringPairArray& meta)
{
    auto o = juce::AudioFormatWriterOptions{}
                 .withSampleRate (sampleRate)
                 .withNumChannels (2)
                 .withBitsPerSample (ogg ? 16 : 24)
                 .withQualityOptionIndex (ogg ? 5 : 0);
    for (const auto& k : meta.getAllKeys())
        o = o.withMetadata (k, meta[k]);
    return o;
}

//  LA SONORIDAD DEL REBOTE, en LUFS integrados (ITU-R BS.1770-4 / EBU R128).
//
//  La feria (J2) se fue con «no hay LUFS»: el parte decia cuantos ficheros y
//  cuantos segundos y nada de como suena de fuerte lo que sale, que es lo
//  primero que mira quien lo va a subir a una plataforma. Ponderacion K -un
//  estante de +4 dB arriba y un paso alto en 38 Hz, coeficientes sacados de
//  la frecuencia de muestreo y no los de 48 kHz a pelo-, bloques de 400 ms
//  que avanzan 100, puerta absoluta en -70 y relativa a -10 de la media.
//  EL PICO DE VERDAD, el que hay ENTRE las muestras (audio-dsp#14).
//
//  El techo se media sobre las muestras, y lo que reconstruye el DAC o el
//  codificador de una tienda pasa por encima: con -1 dBFS de muestra el master
//  salia a -0.6 dBTP. Se interpola x4, como pide el anexo 2 de BS.1770-4. Un
//  trozo que no llega a la mitad del pico que ya hay no se mira: el
//  interpolador no dobla.
struct PicoReal
{
    //  Tres fases intermedias (1/4, 1/2 y 3/4) de una sinc con ventana de Kaiser.
    //  LARGA Y NO LA TABLA DE LA NORMA: los doce coeficientes de BS.1770-4 caen
    //  antes de Nyquist y leian -1.0 dBTP donde ffmpeg lee -0.8.
    static constexpr int kTaps = 32;

    void mete (const juce::AudioBuffer<float>& b, int n)
    {
        const auto& f = fases();
        for (int ch = 0; ch < juce::jmin (2, b.getNumChannels()); ++ch)
        {
            const float* d = b.getReadPointer (ch);
            auto& h = cola[ch];
            const float mag = b.getMagnitude (ch, 0, n);
            pico = juce::jmax (pico, mag);
            //  Entre muestras no se sube mas del doble: por debajo de la mitad
            //  del pico que ya hay no puede salir uno nuevo.
            const bool mira = juce::jmax (magAnt[ch], mag) * 2.0f > pico;
            magAnt[ch] = mag;
            for (int i = 0; i < n; ++i)
            {
                //  Anillo doble: la ventana siempre esta seguida en memoria.
                h[pos[ch]] = h[pos[ch] + kTaps] = d[i];
                pos[ch] = (pos[ch] + 1) % kTaps;
                if (! mira) continue;
                const float* v = h + pos[ch];
                for (int p = 0; p < 3; ++p)
                {
                    float s = 0.0f;
                    for (int k = 0; k < kTaps; ++k) s += f[(size_t) p][(size_t) k] * v[k];
                    pico = juce::jmax (pico, std::abs (s));
                }
            }
        }
    }

    float pico = 0.0f;
private:
    using Fases = std::array<std::array<float, kTaps>, 3>;
    static const Fases& fases()
    {
        static const Fases t = []
        {
            const auto bessel = [] (double x)
            {
                double s = 1.0, term = 1.0;
                for (int k = 1; k < 30; ++k) { term *= juce::square (x / (2.0 * k)); s += term; }
                return s;
            };
            Fases f {};
            for (int p = 0; p < 3; ++p)
            {
                double suma = 0.0;
                std::array<double, kTaps> c {};
                for (int k = 0; k < kTaps; ++k)
                {
                    const double x = k - (kTaps / 2 - 1) - 0.25 * (p + 1);
                    const double u = x / (kTaps / 2);
                    const double w = std::abs (u) < 1.0 ? bessel (6.0 * std::sqrt (1.0 - u * u)) / bessel (6.0) : 0.0;
                    const double px = juce::MathConstants<double>::pi * x;
                    suma += c[(size_t) k] = w * std::sin (px) / px;
                }
                for (int k = 0; k < kTaps; ++k) f[(size_t) p][(size_t) k] = (float) (c[(size_t) k] / suma);
            }
            return f;
        }();
        return t;
    }

    float cola[2][kTaps * 2] {};
    int   pos[2] {};
    float magAnt[2] {};
};

struct Sonoridad
{
    void prepara (double fs)
    {
        const double pi = juce::MathConstants<double>::pi;
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (pi * f0 / fs), Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416), a0 = 1.0 + K / Q + K * K;
            e1 = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                   2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (pi * f0 / fs), a0 = 1.0 + K / Q + K * K;
            e2 = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
        trozoN = juce::jmax (1, (int) std::lround (fs * 0.1));
        for (auto& c : z) c = {};
        acc = 0.0; enTrozo = 0; trozos.clear();
    }

    void mete (const juce::AudioBuffer<float>& b, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const double x = b.getSample (juce::jmin (ch, b.getNumChannels() - 1), i);
                acc += juce::square (pasa (e2, z[(size_t) ch][1], pasa (e1, z[(size_t) ch][0], x)));
            }
            if (++enTrozo == trozoN) { trozos.push_back (acc / trozoN); acc = 0.0; enTrozo = 0; }
        }
    }

    //  -200 si no hay un bloque entero o si todo queda bajo la puerta.
    double lufs() const
    {
        std::vector<double> bloques;
        for (size_t i = 3; i < trozos.size(); ++i)
            bloques.push_back ((trozos[i] + trozos[i - 1] + trozos[i - 2] + trozos[i - 3]) * 0.25);
        auto media = [&] (double suelo)
        {
            double s = 0.0; int n = 0;
            for (double e : bloques) if (e > suelo) { s += e; ++n; }
            return n > 0 ? s / n : 0.0;
        };
        const double abs = std::pow (10.0, (-70.0 + 0.691) / 10.0);
        const double m1  = media (abs);
        if (m1 <= 0.0) return -200.0;
        const double m2  = media (juce::jmax (abs, m1 * std::pow (10.0, -10.0 / 10.0)));
        return m2 > 0.0 ? -0.691 + 10.0 * std::log10 (m2) : -200.0;
    }

private:
    struct Coef { double b0, b1, b2, a1, a2; };
    struct Est  { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
    static double pasa (const Coef& c, Est& s, double x)
    {
        const double y = c.b0 * x + c.b1 * s.x1 + c.b2 * s.x2 - c.a1 * s.y1 - c.a2 * s.y2;
        s.x2 = s.x1; s.x1 = x; s.y2 = s.y1; s.y1 = y;
        return y;
    }
    Coef e1 {}, e2 {};
    std::array<std::array<Est, 2>, 2> z {};
    double acc = 0.0;
    int trozoN = 4800, enTrozo = 0;
    std::vector<double> trozos;
};

class Exporter : public juce::Thread
{
public:
    static constexpr int kNumPads = AudioEngine::kNumPads;

    using PadSamples = std::array<SampleBuffer::Ptr, kNumPads>;
    using PadNames   = std::array<juce::String, kNumPads>;

    Exporter (AudioEngine& liveEngine,
              PadSamples samples,
              PadNames names,
              juce::File destDir,
              juce::String baseName,
              bool wantStems,
              double sr,
              bool comprimido = false,
              juce::String quien = {},
              bool deCancion = false,
              bool aNivel = false)
        : juce::Thread ("zati-export"),
          live (liveEngine), pads (std::move (samples)), padNames (std::move (names)),
          dir (std::move (destDir)), base (std::move (baseName)), artista (std::move (quien)),
          stems (wantStems), sampleRate (sr > 0.0 ? sr : 44100.0), ogg (comprimido),
          cancion (deCancion), normaliza (aNivel)
    {
        //  Dos: la que mide el pico y la que escribe el master. Contarla es lo
        //  honesto - la barra la recorre igual que las demas.
        totalPasses = 2;
        if (stems)
        {
            for (int i = 0; i < kNumPads; ++i)
                if (pads[(size_t) i] != nullptr) ++totalPasses;
            //  LS2 y una por pista de audio con clips.
            for (int t = 0; t < AudioEngine::kAudioTracks; ++t)
                if (pistaConClips (t)) ++totalPasses;
        }
    }

    //  LS2 soloPad >= kNumPads es la pista de audio (soloPad - kNumPads).
    bool pistaConClips (int t) const { return live.clipsPublicados (t) > 0; }

    ~Exporter() override { stopThread (4000); }

    //  LO QUE SE ANUNCIA Y LO QUE SE ESCRIBE, SACADO DEL MISMO SITIO.
    //
    //  La ficha decia «10.7 s · 4 compases» y el fichero media 13.7: la cola
    //  -tres segundos con reverb, dos sin nada- se sumaba al cuerpo CON EL
    //  SECUENCIADOR EN MARCHA, asi que no era una cola sino el patron otra vez,
    //  cortado a mitad de compas y con un clic al final (feria 2026-10, J1, J2
    //  y J5: -23 dBFS en los ultimos 5 ms). Ahora el cuerpo son los compases
    //  exactos, en la cola el secuenciador esta PARADO y solo suenan las voces
    //  y los efectos que ya venian, y los ultimos 20 ms bajan a cero. La ficha
    //  pinta este mismo plan, asi que lo anunciado y el fichero no pueden
    //  volver a separarse.
    struct Plan
    {
        int pasos = 0, pasosCompas = 16;
        double cuerpo = 0.0, cola = 0.0;
        juce::int64 cuerpoN = 0, colaN = 0;
        double total() const noexcept { return cuerpo + cola; }
    };
    //  Sin efectos con cola, medio segundo: lo que tarda en apagarse el
    //  ultimo golpe sin que el fichero lo corte.
    static constexpr double kColaMin = 0.5;
    static constexpr double kFundido = 0.020;

    static Plan planDe (const AudioEngine& e, double sr) { return planDe (e, sr, e.isSongMode()); }
    static Plan planDe (const AudioEngine& e, double sr, bool deCancion)
    {
        Plan p;
        p.pasos       = e.lengthInSteps (deCancion);
        p.pasosCompas = juce::jmax (1, e.pasosPorCompas());
        const double sps = (60.0 / juce::jmax (20.0, e.getBpm())) * (double) e.getStepBeats();
        p.cuerpo  = sps * (double) p.pasos;
        p.cola    = juce::jmax (kColaMin, e.getColaSeconds());
        p.cuerpoN = (juce::int64) std::llround (p.cuerpo * sr);
        p.colaN   = (juce::int64) std::llround (p.cola * sr);
        return p;
    }

    // --- Read by the UI timer while the job runs -------------------------
    std::atomic<float> progress { 0.0f };     // 0..1 over all passes
    std::atomic<int>   passDone { 0 };
    std::atomic<int>   passTotal { 1 };
    std::atomic<bool>  finished { false };

    // Written before `finished` is released, so an acquire-read is safe.
    juce::String resultText;
    bool         resultOk = false;
    juce::File   resultFolder;

    void run() override
    {
        passTotal.store (totalPasses, std::memory_order_relaxed);

        const int steps = live.lengthInSteps (cancion);
        if (steps <= 0 || ! live.hasContentToRender (cancion))
        {
            resultOk = false;
            resultText = T ("Nada que exportar: no hay pasos con sonido");
            finished.store (true, std::memory_order_release);
            return;
        }

        //  LO QUE DURE UN PASO, preguntado al motor y no dado por hecho.
        //
        //  Estaba escrito 0.25 - semicorcheas - de cuando la rejilla no se
        //  podia cambiar. Con la rejilla en 1/8 un paso dura el DOBLE, asi que
        //  el fichero se reservaba con la mitad del largo y la exportacion
        //  cortaba la cancion por la mitad sin decir nada. Con 1/32 sobraba el
        //  doble de silencio al final.
        //  Y la cola, del plan que tambien pinta la ficha. Ver `Plan`.
        const auto plan = planDe (live, sampleRate, cancion);
        bodyLen = plan.cuerpoN;
        const juce::int64 totalLen = plan.cuerpoN + plan.colaN;

        if (! dir.createDirectory())
        {
            resultOk = false;
            resultText = T ("No se pudo crear %1", dir.getFileName());
            finished.store (true, std::memory_order_release);
            return;
        }

        // --- Pass 1: measure. Nothing is written; the peak sets the gain. --
        Bitacora::paso ("exportar/medir");
        float peak = 0.0f;
        if (! renderPass (-1, totalLen, 1.0f, nullptr, &peak, 0)) return;   // cancelled

        //  EL TECHO ES -1 dBFS Y NO 0. Con 0.999 el pico de muestra cabia y el
        //  de verdad -entre muestras, el que reconstruye el DAC o un MP3- llegaba
        //  a 0,0 dBTP (feria, J2). Un decibelio es el margen que piden las
        //  tiendas, y se baja a el lo que haga falta y se dice cuanto. Y lo que
        //  se mide es el pico real, no el de muestra. Ver `PicoReal`.
        constexpr float kTecho = 0.8912509f;      // -1 dBTP
        //  NORMALIZAR (exportar#nivel): hasta -14 LUFS, que es a lo que reproducen las tiendas, sin
        //  que el pico real pase del techo. Las pistas llevan la misma ganancia, asi que suman igual.
        constexpr float kLufs = -14.0f;
        const float sube = normaliza && lufsMezcla > -70.0 ? juce::Decibels::decibelsToGain (kLufs - (float) lufsMezcla) : 1.0f;
        const float gain = (peak * sube > kTecho) ? (kTecho / peak) : sube;
        passDone.store (1, std::memory_order_relaxed);

        // --- Pass 2: the master, written as it renders. --------------------
        Bitacora::paso ("exportar/master");
        auto masterFile = uniqueFile (base + extension());
        if (writeRender (masterFile, -1, totalLen, gain, 1) == Fallo)
        {
            if (threadShouldExit()) return;      // writeRender ya dejo el parte
            resultOk = false;
            resultText = T ("No se pudo escribir %1", masterFile.getFileName());
            finished.store (true, std::memory_order_release);
            return;
        }
        passDone.store (2, std::memory_order_relaxed);
        progress.store (2.0f / (float) totalPasses, std::memory_order_relaxed);

        int written = 1;
        int mudas = 0;
        int pasadas = 2;

        // --- Remaining passes: one stem per loaded pad. -------------------
        if (stems)
        {
            for (int p = 0; p < kNumPads && ! threadShouldExit(); ++p)
            {
                if (pads[(size_t) p] == nullptr) continue;

                auto label = padNames[(size_t) p].isNotEmpty()
                               ? sanitise (padNames[(size_t) p])
                               : juce::String ("pad");
                {
                    //  El numero de pad va en la miga: si la app se cierra en
                    //  una pista concreta, es la muestra de ESE pad la que hay
                    //  que mirar y no "la exportacion".
                    char m[32] = "exportar/pista ";
                    const int q = p + 1;
                    m[15] = (char) ('0' + (q / 10) % 10); m[16] = (char) ('0' + q % 10); m[17] = 0;
                    Bitacora::paso (m);
                }
                auto f = uniqueFile (base + "_" + juce::String (p + 1).paddedLeft ('0', 2)
                                          + "_" + label + extension());
                //  UNA PISTA MUDA NO SE QUEDA EN LA CARPETA. Una fabrica llena
                //  los 64 pads y suenan doce: eran 52 ficheros de silencio
                //  digital, 69 MB (feria 2026-10, J2). Se escribe al vuelo y
                //  se borra si no paso de -100 dBFS.
                const auto r = writeRender (f, p, totalLen, gain, pasadas);
                if (r == Escrita)   ++written;
                else if (r == Muda) ++mudas;
                else if (threadShouldExit())
                    return;

                ++pasadas;
                passDone.store (pasadas, std::memory_order_relaxed);
                progress.store ((float) pasadas / (float) totalPasses, std::memory_order_relaxed);
            }

            for (int t = 0; t < AudioEngine::kAudioTracks && ! threadShouldExit(); ++t)
            {
                if (! pistaConClips (t)) continue;
                auto f = uniqueFile (base + "_" + T ("PISTA") + juce::String (t + 1) + extension());
                const auto r = writeRender (f, kNumPads + t, totalLen, gain, pasadas);
                if (r == Escrita)   ++written;
                else if (r == Muda) ++mudas;
                else if (threadShouldExit())
                    return;
                ++pasadas;
                passDone.store (pasadas, std::memory_order_relaxed);
                progress.store ((float) pasadas / (float) totalPasses, std::memory_order_relaxed);
            }
        }

        if (threadShouldExit())
        {
            resultOk = false;
            resultText = T ("Cancelado");
            finished.store (true, std::memory_order_release);
            return;
        }

        const double secs = (double) totalLen / sampleRate;
        resultOk     = true;
        resultFolder = dir;
        //  El parte final, tambien traducido. Era la unica frase que la
        //  persona lee cuando la exportacion sale BIEN, y estaba en castellano
        //  en las cuatro compilaciones.
        resultText   = (written == 1 ? T ("%1 archivo, %2 s", juce::String (written), juce::String (secs, 1))
                                     : T ("%1 archivos, %2 s", juce::String (written), juce::String (secs, 1)))
                     + (gain < 0.995f || gain > 1.005f
                          ? " " + T (normaliza ? (gain < 1.0f ? "(nivelado: -%1 dB)" : "(nivelado: +%1 dB)") : "(bajado %1 dB para no saturar)",
                                     juce::String (std::abs (juce::Decibels::gainToDecibels (gain)), 1))
                          : juce::String())
                     + (mudas > 0
                          ? " " + T ("(%1 pads mudos sin fichero)", juce::String (mudas))
                          : juce::String())
                     + (lufsMezcla > -100.0
                          ? juce::String::fromUTF8 (" \xc2\xb7 ") + T ("%1 LUFS", juce::String (lufsMezcla, 1))
                          : juce::String());
        pistasMudas = mudas;
        Bitacora::paso ("exportar/hecho");
        progress.store (1.0f, std::memory_order_relaxed);
        finished.store (true, std::memory_order_release);
    }

private:
    //  Abre el fichero y renderiza DENTRO de el: una pasada, un WAV, memoria
    //  constante. Devuelve false si no se pudo escribir o si se cancelo - las
    //  dos se distinguen mirando threadShouldExit, que es lo que hace run().
    enum Resultado { Escrita, Muda, Fallo };

    Resultado writeRender (const juce::File& f, int soloPad, juce::int64 totalLen,
                           float gain, int pasada)
    {
        f.deleteFile();
        auto stream = f.createOutputStream();
        if (stream == nullptr || ! stream->openedOk())
            return Fallo;

        //  El escritor, segun el formato. Vorbis no tiene "bits por muestra":
        //  el 24 se ignora y lo que manda es el indice de calidad, y 5 de 10 es
        //  el que la propia libreria documenta como transparente.
        std::unique_ptr<juce::AudioFormat> fmt;
        if (ogg) fmt.reset (new juce::OggVorbisAudioFormat());
        else     fmt.reset (new juce::WavAudioFormat());

        std::unique_ptr<juce::OutputStream> flujo (std::move (stream));
        auto writer = fmt->createWriterFor (flujo, opcionesDeEscritor (sampleRate, ogg, metadatos (soloPad)));
        if (writer == nullptr)
            return Fallo;

        float pico = 0.0f;
        if (! renderPass (soloPad, totalLen, gain, writer.get(), &pico, pasada))
        {
            //  Un rebote a medias no se queda en la carpeta pareciendo un
            //  fichero bueno: el escritor se cierra y el fichero se borra.
            writer.reset();
            f.deleteFile();
            return Fallo;
        }
        if (soloPad >= 0 && pico < 1.0e-5f)
        {
            writer.reset();
            f.deleteFile();
            return Muda;
        }
        return Escrita;
    }

    // Renders the whole arrangement once. `soloPad` < 0 means the full mix;
    // otherwise only that pad sounds. Escribe en `writer` si lo hay y anota el
    // pico en `peakOut` si lo hay. Returns false if the job was cancelled.
    bool renderPass (int soloPad, juce::int64 totalLen, float gain,
                     juce::AudioFormatWriter* writer, float* peakOut, int pasada)
    {
        // On the heap: an engine carries the eight pattern banks and their
        // note grids, which is more than a worker thread's stack should hold.
        auto engine = std::make_unique<AudioEngine>();
        auto& off = *engine;

        off.setOffline (true);
        off.prepareToPlay (sampleRate, kBlock);

        //  PUBLISH FIRST, COPY SECOND.
        //
        //  publishSample resets the pad's trim window to the whole file - it
        //  has to, since a new sound in a pad cannot inherit the old one's
        //  in and out points. Done AFTER copyStateFrom it threw away every
        //  trim the copy had just brought over, so a bounce ignored START and
        //  END on every pad. On a chopped kit, where all sixteen pads share
        //  one buffer and differ ONLY by trim, the exported file was sixteen
        //  overlapping copies of the whole break.
        //
        //  Publishing before the copy costs nothing and lets the state have
        //  the last word, which is the order applyState already uses.
        for (int i = 0; i < kNumPads; ++i)
            if (pads[(size_t) i] != nullptr)
                off.publishSample (i, pads[(size_t) i]);

        off.copyStateFrom (live);
        off.setSongMode (cancion);         // exportar#fuente
        off.setMarcadoresEnVivo (false);   // LS4 el fichero llega al final: sin BUCLE ni PAUSA
        //  Sin el limitador de seguridad: es de la escucha. Impreso aqui, el
        //  bufferPeak de abajo medía un pico que el limitador acababa de
        //  aplastar, nunca lo encontraba por encima de 1.0 y anunciaba que no
        //  habia hecho falta bajar nada - sobre una señal que ya venia
        //  saturada. Medir y compensar solo sirve si hay algo que medir.
        off.setSafetyLimiter (false);

        if (soloPad >= 0)
        {
            // A stem must contain its pad even if that pad is muted in the
            // live mix — you export stems precisely to rebalance later.
            off.clearSolo();
            for (int i = 0; i < kNumPads; ++i)
                off.setPadMute (i, i != soloPad);
            //  LS2 la pista de un pad no lleva clips; la de audio, solo los suyos.
            if (soloPad >= kNumPads) off.copiaClipsDe (live, soloPad - kNumPads);
            else                     off.publicaClips (nullptr, 0);
        }

        off.setPlaying (true);
        bool parado = false;
        PicoReal picoReal;
        if (soloPad < 0) sonoridad.prepara (sampleRate);

        //  EL UNICO buffer del rebote, y mide un bloque. Ver la cabecera: el
        //  que media la cancion entera es el que cerraba la app.
        juce::AudioBuffer<float> trozo (2, kBlock);

        for (juce::int64 pos = 0; pos < totalLen; pos += kBlock)
        {
            if (threadShouldExit())
            {
                resultOk = false;
                resultText = T ("Cancelado");
                finished.store (true, std::memory_order_release);
                return false;
            }

            const int n = (int) juce::jmin ((juce::int64) kBlock, totalLen - pos);

            //  EL SECUENCIADOR PARA EN LA RAYA DEL COMPAS, a la muestra. Lo
            //  que sigue es la cola: las voces y los efectos que ya sonaban,
            //  por el mismo camino que un STOP en vivo.
            if (! parado && pos + n > bodyLen)
            {
                const int n1 = (int) juce::jmax ((juce::int64) 0, bodyLen - pos);
                if (n1 > 0) off.renderNextBlock (trozo, 0, n1);
                off.setPlaying (false);
                parado = true;
                if (n > n1) off.renderNextBlock (trozo, n1, n - n1);
            }
            else
                off.renderNextBlock (trozo, 0, n);

            //  Y LOS ULTIMOS 20 ms A CERO: el fichero no acaba en un clic.
            const juce::int64 fadeN = juce::jmin (totalLen - bodyLen,
                                                  (juce::int64) (kFundido * sampleRate));
            const juce::int64 desde = totalLen - fadeN;
            if (fadeN > 0 && pos + n > desde)
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto* d = trozo.getWritePointer (ch);
                    for (int i = (int) juce::jmax ((juce::int64) 0, desde - pos); i < n; ++i)
                        d[i] *= 1.0f - (float) (pos + i - desde + 1) / (float) fadeN;
                }

            if (peakOut != nullptr)
            {
                if (writer == nullptr) { picoReal.mete (trozo, n); *peakOut = picoReal.pico; }
                else
                    for (int ch = 0; ch < 2; ++ch)
                        *peakOut = juce::jmax (*peakOut, trozo.getMagnitude (ch, 0, n));
            }

            if (writer == nullptr && normaliza && soloPad < 0) sonoridad.mete (trozo, n);

            if (writer != nullptr)
            {
                if (! juce::exactlyEqual (gain, 1.0f))
                    for (int ch = 0; ch < 2; ++ch)
                        trozo.applyGain (ch, 0, n, gain);
                if (soloPad < 0) sonoridad.mete (trozo, n);

                if (! writer->writeFromAudioSampleBuffer (trozo, 0, n))
                {
                    off.setPlaying (false);
                    return false;              // disco lleno, o el fichero se fue
                }
            }

            // Freeing retired buffers here keeps the clone's queue from
            // filling on a long render; it is the message thread's job in the
            // live engine, and this background thread owns this clone.
            off.collectRetiredSamples();

            if ((pos & 0x3ffff) == 0)
            {
                const float within = (float) pos / (float) juce::jmax ((juce::int64) 1, totalLen);
                const float base01 = (float) pasada / (float) totalPasses;
                progress.store (base01 + within / (float) totalPasses, std::memory_order_relaxed);
            }
        }

        off.setPlaying (false);
        if (soloPad < 0 && (writer != nullptr || normaliza)) lufsMezcla = sonoridad.lufs();
        return true;
    }

    //  LO QUE SALE DEL TELEFONO LLEVABA SU NOMBRE Y NADA MAS.
    //
    //  El diccionario de metadatos iba VACIO -`{}`- asi que el rebote salia con
    //  la cabecera de formato y punto: un reproductor lo enseñaba por el nombre
    //  del fichero, y un rebote por pistas eran dieciseis lineas sin titulo ni
    //  orden. Es la unica funcion de la app cuyo resultado sale de aqui, o sea
    //  justo la que mas falta le hacia decir de donde viene.
    //
    //  Y LAS CLAVES NO SON LAS MISMAS EN LOS DOS FORMATOS, que es donde esto se
    //  hace mal: el WAV las guarda en un trozo INFO -`riffInfo*`- y el OGG en
    //  comentarios Vorbis -`id3*`, que JUCE traduce a TITLE/ARTIST/ALBUM-.
    //  Escribir un juego solo deja al otro formato mudo SIN QUEJARSE, porque
    //  `addMetadata` ignora en silencio la clave que no reconoce. Por eso el
    //  banco lee los dos ficheros DE VUELTA en vez de fiarse de que se llamo al
    //  setter.
    //
    //  El titulo de una pista es el nombre del PAD y no el del fichero: el
    //  fichero lleva el nombre saneado -sin espacios ni acentos, porque es una
    //  ruta- y el metadato no tiene esa limitacion. Y el numero de pista va
    //  puesto, o dieciseis pistas vuelven barajadas por orden alfabetico, que
    //  es el mismo fallo que las dos cifras de GUARDAR KIT.
    juce::StringPairArray metadatos (int soloPad) const
    {
        const bool maestro = (soloPad < 0);
        const juce::String titulo = maestro
            ? base
            : soloPad >= kNumPads ? T ("PISTA") + " " + juce::String (soloPad - kNumPads + 1)
            : (padNames[(size_t) soloPad].isNotEmpty() ? padNames[(size_t) soloPad]
                                                       : ("pad " + juce::String (soloPad + 1)));

        juce::StringPairArray m;
        if (ogg)
        {
            m.set (juce::OggVorbisAudioFormat::id3title,  titulo);
            m.set (juce::OggVorbisAudioFormat::id3album,  base);
            m.set (juce::OggVorbisAudioFormat::encoderName, "ZATI Sampler");
            if (artista.isNotEmpty())
                m.set (juce::OggVorbisAudioFormat::id3artist, artista);
            if (! maestro)
                m.set (juce::OggVorbisAudioFormat::id3trackNumber, juce::String (soloPad + 1));
        }
        else
        {
            m.set (juce::WavAudioFormat::riffInfoTitle,       titulo);
            m.set (juce::WavAudioFormat::riffInfoProductName, base);
            m.set (juce::WavAudioFormat::riffInfoSoftware,    "ZATI Sampler");
            if (artista.isNotEmpty())
                m.set (juce::WavAudioFormat::riffInfoArtist, artista);
            if (! maestro)
                m.set (juce::WavAudioFormat::riffInfoTrackNo, juce::String (soloPad + 1));
        }
        return m;
    }

    juce::String extension() const { return ogg ? ".ogg" : ".wav"; }

    juce::File uniqueFile (const juce::String& name) const
    {
        return dir.getChildFile (name).getNonexistentSibling (false);
    }

    static juce::String sanitise (const juce::String& s)
    {
        auto t = s.upToLastOccurrenceOf (".", false, false);
        if (t.isEmpty()) t = s;
        return ProjectStore::paraExportar (t.substring (0, 24), "pad");
    }

    static constexpr int kBlock = 512;
    Sonoridad sonoridad;

    AudioEngine& live;
    juce::int64 bodyLen = 0;     // muestras de compases; lo pone run() del plan
public:
    int pistasMudas = 0;         // banco: pistas que no llegaron a fichero
    double lufsMezcla = -200.0;  // la mezcla escrita, ya con la ganancia; -200 sin mezcla
private:
    PadSamples   pads;
    PadNames     padNames;
    juce::File   dir;
    juce::String base;
    //  De la PERSONA y no del proyecto, como el idioma, la carcasa y el master:
    //  quien firma es el mismo en todos sus temas. Vacio no se escribe - un
    //  ARTIST en blanco es peor que ninguno, porque un reproductor lo enseña
    //  como un artista que se llama "".
    juce::String artista;
    bool         stems;
    double       sampleRate;
    //  OGG VORBIS Y NO MP3, y no por gusto: el codificador de MP3 es LAME, que
    //  no viene con JUCE y arrastra su propia licencia. Vorbis SI viene, es
    //  libre de patentes, comprime lo mismo y lo abre cualquier telefono - un
    //  master de tres minutos pasa de 30 MB a 3, que es lo que separa "lo
    //  tengo" de "te lo mando".
    bool         ogg = false;
    bool         cancion = false, normaliza = false;
    int          totalPasses = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Exporter)
};


// ============================================================================
//  RebotVivo — el tercer modo de EXPORTAR: la cancion SUENA y lo que suena se
//  escribe.
//
//  Se pidio «opcion de exportar en Live, con un count in para no perder el
//  tiempo», y no existia: MASTER y PISTAS son los dos OFFLINE -un motor
//  clonado, tres minutos de musica en un par de segundos- y REMUESTREAR es un
//  rebote en vivo pero a un PAD, no a un fichero.
//
//  VIVE AQUI y no en una unidad propia porque es lo mismo que hace `Exporter`
//  -escribir un fichero de audio de la cancion- con el mismo formato, el mismo
//  destino y las mismas dos respuestas de WAV y OGG. Un segundo sitio que
//  abriera un `AudioFormatWriter` seria la misma regla escrita dos veces.
//
//  LA DIFERENCIA ES DE QUIEN RENDERIZA. Alli el hilo del rebote llama a un
//  motor propio; aqui el motor es el VIVO y quien renderiza es la tarjeta de
//  sonido, asi que este hilo no puede pedirle nada: se limita a vaciar el
//  anillo que el hilo de audio va llenando (ver `AudioEngine::vivoArma`) y a
//  escribirlo. Cero contacto con el hilo de audio mas alla del FIFO.
//
//  Y NO SE MIDE EL PICO NI SE COMPENSA, que es la otra diferencia y va
//  escrita: el rebote offline hace DOS pasadas porque el pico manda la
//  ganancia y hay que conocerlo antes de escribir la primera muestra. En vivo
//  no hay segunda pasada posible — la musica pasa una vez — asi que lo que se
//  escribe es exactamente lo que sale por los altavoces, con el limitador del
//  master ya puesto. Es la misma decision que el remuestreo.
// ============================================================================
class RebotVivo : public juce::Thread
{
public:
    RebotVivo (AudioEngine& motorVivo, juce::File destino, double sr, bool comprimido,
               juce::String quien = {}, juce::String titulo = {})
        : juce::Thread ("zati-vivo"),
          motor (motorVivo), fichero (std::move (destino)), sampleRate (sr),
          ogg (comprimido), artista (std::move (quien)), nombre (std::move (titulo)) {}

    ~RebotVivo() override { stopThread (4000); }

    juce::int64 escritas() const noexcept { return puestas.load (std::memory_order_relaxed); }
    bool        fueMal()   const noexcept { return roto.load (std::memory_order_relaxed); }

    void run() override
    {
        fichero.deleteFile();
        auto stream = fichero.createOutputStream();
        if (stream == nullptr || ! stream->openedOk()) { roto = true; return; }

        std::unique_ptr<juce::AudioFormat> fmt;
        if (ogg) fmt.reset (new juce::OggVorbisAudioFormat());
        else     fmt.reset (new juce::WavAudioFormat());

        juce::StringPairArray m;
        if (ogg)
        {
            m.set (juce::OggVorbisAudioFormat::id3title, nombre);
            m.set (juce::OggVorbisAudioFormat::encoderName, "ZATI Sampler");
            if (artista.isNotEmpty()) m.set (juce::OggVorbisAudioFormat::id3artist, artista);
        }
        else
        {
            m.set (juce::WavAudioFormat::riffInfoTitle, nombre);
            if (artista.isNotEmpty()) m.set (juce::WavAudioFormat::riffInfoArtist, artista);
        }

        std::unique_ptr<juce::OutputStream> flujo (std::move (stream));
        auto writer = fmt->createWriterFor (flujo, opcionesDeEscritor (sampleRate, ogg, m));
        if (writer == nullptr) { roto = true; return; }

        juce::AudioBuffer<float> trozo (2, kTrozo);

        //  Y SE VACIA TAMBIEN DESPUES DE PARAR, que es la mitad que se olvida:
        //  cuando la persona toca PARAR el anillo lleva dentro lo ultimo que
        //  sono, y salir del bucle ahi corta la cancion antes de tiempo.
        //
        //  Lo garantiza la FORMA del bucle y no una guarda: la unica salida
        //  esta en la rama de «no habia nada que leer», asi que mientras quede
        //  cola se escribe pase lo que pase con la señal de parada. La primera
        //  version llevaba ademas un `&& ! motor.vivoArmado()` y se quito
        //  midiendo: no cambiaba una muestra -el banco da el mismo fichero con
        //  el y sin el- y empeoraba el unico caso donde habria hecho algo, que
        //  es que alguien pare el hilo sin cerrar el grifo antes: con la guarda
        //  ese bucle no sale nunca y se come los cuatro segundos de
        //  `stopThread`.
        for (;;)
        {
            const int n = motor.vivoLee (trozo, kTrozo);
            if (n > 0)
            {
                if (! writer->writeFromAudioSampleBuffer (trozo, 0, n)) { roto = true; break; }
                puestas.fetch_add (n, std::memory_order_relaxed);
            }
            else
            {
                if (threadShouldExit()) break;
                //  Veinte milisegundos: el anillo son dos segundos, asi que ni
                //  de lejos se llena mientras este hilo duerme, y despertar mil
                //  veces por segundo para copiar nada es gastar bateria.
                wait (20);
            }
        }

        writer.reset();
        if (roto.load (std::memory_order_relaxed)) fichero.deleteFile();
    }

private:
    static constexpr int kTrozo = 4096;

    AudioEngine& motor;
    juce::File   fichero;
    double       sampleRate;
    bool         ogg;
    juce::String artista, nombre;
    std::atomic<juce::int64> puestas { 0 };
    std::atomic<bool>        roto { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RebotVivo)
};


// ============================================================================
//  LS2 RindeTramo — A AUDIO: un tramo de patrones de la cancion, a un buffer.
//
//  El mismo motor clonado que `Exporter`, sin fichero: los bloques del tramo
//  llegan ya recortados y corridos al compas 0, los clips se quitan (solo
//  suenan patrones) y la cola de los efectos entra en la toma, recortada
//  donde baja de -80 dB.
// ============================================================================
class RindeTramo : public juce::Thread
{
public:
    RindeTramo (AudioEngine& motorVivo, Exporter::PadSamples muestras,
                std::vector<AudioEngine::BloqueSong> tramo, int compases,
                juce::int64 saltar, juce::int64 cuerpo, double sr)
        : juce::Thread ("zati-tramo"),
          vivo (motorVivo), pads (std::move (muestras)), bloques (std::move (tramo)),
          nCompases (compases), salta (saltar), cuerpoN (cuerpo),
          sampleRate (sr > 0.0 ? sr : 44100.0) {}

    ~RindeTramo() override { stopThread (4000); }

    std::atomic<bool>  hecho    { false };
    std::atomic<float> progreso { 0.0f };
    //  Escrito antes de soltar `hecho`.
    SampleBuffer::Ptr  resultado;

    void run() override
    {
        auto motor = std::make_unique<AudioEngine>();
        auto& off = *motor;
        off.setOffline (true);
        off.prepareToPlay (sampleRate, kBloque);
        for (int i = 0; i < Exporter::kNumPads; ++i)
            if (pads[(size_t) i] != nullptr) off.publishSample (i, pads[(size_t) i]);
        off.copyStateFrom (vivo);
        off.setSafetyLimiter (false);
        off.publicaClips (nullptr, 0);
        off.clearSongLoop();
        off.setSongMode (true);
        off.setSongLength (nCompases);
        off.publicaBloques (bloques.data(), (int) bloques.size());
        off.publicaMarcadores (nullptr, 0);   // LS4 el tramo suena tal cual

        const auto colaN = (juce::int64) std::llround (juce::jmax (Exporter::kColaMin,
                                                                   off.getColaSeconds()) * sampleRate);
        const auto largo = cuerpoN + colaN;
        auto* sb = new SampleBuffer();
        sb->sourceSampleRate = sampleRate;
        sb->buffer.setSize (2, (int) largo);
        sb->buffer.clear();
        SampleBuffer::Ptr dueno (sb);

        juce::AudioBuffer<float> trozo (2, kBloque);
        const auto finCuerpo = salta + cuerpoN, total = salta + largo;
        bool parado = false;
        off.setPlaying (true);
        for (juce::int64 pos = 0; pos < total; pos += kBloque)
        {
            if (threadShouldExit()) { hecho.store (true, std::memory_order_release); return; }
            const int n = (int) juce::jmin ((juce::int64) kBloque, total - pos);
            trozo.clear();
            if (! parado && pos + n > finCuerpo)
            {
                const int n1 = (int) juce::jmax ((juce::int64) 0, finCuerpo - pos);
                if (n1 > 0) off.renderNextBlock (trozo, 0, n1);
                off.setPlaying (false);
                parado = true;
                if (n > n1) off.renderNextBlock (trozo, n1, n - n1);
            }
            else
                off.renderNextBlock (trozo, 0, n);

            const auto desde = juce::jmax (pos, salta);
            if (desde < pos + n)
                for (int ch = 0; ch < 2; ++ch)
                    sb->buffer.copyFrom (ch, (int) (desde - salta), trozo, ch,
                                         (int) (desde - pos), (int) (pos + n - desde));
            off.collectRetiredSamples();
            progreso.store ((float) pos / (float) juce::jmax ((juce::int64) 1, total),
                            std::memory_order_relaxed);
        }

        //  La cola se queda hasta donde suena, con 20 ms de bajada.
        int fin = (int) cuerpoN;
        for (int i = (int) largo - 1; i >= (int) cuerpoN; --i)
            if (std::abs (sb->buffer.getSample (0, i)) > 1.0e-4f
                || std::abs (sb->buffer.getSample (1, i)) > 1.0e-4f) { fin = i + 1; break; }
        const int baja = juce::jmin ((int) (Exporter::kFundido * sampleRate), (int) largo - fin);
        fin += baja;
        if (fin > (int) cuerpoN)
            for (int ch = 0; ch < 2; ++ch)
                sb->buffer.applyGainRamp (ch, fin - baja, baja, 1.0f, 0.0f);
        sb->buffer.setSize (2, juce::jmax (1, fin), true);

        resultado = dueno;
        hecho.store (true, std::memory_order_release);
    }

private:
    static constexpr int kBloque = 512;
    AudioEngine&                         vivo;
    Exporter::PadSamples                 pads;
    std::vector<AudioEngine::BloqueSong> bloques;
    int                                  nCompases;
    juce::int64                          salta, cuerpoN;
    double                               sampleRate;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RindeTramo)
};
