#pragma once

#include <JuceHeader.h>

//  LO QUE EL SISTEMA YA DECIDIO POR LA PERSONA, leido en vez de supuesto
//  (accesibilidad #28, #29 y #31): cuanto dura una pulsacion larga, si quiere
//  animaciones y donde vive el gesto de atras. Fuera de Android contesta lo de
//  siempre, y `ZATI_SISTEMA` lo convierte en ENTRADA para el banco, como
//  `ZATI_INSETS` con los margenes: «pulsacion=900;animacion=0;gestos=0,30,0,30;texto=1.3».
namespace Sistema
{
    //  ViewConfiguration.getLongPressTimeout(), acotado a 200..1500 ms.
    int pulsacionLargaMs (int siNoContesta);

    //  Settings.Global ANIMATOR_DURATION_SCALE: 0 es «quitar animaciones».
    float escalaAnimaciones();

    //  Configuration.fontScale, el «tamano de fuente» del sistema (accesibilidad#26).
    float escalaTexto();

    //  WindowInsets.Type.systemGestures(), en unidades logicas (arriba, izquierda, abajo, derecha).
    juce::BorderSize<int> gestos();

    //  ATRAS sin nada que cerrar: la tarea va al fondo y el proceso sigue vivo.
    //  JUCE, si no se le contesta, llama a finish() y con el se va la app entera:
    //  cada vuelta era un arranque en frio (android#4). true = hecho.
    bool alFondo();

    //  La ficha de la app en los Ajustes del telefono: con un permiso denegado
    //  para siempre es el unico sitio donde se puede devolver (android#16).
    bool abreFichaApp();

    //  Los iconos de las barras del sistema, oscuros sobre una carcasa clara (android#7).
    void barrasClaras (bool carcasaClara);

    //  View.setSystemGestureExclusionRects, en unidades logicas; el banco lee lo ultimo pedido.
    void excluyeGestos (const juce::Array<juce::Rectangle<int>>& zonas);
    juce::Array<juce::Rectangle<int>> ultimaExclusion();
}
