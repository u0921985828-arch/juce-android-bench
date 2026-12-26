#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# ============================================================================
#  LO QUE SALE DEL TELEFONO.
#
#  La exportacion es la unica funcion de esta app cuyo resultado sale del
#  aparato, y era la unica sin banco que la corriera: los numeros existian
#  -la app los imprime con ZATI_EXPORT=1- y no los miraba nadie, asi que una
#  regresion no fallaba, se publicaba.
#
#  Se comprueban las tres salidas y el destino:
#
#    master   un WAV con lo que suena
#    pistas   un WAV por pad con muestra, mas el master
#    ogg      lo mismo comprimido, que es OTRO escritor y otro fichero
#    destino  la carpeta elegida se guarda, vuelve, y una que no acepta
#             escritura se rechaza SIN perder la anterior
#
#  El OGG se juzga por la RELACION con el WAV y no por un tamano absoluto: el
#  tamano depende de la calidad y del contenido, y clavarlo aqui seria un banco
#  que hay que actualizar cada vez que se toca el encoder. Lo que no puede pasar
#  es que "comprimido" pese lo mismo que sin comprimir - eso es la tapa
#  cambiando un rotulo y nada mas.
#
#      python3 Tests/export.py
# ============================================================================
import re, json, os, subprocess, sys, tempfile, shutil

#  LA PANTALLA QUE SE COMPRUEBA ES LA QUE SE USA: `PANTALLA` vive en
#  `kits.py`, al lado de `display_alive`, y quien arranca la app la escribe
#  en su entorno. Sin esta linea la comprobacion dice que si contra :99 y el
#  arranque se va sin ventana — el veredicto entero en rojo con la app
#  perfecta, que es lo que ya costo una tarde en `cpu.py` y otra en `instr.py`.
from kits import PANTALLA                                          # noqa: E402

ROOT = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
BIN  = os.path.join (ROOT, "build", "Zati_artefacts", "Release", "Zati")

#  LOS METADATOS SE LEEN DEL FICHERO, no del que dice haberlos escrito.
#
#  El diccionario iba vacio y el rebote salia sin titulo ni artista. Al ponerlo
#  hay dos formas de equivocarse que un `assert` sobre el codigo no ve: las
#  claves NO son las mismas en los dos formatos -el WAV usa un trozo INFO y el
#  OGG comentarios Vorbis- y JUCE ignora EN SILENCIO la clave que no reconoce.
#  O sea que escribir el juego del WAV en el OGG compila, corre, no se queja y
#  deja el fichero mudo. Por eso esto abre los bytes.
def infoWav (ruta):
    """El trozo LIST INFO de un RIFF: {'INAM': 'titulo', 'IART': ...}."""
    d = {}
    b = open (ruta, "rb").read (1 << 20)
    if b[:4] != b"RIFF": return d
    i = 12
    while i + 8 <= len (b):
        cid, n = b[i:i+4], int.from_bytes (b[i+4:i+8], "little")
        cuerpo = b[i+8 : i+8+n]
        if cid == b"LIST" and cuerpo[:4] == b"INFO":
            j = 4
            while j + 8 <= len (cuerpo):
                k, m = cuerpo[j:j+4], int.from_bytes (cuerpo[j+4:j+8], "little")
                d[k.decode ("ascii", "replace")] = cuerpo[j+8 : j+8+m].split (b"\0")[0].decode ("utf8", "replace")
                j += 8 + m + (m & 1)
        i += 8 + n + (n & 1)
    return d


def infoOgg (ruta):
    """Los comentarios Vorbis, que van en texto plano dentro de la cabecera."""
    b = open (ruta, "rb").read (1 << 16)
    d = {}
    for clave in (b"TITLE=", b"ARTIST=", b"ALBUM=", b"ENCODER=", b"TRACKNUMBER="):
        k = b.find (clave)
        if k < 0: continue
        v, i = b"", k + len (clave)
        while i < len (b) and 32 <= b[i] < 127 or (i < len (b) and b[i] > 127):
            v += b[i:i+1]; i += 1
        d[clave[:-1].decode()] = v.decode ("utf8", "replace")
    return d


picoReal = {}      # fichero -> pico REAL en dBTP segun ffmpeg (BS.1770)


