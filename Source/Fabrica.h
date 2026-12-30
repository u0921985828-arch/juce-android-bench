#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <vector>

// ============================================================================
//  Fabrica: los sesenta y cuatro sonidos, YA HECHOS.
//
//  Se sintetizaban al arrancar y sonaban a juguete: una bateria, un bajo o unas
//  cuerdas se graban. Ahora son grabaciones en dominio publico (CC0) mezcladas
//  y acabadas fuera de linea, y las maquinas del banco B siguen siendo osciladores
//  nuestros. De donde sale cada una lo dice THIRD-PARTY.md y como se hace,
//  `Tools/fabrica`, que escribe tambien los ogg de `Source/kit` y esta tabla.
//
//  Cada fichero trae ya su nivel -la sonoridad de `Kits::kTargetLufsish`- y su
//  techo, asi que aqui solo se descomprime.
// ============================================================================
namespace Fabrica
{
    struct Sonido { const char* nombre; float hz, segundos; };      // hz: la nota de su cero; 0 = sin nota

//      nombre          hz  segundos
inline constexpr Sonido kSonidos[64] = {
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
};

    //  Funcion PURA de su indice: se llama desde cuatro hebras a la vez.
    inline juce::AudioBuffer<float> abre (int i)
    {
        juce::AudioBuffer<float> b;
        i = juce::jlimit (0, 63, i);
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
