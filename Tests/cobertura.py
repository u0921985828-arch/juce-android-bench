#!/usr/bin/env python3
#  QUE EL REPARTO DEL CI NO DEJE NADA FUERA.
#
#  El banco corre en varias maquinas a la vez y el reparto esta escrito a mano
#  en banco.yml: una prueba nueva o una pantalla nueva que nadie apunte ahi no
#  falla, simplemente no se mide. Dos preguntas:
#
#    1. Todo Tests/*.py esta en un workflow, o en FUERA con su motivo; y todo
#       lo que banco.yml nombra existe, y una sola vez.
#       Y esta en la tabla de «que se corre» del banco, que es de donde sale
#       cual correr al tocar algo (codigo#3).
#    2. La matriz de `expo` son las mismas pantallas que `expo.SIZES`.
#
#      python3 Tests/cobertura.py
import glob, os, re, sys

RAIZ = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
sys.path.insert (0, os.path.join (RAIZ, "Tests"))
from expo import SIZES                                              # noqa: E402

FUERA = {
    "fluidez": "mide la cadencia por reloj, como cpu.py",
    "entrega": "herramienta de entrega: compara la rama publicada, no juzga la app",
    "informe": "genera el informe del plano, no da veredicto",
}


def main():
    fallos = []
    banco = open (os.path.join (RAIZ, ".github", "workflows", "banco.yml"), encoding="utf-8").read()
    todo  = "".join (open (f, encoding="utf-8").read()
                     for f in glob.glob (os.path.join (RAIZ, ".github", "workflows", "*.yml")))

    tabla = open (os.path.join (RAIZ, ".claude", "skills", "banco", "SKILL.md"), encoding="utf-8").read()

    lista = re.findall (r"for t in ([\w ]+); do", banco)
    lista = lista[0].split() if lista else []
    for sangria, bloque in re.findall (r"^( +)pruebas: \|\n((?:\1 +\S.*\n)+)", banco, re.M):
        lista += [l.split()[0] for l in bloque.splitlines()]
    if len (lista) < 20:
        fallos.append ("solo leo %d pruebas en banco.yml: cambio de forma y esto no mide nada" % len (lista))
    for t in sorted (set (lista)):
        if not os.path.exists (os.path.join (RAIZ, "Tests", t + ".py")):
            fallos.append ("banco.yml corre Tests/%s.py y no existe" % t)
        if lista.count (t) > 1:
            fallos.append ("banco.yml corre Tests/%s.py %d veces" % (t, lista.count (t)))

    dentro = set (lista) | set (re.findall (r"Tests/(\w+)\.py", re.sub (r"^\s*#.*$", "", todo, flags=re.M)))
    for f in sorted (glob.glob (os.path.join (RAIZ, "Tests", "*.py"))):
        t = os.path.basename (f)[:-3]
        if not t.startswith ("_") and t not in dentro and t not in FUERA:
            fallos.append ("Tests/%s.py no corre en CI ni dice por que" % t)
        if not t.startswith ("_") and t + ".py" not in tabla:
            fallos.append ("Tests/%s.py no esta en la tabla de .claude/skills/banco/SKILL.md" % t)

    m = re.search (r"^\s*pantalla: \[([^\]]*)\]", banco, re.M)
    hay = [p.strip() for p in m.group (1).split (",")] if m else []
    if hay != [s for s, _ in SIZES]:
        fallos.append ("la matriz de expo es %s y SIZES es %s" % (hay, [s for s, _ in SIZES]))

    for f in fallos: print ("FALLA  " + f)
    print ("%d pruebas repartidas, %d pantallas" % (len (lista), len (hay)))
    print ("VEREDICTO:", "OK" if not fallos else "%d FALLA" % len (fallos))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit (main())
