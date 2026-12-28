#!/usr/bin/env python3
"""ZATI — el banco de las carcasas.

Las cuatro reglas de expo.py miden GEOMETRIA y la quinta mide TRADUCCION.
Ninguna mira si dos superficies se distinguen la una de la otra, y por eso
sobrevivio esto: en LACA, una tapa apagada tenia 1.10 a 1 de contraste contra
la tarjeta sobre la que se apoya - por debajo de lo que el ojo separa como dos
superficies - y una ficha entera se leia como un plano liso con manchas ambar
encima. La captura de pantalla lo enseñaba y nadie lo veia, porque en una
captura eso parece un estilo.

Peor todavia: el bloque de profundidad bajo cada tapa y su borde se dibujaban
con ZatiColours::ink, que es la TINTA de la carcasa - y en un chasis oscuro la
tinta es CLARA. En GRAFITO y en LACA la "sombra" era un halo crema al 42% con
3.42 de contraste contra la tarjeta, o sea, lo que mas destacaba de un boton
apagado era su sombra. Un boton encendido no podia competir con eso.

Se mide sobre la TABLA, no sobre una captura: los colores son la fuente, y un
umbral que se comprueba en cuatro carcasas x cinco pares es una linea de
salida en vez de una tarde mirando pantallazos.
"""
import re, sys, os, math

HERE = os.path.dirname (os.path.abspath (__file__))
LNF  = os.path.join (HERE, "..", "Source", "ZatiLookAndFeel.h")

FIELDS = ['top','mid','bot','panel','panelHi','panelLo','key','keyLit','screw',
          'plate','plateEdge','ink','inkDim','inkLight','white','padTop','padBg2',
          'padBorder','lcd','lcdFg','lcdDim','accent','accentBright','accentDim']
SKINS = ['PAPEL', 'GRAFITO', 'ACERO', 'LACA']

#  El alfa con el que ZatiLookAndFeel dibuja el bloque de profundidad y la
#  ranura de una tapa apagada. Si cambia alli, cambia aqui: la prueba mide lo
#  que la app dibuja, no lo que a la prueba le gustaria que dibujase.
SHADOW_ALPHA = 0.42

