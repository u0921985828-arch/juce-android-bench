#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <vector>

// ============================================================================
//  Fabrica: los ciento noventa y dos sonidos, YA HECHOS.
//
//  Se sintetizaban al arrancar y sonaban a juguete: una bateria, un bajo o unas
//  cuerdas se graban. Ahora son grabaciones en dominio publico (CC0) mezcladas
//  y acabadas fuera de linea, y las maquinas del banco B siguen siendo osciladores
//  nuestros. De donde sale cada una lo dice THIRD-PARTY.md y como se hace,
//  `Tools/fabrica`, que escribe tambien los ogg de `Source/kit` y esta tabla.
//
//  Los sesenta y cuatro primeros son los cuatro bancos con los que abre la app;
//  detras van ocho KITS POR ESTILOS de dieciseis, con el mismo papel en el mismo
//  pad -bombo en el 1, caja en el 2, bajo en el 13- y todo lo que tiene nota en
//  LA menor: se cambia de kit sin tocar el patron.
//
//  Cada fichero trae ya su nivel -la sonoridad de `Kits::kTargetLufsish`- y su
//  techo, asi que aqui solo se descomprime.
// ============================================================================
namespace Fabrica
{
    struct Sonido { const char* nombre; float hz, segundos; };      // hz: la nota de su cero; 0 = sin nota

//      nombre          hz  segundos
inline constexpr int kCuantos = 192;
inline constexpr Sonido kSonidos[kCuantos] = {
    { "KICK",        0.00f, 0.55f }, { "SNARE",       0.00f, 0.60f },
    { "HAT",         0.00f, 0.20f }, { "OPEN",        0.00f, 0.90f },
    { "RIM",         0.00f, 0.45f }, { "TOM LO",     86.00f, 1.20f },
    { "TOM MI",    126.00f, 1.10f }, { "TOM HI",    178.00f, 0.90f },
    { "CLAP",        0.00f, 0.60f }, { "RIDE",        0.00f, 2.40f },
    { "CRASH",       0.00f, 3.00f }, { "SHAKE",       0.00f, 0.26f },
    { "CONGA",     220.00f, 0.60f }, { "COWBELL",     0.00f, 0.40f },
    { "TAMB",        0.00f, 0.40f }, { "SPLASH",      0.00f, 1.50f },

    { "BD",          0.00f, 1.50f }, { "SD",          0.00f, 0.50f },
    { "CH",          0.00f, 0.09f }, { "OH",          0.00f, 0.55f },
    { "RS",          0.00f, 0.09f }, { "LT",         73.00f, 1.00f },
    { "MT",        108.00f, 0.80f }, { "HT",        158.00f, 0.65f },
    { "CP",          0.00f, 0.50f }, { "CY",          0.00f, 1.80f },
    { "CB",        540.00f, 0.40f }, { "CLAVE",    2490.00f, 0.16f },
    { "MARACA",      0.00f, 0.09f }, { "LC",        171.00f, 0.60f },
    { "MC",        257.00f, 0.50f }, { "HC",        389.00f, 0.40f },

    { "VINYL",       0.00f, 3.00f }, { "HISS",        0.00f, 3.00f },
    { "RISER",       0.00f, 4.00f }, { "FALL",        0.00f, 2.60f },
    { "IMPACT",      0.00f, 3.00f }, { "CLICK",       0.00f, 0.12f },
    { "STATIC",      0.00f, 0.60f }, { "WIND",        0.00f, 3.00f },
    { "THUMP",       0.00f, 0.70f }, { "GLITCH",      0.00f, 0.50f },
    { "SCRAPE",      0.00f, 0.30f }, { "BOOM",        0.00f, 3.00f },
    { "TICK",        0.00f, 0.05f }, { "SWELL",       0.00f, 2.45f },
    { "CRACKL",      0.00f, 2.00f }, { "DRONE",       0.00f, 3.00f },

    { "BASS",       55.00f, 2.40f }, { "SAW BS",     73.42f, 2.00f },
    { "SUB BS",     36.71f, 2.40f }, { "STAB",      220.00f, 1.10f },
    { "CHORD",     130.81f, 3.40f }, { "MINOR",     110.00f, 3.40f },
    { "PAD",       220.00f, 3.80f }, { "BELL",      659.26f, 3.00f },
    { "PLUCK",     440.00f, 1.80f }, { "KEY",       329.63f, 3.00f },
    { "ORGAN",     220.00f, 1.80f }, { "BRASS",     164.81f, 1.60f },
    { "STRING",    261.63f, 3.80f }, { "FIFTH",     110.00f, 2.40f },
    { "LEAD",      523.25f, 2.40f }, { "ARP",       392.00f, 1.00f },

    { "KICK",        0.00f, 0.60f }, { "SNARE",       0.00f, 0.45f },
    { "HAT",         0.00f, 0.07f }, { "OPEN",        0.00f, 0.42f },
    { "SNAP",        0.00f, 0.35f }, { "LONG BD",    55.00f, 1.90f },
    { "SNARE 2",     0.00f, 0.30f }, { "BELL PRC",  880.00f, 0.70f },
    { "CLAP",        0.00f, 0.50f }, { "CRASH",       0.00f, 2.60f },
    { "SHAKER",      0.00f, 0.16f }, { "TOM",       110.00f, 0.90f },
    { "GLIDE BS",   55.00f, 2.60f }, { "DARK KEY",  110.00f, 3.60f },
    { "FLUTE",     440.00f, 2.40f }, { "CHOIR",     220.00f, 3.00f },

    { "KICK",        0.00f, 0.50f }, { "SNARE",       0.00f, 0.40f },
    { "HAT",         0.00f, 0.10f }, { "OPEN",        0.00f, 0.50f },
    { "RIM",         0.00f, 0.22f }, { "DEEP BD",     0.00f, 0.80f },
    { "RIM CLAP",    0.00f, 0.32f }, { "CONGA",     220.00f, 0.50f },
    { "CLAP",        0.00f, 0.45f }, { "RIDE",        0.00f, 1.90f },
    { "SHAKER",      0.00f, 0.17f }, { "TAMB",        0.00f, 0.28f },
    { "ORGAN BS",   55.00f, 1.10f }, { "PIANO CH",  220.00f, 2.20f },
    { "STAB",      220.00f, 0.90f }, { "VOX",       440.00f, 1.30f },

    { "KICK",        0.00f, 0.55f }, { "SNARE",       0.00f, 0.30f },
    { "HAT",         0.00f, 0.06f }, { "OPEN",        0.00f, 0.36f },
    { "RIM",         0.00f, 0.12f }, { "RUMBLE",     55.00f, 1.80f },
    { "NOISE SD",    0.00f, 0.35f }, { "LOW TOM",   110.00f, 0.80f },
    { "CLAP",        0.00f, 0.40f }, { "RIDE",        0.00f, 1.60f },
    { "SHAKER",      0.00f, 0.10f }, { "METAL",     659.26f, 0.80f },
    { "ACID",       55.00f, 1.00f }, { "DUB CH",    220.00f, 3.00f },
    { "RAVE",      220.00f, 1.00f }, { "SWEEP",       0.00f, 3.20f },

    { "KICK",        0.00f, 0.50f }, { "SNARE",       0.00f, 0.50f },
    { "HAT",         0.00f, 0.13f }, { "OPEN",        0.00f, 0.50f },
    { "RIM",         0.00f, 0.30f }, { "SOFT BD",     0.00f, 0.70f },
    { "BRUSH",       0.00f, 0.45f }, { "WOOD",      659.26f, 0.35f },
    { "SNAPS",       0.00f, 0.40f }, { "RIDE",        0.00f, 2.00f },
    { "SHAKER",      0.00f, 0.20f }, { "VINYL",       0.00f, 2.60f },
    { "UP BASS",    55.00f, 1.80f }, { "EP CHORD",  110.00f, 3.20f },
    { "NYLON",     220.00f, 2.40f }, { "KALIMBA",   440.00f, 1.80f },

    { "KICK",        0.00f, 0.45f }, { "SNARE",       0.00f, 0.50f },
    { "HAT",         0.00f, 0.12f }, { "OPEN",        0.00f, 0.60f },
    { "RIM",         0.00f, 0.35f }, { "DUST BD",     0.00f, 0.40f },
    { "CRACK SD",    0.00f, 0.40f }, { "BONGO",     329.63f, 0.40f },
    { "CLAP",        0.00f, 0.40f }, { "CRASH",       0.00f, 2.40f },
    { "TAMB",        0.00f, 0.30f }, { "SCRATCH",     0.00f, 0.45f },
    { "FAT BASS",   55.00f, 1.80f }, { "PIANO",     110.00f, 2.60f },
    { "HORNS",     220.00f, 1.10f }, { "STRINGS",   220.00f, 2.20f },

    { "KICK",        0.00f, 0.35f }, { "SNARE",       0.00f, 0.42f },
    { "HAT",         0.00f, 0.09f }, { "OPEN",        0.00f, 0.40f },
    { "GHOST",       0.00f, 0.22f }, { "SUB BD",      0.00f, 0.70f },
    { "ROOM SD",     0.00f, 0.80f }, { "HI TOM",    261.63f, 0.50f },
    { "CLAP",        0.00f, 0.35f }, { "RIDE",        0.00f, 1.50f },
    { "SHAKER",      0.00f, 0.13f }, { "GLITCH",      0.00f, 0.50f },
    { "REESE",      55.00f, 2.40f }, { "AIR PAD",   220.00f, 3.60f },
    { "STAB",      220.00f, 0.90f }, { "RISE",        0.00f, 3.20f },

    { "KICK",        0.00f, 0.42f }, { "SNARE",       0.00f, 0.30f },
    { "HAT",         0.00f, 0.08f }, { "OPEN",        0.00f, 0.35f },
    { "RIM",         0.00f, 0.20f }, { "LOW BD",     55.00f, 1.30f },
    { "TIMBAL",    587.33f, 0.60f }, { "TUMBA",     146.83f, 0.60f },
    { "CLAP",        0.00f, 0.32f }, { "CRASH",       0.00f, 2.00f },
    { "GUIRA",       0.00f, 0.26f }, { "BONGO",     369.99f, 0.35f },
    { "BASS",       55.00f, 1.40f }, { "PLUCK",     440.00f, 1.40f },
    { "MARIMBA",   440.00f, 1.20f }, { "SIREN",     440.00f, 2.20f },

    { "CAJON",       0.00f, 0.60f }, { "CAJON SD",    0.00f, 0.50f },
    { "MARACA",      0.00f, 0.20f }, { "EGG",         0.00f, 0.22f },
    { "CLAVES",      0.00f, 0.35f }, { "DUM",       110.00f, 0.80f },
    { "TAK",         0.00f, 0.45f }, { "PA",          0.00f, 0.40f },
    { "PALMAS",      0.00f, 0.60f }, { "GONG",      110.00f, 3.40f },
    { "EGG SOFT",    0.00f, 0.20f }, { "CASTANET",    0.00f, 0.30f },
    { "TUMBA",     110.00f, 0.70f }, { "CONGA",     185.00f, 0.60f },
    { "BONGO HI",  261.63f, 0.40f }, { "BONGO LO",  146.83f, 0.50f },
};

    //  Funcion PURA de su indice: se llama desde cuatro hebras a la vez.
    inline juce::AudioBuffer<float> abre (int i)
    {
        juce::AudioBuffer<float> b;
        i = juce::jlimit (0, kCuantos - 1, i);
        const auto recurso = "kit_" + juce::String (i).paddedLeft ('0', 2) + "_"
                           + juce::String (kSonidos[i].nombre).toLowerCase().replaceCharacter (' ', '_') + "_ogg";
        int pesa = 0;
        const char* datos = BinaryData::getNamedResource (recurso.toRawUTF8(), pesa);
        jassert (datos != nullptr);
        if (datos == nullptr) return b;

        juce::OggVorbisAudioFormat ogg;
        std::unique_ptr<juce::AudioFormatReader> r (ogg.createReaderFor (new juce::MemoryInputStream (datos, (size_t) pesa, false), true));
        jassert (r != nullptr && r->sampleRate == 48000.0);
        if (r == nullptr) return b;
        b.setSize ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        return b;
    }
}