def lufsFfmpeg (ruta):
    """La sonoridad integrada medida por OTRO: el filtro ebur128 de ffmpeg, el
    mismo con el que los jueces de la feria midieron los WAV."""
    try:
        p = subprocess.run (["ffmpeg", "-hide_banner", "-nostats", "-i", ruta,
                             "-af", "ebur128=peak=true", "-f", "null", "-"],
                            capture_output=True, timeout=120)
    except (OSError, subprocess.TimeoutExpired):
        return None
    t = p.stderr.decode ("utf8", "replace")
    k = t.rfind ("Integrated loudness:")
    if k < 0: return None
    pr = re.search (r"True peak:\s*Peak:\s*(-?[0-9.]+)\s*dBFS", t[k:])
    picoReal[os.path.basename (os.path.dirname (ruta)) + "/" + os.path.basename (ruta)] = \
        float (pr.group (1)) if pr else None
    m = re.search (r"I:\s*(-?[0-9.]+|-inf)\s*LUFS", t[k:])
    return None if m is None or m.group (1) == "-inf" else float (m.group (1))


def corre():
    casa = tempfile.mkdtemp (prefix="zati-export-")
    env = dict (os.environ, ZATI_AUDIT="1", ZATI_EXPORT="1",
                DISPLAY=PANTALLA,
                HOME=casa, XDG_DATA_HOME=casa)
    try:
        out = subprocess.run ([BIN], env=env, capture_output=True,
                              timeout=900).stdout.decode ("utf8", "replace")
    except subprocess.TimeoutExpired:
        shutil.rmtree (casa, ignore_errors=True)
        return None, {}
    #  Y SE LEEN ANTES DE BORRAR LA CASA. La version anterior tenia el rmtree en
    #  un `finally`, asi que los ficheros ya no existian cuando alguien quisiera
    #  mirarlos - por eso esta prueba solo sabia contar bytes.
    marcas = {}
    for raiz, _, ficheros in os.walk (casa):
        for f in sorted (ficheros):
            r = os.path.join (raiz, f)
            if   f.endswith (".wav"):
                marcas.setdefault ("wav", []).append ((f, infoWav (r)))
                marcas.setdefault ("lufs", {})[os.path.basename (raiz) + "/" + f] = lufsFfmpeg (r)
            elif f.endswith (".ogg"): marcas.setdefault ("ogg", []).append ((f, infoOgg (r)))
    shutil.rmtree (casa, ignore_errors=True)

    filas = {}
    for l in out.splitlines():
        l = l.strip()
        if not (l.startswith ("{") and l.endswith ("}")): continue
        try: d = json.loads (l)
        except Exception: continue
        if "export" in d: filas[d["export"]] = d
    return filas, marcas

#  EL REBOTE EN VIVO va en OTRA corrida: `ZATI_VIVO` y `ZATI_EXPORT` son
#  excluyentes en `Main.cpp` -una cadena if/else- y ademas este bombea audio en
#  tiempo casi real, asi que meterlo en la de arriba le sumaria su medio minuto
#  a una prueba que ya tarda.
def corre_vivo():
    casa = tempfile.mkdtemp (prefix="zati-vivo-")
    env = dict (os.environ, ZATI_AUDIT="1", ZATI_VIVO="1",
                DISPLAY=PANTALLA,
                HOME=casa, XDG_DATA_HOME=casa)
    try:
        out = subprocess.run ([BIN], env=env, capture_output=True,
                              timeout=600).stdout.decode ("utf8", "replace")
    except subprocess.TimeoutExpired:
        out = ""
    shutil.rmtree (casa, ignore_errors=True)
    return out


