#!/usr/bin/env python3
"""LO QUE SE LEE, SE LEE: contraste y cuerpo de letra, medidos en la foto.

`skins.py` mide la TABLA de colores y no lo que se pinta: un alfa puesto en el
pintor, un velo o un pad de color cambian el contraste y la tabla no se entera.
Aqui se abre cada ficha, se fotografia a tres pixeles por punto -lo que da un
telefono- y se mide cada rotulo y cada tapa donde estan.

  1. CONTRASTE AAA (WCAG 1.4.6): 7.0 a 1 en todo texto que se pueda usar; 4.5 en
     el grande (24 px, o 18.7 en negrita). Lo apagado no entra, como en WCAG.
  2. CUERPO: una mayuscula mide 8 px o mas, que son 11 sp de Roboto, el escalon
     mas pequeno de Material.

      python3 Tests/legible.py               # las cuatro carcasas, espanol
      python3 Tests/legible.py 3 mix sec     # una carcasa, dos fichas
      LEGIBLE_FLOJO=1 python3 Tests/legible.py 3 mix   # baja el liston a AA
"""
import os, sys, json, subprocess, tempfile, shutil
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

HERE = os.path.dirname (os.path.abspath (__file__))
APP  = os.path.join (HERE, "..", "build", "Zati_artefacts", "Release", "Zati")
ESC  = 3
MIN  = 4.5 if os.environ.get ("LEGIBLE_FLOJO") else 7.0
MIN_GRANDE, GRANDE = 4.5, 13.5          # alto de mayuscula de 18.7 px en negrita
MIN_CAP = 8.0
GUARDA = os.environ.get ("LEGIBLE_GUARDA")      # carpeta donde dejar las fotos medidas
NOMBRES = ["PAPEL", "GRAFITO", "ACERO", "LACA"]
FICHAS = ["plato", "pads", "pad2", "pad3", "sec", "paso", "song", "songa", "songsel", "piano", "pianosel",
          "mix", "mixc", "xy", "set", "asp", "midi", "gest", "proj", "nuevo", "manual", "canal", "rack",
          "ranura", "preset", "chop", "inst", "vst", "expo", "browse", "tour3", "llena-song", "llena-mix"]

def lum (c):
    f = lambda v: v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
    return 0.2126 * f (c[0] / 255) + 0.7152 * f (c[1] / 255) + 0.0722 * f (c[2] / 255)
def razon (a, b):
    a, b = lum (a), lum (b)
    return (max (a, b) + 0.05) / (min (a, b) + 0.05)

def mide (img, x, y, w, h):
    """(contraste, alto de mayuscula en px) del texto que hay en ese recuadro."""
    caja = img.crop ((max (0, int (x * ESC)), max (0, int (y * ESC)), int ((x + w) * ESC), int ((y + h) * ESC)))
    if caja.width < 4 or caja.height < 4: return None
    crudo = caja.tobytes(); px = list (zip (crudo[0::3], crudo[1::3], crudo[2::3]))
    fondo = Counter ((r >> 3, g >> 3, b >> 3) for r, g, b in px).most_common (1)[0][0]
    cerca = [p for p in px if (p[0] >> 3, p[1] >> 3, p[2] >> 3) == fondo]
    fondo = tuple (sum (c[i] for c in cerca) / len (cerca) for i in range (3))
    rz = {}
    vals = sorted (rz.setdefault (p, razon (p, fondo)) for p in px)
    #  El nucleo del trazo: los cuarenta pixeles de mas contraste, sin la orla del antialias.
    tinta = vals[max (int (len (vals) * 0.985), len (vals) - 40)]
    if tinta < 1.25: return None
    corte = 1 + (tinta - 1) * 0.6
    W = caja.width
    filas = [any (rz[p] >= corte for p in px[r * W:(r + 1) * W]) for r in range (caja.height)]
    mejor = tramo = 0
    for f in filas:
        tramo = tramo + 1 if f else 0
        mejor = max (mejor, tramo)
    return tinta, mejor / ESC