#  Umbrales. No son WCAG - una tapa no es texto - sino lo que hizo falta para
#  que las cuatro carcasas se leyeran igual de bien, con LACA como el caso que
#  los fijo.
MIN_STATE   = 3.00   # apagado contra encendido
MIN_STEP    = 1.30   # el escalon entre la cara de la tapa y su propia sombra
MIN_TEXT    = 4.50   # AA: la tinta sobre la tapa que la lleva
#  EN dE, NO EN RATIO DE LUMINANCIA.
#
#  El primer intento midio "paso puesto contra celda vacia" con el mismo ratio
#  WCAG que todo lo demas y dio 1.03 en PAPEL: suspenso. Era la PRUEBA la que
#  estaba mal. Un fragmento amarillo sobre un hueco crema tiene casi la misma
#  luminancia y el ojo los separa sin esfuerzo, porque lo que los separa es el
#  croma - y un ratio de luminancia no mide croma. Un contraste de TEXTO si se
#  mide asi (leer es detectar bordes de luminancia); dos superficies de color,
#  no. dE mira las tres dimensiones.
MIN_CELL    = 25.0   # dE: un paso puesto contra el hueco de una celda vacia
MIN_WELL    = 6.0    # dE: el hueco contra la tarjeta en la que esta
#  Texto de verdad, no tapas: aqui si manda WCAG. 4.5 para lo que hay que leer
#  seguido - la pantalla - y para el rotulo de seccion, que NO entra en la
#  excepcion de texto grande por mucho que vaya en mayusculas.
#
#  ESTE NUMERO VALIA 3.00 SOBRE UNA PREMISA QUE NADIE HABIA MEDIDO. El
#  comentario decia «van en mayusculas grandes y espaciadas y entran en la
#  excepcion de texto grande», y la excepcion de WCAG 1.4.3 no la concede una
#  descripcion: la concede un TAMANO -18.66 px en negrita o 24 en redonda-.
#  Medido con el volcado, el rotulo de seccion de esta app se pinta a 12.0 px
#  en cuatro sitios y a 13.0 en dos: la mitad del umbral. La excepcion no
#  aplicaba y el liston llevaba tandas siendo un punto y medio mas blando de
#  lo que le toca. Es la misma figura que el `androidPluginVersion` de
#  `Tests/fuentes.py`: un numero citado como si mandara.
#
#  Y AHORA EL TAMANO SE LEE DE UNA CORRIDA -ver `tam_seccion`- en vez de
#  suponerse aqui: el dia que el rotulo de seccion suba de verdad por encima
#  de los 24 px, la excepcion se concede sola y con su medida detras.
MIN_LCD     = 4.50   # la tinta de la pantalla sobre el cristal
#  WCAG 1.4.3: «texto grande» es 18.66 px en negrita o 24 px en redonda. El
#  rotulo de seccion no es negrita -`labelFont` no lo es-, asi que el umbral
#  que le toca es el de redonda.
WCAG_GRANDE = 24.0
MIN_SECTION_GRANDE = 3.00
MIN_SECTION_NORMAL = 4.50
#  LA TINTA APAGADA sobre la tarjeta. Es TEXTO -la 2.ª columna de GESTOS, las
#  unidades, los datos secundarios- asi que le toca el 4.50 de AA y no el 3.00
#  de lo que no se lee. Censado antes de escribir el liston, que es la regla de
#  la casa: PAPEL 5.17, GRAFITO 5.26, ACERO 5.25 y LACA 4.5042. Las cuatro
#  pasan, y LACA por cuatro milesimas: la columna nace en verde y lo que hace
#  es que la proxima carcasa -o el proximo retoque de `inkDim`- no pueda
#  bajarla en silencio. Una regla no tiene que nacer en rojo para servir; tiene
#  que poder ponerse en rojo, y esta se rompe moviendo `inkDim` un escalon.
MIN_DIM     = 4.50
#  El anillo del mando contra el chasis. El mando es HUECO a proposito - la
#  cara deja ver el chasis - asi que lo unico que lo dibuja es su borde: si ese
#  borde no se separa del chasis, no hay mando, hay un numero flotando.
MIN_KNOB    = 3.00

#  EL CROMA DEL ACENTO, contra el zati mas cromatico de los ocho.
#
#  La regla escrita de esta casa es que *el color pertenece al sistema de
#  zatis* y que el chasis es acromatico salvo LACA, que es la excepcion
#  declarada. Nadie habia medido si esa excepcion se pasaba: el ambar de LACA
#  daba C* 69.7 contra el rojo, que es el zati mas cromatico de los ocho, con
#  67.5 - o sea que el acento de una carcasa era la nota de color mas fuerte
#  del producto, por encima de la paleta a la que el color pertenece.
#
#  Es un TOPE y no un suelo, asi que se escribe como razon para que entre en
#  la misma tabla que todo lo demas: el zati mas cromatico dividido por el
#  acento, que tiene que ser 1.00 o mas. Las otras tres carcasas tienen el
#  acento acromatico y pasan de sobra.
MIN_CHROMA  = 1.00

#  Los alfas con los que la app dibuja cada una de esas tres cosas.
#
#  EL DE LA SECCION SE LEE DEL FUENTE y no se copia: estaba escrito A MANO en
#  NUEVE sitios de la app y una decima vez AQUI, y una prueba que copia la
#  constante que juzga cambia de opinion a la vez que el fallo. Ahora la app
#  lo tiene con nombre -`Metrics::alfaSeccion`- y esto lo lee de ahi, que es
#  lo mismo que ya se hace con los colores y con los ocho zatis.
def alfa_seccion():
    src = open (LNF, encoding="utf8").read()
    src = re.sub (r'//[^\n]*', '', src)
    m = re.search (r'alfaSeccion\s*=\s*([0-9.]+)f', src)
    if m is None:
        sys.exit ("no encuentro Metrics::alfaSeccion en ZatiLookAndFeel.h: "
                  "sin el, el contraste del rotulo de seccion se mediria con "
                  "un alfa inventado.")
    return float (m.group (1))