def corre_cierre():
    """Arranca EN VIVO, deja cola en el anillo y cierra la app sin PARAR. Devuelve
    el codigo de salida y lo que quedo en el fichero."""
    casa = tempfile.mkdtemp (prefix="zati-vivo-cierre-")
    env = dict (os.environ, ZATI_AUDIT="1", ZATI_VIVO="cierre",
                DISPLAY=PANTALLA, HOME=casa, XDG_DATA_HOME=casa)
    try:
        try:
            r = subprocess.run ([BIN], env=env, capture_output=True, timeout=300)
        except subprocess.TimeoutExpired:
            return None, None
        ruta, vivo = None, None
        for l in r.stdout.decode ("utf8", "replace").splitlines():
            l = l.strip()
            if l.startswith ("{") and '"vivo_cierre"' in l:
                try: ruta = json.loads (l).get ("ruta")
                except Exception: pass
            if l.startswith ("{") and '"vivo_al_cerrar"' in l:
                try: vivo = json.loads (l).get ("vivo_al_cerrar")
                except Exception: pass
        if not ruta or not os.path.exists (ruta):
            return r.returncode, None
        datos = open (ruta, "rb").read()
        cerrado = (len (datos) >= 12 and datos[:4] == b"RIFF"
                   and int.from_bytes (datos[4:8], "little") == len (datos) - 8)
        return r.returncode, {"bytes": len (datos), "cerrado": cerrado, "vivo": vivo}
    finally:
        shutil.rmtree (casa, ignore_errors=True)


def vivo (out):
    for l in out.splitlines():
        l = l.strip()
        if not (l.startswith ("{") and l.endswith ("}")): continue
        try: d = json.loads (l)
        except Exception: continue
        if d.get ("vivo"): return d
    return None


