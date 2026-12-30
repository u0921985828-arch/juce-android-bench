#!/usr/bin/env python3
"""QUE ES CADA SONIDO DE FABRICA, contra lo que su receta DICE que es.

La tabla de `Source/Fabrica.h` declara de cada uno la nota a la que esta
afinado y lo que dura como mucho. Aqui se mide el sonido ya hecho -el WAV que la
app escribe en su sesion la primera vez que abre, la MISMA fuente que kits.py- y
se compara:

  - LA NOTA. Un bajo que la fila dice La 1 y da 57 Hz desafina con todo lo demas
    del proyecto, y eso no se ve en ninguna otra medida: suena, dura y pesa lo
    que tiene que pesar. Se busca el pico mas alto a menos de un semitono de lo
    declarado y se afina por parabola; un pico a mas de quince cents, o tan
    flojo que no manda, es un fallo.
  - LA COLA. Un golpe cortado a mitad se oye como un fallo del aparato. Lo que
    no acaba arriba a proposito -una subida, un plato al reves- tiene que llegar
    al final por debajo de -40 dB de su maximo.
  - QUE NO SE PIERDA EN MONO. El altavoz de un telefono suma los dos canales: lo
    que esta fuera de fase desaparece justo ahi.

      python3 Tests/analiza.py [parte del nombre ...]
"""
import glob, math, os, re, shutil, subprocess, sys, tempfile, wave

sys.path.insert (0, os.path.dirname (os.path.abspath (__file__)))
from kits import PANTALLA, display_alive, fft   # la MISMA pantalla y la MISMA FFT, no otra a mano

ROOT = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
APP  = os.path.join (ROOT, "build", "Zati_artefacts", "Release", "Zati")
SR   = 48000.0

ACABAN_ARRIBA  = ("RISER", "SWELL")
MAX_CENTS      = 15.0
MIN_NOTA_DB    = -18.0    # la nota declarada contra lo mas fuerte del espectro
MAX_COLA_DB    = -40.0
MAX_PERDIDA_DB = -2.0     # al sumar los dos canales


def tabla():
    """slot -> (nombre, hz, segundos). Tienen que salir las ciento noventa y dos, en su orden."""
    txt = open (os.path.join (ROOT, "Source", "Fabrica.h"), encoding="utf8").read()
    txt = txt[txt.index ("kSonidos[kCuantos]"):]
    return [(n, float (h), float (s)) for n, h, s in re.findall (r'\{ "([^"]+)",\s*([\d.]+)f,\s*([\d.]+)f \}', txt)]


def lee (ruta):
    w = wave.open (ruta, "rb")
    n, sw, ch = w.getnframes(), w.getsampwidth(), w.getnchannels()
    raw = w.readframes (n); w.close()
    v = [int.from_bytes (raw[i:i + sw], "little", signed=True) / float (1 << (8 * sw - 1)) for i in range (0, len (raw), sw)]
    return [v[c::ch] for c in range (ch)]


def fabrica():
    casa = tempfile.mkdtemp (prefix="zati-anal-")
    env = dict (os.environ, HOME=casa, ZATI_AUDIT="1", ZATI_SIZE="412x915", DISPLAY=PANTALLA)
    subprocess.run ([APP], env=env, capture_output=True, timeout=300)
    fich = sorted (glob.glob (os.path.join (casa, "Music", "ZATI", ".sesion", "samples", "*.wav")))
    out = [lee (f) for f in fich]
    if len (out) != 64: return out
    #  Y detras los ocho kits por estilos, que no se cargan solos: ver kits.py.
    subprocess.run ([APP], env=dict (env, ZATI_KITS=os.path.join (casa, "estilos")), capture_output=True, timeout=300)
    out += [lee (f) for f in sorted (glob.glob (os.path.join (casa, "estilos", "kit*.wav")))]
    shutil.rmtree (casa, ignore_errors=True)
    return out


def rms (x): return math.sqrt (sum (v * v for v in x) / max (1, len (x)))


def nota (x, hz):
    """(cents de desvio, dB contra lo mas fuerte). El ataque, 60 ms, no cuenta: ahi la nota todavia baja."""
    N = 65536
    y = x[int (0.060 * SR):][:N]
    m = len (y)
    y = [v * (0.5 - 0.5 * math.cos (2.0 * math.pi * i / max (1, m - 1))) for i, v in enumerate (y)] + [0.0] * (N - m)
    im = [0.0] * N
    fft (y, im)
    P = [y[k] * y[k] + im[k] * im[k] + 1e-30 for k in range (N // 2)]
    a, b = int (hz * 0.944 * N / SR), int (math.ceil (hz * 1.059 * N / SR))
    k = max (range (a, b + 1), key=lambda i: P[i])
    p, q, r = (10.0 * math.log10 (P[k + d]) for d in (-1, 0, 1))
    f = (k + (0.5 * (p - r) / (p - 2 * q + r) if p - 2 * q + r else 0.0)) * SR / N
    return 1200.0 * math.log2 (f / hz), q - 10.0 * math.log10 (max (P))


def main():
    if not os.path.exists (APP): sys.exit ("no hay binario")
    if not display_alive(): sys.exit ("la pantalla virtual no responde")
    t = tabla()
    if len (t) != 192: sys.exit ("la tabla de Fabrica.h da %d filas y son 192" % len (t))
    filtro = [a.lower() for a in sys.argv[1:]]
    son = fabrica()
    fallos = []
    print ("%-9s %8s %7s %7s   %6s %6s   %6s %6s" % ("sonido", "nota", "cents", "nivel", "dura", "cola", "canales", "mono"))
    for slot, (nombre, hz, seg) in enumerate (t):
        if filtro and not any (f in nombre.lower() for f in filtro): continue
        if slot >= len (son): fallos.append ("%s: la app no lo entrega" % nombre); continue
        c = son[slot]; x = c[0]
        m = [0.5 * (a + b) for a, b in zip (*c)] if len (c) == 2 else x
        dura = len (x) / SR
        win = 480
        env = [rms (m[i:i + win]) for i in range (0, len (m) - win + 1, win)]
        cola = 20.0 * math.log10 ((env[-1] + 1e-9) / (max (env) + 1e-9))
        pierde = 10.0 * math.log10 ((rms (m) ** 2 + 1e-18) / ((rms (c[0]) ** 2 + rms (c[-1]) ** 2) / 2 + 1e-18))
        ce, ni = nota (m, hz) if hz > 0 else (0.0, 0.0)
        print ("%-9s %8.1f %7.1f %7.1f   %6.2f %6.1f   %7d %6.2f" % (nombre, hz, ce, ni, dura, cola, len (c), pierde))
        if hz > 0 and abs (ce) > MAX_CENTS: fallos.append ("%s: la fila dice %.1f Hz y suena a %+.0f cents" % (nombre, hz, ce))
        if hz > 0 and ni < MIN_NOTA_DB: fallos.append ("%s: su nota va %.0f dB por debajo de lo que manda" % (nombre, -ni))
        if dura > seg + 0.01: fallos.append ("%s: dura %.2f s y su fila dice %.2f" % (nombre, dura, seg))
        if nombre not in ACABAN_ARRIBA and cola > MAX_COLA_DB: fallos.append ("%s: se corta a %.0f dB" % (nombre, cola))
        if pierde < MAX_PERDIDA_DB: fallos.append ("%s: pierde %.1f dB al sumarse en mono" % (nombre, -pierde))
    for f in fallos: print ("FALLA  " + f)
    print ("VEREDICTO: %s" % ("OK" if not fallos else "%d FALLA" % len (fallos)))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit (main())