SECTION_ALPHA = alfa_seccion()
#  La tinta de las ayudas (EXPORTAR, CARPETA); 0.75 a mano hasta accesibilidad#15.
_m = re.search (r'alfaAyuda\s*=\s*([0-9.]+)f', re.sub (r'//[^\n]*', '', open (LNF, encoding="utf8").read()))
HELP_ALPHA = float (_m.group (1)) if _m else 0.75
_m = re.search (r'alfaCapitulo\s*=\s*([0-9.]+)f', re.sub (r'//[^\n]*', '', open (LNF, encoding="utf8").read()))
CHAPTER_ALPHA = float (_m.group (1)) if _m else SECTION_ALPHA
KNOB_ALPHA    = 0.85   # drawRotarySlider
#  ...y el del PANEL que agrupa varios controles. Ver MainComponent::pintaPaneles.
PANEL_ALPHA   = 0.10
#  ...y el de su BORDE, que se pinta ENCIMA del relleno y en la misma direccion.
#  Un panel relleno y nada mas se lee como una mancha; con un filo se lee como
#  una placa. Si esto se queda corto, el borde existe en la tabla y no en la
#  pantalla - que es la clase de fallo que no falla, se publica.
BORDE_ALPHA   = 0.12

#  EL TAMANO DEL ROTULO DE SECCION, LEIDO DE UNA CORRIDA DE LA APP.
#
#  No se puede sacar del fuente como se sacan los colores: el tamano no es una
#  constante, lo pone quien llama a `pintaTitulo` con un `g.setFont` justo
#  antes, y hay diecisiete sitios. Lo que la app sabe, la app lo dice: el
#  volcado publica `cuerpoLetra` en cada rotulo pintado desde la tanda 30.
#
#  Si no se puede medir, esto FALLA y no se salta. Un liston que se ablanda
#  solo porque la pantalla virtual no estaba levantada es exactamente la linea
#  que imprime OK que esta casa no escribe.
BIN = os.environ.get ("ZATI_BIN") or os.path.join (
          HERE, "..", "build", "Zati_artefacts", "Release", "Zati")
PANTALLA = os.environ.get ("DISPLAY", ":99")
#  Las fichas donde hay rotulo de seccion. Escritas y no adivinadas: con una
#  sola ficha la medida depende de cual toco, y el liston tiene que salir del
#  PEOR caso de la app y no de la primera pantalla que se abra.
FICHAS_SECCION = ["", "pad", "audio", "aspecto", "gest", "inst", "fx"]


def tam_seccion():
    """El cuerpo de letra MAS GRANDE con el que la app pinta un rotulo de
    seccion, medido. Devuelve None si no se pudo medir ni uno."""
    import subprocess, json
    vistos = []
    for ficha in FICHAS_SECCION:
        env = dict (os.environ, ZATI_AUDIT="1", ZATI_SIZE="412x915",
                    ZATI_LANG="es", ZATI_OPEN=ficha, DISPLAY=PANTALLA)
        try:
            out = subprocess.run ([BIN], env=env, capture_output=True,
                                  timeout=120).stdout.decode ("utf8", "replace")
        except Exception:
            continue
        for linea in out.splitlines():
            linea = linea.strip()
            if not linea.startswith ("{"): continue
            try: d = json.loads (linea)
            except Exception: continue
            if d.get ("tipo") == "seccion" and d.get ("cuerpoLetra", 0.0) > 0.0:
                vistos.append (float (d["cuerpoLetra"]))
    return max (vistos) if vistos else None