def main():
    if not os.path.exists (BIN):
        sys.exit ("no hay binario: compila primero (cmake --build build)")

    filas, marcas = corre()
    if filas is None:
        sys.exit ("la app no contesto")

    malas = []
    def juzga (nombre, cond, texto):
        print ("%-10s %s   %s" % (nombre, texto, "correcto" if cond else "MAL"))
        if not cond: malas.append (nombre)

    m = filas.get ("master", {})
    juzga ("master", m.get ("ok") == 1 and m.get ("ficheros") == 1 and m.get ("bytes", 0) > 100000,
           "%s fichero, %s bytes" % (m.get ("ficheros", "?"), m.get ("bytes", "?")))

    p = filas.get ("pistas", {})
    #  Un WAV por pad con muestra, al menos. Contar solo "muchos ficheros"
    #  dejaria pasar un rebote que escribe cuarenta veces el mismo pad, pero
    #  eso lo cazan los bytes: cuarenta copias del mismo pad pesan lo mismo que
    #  cuarenta pads distintos, asi que aqui se comprueba la CUENTA y el peso
    #  total lo comprueba el de master.
    #  Y LAS MUDAS CUENTAN: desde la feria (J2, 52 ficheros de silencio) una
    #  pista que no pasa de -100 dBFS no se queda en la carpeta, asi que cada
    #  pad con muestra es un fichero O una muda declarada en el parte.
    juzga ("pistas", p.get ("ok") == 1
                     and p.get ("ficheros", 0) + p.get ("mudas", 0) >= p.get ("pads", 0)
                     and p.get ("mudas", 0) > 0,
           "%s ficheros y %s mudas para %s pads con muestra"
             % (p.get ("ficheros", "?"), p.get ("mudas", "?"), p.get ("pads", "?")))

    #  LA COLA NO TRAE EL GOLPE DEL COMPAS SIGUIENTE (producto#3).
    juzga ("cola", p.get ("golpe_cola_db", 99) < 3,
           "pad 0: %+.1f dB tras la raya contra antes" % p.get ("golpe_cola_db", 99))

    #  LO QUE DICE LA FICHA ES LO QUE TRAE EL FICHERO (feria, J1 J2 J5: decia
    #  10,7 s y entregaba 13,7, con un clic de -23 dBFS en los ultimos 5 ms y
    #  el pico real en 0,0 dBTP).
    juzga ("duracion", abs (m.get ("segundos", 0) - m.get ("anunciado", -1)) < 0.01,
           "%.3f s en el fichero, %.3f s anunciados" % (m.get ("segundos", 0), m.get ("anunciado", 0)))
    f = filas.get ("fuerte", {})
    #  EL PICO QUE SE JUZGA ES EL REAL, y lo mide otro: entre dos muestras a
    #  -1 dBFS la onda puede pasar de cero, y es lo que distorsiona al pasar a
    #  AAC (auditoria 2026-10, audio-dsp#14).
    tp = picoReal.get (f.get ("fichero", ""))
    juzga ("techo", tp is not None and -1.6 < tp <= -0.9 and "bajado" in f.get ("parte", ""),
           "a tope: pico real %s dBTP, de muestra %.2f dBFS (techo -1), parte \"%s\""
             % (tp, f.get ("pico_db", 0), f.get ("parte", "")))
    #  LA SONORIDAD QUE DICE EL PARTE ES LA DEL FICHERO (feria, J2: «no hay
    #  LUFS»). La app la calcula al escribir y ffmpeg la mide despues sobre el
    #  WAV: si no coinciden en medio LU, el numero del parte es decorado.
    for nom, fila in (("lufs", m), ("lufs-tope", f)):
        suyo = (marcas.get ("lufs", {}) or {}).get (fila.get ("fichero", ""))
        app  = fila.get ("lufs", -200)
        juzga (nom, suyo is not None and app > -100 and abs (app - suyo) <= 0.5
                    and "LUFS" in fila.get ("parte", ""),
               "la app dice %.1f LUFS, ffmpeg mide %s en %s"
                 % (app, "?" if suyo is None else "%.1f" % suyo, fila.get ("fichero", "?")))
    juzga ("final", m.get ("final_db", 0) < -60,
           "ultimos 5 ms a %.1f dBFS" % m.get ("final_db", 0))

    o = filas.get ("ogg", {})
    razon = (m.get ("bytes", 1) / max (1, o.get ("bytes", 1))) if o else 0
    juzga ("ogg", o.get ("ok") == 1 and o.get ("ficheros") == 1 and razon >= 4.0,
           "%s bytes, %.0f veces mas pequeno que el WAV" % (o.get ("bytes", "?"), razon))

    #  LOS METADATOS, LEIDOS DEL FICHERO.
    #
    #  El master pesa 130 bytes mas que antes de esto, y ese numero es una
    #  PISTA y no una prueba: 130 bytes de relleno tambien pesan 130. Lo que
    #  vale es que las etiquetas esten dentro y digan lo que tienen que decir.
    #
    #  Se juzgan los DOS formatos por separado a proposito. Las claves no son
    #  las mismas -el WAV usa un trozo INFO con INAM/IPRD/ISFT y el OGG
    #  comentarios Vorbis con TITLE/ALBUM/ENCODER- y JUCE ignora en silencio la
    #  clave que no reconoce, asi que escribir el juego del WAV en el OGG
    #  compila, corre, no se queja y deja el fichero mudo. Un solo formato
    #  comprobado habria dejado pasar exactamente ese fallo.
    wavs = marcas.get ("wav", [])
    oggs = marcas.get ("ogg", [])

    #  El master es el WAV sin numero de pista; una pista lo lleva. Se busca uno
    #  de cada, que es lo que separa "escribe metadatos" de "escribe los mismos
    #  metadatos dieciseis veces".
    #  IPRT y no ITRK, que fue el primer intento y sacaba "meta pista MAL" con
    #  el codigo bien: JUCE llama a la clave riffInfoTrackNo y el codigo de
    #  cuatro letras que escribe es IPRT. Primero se duda de la prueba.
    maestro = next ((d for f, d in wavs if d and "IPRT" not in d), None)
    pista   = next ((d for f, d in wavs if d and "IPRT" in d), None)

    juzga ("meta wav",
           bool (maestro) and maestro.get ("INAM", "") != ""
             and maestro.get ("ISFT", "") == "ZATI Sampler",
           "titulo \"%s\"  album \"%s\"  software \"%s\""
             % (maestro.get ("INAM", "-") if maestro else "-",
                maestro.get ("IPRD", "-") if maestro else "-",
                maestro.get ("ISFT", "-") if maestro else "-"))

    #  Y el titulo de una pista es el nombre del PAD, no el del fichero: el
    #  fichero va saneado -sin espacios ni acentos, porque es una ruta- y el
    #  metadato no tiene esa limitacion. Si los dos coincidieran siempre, seria
    #  que el titulo se saco del nombre del fichero.
    juzga ("meta pista",
           bool (pista) and pista.get ("INAM", "") != "" and pista.get ("IPRT", "") != "",
           "titulo \"%s\"  pista %s de %d WAV"
             % (pista.get ("INAM", "-") if pista else "-",
                pista.get ("IPRT", "-") if pista else "-", len (wavs)))

    ogg1 = next ((d for f, d in oggs if d), None)
    juzga ("meta ogg",
           bool (ogg1) and ogg1.get ("TITLE", "") != "" and ogg1.get ("ENCODER", "") == "ZATI Sampler",
           "titulo \"%s\"  album \"%s\"  encoder \"%s\""
             % (ogg1.get ("TITLE", "-") if ogg1 else "-",
                ogg1.get ("ALBUM", "-") if ogg1 else "-",
                ogg1.get ("ENCODER", "-") if ogg1 else "-"))

    d = filas.get ("destino", {})
    juzga ("destino",
           d.get ("acepta") == 1 and d.get ("vuelve") == 1 and d.get ("rechaza") == 1
             and d.get ("aguanta") == 1 and d.get ("limpia") == 1,
           "acepta %s vuelve %s rechaza %s aguanta %s limpia %s"
             % (d.get ("acepta", "?"), d.get ("vuelve", "?"), d.get ("rechaza", "?"),
                d.get ("aguanta", "?"), d.get ("limpia", "?")))

    #  EL REBOTE EN VIVO, que es el tercer modo y el que no existia.
    #
    #  Se pidio «opcion de exportar en Live, con un count in para no perder el
    #  tiempo»: MASTER y PISTAS son los dos OFFLINE -un motor clonado, tres
    #  minutos de musica en un par de segundos- y REMUESTREAR es un rebote en
    #  vivo pero a un PAD, no a un fichero.
    #
    #  CON TRES CIFRAS, y la del medio es la que hace falta:
    #    - sale un fichero y pesa lo suyo;
    #    - durante la CUENTA ATRAS no se escribe ni una muestra, o sea que el
    #      clic no acaba dentro del fichero que mandas — que es la clase de
    #      cosa que solo se descubre escuchando lo que ya has mandado;
    #    - y con cuenta y sin cuenta sale el MISMO fichero, que es lo unico que
    #      separa «la cuenta no se escribe» de «con cuenta se escribe menos».
    v = vivo (corre_vivo())
    if v is None:
        malas.append ("vivo")
        print ("%-14s %s" % ("vivo", "la app no publico la linea"))
    else:
        #  Un cuarto de segundo a 48 kHz, 24 bits y dos canales son 72 KB: por
        #  debajo de eso no hay cancion, hay una cabecera. No se compara contra
        #  un numero exacto porque lo que se escribe depende de cuantos bloques
        #  bombee el banco, o sea del reloj — y esta casa ya tiene escrito que
        #  una medida que depende de la maquina no es un veredicto.
        pesa  = v["bytes"] > 72000
        limpio = v["tras_cuenta"] == 0
        igual = v["bytes_cuenta"] > 72000 and abs (v["bytes_cuenta"] - v["bytes"]) < v["bytes"] // 10
        juzga ("vivo",
               pesa and limpio and igual,
               "%s %d bytes   con cuenta %d   escrito durante la cuenta %d   tiradas %d"
                 % (v["nombre"], v["bytes"], v["bytes_cuenta"], v["tras_cuenta"], v["tiradas"]))

    #  Y CERRAR LA APP CON EL REBOTE GRABANDO (auditoria 2026-10,
    #  estabilidad#1): el destructor no paraba el hilo, el motor moria antes y
    #  el hilo leia su anillo liberado. Tres cifras: el hilo ya no existe
    #  cuando el motor va a morir -la condicion del fallo, que la lectura
    #  liberada solo salta si queda cola en el anillo-, la app sale con 0, y
    #  el WAV queda cerrado -el tamano que dice su cabecera RIFF es el del
    #  fichero- con lo que se grabo dentro.
    rc, c = corre_cierre()
    juzga ("vivo-cierre", rc == 0 and c is not None and c["cerrado"] and c["bytes"] > 1000
                          and c["vivo"] == 0,
           "sale con %s   %s" % (rc, "sin fichero" if c is None else
                                   "%d bytes, cabecera %s, hilo vivo al morir el motor %s"
                                   % (c["bytes"], "cerrada" if c["cerrado"] else "ABIERTA", c["vivo"])))

    print()
    if malas:
        print ("FALLA:", ", ".join (malas));  return 1
    print ("lo que sale del telefono sale entero, y ahora tambien mientras suena")
    return 0

if __name__ == "__main__":
    sys.exit (main())
