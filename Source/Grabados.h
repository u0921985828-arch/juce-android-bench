#pragma once

#include <JuceHeader.h>
#include "SampleBuffer.h"
#include "Sintes.h"

// ============================================================================
//  Grabados — los instrumentos que salen de una grabacion y no de una formula.
//
//  Hasta aqui las veinticuatro familias se sintetizaban enteras. En un bajo, un
//  sub, un barrido de sincronia o una FM eso es exactamente lo que el
//  instrumento ES. En un piano, una seccion de cuerda o un saxo es una
//  imitacion, y se oye como lo que es: un juguete.
//
//  Un TONO es una grabacion -o un modelo rendido fuera, donde hay tiempo de
//  sobra- partida en NUEVE raices, una cada seis semitonos, que es la mitad de
//  estiramiento que en lo sintetizado: tres semitonos como mucho. Los que
//  sostienen traen el bucle ya buscado y cosido. De donde sale cada uno, con su
//  licencia CC0, en Tools/instrumentos/PROCEDENCIA.md.
//
//  UN PRESET NO ES UN TONO. Un preset es un tono mas una cadena de acabado que
//  corre en el aparato, y los cuatro mandos de la familia mueven esa cadena: el
//  golpe, la caja, el conjunto, la sala... Asi dieciseis presets salen de tres o
//  cuatro grabaciones y siguen siendo dieciseis sonidos -`Tests/instr.py` mide
//  los pares- sin llevar dieciseis grabaciones dentro de la app.
// ============================================================================
namespace Grabados
{
    static constexpr int kRaices = 9;                    // -24 a +24, cada seis
    static constexpr int kCapas  = 2;                    // suave / fuerte
    static constexpr int kZonas  = kRaices * kCapas;
    static_assert (kZonas <= SampleBuffer::kMaxZonas, "no caben las zonas");

    inline constexpr int raizDe (int r) noexcept { return -24 + 6 * r; }

    //  De que tono sale el preset; -1 si se sintetiza como siempre.
    int  tonoDe  (int familia, int preset) noexcept;
    bool grabada (int familia, int preset) noexcept;

    //  Cuantas octavas por ENCIMA de su nota suena el tono: un glockenspiel no
    //  existe en DO1, asi que el suyo va dos arriba, como en una partitura.
    int  octavaDe (int familia, int preset) noexcept;

    //  HILO DE FONDO: abre el ogg, acaba las dieciocho zonas y las devuelve en
    //  el mismo formato que `Sintes::sintetiza`. Nullptr si el recurso no esta,
    //  y entonces quien llama sintetiza: un instrumento peor, nunca un pad mudo.
    SampleBuffer::Ptr compone (int familia, int preset, const Sintes::Preset& receta, Sintes::Gama g);

    //  Y EL ACABADO DE LO QUE SIGUE SIENDO SINTESIS. Un oscilador seco suena a
    //  oscilador: lo que separa un lead de un pitido es lo que va detras. `n`
    //  muestras de una zona recien rendida, con la vuelta en [pre, pre+vuelta) y
    //  `r` nulo en mono. Vuelta 0 es lo que se apaga solo.
    void acaba (int forma, float* l, float* r, int n, int pre, int vuelta, double hz, int semilla);

    //  PARA EL BANCO: el vaiven de esa zona, ya cuadrado con su bucle, y lo que
    //  dura el bucle. Mismo contrato que `Sintes::lfoDeZona`.
    void lfoDeZona (int familia, int preset, int raiz, double* lfoHz, double* bucleSeg);
}