#  Los ocho fragmentos, LEIDOS DE Zati.h. No dependen de la carcasa - el color
#  es del sistema de zatis y de nada mas - asi que un paso puesto lleva siempre
#  uno de estos ocho y lo que cambia con la carcasa es el hueco de detras.
#
#  Se leen del fichero y no se copian aqui porque la primera version los copio
#  de memoria y los ocho estaban mal - parecidos, pero mal. Una prueba que mide
#  colores que la app no dibuja no esta midiendo la app.
def zati_colours():
    src = open (os.path.join (HERE, "..", "Source", "Zati.h"), encoding="utf8").read()
    blk = src[src.index ("juce::Colour (0x"):]
    vals = [int (x, 16) & 0xffffff for x in re.findall (r'juce::Colour \(0x([0-9a-fA-F]{8})\)', blk)][:8]
    if len (vals) != 8: sys.exit ("Zati.h no tiene ocho fragmentos")
    return vals

#  LA TIRA DEL MEDIDOR. Verde, amarillo y rojo son las tres unicas notas de
#  color del chasis y NO se mueven con la carcasa - son semanticas - pero el
#  cristal sobre el que se pintan SI, asi que hay que medirlas contra cada uno.
#
#  Dos cosas distintas, y hacen falta las dos: que un segmento encendido se
#  separe del cristal (ratio, es una barra de 5 px y se lee por su borde de
#  luz) y que cada zona se separe de la siguiente (dE, porque verde, amarillo
#  y rojo se distinguen por CROMA y un ratio WCAG no ve el croma - tres tonos
#  con la misma luminancia darian tres ratios estupendos y una tira que parece
#  de un solo color).
MIN_METER = 3.00    # un segmento encendido contra el cristal
MIN_ZONE  = 20.0    # dE de una zona contra la de al lado


def signal_colours():
    """red / yellow / green, LEIDOS de ZatiLookAndFeel.h. Van fuera de la
    tabla de carcasas porque no dependen de la carcasa."""
    src = open (LNF, encoding="utf8").read()
    src = re.sub (r'//[^\n]*', '', src)          # mismo motivo que en parse()
    out = {}
    for n in ("red", "yellow", "green"):
        m = re.search (r'juce::Colour\s+' + n + r'\s*\{\s*0x([0-9a-fA-F]{8})\s*\}', src)
        if m is None: sys.exit ("no encuentro el color %s" % n)
        out[n] = int (m.group (1), 16) & 0xffffff
    m = re.search (r'juce::Colour\s+redLcd\s*\{\s*0x([0-9a-fA-F]{8})\s*\}', src)
    out['redLcd'] = int (m.group (1), 16) & 0xffffff if m else out['red']
    return out


#  Los alfas con los que StepGrid dibuja el hueco de una celda vacia. Mismo
#  contrato que SHADOW_ALPHA: si cambian alli, cambian aqui.
CELL_EMPTY   = 0.28
CELL_BEAT    = 0.52


def parse():
    src = open (LNF, encoding="utf8").read()
    blk = src[src.index ("static const Skin table[4]"):]
    #  SIN LOS COMENTARIOS. Un comentario de esta tabla cita colores - es el
    #  formato de la casa, cada decision explica contra que numero se tomo - y
    #  el primer intento se trago un 0xff235055 citado dentro de una frase y
    #  desplazo la tabla entera un campo: LACA salia con la tinta donde va la
    #  placa y el banco dio por malos dos pares que estaban bien. Una prueba
    #  que no se ha corregido antes de creerla no es una medida.
    blk = re.sub (r'//[^\n]*', '', blk)
    nums = [int (x, 16) for x in re.findall (r'0x([0-9a-fA-F]{8})', blk)][:4 * len (FIELDS)]
    if len (nums) < 4 * len (FIELDS):
        sys.exit ("la tabla de carcasas no tiene 4 x %d colores" % len (FIELDS))
    return [dict (zip (FIELDS, nums[i * len (FIELDS):(i + 1) * len (FIELDS)])) for i in range (4)]


