#!/usr/bin/env python3
"""LA APP INSTALADA, EN UN ANDROID DE VERDAD (emulado). Lo corre `.github/workflows/telefono.yml`.

    python3 Tests/telefono.py Zati-release.apk carpeta-de-salida

La abre, entra en cada ficha tocando su boton por el NOMBRE que lee TalkBack, la hace sonar, la gira, la manda atras, la
mata y la reabre, y al final le echa 4000 toques al azar. Falla si se cae, si se cuelga o si un boton no aparece.
La cuenta que no miente es el PID: si la app muere y el sistema la relanza, el numero cambia.
"""
import os, re, struct, subprocess, sys, threading, time

PKG = "com.artifacts.zati"
APK, OUT = sys.argv[1], sys.argv[2]
os.makedirs (OUT, exist_ok=True)
fallos = []


def adb (*a, t=60, crudo=False):
    try:
        r = subprocess.run (("adb",) + a, capture_output=True, timeout=t)
    except subprocess.TimeoutExpired:
        return b"" if crudo else "(sin respuesta en %d s)" % t
    return r.stdout if crudo else (r.stdout + r.stderr).decode ("utf8", "replace").strip()


def sh (cmd, t=60): return adb ("shell", cmd, t=t)
def pid (): return sh ("pidof " + PKG)


def falla (que):
    fallos.append (que); print ("FALLA   " + que, flush=True)


def foto (n):
    d = adb ("exec-out", "screencap", "-p", crudo=True)
    open (os.path.join (OUT, n + ".png"), "wb").write (d)


