#!/usr/bin/env python3
# ============================================================================
#  EL PLATO QUE SE ELIGE — los tres mandos de la cara dejan de ser fijos.
#
#  Llego del telefono: «que cada efecto ya no se modifique solo con 3 knobs».
#  El motor paso de cuatro huecos por efecto a ocho y la cara no tiene alto
#  para un mando mas, asi que la personalizacion es ELEGIR que mueven los
#  tres: mantener un mando abre la ficha con todos, y tocar uno lo lleva al
#  plato. Y tocar el nombre del efecto cambia el plato a PAD: los tres van al
#  pad elegido -o a su instrumento-.
#
#  NINGUNA regla de maqueta ve nada de esto: un plato que escribe el
#  parametro del vecino se pinta perfecto. Se mide POR EL MANDO
#  -`macroCtrl2.setValue` con su aviso- y contando lo que cambio en el motor
#  entero: 32 canales x 30 tipos x 8 parametros.
#
#      python3 Tests/plato.py
# ============================================================================
import json, os, subprocess, sys
from _casa import casaTmp

from kits import PANTALLA                                          # noqa: E402

ROOT = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
#  Como `flechas.py`: la ruta del binario se puede pasar, que es lo que permite
#  medir un arreglo con su propio directorio de compilacion mientras el banco de
#  interfaz esta corriendo con el de siempre.
APP  = (sys.argv[1] if len (sys.argv) > 1
        else os.path.join (ROOT, "build", "Zati_artefacts", "Release", "Zati"))


def corre():
    casa = casaTmp ("zati-plato-")
    env = dict (os.environ, DISPLAY=PANTALLA, HOME=casa,
                XDG_DATA_HOME=os.path.join (casa, ".local", "share"),
                ZATI_AUDIT="1", ZATI_SIZE="412x915", ZATI_LANG="es", ZATI_PLATO="1")
    try:
        p = subprocess.run ([APP], env=env, capture_output=True, text=True, timeout=180)
    except subprocess.TimeoutExpired:
        return None
    for l in p.stdout.splitlines():
        l = l.strip()
        if not l.startswith ("{"): continue
        try: r = json.loads (l)
        except Exception: continue
        if r.get ("plato"): return r
    return None