def rgb (v):  return ((v >> 16) & 255, (v >> 8) & 255, v & 255)
def _lin (c):
    c /= 255.0
    return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
def lum (v):
    r, g, b = rgb (v)
    return 0.2126 * _lin (r) + 0.7152 * _lin (g) + 0.0722 * _lin (b)
def ratio (a, b):
    la, lb = lum (a), lum (b)
    hi, lo = max (la, lb), min (la, lb)
    return (hi + 0.05) / (lo + 0.05)
def lab (v):
    """CIE L*a*b*, D65. Hace falta porque dos superficies de color se separan
    por croma tanto como por luminancia, y el ratio WCAG solo ve lo segundo."""
    r, g, b = [_lin (c) for c in rgb (v)]
    X = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047
    Y = (0.2126 * r + 0.7152 * g + 0.0722 * b)
    Z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883
    f = lambda t: t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116
    fx, fy, fz = f (X), f (Y), f (Z)
    return (116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz))
def dE (a, b):
    la, lb = lab (a), lab (b)
    return math.sqrt (sum ((x - y) ** 2 for x, y in zip (la, lb)))
def croma (v):
    """C* de Lab: cuanto color tiene, aparte de cuanta luz. Es la dimension que
    ni `lum` ni `ratio` ven, y la unica en la que se puede preguntar si algo
    esta demasiado saturado."""
    _, a, b = lab (v)
    return math.hypot (a, b)
def over (fg, bg, alpha):
    """fg sobre bg con ese alfa — lo que el pincel deja realmente en pantalla."""
    f, b = rgb (fg), rgb (bg)
    return sum (int (round (f[i] * alpha + b[i] * (1 - alpha))) << (16 - 8 * i) for i in range (3))
def brillo (v):
    """juce::Colour::getPerceivedBrightness, escrito aqui desde la definicion.
    Es la funcion con la que la app decide hacia que lado se hunde una cosa
    (ZatiColours::recess y groupOn), y usar `lum` en su lugar seria medir una
    regla distinta de la que se dibuja: en LACA las dos coinciden por poco
    -0.26 contra 0.057, las dos por debajo de 0.5- y esa clase de coincidencia
    es la que hace que un cambio de tabla pase la prueba y falle en pantalla."""
    r, g, b = [c / 255.0 for c in rgb (v)]
    return math.sqrt (0.241 * r * r + 0.691 * g * g + 0.068 * b * b)
def brighter (v, amount):
    """juce::Colour::brighter, escrita aqui desde la definicion de JUCE."""
    a = 1.0 / (1.0 + amount)
    return sum (int (255 - a * (255 - c)) << (16 - 8 * i) for i, c in enumerate (rgb (v)))
def darker (v, amount):
    a = 1.0 / (1.0 + amount)
    return sum (int (a * c) << (16 - 8 * i) for i, c in enumerate (rgb (v)))
def filo_de_zati (z, panel):
    """MainComponent::pintaPaneles con tinte: los dos candidatos salen del
    propio zati y bestOn elige contra el relleno YA COMPUESTO."""
    a, b = brighter (z, 0.55), darker (z, 0.55)
    return a if ratio (a, panel) >= ratio (b, panel) else b
def ink_on (d, surface):
    """La misma eleccion que ZatiColours::textOn: se MIDE, no se supone."""
    c = d['ink'] if ratio (d['ink'], surface) >= ratio (d['inkLight'], surface) else d['inkLight']
    if ratio (c, surface) >= 4.5: return c
    return 0xffffff if ratio (0xffffff, surface) >= ratio (0x000000, surface) else 0x000000


#  LA CABECERA, EN EL ORDEN DEL DICCIONARIO de `main`. Las dos listas y el
#  diccionario tienen que decir lo mismo, asi que la fila se dibuja de aqui y
#  no con quince indices escritos a mano: ver el comentario de la fila.
TITULOS = ['apag/enc', 'escalon', 'tinta/tapa', 'tinta/acento', 'paso/hueco',
           'hueco/tarj', 'panel/tarj', 'borde/pan', 'pantalla', 'seccion',
           'apagada', 'mando', 'tira', 'zonas', 'filo/pad', 'zati/acento']