def una (arg):
    ficha, skin = arg
    casa = tempfile.mkdtemp (prefix="zati-leg-")
    try:
        foto = os.path.join (casa, "f.png")
        env = dict (os.environ, HOME=casa, XDG_DATA_HOME=casa, ZATI_AUDIT="1", ZATI_SIZE="412x915", ZATI_LANG="es",
                    ZATI_OPEN=ficha, ZATI_SKIN=str (skin), ZATI_SHOT=foto, ZATI_SHOT_SCALE=str (ESC))
        env.setdefault ("DISPLAY", ":99")
        #  Dos aperturas: la que se fotografia no vuelca sus componentes.
        subprocess.run ([APP], env=env, capture_output=True, timeout=120)
        del env["ZATI_SHOT"]
        #  ...y en otra casa, que en la misma la segunda recupera la sesion que dejo la primera y mide otra pantalla.
        env["HOME"] = env["XDG_DATA_HOME"] = os.path.join (casa, "dos"); os.mkdir (env["HOME"])
        out = subprocess.run ([APP], env=env, capture_output=True, text=True, timeout=120).stdout
        if not os.path.exists (foto): return ficha, skin, None
        img = Image.open (foto).convert ("RGB")
        if GUARDA: shutil.copy (foto, os.path.join (GUARDA, "%s-%d.png" % (ficha, skin)))
    finally:
        shutil.rmtree (casa, ignore_errors=True)
    cosas = []
    for l in out.splitlines():
        if not l.startswith ("{"): continue
        try: d = json.loads (l)
        except ValueError: continue
        if "rotulo" in d or d.get ("text") or d.get ("pad"): cosas.append (d)
    capa = max ((d.get ("capa", 0) for d in cosas), default=0)
    res = []
    for d in cosas:
        if d.get ("capa", 0) != capa or d.get ("scrolled") or d.get ("on", 1) == 0: continue
        x, y, w, h = d["x"], d["y"], d["w"], d["h"]
        if d.get ("pad"):       # el nombre, en su banda, y el numero, arriba
            if d.get ("loaded") and h >= 60:
                for t, tipo, m in ((d["sample"], "pad", mide (img, x + 8, y + h - 25, w - 16, 18)),
                                   ("%s num" % d["sample"], "pad", mide (img, x + 6, y + 9, w * 0.4, 24))):
                    if m: res.append ((t, tipo, *m, (int (x), int (y), int (w), int (h))))
            continue
        t = d.get ("rotulo") or d.get ("text")
        #  Lo que asoma cortado por el borde de lo que se corre, y los titulos de EL PAD, que quedan debajo de su rejilla.
        if ficha == "manual" and y + h > 840 or ficha == "canal" and d.get ("tipo") == "capitulo": continue
        if d.get ("kind") == "button":
            x, y, w, h = x + 5, y + h * 0.125 + 3, w - 10, h * 0.75 - 7       # la capa, sin su filo
        m = mide (img, x, y, w, h)
        if m: res.append ((t, d.get ("tipo") or d.get ("kind"), *m, (int (d["x"]), int (d["y"]), int (d["w"]), int (d["h"]))))
    return ficha, skin, res

def faltas (t, c, cap):
    if c < (MIN_GRANDE if cap >= GRANDE else MIN): yield "CONTRASTE", c
    if cap < MIN_CAP and any (ch.isupper() or ch.isdigit() for ch in t): yield "CUERPO", cap

def main():
    args = sys.argv[1:]
    skins = [int (a) for a in args if a.isdigit()] or [0, 1, 2, 3]
    fichas = [a for a in args if not a.isdigit()] or FICHAS
    malos, vacias, n = {}, [], 0
    with ThreadPoolExecutor (4) as ex:
        for ficha, skin, res in ex.map (una, [(f, s) for s in skins for f in fichas]):
            if res is None: vacias.append ((ficha, skin)); continue
            for t, tipo, c, cap, donde in res:
                n += 1
                for regla, v in faltas (t, c, cap):
                    malos.setdefault ((regla, skin, tipo, t[:34]), []).append ((v, ficha, donde))
    for (regla, skin, tipo, t), v in sorted (malos.items(), key=lambda kv: (kv[0][0], kv[0][1], min (kv[1])[0])):
        peor = min (v)
        print ("%-9s %-7s %-10s %5.2f  x%-3d %-36s %s %s" % (regla, NOMBRES[skin], tipo, peor[0], len (v), t, peor[1], peor[2]))
    for f, s in vacias: print ("SIN FOTO ", NOMBRES[s], f)
    c = Counter (k[0] for k in malos)
    print ("\nlegible: %d textos medidos en %d fichas y %d carcasas" % (n, len (fichas), len (skins)))
    if n < 5 * len (fichas) * len (skins): vacias.append (("se miden muy pocos textos", skins[0]))
    if malos or vacias:
        print ("FALLA:", ", ".join ("%s %d" % kv for kv in c.items()), "sin foto %d" % len (vacias) if vacias else "")
        return 1
    print ("todo texto usable pasa AAA (%.1f a 1) y mide %.0f px de mayuscula o mas" % (MIN, MIN_CAP))
    return 0

if __name__ == "__main__":
    sys.exit (main())