def main():
    if not os.path.exists (APP):
        print ("no existe %s: compila antes -cmake --build build-" % APP)
        return 1
    r = corre()
    if r is None:
        print ("FALLA  la app no publico la linea del plato")
        return 1

    malas = []

    #  1. DE FABRICA, LOS DE SIEMPRE: un proyecto que no dice nada del plato
    #     toca p0 p1 p2, que es lo que tocaba antes de poder elegir.
    print ("fabrica  el plato del CMP toca p%s" % " p".join (r["fabrica"]))
    if r["fabrica"] != "012":
        malas.append ("de fabrica el plato toca %s y no 012" % r["fabrica"])

    #  2. LA FICHA SE ABRE Y LLEVA UN MANDO AL PLATO. El CMP tiene siete con
    #     mando -ocho menos el enganche, que va en su fila de SYNC-.
    print ("ficha    abierta %d con %d mandos; el segundo del plato toca ahora p%d"
           % (r["ficha"], r["en_ficha"], r["elegido"]))
    if r["ficha"] != 1:
        malas.append ("mantener el mando no abrio la ficha")
    if r["en_ficha"] != 7:
        malas.append ("la ficha del CMP ensena %d mandos y son 7" % r["en_ficha"])
    if r["elegido"] != 4:
        malas.append ("tocar el ATAQUE dejo el mando en p%d" % r["elegido"])

    #  3. Y ESE MANDO ESCRIBE SU PARAMETRO Y NINGUNO MAS, contado en el motor
    #     entero: un cruce de indices escribe al vecino.
    print ("escribe  movidos %d: el suyo %d, ajenos %d; el motor dice lo que el mando %d"
           % (r["movidos"], r["suyo"], r["ajenos"], r["mando_igual"]))
    if r["suyo"] != 1 or r["mando_igual"] != 1:
        malas.append ("el mando no llego a su parametro (suyo %d, igual %d)"
                      % (r["suyo"], r["mando_igual"]))
    if r["ajenos"] != 0:
        malas.append ("mover el mando escribio %d parametros ajenos" % r["ajenos"])

    #  4. LA ELECCION VUELVE DEL PROYECTO, borrada entre medias: sin borrarla,
    #     «vuelve» lo cumple no haberla guardado.
    print ("vuelve   borrada a p%d, del proyecto vuelve p%d" % (r["borrada"], r["vuelve"]))
    if r["borrada"] == 4:
        malas.append ("la medida no borro la eleccion antes de abrir: no prueba nada")
    if r["vuelve"] != 4:
        malas.append ("del proyecto volvio p%d y se guardo p4" % r["vuelve"])

    #  5. EN PAD, AL PAD: el primer mando es el CORTE y llega al motor, sin
    #     tocar ni un efecto.
    print ("pad      modo %d; corte mando %.2f, ficha %.2f, motor %.2f; efectos movidos %d"
           % (r["modo_pad"], r["corte_mando"], r["corte_ficha"], r["corte_motor"], r["ajenos_pad"]))
    if r["modo_pad"] != 1:
        malas.append ("el plato no paso a PAD")
    if abs (r["corte_mando"] - r["corte_ficha"]) > 0.01 or abs (r["corte_mando"] - r["corte_motor"]) > 0.01:
        malas.append ("en PAD el corte no sigue al mando (%.2f / %.2f / %.2f)"
                      % (r["corte_mando"], r["corte_ficha"], r["corte_motor"]))
    if r["ajenos_pad"] != 0:
        malas.append ("en PAD el mando movio %d parametros de efecto" % r["ajenos_pad"])

    #  6. Y SI EL PAD ES UN INSTRUMENTO, a SUS mandos: el primero es el BRILLO
    #     -el septimo de doce-.
    print ("inst     es instrumento %d; el mando va al %d de la ficha; mando %.3f, valor %.3f"
           % (r["es_inst"], r["inst_idx"], r["inst_mando"], r["inst_valor"]))
    if r["es_inst"] != 1 or r["inst_idx"] != 7:
        malas.append ("el plato de un instrumento no va a su BRILLO (inst %d, idx %d)"
                      % (r["es_inst"], r["inst_idx"]))
    if abs (r["inst_mando"] - r["inst_valor"]) > 0.001:
        malas.append ("el mando del instrumento no llega (%.3f contra %.3f)"
                      % (r["inst_mando"], r["inst_valor"]))

    #  7. LAS FLECHAS DEL PLATO EN UN CANAL SIN PADS. Del telefono: «cuando
    #     pongo un efecto a un canal en el que solo hay envios y no hay pads
    #     linkados, no me deja cambiar con las flechas; con un pad puesto si».
    #     Se pone un envio en la fila de un canal vacio y se toca, sin pedir
    #     una maqueta a mano: las dos flechas tienen que estar y los tres
    #     mandos encendidos.
    nombres = ("pads en otro canal", "pads sin canal", "un pad dentro", "canal vacio (guarda)")
    for i, (caso, trozo) in enumerate (zip (nombres, r["aux"].split ("|"))):
        cAct, puesto, fl, mn, mueve = (int (x) for x in trozo.split (":"))
        print ("aux      %-22s canal %2d, puesto %d, flechas %d, mandos %d, la flecha mueve %d"
               % (caso, cAct + 1, puesto, fl, mn, mueve))
        if i == 3:
            #  La guarda: sin cadena no es un retorno y la cara sigue al pad.
            if cAct != 0:
                malas.append ("un canal sin pads y sin cadena se queda pegado: la cara no siguio al pad (canal %d)"
                              % (cAct + 1))
            continue
        if cAct != 4:
            malas.append ("con %s, tocar un pad saco la cara del canal de retorno (quedo en el %d)"
                          % (caso, cAct + 1))
        if mueve != 1:
            malas.append ("con %s, la flecha del plato no pasa de pagina" % caso)
        if fl != 1 or mn != 1:
            malas.append ("con %s, el plato queda sin flechas (%d) o con los mandos apagados (%d)"
                          % (caso, fl, mn))

    #  8. EL ESTIRON DEL MUELLE. Del telefono: «tampoco se puede controlar el
    #     como se estira el muelle». Solo existe con ese tipo puesto: en una
    #     sala seria un mando que se mueve, dice un numero y no hace nada.
    st, sp, mt, mp, pasos, esc, val, tras = (int (x) for x in r["estiron"].split (":"))
    print ("muelle   SALA: estiron %d, %d paginas; MUELLE: %d, %d; a %d flechas; escribe %d, motor %d %%; de vuelta en SALA toca p%d"
           % (st, sp, mt, mp, pasos, esc, val, tras))
    if st != 0 or mt != 1 or mp != sp + 1:
        malas.append ("el ESTIRON tiene que salir solo con el tipo MUELLE")
    if pasos > 3 or esc != 1 or val != 50:
        malas.append ("con las flechas no se llega al ESTIRON o no escribe lo suyo (pasos %d, escritos %d, motor %d)" % (pasos, esc, val))
    if tras == 8:
        malas.append ("al quitar el MUELLE el plato se queda con un mando que no hace nada")

    print()
    if malas:
        for m in malas: print ("FALLA  " + m)
        return 1
    print ("el plato se elige, escribe solo lo suyo, vuelve del proyecto, en PAD toca el pad o su instrumento, y sus flechas salen sin pads")
    return 0


if __name__ == "__main__":
    sys.exit (main())