def nodos ():
    """Lo que lee TalkBack: {nombre: (x, y)} de cada cosa con nombre en la pantalla."""
    x = ""
    for _ in range (3):                               # con el metro en marcha la pantalla no para y el volcado se niega
        sh ("rm -f /sdcard/v.xml; uiautomator dump /sdcard/v.xml", t=40); x = sh ("cat /sdcard/v.xml")
        if "<node" in x: break
    sal = {}; CAJAS.clear()
    for n in re.findall (r"<node [^>]*>", x):
        nom = re.search (r'content-desc="([^"]*)"', n)[1] or re.search (r' text="([^"]*)"', n)[1]
        a, b, c, d = map (int, re.search (r'bounds="\[(-?\d+),(-?\d+)\]\[(-?\d+),(-?\d+)\]"', n).groups())
        if nom and c > a and d > b: CAJAS.setdefault (nom.upper(), (a, b, c, d)); sal.setdefault (nom.upper(), ((a + c) // 2, (b + d) // 2))
    return sal


CAJAS = {}                                            # (izquierda, arriba, derecha, abajo) de cada nombre del ultimo volcado
DONDE = {}                                            # el ultimo sitio de cada nombre: STOP es la tecla de PLAY


def toca (*nombres):
    vistos = nodos(); DONDE.update (vistos)
    if not vistos: vistos = {n: DONDE[n] for n in nombres if n in DONDE}
    for n in nombres:
        for v, p in vistos.items():
            if v == n or v.startswith (n + " ") or v.startswith (n + ","):
                sh ("input tap %d %d" % p); time.sleep (1.5); return True
    falla ("no encuentro %s; se ven: %s" % ("/".join (nombres), ", ".join (list (vistos)[:40])))
    return False


SALE = False                                          # solo el aporreo puede salirse de ella


def viva (donde, antes):
    p = pid()
    #  Un aporreo tambien desliza desde los filos: atras, inicio y recientes, y de recientes la tira. Android acaba la
    #  actividad y JUCE sale limpio (EXIT_SELF, estado 0, importancia 400: ya no estaba delante). Eso no es morirse,
    #  pero solo si al abrirla vuelve.
    fin = sh ("dumpsys activity exit-info " + PKG) if p != antes else ""
    if re.search (r"pid=%s\b[\s\S]{0,400}?reason=1 \(EXIT_SELF\)[\s\S]{0,80}?status=0[\s\S]{0,80}?importance=400" % antes, fin) and SALE:
        print ("   el aporreo se habia salido de ella (cierre limpio, en segundo plano): se abre otra vez\n" + "\n".join ("   | " + l.strip()[:170]
               for l in sh ("logcat -d -b events | grep -E 'wm_(destroy|finish|on_destroy|task_removed|remove_task)' | grep -i zati").splitlines()[-3:]))
        if not p: abre()
        p = antes = pid()
        if p and nodos(): foto ("13-otra-vez")
        else: falla ("%s: salio limpia pero no vuelve" % donde)
    if p != antes:
        falla ("%s: la app ha muerto (pid %s -> %s)" % (donde, antes, p or "ninguno"))
        print ("\n".join ("   por que: " + l.strip()[:260] for l in sh ("dumpsys activity exit-info " + PKG).splitlines()
                          if re.search (r"reason=|pss=|description=", l))[:1500], flush=True)
    return p


def pie ():
    m = re.search (r"type=navigationBars,? frame=\[-?\d+,(-?\d+)\]", sh ("dumpsys window"))
    return int (m[1]) if m else 0


def barras ():
    """NADA DE LA APP DEBAJO DE LA HORA NI DE LA PILDORA: en Android 14 la cabecera salia tapada y en el 15 no."""
    for tipo, choca in (("statusBars", lambda c, f: c[1] < f[3]), ("navigationBars", lambda c, f: c[3] > f[1])):
        m = re.search (r"type=%s,? frame=\[(-?\d+),(-?\d+)\]\[(-?\d+),(-?\d+)\]" % tipo, sh ("dumpsys window"))
        if not m: print ("sin barra que mirar:", tipo); continue
        f = tuple (map (int, m.groups())); mal = [n for n, c in CAJAS.items() if c[3] - c[1] < 1000 and choca (c, f)]   # la ventana entera no cuenta
        print ("   %s en %s, tapa %d nombres" % (tipo, f, len (mal)))
        if mal: falla ("%s tapa: %s" % (tipo, ", ".join (mal[:6])))


print ("android", sh ("getprop ro.build.version.release"), "|", sh ("getprop ro.product.cpu.abilist"),
       "|", sh ("wm size"), sh ("wm density"))
r = adb ("install", "-g", APK, t=180); print ("instalar:", r.splitlines()[-1])
if "Success" not in r: sys.exit ("FALLA   no se instala")
sh ("logcat -c"); sh ("settings put system accelerometer_rotation 0; settings put system user_rotation 0")
ACT = sh ("cmd package resolve-activity --brief -c android.intent.category.LAUNCHER " + PKG).splitlines()[-1]


def luces (alto_de, alto_a, ancho_de, ancho_a):
    """Cuanta luz hay en cada pixel de un trozo de la pantalla, de 0 a 255 y en orden."""
    d = adb ("exec-out", "screencap", crudo=True); w, h = struct.unpack ("<II", d[:8]); px = d[len (d) - w * h * 4:]
    return sorted (sum (px[i:i + 3]) // 3 for y in range (alto_de, alto_a or h)
                   for i in range ((y * w + int (w * ancho_de)) * 4, (y * w + int (w * ancho_a)) * 4, 4)) or [0]


def botones (que):
    """Los botones de Android encima de la app, claros sobre la carcasa oscura con la que se estrena. Hay un Android 15 virtual
    que los pinta oscuros aunque la app los pida claros y la barra lo haya entendido (intensidad 0): eso se dice y no se cobra."""
    luz = luces (pie(), 0, .4, .6)[-1]; print ("   %s: el mas claro, %d de 255" % (que, luz))
    if luz > 150: return
    pide = re.findall (r"mDarkIntensity=([\d.]+)", sh ("dumpsys activity service com.android.systemui", t=90))
    if pide and float (pide[-1]) == 0: print ("   la app los ha pedido claros y Android lo sabe: los oscurece su barra, no la app")
    else: falla ("con la carcasa oscura, los botones de Android salen oscuros (pide %s)" % (pide[-1:] or "?"))


def hora (que):
    """La hora y la bateria, oscuras sobre la carcasa clara y claras sobre la oscura."""
    v = luces (10, 110, .02, .98); fondo = v[len (v) // 2]; lejos = max (v[-1] - fondo, fondo - v[0])
    print ("   %s: fondo %d, la hora se aparta %d de 255" % (que, fondo, lejos))
    if lejos < 110: falla (que + ": la hora no se lee sobre la carcasa")


def abre ():
    r = sh ("am start -W -n " + ACT, t=90)
    m = re.search (r"TotalTime: (\d+)", r); time.sleep (10)
    return int (m[1]) if m else -1


def registro (n=40):
    """Lo que el telefono dice de la app cuando algo va mal: su muerte, su cuelgue y lo que escribe ella."""
    vistos = []
    for l in sh ("logcat -d", t=60).splitlines():
        if re.search (r"WindowManager|CoreBackPreview|Monkey|ActivityTaskManager: |ziparchive|ImeTracker|InputManager-JNI|AppsFilter|avc: |TopTaskTracker|"
                      r"AppWidgetService|CarrierSvc|MediaFocusControl", l): continue
        if re.search (r"am_proc_died|has died|lmkd|lowmemorykiller|Fatal signal|tombstoned|F DEBUG|FATAL|ANR|Undefined|ndk_translation|berberis|nativebridge|"
                      r"AndroidRuntime|JUCE|" + re.escape (PKG), l):
            c = re.sub (r"^\S+ \S+ +\d+ +\d+ ", "", l)[:230]
            if c not in vistos: vistos.append (c)
    print ("\n".join ("   | " + c for c in vistos[-n:]), flush=True)


print ("arranque en frio: %d ms (traducido: no es el de un telefono)" % abre())
p = pid()
if not p:
    falla ("no arranca"); print ("\n".join (l.strip()[:200] for l in sh ("logcat -d -b events | grep -E 'wm_(relaunch|destroy|create|finish)' | grep -i zati").splitlines()[-8:]))
    abre(); p = pid()
foto ("01-abre")
if not nodos(): time.sleep (20)
v = nodos()
if not v: foto ("01-abre-tarde"); falla ("abre y no dibuja nada"); registro (60); sys.exit (1)
if "SKIP" in v:                                       # la guia del primer arranque
    toca ("NEXT"); foto ("01-guia"); p = viva ("la guia", p); toca ("SKIP"); foto ("01-sin-guia")
v = nodos(); print ("TalkBack lee %d nombres:" % len (v), ", ".join (list (v)[:60]))
if any (re.match (r"PAD \d+,EMPTY", n) for n in v): falla ("recien instalada, TalkBack dice que hay un pad vacio")
barras()

for i, n in enumerate (["PAD", "SEQ", "SONG", "MIX", "XY", "SETUP"]):
    if toca (n):
        foto ("%02d-%s" % (i + 2, n.lower())); p = viva (n, p)
        sh ("input keyevent KEYCODE_BACK"); time.sleep (1.2)
        if PKG not in sh ("dumpsys activity activities | grep -m1 -E 'ResumedActivity'"):
            falla (n + ": atras ha sacado de la app en vez de cerrar la ventana"); abre(); p = pid()

if toca ("PLAY"):
    time.sleep (4); foto ("08-suena"); p = viva ("PLAY", p)
    print ("sonido abierto:", sh ("dumpsys media.audio_flinger | grep -c 'Standby: no'"), "salida(s) en marcha")
    DONDE["STOP"] = DONDE["PLAY"]; toca ("STOP"); p = viva ("STOP", p)

sh ("settings put system user_rotation 1"); time.sleep (4); foto ("09-apaisado"); p = viva ("girar", p)
sh ("settings put system user_rotation 0"); time.sleep (4); foto ("10-de-vuelta"); p = viva ("volver a girar", p)

sh ("input keyevent KEYCODE_HOME"); time.sleep (4)
sh ("am start -n " + ACT); time.sleep (4); foto ("11-vuelve"); p = viva ("ir a casa y volver", p)

#  UN AJUSTE DEL TELEFONO NO CIERRA LA APP. JUCE acaba el proceso cuando Android recrea la actividad, y la recrea con todo
#  cambio que el manifiesto no declare (`configChanges`): recien encendido, dos Android de tres la cerraron al abrirla.
PIE = pie()
BOTONES = "com.android.internal.systemui.navbar.threebutton"
for i, (que, pon, quita) in enumerate ((
        ("modo oscuro",    "cmd uimode night yes",                              "cmd uimode night no"),
        ("letra grande",   "settings put system font_scale 1.3",                "settings put system font_scale 1.0"),
        ("letra negrita",  "settings put secure font_weight_adjustment 300",    "settings put secure font_weight_adjustment 0"),
        ("tres botones",   "cmd overlay enable-exclusive --category " + BOTONES, "cmd overlay enable-exclusive --category " + BOTONES.replace ("threebutton", "gestural")))):
    sh (pon); time.sleep (5)
    if que == "tres botones":                         # la barra nueva tarda, y la app vuelve a preguntar cada dos segundos
        for _ in range (15):
            if (pie() or 0) != PIE: break
            time.sleep (2)
        else: print ("   este Android no ha puesto los tres botones")
        time.sleep (6)
    p = viva (que, p)
    if que == "tres botones": nodos(); foto ("11-botones"); barras(); botones ("los tres botones, al ponerlos")
    if que == "tres botones":                         # y abriendola ya con ellos, que es como los tiene quien los usa
        sh ("am force-stop " + PKG); time.sleep (1); abre(); p = pid(); nodos(); foto ("11-botones-abre"); barras()
        botones ("los tres botones, abriendo con ellos")
    sh (quita); time.sleep (4); p = viva ("quitar " + que, p)
    if not p or PKG not in sh ("dumpsys activity activities | grep -m1 -E 'ResumedActivity'"): sh ("am start -n " + ACT); time.sleep (8); p = pid()

#  LA CARCASA CLARA, que es otra app para la hora y la bateria, y girarla: JUCE vuelve a ponerlas a su gusto al girar.
hora ("carcasa oscura")
if toca ("SETUP") and toca ("LOOK") and toca ("PAPER"):
    sh ("input keyevent KEYCODE_BACK"); time.sleep (2); foto ("11-clara"); hora ("carcasa clara")
    sh ("settings put system user_rotation 1"); time.sleep (4); sh ("settings put system user_rotation 0"); time.sleep (4)
    foto ("11-clara-girada"); hora ("carcasa clara, despues de girar"); p = viva ("la carcasa clara", p)

sh ("am force-stop " + PKG); time.sleep (1); abre(); p = pid(); foto ("12-reabre")
hora ("reabierta")
if not p: falla ("no vuelve a arrancar")

cima, sigue = [0], [True]


def mide ():
    while sigue[0]:
        r = re.search (r"TOTAL PSS:\s+(\d+)|TOTAL\s+(\d+)", sh ("dumpsys meminfo " + PKG))
        if r: cima[0] = max (cima[0], int (r[1] or r[2]) // 1024)
        time.sleep (6)


reloj = threading.Thread (target=mide, daemon=True); reloj.start()
sh ("cmd statusbar send-disable-flag home recents statusbar-expansion")     # que aporree la app y no la persiana: ahi cambia de usuario
m = sh ("monkey -p %s -s 7 --throttle 25 --pct-syskeys 0 --pct-appswitch 0 --pct-anyevent 0 "
        "--ignore-crashes --ignore-timeouts --pct-touch 60 --pct-motion 30 --pct-majornav 5 --pct-nav 5 -v 4000" % PKG, t=300)
print ("aporreo:", " ".join (re.findall (r"Events injected: \d+|Monkey finished|Monkey aborted.*", m)) or m[-200:]); sigue[0] = False; sh ("cmd statusbar send-disable-flag none")
print ("memoria en la cima del aporreo: %d MB; el telefono: %s" % (cima[0], sh ("grep -E 'MemTotal|MemAvailable' /proc/meminfo | tr -s ' \\n' ' '"))); time.sleep (3); foto ("13-aporreada")
if re.search (r"(CRASH|NOT RESPONDING): " + re.escape (PKG), m): falla ("el aporreo la tumba")
SALE = True; p = viva ("4000 toques al azar", p)

mem = re.search (r"TOTAL PSS:\s+(\d+)|TOTAL\s+(\d+)", sh ("dumpsys meminfo " + PKG))
if mem: print ("memoria: %d MB" % (int (mem[1] or mem[2]) // 1024))

log = sh ("logcat -d", t=60); open (os.path.join (OUT, "logcat.txt"), "w").write (log)
ya = set()
for l in log.splitlines():
    if l[31:] in ya: continue
    ya.add (l[31:])
    if "FATAL EXCEPTION" in l:                        # de quien es lo dice la linea de despues: el escritorio tambien se cae
        de = re.search (r"^.{0,24}\b%s\b.*AndroidRuntime: Process: (\S+?)," % l.split()[2], log, re.M)
        if de and de[1] != PKG: print ("   se cayo otra app, no esta:", de[1]); continue
    if re.search (r"FATAL EXCEPTION|Fatal signal|ANR in " + re.escape (PKG) + r"|JUCE.*[Aa]ssert", l): falla ("registro: " + l[:200])

if fallos: registro()
print ("VEREDICTO: " + ("OK" if not fallos else "%d fallos" % len (fallos)))
sys.exit (1 if fallos else 0)
