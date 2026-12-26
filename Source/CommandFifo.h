#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>

// ============================================================================
//  CommandFifo - los disparos del hilo de mensajes al de audio, sin cerrojos.
//
//  Un solo productor y un solo consumidor, y las dos mitades son contrato y no
//  recomendacion (juce::AbstractFifo): el que empuja es el hilo de MENSAJES y
//  nadie mas -el cargador de muestras publica por el hueco atomico del motor,
//  no por aqui- y el que vacia es el de AUDIO, dentro de renderNextBlock. Un
//  segundo consumidor no la degrada, la ATASCA para siempre; por eso el MIDI,
//  que llega por un hilo propio, tiene su propia cola.
//
//  startFrame es el desplazamiento dentro del bloque en el que se consume el
//  comando. Un toque va siempre a 0 - el temblor de un dedo se come un bloque
//  entero - pero el campo viaja igual, y es lo que le da al secuenciador un
//  disparo exacto a la muestra sin reescribir nada.
// ============================================================================
struct Command
{
    enum class Type : uint8_t { NoteOn, NoteOff, Panic, Pedal };

    //  QUE NOTA SE SUELTA, en un NoteOff.
    //
    //  Un NoteOff soltaba TODAS las voces del pad -`for (auto& v : voices) if
    //  (v.slot == c.slot) v.release()`-, que es exacto mientras un pad sea un
    //  golpe y deja de serlo en cuanto un teclado toca un acorde en el mismo
    //  pad: levantar UN dedo apagaba las tres notas. Con un pedal debajo la
    //  diferencia es todavia mayor.
    //
    //  El campo que lo dice es `semitones`, que ya viajaba, y esta centinela
    //  significa «todas»: asi `postNoteOff(slot)` -el dedo en un pad, la ficha,
    //  el secuenciador- se sigue comportando exactamente igual. Un centinela
    //  lejisimos de cualquier semitono real: la afinacion del motor llega a 48.
    static constexpr int kTodasLasNotas = -1000;

    Type  type       = Type::NoteOn;
    int   slot       = 0;
    float semitones  = 0.0f;
    //  Default full, not 0.8: anything that does not measure a strike - the
    //  sequencer, a chain one-shot, a test tone - means "as loud as this pad
    //  is set to", and scaling those by 0.8 would quietly cost every one of
    //  them 2 dB against a hard tap.
    float velocity   = 1.0f;
    int   startFrame = 0;

    //  Where in the SOURCE to start, 0..1, or negative for "wherever the pad's
    //  trim says". Only the preview uses it: tapping the waveform has to play
    //  from the point that was tapped without moving the pad's own start.
    float from01     = -1.0f;

    //  CUANTO DURA LA NOTA. Ver AudioEngine::kGateSuelta.
    //
    //  Solo una de las tres sentinelas -sostenida, un paso, una audicion- y
    //  nunca un numero: los largos de verdad los escribe el secuenciador, que
    //  no pasa por esta cola. Asi el hilo de mensajes no tiene que saber a que
    //  frecuencia va el aparato, que ademas es un dato que el de audio cambia
    //  en cada cambio de ruta.
    int   gate       = -3;      // = AudioEngine::kGateAudicion

    //  EL PEDAL DE SOSTENIDO, en un `Type::Pedal`. Un bool y no reusar
    //  `velocity`: el hilo de audio lee esto en un `switch` y «velocity mayor
    //  que medio significa pisado» es exactamente la clase de regla que la
    //  siguiente tanda lee al reves. Cuesta cuatro bytes en una cola de 256.
    bool  abajo      = false;
};

class CommandFifo
{
public:
    // --- Producer (message thread) ---
    bool push (const Command& c) noexcept
    {
        int start1, size1, start2, size2;
        fifo.prepareToWrite (1, start1, size1, start2, size2);

        if (size1 + size2 < 1)
            return false;   // full — caller drops (may log on the message thread)

        if (size1 > 0) storage[(size_t) start1] = c;
        else           storage[(size_t) start2] = c;

        fifo.finishedWrite (size1 + size2);
        return true;
    }

    // --- Consumer (audio thread) ---
    template <typename Fn>
    void drain (Fn&& fn) noexcept
    {
        int start1, size1, start2, size2;
        fifo.prepareToRead (fifo.getNumReady(), start1, size1, start2, size2);

        for (int i = 0; i < size1; ++i) fn (storage[(size_t) (start1 + i)]);
        for (int i = 0; i < size2; ++i) fn (storage[(size_t) (start2 + i)]);

        fifo.finishedRead (size1 + size2);
    }

private:
    static constexpr int kCapacity = 256;
    juce::AbstractFifo          fifo { kCapacity };
    std::array<Command, kCapacity> storage {};
};

//  LA MISMA FORMA PARA UN DATO SUELTO: un productor, un consumidor, sin
//  reservas. Llena, tira. Por ella va lo que se toca por MIDI con REC armado,
//  del hilo que entrega el MIDI al de mensajes.
template <typename Dato, int kHuecos>
class ColaSimple
{
public:
    bool push (const Dato& d) noexcept
    {
        int s1, z1, s2, z2;
        fifo.prepareToWrite (1, s1, z1, s2, z2);
        if (z1 + z2 < 1) return false;
        store[(size_t) (z1 > 0 ? s1 : s2)] = d;
        fifo.finishedWrite (1);
        return true;
    }

    template <typename Fn>
    void drain (Fn&& fn)
    {
        int s1, z1, s2, z2;
        fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
        for (int i = 0; i < z1; ++i) fn (store[(size_t) (s1 + i)]);
        for (int i = 0; i < z2; ++i) fn (store[(size_t) (s2 + i)]);
        fifo.finishedRead (z1 + z2);
    }

private:
    juce::AbstractFifo fifo { kHuecos };
    std::array<Dato, (size_t) kHuecos> store {};
};
