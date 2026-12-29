#pragma once

#include <JuceHeader.h>

// ============================================================================
//  SystemInsets - cuanto de la ventana esta pintando el sistema encima.
//
//  La ventana de JUCE es la pantalla entera en CUALQUIER Android -y desde el 15
//  el sistema ya no deja otra cosa-: la barra de estado y la de navegacion se
//  pintan sobre ella. Nadie avisa. La cara sube debajo del reloj y la linea de
//  estado acaba debajo de la pildora de gestos.
//
//  Se le pregunta a la ventana desde la API 30 y a JUCE en las anteriores.
//
//  Fuera de Android devuelve cero, para que quien llama no tenga ramas por
//  plataforma.
// ============================================================================
namespace SystemInsets
{
    //  In logical (JUCE) units, not physical pixels.
    juce::BorderSize<int> get();
}