ANCHOS  = [9, 8, 11, 13, 10, 11, 11, 10, 9, 8, 8, 7, 6, 7, 9, 12]

def main():
    skins = parse()
    ZATI = zati_colours()
    SIG  = signal_colours()
    bad = []
    #  EL LISTON DEL ROTULO DE SECCION SALE DE UNA MEDIDA Y NO DE UN ADJETIVO.
    #  Ver MIN_SECTION_*: la excepcion de texto grande de WCAG se concede por
    #  tamano, y el tamano lo dice la app.
    tam = tam_seccion()
    if tam is None:
        sys.exit ("no he podido medir el cuerpo del rotulo de seccion "
                  "(binario %s, pantalla %s): sin esa cifra el liston de "
                  "'seccion' seria un numero inventado, asi que esta prueba "
                  "no mide nada." % (BIN, PANTALLA))
    MIN_SECTION = (MIN_SECTION_GRANDE if tam >= WCAG_GRANDE
                   else MIN_SECTION_NORMAL)
    print ("rotulo de seccion medido a %.1f px: %s de WCAG (%.0f px), "
           "liston %.2f" % (tam,
                            "entra en la excepcion de texto grande"
                            if tam >= WCAG_GRANDE else "POR DEBAJO del texto grande",
                            WCAG_GRANDE, MIN_SECTION))
    print (f"{'carcasa':9} " + " ".join (f"{t:>{w}}" for t, w in zip (TITULOS, ANCHOS)))
    for name, d in zip (SKINS, skins):
        #  La sombra cae sobre la superficie que hay detras de la tapa, que es
        #  la tarjeta o el chasis: los dos son chassisTop.
        #  La misma regla que ZatiColours::recess: el hueco se separa hacia
        #  donde queda sitio. El cuerpo de GRAFITO ya esta casi en negro y no le
        #  queda recorrido hacia abajo - un hueco negro sobre el separaba 4 de
        #  dE, que es "no se ve".
        into   = 0xffffff if lum (d['top']) < 0.03 else 0x000000
        #  EL PANEL DE UN GRUPO NO ES UNA SOMBRA y no escoge su lado igual.
        #  Ver ZatiColours::groupOn: una sombra va debajo de un objeto y tiene
        #  que ser mas oscura, y un panel va detras de varios y solo tiene que
        #  separarse - asi que se va hacia el lado que tenga MAS SITIO, con el
        #  corte en la mitad.
        oscura = brillo (d['top']) < 0.5
        panel  = over (0x000000, d['top'], PANEL_ALPHA * (4 if oscura else 1))
        #  El borde compone sobre el RELLENO, no sobre la tarjeta: se dibuja
        #  despues y encima. Medirlo contra la tarjeta diria que se ve
        #  estupendamente cuando lo que hay que separar es del relleno.
        bordeP = over (0xffffff if oscura else 0x000000, panel, BORDE_ALPHA)
        shadow = over (into, d['top'], SHADOW_ALPHA)
        empty  = over (into, d['top'], CELL_EMPTY)
        beat   = over (into, d['top'], CELL_BEAT)
        m = {
            "apagado contra encendido": (ratio (d['key'], d['accent']), MIN_STATE),
            #  Lo que dibuja el objeto no es la sombra contra la tarjeta - en
            #  GRAFITO el cuerpo ya es casi negro y una sombra negra encima no
            #  se ve - sino el ESCALON entre la cara de la tapa y su sombra.
            #  Ese escalon es el que existe en las cuatro carcasas, y es el que
            #  hace que una tapa se lea como un objeto y no como una mancha.
            "escalon cara/sombra":      (ratio (d['key'],  shadow),        MIN_STEP),
            "tinta sobre la tapa":      (ratio (ink_on (d, d['key']),    d['key']),    MIN_TEXT),
            "tinta sobre el acento":    (ratio (ink_on (d, d['accent']), d['accent']), MIN_TEXT),
            #  LA REJILLA DE PASOS. Un paso puesto lleva el color de su
            #  fragmento y uno vacio es un hueco en la tarjeta; lo que hay que
            #  garantizar es que se distingan, y el caso dificil es el fragmento
            #  MENOS separado de ese hueco de los ocho. Con el hueco escrito en
            #  padBorder salia mas CLARO que la tarjeta en las dos carcasas
            #  oscuras - del lado equivocado - y la rejilla se leia como si
            #  todos los pasos estuvieran puestos a medias.
            "paso puesto contra vacio": (min (dE (z, empty) for z in ZATI), MIN_CELL),
            #  Y EL PULSO: se calculaba y no lo juzgaba nadie (codigo#9). El tiempo
            #  fuerte tiene que verse contra sus vecinas, y un paso puesto en el
            #  tiempo fuerte es el paso que mas se pone.
            "pulso contra vacio":       (dE (beat, empty),       MIN_WELL),
            "paso puesto en el pulso":  (min (dE (z, beat) for z in ZATI), MIN_CELL),
            "hueco contra la tarjeta":  (dE (empty, d['top']),   MIN_WELL),
            #  EL PANEL DE UN GRUPO contra la tarjeta en la que esta. Es la
            #  MISMA pregunta que la de arriba -una superficie hundida contra
            #  la que hay detras- asi que lleva el MISMO liston: el de una
            #  prueba no se reinventa en la de al lado.
            #
            #  Con paneles en una ficha sola esto se toleraba sin medirlo; con
            #  cuatro, no. Es el caso de EXPORTAR otra vez - los numeros
            #  existian y no los miraba nadie, asi que una regresion ahi no
            #  fallaba, se publicaba. Roto a proposito (groupOn escogiendo el
            #  lado como recess) sale FALLA en LACA con 5.34.
            "panel contra la tarjeta":  (dE (panel, d['top']),   MIN_WELL),
            #  EL BORDE DEL PANEL contra su propio relleno. Misma pregunta que
            #  las dos de arriba -dos superficies contiguas- asi que el MISMO
            #  liston. A 0.10 de alfa LACA se quedaba en 6.39, pasando raspando;
            #  a 0.12 son 7.69. Roto a proposito con el alfa a 0.04, fallan las
            #  cuatro carcasas.
            "borde contra el panel":    (dE (bordeP, panel),    MIN_WELL),
            #  LA PANTALLA. Es lo unico de la app que se lee seguido - nombre
            #  del fichero, frecuencia, recorte, tempo - y va sobre un cristal
            #  que NO es el chasis, asi que ninguna de las medidas de arriba
            #  la cubre.
            "texto de la pantalla":     (ratio (d['lcdFg'], d['lcd']), MIN_LCD),
            #  Y EL TENUE, contra el cristal y contra el azul de la onda, que es mas claro: es letra de 11 sp.
            "texto tenue de pantalla":  (min (ratio (d['lcdDim'], d['lcd']), ratio (d['lcdDim'], 0x112232)), 7.0),
            #  EL ROTULO DE UNA SECCION, que se pinta con la tinta al 55%
            #  sobre la tarjeta. Un alfa es una decision de contraste
            #  disfrazada de decision de estilo, y nadie la habia medido.
            "rotulo de seccion":        (ratio (over (d['ink'], d['top'], SECTION_ALPHA), d['top']),
                                         MIN_SECTION),
            #  LA TINTA APAGADA SOBRE LA TARJETA, que es el gris medio con el
            #  que se pinta media app -la 2.ª columna de GESTOS va con
            #  `inkDim` PELADO, sin alfa- y que no juzgaba nadie: la tabla
            #  tenia tinta-sobre-tapa, tinta-sobre-acento, cristal y seccion,
            #  y el gris de lo secundario se colaba entre las cuatro. Un color
            #  que ya ES un gris medio no necesita alfa para quedarse corto.
            "texto de ayuda":           (ratio (over (d['inkDim'], d['top'], HELP_ALPHA), d['top']), MIN_DIM),
            #  El capitulo de una ficha va sobre el panel del grupo (accesibilidad#16).
            "capitulo sobre el panel":  (ratio (over (d['ink'], panel, CHAPTER_ALPHA), panel), MIN_SECTION),
            #  El titulo de caja (PATRON, LARGO, GOLPE...) va sobre el panel (visual#3).
            "rotulo de caja":           (ratio (over (d['ink'], panel, SECTION_ALPHA), panel), MIN_SECTION),
            "tinta apagada":            (ratio (d['inkDim'], d['top']), MIN_DIM),
            #  EL ANILLO DEL MANDO contra el chasis que se ve por dentro.
            "anillo del mando":         (ratio (over (d['ink'], d['panel'], KNOB_ALPHA), d['top']),
                                         MIN_KNOB),
            #  LA TIRA DEL MEDIDOR sobre el cristal. Se mide el PEOR de los
            #  tres: una tira en la que el verde no se ve es una tira que solo
            #  dice cosas cuando ya vas mal.
            #  Un aviso en rojo sobre el cristal se lee como texto (accesibilidad#14).
            "aviso en la pantalla":     (ratio (SIG['redLcd'], d['lcd']), MIN_LCD),
            "segmento de la tira":      (min (ratio (SIG[c], d['lcd']) for c in ('red', 'yellow', 'green')),
                                         MIN_METER),
            #  ...y que las tres zonas se separen entre si. La peor de las dos
            #  fronteras, que es la que decide si la tira tiene tres colores.
            "zona contra zona":         (min (dE (SIG['green'],  SIG['yellow']),
                                              dE (SIG['yellow'], SIG['red'])),
                                         MIN_ZONE),
            #  EL FILO DEL PANEL CUANDO LLEVA EL ZATI DE UN PAD. La ficha
            #  del instrumento es de UN pad y su filo lo dice con el color que
            #  ese pad ya tiene en la cara -ver MainComponent::pintaPaneles-,
            #  asi que hay OCHO filos posibles y el que manda es el PEOR: uno
            #  que no se separe del relleno deja la ficha de ese pad sin filo y
            #  las otras siete con el, que se lee como que falta algo. Mismo
            #  liston que las dos de arriba, porque es la misma pregunta: dos
            #  superficies contiguas.
            "filo del pad":             (min (dE (filo_de_zati (z, panel), panel) for z in ZATI),
                                         MIN_WELL),
            #  EL ACENTO NO PUEDE SER LA NOTA DE COLOR MAS FUERTE DEL
            #  PRODUCTO. Ver MIN_CHROMA. El liston sale de la POBLACION -los
            #  ocho zatis, leidos de Zati.h- y no de un numero redondo.
            "croma del acento":         (max (croma (z) for z in ZATI)
                                         / max (1e-6, croma (d['accent'])),
                                         MIN_CHROMA),
        }
        #  La fila se dibuja DEL diccionario y no con quince indices a mano:
        #  la columna nueva de una tanda se colaba entre dos y dejaba las seis
        #  de detras corridas, o sea una tabla que dice un numero debajo del
        #  titulo de otro. Los anchos salen de la cabecera.
        print (f"{name:9} " + " ".join (f"{v:{w}.2f}" for (v, _), w
                                        in zip (m.values(), ANCHOS)))
        for what, (v, floor) in m.items():
            if v < floor:
                bad.append (f"{name}: {what} {v:.2f} < {floor:.2f}")

    print()
    if bad:
        for b in bad: print ("FALLA  " + b)
        sys.exit (1)
    print ("las cuatro carcasas pasan")


if __name__ == "__main__":
    main()
