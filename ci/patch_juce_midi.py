#!/usr/bin/env python3
"""Abrir el AUDIO no pregunta por el MIDI.

`AudioDeviceManager::openLastRequestedMidiDevices` pide las dos listas de
aparatos MIDI en CADA apertura con XML, aunque no haya ninguno que abrir. Aqui
las aperturas van en el hilo `abridor` -ver MainComponent::pideEncargoAudio- y
JUCE solo admite esa pregunta en el de mensajes: en el telefono salian cuatro
«JUCE Assertion failure in juce_MidiDeviceListConnectionBroadcaster.cpp» por
apertura, y debajo una carrera con la pagina MIDI sobre un `std::optional`.

ZATI lleva su MIDI aparte (Source/MidiIo.h) y nunca le pide ninguno al gestor
de audio, asi que con las dos peticiones vacias se vuelve sin preguntar.

Falla en alto si el ancla se movio: sin parchear se ve igual que parcheado.
"""

import sys
from pathlib import Path

SRC = Path (sys.argv[1] if len (sys.argv) > 1
            else "JUCE/modules/juce_audio_devices/audio_io/juce_AudioDeviceManager.cpp")

ANCLA = """    midiDeviceInfosFromXml = desiredInputs;

    const auto inputs = MidiInput::getAvailableDevices();
"""
PARCHE = """    midiDeviceInfosFromXml = desiredInputs;

    // Zati: sin nada que abrir no se pregunta que hay.
    if (desiredInputs.isEmpty() && defaultOutput.identifier.isEmpty() && defaultOutput.name.isEmpty())
        return;

    const auto inputs = MidiInput::getAvailableDevices();
"""


def main() -> int:
    if not SRC.is_file():
        print (f"patch_juce_midi: no esta {SRC}", file=sys.stderr)
        return 1
    texto = SRC.read_text (encoding="utf-8")
    if PARCHE in texto:
        print ("patch_juce_midi: ya estaba")
        return 0
    if texto.count (ANCLA) != 1:
        print (f"patch_juce_midi: el ancla sale {texto.count (ANCLA)} veces y tiene que salir una: JUCE se movio",
               file=sys.stderr)
        return 1
    SRC.write_text (texto.replace (ANCLA, PARCHE, 1), encoding="utf-8")
    print (f"patch_juce_midi: parcheado {SRC}")
    return 0


if __name__ == "__main__":
    raise SystemExit (main())
