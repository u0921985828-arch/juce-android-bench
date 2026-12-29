#include "Lang.h"
#include "ProjectStore.h"

// ============================================================================
//  The table. One row per string: the key as it is written in the source, then
//  Spanish, English, Chinese and Arabic. An empty cell means "the key already
//  says it in this language".
//
//  Order follows the app, not the alphabet, so a row can be checked against
//  the screen it appears on.
// ============================================================================
namespace
{
    struct Row { const char* key; const char* es; const char* en; const char* zh; const char* ar; };

    // ------------------------------------------------------------------------
    //  EL GLOSARIO DEL ARABE. Un concepto, una palabra; y dos conceptos no
    //  comparten palabra. Se pago: PRESET y AJUSTES eran los dos «إعداد»,
    //  REMUESTREAR y REHACER eran los dos «إعادة», el pad tenia cuatro nombres
    //  -باد, الوسادات (cojines), اللوح (que ademas es el plato)- y el fader era
    //  un cerrojo (مزلاج), el metronomo un acelerador (المسرّع) y la semicorchea
    //  un numero hexadecimal (سُداسية عشرية). Un usuario arabe no distinguia la
    //  pestana de ajustes del selector de presets (auditoria 2026-10, textos
    //  #6, #7, #10 y #11).
    //
    //  Los terminos son los del estudio en arabe -BandLab y los tutoriales de
    //  FL Studio y Ableton-: transliterado donde el estudio lo dice asi (فيدر,
    //  ماستر, راك, ميدي, ريسامبل) y arabe donde hay palabra. Las dos parejas
    //  que comparten raiz se distinguen por el adjetivo: PRESET es siempre
    //  «إعداد مسبق» y AJUSTES «الإعدادات» a secas; NOTA es «نوتة» (la de la
    //  rejilla y el MIDI) y TONO es «نغمة» (la altura). «الرف» a secas era el
    //  RACK y ademas la banda ESTANTE del EQ (رف منخفض): el rack es «الراك».
    //
    //  Tests/lang.py LEE ESTAS LINEAS: la palabra de la derecha de «no:» no
    //  puede salir en ninguna celda ar, y la fila cuya clave nombra el
    //  concepto tiene que llevar la palabra de la izquierda. Una lista, un
    //  dueño: se cambia aqui y el banco cambia de opinion a la vez.
    //
    //    pad          = باد               | no: وسادات الوسائد وسادة اللوح الألواح
    //    mezclador    = المازج            | no: خلاط
    //    rack         = الراك             | no: الرف
    //    ranura       = خانة              | no: فتحة مقاعد المقعد
    //    casilla      = خلية              | no:
    //    efecto       = مؤثر              | no: تأثير
    //    nota         = نوتة              | no:
    //    tono         = نغمة              | no:
    //    carcasa      = الهيكل            | no: أغلفة
    //    envolvente   = الغلاف            | no: المغلف
    //    solo         = منفرد             | no: إفراد لإفراده العزلات
    //    bloque       = الكتلة            | no: البلوك
    //    clip         = مقطع              | no:
    //    preset       = إعداد مسبق        | no:
    //    ajustes      = الإعدادات         | no:
    //    remuestrear  = ريسامبل           | no:
    //    rehacer      = إعادة             | no:
    //    fader        = فيدر              | no: مزلاج منزلق
    //    metronomo    = المترونوم         | no: المسرّع المسرع
    //    semitono     = نصف نغمة          | no:
    //    semicorchea  = نوتة سادسة عشرية  | no: سُداسية سداسية
    //    cuenta atras = العد التنازلي     | no:
    //    compas       = مازورة            | no: الميزان
    // ------------------------------------------------------------------------

    const Row kTable[] =
    {
        // --- The face ------------------------------------------------------
        { "PADS",           "",         "PADS",       "音垫",       "باد" },
        { "SEC",            "",         "SEQ",        "音序器",       "تتابع" },
        { "SONG",           "CANCIÓN",  "SONG",       "歌曲",       "أغنية" },
        { "MIX",            "MEZCLA",   "MIX",        "混音",       "المازج" },
        { "SET",            "AJUSTES",  "SETUP",      "设置",       "إعداد" },
        { "LOAD",           "CARGAR",   "LOAD",       "载入",       "تحميل" },
        { "REC",            "",         "REC",        "录音",       "تسجيل" },
        { "REC ON",         "",         "REC ON",     "录音中", "يسجّل" },
        { "PLAY",           "",         "PLAY",       "播放",       "تشغيل" },
        { "STOP",           "",         "STOP",       "停止",       "إيقاف" },
        { "DESHACER",       "",         "UNDO",       "撤销",       "تراجع" },
        { "REHACER",        "",         "REDO",       "重做",       "إعادة" },
        { "EFECTOS",        "",         "EFFECTS",    "效果",       "مؤثرات" },
        //  En singular es la etiqueta de DESHACER al poner uno en una ranura.
        { "EFECTO",         "",         "EFFECT",     "效果",       "مؤثر" },
        { "CTRL %1",        "",         "CTRL %1",    "旋钮 %1",    "مقبض %1" },
        { "ESPECTRO",       "",         "SPECTRUM",   "频谱",       "الطيف" },
        { "CTRL -> %1",     "",         "CTRL -> %1", "旋钮 -> %1", "المقابض ← %1" },
        { "Pads sensibles a la fuerza del golpe", "",
          "Pads respond to how hard you hit them",
          "打击力度感应已启用",
          "البادات تستجيب لقوة الضربة" },
        { "Sesion recuperada  [%1 sin audio]", "Sesión recuperada  [%1 sin audio]",
          "Session recovered  [%1 without audio]",
          "会话已恢复  [%1 个缺少音频]",
          "استُعيدت الجلسة  [%1 بلا صوت]" },
        // --- GESTOS (la tercera pagina de AJUSTES) --------------------------
        { "GESTOS",             "",  "GESTURES",  "手势",   "إيماءات" },
        //  La pestana donde vive la ayuda entera: la tabla de gestos, el manual
        //  y el tour. Antes se llamaba por la primera de las tres.
        { "AYUDA",              "",  "HELP",      "帮助",   "مساعدة" },
        //  La seccion de AUDIO donde viven CUADRAR, MEDIR y TEST. Estaban
        //  colgando del renglon del titulo, al lado de la x.
        { "PRUEBAS",            "",  "TESTS",     "测试",   "اختبارات" },
        //  La quinta pagina de AJUSTES: el idioma y la carcasa.
        { "ASPECTO",            "",  "LOOK",      "外观",   "المظهر" },
        //  APAGAR EL MOVIMIENTO. Las dos tapas dicen el ESTADO y no un verbo,
        //  que es lo que ya hacen los bancos, las carcasas y la cuenta atras.
        //  Clave propia para las dos: «SI» y «NO» sueltos son de las palabras
        //  que un dia alguien reaprovecha para otra cosa.
        //
        //  Y el sufijo es `|chip` y no `|mov` desde que hay un SEGUNDO cliente
        //  -la fila del MONITOR-: las dos filas dicen exactamente lo mismo
        //  -encendido o apagado- asi que una segunda pareja identica serian dos
        //  filas para una palabra, y el dia que alguien corrigiera el arabe de
        //  una se quedaria la otra. Lo que nombra la clave es lo que la palabra
        //  DICE, no quien la usa.
        { "MOVIMIENTO",         "",  "MOTION",    "动效",   "الحركة" },
        { "SI|chip",            "SÍ",  "ON",        "开",     "تشغيل" },
        { "NO|chip",            "",  "OFF",       "关",     "مطفأ" },
        //  EL MONITOR: oirte por los cascos mientras grabas. Rotulo de seccion
        //  en AJUSTES - AUDIO, al lado de CUENTA. Ver AudioEngine::setMonitor.
        { "MONITOR",            "",  "MONITOR",   "监听",   "المراقبة" },
        { "Monitor encendido",  "",  "Monitor on","监听已开启", "المراقبة مفعلة" },
        { "Monitor apagado",    "",  "Monitor off","监听已关闭","المراقبة معطلة" },
        //  Y la unica de las tres que dice algo que no es un estado: sin cascos
        //  el microfono saliendo por el altavoz es un acople, asi que la guarda
        //  lo impide y hay que decir POR QUE, o se lee como que la app no
        //  responde.
        { "Monitor: hacen falta cascos", "",  "Monitor needs headphones",
                                     "监听需要耳机", "المراقبة تحتاج سماعات" },
        //  Y con unos cascos BLUETOOTH puestos, «hacen falta cascos» se lee
        //  como que la app esta rota: Android da el mismo tipo para unos cascos
        //  y para un altavoz Bluetooth, asi que el monitor no se abre por radio
        //  y hay que decir eso y no lo otro. Ver RutaAudio::esEscuchaPersonal.
        { "Monitor: por radio no, puede acoplar", "", "Monitor off over wireless: feedback risk",
                                     "无线下不开监听：可能啸叫", "لا مراقبة عبر اللاسلكي: خطر صفير" },
        { "La cara se mueve",   "",  "The face moves", "界面会动",
                                     "الواجهة تتحرك" },
        { "La cara esta quieta","La cara está quieta",  "The face is still", "界面静止",
                                     "الواجهة ساكنة" },
        //  DIECISEIS NIVELES: el pad elegido tocado a dieciseis fuerzas.
        { "16 NIVELES",         "",  "16 LEVELS", "16级",   "16 مستوى" },
        { "16 NIVELES: PAD %1", "",  "16 LEVELS: PAD %1", "16级: 音垫 %1", "16 مستوى: باد %1" },
        { "16 NIVELES OFF",     "16 NIVELES apagado",  "16 LEVELS OFF", "16级 关闭", "16 مستوى مغلق" },
        { "PAD %1 - nivel %2",  "PAD %1 · nivel %2",  "PAD %1 · level %2", "音垫 %1 · 级 %2", "باد %1 · مستوى %2" },
        //  VOLVER lleva clave propia y no reaprovecha ATRAS por la misma razon
        //  por la que TOUR ATRAS la lleva: ATRAS es la herramienta que desplaza
        //  el patron, y en chino dice "mover". Una clave que se reaprovecha por
        //  parecerse en espanol sale mal en las otras tres.
        { "ANCHO",       "",  "WIDTH",      "宽度",   "العرض" },
        { "Elige el pad arriba y el instrumento abajo. Va al pad %1.", "",
          "Pick the pad above and the instrument below. It goes to pad %1.",
          "上方选择音垫，下方选择乐器。放入音垫 %1。",
          "اختر الباد في الأعلى والآلة في الأسفل. ينتقل إلى باد %1." },
        { "PRESETS",     "",  "PRESETS",    "预设",   "إعدادات مسبقة" },
        //  Lo que la ficha de un efecto ensena cuando lo que suena ya no es
        //  ningun preset: se ha movido un mando. Ver FxPresets.h — un rotulo
        //  que dice «PLACA» con el audio cambiado miente.
        { "MOVIDO",      "A MANO",  "EDITED",     "已改",   "معدّل" },
        //  Lo que DESHACER dice que va a deshacer al poner un preset.
        { "PRESET",      "",  "PRESET",     "预设",   "إعداد مسبق" },
        { "Preset guardado", "", "Preset saved", "预设已保存", "تم حفظ الإعداد المسبق" },
        { "OCT",         "",  "OCT",        "八度",   "أوكتاف" },
        { "INSTRUMENTO", "",  "INSTRUMENT", "乐器",   "آلة" },
        //  LAS VEINTICUATRO FAMILIAS DE Sintes.h. Son nombres COMUNES -una familia
        //  de instrumentos, no un modelo- asi que se traducen, igual que se
        //  traducen ACUSTICA, MAQUINA, TEXTURA y TONOS. Lo que no se traduce es
        //  el nombre de cada preset: "RHODES" o "SAW BS" son nombres propios de
        //  un sonido, y ademas serian 384 filas.
        { "BAJOS",       "",  "BASSES",     "贝斯",   "باس" },
        { "SUBS",        "",  "SUB BASS",   "超低音", "سب باس" },
        { "PIANO ELEC",  "",  "E.PIANO",    "电钢琴", "بيانو كهربائي" },
        { "ORGANOS",     "ÓRGANOS",  "ORGANS",     "风琴",   "أرغن" },
        { "CUERDAS",     "",  "STRINGS",    "弦乐",   "وتريات" },
        { "COLCHONES",   "",  "SYNTH PAD",  "铺底",   "خلفيات" },
        { "PLUCKS",      "",  "PLUCK SYN",  "拨弦",   "نقر" },
        { "CAMPANAS",    "",  "BELLS",      "钟琴",   "أجراس" },
        { "METALES",     "",  "BRASS",      "铜管",   "نحاسيات" },
        { "LEADS",       "",  "LEAD SYN",   "主音",   "ليد" },
        { "COROS",       "",  "CHOIRS",     "人声",   "كورال" },
        { "CUERDA PULS", "",  "PLUCKED",    "弹拨",   "أوتار منقورة" },
        { "MAZOS",       "",  "MALLETS",    "打击音", "مطارق" },
        { "CLAVES",      "",  "CLAVS",      "击弦",   "كلاف" },
        { "VIENTOS",     "",  "WINDS",      "管乐",   "نفخ" },
        { "ARPAS",       "",  "HARPS",      "竖琴",   "قيثارة" },
        //  Y LAS OCHO NUEVAS, dos por categoria. Mismo criterio que las
        //  dieciseis de arriba: el nombre de la FAMILIA se traduce -es un
        //  nombre comun- y el de cada preset no.
        { "FM",          "",  "FM",         "调频",   "إف إم" },
        { "SYNC",        "",  "SYNC",       "同步",   "مزامنة" },
        { "PIANOS",      "",  "PIANOS",     "钢琴",   "بيانو" },
        { "ACORDEON",    "ACORDEÓN",  "ACCORDION",  "手风琴", "أكورديون" },
        { "SITAR",       "",  "SITAR",      "西塔琴", "سيتار" },
        { "CELLOS",      "",  "CELLOS",     "大提琴", "تشيلو" },
        { "CANAS",       "CAÑAS",  "REEDS",      "簧管",   "مزامير" },
        { "TUBOS",       "",  "PIPES",      "管风琴", "أنابيب" },
        //  Y el nombre del pack, que tampoco se traduce por lo mismo que ZATI:
        //  es como se llama, no lo que es.
        { "SINTES",      "",  "SINTES",     "SINTES", "SINTES" },
        { "Toca un preset y va al pad %1. Se toca con el PIANO.", "",
          "Tap a preset and it goes to pad %1. Play it with the PIANO.",
          "点击预设即可放入音垫 %1，用钢琴卷帘演奏。",
          "المس إعدادا مسبقا فينتقل إلى باد %1. يعزف بالبيانو." },
        { "Toca un preset. Se toca con el PIANO.", "",
          "Tap a preset. Play it with the PIANO.",
          "点击预设。用钢琴卷帘演奏。",
          "المس إعدادا مسبقا. يعزف بالبيانو." },
        { "CARCASA",            "",  "SKIN",      "外壳",   "الهيكل" },
        //  Los nombres de las cuatro carcasas, para las tapas de CARCASA en
        //  AJUSTES - ASPECTO. La clave es lo que devuelve
        //  `ZatiColours::skinName`, en el mismo orden que alli.
        { "PAPEL",              "",  "PAPER",     "纸",     "ورق" },
        { "GRAFITO",            "",  "GRAPHITE",  "石墨",   "غرافيت" },
        { "ACERO",              "",  "STEEL",     "钢",     "فولاذ" },
        { "LACA",               "",  "LACQUER",   "漆",     "ورنيش" },
        //  El rotulo del campo del nombre en el selector de ficheros, en lugar
        //  del «file:» que pone JUCE.
        { "MANTEN UN PAD",      "MANTÉN UN PAD",  "HOLD A PAD",
                                     "长按音垫", "اضغط بادًا مطولًا" },
        //  «SIN SONAR» ERA VERDAD Y DEJO DE SERLO, y la fila se quedo.
        //
        //  El pad dispara al APOYAR desde que se midio que el `onClick` le
        //  sumaba al golpe todo el tiempo del dedo (ver `PadButton.h`), asi que
        //  mantener suena SIEMPRE: el `onHold` llega 420 ms despues y solo abre
        //  la ficha. La pagina que existe para decir la verdad sobre los gestos
        //  llevaba tres tandas diciendo lo contrario de lo que hace la maquina.
        //  El tour ya lo decia bien -«toca uno y suena; mantenlo pulsado y se
        //  abre todo lo que se le puede hacer»- o sea que el modelo estaba
        //  dentro de la propia app.
        { "suena y abre su ficha", "",
                                     "plays, and opens its sheet",
                                     "发声并打开它的面板",
                                     "يعزف ويفتح لوحته" },
        { "MANTEN UN EFECTO",   "MANTÉN UN EFECTO",  "HOLD AN EFFECT",
                                     "长按效果", "اضغط مؤثرًا مطولًا" },
        { "coge los mandos sin apagarlo", "",
                                     "takes the knobs without switching it off",
                                     "接管旋钮而不关闭它",
                                     "يأخذ المقابض دون إيقافه" },
        { "MANTEN CARGAR",      "MANTÉN CARGAR",  "HOLD LOAD",
                                     "长按载入", "اضغط تحميل مطولًا" },
        { "abre la biblioteca en el pad elegido", "",
                                     "opens the library on the selected pad",
                                     "在所选音垫上打开素材库",
                                     "يفتح المكتبة على الباد المحدد" },
        { "MANTEN PLAY",        "MANTÉN PLAY",  "HOLD PLAY",
                                     "长按播放", "اضغط تشغيل مطولًا" },
        //  Y «TODO LO QUE SUENE» TAMPOCO ERA VERDAD. `postPanic` mata las
        //  VOCES (`AudioEngine.cpp`, `for (auto& v : voices) v.kill()`), y el
        //  delay y la reverb son buses realimentados con estado propio: sus
        //  colas siguen sonando su decaimiento. Se dice lo que corta y no se
        //  toca el motor - cortar una cola de reverb en seco es otro
        //  instrumento, y no hay ninguna medida que lo pida.
        { "para y corta todos los pads", "",
                                     "stops and cuts every pad",
                                     "停止并切断所有音垫",
                                     "يوقف ويقطع كل البادات" },
        { "ARRASTRA LA PANTALLA", "", "DRAG THE SCREEN",
                                     "拖动屏幕", "اسحب الشاشة" },
        //  Y AQUI EL INGLES DECIA OTRA COSA QUE EL ESPAÑOL: «changes pattern
        //  BANK». El gesto mueve `selectedPattern` por `patternSlider`, o sea
        //  el PATRON; un banco es otra cosa y en esta app son A B C D. El chino
        //  y el arabe ya decian patron.
        { "cambia de patron",   "cambia de patrón",  "changes pattern",
                                     "切换乐句", "يغيّر النمط" },
        //  Y LOS DOS QUE FALTABAN. Esta pagina existe para que un gesto que no
        //  deja marca en la cara se pueda descubrir sin tocarlo por casualidad,
        //  y dos entraron en tandas posteriores sin fila: SOLO mantenido limpia
        //  los solos y AUTO mantenido vacia la automatizacion. Las dos son
        //  «mantener para deshacer lo que no se deshace tocando otra vez», que
        //  es la mitad de por que la lista existe.
        { "MANTEN SOLO",        "MANTÉN SOLO",  "HOLD SOLO",
                                     "长按独奏", "اضغط منفرد مطولًا" },
        { "quita todos los solos", "",
                                     "clears every solo",
                                     "清除所有独奏",
                                     "يلغي كل المنفردات" },
        { "MANTEN AUTO",        "MANTÉN AUTO",  "HOLD AUTO",
                                     "长按自动化", "اضغط أتمتة مطولًا" },
        { "vacia la automatizacion", "vacía la automatización",
                                     "empties the automation",
                                     "清空自动化",
                                     "يفرغ الأتمتة" },
        //  Y EL NOVENO, que es el de esta tanda. Del telefono: «hay que
        //  mejorar el tema de los presets para los efectos, porque no esta muy
        //  accesible o legible que digamos». La puerta nueva -mantener el
        //  canalon de una fila del rack- es un gesto que no deja marca en la
        //  cara, que es exactamente para lo que esta pagina existe: sin fila
        //  aqui, la unica forma de encontrarlo es tropezarse con el.
        { "MANTEN UNA RANURA DEL RACK", "MANTÉN UNA RANURA DEL RACK", "HOLD A RACK SLOT",
                                     "长按机架槽位", "اضغط خانة الراك مطولًا" },
        { "abre los presets de ese efecto", "",
                                     "opens that effect's presets",
                                     "打开该效果的预设",
                                     "يفتح الإعدادات المسبقة لذلك المؤثر" },
        { "DOBLE TOQUE EN UN CLIP", "", "DOUBLE-TAP A CLIP",
                                     "双击片段", "انقر المقطع نقرًا مزدوجًا" },
        { "abre CORTAR con su sonido", "",
                                     "opens CUT with its sound",
                                     "用它的声音打开切片",
                                     "يفتح القص بصوته" },
        { "MANTEN AL TEMPO",    "MANTÉN AL TEMPO", "HOLD SYNC",
                                     "长按同步", "اضغط مزامنة مطولًا" },
        { "dobla o parte sus tiempos", "",
                                     "doubles or halves its beats",
                                     "拍数加倍或减半", "يضاعف نبضاته أو ينصفها" },
        { "ARRASTRA CON LA LUPA", "", "DRAG WITH THE ZOOM",
                                     "用缩放工具拖动", "اسحب بأداة التكبير" },
        { "acerca ese tramo; un toque vuelve", "",
                                     "zooms that range; a tap goes back",
                                     "放大该区段；轻点返回",
                                     "يقرّب ذلك المقطع؛ نقرة واحدة تعيده" },
        { "Todo parado",        "",  "Everything stopped",
                                     "全部停止", "توقف كل شيء" },

        { "Bajando un momento por un aviso del sistema", "",
          "Turning down for a system alert",
          "系统提示音，暂时降低音量",
          "خفض الصوت مؤقتًا لتنبيه من النظام" },
        { "%1 OFF - manten pulsado para ajustar sin apagar", "%1 apagado · mantén pulsado para ajustar sin apagar",
          "%1 OFF · hold to tune it without switching it off",
          "%1 已关闭 · 长按可在不关闭的情况下调节",
          "المؤثر %1 متوقف · اضغط مطولًا للضبط دون الإيقاف" },
        { "TEST",           "PRUEBA",         "TEST",       "测试",       "اختبار" },
        { "MEDIR",          "",         "MEASURE",    "测量",       "قياس" },
        { "CUADRAR",        "",         "QUANT",      "对齐",       "ضبط" },   // abreviado: QUANTISE no cabe en la tapa del Fold
        { "Los pads suenan cuadrados al paso", "", "Pads now land on the step",
                                        "音垫将对齐到步", "البادات تنضبط على الخطوة" },
        { "Los pads suenan cuando los tocas", "", "Pads sound the moment you hit them",
                                        "音垫在触碰瞬间发声", "البادات تصدر عند اللمس" },
        { "elige uno de la lista", "",   "pick one from the list", "从列表中选一个", "اختر واحدًا من القائمة" },
        { "OUT",            "SALIDA",         "OUT",        "输出",       "خرج" },

        // --- PADS sheet ----------------------------------------------------
        { "SONIDO",         "",         "SOUND",      "声音",       "الصوت" },
        { "RECORTE",        "",         "TRIM",       "裁剪",       "القص" },
        { "EL PAD",         "",         "THE PAD",    "此音垫", "الباد" },
        { "PITCH",          "AFINAR",         "PITCH",      "音高",       "الطبقة" },
        { "FINO",           "",         "FINE",       "微调",       "دقيق" },
        //  Era VOLUME y ahora es GANANCIA, porque el mando dejo de ser una
        //  proporcion de 0 a 100 y paso a ser decibelios con +12 de margen.
        { "GANANCIA",       "",         "GAIN",       "增益",       "الكسب" },
        { "NORMALIZAR",     "",         "NORMALIZE",  "标准化",     "توحيد" },
        { "El pad %1 no tiene sonido", "", "Pad %1 has no sound",
                                        "音垫 %1 没有声音", "الباد %1 بلا صوت" },
        { "El recorte esta en silencio", "El recorte está en silencio", "The trimmed part is silent",
                                        "所裁剪的部分是静音的", "الجزء المقصوص صامت" },
        { "Pico a -0.3 dBFS con %1", "", "Peak at -0.3 dBFS with %1",
                                        "峰值 -0.3 dBFS，增益 %1", "الذروة عند -0.3 dB بـ %1" },
        { "GANANCIA al tope: %1", "",   "GAIN maxed out: %1",
                                        "增益已到上限：%1", "الكسب في أقصاه: %1" },
        { "Ganancia",       "",         "Gain",       "增益",       "الكسب" },
        { "decibelios",     "",         "decibels",   "分贝",       "ديسيبل" },
        { "PAN",            "",         "PAN",        "声像",       "الاتزان" },
        { "ATTACK",         "ATAQUE",   "ATTACK",     "起音",       "الهجوم" },
        { "RELEASE",        "SUELTA",   "RELEASE",    "释音",       "التلاشي" },
        { "CHOKE",          "GRUPO",         "CHOKE",      "组切",       "الخنق" },
        { "CORTE|filtro",   "",         "CUTOFF",     "截止",       "القطع" },
        { "COMO",           "CÓMO",         "HOW",        "方式",       "الطريقة" },
        { "IGUALES",        "",         "EVEN",       "均分",       "متساوٍ" },
        { "GOLPES",         "",         "HITS",       "打点",       "الضربات" },
        { "TROZOS (como mucho)", "",    "SLICES (max)", "片段（最多）", "مقاطع (بحد أقصى)" },
        { "%1 golpes encontrados", "",  "%1 hits found", "找到 %1 个打点", "عُثر على %1 ضربة" },
        { "no hay golpes que separar aqui", "no hay golpes que separar aquí",
          "no separate hits in here", "这里没有可分离的打点",
          "لا توجد ضربات منفصلة هنا" },
        { "Cortado en %1 golpes - DESHACER para volver", "Cortado en %1 golpes · DESHACER para volver",
          "Chopped into %1 hits · UNDO to go back", "已按 %1 个打点切分 · 撤销可还原",
          "قُطّع إلى %1 ضربة · تراجع للعودة" },
        { "RESON",          "RESO",         "RESO",       "共振",       "الرنين" },
        { "ABIERTO",        "",         "OPEN",       "开",         "مفتوح" },
        { "SUAVE IN",       "",         "FADE IN",    "淡入",       "تلاشٍ داخل" },
        { "SUAVE OUT",      "",         "FADE OUT",   "淡出",       "تلاشٍ خارج" },
        { "SECO",           "",         "HARD",       "硬切",       "حاد" },
        { "DOBLAR",         "",         "DOUBLE",     "加倍",       "مضاعفة" },
        { "Cancion doblada a %1 compases", "Canción doblada a %1 compases",
          "Song doubled to %1 bars", "歌曲已加倍为 %1 小节",
          "تضاعفت الأغنية إلى %1 مازورة" },
        { "La cancion ya no cabe doblada", "La canción ya no cabe doblada",
          "The song will not fit doubled", "歌曲加倍后放不下",
          "الأغنية لا تتسع بعد المضاعفة" },
        //  Las tres herramientas del patron, en la pagina PASO. Ver patLeftBtn.
        { "DESPLAZAR",      "",         "NUDGE",      "位移",       "إزاحة" },
        { "ATRAS",          "ATRÁS",         "BACK",       "前移",       "للخلف" },
        { "ADELANTE",       "",         "FWD",        "后移",       "للأمام" },
        { "Patron un paso a la derecha", "Patrón un paso a la derecha",
          "Pattern nudged one step right", "乐句右移一步",
          "أُزيح النمط خطوة إلى اليمين" },
        { "Patron un paso a la izquierda", "Patrón un paso a la izquierda",
          "Pattern nudged one step left", "乐句左移一步",
          "أُزيح النمط خطوة إلى اليسار" },
        { "Patron doblado a %1 pasos", "Patrón doblado a %1 pasos",
          "Pattern doubled to %1 steps", "乐句已加倍为 %1 步",
          "تضاعف النمط إلى %1 خطوة" },
        { "El patron ya no cabe doblado", "El patrón ya no cabe doblado",
          "The pattern will not fit doubled", "乐句加倍后放不下",
          "النمط لا يتسع بعد المضاعفة" },
        //  Las herramientas de arreglo de la ficha CANCION. Ver songCursor.
        { "INSERTAR",       "",         "INSERT",     "插入",       "إدراج" },
        //  ACORTAR y no CORTAR: la fila CORTAR ya existe y dice CHOP, que es
        //  trocear una muestra. Un bloque no se trocea, se acorta.
        { "ACORTAR",        "",         "SHORTEN",    "缩短",       "تقصير" },
        //  El piano roll. Ver PianoRoll.h.
        { "PIANO",          "",         "PIANO",      "钢琴",       "بيانو" },
        //  Las dos que faltaban del editor de patrones. Ver humanizePattern.
        { "HUMANIZAR",      "",         "HUMANIZE",   "人性化",     "أنسنة" },
        { "SEGUIR",         "",         "FOLLOW",     "跟随",       "تتبع" },
        { "Humanizados %1 golpes", "",
          "Humanised %1 hits", "已人性化 %1 个打点",
          "أُنسنت %1 ضربة" },
        { "La vista sigue al compas que suena", "La vista sigue al compás que suena",
          "The view follows the playing bar", "视图跟随播放的小节",
          "العرض يتبع المازورة التي تُعزف" },
        { "La vista se queda donde la dejes", "",
          "The view stays where you leave it", "视图保持不动",
          "يبقى العرض حيث تتركه" },
        { "OCTAVA",         "",         "OCTAVE",     "八度",       "أوكتاف" },
        { "PAD",            "",         "PAD",        "音垫",       "باد" },
        { "Android la cerro la vez anterior: %1", "Android la cerró la vez anterior: %1",
          "Android closed it last time: %1", "上次被安卓关闭：%1",
          "أغلقه أندرويد آخر مرة: %1" },
        { "toca el teclado para oir, la rejilla para escribir", "toca el teclado para oír, la rejilla para escribir",
          "tap the keys to hear, the grid to write",
          "点击琴键试听，点击网格书写",
          "المس المفاتيح للسماع والشبكة للكتابة" },
        { "Un paso admite %1 notas", "",
          "A step holds %1 notes", "每步最多 %1 个音",
          "الخطوة تتسع لـ %1 نوتات" },
        { "ALARGAR",        "",         "EXTEND",     "延长",       "إطالة" },
        { "Bloque de %1 compases", "",
          "Block is %1 bars", "块为 %1 小节",
          "الكتلة %1 مازورة" },
        { "No hay ningun bloque en este compas", "No hay ningún bloque en este compás",
          "There is no block on this bar", "此小节没有块",
          "لا توجد كتلة في هذه المازورة" },
        { "El bloque no puede medir eso", "",
          "The block cannot be that long", "块无法达到该长度",
          "لا يمكن للكتلة أن تبلغ ذلك" },
        { "El compas siguiente ya esta ocupado", "El compás siguiente ya está ocupado",
          "The next bar is already taken", "下一小节已被占用",
          "المازورة التالية مشغولة" },
        //  El rotulo del deshacer, que no es ninguna tapa: la barra de estado
        //  dice "Deshecho: MOVER" y esa palabra tambien se lee.
        { "MOVER",          "",         "MOVE",       "移动",       "نقل" },
        { "Compas movido al %1", "Compás movido al %1",
          "Bar moved to %1", "小节已移到 %1",
          "نُقلت المازورة إلى %1" },
        { "El compas ya esta en el borde", "El compás ya está en el borde",
          "The bar is already at the edge", "小节已在边缘",
          "المازورة عند الحافة بالفعل" },
        { "QUITAR",         "",         "REMOVE",     "删除",       "حذف" },
        { "Compas metido en %1", "Compás metido en %1",
          "Bar inserted at %1", "已在 %1 插入小节",
          "أُدرجت مازورة عند %1" },
        { "Compas %1 quitado", "Compás %1 quitado",
          "Bar %1 removed", "已删除第 %1 小节",
          "حُذفت المازورة %1" },
        { "Compas %1 copiado", "Compás %1 copiado",
          "Bar %1 copied", "已复制第 %1 小节",
          "نُسخت المازورة %1" },
        { "Pegado en el compas %1", "Pegado en el compás %1",
          "Pasted at bar %1", "已粘贴到第 %1 小节",
          "لُصق عند المازورة %1" },
        { "No hay ningun compas copiado", "No hay ningún compás copiado",
          "No bar has been copied", "尚未复制任何小节",
          "لم تُنسخ أي مازورة" },
        { "La cancion ya esta en su maximo", "La canción ya está en su máximo",
          "The song is already at its maximum", "歌曲已达最大长度",
          "الأغنية بلغت حدها الأقصى" },
        { "Una cancion no puede quedarse sin compases", "Una canción no puede quedarse sin compases",
          "A song cannot be left with no bars", "歌曲不能没有小节",
          "لا يمكن أن تبقى الأغنية بلا مازورات" },
        { "Bucle en los compases %1 a %2", "",
          "Looping bars %1 to %2", "循环第 %1 至 %2 小节",
          "تكرار المازورات %1 إلى %2" },
        { "Bucle quitado", "",
          "Loop cleared", "已取消循环",
          "أُلغي التكرار" },
        { "Carril %1 en silencio", "",
          "Lane %1 muted", "轨道 %1 已静音",
          "المسار %1 صامت" },
        { "Carril %1 suena", "",
          "Lane %1 unmuted", "轨道 %1 已取消静音",
          "المسار %1 يعمل" },
        { "Audio entrecortado - buffer a %1 muestras", "Audio entrecortado · búfer a %1 muestras",
          "Audio glitching · buffer raised to %1 samples", "音频断续 · 缓冲区提高到 %1 采样",
          "صوت متقطع · رفع المخزن إلى %1 عينة" },
        //  Y LA VUELTA, que hasta hoy no existia: el buffer subia y no bajaba
        //  nunca. Ver checkXRuns.
        { "Audio limpio - buffer a %1 muestras", "Audio limpio · búfer a %1 muestras",
          "Audio clean · buffer lowered to %1 samples", "音频干净 · 缓冲区降到 %1 采样",
          "صوت نظيف · خفض المخزن إلى %1 عينة" },
        { "MODO",           "",         "MODE",       "模式",       "الوضع" },
        { "CINTA",          "",         "TAPE",       "磁带",       "شريط" },
        { "TONO",           "",         "TONE",       "变调",       "نغمة" },
        { "START",          "INICIO",   "START",      "起点",       "البداية" },
        { "INICIO|paso",    "INICIO",   "START",      "起点",       "البداية" },
        { "END",            "FIN",      "END",        "终点",       "النهاية" },
        { "REV|reverso",    "REV",      "REV",        "倒放",       "عكس" },
        { "LOOP",           "BUCLE",    "LOOP",       "循环",       "تكرار" },
        { "AUTOCUT",        "",         "AUTOCUT",    "自切",       "قطع تلقائي" },
        { "BOMBEO",         "",         "DUCK",       "闪避",       "خفض" },
        { "El pad %1 hace bombear al resto", "", "Pad %1 now ducks everything else",
                                        "音垫 %1 将压低其他声音", "الباد %1 يخفض الباقي" },
        { "Bombeo apagado", "",         "Duck off",   "闪避已关闭", "الخفض متوقف" },
        //  Los rotulos de la segunda pagina de la ficha del pad.
        { "CORTE",          "",         "CUT",        "切断",       "القطع" },
        { "FUENTE",         "",         "SOURCE",     "来源",       "المصدر" },
        { "Envio a %1",     "Envío a %1",         "Send to %1", "发送到 %1",  "إرسال إلى %1" },
        { "QUITAR RUIDO",   "",         "DENOISE",    "降噪",       "إزالة الضجيج" },
        //  RECORTAR: tira lo que queda fuera de las asas y deja el trozo.
        //  Verbo y no sustantivo, como las demas de esta fila -REV, BUCLE-, y
        //  distinto de «RECORTE», que es como este fichero llama al TROZO que
        //  las asas marcan: la tapa hace, el nombre describe.
        { "RECORTAR",       "",         "CROP",       "裁剪",       "اقتصاص" },
        { "Un instrumento son diez zonas: no se puede recortar", "",
          "An instrument is ten zones: it cannot be cropped",
          "乐器由十个音区组成：无法裁剪",
          "الآلة عشر مناطق: لا يمكن اقتصاصها" },
        { "El recorte es la muestra entera: no hay nada que tirar", "",
          "The trim is the whole sample: there is nothing to drop",
          "裁剪范围就是整个样本：没有可丢弃的部分",
          "الاقتصاص هو العينة كاملة: لا شيء لحذفه" },
        { "Recortado a %1 de %2 muestras", "",
          "Cropped to %1 of %2 samples",
          "已裁剪为 %2 中的 %1 个采样",
          "اقتُصّت إلى %1 من %2 عينة" },
        { "La muestra es demasiado corta para medir el ruido", "",
          "The sample is too short to measure the noise",
          "样本太短，无法测量噪声",
          "العينة أقصر من أن يُقاس ضجيجها" },
        { "Ruido fuera - baja %1 dB y se recupera %2 dB", "Ruido fuera · baja %1 dB y se recupera %2 dB",
          "Noise gone · down %1 dB, %2 dB recovered",
          "噪声已去除 · 降低 %1 dB，恢复 %2 dB",
          "أُزيل الضجيج · انخفض %1 dB واستُعيد %2 dB" },
        //  Los partes de la exportacion. Se escriben en un hilo de fondo y se
        //  leen en la barra de estado: eran castellano en las cuatro
        //  compilaciones, y lang.py no podia verlos porque no pasaban por T().
        { "Nada que exportar: no hay pasos con sonido", "",
          "Nothing to export: no steps with sound",
          "无可导出：没有带声音的步", "لا شيء للتصدير: لا خطوات بصوت" },
        { "No se pudo crear %1", "",     "Could not create %1",
          "无法创建 %1", "تعذر إنشاء %1" },
        { "Sin memoria para %1 s", "",   "Not enough memory for %1 s",
          "内存不足，无法容纳 %1 秒", "لا ذاكرة تكفي لـ %1 ثانية" },
        { "No se pudo escribir %1", "",  "Could not write %1",
          "无法写入 %1", "تعذرت الكتابة في %1" },
        { "Cancelado",      "",         "Cancelled",  "已取消",     "أُلغي" },
        { "%1 archivo, %2 s", "",       "%1 file, %2 s",
          "%1 个文件，%2 秒", "%1 ملف، %2 ثانية" },
        { "%1 archivos, %2 s", "",      "%1 files, %2 s",
          "%1 个文件，%2 秒", "الملفات: %1، %2 ثانية" },
        { "%1 LUFS", "", "%1 LUFS", "%1 LUFS", "%1 LUFS" },
        { "(bajado %1 dB para no saturar)", "", "(lowered %1 dB to avoid clipping)",
          "（降低 %1 dB 以避免削波）", "(خُفض %1 dB لتفادي القص)" },
        //  Las pistas de los pads que no suenan no se escriben (feria
        //  2026-10, J2: 52 ficheros de silencio), y el parte lo dice.
        { "(%1 pads mudos sin fichero)", "", "(%1 silent pads skipped)",
          "（跳过 %1 个无声音垫）", "(تُخطي %1 باد صامت)" },
        { "Quitando ruido...", "",      "Removing noise...",
                                        "正在降噪...", "جارٍ إزالة الضجيج..." },
        { "El pad cambio mientras se limpiaba", "El pad cambió mientras se limpiaba", "The pad changed while it was being cleaned",
                                        "清理期间该音垫已更改", "تغيّر الباد أثناء التنقية" },
        // --- El manual, dentro de la app -----------------------------------
        //  EL NUMERO SE INTERPOLA. La fila decia «ocho» en los cuatro idiomas
        //  con una tabla de diez capitulos: una cifra escrita dentro de una
        //  frase traducida es la unica constante que no se puede contrastar
        //  leyendo el codigo. Ver paintManualSheetContent.
        { "lo que hay que saber, en %1 capitulos", "lo que hay que saber, en %1 capítulos",
          "what you need to know, in %1 chapters",
          "%1 章要点", "ما يلزم معرفته · الفصول: %1" },
        { "EMPEZAR", "",
          "GETTING STARTED",
          "开始", "البداية" },
        { "CARGAR y luego un pad abre la biblioteca en ese pad", "",
          "LOAD then a pad opens the library on that pad",
          "先按载入再按音垫，即在该音垫上打开素材库", "اضغط تحميل ثم بادًا لفتح المكتبة على ذلك الباد" },
        { "Un toque toca; una pulsacion larga configura", "Un toque toca; una pulsación larga configura",
          "A tap plays; a long press configures",
          "轻触发声，长按设置", "النقر يعزف، والضغط المطول يضبط" },
        //  La misma correccion que la fila de GESTOS, y en la misma tanda: el
        //  manual y la ficha decian los dos «sin sonar» y el pad dispara al
        //  apoyar. Dos sitios con la misma frase falsa son dos sitios.
        { "Manten un pad para abrir su ficha: el golpe suena igual", "Mantén un pad para abrir su ficha: el golpe suena igual",
          "Hold a pad to open its settings: the hit still sounds",
          "长按音垫打开其设置：这一击仍会发声", "اضغط بادًا مطولًا لفتح إعداداته: تُسمع الضربة كذلك" },
        //  Y LA EXCEPCION SE RETIRA, porque dejo de haberla. Esta linea decia
        //  que en un pad con instrumento mantener es tocar y que ahi la ficha
        //  se abre por la pestaña PAD: era verdad mientras `PadButton` no
        //  arrancaba el temporizador en modo tecla, y llego del telefono que
        //  «no es la misma logica». Ahora los dieciseis pads hacen lo mismo, y
        //  lo que la linea dice es lo unico que cambia: la nota no se corta.
        //  Con la CLAVE cambiada a la vez que el texto, que es el fallo que
        //  `lang.py` ya cazo cuatro veces en este mismo fichero.
        { "En un pad con instrumento, mantener suena hasta que levantas el dedo", "",
          "On an instrument pad, holding sounds until you lift your finger",
          "在乐器音垫上，长按会一直发声直到抬起手指",
          "في باد الآلة، الضغط المطول يظل يعزف حتى ترفع إصبعك" },
        { "PADS Y BANCOS", "",
          "PADS AND BANKS",
          "音垫与音色库", "البادات والبنوك" },
        { "Cuatro bancos de dieciseis pads: los otros 48 siguen sonando", "Cuatro bancos de dieciséis pads: los otros 48 siguen sonando",
          "Four banks of sixteen: the other 48 keep sounding",
          "四个音色库各十六个音垫，其余 48 个继续发声", "أربعة بنوك من ستة عشر بادًا: الباقي 48 يستمر في الصوت" },
        //  ESTA LINEA PROMETIA UN GESTO QUE NO EXISTE. `PadButton::mouseDrag`
        //  solo cancela el temporizador de mantener: arrastrar la rejilla no
        //  cambia de banco ni de nada. El unico arrastre de la cara vive en el
        //  cristal y cambia de PATRON, que es lo que dice la ficha GESTOS.
        { "Toca A, B, C o D para cambiar de banco", "",
          "Tap A, B, C or D to change bank",
          "点击 A、B、C 或 D 切换音色库", "المس A أو B أو C أو D لتغيير البنك" },
        { "El color de un pad lo acompana en la onda y en la rejilla", "El color de un pad lo acompaña en la onda y en la rejilla",
          "A pad's colour follows it into the wave and the grid",
          "音垫的颜色会带到波形与网格中", "لون الباد يرافقه في الموجة والشبكة" },
        { "CARGAR KIT reparte una carpeta entera por los pads", "",
          "LOAD KIT spreads a whole folder across the pads",
          "载入套件会把整个文件夹分配到各音垫", "تحميل الطقم يوزّع مجلدًا كاملًا على البادات" },
        { "Lo que grabes cae en el banco de tomas, que eliges en AJUSTES", "",
                                        "Takes land in the takes bank, which you pick in SETUP",
                                        "录音会进入你在设置里选择的录音音色库",
                                        "تذهب التسجيلات إلى بنك التسجيلات الذي تختاره في الإعدادات" },
        { "Arrastra las asas para mover el inicio y el fin", "",
          "Drag the handles to move start and end",
          "拖动手柄可移动起点和终点", "اسحب المقبضين لتحريك البداية والنهاية" },
        { "Toca la onda en medio y suena desde ahi", "Toca la onda en medio y suena desde ahí",
          "Tap the wave in open water and it plays from there",
          "轻触波形中部即从该处播放", "انقر وسط الموجة ليعزف من هناك" },
        { "Pellizca para ampliar hasta x128; arrastra para mover la vista", "",
          "Pinch to zoom up to x128; drag to move the view",
          "双指捏合可放大至 x128，拖动可移动视图", "اقرص للتكبير حتى x128، واسحب لتحريك العرض" },
        { "El zoom se centra en el recorte, no en donde estas mirando", "El zoom se centra en el recorte, no en donde estás mirando",
          "Zoom centres on the trim, not on where you were looking",
          "缩放以裁剪区为中心，而非当前视野", "التكبير يتمركز على القص لا على موضع نظرك" },
        { "SONIDO DEL PAD", "",
          "THE PAD'S SOUND",
          "音垫的声音", "صوت الباد" },
        { "CINTA afina cambiando la duracion; TONO la mantiene", "CINTA afina cambiando la duración; TONO la mantiene",
          "TAPE tunes by changing the length; TONE keeps it",
          "磁带模式改变时长来变调，变调模式保持时长", "الشريط يغيّر المدة عند التنغيم، والنغمة تحافظ عليها" },
        { "La ganancia va en decibelios, de -60 a +12", "",
          "Gain is in decibels, -60 to +12",
          "增益以分贝计，从 -60 到 +12", "الكسب بوحدة dB، من -60 إلى +12" },
        { "Manten AL TEMPO para doblar o partir sus tiempos", "Mantén AL TEMPO para doblar o partir sus tiempos",
          "Hold SYNC to double or halve its beats",
          "按住同步可把拍数加倍或减半",
          "اضغط مطولًا على المزامنة لمضاعفة نبضاتها أو تنصيفها" },
        { "AL TEMPO, en RECORTE, estira el pad a sus tiempos sin cambiarle el tono", "",
          "SYNC, in TRIM, stretches the pad to its beats without changing its pitch",
          "裁剪页的同步把音垫拉伸到它的拍数，音高不变",
          "المزامنة في القص تمد الباد إلى نبضاته دون تغيير طبقته" },
        { "NORMALIZAR deja el pico del recorte en -0.3 dBFS", "",
          "NORMALIZE puts the trim's peak at -0.3 dBFS",
          "标准化把裁剪区峰值置于 -0.3 dBFS", "التوحيد يضع ذروة القص عند -0.3 dB" },
        { "QUITAR RUIDO saca el siseo y devuelve el nivel que se llevo", "QUITAR RUIDO saca el siseo y devuelve el nivel que se llevó",
          "DENOISE removes hiss and gives back the level it took",
          "降噪去除嘶声并还回被削减的电平",
          "إزالة الضجيج تزيل الهسهسة وتعيد المستوى الذي أخذته" },
        { "RECORTAR tira lo que queda fuera de las asas, y no se deshace solo", "",
          "CROP drops what falls outside the handles, and does not undo itself",
          "裁剪会丢弃手柄之外的部分，且不会自行撤销",
          "الاقتصاص يحذف ما يقع خارج المقبضين، ولا يتراجع وحده" },
        { "Doble toque en un mando: vuelve a su valor de siempre", "",
          "Double-tap a knob: back to its default",
          "双击旋钮即回到默认值", "انقر المقبض مرتين ليعود إلى قيمته الأصلية" },
        { "SECUENCIADOR", "",
          "SEQUENCER",
          "音序器", "المتتابع" },
        { "Toca una celda para poner un paso; arrastra para pintar varios", "",
          "Tap a cell for one step; drag to paint several",
          "轻触格子放置一步，拖动可连续绘制", "انقر خلية لوضع خطوة، واسحب لرسم عدة خطوات" },
        { "Toca un paso y sus mandos salen debajo de la rejilla", "",
          "Tap a step and its controls appear under the grid",
          "点击某一步，其控制项会显示在网格下方",
          "المس خطوة وتظهر مقابضها أسفل الشبكة" },
        { "PIANO escribe por tono; arrastra por la fila para alargar la nota", "",
          "PIANO writes by pitch; drag along the row to lengthen the note",
          "“钢琴”按音高书写；沿该行拖动可延长音符",
          "صفحة البيانو تكتب بالنغمة؛ اسحب على الصف لإطالة النوتة" },
        { "Arrastra por la regla del piano para coger un tramo entero; un toque deja el cursor donde pega", "",
          "Drag along the piano ruler to grab a whole span; a tap sets the cursor where paste lands",
          "沿钢琴卷帘标尺拖动可整段选取；轻触放置粘贴光标",
          "اسحب على مسطرة البيانو لتحديد مقطع كامل؛ ونقرة تضع المؤشر حيث يُلصق" },
        { "Pellizca el piano para ver de medio compas a cuatro", "Pellizca el piano para ver de medio compás a cuatro",
          "Pinch the piano to see from half a bar to four",
          "双指捏合钢琴卷帘，可从半小节看到四小节",
          "اقرص البيانو لترى من نصف مازورة إلى أربع" },
        { "INSTRUMENTOS pone un sintetizador en el pad que elijas", "",
          "INSTRUMENTS puts a synth on whichever pad you pick",
          "“乐器”会把一台合成器装进你选定的音垫",
          "تضع الآلات مركبا صوتيا في الباد الذي تختاره" },
        { "Su ficha trae los dieciseis presets y un teclado para probarlos", "Su ficha trae los dieciséis presets y un teclado para probarlos",
          "Its panel holds the sixteen presets and a keyboard to try them",
          "其面板提供十六个预设和一个试听键盘",
          "بطاقتها تضم الإعدادات المسبقة الستة عشر ولوحة مفاتيح لتجربتها" },
        { "En esos pads el dedo es una tecla: la nota dura lo que la aguantes", "",
          "On those pads your finger is a key: the note lasts while you hold it",
          "在这些音垫上手指即琴键：按住多久就响多久",
          "في تلك البادات يصبح إصبعك مفتاحا: تدوم النوتة ما دمت ضاغطا" },
        { "INICIO y FIN recortan lo que da vueltas dentro de la nota", "",
          "START and END trim what loops inside the note",
          "“起点”和“终点”裁剪音符内部循环的部分",
          "تقتطع البداية والنهاية ما يدور داخل النوتة" },
        { "REJILLA es lo que dura un paso, tresillos incluidos", "",
          "GRID is how long a step lasts, triplets included",
          "网格决定每步的时值，含三连音", "الشبكة هي مدة الخطوة، والثلاثيات منها" },
        { "Tocar un efecto lo enciende y le da los tres mandos", "",
          "Tapping an effect switches it on and hands it the knobs",
          "轻触效果即开启并接管三个旋钮", "لمس مؤثر يشغّله ويمنحه المقابض الثلاثة" },
        { "Mantenlo pulsado para cogerle los mandos sin encenderlo", "",
          "Hold it to take its knobs without switching it on",
          "长按可接管其旋钮而不开启", "اضغطه مطولًا لأخذ مقابضه دون تشغيله" },
        { "La mesa: PADS y CANALES. EL PAD elige el suyo y el RACK es de un canal", "",
          "The mixer: PADS and CHANNELS. THE PAD picks its own, the RACK is a channel's",
          "调音台：音垫与通道。此音垫选择所属通道，机架属于某个通道",
          "المازج: بادات وقنوات. الباد يختار قناته، والراك يخص قناة" },
        { "El XY deja los pads tocables debajo, para las dos manos", "",
          "XY leaves the pads playable underneath, for two hands",
          "XY 让下方音垫仍可弹奏，双手并用", "صفحة XY تترك البادات قابلة للعزف تحتها، لليدين" },
        { "Verde hasta -12 dB, amarillo hasta -3, y el rojo se queda puesto", "",
          "Green to -12 dB, amber to -3, and the red one stays lit",
          "绿色到 -12 dB，黄色到 -3，红色会保持点亮",
          "أخضر حتى ‎-12‎ dB، وأصفر حتى ‎-3‎، والأحمر يبقى مضيئًا" },
        { "GUARDAR Y EXPORTAR", "",
          "SAVING AND EXPORTING",
          "保存与导出", "الحفظ والتصدير" },
        { "Un proyecto lleva sus muestras dentro y se puede mover entero", "",
          "A project carries its samples inside and moves whole",
          "工程自带素材，可整体移动", "المشروع يحمل عيّناته بداخله ويُنقل كاملًا" },
        { "La sesion se recupera sola al abrir la app", "La sesión se recupera sola al abrir la app",
          "The session comes back on its own when you open the app",
          "打开应用时会自动恢复会话", "تعود الجلسة وحدها عند فتح التطبيق" },
        { "MASTER es lo que oyes; PISTAS son los stems que suman a el", "MASTER es lo que oyes; PISTAS son los stems que suman a él",
          "MASTER is what you hear; STEMS sum back to it",
          "总输出即所听；分轨相加还原总输出", "الماستر ما تسمعه، والمسارات تجمع إليه" },
        //  El tercer modo de EXPORTAR. Ver RebotVivo en Exporter.h: MASTER y
        //  PISTAS son offline -un motor clonado- y esto suena mientras escribe.
        { "EN VIVO graba lo que suena mientras suena, con su cuenta atras", "EN VIVO graba lo que suena mientras suena, con su cuenta atrás",
          "LIVE records what sounds while it sounds, with its count-in",
          "实时：一边播放一边录，带预备拍",
          "مباشر: يسجل ما يُسمع أثناء سماعه، مع العد التنازلي" },
        { "Deshacer y rehacer, dieciseis pasos", "Deshacer y rehacer, dieciséis pasos",
          "Undo and redo, sixteen steps",
          "撤销与重做，十六步", "تراجع وإعادة، ست عشرة خطوة" },
        { "El pad 1 es la nota 36, y de ahi hacia arriba", "El pad 1 es la nota 36, y de ahí hacia arriba",
          "Pad 1 is note 36, and up from there",
          "音垫 1 是音符 36，依次向上",
          "الباد 1 هو النوتة 36، وصعودًا من هناك" },
        { "RECIBIR deja que un teclado dispare los pads", "",
          "RECEIVE lets a keyboard fire the pads",
          "接收让键盘触发音垫",
          "استقبال يتيح للوحة مفاتيح تشغيل البادات" },
        { "El secuenciador manda tambien, no solo tus dedos", "El secuenciador manda también, no solo tus dedos",
          "The sequencer sends too, not just your fingers",
          "音序器也会发送，不只是你的手指",
          "المتتابع يرسل أيضًا، وليس أصابعك فقط" },
        { "SI ALGO NO SUENA", "",
          "IF SOMETHING IS SILENT",
          "若没有声音", "إذا لم يصدر صوت" },
        { "Mira la ganancia del pad y si hay un SOLO puesto en otro", "",
          "Check the pad's gain, and whether another pad is SOLO",
          "检查该音垫增益，以及是否有其他音垫处于独奏", "افحص كسب الباد وهل هناك باد آخر منفرد" },
        { "Mira el envio de su CANAL al efecto que estas oyendo", "Mira el envío de su CANAL al efecto que estás oyendo",
          "Check its CHANNEL send to the effect you are listening to",
          "检查其通道到当前所听效果的发送量",
          "افحص إرسال قناته إلى المؤثر الذي تسمعه" },
        { "Si la onda no reacciona estas ampliado: toca la tapa del medio", "Si la onda no reacciona estás ampliado: toca la tapa del medio",
          "If the wave will not move you are zoomed in: tap the middle cap",
          "若波形无反应说明已放大：按中间的键", "إن لم تستجب الموجة فأنت مكبّر: انقر المفتاح الأوسط" },
        { "AJUSTES > AUDIO ensena la latencia y el tamano de bloque", "AJUSTES > AUDIO enseña la latencia y el tamaño de bloque",
          "SETUP > AUDIO shows the latency and the block size",
          "设置 > 音频 显示延迟与缓冲大小", "إعداد < الصوت يعرض الكمون وحجم الكتلة" },
        //  La barra de trabajo: tres palabras y ningun punto suspensivo, que
        //  el que la cosa sigue lo dice la barra moviendose.
        { "Cargando",       "",         "Loading",    "载入中",     "جارٍ التحميل" },
        { "Quitando ruido", "",         "Removing noise", "降噪中", "إزالة الضجيج" },
        { "Exportando",     "",         "Exporting",  "导出中",     "جارٍ التصدير" },
        { "Repartiendo kit","",         "Spreading kit", "分配套件", "توزيع الطقم" },
        { "Creando instrumento", "",   "Building instrument", "生成乐器中", "إنشاء الآلة" },
        //  LAS CUATRO CATEGORIAS DE LA LISTA DE INSTRUMENTOS. Ver
        //  `Sintes::ordenDeMenu`: cuatro grupos de cuatro, por fuente.
        { "EXTRAS",         "",         "EXTRAS",     "附加",       "إضافات" },
        { "SINTESIS",       "SÍNTESIS",         "SYNTH",      "合成",       "توليف" },
        { "TECLAS",         "",         "KEYS",       "键盘",       "مفاتيح" },
        { "ARCO Y PUA",     "ARCO Y PÚA",         "BOW & PICK", "弓与拨",     "قوس وريشة" },
        { "SOPLO Y METAL",  "",         "WIND & BRASS", "管与铜",   "نفخ ونحاس" },
        //  LAS SEIS FAMILIAS DEL BANCO DE EFECTOS. Ver `MainComponent::
        //  ordenFx`: seis grupos de cinco, por lo que le HACEN al sonido.
        //  Existian desde el dia que el menu se ordeno, pero solo como
        //  comentario del codigo fuente — o sea en el unico sitio donde no las
        //  lee quien tiene el telefono en la mano. La queja fue "organiza el
        //  pop-up de efectos por categorias o secciones como esta el de los
        //  instrumentos", y no hubo que inventar el reparto: estaba escrito.
        { "FILTRO",         "",         "FILTER",     "滤波",       "مرشح" },
        { "SATURACION",     "SATURACIÓN",         "DRIVE",      "失真",       "تشبع" },
        { "MODULACION",     "MODULACIÓN",         "MODULATION", "调制",       "تضمين" },
        { "ESPACIO",        "",         "SPACE",      "空间",       "فضاء" },
        { "DINAMICA",       "DINÁMICA",         "DYNAMICS",   "动态",       "ديناميك" },
        { "TIEMPO",         "",         "TIME",       "时间",       "زمن" },
        { "REJILLA",        "",         "GRID",       "网格",       "الشبكة" },
        //  EL CUADRADITO, Y NO «UN PASO»: desde que la rejilla es una vista, el
        //  paso guardado puede ser mas fino que lo que se ve, asi que el
        //  renglon hablaba de algo que no es lo que el mando acaba de mover.
        { "Un cuadradito mide %1", "",  "One square is %1",
                                        "每格时值 %1", "المربع يساوي %1" },
        //  LO QUE SE RECORTA AL AFINAR EL PASO GUARDADO. El largo de una nota
        //  y su empujon tienen techo -63 cuartos de paso y media casilla- y al
        //  partir el paso en tres pueden no caber. Ni un golpe se mueve de
        //  pulso por esto; lo que se acorta es cuanto suena.
        { "Un cuadradito mide %1 · %2 notas se acortan", "",
                                        "One square is %1 · %2 notes get shorter",
                                        "每格时值 %1 · %2 个音变短",
                                        "المربع يساوي %1 · %2 نوتة صارت أقصر" },
        //  Y LO QUE NO CABE DE NINGUNA MANERA. La maquina guarda 192 pasos por
        //  patron -un compas con el paso mas fino-, asi que lo que no cabe es
        //  un patron de varios compases mezclando recto y tresillo. Antes se
        //  resolvia tirando lo que sobraba, en silencio.
        { "%1 pediria %2 pasos y la maquina guarda %3", "%1 pediría %2 pasos y la máquina guarda %3",
                                        "%1 would need %2 steps and the machine holds %3",
                                        "%1 需要 %2 步，而机器只存 %3",
                                        "%1 يحتاج %2 خطوة والجهاز يحفظ %3" },
        { "Rejilla",        "",         "Grid",       "网格",       "الشبكة" },
        { "cuanto dura un paso", "cuánto dura un paso",    "how long a step lasts",
                                        "每一步的时值", "مدة الخطوة الواحدة" },
        { "AUTO CHOP",      "",         "AUTO CHOP",  "切片",       "تقطيع" },
        { "GRABAR MIC",     "",         "MIC REC",    "麦克风录音", "ميكروفون" },
        //  GRABAR AL ARREGLO y el metronomo, en la banda de audio de CANCION.
        //  Clave propia y no "GRABAR MIC": alli se graba a un pad y aqui a la
        //  linea de tiempo, y reaprovechar una clave porque en espanol se
        //  parece es como sale mal en las otras tres.
        { "GRABAR",         "",         "RECORD",     "录制",       "تسجيل" },
        { "CLIC",           "",         "CLICK",      "节拍",       "نقرة" },
        { "Cuenta atras: la toma entra en el compas", "Cuenta atrás: la toma entra en el compás",
          "Count-in: the take starts on the bar", "预备拍：从小节开始录制",
          "العد التنازلي: يبدأ التسجيل مع المازورة" },
        { "REMUESTREAR",    "",         "RESAMPLE",   "重采样",     "ريسامبل" },
        { "DEFECTO",        "",         "DEFAULT",    "默认",       "افتراضي" },
        //  LOS NOMBRES DE PRESET DE EFECTO, con su contexto: la clave es el nombre de `FxPresets.inc` (textos#3).
        { "CIERRA|preset", "", "CLOSE", "收拢", "إغلاق" },
        { "TAPA|preset", "", "MUFFLE", "闷音", "مكتوم" },
        { "ABRE|preset", "", "OPEN", "打开", "فتح" },
        { "TELÉFONO|preset", "", "PHONE", "电话", "هاتف" },
        { "RESUENA|preset", "", "RESONATE", "共鸣", "رنين" },
        { "QUITA SUB|preset", "", "CUT SUB", "切超低", "قص الجهير العميق" },
        { "LIGERO|preset", "", "LIGHT", "轻薄", "خفيف" },
        { "RADIO|preset", "", "RADIO", "收音机", "راديو" },
        { "FINO|preset", "", "THIN", "纤细", "رفيع" },
        { "SILBA|preset", "", "WHISTLE", "哨音", "صفير" },
        { "CALOR|preset", "", "WARMTH", "温暖", "دفء" },
        { "CINTA|preset", "", "TAPE", "磁带", "شريط" },
        { "SUCIO|preset", "", "DIRTY", "脏", "متسخ" },
        { "ROTO|preset", "", "BROKEN", "破碎", "مكسور" },
        { "BRILLO|preset", "", "SHINE", "明亮", "لمعان" },
        { "GOLPE|preset", "", "SLAP", "拍击", "صفعة" },
        { "MEDIO|preset", "", "MEDIUM", "中等", "متوسط" },
        { "LARGO|preset", "", "LONG", "长", "طويل" },
        { "SE VA|preset", "", "FADES", "渐远", "يتلاشى" },
        { "DOBLA|preset", "", "DOUBLE", "加倍", "مضاعف" },
        { "OCHO BITS|preset", "", "8-BIT", "8 位", "ثماني بتات" },
        { "CONSOLA|preset", "", "CONSOLE", "游戏机", "جهاز ألعاب" },
        { "LÍNEA|preset", "", "LINE", "线路", "خط" },
        { "DESTROZA|preset", "", "WRECK", "摧毁", "تحطيم" },
        { "CRUJE|preset", "", "CRACKLE", "噼啪", "طقطقة" },
        { "CUARTO|preset", "", "ROOM", "房间", "غرفة" },
        { "SALA|preset", "", "HALL", "大厅", "قاعة" },
        { "PLACA|preset", "", "PLATE", "板式", "صفيحة" },
        { "CATEDRAL|preset", "", "CATHEDRAL", "教堂", "كاتدرائية" },
        { "MUELLE|preset", "", "SPRING", "弹簧", "نابض" },
        { "SONRISA|preset", "", "SMILE", "微笑", "ابتسامة" },
        { "VOZ|preset", "", "VOICE", "人声", "غناء" },
        { "BOMBO|preset", "", "KICK", "底鼓", "كيك" },
        { "AIRE|preset", "", "AIR", "空气感", "هواء" },
        { "LIMPIA|preset", "", "CLEAN", "干净", "نظيف" },
        { "SUAVE|preset", "", "SOFT", "柔和", "ناعم" },
        { "PEGA|preset", "", "GLUE", "粘合", "لصق" },
        { "APRIETA|preset", "", "SQUEEZE", "挤压", "عصر" },
        { "APLASTA|preset", "", "SMASH", "压扁", "سحق" },
        { "MESA|preset", "", "DESK", "混音台", "المازج" },
        { "SECA|preset", "", "DRY", "干", "جاف" },
        { "CORTA|preset", "", "SHORT", "短", "قصير" },
        { "LENTA|preset", "", "SLOW", "慢", "بطيء" },
        { "TAJANTE|preset", "", "SHARP", "利落", "حاد" },
        { "FUERTE|preset", "", "STRONG", "强", "قوي" },
        { "PLATOS|preset", "", "CYMBALS", "镲片", "صنوج" },
        { "AGUDOS|preset", "", "HIGHS", "高音", "الترددات العالية" },
        { "TECHO|preset", "", "CEILING", "天花板", "سقف" },
        { "SEGURO|preset", "", "SAFE", "安全", "آمن" },
        { "RÁPIDO|preset", "", "FAST", "快", "سريع" },
        { "MURO|preset", "", "WALL", "墙", "جدار" },
        { "SUELTA|preset", "", "LOOSE", "松", "رخو" },
        { "LENTO|preset", "", "SLOW", "慢", "بطيء" },
        { "ESPESO|preset", "", "THICK", "厚", "كثيف" },
        { "COMPÁS|preset", "", "BAR", "小节", "مازورة" },
        { "NEGRA|preset", "", "QUARTER", "四分音符", "نوتة ربعية" },
        { "AVIÓN|preset", "", "JET", "喷气机", "طائرة" },
        { "METAL|preset", "", "METAL", "金属", "معدن" },
        { "HONDO|preset", "", "DEEP", "深", "عميق" },
        { "CORCHEA|preset", "", "EIGHTH", "八分音符", "نوتة ثمنية" },
        { "TIMBRE|preset", "", "BUZZ", "铃声", "رنة" },
        { "SEMIS|preset", "", "SIXTEENTHS", "十六分音符", "نوتة سادسة عشرية" },
        { "GRAVE|preset", "", "LOW", "低沉", "منخفض" },
        { "CAMPANA|preset", "", "BELL", "钟", "جرس" },
        { "TIEMBLA|preset", "", "TREMBLE", "颤抖", "ارتجاف" },
        { "ROBOT|preset", "", "ROBOT", "机器人", "روبوت" },
        { "OCTAVA|preset", "", "OCTAVE", "八度", "أوكتاف" },
        { "SUB|preset", "", "SUB", "超低", "جهير عميق" },
        { "QUINTA|preset", "", "FIFTH", "五度", "خامسة" },
        { "TERCERA|preset", "", "THIRD", "三度", "ثالثة" },
        { "METÁLICO|preset", "", "METALLIC", "金属感", "معدني" },
        { "MUY ANCHO|preset", "", "VERY WIDE", "超宽", "عريض جدا" },
        { "MONO|preset", "", "MONO", "单声道", "أحادي" },
        { "SUB CENTRO|preset", "", "SUB CENTER", "超低居中", "جهير عميق في الوسط" },
        { "PRESENCIA|preset", "", "PRESENCE", "临场感", "حضور" },
        { "MÁS GOLPE|preset", "", "MORE PUNCH", "更多冲击", "ضربة أقوى" },
        { "SIN GOLPE|preset", "", "NO PUNCH", "无冲击", "بلا ضربة" },
        { "MÁS COLA|preset", "", "MORE TAIL", "更长尾音", "ذيل أطول" },
        { "SECO|preset", "", "DRY", "干", "جاف" },
        { "PLANO|preset", "", "FLAT", "平直", "مسطح" },
        { "CORTO|preset", "", "SHORT", "短", "قصير" },
        { "GRANO|preset", "", "GRAIN", "颗粒", "حبيبات" },
        { "COLCHÓN|preset", "", "BED", "铺底", "فرشة" },
        { "PEDAL|preset", "", "PEDAL", "踏板", "دواسة" },
        { "AGRESIVO|preset", "", "AGGRESSIVE", "激进", "عدواني" },
        { "AGUDO|preset", "", "HIGH", "高", "عال" },
        { "ARRIBA|preset", "", "UP", "上", "أعلى" },
        { "ABAJO|preset", "", "DOWN", "下", "أسفل" },
        { "LAS DOS|preset", "", "BOTH", "双向", "الاثنان" },
        { "CABINA|preset", "", "BOOTH", "隔音间", "كابينة" },
        { "ESTUDIO|preset", "", "STUDIO", "录音室", "استوديو" },
        { "NAVE|preset", "", "WAREHOUSE", "厂房", "مستودع" },
        { "ESCENARIO|preset", "", "STAGE", "舞台", "مسرح" },
        { "A|preset", "", "A", "A", "A" },
        { "E|preset", "", "E", "E", "E" },
        { "I|preset", "", "I", "I", "I" },
        { "O|preset", "", "O", "O", "O" },
        { "HABLA|preset", "", "TALK", "说话", "كلام" },
        { "CALIENTE|preset", "", "HOT", "热", "ساخن" },
        { "CRISTAL|preset", "", "GLASS", "玻璃", "زجاج" },
        { "SINTE|preset", "", "SYNTH", "合成器", "سينث" },
        { "ÓRGANO|preset", "", "ORGAN", "风琴", "أرغن" },
        { "VÉRTIGO|preset", "", "VERTIGO", "眩晕", "دوار" },
        { "ANCHO|preset", "", "WIDE", "宽", "عريض" },
        { "INFINITO|preset", "", "ENDLESS", "无限", "لانهائي" },
        { "CLÁSICO|preset", "", "CLASSIC", "经典", "كلاسيكي" },
        { "BOMBEO|preset", "", "PUMP", "抽吸", "ضخ" },
        { "CORCHEAS|preset", "", "EIGHTHS", "八分", "نوتات ثمنية" },
        { "UN TERCIO|preset", "", "ONE THIRD", "三分之一", "الثلث" },
        { "LA MITAD|preset", "", "HALF", "一半", "النصف" },
        { "TARTAMUDO|preset", "", "STUTTER", "结巴", "تأتأة" },
        { "METRALLA|preset", "", "MACHINE GUN", "机关枪", "رشاش" },
        { "ENTERO|preset", "", "WHOLE", "完整", "كامل" },
        { "La vez anterior se quedo parada %1 s, %2", "La vez anterior se quedó parada %1 s, %2", "Last time it froze for %1 s, %2", "上次停顿了 %1 秒，%2", "في المرة السابقة توقف التطبيق %1 ث، %2" },
        { "No se cerro bien la ultima vez, %1", "No se cerró bien la última vez, %1", "It did not close properly last time, %1", "上次未正常关闭，%1", "لم يُغلق بشكل صحيح في المرة الأخيرة، %1" },
        { "abriendo el audio", "", "while opening the audio", "正在打开音频时", "أثناء فتح الصوت" },
        { "cargando el banco de fabrica", "cargando el banco de fábrica", "while loading the factory bank", "正在载入出厂音色库时", "أثناء تحميل بنك المصنع" },
        { "cargando los pads", "", "while loading the pads", "正在载入音垫时", "أثناء تحميل الباد" },
        { "abriendo el proyecto", "", "while opening the project", "正在打开工程时", "أثناء فتح المشروع" },
        { "guardando", "", "while saving", "正在保存时", "أثناء الحفظ" },
        { "recuperando la sesion", "recuperando la sesión", "while restoring the session", "正在恢复会话时", "أثناء استعادة الجلسة" },
        { "cambiando la carcasa", "", "while changing the skin", "正在更换外观时", "أثناء تغيير الهيكل" },
        { "cambiando el idioma", "", "while changing the language", "正在切换语言时", "أثناء تغيير اللغة" },
        { "volviendo de otra app", "", "while coming back from another app", "从其他应用返回时", "أثناء العودة من تطبيق آخر" },
        { "con una ficha abierta", "", "with a panel open", "打开面板时", "مع لوحة مفتوحة" },
        { "abriendo la app", "", "while starting up", "应用启动时", "أثناء بدء التطبيق" },
        { "con la pantalla en marcha", "", "while the screen was running", "界面运行时", "أثناء عمل الشاشة" },
        { "Remuestreando al pad %1", "", "Resampling to pad %1",
                                        "正在重采样到音垫 %1", "ريسامبل إلى الباد %1" },
        { "Pad %1 remuestreado", "",    "Pad %1 resampled",
                                        "音垫 %1 已重采样", "تم ريسامبل الباد %1" },
        { "El audio se esta abriendo: vuelve a tocar REMUESTREAR", "El audio se está abriendo: vuelve a tocar REMUESTREAR",
          "Audio is opening: tap RESAMPLE again", "音频正在打开：请再次点击重采样",
          "الصوت قيد الفتح: اضغط ريسامبل مرة أخرى" },
        { "Nada que remuestrear", "",   "Nothing to resample",
                                        "没有可重采样的内容", "لا شيء للريسامبل" },
        { "PARAR",          "",         "STOP",       "停止",       "إيقاف" },
        { "OIR",            "OÍR",         "HEAR",       "试听",       "استمع" },
        { "CARGAR KIT",     "",         "LOAD KIT",   "载入套件",   "تحميل طقم" },
        { "MASTER = un %1 con lo que oyes. PISTAS = el master mas un %1 por pad, para mezclar fuera.", "MASTER = un %1 con lo que oyes. PISTAS = el master más un %1 por pad, para mezclar fuera.",
          "MASTER = one %1 of what you hear. STEMS = the master plus one %1 per pad, to mix elsewhere.",
          "总输出 = 你听到的一个 %1。分轨 = 总输出加上每个音垫一个 %1，便于外部混音。",
          "ماستر = ملف %1 واحد لما تسمعه. المسارات = الماستر بالإضافة إلى ملف %1 لكل باد، للمزج خارجًا." },
        { "SOBRESCRIBIR %1?", "¿SOBRESCRIBIR %1?",       "OVERWRITE %1?", "覆盖 %1？", "استبدال %1؟" },
        { "No hay audio en esta carpeta", "", "No audio in this folder",
                                        "此文件夹没有音频", "لا صوت في هذا المجلد" },
        { "Kit de %1 sonidos en el banco %2", "", "Kit of %1 sounds into bank %2",
                                        "%1 个声音已载入音色库 %2", "طقم من %1 صوت في بنك %2" },
        { "PAD %1",         "",         "PAD %1",     "音垫 %1",    "باد %1" },
        { "TRIM",           "RECORTE",         "TRIM",       "裁剪",       "قص" },
        { "MONO",           "",         "MONO",       "单声道", "أحادي" },
        { "%1 canales a 2 · %2", "",  "%1 channels to 2 · %2", "%1 声道转为 2 · %2", "القنوات: %1 إلى 2 · %2" },
        { "STEREO",         "ESTÉREO",         "STEREO",     "立体声", "ستيريو" },
        { "TAP A PAD TO LOAD ITS WAVEFORM", "TOCA UN PAD PARA VER SU ONDA",
                                        "TAP A PAD TO LOAD ITS WAVEFORM",
                                        "点一个音垫看它的波形",
                                        "المس بادًا لرؤية موجته" },

        // --- Zati colours --------------------------------------------------
        { "ROJO",           "",         "RED",        "红",         "أحمر" },
        { "NARANJA",        "",         "ORANGE",     "橙",         "برتقالي" },
        { "LIMA",           "",         "LIME",       "青柠",       "ليموني" },
        { "VERDE",          "",         "GREEN",      "绿",         "أخضر" },
        { "TURQUESA",       "",         "TURQUOISE",  "青",         "فيروزي" },
        { "AZUL",           "",         "BLUE",       "蓝",         "أزرق" },
        { "VIOLETA",        "",         "VIOLET",     "紫",         "بنفسجي" },
        { "MAGENTA",        "",         "MAGENTA",    "洋红",       "أرجواني" },
        { "off",            "no",         "off",        "关",         "لا" },
        //  La vista previa del troceado cuando el pad no tiene sonido: sin
        //  esto, la unica ficha que se abre vacia lo decia en ingles.
        { "sin muestra",    "",         "no sample",  "无采样",     "لا توجد عينة" },
        //  La vista previa del troceado, cuando se intenta anadir una marca mas
        //  que pads libres hay: una marca de mas seria un trozo que se dibuja y
        //  no llega a ningun sitio.
        { "No caben mas trozos", "No caben más trozos",     "No room for more slices",
                                        "放不下更多切片", "لا مساحة لمزيد من المقاطع" },

        // --- Ficha XY (superficie de directo) ------------------------------
        { "XY",             "",         "XY",         "XY",         "XY" },
        { "FIJO",           "",         "LATCH",      "锁定",       "تثبيت" },
        { "MOMENTANEO",     "MOMENTÁNEO",         "MOMENTARY",  "瞬时",       "لحظي" },
        { "SUENA",          "",         "LIVE",       "响着",       "يعمل" },
        { "EN ESPERA",      "",         "STANDBY",    "待命",       "بالانتظار" },
        { "se queda donde lo dejes", "", "stays where you leave it",
                                                      "停在你放开的位置", "يبقى حيث تتركه" },
        { "entra al tocar y sale al soltar", "", "in on touch, out on release",
                                                      "触摸进入，松开退出", "يدخل باللمس ويخرج بالرفع" },
        { "XY fijo - se queda donde lo dejes", "XY fijo · se queda donde lo dejes", "XY latch · stays where you leave it",
                                                      "XY 锁定 · 停在你放开的位置", "وضع XY ثابت · يبقى حيث تتركه" },
        { "XY momentaneo - suena mientras tocas", "XY momentáneo · suena mientras tocas", "XY momentary · sounds while you touch",
                                                      "XY 瞬时 · 触摸时发声", "وضع XY لحظي · يعمل أثناء اللمس" },
        // --- Los parametros de los efectos ----------------------------
        //  No pasaban por T(): dieciocho rotulos en la cara de la maquina, en
        //  espanol, en las cuatro compilaciones. No los vio el banco de
        //  traduccion porque compara el TEXTO DE LOS COMPONENTES y estos se
        //  pintan a mano en paint() - un punto ciego que ahora esta anotado en
        //  Tests/expo.py.
        { "BARRIDO",        "",         "SWEEP",      "扫频",       "مسح" },
        { "fuera",          "",         "off",        "关闭",       "مطفأ" },
        { "RESO",           "",         "RESO",       "共振",       "رنين" },
        { "FREQ",           "FREC",         "FREQ",       "频率",       "تردد" },
        { "DRIVE",          "SATURA",         "DRIVE",      "驱动",       "إشباع" },
        //  TONE, que llevaba desde que existe DRV sin fila. Pasa por T() como
        //  todos los parametros -`fxDefs[f].param[pi]`- y `T()` cae a la clave
        //  cuando no la encuentra, asi que CTRL 2 de DRV decia «TONE» en las
        //  cuatro compilaciones. No lo veia `Tests/lang.py` porque esa prueba
        //  recoge los literales que estan escritos dentro de un `T ("...")` y
        //  aqui la clave llega por VARIABLE: por eso la app publica ahora sus
        //  `param[]` y el banco los contrasta contra la tabla.
        { "TONE|fx",        "TONO",     "TONE",       "音色",       "نغمة" },
        //  LOS MANDOS DE LA TANDA 32: los que eran constantes escritas a mano
        //  en el motor y ahora se tocan desde la ficha del efecto. Llegan por
        //  VARIABLE (`nombreParam`), igual que `param[]`, asi que el banco los
        //  contrasta por el volcado y no por los literales.
        { "TONO|fb",        "TONO",     "TONE",       "音色",       "نغمة" },
        { "ATAQUE|x",       "ATAQUE",   "ATTACK",     "起音",       "هجوم" },
        { "CAIDA|x",        "SUELTA",   "RELEASE",    "释音",       "التلاشي" },
        { "CENTRO|x",       "CENTRO",   "CENTER",     "中心",       "مركز" },
        { "TIPO|rev",       "TIPO",     "TYPE",       "类型",       "نوع" },
        { "FORMA|x",        "FORMA",    "SHAPE",      "波形",       "شكل" },
        { "PENDIENTE|x",    "PENDIENTE", "SLOPE",     "斜率",       "ميل" },
        { "VALVULA|tipo",   "VÁLVULA",  "TUBE",       "电子管",     "صمام" },
        { "FUZZ|tipo",      "FUZZ",     "FUZZ",       "法兹",       "فاز" },
        { "DIGITAL|tipo",   "DIGITAL",  "DIGITAL",    "数字",       "رقمي" },
        { "ANALOGICO|tipo", "ANALÓGICO", "ANALOG",    "模拟",       "تناظري" },
        { "SENO|tipo",      "SENO",     "SINE",       "正弦",       "جيبي" },
        { "CUADRADA|tipo",  "CUADRADA", "SQUARE",     "方波",       "مربع" },
        { "TRIANGULO|tipo", "TRIÁNGULO", "TRIANGLE",  "三角",       "مثلث" },
        { "RAMPA|tipo",     "RAMPA",    "RAMP",       "锯齿",       "منحدر" },
        { "PREVIO|x",       "PREVIO",   "PRE-DELAY",  "预延迟",     "تأخير مسبق" },
        { "ESTIRON|x",      "ESTIRÓN",  "STRETCH",    "拉伸",       "شد" },
        { "RECORRIDO|x",    "RECORRIDO","SWEEP",      "幅度",       "مدى" },
        { "RANGO|x",        "RANGO",    "RANGE",      "范围",       "نطاق" },
        { "RAPIDO|x",       "RÁPIDO",   "FAST",       "快",         "سريع" },
        { "LENTO|x",        "LENTO",    "SLOW",       "慢",         "بطيء" },
        { "Q|wah",          "Q",        "Q",          "Q",          "Q" },
        { "GRAVES|x",       "GRAVES",   "LOW CUT",    "低切",       "قطع منخفض" },
        { "AGUDOS|x",       "AGUDOS",   "HIGH CUT",   "高切",       "قطع مرتفع" },
        { "ENGANCHE|x",     "ENGANCHE", "SYNC",       "同步",       "مزامنة" },
        { "MANDO %1",       "",         "KNOB %1",    "旋钮 %1",    "مقبض %1" },
        { "LIBRE",          "",         "FREE",       "自由",       "حر" },
        { "MANDOS",         "",         "KNOBS",      "旋钮",       "مقابض" },
        { "GUIA",           "GUÍA",         "GUIDE",      "指南",       "الدليل" },
        { "ENSENAMELO",     "ENSÉÑAMELO",         "SHOW ME",    "演示",       "أرني" },
        { "RECORRER TODO",  "",         "SHOW ALL",   "全部演示",   "اعرض الكل" },
        { "Ocho patrones; la cadena decide en que orden suenan y QUITAR CADENA la vacia", "Ocho patrones; la cadena decide en qué orden suenan y QUITAR CADENA la vacía",
          "Eight patterns; the chain decides their order and CLEAR CHAIN empties it",
          "八个乐句；串联决定播放顺序，清除串联将其清空", "ثمانية أنماط؛ السلسلة تحدد ترتيبها و«مسح السلسلة» يفرغها" },
        { "ATRAS y ADELANTE corren el patron un paso; COPIAR FILA y PEGAR FILA llevan un pad a otro", "ATRÁS y ADELANTE corren el patrón un paso; COPIAR FILA y PEGAR FILA llevan un pad a otro",
          "BACK and FWD shift the pattern one step; COPY ROW and PASTE ROW carry one pad to another",
          "前移和后移将乐句移动一步；复制该行与粘贴该行把一个音垫搬到另一个", "«للخلف» و«للأمام» تزيحان النمط خطوة؛ «نسخ الصف» و«لصق الصف» تنقلان بادًا إلى آخر" },
        { "SEL marca un tramo; en el PIANO, LAPIZ escribe, GOMA borra y PAD - y PAD + cambian de pad", "SEL marca un tramo; en el PIANO, LÁPIZ escribe, GOMA borra y PAD - y PAD + cambian de pad",
          "SEL marks a span; in the PIANO, PENCIL writes, ERASE deletes and PAD - and PAD + change pad",
          "选择标出一段；在钢琴中，铅笔写入，橡皮删除，PAD - 与 PAD + 切换音垫", "«تحديد» يعلّم مقطعًا؛ في البيانو «قلم» يكتب و«ممحاة» تمسح وPAD - وPAD + تبدّلان الباد" },
        { "OIR toca el pad tal y como esta, desde cualquier pagina de su ficha", "OÍR toca el pad tal y como está, desde cualquier página de su ficha",
          "HEAR plays the pad as it is, from any page of its sheet",
          "试听按当前状态播放音垫，在其面板的任一页均可", "«استمع» يعزف الباد كما هو، من أي صفحة في بطاقته" },
        { "CORTAR lo parte en trozos IGUALES o por GOLPES; RESPETAR PADS CON SONIDO no pisa los llenos", "",
          "CHOP splits it EVEN or by HITS; KEEP PADS THAT HAVE SOUND leaves the full ones alone",
          "切片可均分或按打点切开；保留已有声音的音垫不会覆盖已有内容的音垫", "«قطّع» يقسمه بالتساوي أو حسب الضربات؛ «لا تمسّ الباد المشغول» يترك البادات الممتلئة" },
        { "PACK - y PACK + pasan de un paquete de sonidos a otro; OCT - y OCT + mueven el teclado", "",
          "PACK - and PACK + move between sound packs; OCT - and OCT + shift the keyboard",
          "PACK - 与 PACK + 在音色包之间切换；OCT - 与 OCT + 移动键盘", "زرّا PACK - وPACK + ينتقلان بين حزم الأصوات؛ وزرّا OCT - وOCT + يحرّكان لوحة المفاتيح" },
        { "SIN CANAL saca el pad de la mesa: va derecho al maestro, sin fader ni efectos", "SIN CANAL saca el pad de la mesa: va derecho al MASTER, sin fader ni efectos",
          "NO CHANNEL takes the pad off the mixer: straight to the master, no fader, no effects",
          "无通道让音垫离开调音台：直通总输出，不经推子与效果", "«بلا قناة» يُخرج الباد من المازج: يذهب مباشرة إلى الرئيسي بلا فيدر ولا مؤثرات" },
        { "En CANALES, ENVIOS cambia M y S por un knob: lo que el canal elegido le manda a esa fila", "En CANALES, ENVÍOS cambia M y S por un knob: lo que el canal elegido le manda a esa fila",
          "In CHANNELS, SENDS swaps M and S for a knob: what the chosen channel sends to that row",
          "在通道页，发送把 M 和 S 换成旋钮：所选通道送到这一行的量", "في القنوات، «إرسال» يستبدل M وS بمقبض: ما ترسله القناة المختارة إلى هذا الصف" },
        { "Toca el rotulo de un canal para ver sus cables; el que recibe hace de RETORNO, con sus efectos", "Toca el rótulo de un canal para ver sus cables; el que recibe hace de RETORNO, con sus efectos",
          "Tap a channel's label to see its cables; the one that receives works as a RETURN, with its effects",
          "点通道名称查看它的连线；接收的通道就是返回通道，带着自己的效果", "المس اسم القناة لترى كابلاتها؛ القناة التي تستقبل تعمل «عودة» بمؤثراتها" },
        { "CICLO, en la cara, repite el patron; tocala y pasa a ARREGLO, que toca la cancion", "CICLO, en la cara, repite el patrón; tócala y pasa a ARREGLO, que toca la canción",
          "CYCLE, on the face, loops the pattern; tap it and it turns to ARRANGE, which plays the song",
          "主界面上的循环会重复乐句；点按后变为编排，播放整首歌曲", "«دورة» في الواجهة تكرر النمط؛ المسها فتصير «ترتيب» وتعزف الأغنية" },
        { "MANDAR, en AJUSTES > MIDI, envia las notas de lo que suena a otro aparato", "MANDAR, en AJUSTES > MIDI, envía las notas de lo que suena a otro aparato",
          "SEND, in SETUP > MIDI, sends the notes of what is playing to another device",
          "设置 > MIDI 中的发送会把正在播放的音符传给另一台设备", "«إرسال» في إعداد > ميدي يبعث نوتات ما يُعزف إلى جهاز آخر" },
        { "TEST da un tono de prueba; la cuenta atras antes de grabar va de OFF a dos compases", "PRUEBA da un tono de prueba; la cuenta atrás antes de grabar va de nada a dos compases",
          "TEST plays a test tone; the count-in before recording goes from none to two bars",
          "测试会播放测试音；录音前的预备拍可从无设到两小节", "«اختبار» يطلق نغمة تجريبية؛ العد التنازلي قبل التسجيل من بلا عدّ إلى مازورتين" },
        { "Esta GUIA y los GESTOS viven en AJUSTES > AYUDA", "Esta GUÍA y los GESTOS viven en AJUSTES > AYUDA",
          "This GUIDE and the GESTURES live in SETUP > HELP",
          "本指南与手势位于 设置 > 帮助", "هذا الدليل والإيماءات في إعداد > مساعدة" },
        { "TOCA UN MANDO PARA LLEVARLO AL PLATO", "", "TAP A KNOB TO PUT IT ON THE PLATE", "点按旋钮放到面板上", "المس مقبضًا لوضعه على اللوحة" },
        { "%1 efectos por canal; el menu de la ranura los ordena por familias", "%1 efectos por canal; el menú de la ranura los ordena por familias",
          "%1 effects per channel; the slot menu sorts them by family",
          "每个通道 %1 个效果；插槽菜单按类别排列",
          "%1 مؤثرًا لكل قناة؛ قائمة الخانة ترتبها حسب العائلة" },
        { "%2 canales, y cada uno lleva sus %1 efectos, la reverb incluida", "",
          "%2 channels, and each carries its %1 effects, reverb included",
          "%2 个通道，每个都有自己的 %1 个效果，包括混响",
          "%2 قناة، ولكل منها %1 مؤثرًا، بما فيها الصدى" },
        { "ABRIR y NUEVO avisan antes de tirar lo que no esta guardado", "ABRIR y NUEVO avisan antes de tirar lo que no está guardado",
          "OPEN and NEW warn you before throwing away anything unsaved",
          "打开和新建会在丢弃未保存内容前提醒你",
          "فتح وجديد ينبهانك قبل التخلي عما لم يُحفظ" },
        { "AUTOMATIZACION", "AUTOMATIZACIÓN",
          "AUTOMATION",
          "自动化",
          "الأتمتة" },
        { "Arma AUTO y pon la cancion en marcha: lo que muevas se escribe en su paso", "Arma AUTO y pon la canción en marcha: lo que muevas se escribe en su paso",
          "Arm AUTO and start the song: whatever you move is written at its step",
          "开启 AUTO 并播放歌曲：你调节的内容会写在对应的步上",
          "فعّل AUTO وشغّل الأغنية: كل ما تحركه يُكتب في خطوته" },
        { "Arma AUTO, pon la cancion en marcha y mueve un mando: queda escrito en su paso. Parar desarma, y mantener AUTO la vacia.", "Arma AUTO, pon la canción en marcha y mueve un mando: queda escrito en su paso. Parar desarma, y mantener AUTO la vacía.",
          "Arm AUTO, start the song and move a knob: it is written at its step. Stopping disarms, and holding AUTO clears it.",
          "开启 AUTO，播放歌曲并转动旋钮：它会写在对应的步上。停止即解除，长按 AUTO 清空。",
          "فعّل AUTO وشغّل الأغنية وحرّك مقبضًا: يُكتب في خطوته. الإيقاف يلغي التفعيل، والضغط المطوّل على AUTO يفرغها." },
        { "BOMBEO agacha a los demas pads cuando este suena; CHOKE hace que uno calle a otro", "BOMBEO agacha a los demás pads cuando este suena; GRUPO hace que uno calle a otro",
          "DUCK lowers the other pads while this one plays; CHOKE lets one pad silence another",
          "闪避让此音垫发声时压低其他音垫；组切让一个音垫截断另一个",
          "«خفض» ينزل مستوى بقية البادات حين يعزف هذا؛ والخنق يجعل بادًا يُسكت آخر" },
        { "BORRAR quita un proyecto de la lista; DEMO no se borra ni se pisa", "",
          "DELETE removes a project from the list; DEMO is never deleted or overwritten",
          "删除会把工程从列表中移除；DEMO 不会被删除或覆盖",
          "حذف يزيل مشروعًا من القائمة؛ ولا يُحذف DEMO ولا يُكتب فوقه" },
        { "CANCION", "CANCIÓN",
          "SONG",
          "歌曲",
          "الأغنية" },
        { "AFINAR, GANANCIA, PAN, ATAQUE, SUELTA y el filtro. CINTA cambia tono y duracion a la vez; TONO, solo el tono. En las otras paginas, REV lo toca al reves, AUTOCUT corta su golpe anterior y BOMBEO agacha a los demas.",
          "AFINAR, GANANCIA, PAN, ATAQUE, SUELTA y el filtro. CINTA cambia tono y duración a la vez; TONO, solo el tono. En las otras páginas, REV lo toca al revés, AUTOCUT corta su golpe anterior y BOMBEO agacha a los demás.",
          "TUNE, GAIN, PAN, ATTACK, RELEASE and the filter. TAPE changes pitch and length together; TONE, pitch only. On the other pages, REV plays it backwards, AUTOCUT cuts its previous hit and DUCK lowers the rest.",
          "调音、增益、声像、起音、释音与滤波。磁带同时改变音高与长度；变调只改变音高。在其他页面，REV 倒放，自切截断它的上一次触发，闪避压低其他音垫。",
          "الدوزنة والكسب والاتزان والهجوم والتلاشي والمرشح. «شريط» يغيّر النغمة والمدة معًا، و«نغمة» تغيّر النغمة وحدها. وفي الصفحات الأخرى REV يعزفه معكوسًا و«قطع تلقائي» يقطع ضربته السابقة و«خفض» ينزل البقية." },
        { "CLIC, en la vista de audio de la CANCION, es el metronomo", "CLIC, en la vista de audio de la CANCIÓN, es el metrónomo",
          "CLICK, in the SONG audio view, is the metronome",
          "歌曲音频视图中的 CLICK 就是节拍器",
          "النقرة، في عرض الصوت للأغنية، هي المترونوم" },
        { "COMPARTIR, en EXPORTAR, manda el ultimo rebote a otra app", "COMPARTIR, en EXPORTAR, manda el último rebote a otra app",
          "SHARE, in EXPORT, sends the last bounce to another app",
          "导出中的分享会把最近一次导出发送到其他应用",
          "مشاركة، في التصدير، ترسل آخر تصدير إلى تطبيق آخر" },
        { "Con el plato en PAD, sus tres mandos mueven los del instrumento", "",
          "With the plate on PAD, its three knobs move the instrument's",
          "面板切到音垫时，三个旋钮控制乐器的旋钮",
          "حين تكون اللوحة على الباد، تحرك مقابضها الثلاثة مقابض الآلة" },
        { "Cuatro idiomas y cuatro carcasas, en AJUSTES > ASPECTO", "",
          "Four languages and four skins, in SETUP > LOOK",
          "四种语言和四种外壳，在设置 > 外观中",
          "أربع لغات وأربعة هياكل، في الإعدادات > المظهر" },
        { "EL SONIDO DEL PAD", "",
          "THE PAD'S SOUND",
          "音垫的声音",
          "صوت الباد" },
        { "EL TEMPO", "",
          "THE TEMPO",
          "速度",
          "التمبو" },
        { "ENSENAMELO, en cada capitulo de esta guia, lo vuelve a senalar", "ENSÉÑAMELO, en cada capítulo de esta guía, lo vuelve a señalar",
          "SHOW ME, in every chapter of this guide, points it out again",
          "本指南每一章的「演示」会再次指给你看",
          "أرني، في كل فصل من هذا الدليل، يشير إليه من جديد" },
        { "El EQ tiene cinco bandas: arrastra un nodo, o mantenlo para abrir su banda", "",
          "The EQ has five bands: drag a node, or hold it to open its band",
          "EQ 有五个频段：拖动节点，或长按打开该频段",
          "للمعادل خمس نطاقات: اسحب عقدة، أو اضغط عليها مطولًا لفتح نطاقها" },
        { "El idioma y las cuatro carcasas. Y la GUIA, que cuenta todo esto con calma y lo vuelve a ensenar capitulo a capitulo.", "El idioma y las cuatro carcasas. Y la GUÍA, que cuenta todo esto con calma y lo vuelve a enseñar capítulo a capítulo.",
          "The language and the four skins. And the GUIDE, which tells all this calmly and shows it again chapter by chapter.",
          "语言和四种外壳。还有指南，它会从容地讲解这一切，并逐章再演示一遍。",
          "اللغة والهياكل الأربعة. والدليل، الذي يشرح كل هذا بهدوء ويعيد عرضه فصلًا فصلًا." },
        { "GRABAR MIC hace lo mismo con el microfono desde la ficha", "GRABAR MIC hace lo mismo con el micrófono desde la ficha",
          "MIC REC does the same with the microphone from the card",
          "麦克风录音在卡片里对麦克风做同样的事",
          "تسجيل الميكروفون يفعل الشيء نفسه بالميكروفون من البطاقة" },
        { "GRABAR Y REMUESTREAR", "",
          "RECORD AND RESAMPLE",
          "录音与重采样",
          "التسجيل والريسامبل" },
        { "GRABAR, en la vista de audio, graba lo que suena encima del arreglo", "",
          "REC, in the audio view, records what plays on top of the arrangement",
          "音频视图中的录音会把正在播放的内容录到编排上",
          "تسجيل، في عرض الصوت، يسجل ما يعزف فوق الترتيب" },
        { "GUARDAR KIT guarda solo los sonidos en la carpeta KITS, para otro proyecto", "",
          "SAVE KIT saves just the sounds into the KITS folder, for another project",
          "保存套件只把声音保存到「套件」文件夹，便于用于其他工程",
          "حفظ الطقم يحفظ الأصوات فقط في مجلد الأطقم، لمشروع آخر" },
        { "ZIP copia la biblioteca a un fichero; IMPORTAR la devuelve sin pisar nada", "",
          "ZIP copies the library into one file; IMPORT brings it back without overwriting",
          "ZIP 把素材库复制成一个文件；导入 把它恢复回来，不覆盖任何内容",
          "ينسخ زر ZIP المكتبة في ملف واحد؛ ويعيدها زر استيراد دون الكتابة فوق شيء" },
        { "GUARDAR mete el proyecto con sus muestras en la biblioteca", "",
          "SAVE puts the project, samples included, in the library",
          "保存会把工程连同采样放进素材库",
          "حفظ يضع المشروع مع عيناته في المكتبة" },
        { "Se abre tocando su nombre, arriba. GUARDAR lo mete con sus muestras; ABRIR y NUEVO avisan antes de tirar lo que no esta guardado.", "Se abre tocando su nombre, arriba. GUARDAR lo mete con sus muestras; ABRIR y NUEVO avisan antes de tirar lo que no está guardado.",
          "Tap its name at the top to get here. SAVE stores it with its samples; OPEN and NEW warn you before throwing away anything unsaved.",
          "点顶部的工程名打开。保存会连同采样存下工程；打开和新建会在丢弃未保存内容前提醒你。",
          "افتحه بلمس اسمه في الأعلى. حفظ يخزنه مع عيناته، وفتح وجديد ينبهانك قبل التخلي عما لم يُحفظ." },
        { "IDIOMA Y CARCASA", "",
          "LANGUAGE AND SKIN",
          "语言与外壳",
          "اللغة والهيكل" },
        { "LA FICHA DE MANDOS", "",
          "THE KNOB CARD",
          "旋钮卡片",
          "بطاقة المقابض" },
        { "La latencia, el bloque y MEDIR, que la mide de verdad. CUADRAR pone tus golpes en la rejilla.", "",
          "Latency, block size and MEASURE, which really measures it. QUANT puts your hits on the grid.",
          "延迟、缓冲块和测量，它会真实地测出延迟。对齐会把你的敲击放到网格上。",
          "الكمون والكتلة وقياس، الذي يقيسه فعلًا. «ضبط» يضع ضرباتك على الشبكة." },
        { "La mesa tiene los PADS y %2 CANALES: cada pad entra en uno, y cada canal lleva sus %1 efectos, la reverb incluida. El RACK dice cuanto de cada canal pasa por cada uno. En CANALES, ENVIOS manda un canal a otros con un knob y un cable: el que recibe hace de RETORNO, con sus efectos.", "La mesa tiene los PADS y %2 CANALES: cada pad entra en uno, y cada canal lleva sus %1 efectos, la reverb incluida. El RACK dice cuánto de cada canal pasa por cada uno. En CANALES, ENVÍOS manda un canal a otros con un knob y un cable: el que recibe hace de RETORNO, con sus efectos.",
          "The mixer has the PADS and %2 CHANNELS: each pad goes into one, and each channel carries its %1 effects, reverb included. The RACK says how much of each channel goes through each one. In CHANNELS, SENDS feeds a channel to others with a knob and a cable: the one that receives works as a RETURN, with its effects.",
          "调音台有音垫和 %2 个通道：每个音垫进入一个通道，每个通道都有自己的 %1 个效果，包括混响。机架决定每个通道有多少经过每个效果。在通道页，发送用旋钮和连线把一个通道送到其他通道：接收的通道就是返回通道，带着自己的效果。",
          "في المازج الباد و%2 قناة: كل باد يدخل قناة، وكل قناة تحمل مؤثراتها الـ%1، والصدى منها. الراك يحدد كم يمر من كل قناة في كل مؤثر. في القنوات، «إرسال» يرسل قناة إلى أخرى بمقبض وكابل: القناة التي تستقبل تعمل «عودة» بمؤثراتها." },
        { "CORTAR parte un bloque, MUDO lo calla y la LUPA acerca un tramo", "",
          "CUT splits a block, MUTE silences it and ZOOM closes in on a stretch",
          "剪切切分片段，静音让它不响，缩放放大一段",
          "قص يقسم كتلة وكتم يسكتها وتكبير يقرّب مقطعًا" },
        { "IZQ y DER mueven el bloque elegido; CORTO y LARGO le quitan o le dan un compas", "IZQ y DER mueven el bloque elegido; CORTO y LARGO le quitan o le dan un compás",
          "LEFT and RIGHT move the selected block; SHORT and LONG take or add a bar",
          "前移和后移移动所选片段；缩短和加长减少或增加一小节",
          "قبل وبعد ينقلان الكتلة المختارة؛ أقصر وأطول ينقصان أو يزيدان مازورة" },
        { "Lo que se hace manteniendo o arrastrando, que no tiene tapa. Ya puedes empezar.", "",
          "What you do by holding or dragging, which has no button. You can start now.",
          "那些通过长按或拖动完成、没有按钮的操作。现在可以开始了。",
          "ما يُفعل بالضغط المطوّل أو السحب، ولا زر له. يمكنك البدء الآن." },
        { "Los efectos con SYNC enganchan su ritmo al tempo; LIBRE lo suelta", "",
          "Effects with SYNC lock their rate to the tempo; FREE releases it",
          "带 SYNC 的效果会把速率锁定到速度；自由则解除锁定",
          "المؤثرات ذات المزامنة تربط معدلها بالتمبو؛ وحر يفكّها" },
        { "Los patrones se colocan en el tiempo, en cuatro carriles", "",
          "Patterns are placed in time, on four lanes",
          "乐句按时间排布在四条轨道上",
          "توضع الأنماط على الزمن، في أربعة مسارات" },
        { "Estos tres mandos mueven el efecto que tengas abierto, y debajo pone lo que hace cada uno. Toca el nombre del efecto y pasan a mover el pad elegido.", "",
          "The three up top move the effect you have open, and below each one says what it does. Tap the effect's name and they move the chosen pad instead.",
          "上方三个旋钮控制当前打开的效果，下方写着各自的作用。点按效果名称，它们就改为控制所选音垫。",
          "المقابض الثلاثة في الأعلى تحرك المؤثر المفتوح، وتحت كل منها ما يفعله. المس اسم المؤثر فتنتقل لتحريك الباد المختار." },
        { "MEDIR la mide de verdad; CUADRAR pone tus golpes en la rejilla", "",
          "MEASURE really measures it; QUANT puts your hits on the grid",
          "测量会真实测出延迟；对齐会把敲击放到网格上",
          "قياس يقيسه فعلًا؛ و«ضبط» يضع ضرباتك على الشبكة" },
        { "MEZCLA Y CANALES", "",
          "MIXER AND CHANNELS",
          "调音台与通道",
          "المازج والقنوات" },
        { "Manten AUTO para vaciar la automatizacion", "Mantén AUTO para vaciar la automatización",
          "Hold AUTO to clear the automation",
          "长按 AUTO 清空自动化",
          "اضغط مطولًا على AUTO لإفراغ الأتمتة" },
        { "Manten un mando del plato y salen todos los del efecto, con su SYNC y sus PRESETS. Toca uno y se queda en ese mando del plato. En REV, DRV, DLY, CHO, FLA y PHA, TIPO cambia el caracter.", "Mantén un mando del plato y salen todos los del efecto, con su SYNC y sus PRESETS. Toca uno y se queda en ese mando del plato. En REV, DRV, DLY, CHO, FLA y PHA, TIPO cambia el carácter.",
          "Hold a plate knob and all of the effect's knobs appear, with its SYNC and PRESETS. Tap one and it stays on that plate knob. On REV, DRV, DLY, CHO, FLA and PHA, TYPE changes the character.",
          "长按面板上的旋钮，效果的所有旋钮都会出现，还有 SYNC 和预设。点按其中一个，它就留在那个面板旋钮上。在 REV、DRV、DLY、CHO、FLA 和 PHA 里，「类型」改变音色。",
          "اضغط مطولًا على مقبض في اللوحة فتظهر كل مقابض المؤثر مع المزامنة والإعدادات المسبقة. المس واحدًا فيبقى على ذلك المقبض. وفي REV وDRV وDLY وCHO وFLA وPHA يغيّر «نوع» الطابع." },
        { "Manten un mando del plato: salen todos, con SYNC y PRESETS, y el que toques se queda", "Mantén un mando del plato: salen todos, con SYNC y PRESETS, y el que toques se queda",
          "Hold a plate knob: all of them appear, with SYNC and PRESETS, and the one you tap stays",
          "长按面板旋钮：全部旋钮连同 SYNC 和预设都会出现，点按的那个会留下",
          "اضغط مطولًا على مقبض في اللوحة: تظهر كلها مع المزامنة والإعدادات المسبقة، والذي تلمسه يبقى" },
        { "PRESETS trae los de fabrica y guarda los tuyos", "PRESETS trae los de fábrica y guarda los tuyos",
          "PRESETS brings the factory ones and saves yours",
          "预设提供出厂预设，也能保存你自己的",
          "الإعدادات المسبقة تجلب ما جاء من المصنع وتحفظ ما تصنعه أنت" },
        { "Parar desarma, para no borrar una buena pasada sin querer", "",
          "Stopping disarms, so a good take is not erased by accident",
          "停止即解除，以免误删一次好的录制",
          "الإيقاف يلغي التفعيل، كي لا تُمحى تسجيلة جيدة دون قصد" },
        { "REC graba lo que oye el microfono en el pad elegido", "REC graba lo que oye el micrófono en el pad elegido",
          "REC records what the microphone hears onto the chosen pad",
          "REC 把麦克风听到的声音录到所选音垫",
          "زر REC يسجل ما يسمعه الميكروفون في الباد المختار" },
        { "REMUESTREAR, en la ficha del pad, graba a un pad lo que suena la maquina", "REMUESTREAR, en la ficha del pad, graba a un pad lo que suena la máquina",
          "RESAMPLE, in the pad card, records what the machine plays onto a pad",
          "音垫卡片里的重采样会把机器正在播放的声音录到一个音垫",
          "الريسامبل، في بطاقة الباد، يسجل ما تعزفه الآلة في باد" },
        { "REV lo toca al reves; AUTOCUT corta su golpe anterior", "REV lo toca al revés; AUTOCUT corta su golpe anterior",
          "REV plays it backwards; AUTOCUT cuts its previous hit",
          "REV 倒放；AUTOCUT 截断它的上一次触发",
          "زر REV يعزفه معكوسًا؛ وAUTOCUT يقطع ضربته السابقة" },
        { "TAP marca el tempo tocando al ritmo. En la vista de audio de la CANCION, CLIC pone el metronomo mientras grabas.", "TAP marca el tempo tocando al ritmo. En la vista de audio de la CANCIÓN, CLIC pone el metrónomo mientras grabas.",
          "TAP sets the tempo as you tap along. In the SONG audio view, CLICK turns on the metronome while you record.",
          "TAP 跟着节奏点按来设定速度。在歌曲的音频视图中，CLICK 会在录音时开启节拍器。",
          "زر TAP يضبط التمبو بالنقر مع الإيقاع. في عرض الصوت للأغنية، النقرة تشغّل المترونوم أثناء التسجيل." },
        { "TAP: toca al ritmo y el tempo lo sigue", "",
          "TAP: tap along and the tempo follows",
          "TAP：跟着节奏点按，速度就会跟上",
          "زر TAP: انقر مع الإيقاع ويتبعه التمبو" },
        { "TIPO cambia el caracter: REV cinco salas, DRV SUAVE, VALVULA, FUZZ o ROTO, DLY DIGITAL, CINTA o ANALOGICO, y CHO, FLA y PHA DIGITAL o ANALOGICO", "TIPO cambia el carácter: REV cinco salas, DRV SUAVE, VÁLVULA, FUZZ o ROTO, DLY DIGITAL, CINTA o ANALÓGICO, y CHO, FLA y PHA DIGITAL o ANALÓGICO",
          "TYPE changes the character: REV five spaces, DRV SOFT, TUBE, FUZZ or BROKEN, DLY DIGITAL, TAPE or ANALOG, and CHO, FLA and PHA DIGITAL or ANALOG",
          "「类型」改变音色：REV 五种空间，DRV 柔和、电子管、法兹或破碎，DLY 数字、磁带或模拟，CHO、FLA 和 PHA 数字或模拟",
          "«نوع» يغيّر الطابع: للصدى خمسة أماكن، وللتشويه ناعم أو صمام أو فاز أو مكسور، وللتأخير رقمي أو شريط أو تناظري، ولـ CHO و FLA و PHA رقمي أو تناظري" },
        { "TRM tiene FORMA y FLT PENDIENTE de 12 o 24 dB; cada preset tambien pone los mandos de mas", "TRM tiene FORMA y FLT PENDIENTE de 12 o 24 dB; cada preset también pone los mandos de más",
          "TRM has SHAPE and FLT a 12 or 24 dB SLOPE; each preset also sets the extra knobs",
          "TRM 有「波形」，FLT 有 12 或 24 dB 的「斜率」；每个预设也会设置额外的旋钮",
          "للتريمولو «شكل» وللمرشح «ميل» 12 أو 24 dB؛ وكل إعداد مسبق يضبط المقابض الإضافية أيضًا" },
        { "Toca el nombre del efecto en el plato y los tres mandos pasan al pad elegido", "",
          "Tap the effect's name on the plate and the three knobs move to the chosen pad",
          "点按面板上的效果名称，三个旋钮就转到所选音垫",
          "المس اسم المؤثر في اللوحة فتنتقل المقابض الثلاثة إلى الباد المختار" },
        { "Un evento por paso y por mando, y el ultimo gana", "Un evento por paso y por mando, y el último gana",
          "One event per step and per knob, and the last one wins",
          "每步每个旋钮一个事件，以最后一个为准",
          "حدث واحد لكل خطوة ولكل مقبض، والأخير هو الذي يبقى" },
        { "Un sintetizador en un pad: eliges familia y preset, y el pad se toca como una tecla. Su ficha trae doce mandos.", "",
          "A synth on a pad: pick a family and a preset, and the pad plays like a key. Its card has twelve knobs.",
          "音垫上的合成器：选择类别和预设，音垫就像琴键一样演奏。它的卡片有十二个旋钮。",
          "مركب صوت على باد: تختار العائلة والإعداد المسبق، ويُعزف الباد كمفتاح. بطاقته فيها اثنا عشر مقبضًا." },
        { "Un teclado por cable toca los pads, y lo que suena sale como notas hacia otro aparato.", "",
          "A wired keyboard plays the pads, and what plays goes out as notes to another device.",
          "有线键盘可以演奏音垫，正在播放的内容会作为音符发送到其他设备。",
          "لوحة مفاتيح موصولة بسلك تعزف البادات، وما يعزف يخرج نوتات إلى جهاز آخر." },
        { "TIME",           "TIEMPO",         "TIME",       "时间",       "زمن" },
        { "FBK",            "REALIM",         "FBK",        "反馈",       "ارتجاع" },
        { "BITS",           "",         "BITS",       "位深",       "بِتّات" },
        { "RATE",           "MUESTREO",         "RATE",       "采样率",     "معدل" },
        { "SIZE",           "TAMAÑO",         "SIZE",       "空间",       "حجم" },
        { "DAMP",           "AMORT.",         "DAMP",       "阻尼",       "تخميد" },
        { "PREVIO",         "",         "PREDELAY",   "预延迟",     "تأخير أولي" },
        { "VOCAL",          "",         "VOWEL",      "元音",       "حرف علة" },
        { "PLIEGUE",        "",         "FOLD",       "折叠",       "طي" },
        { "CANTIDAD",       "",         "AMOUNT",     "数量",       "المقدار" },
        //  Los dos del EQ. ANCHO ya tiene fila -es la misma palabra y el mismo
        //  sentido que el ancho estereo de un pad: cuanto ocupa- asi que se
        //  reaprovecha; SALIDA no la tenia. Ver fxDefs.
        { "SALIDA",         "",         "OUTPUT",     "输出",       "خرج" },
    //  LOS DE MODULACION. `RATE` ya existe -es el de BIT- y en chino dice
    //  采样率, o sea «frecuencia de muestreo»: un LFO no es eso. Clave propia,
    //  que es el mecanismo de `TONE|fx` y por lo mismo — reaprovechar una
    //  clave por parecerse en espanol sale mal en las otras tres.
    { "RATE|lfo",       "VEL",      "RATE",       "速率",       "سرعة" },
    { "PROF",           "",         "DEPTH",      "深度",       "عمق" },
    //  LA VUELTA DE LA RECETA, y no reaprovecha «ATRAS»: esa es la
    //  herramienta que desplaza el patron -en chino dice «mover»- y es
    //  literalmente la clave que ya costo una medida en el tour.
    { "VOLVER",         "",         "REVERT",     "还原",       "استرجاع" },
    //  EL PIE DICE LAS DOS COSAS QUE NO SE DEDUCEN MIRANDO LA FICHA: que el
    //  teclado suena mientras lo tengas TOCADO -un gesto escondido, que es la
    //  mitad de por que existe un renglon de ayuda- y que los doce mandos
    //  afinan la receta con VOLVER al lado. Lo que se CAE es «las flechas
    //  cambian el preset», que es la escalera de siempre: esas dos tapas se
    //  ven, llevan el nombre del preset pintado entre ellas y no hay nada que
    //  explicar. Y las dos mitades van en UNA fila porque son un solo renglon:
    //  con dos, la de arriba se quedo sin un solo cliente el dia que el pie se
    //  reescribio, y una fila sin cliente se retira.
    //  Y DOS FILAS Y NO UNA, elegidas por `Sintes::Familia::sostiene`. La
    //  primera mitad de la frase -«suena mientras lo tengas tocado»- es FALSA
    //  en NUEVE de las veinticuatro: piano electrico, plucks, campanas, cuerda
    //  pulsada, mazos, claves, arpas, pianos y sitar no sostienen, se acaban
    //  solas, y eso no es una excepcion sino lo que `triggerPad` ya decide con
    //  ese mismo campo. Aqui decia «siete de las dieciseis», que era verdad
    //  hasta que entraron las ocho familias nuevas: contado sobre
    //  `SintesTabla.inc`, **quince sostienen y nueve no**. Un renglon de
    //  ayuda que promete un gesto que en nueve instrumentos de veinticuatro
    //  hace otra cosa es peor que no decir nada - es literalmente lo que ya costo
    //  una tanda entera en la ficha de GESTOS. No cuesta un pixel: la frase
    //  corta mide menos.
    { "El teclado suena mientras lo tengas tocado. Los doce mandos afinan este preset y VOLVER lo devuelve.", "",
      "The keys sound while you hold them. The twelve knobs tune this preset and REVERT puts it back.",
      "按住琴键即持续发声。十二个旋钮调节这个音色，还原可恢复原状。",
      "تصدر المفاتيح الصوت ما دمت ضاغطا عليها. المقابض الاثنا عشر تضبط هذا الإعداد المسبق، واسترجاع يعيده." },
    { "El teclado suena y cada nota se acaba sola. Los doce mandos afinan este preset y VOLVER lo devuelve.", "",
      "The keys sound and each note ends on its own. The twelve knobs tune this preset and REVERT puts it back.",
      "按下琴键即发声，每个音会自行结束。十二个旋钮调节这个音色，还原可恢复原状。",
      "تصدر المفاتيح الصوت وتنتهي كل نوتة من تلقاء نفسها. المقابض الاثنا عشر تضبط هذا الإعداد المسبق، واسترجاع يعيده." },
    //  LOS DOCE MANDOS DE UN INSTRUMENTO, que son la QUINTA tabla que llega
    //  por INDICE — `Sintes::mando (familia, i)`, o sea que aqui no hay
    //  literal que recoger, igual que los `param[]` de un efecto y las
    //  cuatro tablas que `Tests/lang.py` ya lee del fuente.
    //
    //  CON SUFIJO LOS CINCUENTA, y no reaprovechando las filas que ya
    //  existen con la misma palabra en espanol -RESO, ANCHO, TIEMPO,
    //  ATAQUE-. Un parametro de efecto y un mando de instrumento coinciden
    //  en espanol y no tienen por que coincidir en las otras tres: el RESO
    //  de un filtro es 共振 y el de un cuerpo que resuena puede no serlo, y
    //  ahi la clave compartida no se puede deshacer sin tocar las dos
    //  familias. Es el mecanismo de `TONE|fx` y de `RATE|lfo`, aplicado de
    //  una vez a una familia entera en vez de fila a fila cuando duela.
    { "AIRE|ins",            "",           "AIR",          "气声",          "هواء" },
    { "ALIENTO|ins",           "",           "BREATH",       "气息",           "نفَس" },
    { "ANCHO|ins",           "",           "WIDTH",        "宽度",          "عرض" },
    { "ARCO|ins",            "",           "BOW",          "弓压",          "قوس" },
    { "ARMONICO|ins",        "ARMÓNICO",           "HARM",         "泛音",          "توافقي" },
    { "ATAQUE|ins",          "",           "ATTACK",       "起音",          "هجوم" },
    { "BALANCE|ins",         "",           "BALANCE",      "平衡",          "توازن" },
    { "BARRIDO|ins",           "",           "SWEEP",        "扫频",           "مسح" },
    { "BRILLO|ins",          "",           "TONE",         "亮度",          "سطوع" },
    { "CAIDA|ins",           "CAÍDA",           "DECAY",        "衰减",          "تلاشٍ" },
    { "CAE EN|ins",          "",           "DECAY TO",     "衰减至",         "يتلاشى إلى" },
    { "CAIDA ENV|ins",       "CAÍDA ENV",           "DECAY",        "包络衰减",        "تلاشي الغلاف" },
    { "CAIDA TONO|ins",      "CAÍDA TONO",           "PITCH DEC",    "音高衰减",        "تلاشي النغمة" },
    { "CAJA|ins",              "",           "BOARD",        "音板",           "لوح" },
    { "CENTRO|ins",          "",           "CENTRE",       "中心",          "مركز" },
    { "CHIFF|ins",             "",           "CHIFF",        "气声",           "نفخة" },
    { "CIERRE|ins",            "",           "CLOSE",        "闭合",           "إغلاق" },
    { "CRIN|ins",              "",           "HAIR",         "弓毛",           "شعر" },
    { "CUANTOS|ins",         "CUÁNTOS",           "COUNT",        "数量",          "عدد" },
    { "CUERPO|ins",          "",           "BODY",         "共鸣",          "جسم" },
    { "DEDO|ins",            "",           "PLUCK",        "拨弦",          "نقر" },
    { "DESAFINE|ins",        "",           "DETUNE",       "失谐",          "إزاحة" },
    { "DISPERSA|ins",        "",           "SPREAD",       "扩散",          "انتشار" },
    { "DRON|ins",              "",           "DRONE",        "持续音",          "درون" },
    { "ENTRADA|ins",         "",           "BREATH",       "吹入",          "نفَس" },
    { "FILTRO|ins",          "",           "FILTER",       "滤波",          "مرشّح" },
    { "FORMA|ins",           "",           "SHAPE",        "波形",          "شكل" },
    { "FUELLE|ins",            "",           "BELLOWS",      "风箱",           "منفاخ" },
    { "GEMELA|ins",            "",           "TWIN",         "双弦",           "توأم" },
    { "GOLPE|ins",           "",           "STRIKE",       "敲击",          "ضربة" },
    { "IMPARES|ins",         "",           "ODD",          "奇次",          "فردي" },
    { "INARMONICO|ins",      "INARMÓNICO",           "INHARM",       "非谐",          "لاتوافقي" },
    { "INCLINA|ins",         "",           "TILT",         "倾斜",          "ميل" },
    { "INDICE|ins",          "ÍNDICE",           "INDEX",        "指数",          "مؤشر" },
    { "LENGUETA|ins",          "LENGÜETA",           "REED",         "簧片",           "ريشة" },
    { "LESLIE|ins",          "",           "LESLIE",       "旋转",          "ليزلي" },
    { "MARTILLO|ins",        "",           "HAMMER",       "音锤",          "مطرقة" },
    { "MEZCLA|ins",            "",           "MIXTURE",      "混合",           "مزيج" },
    { "MODULA|ins",          "",           "MOD",          "调制",          "تعديل" },
    { "MUERTE|ins",          "",           "MUTE",         "制音",          "كتم" },
    { "MUSETTE|ins",           "",           "MUSETTE",      "颤音",           "موزيت" },
    { "PARCIAL 1|ins",       "",           "PART 1",       "分音 1",        "جزئي 1" },
    { "PARCIAL 2|ins",       "",           "PART 2",       "分音 2",        "جزئي 2" },
    { "PASO ALTO|ins",       "",           "HI PASS",      "高通",          "تمرير عال" },
    { "PERCU|ins",           "",           "PERC",         "打击",          "طرق" },
    { "PERDIDA|ins",         "PÉRDIDA",           "LOSS",         "损耗",          "فقد" },
    { "PROFUNDO|ins",        "",           "DEPTH",        "深度",          "عمق" },
    { "PULSO|ins",           "",           "PULSE",        "脉宽",          "نبضة" },
    { "Q|ins",               "",           "Q",            "Q",           "Q" },
    { "QUINTA|ins",            "",           "FIFTH",        "五度",           "خامسة" },
    { "RAZON|ins",           "RAZÓN",           "RATIO",        "比率",          "نسبة" },
    { "RAZON 1|ins",         "RAZÓN 1",           "RATIO 1",      "比率 1",        "نسبة 1" },
    { "RAZON 2|ins",         "RAZÓN 2",           "RATIO 2",      "比率 2",        "نسبة 2" },
    { "RAZON A|ins",           "RAZÓN A",           "RATIO A",      "比率 A",         "نسبة أ" },
    { "RAZON B|ins",           "RAZÓN B",           "RATIO B",      "比率 B",         "نسبة ب" },
    { "REALIMENTA|ins",        "",           "FEEDBACK",     "反馈",           "تغذية" },
    { "RESO|ins",            "",           "RESO",         "共振",          "رنين" },
    { "RUIDO|ins",           "",           "NOISE",        "噪声",          "ضجيج" },
    { "SATURA|ins",          "",           "DRIVE",        "驱动",          "إشباع" },
    { "SENS|ins",            "",           "SENS",         "力度灵敏",        "حساسية" },
    { "SIMPATICAS|ins",        "SIMPÁTICAS",           "SYMPATH",      "共鸣弦",          "متعاطفة" },
    { "SOSTEN|ins",          "SOSTÉN",           "SUSTAIN",      "延音",          "استمرار" },
    { "SOBREPASO|ins",       "",           "OVERSHOOT",    "超冲",          "تجاوز" },
    { "SOPLO|ins",           "",           "BLOW",         "气流",          "نفخ" },
    { "SUB|ins",             "",           "SUB",          "超低",          "تحت" },
    { "ESCALA|ins",          "",           "KEY SCALE",    "按键缩放",        "تدرج المفتاح" },
    { "SUELTA|ins",          "",           "RELEASE",      "释音",          "إفلات" },
    { "TIEMPO|ins",          "",           "TIME",         "时间",          "زمن" },
    { "TUBO|ins",              "",           "TUBE",         "管身",           "أنبوب" },
    { "VELOCIDAD|ins",       "",           "SPEED",        "速度",          "سرعة" },
    { "VENTANA|ins",           "",           "WINDOW",       "窗宽",           "نافذة" },
    { "VIBRATO|ins",         "",           "VIBRATO",      "颤音",          "فيبراتو" },
    { "VIENTO|ins",            "",           "WIND",         "风压",           "رياح" },
    { "VOCAL|ins",           "",           "VOWEL",        "元音",          "حرف علة" },
    { "ZUMBIDO|ins",           "",           "BUZZ",         "嗡鸣",           "طنين" },
        //  AUTO no pasa por T() como palabra traducida sino como CLAVE: en las
        //  cuatro lenguas se dice igual y es la abreviatura que cualquier
        //  aparato usa para la automatizacion, como MIDI o XY.
        { "AUTO",           "",         "AUTO",       "AUTO",       "AUTO" },
        { "AUTO grabando - manten pulsado para borrar", "AUTO grabando · mantén pulsado para borrar",
          "AUTO recording · hold to clear",
          "AUTO 录制中 · 长按清除",
          "الأتمتة AUTO تسجل · اضغط مطولا للمسح" },
        { "AUTO: %1 eventos", "",       "AUTO: %1 events",
                                                      "AUTO：%1 个事件",
                                                                  "الأتمتة AUTO: %1 حدث" },
        { "AUTO vacio",     "AUTO vacío",         "AUTO cleared", "AUTO 已清空", "الأتمتة AUTO فارغة" },
        { "AUTO lleno: %1 eventos", "", "AUTO full: %1 events",
                                                      "AUTO 已满：%1 个事件",
                                                                  "الأتمتة AUTO ممتلئة: %1 حدث" },
        { "EQ - arrastra el nodo", "EQ · arrastra el nodo",  "EQ · drag the node",
                                                      "EQ · 拖动节点",
                                                                  "المعادل · اسحب العقدة" },

        // --- SEC sheet -----------------------------------------------------
        { "PASOS",          "",         "STEPS",      "步数",       "خطوات" },
        //  The second page of the card: one step, not all of them. Kept short
        //  in every language - it is a tab caption sharing a row with another.
        { "PASO",           "",         "STEP",       "单步",       "خطوة" },
        { "toca un paso en PASOS para editarlo", "",
                                        "tap a step in STEPS to edit it",
                                                      "在步数页点一个步来编辑",
                                                                  "المس خطوة في صفحة الخطوات لتحريرها" },
        { "editando el paso %1", "",    "editing step %1",
                                                      "正在编辑第 %1 步", "تحرير الخطوة %1" },
        { "PATRON",         "PATRÓN",         "PATTERN",    "乐句",       "نمط" },
        { "LARGO",          "",         "LENGTH",     "长度",       "الطول" },
        { "CADENA",         "",         "CHAIN",      "串联",       "سلسلة" },
        { "NOTA DEL PASO",  "",         "STEP NOTE",  "该步音符", "نوتة الخطوة" },
        //  Los cuatro de la tira que va debajo de la rejilla. NOTA y REPETIR
        //  son nuevos: la pagina PASO los llamaba "NOTA DEL PASO" y "GOLPE"
        //  porque alli habia sitio para el nombre largo, y en la tira la
        //  columna mide la mitad.
        { "NOTA",           "",         "NOTE",       "音符",       "نوتة" },
        { "EUCLIDES",       "",         "EUCLID",     "欧几里得",   "إقليدس" },
        { "COPIAR FILA",    "",         "COPY ROW",   "复制该行",   "نسخ الصف" },
        { "PEGAR FILA",     "",         "PASTE ROW",  "粘贴该行",   "لصق الصف" },
        { "Fila del pad %1 copiada", "",
          "Pad %1 row copied", "已复制音垫 %1 的行", "تم نسخ صف الباد %1" },
        { "Fila pegada en el pad %1", "",
          "Row pasted into pad %1", "已粘贴到音垫 %1", "تم لصق الصف في الباد %1" },
        { "BLOQUE",         "",         "BLOCK",      "片段",       "كتلة" },
        { "LAPIZ",          "LÁPIZ",         "PENCIL",     "铅笔",       "قلم" },
        { "GOMA",           "",         "ERASE",      "橡皮",       "ممحاة" },
        { "TIJERAS",        "",         "CUT",        "剪刀",       "مقص" },
        { "LUPA",           "",         "ZOOM",       "缩放",       "تكبير" },
        { "Bloque partido", "",
          "Block split", "块已分割", "تم تقسيم الكتلة" },
        { "Bloque de %1 pasos", "",
          "Block is %1 steps", "块为 %1 步", "الكتلة %1 خطوة" },
        { "1 bloque copiado", "",
          "1 block copied", "已复制 1 个块", "تم نسخ كتلة واحدة" },
        { "%1 bloques copiados", "",
          "%1 blocks copied", "已复制 %1 个块", "تم نسخ %1 كتلة" },
        { "Tramo borrado", "",
          "Range deleted", "区段已删除", "تم حذف المقطع" },
        { "Tramo cortado", "",
          "Range cut", "区段已剪切", "تم قص المقطع" },
        { "CLIP",           "",         "CLIP",       "片段",       "مقطع" },
        { "TOMA",           "",         "TAKE",       "录音片段",   "التسجيل" },
        //  Los nombres que pone la app cuando nadie los ha puesto: son datos desde
        //  que se escriben, pero los lee una persona (textos#37).
        { "TOMA %1",        "",         "TAKE %1",    "录音片段 %1", "تسجيل %1" },
        { "PROYECTO %1",    "",         "PROJECT %1", "工程 %1",    "مشروع %1" },
        { "Pad %1",         "",         "Pad %1",     "音垫 %1",    "باد %1" },
        { "Fila vacia",     "Fila vacía",         "Row cleared", "该行已清空", "تم مسح الصف" },
        { "%1 golpes repartidos en %2 pasos", "",
          "%1 hits spread over %2 steps", "%1 个音符分布在 %2 步中",
          "الضربات: %1 موزعة على %2 خطوة" },
        { "1 golpe repartido en %1 pasos", "",
          "1 hit spread over %1 steps", "1 个音符分布在 %1 步中",
          "ضربة واحدة على %1 خطوة" },
        { "toca un paso en la rejilla y sus mandos salen debajo", "",
          "tap a step in the grid and its controls appear below",
          "点击网格中的某一步，其控制项会出现在下方",
          "المس خطوة في الشبكة وتظهر مفاتيحها بالأسفل" },
        { "REPETIR",        "",         "REPEAT",     "重复",       "تكرار" },
        { "GOLPE",          "",         "HIT",        "力度",       "الضربة" },
        { "SWING",          "",         "SWING",      "摇摆",       "سوينغ" },
        { "BLOQUEOS",       "",         "P-LOCKS",    "参数锁定",   "قفل المعامل" },
        //  Elegir donde cae el rebote. Ver ProjectStore::setExports.
        { "CAMBIAR",        "",         "CHANGE",     "更改",       "تغيير" },
        //  LOS QUINCE PASOS DEL TOUR. Ver ZatiTour: son quince titulos y quince
        //  cuerpos, y van aqui como todo lo que se lee.
        { "LOS PADS",       "",         "THE PADS",   "音垫",       "البادات" },
        { "CUATRO BANCOS",  "",         "FOUR BANKS", "四个音色库", "أربعة بنوك" },
        { "CARGAR, GRABAR, TOCAR", "",
          "LOAD, RECORD, PLAY", "载入、录音、播放", "تحميل وتسجيل وعزف" },
        { "LOS EFECTOS",    "",         "THE EFFECTS", "效果",       "المؤثرات" },
        { "LOS TRES MANDOS", "",        "THE THREE KNOBS", "三个旋钮", "المقابض الثلاثة" },
        { "LA REJILLA DE PASOS", "",    "THE STEP GRID", "步进网格", "شبكة الخطوات" },
        { "LO QUE HACE UN PASO", "",    "WHAT A STEP DOES", "每一步的作用", "ما تفعله الخطوة" },
        { "EL PIANO",       "",         "THE PIANO",  "钢琴",       "البيانو" },
        { "EL PATRON ENTERO", "EL PATRÓN ENTERO",       "THE WHOLE PATTERN", "整个乐句", "النمط كله" },
        { "DENTRO DE UN PAD", "",       "INSIDE A PAD", "音垫内部", "داخل الباد" },
        { "LA MESA Y EL RACK", "",      "MIXER AND RACK", "混音台与机架", "المازج والراك" },
        { "LA CANCION",     "LA CANCIÓN",         "THE SONG",   "歌曲",       "الأغنية" },
        { "SACARLO DE AQUI", "SÁCALO DE AQUÍ",        "TAKE IT OUT", "导出成品", "أخرجه من هنا" },
        { "Y LO DEMAS",     "Y LO DEMÁS",         "AND THE REST", "其余部分", "وما تبقى" },

        { "Un sampler entero en el telefono. Este recorrido senala cada pieza en su "
          "sitio; se salta cuando quieras y se vuelve a abrir desde AJUSTES.", "Un sampler entero en el teléfono. Este recorrido señala cada pieza en su sitio; se salta cuando quieras y se vuelve a abrir desde AJUSTES.",
          "A whole sampler on your phone. This tour points at each piece where it "
          "actually is; skip it whenever you like and reopen it from SETUP.",
          "手机上的完整采样器。本导览会逐一指出每个部件的实际位置；可随时跳过，也可在设置中重新打开。",
          "آلة أخذ عينات كاملة في الهاتف. تشير هذه الجولة إلى كل قطعة في مكانها؛ "
          "تخطَّها متى شئت وأعد فتحها من الإعدادات." },

        { "Dieciseis a la vista. Toca uno y suena; mantenlo pulsado y se abre todo "
          "lo que se le puede hacer.", "Dieciséis a la vista. Toca uno y suena; mantenlo pulsado y se abre todo lo que se le puede hacer.",
          "Sixteen on screen. Tap one and it sounds; hold it and everything you can "
          "do to it opens up.",
          "屏幕上十六个。轻触即发声；长按可打开该音垫的全部设置。",
          "ستة عشر على الشاشة. المس واحدًا فيصدر صوتًا؛ واستمر بالضغط ليفتح كل ما يمكن فعله به." },

        { "A, B, C y D: sesenta y cuatro pads en total. La rejilla ensena uno y "
          "los otros tres siguen sonando.", "A, B, C y D: sesenta y cuatro pads en total. La rejilla enseña uno y los otros tres siguen sonando.",
          "A, B, C and D: sixty-four pads in all. The grid shows one and the other "
          "three keep playing.",
          "A、B、C、D 共六十四个音垫。网格只显示一组，其余三组照常发声。",
          "البنوك A وB وC وD: أربعة وستون بادًا. تعرض الشبكة واحدًا وتستمر الثلاثة الأخرى في العزف." },

        //  EL CUARTO PASO CIERRA LA BIENVENIDA, asi que su texto nombra las dos
        //  salidas. Y la clave es el texto ENTERO: la tanda de las ranuras
        //  reescribio el paso 5 en ZatiTour y dejo aqui la clave vieja, o sea
        //  un paso que salia en espanol en las cuatro compilaciones sin que
        //  ninguna regla lo viera. Los quince pasos llegan por INDICE.
        { "CARGAR trae un fichero a un pad. REC graba lo que oiga el microfono. "
          "PLAY pone en marcha el patron. Con esto ya se toca: EMPEZAR cierra "
          "esto y VER MAS sigue con el secuenciador, los efectos y lo demas.", "CARGAR trae un fichero a un pad. REC graba lo que oiga el micrófono. PLAY pone en marcha el patrón. Con esto ya se toca: EMPEZAR cierra esto y VER MÁS sigue con el secuenciador, los efectos y lo demás.",
          "LOAD brings a file into a pad. REC records whatever the microphone "
          "hears. PLAY starts the pattern. That is enough to play: START closes "
          "this and MORE goes on with the sequencer, the effects and the rest.",
          "载入可将文件放入音垫，录音可采集麦克风输入，播放则启动乐句。这样就能演奏了："
          "开始会关闭导览，了解更多则继续介绍音序器、效果器等其余部分。",
          "«تحميل» يجلب ملفًا إلى باد، و«تسجيل» يسجل ما يسمعه الميكروفون، و«تشغيل» يبدأ النمط. "
          "بهذا يمكنك العزف: «ابدأ» يغلق هذه الجولة و«المزيد» يتابع مع المتتابع والمؤثرات وبقية الأشياء." },

        //  Enumerarlos por su nombre valia cuando la fila ERA la lista. Con
        //  ranuras y un menu detras, esa frase se queda vieja con cada efecto
        //  que entra: se dice lo que la fila ES y no cuantos hay dentro.
        { "Seis ranuras de efectos. Toca un «+» para elegir uno; tocar un efecto "
          "puesto lo enciende o lo apaga. Son del CANAL del pad elegido: cambiar "
          "de pad cambia la fila.", "Seis ranuras de efectos. Toca un «+» para elegir uno; tocar un efecto puesto lo enciende o lo apaga. Son del CANAL del pad elegido: cambiar de pad cambia la fila.",
          "Six effect slots. Tap a «+» to pick one; tapping an effect that is in "
          "switches it on or off. They belong to the CHANNEL of the chosen pad: "
          "changing pad changes the row.",
          "六个效果插槽。点「+」选择效果；点已放入的效果可开关它。"
          "插槽属于所选音垫所在的通道：切换音垫即切换该行。",
          "ست خانات للمؤثرات. المس «+» لتختار مؤثرًا؛ ولمس مؤثر موضوع يشغّله أو يطفئه. "
          "هي ملك للقناة التي فيها الباد المختار: تغيير الباد يغير الصف." },

        { "Dieciseis pasos por dieciseis pads. Toca una casilla y ese pad suena "
          "ahi; arrastra el dedo para escribir varias seguidas.", "Dieciséis pasos por dieciséis pads. Toca una casilla y ese pad suena ahí; arrastra el dedo para escribir varias seguidas.",
          "Sixteen steps by sixteen pads. Tap a cell and that pad plays there; "
          "drag your finger to write several in a row.",
          "十六步乘十六个音垫。点触格子即让该音垫在此发声；拖动手指可连续写入多个。",
          "ستة عشر خطوة في ستة عشر بادًا. المس خلية فيُعزف ذلك الباد هناك؛ واسحب إصبعك لكتابة عدة خلايا متتالية." },

        { "Con un paso tocado salen debajo sus mandos: NOTA, GOLPE, REPETIR y CORTE. ATAQUE, SUELTA, INICIO y PAN van con ellos o en PATRON. No tocan los otros pasos.",
          "Con un paso tocado salen debajo sus mandos: NOTA, GOLPE, REPETIR y CORTE. ATAQUE, SUELTA, INICIO y PAN van con ellos o en PATRÓN. No tocan los otros pasos.",
          "Tap a step and its controls appear underneath: NOTE, HIT, REPEAT and CUTOFF. ATTACK, RELEASE, START and PAN sit with them or in PATTERN. They change that step only.",
          "选中一步后，其控制出现在下方：音符、力度、重复与截止。起音、释音、起点与声像与它们在一起或在乐句页。只改变这一步。",
          "عند لمس خطوة تظهر مقابضها أسفلها: النوتة والضربة والتكرار والقطع. والهجوم والتلاشي والبداية والاتزان معها أو في «نمط». ولا تغيّر إلا تلك الخطوة." },

        { "La misma musica por tono en vez de por pasos. Varias notas en una "
          "columna son un acorde, y arrastrando se estira lo que dura cada una. "
          "La regla de arriba coge un tramo entero y un toque en ella marca donde "
          "pega; pellizca para ver de medio compas a cuatro.", "La misma música por tono en vez de por pasos. Varias notas en una columna son un acorde, y arrastrando se estira lo que dura cada una. La regla de arriba coge un tramo entero y un toque en ella marca donde pega; pellizca para ver de medio compás a cuatro.",
          "The same music by pitch instead of by step. Several notes in one column "
          "make a chord, and dragging stretches how long each one lasts. The ruler "
          "on top grabs a whole span and a tap on it marks where paste lands; pinch "
          "to see from half a bar to four.",
          "以音高而非步进来书写同一段音乐。同一列的多个音符构成和弦，拖动可延长每个音符的时值。"
          "顶部标尺可整段选取，轻触标尺可标记粘贴位置；双指捏合可从半小节看到四小节。",
          "الموسيقى نفسها بالنغمة بدل الخطوة. عدة نوتات في عمود واحد تكوّن وترًا، "
          "والسحب يمدّ مدة كل نوتة. المسطرة في الأعلى تحدد مقطعًا كاملًا ونقرة عليها "
          "تعلّم موضع اللصق؛ اقرص لترى من نصف مازورة إلى أربع." },

        { "Aqui vive lo que le pasa al patron entero: cadena, desplazar, doblar, "
          "humanizar, copiar y pegar, swing y rejilla.", "Aquí vive lo que le pasa al patrón entero: cadena, desplazar, doblar, humanizar, copiar y pegar, swing y rejilla.",
          "This is where whatever happens to the whole pattern lives: chain, nudge, "
          "double, humanise, copy and paste, swing and grid.",
          "这里是作用于整个乐句的操作：串联、位移、加倍、人性化、复制粘贴、摇摆与网格。",
          "هنا يعيش ما يحدث للنمط كله: السلسلة والإزاحة والمضاعفة والأنسنة "
          "والنسخ واللصق والسوينغ والشبكة." },

        { "La onda del pad suena de INICIO a FIN, con SUAVE IN y SUAVE OUT en los bordes, y BUCLE la repite. AUTO CHOP parte un break por sus golpes y lo reparte por los pads.", "",
          "The pad's wave plays from START to END, with FADE IN and FADE OUT at the edges, and LOOP repeats it. AUTO CHOP splits a break at its hits and spreads it across the pads.",
          "音垫的波形从起点播放到终点，两端有淡入与淡出，循环会重复它。自动切片会按鼓点切开一段循环并分配到各音垫。",
          "موجة الباد تعزف من البداية إلى النهاية، مع تلاشٍ عند الطرفين، والحلقة تكررها. و«التقطيع التلقائي» يقسم اللفة عند ضرباتها ويوزعها على البادات." },

        { "Los patrones colocados en el tiempo, en cuatro carriles. Un bloque "
          "dura los PASOS que ocupa: se parte con las tijeras y se copia medio.", "",
          "The patterns placed in time, across four lanes. A block lasts the STEPS "
          "it occupies: cut it with the scissors and copy just half.",
          "将乐句排布在时间轴的四条轨道上。区块的长度以步为单位：可用剪刀切开，只复制其中一半。",
          "الأنماط موضوعة في الزمن على أربعة مسارات. تدوم الكتلة بعدد الخطوات التي "
          "يشغلها: يُقسّم بالمقص ويُنسخ نصفه." },

        { "La mezcla entera o una pista por pad, en WAV o en OGG, y a la carpeta "
          "que tu elijas.", "La mezcla entera o una pista por pad, en WAV o en OGG, y a la carpeta que tú elijas.",
          "The whole mix or one track per pad, as WAV or OGG, and into whichever "
          "folder you choose.",
          "可导出整体混音或每个音垫一条分轨，格式为 WAV 或 OGG，并写入你选择的文件夹。",
          "المزيج كاملًا أو مسارًا لكل باد، بصيغة WAV أو OGG، وإلى المجلد الذي تختاره." },

        { "%1 en %2", "",
          "%1 in %2",
          "%2 中的 %1", "%1 في %2" },
        { "CARPETA DE EXPORTAR", "",
          "EXPORT FOLDER",
          "导出文件夹", "مجلد التصدير" },
        { "entra donde quieras y pulsa USAR ESTA CARPETA", "",
          "go wherever you like and press USE THIS FOLDER",
          "进入任意文件夹后按“使用此文件夹”", "ادخل حيث تشاء ثم اضغط استخدم هذا المجلد" },
        { "USAR ESTA CARPETA", "",
          "USE THIS FOLDER",
          "使用此文件夹", "استخدم هذا المجلد" },
        { "Esa carpeta no deja escribir - prueba otra", "Esa carpeta no deja escribir · prueba otra",
          "That folder will not accept a write · try another",
          "该文件夹不可写，请换一个", "هذا المجلد لا يقبل الكتابة · جرّب غيره" },
        { "El rebote caera en %1", "El rebote caerá en %1",
          "The bounce will land in %1",
          "导出将写入 %1", "سيقع التصدير في %1" },
        //  Las dos hermanas, de la misma tanda: ver ProjectStore::Carpeta.
        { "Los proyectos viven en %1", "",
          "Projects live in %1",
          "工程保存在 %1", "المشاريع في %1" },
        { "Los sonidos salen de %1", "",
          "Samples come from %1",
          "音色来自 %1", "الأصوات من %1" },
        { "SONIDOS", "",  "SAMPLES", "音色", "أصوات" },
        //  La cuarta carpeta, de la misma tanda que pidio «kits y demas».
        { "KITS", "",  "KITS", "套件", "أطقم" },
        //  La tapa de la carpeta del rebote, en el panel de las cuatro: dice
        //  que carpeta es, como sus tres hermanas.
        { "REBOTE", "",  "BOUNCE", "导出", "التصدير" },
        { "Los kits viven en %1", "",
          "Kits live in %1",
          "套件保存在 %1", "الأطقم في %1" },
        { "SIN CANAL", "",  "NO CHANNEL", "无通道", "بلا قناة" },

        //  EL TOUR DE BIENVENIDA. ATRAS y EMPEZAR llevan clave propia porque
        //  esas dos palabras ya existen en la tabla con OTRO sentido - ATRAS
        //  es la herramienta que desplaza el patron, y en chino dice "mover"; y
        //  EMPEZAR es el titulo del primer capitulo del manual. Una clave que
        //  se reaprovecha por parecerse en espanol sale mal en las otras tres.
        { "TOUR",           "",         "TOUR",       "导览",       "جولة" },
        { "TOUR ATRAS",     "ATRÁS",    "BACK",       "返回",       "رجوع" },
        { "SALTAR",         "",         "SKIP",       "跳过",       "تخطٍ" },
        { "SIGUIENTE",      "",         "NEXT",       "下一步",     "التالي" },
        { "TOUR EMPEZAR",   "EMPEZAR",  "START",      "开始",       "ابدأ" },
        //  LA PUERTA A LOS ONCE QUE QUEDAN. Clave propia, como ATRAS y
        //  EMPEZAR y por lo mismo: «VER MAS» suelto se reaprovecharia el dia
        //  que otra pantalla necesite decir lo mismo con otro sentido.
        { "TOUR VER MAS",   "VER MÁS",  "MORE",       "了解更多",   "المزيد" },
        { "SESENTA Y CUATRO PADS", "",
          "SIXTY-FOUR PADS",
          "六十四个音垫", "أربعة وستون بادًا" },
        { "METE UN SONIDO", "",
          "GET A SOUND IN",
          "载入声音", "أدخل صوتًا" },
        { "ESCRIBE UN PATRON", "ESCRIBE UN PATRÓN",
          "WRITE A PATTERN",
          "编写乐句", "اكتب نمطًا" },
        { "MOLDEA EL SONIDO", "",
          "SHAPE THE SOUND",
          "塑造声音", "شكّل الصوت" },
        { "SACALO DE AQUI", "SÁCALO DE AQUÍ",
          "TAKE IT OUT",
          "导出成品", "أخرجه من هنا" },
        { "Dieciseis a la vista y cuatro bancos: A, B, C y D. La rejilla ensena "
          "uno y los otros tres siguen sonando. Toca uno y suena; mantenlo "
          "pulsado y se abre lo que se le puede hacer.", "Dieciséis a la vista y cuatro bancos: A, B, C y D. La rejilla enseña uno y los otros tres siguen sonando. Toca uno y suena; mantenlo pulsado y se abre lo que se le puede hacer.",
          "Sixteen on screen and four banks: A, B, C and D. The grid shows one "
          "and the other three keep playing. Tap one and it sounds; hold it and "
          "everything you can do to it opens up.",
          "屏幕上十六个，共四组：A、B、C、D。网格只显示一组，其余三组照常发声。轻触即发声；"
          "长按可打开该音垫的全部设置。",
          "ستة عشر على الشاشة وأربعة بنوك: A و B و C و D. تعرض الشبكة واحدًا "
          "وتستمر الثلاثة الأخرى في العزف. المس واحدًا فيصدر صوتًا؛ واستمر بالضغط "
          "ليفتح كل ما يمكن فعله به." },
        { "CARGAR trae un fichero, GRABAR toma lo que oiga el microfono y "
          "FABRICA rellena los 64 con sonidos que se sintetizan aqui dentro, "
          "sin ocupar sitio. AUTO CHOP parte un break por sus golpes y lo "
          "reparte por los pads.", "CARGAR trae un fichero, GRABAR toma lo que oiga el micrófono y FÁBRICA rellena los 64 con sonidos que se sintetizan aquí dentro, sin ocupar sitio. AUTO CHOP parte un break por sus golpes y lo reparte por los pads.",
          "LOAD brings in a file, REC takes whatever the microphone hears, and "
          "FACTORY fills all 64 with sounds synthesised in here, taking up no "
          "space at all. AUTO CHOP splits a break at its hits and spreads it "
          "across the pads.",
          "载入可导入文件，录音可采集麦克风输入，工厂音色则用应用内合成的声音填满全部 64 个音垫，"
          "不占任何安装空间。自动切片会按鼓点切开一段循环并分配到各音垫。",
          "«تحميل» يجلب ملفًا، و«تسجيل» يأخذ ما يسمعه الميكروفون، و«المصنع» يملأ "
          "الأربعة والستين بأصوات تُركَّب هنا بالكامل دون أن تشغل أي مساحة. "
          "و«التقطيع التلقائي» يقسم اللفة عند ضرباتها ويوزعها على البادات." },
        { "En SEC la rejilla son dieciseis pasos por dieciseis pads: toca una "
          "casilla y suena ahi. Con un paso tocado aparecen debajo sus mandos "
          "- nota, fuerza, repeticion, filtro y los bloqueos. Y en PIANO se "
          "escribe por tono, con notas que duran lo que quieras.", "En SEC la rejilla son dieciséis pasos por dieciséis pads: toca una casilla y suena ahí. Con un paso tocado aparecen debajo sus mandos · nota, fuerza, repetición, filtro y los bloqueos. Y en PIANO se escribe por tono, con notas que duran lo que quieras.",
          "In SEQ the grid is sixteen steps by sixteen pads: tap a cell and it "
          "plays there. With a step selected its controls appear underneath · "
          "note, velocity, roll, filter and the p-locks. And PIANO writes by "
          "pitch, with notes that last as long as you want.",
          "在音序页，网格为十六步乘十六个音垫：点触格子即在该处发声。选中某一步后，"
          "其参数会出现在下方——音高、力度、连打、滤波与参数锁定。钢琴页则按音高书写，"
          "音符时值可任意设定。",
          "في «التتابع» الشبكة ستة عشر خطوة في ستة عشر بادًا: المس خلية فتُعزف هناك. "
          "وعند اختيار خطوة تظهر مقابضها أسفلها · النوتة والقوة والتكرار والمرشح والأقفال. وفي «البيانو» تكتب بالنغمة، بنوتات تدوم ما تشاء." },
        { "Cada pad tiene su filtro y su recorte. Los efectos son de un CANAL: "
          "el pad elige el suyo en sus ajustes, y cambiar de pad cambia la fila "
          "de efectos de la cara. Cuanto pasa por cada uno se pone en el RACK. "
          "La ficha XY mueve dos a la vez con el dedo.", "Cada pad tiene su filtro y su recorte. Los efectos son de un CANAL: el pad elige el suyo en sus ajustes, y cambiar de pad cambia la fila de efectos de la cara. Cuánto pasa por cada uno se pone en el RACK. La ficha XY mueve dos a la vez con el dedo.",
          "Every pad has its own filter and its own trim. The effects belong "
          "to a CHANNEL: a pad picks its own in its settings, and changing pad "
          "changes the effect row on the front. How much goes through each one "
          "is set in the RACK. The XY card moves two of them at once with one "
          "finger.",
          "每个音垫都有自己的滤波与裁切。效果属于通道：音垫在其设置中选择通道，"
          "切换音垫即切换面板上的效果行。经过各效果的量在机架页设定。"
          "XY 页可用一根手指同时控制两个参数。",
          "لكل باد مرشحه وقصّه. المؤثرات ملك لقناة: يختار الباد قناته في إعداداته، "
          "وتغيير الباد يغير صف المؤثرات في الواجهة. وكم يمر عبر كل مؤثر يُضبط في "
          "«الراك». وبطاقة XY تحرك اثنين منها معًا بإصبع واحد." },
        { "EXPORTAR saca la mezcla entera o una pista por pad, en WAV o en OGG. "
          "El proyecto se guarda solo, y en AJUSTES estan el idioma, las cuatro "
          "carcasas y el MANUAL, que cuenta todo esto con calma.", "EXPORTAR saca la mezcla entera o una pista por pad, en WAV o en OGG. El proyecto se guarda solo, y en AJUSTES están el idioma, las cuatro carcasas y el MANUAL, que cuenta todo esto con calma.",
          "EXPORT writes out the whole mix or one track per pad, as WAV or OGG. "
          "The project saves itself, and SETUP holds the language, the four "
          "chassis and the MANUAL, which tells all of this properly.",
          "导出可输出整体混音，或每个音垫一条分轨，格式为 WAV 或 OGG。"
          "工程会自动保存；语言、四种机身外观与手册都在设置页，手册会把这些从头讲清楚。",
          "«التصدير» يُخرج المزيج كاملًا أو مسارًا لكل باد، بصيغة WAV أو OGG. "
          "والمشروع يحفظ نفسه، وفي «الإعدادات» تجد اللغة والهياكل الأربعة "
          "و«الدليل» الذي يشرح هذا كله على مهل." },
        { "recto",          "",         "straight",   "平直",       "عادي" },
        { "COMPAS",         "COMPÁS",         "BAR",        "小节",       "مازورة" },
        { "TEMPO",          "",         "TEMPO",      "速度",       "التمبو" },
        { "TAP",            "",         "TAP",        "敲击",       "نقر" },
        { "BANCO",          "",         "BANK",       "音色库",     "بنك" },
        { "COPIAR",         "",         "COPY",       "复制",       "نسخ" },
        { "PEGAR",          "",         "PASTE",      "粘贴",       "لصق" },
        { "P%1 copiado",    "",         "P%1 copied", "已复制 P%1", "نُسخ P%1" },
        { "Pegado en P%1",  "",         "Pasted into P%1", "已粘贴到 P%1", "لُصق في P%1" },
        { "Sigue marcando el tempo", "", "Keep tapping",
                                        "继续敲击", "واصل النقر" },
        { "Tempo %1",       "",         "Tempo %1",   "速度 %1",    "التمبو %1" },
        { "QUITAR CADENA",  "",         "CLEAR CHAIN","清除串联", "مسح السلسلة" },
        { "VACIAR",         "",         "CLEAR",      "清空",       "تفريغ" },
        //  La cuenta atras antes de grabar, en compases. Rotulo de seccion en
        //  AJUSTES - AUDIO, al lado de BUFER y RELOJ.
        { "CUENTA",         "",         "COUNT",      "预备拍",      "العد" },
        { "Sin cuenta atras", "Sin cuenta atrás",       "No count-in","无预备拍",    "بدون عد تنازلي" },
        { "Cuenta atras: %1", "Cuenta atrás: %1",       "Count-in: %1","预备拍：%1",  "العد التنازلي: %1" },
        //  EL BANCO DONDE CAEN LAS TOMAS, la tercera fila de la misma pregunta.
        //  La letra del banco viaja como argumento y no se traduce: son las
        //  mismas cuatro que la fila de bancos de la cara.
        { "TOMAS",          "",         "TAKES",      "录音片段",   "تسجيلات" },
        { "Banco de tomas %1", "",      "Takes bank %1","录音音色库 %1", "بنك التسجيلات %1" },
        { "Las tomas van al banco %1", "", "Takes go to bank %1", "录音进入音色库 %1", "تذهب التسجيلات إلى البنك %1" },
        { "La toma va al pad %1", "",   "The take goes to pad %1", "录音将进入音垫 %1", "سيذهب التسجيل إلى الباد %1" },
        { "La toma va a la pista %1", "", "The take goes to track %1", "录音将进入第 %1 轨", "سيذهب التسجيل إلى المسار %1" },
        { "A AUDIO", "", "TO AUDIO", "转音频", "إلى صوت" },
        { "MARCA|cancion", "MARCA", "MARKER", "标记", "علامة" },   // LS4
        { "ARP", "", "ARP", "琶音", "أربيجيو" },   // LS5
        { "GLIDE", "", "GLIDE", "滑音", "انزلاق" },   // LS6
        { "Glide en %1 pasos", "", "Glide on %1 steps", "%1 个步进加滑音", "انزلاق · الخطوات: %1" },
        { "Glide quitado", "", "Glide removed", "已删除滑音", "أزيل الانزلاق" },
        { "VEL", "", "VEL", "力度", "سرعة" },   // LS7
        { "AUTO SUBE", "", "AUTO UP", "自动化上升", "أتمتة صاعدة" },   // LS8
        { "AUTO BAJA", "", "AUTO DOWN", "自动化下降", "أتمتة هابطة" },
        { "Mueve antes un mando de efecto", "", "Move an effect knob first", "请先转动一个效果旋钮", "حرك مقبض مؤثر أولاً" },
        { "AUTO %1 sube en %2 pasos", "", "AUTO %1 rises over %2 steps", "自动化 %1 在 %2 个步进上升", "أتمتة %1 تصعد · الخطوات: %2" },
        { "AUTO %1 baja en %2 pasos", "", "AUTO %1 falls over %2 steps", "自动化 %1 在 %2 个步进下降", "أتمتة %1 تهبط · الخطوات: %2" },
        { "LAPIZ AUTO", "LÁPIZ AUTO", "AUTO PEN", "画笔", "قلم آلي" },   // PP3
        { "AUTO %1 a mano", "", "AUTO %1 by hand", "手绘自动化 %1", "أتمتة %1 باليد" },
        { "Con notas marcadas en el PIANO: LEGATO las une, FLAM y GLIDE las marcan y VEL da forma a su fuerza", "", "With notes selected in PIANO: LEGATO joins them, FLAM and GLIDE mark them and VEL shapes their velocity", "在钢琴卷帘中选中音符：LEGATO 连接，FLAM 和 GLIDE 加标记，VEL 塑造力度", "مع نوتات محددة في PIANO: LEGATO يصلها، FLAM وGLIDE يعلّمانها وVEL يشكّل سرعتها" },   // PP4
        { "ARP, en el PIANO, arpegia el acorde de cada paso: SUBE, BAJA, VAIVEN o AZAR", "ARP, en el PIANO, arpegia el acorde de cada paso: SUBE, BAJA, VAIVÉN o AZAR", "ARP, in PIANO, arpeggiates each step's chord: UP, DOWN, UP-DOWN or RANDOM", "钢琴卷帘中的 ARP 把每个步进的和弦变成琶音：上行、下行、往返或随机", "في PIANO يحوّل ARP وتر كل خطوة إلى أربيجيو: صاعد، هابط، ذهاباً وإياباً أو عشوائي" },
        { "Con un tramo marcado, A AUDIO convierte sus patrones en un clip de audio", "", "With a range selected, TO AUDIO turns its patterns into an audio clip", "选中一段后，转音频会把其中的乐句变成音频片段", "مع مقطع محدد، يحوّل إلى صوت أنماطه إلى مقطع صوتي" },
        { "MARCA pone una marca; tocandola pasa por INICIO, BUCLE, SALTO y PAUSA", "MARCA pone una marca; tocándola pasa por INICIO, BUCLE, SALTO y PAUSA", "MARKER drops a marker; tapping it cycles START, LOOP, SKIP and PAUSE", "标记放置一个标记；点击它会在起点、循环、跳过和暂停间切换", "علامة تضع علامة؛ لمسها يتنقل بين البداية والتكرار والتخطي والإيقاف المؤقت" },
        { "Dos clips de audio que se pisan se funden sin hacer nada", "", "Two overlapping audio clips crossfade on their own", "两个重叠的音频片段会自动交叉淡化", "مقطعان صوتيان متداخلان يتلاشيان تلقائياً أحدهما في الآخر" },
        { "Con un tramo marcado, AUTO SUBE o AUTO BAJA escribe una rampa del ultimo mando tocado", "Con un tramo marcado, AUTO SUBE o AUTO BAJA escribe una rampa del último mando tocado", "With a range selected, AUTO UP or AUTO DOWN writes a ramp of the last knob you touched", "选中一段后，自动化上升或下降会为最后触碰的旋钮写入渐变", "مع مقطع محدد، تكتب أتمتة صاعدة أو هابطة منحدراً لآخر مقبض لمسته" },
        { "LAPIZ AUTO la dibuja con el dedo dentro del tramo", "LÁPIZ AUTO la dibuja con el dedo dentro del tramo", "AUTO PEN draws it with your finger inside the range", "自动化画笔让你用手指在该段内绘制", "قلم الأتمتة يرسمها بإصبعك داخل المقطع" },
        { "La linea fuerte es la del ultimo mando tocado", "La línea fuerte es la del último mando tocado", "The bold line belongs to the last knob you touched", "粗线属于最后触碰的旋钮", "الخط العريض هو خط آخر مقبض لمسته" },
        { "VEL SUBE", "", "VEL UP", "力度渐强", "تصاعد" },
        { "VEL BAJA", "", "VEL DOWN", "力度渐弱", "تخافت" },
        { "VEL ONDA", "", "VEL WAVE", "力度波形", "تموج" },
        { "Hacen falta dos notas", "", "Two notes are needed", "需要两个音符", "تلزم نوتتان" },
        { "Fuerza en rampa que sube en %1 notas", "", "Rising velocity ramp on %1 notes", "%1 个音符力度渐强", "منحدر سرعة صاعد · النوتات: %1" },
        { "Fuerza en rampa que baja en %1 notas", "", "Falling velocity ramp on %1 notes", "%1 个音符力度渐弱", "منحدر سرعة هابط · النوتات: %1" },
        { "Fuerza en onda en %1 notas", "", "Velocity wave on %1 notes", "%1 个音符力度波形", "موجة سرعة · النوتات: %1" },
        { "SUBE|arp", "SUBE", "UP", "上行", "صاعد" },
        { "BAJA|arp", "BAJA", "DOWN", "下行", "هابط" },
        { "VAIVEN|arp", "VAIVÉN", "UP-DOWN", "往返", "ذهاب وإياب" },
        { "AZAR|arp", "AZAR", "RANDOM", "随机", "عشوائي" },
        { "%1 OCT", "", "%1 OCT", "%1 八度", "%1 أوكتاف" },
        { "Arpegio quitado", "", "Arpeggio off", "已关闭琶音", "أُوقف الأربيجيو" },
        { "Arpegio %1, %2 por paso, %3 octavas", "", "Arpeggio %1, %2 per step, %3 octaves", "琶音 %1，每步 %2 个，%3 个八度", "أربيجيو %1، %2 لكل خطوة، %3 أوكتاف" },
        { "INICIO|marca", "INICIO", "START", "起点", "البداية" },
        { "BUCLE|marca", "BUCLE", "LOOP", "循环", "تكرار" },
        { "SALTO|marca", "SALTO", "SKIP", "跳过", "تخطٍّ" },
        { "PAUSA|marca", "PAUSA", "PAUSE", "暂停", "إيقاف مؤقت" },
        { "Marca en el compas %1: %2", "Marca en el compás %1: %2", "Marker at bar %1: %2", "第 %1 小节标记：%2", "علامة في المازورة %1: %2" },
        { "Marca quitada", "", "Marker removed", "已删除标记", "أزيلت العلامة" },
        { "Ya hay %1 marcas", "", "Already %1 markers", "已有 %1 个标记", "العلامات الموجودة: %1" },
        { "Pausa en la marca: PLAY sigue desde ahi", "Pausa en la marca: PLAY sigue desde ahí", "Paused at marker: PLAY resumes from there", "在标记处暂停：PLAY 从此继续", "توقف عند العلامة: PLAY يكمل من هناك" },
        { "No hay patrones en el tramo", "", "No patterns in the range", "所选范围内没有乐句", "لا توجد أنماط في المقطع" },
        { "El tramo pasa de %1 s: hazlo mas corto", "El tramo pasa de %1 s: hazlo más corto", "The range is over %1 s: make it shorter", "所选范围超过 %1 秒：请缩短", "المقطع أطول من %1 ث: اجعله أقصر" },
        { "Tramo pasado a audio en la pista %1", "", "Range turned into audio on track %1", "所选范围已转为第 %1 轨的音频", "تحوّل المقطع إلى صوت في المسار %1" },
        { "LEGATO", "", "LEGATO", "连奏", "ليغاتو" },
        { "FLAM", "", "FLAM", "装饰音", "فلام" },
        { "Legato en %1 pasos", "", "Legato on %1 steps", "%1 步已连奏", "ليغاتو · الخطوات: %1" },
        { "Flam en %1 pasos", "", "Flam on %1 steps", "%1 步已加装饰音", "فلام · الخطوات: %1" },
        { "Flam quitado", "", "Flam removed", "已去掉装饰音", "أُزيل الفلام" },
        { "%1 en la pista %2  [%3s]", "", "%1 on track %2  [%3s]", "%1 在第 %2 轨  [%3s]", "%1 على المسار %2  [%3s]" },
        { "No caben mas tomas en la cancion", "No caben más tomas en la canción", "No room for more takes in the song",
                                        "歌曲中放不下更多录音", "لا مكان لتسجيلات أخرى في الأغنية" },
        { "Suena %1", "", "Playing %1", "正在播放 %1", "يُسمع %1" },
        { "Grabando en la pista %1  %2s / %3s", "", "Recording on track %1  %2s / %3s", "正在第 %1 轨录音  %2s / %3s", "جارٍ التسجيل على المسار %1  %2s / %3s" },
        { "El banco de tomas esta lleno: vacia un pad o elige otro", "El banco de tomas está lleno: vacía un pad o elige otro",
                                        "The takes bank is full: clear a pad or pick another",
                                        "录音音色库已满：请清空一个音垫或选择其他音色库",
                                        "بنك التسجيلات ممتلئ: أفرغ بادًا أو اختر بنكًا آخر" },
        //  El menu de una ranura de la fila de efectos. Clave propia y no
        //  reaprovechar «SLOT» ni «RANURA» a secas: el numero va DENTRO de la
        //  frase, que es la unica clase de constante que no se puede contrastar
        //  leyendo el codigo de al lado -la misma razon por la que el subtitulo
        //  del manual interpola cuantos capitulos tiene-.
        { "RANURA %1",      "",         "SLOT %1",    "插槽 %1",     "خانة %1" },
        //  LOS CINCO TIPOS DE BANDA DEL EQ. Van por `T()` como todo, y llevan
        //  clave propia porque «CAMPANA» aqui es la forma de un filtro y no
        //  tiene nada que ver con ninguna otra palabra de la maquina.
        { "ESTANTE B",      "",         "LOW SHELF",  "低架",        "رف منخفض" },
        { "CAMPANA",        "",         "BELL",       "钟形",        "جرس" },
        { "ESTANTE A",      "",         "HIGH SHELF", "高架",        "رف مرتفع" },
        { "PASO ALTO",      "",         "HIGH PASS",  "高通",        "تمرير عالٍ" },
        { "PASO BAJO",      "",         "LOW PASS",   "低通",        "تمرير منخفض" },
        { "BANDA %1",       "",         "BAND %1",    "频段 %1",     "نطاق %1" },
        //  LOS MANDOS DE LA FAMILIA DE DINAMICA. Los nombres de los cuatro
        //  efectos -CMP, GTE, DSS, LIM- NO van aqui: son abreviaturas de tres
        //  letras, que es la unica fila de la app que no se traduce, y por eso
        //  es la que mas rinde con dibujo al lado.
        //  ENCENDIDO Y APAGADO del renglon de estado, con clave PROPIA y no
        //  reaprovechando «OFF»: esa palabra ya existe como el extremo apagado
        //  de un mando y esta en `UNTRANSLATED_OK` por universal en un aparato.
        //  Aqui es una FRASE -«EQ apagado»- y una frase se dice en cada lengua.
        { "ENCENDIDO",      "",         "ON",         "开",          "تشغيل" },
        { "Encendido",      "",         "On",         "开",          "تشغيل" },
        { "Apagado",        "",         "Off",        "关",          "مطفأ" },
        { "APAGADO",        "",         "OFF",        "关",          "مطفأ" },
        { "UMBRAL",         "",         "THRESHOLD",  "阈值",        "العتبة" },
        { "RATIO",          "",         "RATIO",      "比率",        "النسبة" },
        { "CIERRE",         "",         "CLOSE",      "关闭",        "الإغلاق" },
        { "FUERZA",         "",         "AMOUNT",     "强度",        "المقدار" },
        { "TECHO",          "",         "CEILING",    "上限",        "السقف" },
        { "SOLTAR",         "",         "RELEASE",    "释音",        "التلاشي" },
        //  LOS SEIS DE CARACTER. `ANCHO`, `MONO`, `FUERZA`, `ATTACK` y
        //  `RELEASE` ya tenian fila y se reutilizan: son la misma palabra con
        //  el mismo sentido, que es lo contrario de reaprovechar una clave por
        //  parecerse en espanol.
        { "ANILLO",         "",         "RING",       "环形",        "الحلقي" },
        { "SEMIS",          "",         "SEMIS",      "半音",        "أنصاف نغمة" },
        { "GRANO",          "",         "GRAIN",      "颗粒",        "الحبيبة" },
        { "CRUCE",          "",         "CROSS",      "分频",        "التقاطع" },
        { "VENTANA",        "",         "WINDOW",     "窗口",        "النافذة" },
        //  Los cuatro de WAH y OCT. SENS es la sensibilidad del seguidor -lo que
        //  abre la banda con lo que entra- y BASE donde arranca el barrido;
        //  ARRIBA y ABAJO son los dos niveles de octava.
        { "SENS",           "",         "SENS",       "灵敏度",      "الحساسية" },
        { "BASE",           "",         "BASE",       "基频",        "الأساس" },
        { "ARRIBA",         "",         "UP",         "高八度",      "أعلى" },
        { "ABAJO",          "",         "DOWN",       "低八度",      "أسفل" },
        { "SUAVE",          "",         "SMOOTH",     "平滑",        "النعومة" },
        { "GUARDAR KIT",    "",         "SAVE KIT",   "保存套件",   "حفظ الطقم" },
        { "ZIP",            "",         "ZIP",        "ZIP",        "ZIP" },
        { "DO", "", "C", "C", "دو" },   // accesibilidad#0: notas del teclado
        { "DO#", "", "C#", "C#", "دو#" },   // accesibilidad#0: notas del teclado
        { "RE", "", "D", "D", "ري" },   // accesibilidad#0: notas del teclado
        { "RE#", "", "D#", "D#", "ري#" },   // accesibilidad#0: notas del teclado
        { "MI", "", "E", "E", "مي" },   // accesibilidad#0: notas del teclado
        { "FA", "", "F", "F", "فا" },   // accesibilidad#0: notas del teclado
        { "FA#", "", "F#", "F#", "فا#" },   // accesibilidad#0: notas del teclado
        { "SOL", "", "G", "G", "صول" },   // accesibilidad#0: notas del teclado
        { "SOL#", "", "G#", "G#", "صول#" },   // accesibilidad#0: notas del teclado
        { "LA", "", "A", "A", "لا" },   // accesibilidad#0: notas del teclado
        { "LA#", "", "A#", "A#", "لا#" },   // accesibilidad#0: notas del teclado
        { "SI", "", "B", "B", "سي" },   // accesibilidad#0: notas del teclado
        { "Copia de la biblioteca", "", "Library backup", "素材库备份", "نسخة من المكتبة" },
        { "Biblioteca copiada: %1 ficheros", "", "Library copied: %1 files", "素材库已复制：%1 个文件", "نُسخت المكتبة: %1 ملفًا" },
        { "No se pudo escribir la copia", "", "Could not write the backup", "无法写入备份", "تعذّرت كتابة النسخة" },
        { "Restaurar la biblioteca", "", "Restore the library", "恢复素材库", "استعادة المكتبة" },
        { "Biblioteca restaurada: %1 ficheros (%2 ya estaban)", "", "Library restored: %1 files (%2 were already there)", "素材库已恢复：%1 个文件（%2 个已存在）", "استُعيدت المكتبة: %1 ملفًا (%2 موجودة مسبقًا)" },
        { "No se pudo leer la copia", "", "Could not read the backup", "无法读取备份", "تعذّرت قراءة النسخة" },
        { "Esta carpeta se borra al desinstalar: guarda una copia con ZIP", "", "This folder is erased on uninstall: keep a copy with ZIP", "卸载时此文件夹会被删除：用 ZIP 保存一份副本", "يُحذف هذا المجلد عند إلغاء التثبيت: احفظ نسخة بزر ZIP" },
        { "Guardando kit",  "",         "Saving kit", "正在保存套件", "جارٍ حفظ الطقم" },
        { "Ponle nombre primero", "",    "Name it first", "请先命名",  "سمّه أولاً" },
        { "No se pudo escribir el kit", "", "Could not write the kit", "无法写入套件", "تعذّر حفظ الطقم" },
        { "No hay sonidos en este banco", "", "No sounds in this bank", "此音色库没有声音", "لا أصوات في هذا البنك" },
        { "Kit \"%1\": %2 sonidos", "Kit «%1»: %2 sonidos", "Kit \"%1\": %2 sounds", "套件 \"%1\"：%2 个声音", "الطقم \"%1\": %2 صوت" },
        //  Cuantas octavas se ven a la vez en el piano roll. Clave propia y no
        //  reaprovechada: "OCTAVA" ya existe para el boton que MUEVE la ventana
        //  y significa otra cosa - una clave que se reaprovecha por parecerse
        //  en espanol sale mal en las otras tres.
        { "1 OCTAVA",       "",         "1 OCTAVE",   "1 个八度",     "أوكتاف واحد" },
        //  LA SELECCION DEL PIANO y el zoom horizontal. SEL es una palabra
        //  corta a proposito: comparte fila con nueve tapas mas y esa fila ya
        //  se parte en dos en media pantalla.
        { "SEL",            "",         "SEL",        "选择",       "تحديد" },
        { "1/2 COMPAS",     "1/2 COMPÁS",         "1/2 BAR",    "半小节",      "نصف مازورة" },
        { "1 COMPAS",       "1 COMPÁS",         "1 BAR",      "1 小节",      "مازورة" },
        { "2 COMPASES",     "",         "2 BARS",     "2 小节",      "مازورتان" },
        { "4 COMPASES",     "",         "4 BARS",     "4 小节",      "4 مازورات" },
        { "%1 notas copiadas", "",      "%1 notes copied", "已复制 %1 个音符",
          "\xd8\xaa\xd9\x85 \xd9\x86\xd8\xb3\xd8\xae %1 \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9" },
        { "1 nota copiada", "",         "1 note copied",   "已复制 1 个音符",
          "\xd8\xaa\xd9\x85 \xd9\x86\xd8\xb3\xd8\xae \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        //  Y las dos parejas de la tira de acciones, con su singular: el plural
        //  se resuelve FUERA de T() -ver el parrafo de «1 PADS»- porque una
        //  regla de plural por idioma no cabe en una tabla de cinco columnas.
        { "%1 notas cortadas", "",      "%1 notes cut",    "已剪切 %1 个音符",
          "\xd8\xaa\xd9\x85 \xd9\x82\xd8\xb5 %1 \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9" },
        { "1 nota cortada", "",         "1 note cut",      "已剪切 1 个音符",
          "\xd8\xaa\xd9\x85 \xd9\x82\xd8\xb5 \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        { "%1 notas borradas", "",      "%1 notes deleted", "已删除 %1 个音符",
          "\xd8\xaa\xd9\x85 \xd8\xad\xd8\xb0\xd9\x81 %1 \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9" },
        { "1 nota borrada", "",         "1 note deleted",  "已删除 1 个音符",
          "\xd8\xaa\xd9\x85 \xd8\xad\xd8\xb0\xd9\x81 \xd9\x86\xd9\x88\xd8\xaa\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        //  Y LAS MISMAS TRES PAREJAS PARA LA BANDA DE LA REJILLA DE PASOS, que
        //  cuenta PASOS y no notas. Claves propias y no reaprovechadas: en
        //  espanol «%1 notas copiadas» y «%1 pasos copiados» solo se parecen,
        //  y el chino y el arabe cuentan con la palabra dentro de la frase -
        //  reaprovechar la del piano diria "音符" (nota) donde suena un paso.
        //  El plural se resuelve FUERA de T(), como en las del piano.
        { "%1 pasos copiados", "",      "%1 steps copied", "已复制 %1 个步进",
          "\xd8\xaa\xd9\x85 \xd9\x86\xd8\xb3\xd8\xae %1 \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9" },
        { "1 paso copiado", "",         "1 step copied",   "已复制 1 个步进",
          "\xd8\xaa\xd9\x85 \xd9\x86\xd8\xb3\xd8\xae \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        { "%1 pasos cortados", "",      "%1 steps cut",    "已剪切 %1 个步进",
          "\xd8\xaa\xd9\x85 \xd9\x82\xd8\xb5 %1 \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9" },
        { "1 paso cortado", "",         "1 step cut",      "已剪切 1 个步进",
          "\xd8\xaa\xd9\x85 \xd9\x82\xd8\xb5 \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        { "%1 pasos borrados", "",      "%1 steps deleted", "已删除 %1 个步进",
          "\xd8\xaa\xd9\x85 \xd8\xad\xd8\xb0\xd9\x81 %1 \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9" },
        { "1 paso borrado", "",         "1 step deleted",  "已删除 1 个步进",
          "\xd8\xaa\xd9\x85 \xd8\xad\xd8\xb0\xd9\x81 \xd8\xae\xd8\xb7\xd9\x88\xd8\xa9 \xd9\x88\xd8\xa7\xd8\xad\xd8\xaf\xd8\xa9" },
        { "2 OCTAVAS",      "",         "2 OCTAVES",  "2 个八度",     "أوكتافان" },
        { "%1 pasos",       "",         "%1 steps",   "%1 步",          "%1 خطوة" },
        { "sin cadena - repite P%1", "sin cadena · repite P%1", "no chain · P%1 repeats",
                                        "无串联 · 重复 P%1",
                                        "بلا سلسلة · تكرار P%1" },
        //  Y LAS DOS MITADES SUELTAS, que es lo que la fila entera no puede
        //  dar: el renglon de la cadena cae POR CAMPOS -«sin cadena» primero y
        //  «repite P1» si queda sitio- desde que el zoom de ancho comparte
        //  cabecera con el, y una frase traducida entera no se puede partir
        //  por el guion sin inventarse donde corta cada lengua.
        { "sin cadena",     "",         "no chain",   "无串联",   "\xd8\xa8\xd9\x84\xd8\xa7 \xd8\xb3\xd9\x84\xd8\xb3\xd9\x84\xd8\xa9" },
        { "repite P%1",     "",         "P%1 repeats","\xe9\x87\x8d\xe5\xa4\x8d P%1", "\xd8\xaa\xd9\x83\xd8\xb1\xd8\xa7\xd8\xb1 P%1" },
        { "cadena: ",       "",         "chain: ",    "串联：",  "سلسلة: " },
        { "suena P%1",      "",         "playing P%1","正在播放 P%1", "يعمل P%1" },

        // --- AUTO CHOP sheet -----------------------------------------------
        { "TROZOS",         "",         "SLICES",     "片数",       "عدد المقاطع" },
        { "RESPETAR PADS CON SONIDO", "", "KEEP PADS THAT HAVE SOUND",
                                        "保留已有声音的音垫",
                                        "لا تمسّ الباد المشغول" },
        { "CORTAR",         "",         "CHOP",       "切片",       "قطّع" },
        { "CORTAR EN %1",   "",         "CHOP INTO %1","切成 %1 片", "قطّع إلى %1" },
        { "Busca donde empieza cada golpe y corta ahi, no a intervalos iguales. El pad de origen se queda con el primero.",
          "Busca dónde empieza cada golpe y corta ahí, no a intervalos iguales. El pad de origen se queda con el primero.",
          "Finds where each hit starts and cuts there, not at even intervals. The source pad keeps the first one.",
          "找出每个打点的起始并在那里切分，而不是等分。源音垫保留第一段。",
          "يبحث عن بداية كل ضربة ويقطع هناك، لا على فترات متساوية. يحتفظ الباد الأصلي بالأول." },
        { "Parte este sample en trozos iguales y los reparte por los pads. El pad de origen se queda con el primero.",
          "Parte esta muestra en trozos iguales y los reparte por los pads. El pad de origen se queda con el primero.", "Cuts this sample into equal pieces and spreads them over the pads. The source pad keeps the first one.",
          "把这个采样切成等分的几段，分配到各个音垫。原音垫保留第一段。",
          "يقطّع هذه العينة إلى أجزاء متساوية ويوزّعها على البادات، ويحتفظ الباد الأصلي بالجزء الأول." },
        { "va a pads: %1",  "",         "goes to pads: %1", "分配到音垫：%1", "إلى الباد: %1" },
        { "no pisa ningun pad con sonido", "no pisa ningún pad con sonido", "does not overwrite any pad that has sound",
                                        "不会覆盖任何有声音的音垫",
                                        "لن يطمس أي باد فيه صوت" },
        { "PISA %1 pads con sonido", "", "OVERWRITES %1 pads that have sound",
                                        "会覆盖 %1 个有声音的音垫",
                                        "سيطمس %1 باد فيها صوت" },
        { "PISA 1 pad con sonido", "", "OVERWRITES 1 pad that has sound",
                                        "会覆盖 1 个有声音的音垫",
                                        "سيطمس بادًا فيه صوت" },
        { "solo caben %1 sin pisar nada", "", "only %1 fit without overwriting anything",
                                        "不覆盖任何东西的话只能放 %1 段",
                                        "يتسع %1 فقط دون طمس شيء" },
        { "Este pad no tiene sonido que cortar.", "", "This pad has no sound to chop.",
                                        "这个音垫没有可切的声音。",
                                        "لا يوجد صوت في هذا الباد لتقطيعه." },
        { "Cortado en %1 trozos - DESHACER para volver", "Cortado en %1 trozos · DESHACER para volver", "Chopped into %1 · UNDO to go back",
                                        "已切成 %1 段 — 可以撤销",
                                        "قُطّع إلى %1 — تراجع للعودة" },
        { "Cortado en %1 (no cabian %2) - DESHACER para volver", "Cortado en %1 (no cabían %2) · DESHACER para volver",
          "Chopped into %1 (%2 did not fit) · UNDO to go back",
          "已切成 %1 段（%2 段放不下）— 可以撤销",
          "قُطّع إلى %1 (لم تتسع %2) — تراجع للعودة" },

        // --- Projects ------------------------------------------------------
        { "PROYECTOS",      "",         "PROJECTS",   "工程",       "المشاريع" },
        { "GUARDAR",        "",         "SAVE",       "保存",       "حفظ" },
        { "ABRIR",          "",         "OPEN",       "打开",       "فتح" },
        { "NUEVO",          "",         "NEW",        "新建",       "جديد" },
        { "BORRAR",         "",         "DELETE",     "删除",       "حذف" },
        { "EXPORTAR",       "",         "EXPORT",     "导出",       "تصدير" },
        { "CONTROL",        "",         "CONTROL",    "控制",       "تحكم" },
        //  «BORRADOR» y no «SIN GUARDAR»: junto a «A SALVO» la banda decia
        //  a la vez que no estaba guardado y que si (feria 2026-10, J1 J3 J4).
        //  Lo que es verdad es que no tiene nombre y que no se va a perder.
        { "BORRADOR",       "",         "DRAFT",      "草稿",       "مسودة" },
        { "Sin confirmar: no se ha hecho nada", "", "Not confirmed: nothing was done", "未确认：没有执行任何操作", "لم يُؤكَّد: لم يُنفَّذ شيء" },
        //  El companero del de arriba en la banda de continuidad: «BORRADOR»
        //  dice que no hay proyecto y «A SALVO» que aun asi no vas a perder
        //  nada. Los dos juntos son la frase entera.
        { "A SALVO",        "",         "SAFE",       "已保存",     "محفوظ" },
        //  Y lo que dice en su lugar cuando el PROYECTO tiene cambios que no
        //  estan en su carpeta: «A SALVO» es de la sesion y se leia como que
        //  el proyecto estaba guardado (auditoria 2026-10, persistencia#6).
        { "SIN GUARDAR",    "",         "UNSAVED",    "未保存",     "غير محفوظ" },

        //  EL RENGLON DE CONTINUIDAD. Tres campos con clave PROPIA y no
        //  reaprovechada: «PADS» ya existe como el nombre de una ficha y
        //  «AHORA» no existia. Reaprovechar una clave por parecerse en espanol
        //  es lo que costo ATRAS y EMPEZAR en el tour, que en chino decian otra
        //  cosa. La cifra viaja en %1 y quien llama la mete en `Lang::ltr`.
        { "%1 PADS|cont",   "",         "%1 PADS",    "%1 个音垫", "%1 باد" },
        { "1 PAD|cont",     "",         "1 PAD",      "1 个音垫", "باد واحد" },
        { "AHORA|cont",     "",         "JUST NOW",   "刚刚",       "الآن" },
        { "HACE %1 H|cont", "",         "%1 H AGO",   "%1 小时前",  "قبل %1 س" },
        { "HACE %1 D|cont", "",         "%1 D AGO",   "%1 天前",    "قبل %1 ي" },
        { "BORRA TODO?",    "¿BORRAR TODO?",         "ERASE ALL?", "全部清空？", "مسح الكل؟" },
        //  El aviso de ABRIR, que nombra el proyecto que va a entrar: la tapa
        //  armada tiene que decir QUE abre, como la de BORRAR dice que borra.
        { "ABRIR %1?",      "¿ABRIR %1?",         "OPEN %1?",   "打开 %1？", "فتح %1؟" },
        //  Las mismas dos tapas con cambios sin guardar: la pregunta nombra
        //  lo que se pierde y el renglon de estado da las tres salidas.
        { "ABRIR SIN GUARDAR?", "¿ABRIR SIN GUARDAR?", "OPEN UNSAVED?", "不保存就打开？", "فتح دون حفظ؟" },
        { "NUEVO SIN GUARDAR?", "¿NUEVO SIN GUARDAR?", "NEW UNSAVED?",  "不保存就新建？", "جديد دون حفظ؟" },
        { "\"%1\" tiene cambios: GUARDAR primero, o toca otra vez y se pierden", "«%1» tiene cambios: GUARDAR primero, o toca otra vez y se pierden",
          "\"%1\" has changes: SAVE first, or tap again and lose them",
          "“%1”有未保存的更改：请先保存，或再点一次放弃",
          "\"%1\" فيه تغييرات: احفظ أولًا، أو انقر مرة أخرى لتفقدها" },
        { "BORRAR %1?",     "¿BORRAR %1?",         "DELETE %1?", "删除 %1？", "حذف %1؟" },
        { "GUARDAR deja aqui el primero", "GUARDAR deja aquí el primero", "SAVE puts your first one here",
                                        "点保存，第一个工程就在这里",
                                        "احفظ ليظهر أول مشروع هنا" },
        { "abierto: %1",    "",         "open: %1",   "已打开：%1", "مفتوح: %1" },
        { "Elige un proyecto de la lista", "", "Pick a project from the list",
                                        "请从列表中选一个工程",
                                        "اختر مشروعًا من القائمة" },
        { "DEMO es de solo lectura", "", "DEMO is read-only",
                                        "演示工程 DEMO 是只读的",
                                        "مشروع DEMO للقراءة فقط" },
        { "Abierto DEMO: es de solo lectura, GUARDAR lo copia con otro nombre", "",
          "DEMO open: it is read-only, SAVE copies it under another name",
          "已打开 DEMO：只读，保存会用另一个名字复制",
          "فُتح DEMO: للقراءة فقط، والحفظ ينسخه باسم آخر" },
        { "Guardado \"%1\"  [%2 pads]", "Guardado «%1»  [%2 pads]", "Saved \"%1\"  [%2 pads]",
                                        "已保存“%1” [%2 个音垫]",
                                        "حُفظ \"%1\"  [%2 باد]" },
        { "\"%1\" es de una ZATI mas nueva: guardalo con otro nombre",
                                        "«%1» es de una ZATI más nueva: guárdalo con otro nombre",
                                        "\"%1\" comes from a newer ZATI: save it under another name",
                                        "“%1”来自更新版本的 ZATI：请另存为其他名称",
                                        "\"%1\" من إصدار أحدث من ZATI: احفظه باسم آخر" },
        { "Abierto \"%1\"  [%2 pads]", "Abierto «%1»  [%2 pads]", "Opened \"%1\"  [%2 pads]",
                                        "已打开“%1” [%2 个音垫]",
                                        "فُتح \"%1\"  [%2 باد]" },
        { "Abierto \"%1\"  [%2 pads, %3 sin audio]", "Abierto «%1»  [%2 pads, %3 sin audio]", "Opened \"%1\"  [%2 pads, %3 with no audio]",
                                        "已打开“%1” [%2 个音垫，%3 个无声音]",
                                        "فُتح \"%1\"  [%2 باد، %3 بلا صوت]" },
        { "Borrado \"%1\"", "Borrado «%1»",         "Deleted \"%1\"", "已删除“%1”", "حُذف \"%1\"" },
        { "Compas de %1", "Compás de %1", "%1 time", "%1 拍", "مازورة %1" },
        { "(nivelado: +%1 dB)", "", "(levelled: +%1 dB)", "（电平调整：+%1 dB）", "(ضبط المستوى: +%1 dB)" },
        { "(nivelado: -%1 dB)", "", "(levelled: -%1 dB)", "（电平调整：-%1 dB）", "(ضبط المستوى: -%1 dB)" },
        { "VACIO|proyecto", "VACÍO",    "EMPTY",      "空白",       "فارغ" },
        { "ABIERTO|proyecto", "ABIERTO", "OPEN NOW",   "已打开",     "مفتوح" },
        { "DE MUESTRA",     "",         "EXAMPLE",    "示例",       "مثال" },
        { "toca una casilla para poner el patron", "toca una casilla para poner el patrón", "tap a cell to place the pattern", "点格子放入乐段", "انقر خلية لوضع النمط" },
        { "CON KIT",        "",         "WITH KIT",   "带音色",     "مع أصوات" },
        { "NUEVO: como empieza?", "NUEVO: ¿cómo empieza?", "NEW: how does it start?", "新建：如何开始？", "جديد: كيف يبدأ؟" },
        { "Proyecto nuevo, vacio: toca un pad y CARGAR", "Proyecto nuevo, vacío: toca un pad y CARGAR", "New project, empty: tap a pad and LOAD",
          "新工程，空白：点音垫再点载入", "مشروع جديد فارغ: انقر باد ثم تحميل" },
        { "\"%1\" tiene cambios: GUARDAR primero, o se pierden", "«%1» tiene cambios: GUARDAR primero, o se pierden",
          "\"%1\" has changes: SAVE first, or lose them",
          "“%1”有未保存的更改：请先保存，否则会丢失",
          "\"%1\" فيه تغييرات: احفظ أولًا وإلا ستفقدها" },
        { "NUEVO empieza VACIO o CON KIT; el nombre de arriba abre PROYECTOS", "NUEVO empieza VACÍO o CON KIT; el nombre de arriba abre PROYECTOS",
          "NEW starts EMPTY or WITH KIT; the name at the top opens PROJECTS",
          "新建可选空白或带音色；点顶部的名称打开工程",
          "جديد يبدأ فارغ أو مع أصوات؛ الاسم في الأعلى يفتح المشاريع" },
        { "Proyecto nuevo", "",         "New project", "新工程", "مشروع جديد" },
        { "No encuentro el proyecto \"%1\"", "No encuentro el proyecto «%1»", "Cannot find the project \"%1\"",
                                        "找不到工程“%1”",
                                        "لم أجد المشروع \"%1\"" },
        { "Proyecto ilegible: %1", "",  "Unreadable project: %1", "工程无法读取：%1", "مشروع غير مقروء: %1" },
        //  Y lo dice porque ahora es verdad: guardar es todo o nada (ver
        //  ProjectStore::sampleFile con marca).
        { "NO se pudo borrar \"%1\"", "NO se pudo borrar «%1»", "COULD NOT delete \"%1\"", "无法删除“%1”", "تعذّر حذف \"%1\"" },
        { "NO se pudo guardar en %1: el anterior sigue como estaba", "",
                                        "COULD NOT save into %1: the previous one is untouched",
                                        "无法保存到 %1：之前的版本保持不变",
                                        "تعذّر الحفظ في %1: النسخة السابقة كما هي" },
        // --- MIDI ----------------------------------------------------------
        { "MIDI",           "",         "MIDI",       "MIDI",       "ميدي" },
        //  EL PATRON DE UN PAD COMO FICHERO. «IMPORTAR» es la unica palabra
        //  nueva de la ficha: «MIDI» y «EXPORTAR» ya tenian fila y se
        //  reaprovechan porque significan lo mismo aqui — que es lo contrario
        //  de lo que costo ATRAS y EMPEZAR en el tour, donde la palabra
        //  espanola coincidia y el sentido no.
        { "IMPORTAR",       "",         "IMPORT",     "导入",       "استيراد" },
        { "PATRON %1",      "PATRÓN %1",         "PATTERN %1", "乐句 %1",    "نمط %1" },
        { "El do central es la nota del pad, y un paso es una semicorchea", "",
                                        "Middle C is the pad's own note, and one step is a sixteenth",
                                        "中央 C 就是音垫本身的音高，一步为十六分音符",
                                        "دو الوسطى هي نوتة الباد نفسها، والخطوة نوتة سادسة عشرية" },
        { "%1 - %2 notas",  "%1 · %2 notas",         "%1 · %2 notes", "%1 — %2 个音符", "%1 — %2 نوتة" },
        { "%1 fuera",       "",         "%1 left out", "%1 个放不下", "%1 لم تتسع" },
        { "Ese pad no tiene notas en este patron", "Ese pad no tiene notas en este patrón",
                                        "That pad has no notes in this pattern",
                                        "该音垫在此乐句中没有音符",
                                        "لا نوتات لهذا الباد في هذا النمط" },
        { "No se pudo escribir en esa carpeta - cambiala en EXPORTAR", "No se pudo escribir en esa carpeta · cámbiala en EXPORTAR",
                                        "Could not write into that folder · change it in EXPORT",
                                        "无法写入该文件夹 — 请在导出中更改",
                                        "تعذّرت الكتابة في هذا المجلد — غيّره في تصدير" },
        { "Ese fichero no trae notas que quepan en el patron", "Ese fichero no trae notas que quepan en el patrón",
                                        "That file has no notes that fit in the pattern",
                                        "该文件没有能放进乐句的音符",
                                        "لا يحمل هذا الملف نوتات تتسع في النمط" },
        { "Ese fichero no es un MIDI que se pueda leer", "",
                                        "That file is not a MIDI file that can be read",
                                        "该文件不是可读取的 MIDI 文件",
                                        "هذا الملف ليس ملف MIDI يمكن قراءته" },
        { "Ese MIDI no trae notas", "",  "That MIDI file has no notes",
                                        "该 MIDI 文件没有音符",
                                        "لا يحمل ملف MIDI هذا أي نوتات" },
        { "MANDAR NOTAS A", "",         "SEND NOTES TO", "发送音符到", "إرسال النوتات إلى" },
        { "RECIBIR NOTAS DE", "",       "RECEIVE NOTES FROM", "接收音符来自", "استقبال النوتات من" },
        { "MANDAR",         "",         "SEND",       "发送",       "إرسال" },
        { "RECIBIR",        "",         "RECEIVE",    "接收",       "استقبال" },
        { "nada enchufado", "",         "nothing plugged in", "未连接设备", "لا شيء موصول" },
        { "%1 desenchufado", "",    "%1 unplugged", "%1 已断开", "انفصل %1" },
        { "%1 enchufado", "",       "%1 plugged in", "%1 已连接", "اتصل %1" },
        { "No se pudo abrir %1", "",    "Could not open %1", "无法打开 %1", "تعذّر فتح %1" },
        { "El pad 1 es la nota %1, y de ahi hacia arriba. Canal %2.", "El pad 1 es la nota %1, y de ahí hacia arriba. Canal %2.",
          "Pad 1 is note %1, and up from there. Channel %2.",
          "音垫 1 是音符 %1，依次向上。通道 %2。",
          "الباد 1 هو النوتة %1، وصعودًا من هناك. القناة %2." },
        //  COMO SE LEE LO QUE ENTRA. Ver MidiIo::Modo: un controlador de pads
        //  y un teclado maestro son dos aparatos distintos encima de la misma
        //  mesa, y con el mapa de caja de ritmos una escala de DO disparaba
        //  ocho pads -o sea ocho sonidos- en vez de ocho notas.
        { "LEER LO QUE ENTRA COMO", "", "READ INCOMING AS", "把输入读作", "قراءة الوارد كـ" },
        { "PADS|chip",      "PADS",     "PADS",       "音垫",       "بادات" },
        { "TECLADO|chip",   "TECLADO",  "KEYS",       "键盘",       "مفاتيح" },
        { "MIDI: una nota, un pad", "", "MIDI: one note, one pad",
                                        "MIDI：一音一垫",
                                        "ميدي: نوتة واحدة، باد واحد" },
        { "MIDI: teclado sobre el pad elegido", "",
                                        "MIDI: keyboard on the chosen pad",
                                        "MIDI：键盘弹奏所选音垫",
                                        "ميدي: لوحة مفاتيح على الباد المختار" },
        { "El teclado toca el pad elegido. La nota %1 suena a su afinacion.", "El teclado toca el pad elegido. La nota %1 suena a su afinación.",
          "The keyboard plays the chosen pad. Note %1 sounds at its own pitch.",
          "键盘演奏所选音垫。音符 %1 按其自身音高发声。",
          "تعزف لوحة المفاتيح الباد المختار. النوتة %1 تُسمع بدرجتها." },

        { "CARPETA",        "",         "FOLDER",     "文件夹",     "المجلد" },
        { "NOMBRE",         "",         "NAME",       "名称",       "الاسم" },
        { "Escribe un nombre para el proyecto", "", "Type a name for the project",
                                        "给工程取个名字",
                                        "اكتب اسمًا للمشروع" },
        //  Los rotulos de la barra de carga. Van aqui, con los del proyecto,
        //  porque nombran el mismo trabajo: los tres son 64 ficheros.
        { "Iniciando",      "",         "Starting up", "正在启动",   "جارٍ البدء" },
        { "Recuperando sesion", "Recuperando sesión",     "Restoring session", "正在恢复会话", "جارٍ استعادة الجلسة" },
        { "La sesion anterior no se pudo leer; copia en %1", "La sesión anterior no se pudo leer; copia en %1", "The last session could not be read; copy saved as %1", "无法读取上次会话；副本已存为 %1", "تعذّرت قراءة الجلسة السابقة؛ حُفظت نسخة باسم %1" },
        { "Preparando sonidos", "",    "Preparing sounds",  "正在准备音色", "جارٍ تحضير الأصوات" },
        //  El renglon de atascos de AJUSTES · AUDIO. Ver Bitacora::Vigilante.
        { "atasco", "",                "stall",             "卡顿", "تجمّد" },
        { "ninguno", "",               "none",              "无", "لا شيء" },
        { "la vez anterior", "",       "last time",         "上一次", "المرة السابقة" },
        //  carga#: los dos renglones de AJUSTES · AUDIO que miden el hilo de audio.
        { "carga", "",                 "load",              "负载", "حِمل" },
        { "cortes", "",                "dropouts",          "断音", "انقطاعات" },
        { "peor", "",                  "worst",             "最差", "الأسوأ" },
        { "sin medir", "",             "not measured yet",  "尚未测量", "لم يُقَس بعد" },
        { "%1 pasados", "",            "%1 over budget",    "%1 超预算", "%1 تجاوزت" },
        { "en este bufer", "en este búfer", "in this buffer", "在此缓冲", "في هذا المخزن" },
        { "bufer x%1", "búfer x%1",     "buffer x%1",        "缓冲 x%1", "مخزن x%1" },
        //  calidad#: el peldano de calidad en AJUSTES · AUDIO.
        { "calidad", "",               "quality",           "音质", "الجودة" },
        { "plena", "",                 "full",              "完整", "كاملة" },
        { "media|calidad", "media",   "reduced",           "中等", "متوسطة" },
        { "baja", "",                  "low",               "较低", "منخفضة" },
        { "reverb mas simple", "reverb más simple", "simpler reverb", "更简单的混响", "ارتداد أبسط" },
        { "reverb y saturaciones mas simples", "reverb y saturaciones más simples",
          "simpler reverb and saturation", "更简单的混响与饱和", "ارتداد وتشبّع أبسط" },
        { "el aparato no daba mas", "", "the device could not keep up", "设备性能不足", "الجهاز لم يستطع المتابعة" },
        { "Abriendo proyecto", "",      "Opening project",   "正在打开工程", "جارٍ فتح المشروع" },
        { "Guardando proyecto", "",     "Saving project",    "正在保存工程", "جارٍ حفظ المشروع" },
        { "Espera a que termine %1", "", "Wait until %1 finishes", "请等待%1结束", "انتظر حتى ينتهي %1" },
        { "Sesion recuperada - %1", "Sesión recuperada · %1", "Session restored · %1", "会话已恢复 — %1", "استُعيدت الجلسة — %1" },
        { "Sesion recuperada", "Sesión recuperada", "Session restored", "会话已恢复", "استُعيدت الجلسة" },

        // --- Browser -------------------------------------------------------
        // --- Los sonidos de fabrica (Kits.h) --------------------------------
        { "FABRICA",        "FÁBRICA",         "FACTORY",    "内置",       "المصنع" },

        // --- INSTRUMENTOS: el contenido descargable (Instrumentos.h) --------
        //  La tapa que decia FABRICA lleva ahora al catalogo, donde la fabrica
        //  es el primer pack. La fila FABRICA se queda porque el manual la
        //  nombra al contar de donde salen los sesenta y cuatro.
        { "INSTRUMENTOS",   "",         "INSTRUMENTS", "乐器",     "آلات" },
        { "PACK",           "",         "PACK",       "音色包",     "حزمة" },
        { "Los packs van en %1", "",
          "Packs go in %1", "音色包放在 %1", "توضع الحزم في %1" },
        { "BANCO %1",       "",         "BANK %1",    "音色库 %1",     "البنك %1" },
        { "%1 de %2",       "",         "%1 of %2",   "%1 / %2",    "%1 من %2" },
        { "No hay instrumentos instalados", "",
          "No instruments installed", "尚未安装任何乐器",
          "لا توجد آلات مثبتة" },
        { "Toca uno y sus 16 presets van al banco %1. Lo que hubiera se pierde.", "",
          "Tap one and its 16 presets go to bank %1. Whatever was there is lost.",
          "轻触其中一个，它的 16 个预设会进入音色库 %1。原有内容将丢失。",
          "المس واحدًا فتنتقل إعداداته المسبقة الـ 16 إلى البنك %1. ويضيع ما كان فيه." },
        { "Este pack no esta comprado.", "Este pack no está comprado.",
          "This pack has not been purchased.", "此音色包尚未购买。",
          "لم يتم شراء هذه الحزمة." },
        { "%1 no esta comprado", "%1 no está comprado",
          "%1 has not been purchased", "%1 尚未购买",
          "%1 غير مشترى" },
        { "Banco %1: %2",   "",         "Bank %1: %2", "音色库 %1：%2",  "البنك %1: %2" },
        { "ACUSTICA",       "ACÚSTICA",         "ACOUSTIC",   "原声",       "أكوستيك" },
        { "MAQUINA",        "MÁQUINA",         "MACHINE",    "机器",       "آلة" },
        { "TEXTURA",        "",         "TEXTURE",    "质感",       "نسيج" },
        { "TONOS",          "",         "TONES",      "音调",       "نغمات" },
        { "CARGAR EN PAD %1", "",       "LOAD INTO PAD %1", "载入音垫 %1", "تحميل في باد %1" },
        { "Muestra para el pad %1", "", "Sample for pad %1",
                                        "音垫 %1 的采样",
                                        "عينة للباد %1" },
        { "elige una muestra  -  wav / aiff / flac / ogg / mp3", "elige una muestra  ·  wav / aiff / flac / ogg / mp3",
          "pick a sample  ·  wav / aiff / flac / ogg / mp3",
          "选一个采样  ·  wav / aiff / flac / ogg / mp3",
          "اختر عينة  ·  wav / aiff / flac / ogg / mp3" },
        { "CARGAR",         "",         "LOAD",       "载入",       "تحميل" },
        { "SISTEMA",        "",         "SYSTEM",     "系统",       "النظام" },
        //  MIS KITS y no "KITS" a secas: la carpeta guarda los que ha hecho
        //  esta persona, y al lado de FABRICA -que son los de la casa- la
        //  palabra sola no distingue nada.
        { "MIS KITS",       "",         "MY KITS",    "我的套件",   "أطقمي" },
        { "Aun no has guardado ningun kit", "Aún no has guardado ningún kit",
          "No kits saved yet", "还没有保存任何套件", "لم تحفظ أي طقم بعد" },
        { "Cargando pad %1...", "",     "Loading pad %1...", "正在载入音垫 %1…", "جارٍ تحميل باد %1…" },
        { "Pad %1 cargado  [%2]", "",   "Pad %1 loaded  [%2]", "音垫 %1 已载入 [%2]", "تم تحميل باد %1 [%2]" },
        { "Fallo al cargar: %1", "",    "Could not load: %1", "载入失败：%1", "تعذّر التحميل: %1" },
        //  Lo que dice SampleLoader cuando una muestra no entra: iba crudo y en
        //  ingles, chino o arabe salia en castellano detras de "Could not load:".
        { "no existe el archivo", "", "file does not exist", "文件不存在", "الملف غير موجود" },
        { "sin permiso de lectura", "", "no read permission", "没有读取权限", "لا إذن بالقراءة" },
        { "documento no accesible", "", "document not accessible", "文档无法访问", "المستند غير متاح" },
        { "sin flujo de datos", "", "no data stream", "没有数据流", "لا يوجد تدفق بيانات" },
        { "demasiado grande: %1 (tope %2)", "", "too large: %1 (limit %2)", "太大：%1（上限 %2）", "كبير جدًا: %1 (الحد %2)" },
        { "demasiado grande: pasa de %1", "", "too large: over %1", "太大：超过 %1", "كبير جدًا: أكثر من %1" },
        { "sin memoria al leer el archivo", "", "out of memory reading the file", "读取文件时内存不足", "نفدت الذاكرة أثناء قراءة الملف" },
        { "solo %1 bytes", "", "only %1 bytes", "只有 %1 字节", "%1 بايت فقط" },
        { "audio vacio", "audio vacío", "empty audio", "音频为空", "صوت فارغ" },
        { "dura %1 min (tope %2)", "", "lasts %1 min (limit %2)", "时长 %1 分钟（上限 %2）", "مدته %1 دقيقة (الحد %2)" },
        { "ocuparia %1 en memoria (tope %2)", "ocuparía %1 en memoria (tope %2)", "would take %1 of memory (limit %2)", "将占用 %1 内存（上限 %2）", "سيشغل %1 من الذاكرة (الحد %2)" },
        { "sin memoria para %1", "", "out of memory for %1", "内存不足以容纳 %1", "لا ذاكرة كافية لـ %1" },
        { "formato no reconocido", "", "unrecognised format", "无法识别的格式", "صيغة غير معروفة" },
        { "muestra corrupta",      "", "corrupt sample",      "样本已损坏",     "عينة تالفة" },
        { "no pude abrir el archivo", "", "could not open the file", "无法打开文件", "تعذّر فتح الملف" },
        { "No se pudo leer: %1", "",    "Could not read: %1", "无法读取：%1", "تعذّرت القراءة: %1" },
        { "Sin permiso de audio: no puedo leer tus carpetas de muestras", "",
          "No audio permission: I cannot read your sample folders",
          "没有音频权限：无法读取你的采样文件夹",
          "لا يوجد إذن للصوت: لا أستطيع قراءة مجلدات العينات" },

        // --- Status line ---------------------------------------------------
        { "Toca un pad para sonar", "", "Tap a pad to play it", "点音垫即可发声", "المس بادًا ليصدر صوتًا" },
        { "LOAD armado - toca un pad para cargarlo", "CARGAR listo: toca un pad para cargarlo", "LOAD armed · tap a pad to load it",
                                        "已开启载入 — 点一个音垫来载入",
                                        "وضع التحميل — المس بادًا لتحميله" },
        { "Pad vacio - pulsa LOAD y toca el pad para cargarlo", "Pad vacío · pulsa CARGAR y toca el pad para cargarlo",
          "Empty pad · press LOAD and tap the pad to load it",
          "空音垫 — 先按载入，再点这个音垫",
          "باد فارغ — اضغط تحميل ثم المس الباد" },
        { "REC: toca pads para grabarlos en el patron", "REC: toca pads para grabarlos en el patrón", "REC: tap pads to write them into the pattern",
                                        "录音：点音垫就会写进乐句",
                                        "تسجيل: المس الباد لتُكتب في النمط" },
        { "REC apagado",    "",         "REC off",    "录音已关", "التسجيل متوقف" },
        { "Grabado pad %1 en paso %2 (P%3)", "", "Pad %1 written into step %2 (P%3)",
                                        "音垫 %1 已写入第 %2 步（P%3）",
                                        "كُتب باد %1 في الخطوة %2 (P%3)" },
        { "Grabando pad %1  %2s / %3s", "", "Recording pad %1  %2s / %3s",
                                        "正在录音垫 %1  %2s / %3s",
                                        "جارٍ تسجيل باد %1  %2s / %3s" },
        { "Grabando pad %1  %2s", "",   "Recording pad %1  %2s", "正在录音垫 %1  %2s", "جارٍ تسجيل باد %1  %2s" },
        { "Grabado en el pad %1  [%2s]", "", "Recorded into pad %1  [%2s]", "已录入音垫 %1 [%2s]", "سُجّل في باد %1 [%2s]" },
        { "No se grabo nada", "No se grabó nada",       "Nothing was recorded", "什么都没录到", "لم يُسجّل شيء" },
        { "Paraste en la cuenta atras: la toma no llego a empezar", "Paraste en la cuenta atrás: la toma no llegó a empezar",
                                        "You stopped during the count-in: the take never started",
                                        "你在倒数时停止了：录音还没开始", "أوقفت أثناء العدّ التنازلي: لم يبدأ التسجيل" },
        { "El micro no llego a abrir: prueba otra vez", "El micro no llegó a abrir: prueba otra vez",
                                        "The microphone never opened: try again",
                                        "麦克风没有打开：请再试一次", "لم يُفتح الميكروفون: حاول مرة أخرى" },
        { "El micro no entrego sonido: mira el permiso o la entrada", "El micro no entregó sonido: mira el permiso o la entrada",
                                        "The microphone gave no sound: check the permission or the input",
                                        "麦克风没有声音：请检查权限或输入", "لم يُعطِ الميكروفون صوتًا: تحقق من الإذن أو المدخل" },
        { "sin permiso de microfono", "sin permiso de micrófono", "no microphone permission", "没有麦克风权限", "لا يوجد إذن للميكروفون" },
        { "Sin permiso de microfono: no puedo grabar", "Sin permiso de micrófono: no puedo grabar", "No microphone permission: I cannot record",
                                        "没有麦克风权限：无法录音",
                                        "لا يوجد إذن للميكروفون: لا أستطيع التسجيل" },
        { "Microfono bloqueado: activalo en Permisos y vuelve", "Micrófono bloqueado: actívalo en Permisos y vuelve",
                                        "Microphone blocked: turn it on in Permissions and come back",
                                        "麦克风被禁止：请在权限中开启后返回", "الميكروفون محظور: فعّله في الأذونات ثم عُد" },
        { "Toca otra vez para confirmar", "", "Tap again to confirm", "再点一次确认", "المس مرة أخرى للتأكيد" },
        { "Audio cedido a otra app", "", "Audio handed to another app", "音频已交给其他应用", "أُعطي الصوت لتطبيق آخر" },
        { "En pausa: otra app tiene el audio", "", "Paused: another app has the audio",
                                        "已暂停：其他应用占用音频",
                                        "موقف: تطبيق آخر يستخدم الصوت" },
        { "Deshecho: %1",   "",         "Undone: %1", "已撤销：%1", "تم التراجع: %1" },
        { "Rehecho: %1",    "",         "Redone: %1", "已重做：%1", "تمت الإعادة: %1" },
        { "auto chop",      "",         "auto chop",  "自动切片", "تقطيع تلقائي" },
        { "vaciar patron",  "vaciar patrón",         "clear pattern", "清空乐句", "تفريغ النمط" },
        { "Tono de prueba", "",         "Test tone",  "测试音",  "نغمة اختبار" },
        { "Sin dispositivo de audio: no puede sonar", "", "No audio device: nothing can sound", "没有音频设备：无法发声", "لا يوجد جهاز صوت: لا يمكن أن يصدر صوت" },
        { "SIN AUDIO: no hay salida abierta, asi que nada avanza",
                                        "SIN AUDIO: no hay salida abierta, así que nada avanza",
                                        "NO AUDIO: no output is open, so nothing moves",
                                        "无音频：没有打开的输出，因此不会走动",
                                        "لا صوت: لا يوجد مخرج مفتوح، لذلك لن يتقدم شيء" },
        { "NO QUEDAN PADS LIBRES", "", "NO FREE PADS LEFT", "没有空闲音垫", "لا توجد بادات فارغة" },
        { "P%1 vaciado: DESHACER lo devuelve", "", "P%1 cleared: UNDO brings it back",
                                        "P%1 已清空：可用撤销恢复", "تم تفريغ P%1: التراجع يعيده" },
        { "El patron acaba en el paso %1: sube LARGO",
                                        "El patrón acaba en el paso %1: sube LARGO",
                                        "The pattern ends at step %1: raise LENGTH",
                                        "乐句在第 %1 步结束：调大长度",
                                        "ينتهي النمط عند الخطوة %1: زِد الطول" },
        { "SIN AUDIO", "", "NO AUDIO", "无音频", "لا صوت" },
        { "%1 en CANAL %2: entra el pad %3", "", "%1 on CHANNEL %2: pad %3 joins", "%1 在通道 %2：加入音垫 %3", "%1 في القناة %2: ينضم الباد %3" },
        { "%1 en CANAL %2", "", "%1 on CHANNEL %2", "%1 在通道 %2", "%1 في القناة %2" },
        { "%1 en CANAL %2: entran los %3 pads", "", "%1 on CHANNEL %2: all %3 pads join", "%1 在通道 %2：全部 %3 个音垫加入", "%1 في القناة %2: تنضم البادات الـ %3 كلها" },
        { "EFECTOS · CANAL %1 · %2", "", "EFFECTS · CHANNEL %1 · %2", "效果 · 通道 %1 · %2", "مؤثرات · قناة %1 · %2" },
        { "CONTROL · %1",   "",   "CONTROL · %1", "控制 · %1", "تحكم · %1" },
        { "DISTORSION", "DISTORSIÓN", "DISTORTION", "失真", "تشويه" },
        { "RETARDO", "", "DELAY", "延迟", "تأخير" },
        { "REDUCTOR DE BITS", "", "BITCRUSHER", "比特粉碎", "تقليل البتات" },
        { "REVERB", "", "REVERB", "混响", "صدى" },
        { "ECUALIZADOR", "", "EQUALIZER", "均衡器", "معادل" },
        { "COMPRESOR", "", "COMPRESSOR", "压缩器", "ضاغط" },
        { "PUERTA", "", "GATE", "噪声门", "بوابة" },
        { "DE-ESSER", "", "DE-ESSER", "齿音消除", "مزيل الصفير" },
        { "LIMITADOR", "", "LIMITER", "限幅器", "محدد" },
        { "CORO", "", "CHORUS", "合唱", "كورس" },
        { "FLANGER", "", "FLANGER", "镶边", "فلانجر" },
        { "PHASER", "", "PHASER", "移相", "فيزر" },
        { "TREMOLO", "TRÉMOLO", "TREMOLO", "颤音", "ترعيد" },
        { "MODULADOR ANILLO", "", "RING MOD", "环形调制", "تعديل حلقي" },
        { "TRANSPOSITOR", "", "PITCH SHIFT", "变调", "إزاحة النغمة" },
        { "ANCHURA", "", "STEREO WIDTH", "立体声宽度", "عرض ستيريو" },
        { "EXCITADOR", "", "EXCITER", "激励器", "مثير" },
        { "TRANSITORIOS", "", "TRANSIENTS", "瞬态", "العابرات" },
        { "CONGELAR", "", "FREEZE", "冻结", "تجميد" },
        { "WAH", "", "WAH", "哇音", "واه" },
        { "OCTAVADOR", "", "OCTAVER", "八度器", "مضاعف الأوكتاف" },
        { "AMBIENTE", "", "AMBIENCE", "环境", "أجواء" },
        { "FORMANTE", "", "FORMANT", "共振峰", "مُشكِّل الصوت" },
        { "PLEGADOR", "", "WAVEFOLDER", "波形折叠", "طي الموجة" },
        { "ROTATIVO", "", "ROTARY", "旋转音箱", "دوّار" },
        { "PING-PONG", "", "PING-PONG", "乒乓延迟", "بينغ بونغ" },
        { "ATENUADOR", "", "DUCKER", "闪避", "خافض" },
        { "REPETIDOR", "", "REPEATER", "重复器", "مكرر" },
        { "EQ GRAFICO", "EQ GRÁFICO", "GRAPHIC EQ", "图示均衡", "معادل رسومي" },   // analogico#
        { "PREVIO VALVULA", "PREVIO VÁLVULA", "TUBE PREAMP", "电子管前级", "مضخم صمامي" },
        { "ANALOGICO", "ANALÓGICO", "ANALOG", "模拟", "تناظري" },
        { "CALOR", "", "WARMTH", "温暖", "دفء" },
        { "CARACTER", "CARÁCTER", "CHARACTER", "特性", "طابع" },   // plato#paginas
        { "Pagina anterior", "Página anterior", "Previous page", "上一页", "الصفحة السابقة" },
        { "Pagina siguiente", "Página siguiente", "Next page", "下一页", "الصفحة التالية" },
        { "SATURA", "", "SATURATE", "饱和", "تشبيع" },
        { "VELOCIDAD", "", "SPEED", "速度", "سرعة" },
        { "GEQ - arrastra un fader", "GEQ · arrastra un fader", "GEQ · drag a fader", "GEQ · 拖动推子", "اسحب فيدر في GEQ" },
        { "GUITARRA|preset", "", "GUITAR", "吉他", "غيتار" },
        { "TELEFONO|preset", "TELÉFONO", "PHONE", "电话", "هاتف" },
        { "LIMPIO|preset", "", "CLEAN", "干净", "نظيف" },
        { "CALIDO|preset", "CÁLIDO", "WARM", "温暖", "دافئ" },
        { "EMPUJADO|preset", "", "PUSHED", "推动", "مدفوع" },
        { "SATURADO|preset", "", "SATURATED", "饱和", "مشبع" },
        { "MASTER|preset", "", "MASTER", "母带", "ماستر" },
        { "PEGAMENTO|preset", "", "GLUE", "黏合", "لاصق" },
        { "CASETE|preset", "", "CASSETTE", "卡带", "كاسيت" },
        { "APRETADA|preset", "", "SQUEEZED", "压紧", "مضغوط" },
        { "SAMPLING", "", "SAMPLING", "采样", "أخذ العينات" },   // sampling#
        { "SAMPLER VINTAGE", "", "VINTAGE SAMPLER", "复古采样器", "سامبلر كلاسيكي" },
        { "CLIPPER", "", "CLIPPER", "削波器", "قاطع الذروة" },
        { "VINILO", "", "VINYL", "黑胶", "فينيل" },
        { "COMPRESOR DE BUS", "", "BUS COMPRESSOR", "编组压缩器", "ضاغط الناقل" },
        { "MULTIBANDA", "", "MULTIBAND", "多频段", "متعدد النطاقات" },
        { "FRENO DE CINTA", "", "TAPE STOP", "磁带停止", "إيقاف الشريط" },
        { "DESGASTE", "", "WEAR", "磨损", "تآكل" },
        { "WOW", "", "WOW", "抖晃", "تموج" },
        { "FRENO", "", "BRAKE", "刹车", "فرملة" },
        { "DOCE BITS|preset", "", "12 BIT", "12 位", "١٢ بت" },
        { "BOOM BAP|preset", "", "BOOM BAP", "老派说唱", "بوم باب" },
        { "LOFI|preset", "", "LO-FI", "低保真", "لو-فاي" },
        { "CAJA|preset", "", "SNARE", "军鼓", "سنير" },
        { "BUS|preset", "", "BUS", "编组", "ناقل" },
        { "DURO|preset", "", "HARD", "硬", "قاسٍ" },
        { "REDONDO|preset", "", "ROUND", "圆润", "مستدير" },
        { "NUEVO|preset", "", "NEW", "全新", "جديد" },
        { "GASTADO|preset", "", "WORN", "磨旧", "مهترئ" },
        { "MAREO|preset", "", "SEASICK", "晕眩", "دوار" },
        { "BATERIA|preset", "BATERÍA", "DRUMS", "鼓组", "طبول" },
        { "PARALELO|preset", "", "PARALLEL", "并联", "متوازي" },
        { "SUTIL|preset", "", "SUBTLE", "细微", "خفيف" },
        { "PAD|preset", "", "PAD", "音垫", "باد" },
        { "TOTAL|preset", "", "FULL", "全开", "كامل" },
        { "PARADA|preset", "", "STOP", "停住", "توقف" },
        { "FINAL|preset", "", "ENDING", "结尾", "نهاية" },
        { "Pad %1 -> zati %2 %3", "",   "Pad %1 -> zati %2 %3", "音垫 %1 → zati %2 %3", "باد %1 ← zati %2 %3" },

        // --- MIX / RACK / SONG ---------------------------------------------
        { "RACK",           "",         "RACK",       "机架",       "الراك" },
        //  LA MESA ENTRE LOS PADS Y LOS EFECTOS. Claves propias y no `MEZCLA`
        //  ni `ENVIOS`, que ya significan otra cosa en esta app: reaprovechar
        //  una clave por parecerse en espanol sale mal en las otras tres, que
        //  es lo que costo ATRAS y EMPEZAR en el tour.
        //
        //  Y «CANAL» a secas es clave nueva aunque la palabra ya este en la
        //  tabla: lo que hay es «Ganancia canal %1», que es el nombre para
        //  TalkBack del fader de un PAD en la mesa — o sea la palabra cogida
        //  por lo que no era, y que esta tanda corrige a «pad».
        { "CANAL",          "",         "CHANNEL",    "通道",       "قناة" },
        { "CANALES",        "",         "CHANNELS",   "通道",       "القنوات" },
        { "CANAL %1",       "",         "CHANNEL %1", "通道 %1",    "قناة %1" },
        //  LA FICHA DEL CANAL: su nombre, su icono o un dibujo a dedo.
        { "ICONO",          "",         "ICON",       "图标",       "أيقونة" },
        { "NUMERO",         "NÚMERO",         "NUMBER",     "编号",       "الرقم" },
        { "DIBUJAR",        "",         "DRAW",       "绘制",       "ارسم" },
        { "USAR",           "",         "USE",        "使用",       "استخدم" },
        { "%1 PADS",        "",         "%1 PADS",    "%1 音垫",    "%1 باد" },
        { "1 PAD",          "",         "1 PAD",      "1 音垫",     "باد واحد" },
        { "cuanto de este canal pasa por cada efecto", "cuánto de este canal pasa por cada efecto",
                                        "how much of this channel goes through each effect",
                                                      "该通道有多少经过每个效果",
                                                      "مقدار ما يمر من هذه القناة عبر كل مؤثر" },
        { "SIN SOLO",       "",         "NO SOLO",    "取消独奏", "بلا منفرد" },
        { "SOLO ACTIVO",    "",         "SOLO ACTIVE","独奏中",  "منفرد فعّال" },
        //  SOLO DESDE LA CARA. En castellano y en ingles la palabra es la
        //  misma -es la que lleva escrita cualquier mesa- y va en
        //  UNTRANSLATED_OK; en chino y en arabe no lo es, y una tapa en latino
        //  en medio de una cara traducida se lee como un olvido. Son las mismas
        //  palabras que ya usaban MANTEN SOLO y las frases de abajo.
        { "SOLO",           "",         "SOLO",       "独奏",     "منفرد" },
        //  QUE SE VA A DESHACER. Solo para el lector de pantalla: en la tapa
        //  no cabe -96 px clavados- y en el renglon de estado ya lo dice la
        //  frase que deja la accion.
        { "DESHACER %1",    "",         "UNDO %1",    "撤销 %1",  "تراجع %1" },
        { "REHACER %1",     "",         "REDO %1",    "重做 %1",  "إعادة %1" },
        { "SOLO: toca pads para aislarlos - manten SOLO para quitarlos todos", "SOLO: toca pads para aislarlos · mantén SOLO para quitarlos todos",
                                        "SOLO: tap pads to isolate them · hold SOLO to clear",
                                        "独奏：点击音垫以独奏，长按独奏全部取消",
                                        "منفرد: المس البادات لعزفها وحدها · اضغط منفرد مطولًا لإلغاء الكل" },
        { "SOLO apagado",   "",         "SOLO off",   "独奏已关闭", "منفرد متوقف" },
        { "SOLO pad %1",    "",         "SOLO pad %1","独奏音垫 %1", "منفرد: الباد %1" },
        { "SOLO fuera del pad %1", "",  "SOLO off pad %1", "取消独奏音垫 %1",
                                        "إلغاء منفرد الباد %1" },
        { "Sin solos",      "",         "No solos",   "没有独奏",   "لا منفرد" },
        { "Pad vacio - no hay nada que aislar", "Pad vacío · no hay nada que aislar",
                                        "Empty pad · nothing to isolate",
                                        "空音垫 — 没有可独奏的内容",
                                        "باد فارغ — لا شيء لعزفه منفردًا" },
        //  Y NO «CUANTO ENTRA EN», que describe un ENVIO y por tanto era falso
        //  en nueve de los once tipos: subir el fader de un inserto no anade,
        //  QUITA senal seca. «Pasa por» es verdad en los dos, y cual de las dos
        //  cosas es cada fila lo dice el fader dibujado. Ver
        //  ZatiLookAndFeel::drawLinearSlider y AudioEngine::sustituye.
        { "cuanto de este pad pasa por cada efecto", "cuánto de este pad pasa por cada efecto", "how much of this pad goes through each effect",
                                        "这个音垫经过每个效果的量",
                                        "مقدار ما يمر من هذا الباد عبر كل مؤثر" },
        //  LAS DOS FAMILIAS, en palabras, para quien no ve la pantalla. Claves
        //  propias y no `ENVIOS` ni `MEZCLA`, que ya significan otra cosa en
        //  esta app: reaprovechar una clave por parecerse en espanol sale mal
        //  en las otras tres, que es lo que costo ATRAS y EMPEZAR en el tour.
        { "SUSTITUYE",      "",         "REPLACES",   "替换",       "يستبدل" },
        { "SUMA",           "",         "ADDS",       "叠加",       "يضيف" },
        { "VACIA",          "VACÍA",         "EMPTY",      "空",         "فارغ" },
        { "RETORNO",        "",         "RETURN",     "返回",       "عودة" },
        { "CH. %1",         "",         "CH. %1",     "通道 %1",    "قناة %1" },
        { "ENVIOS",         "ENVÍOS",   "SENDS",      "发送",       "إرسال" },
        { "ENVIA",          "ENVÍA",    "SENDS",      "发送",       "يرسل" },
        { "AL TEMPO",       "",         "SYNC",       "同步",       "مزامنة" },
        { "%1 TIEMPOS",     "",         "%1 BEATS",   "%1 拍",      "النبضات: %1" },
        { "1 TIEMPO",       "",         "1 BEAT",     "1 拍",       "1 نبضة" },
        { "Envio del canal %1 al %2", "Envío del canal %1 al %2", "Send from channel %1 to %2", "通道 %1 发送到 %2", "إرسال من القناة %1 إلى %2" },
        { "SONIDO|cancion", "SONIDO",   "ONE SHOT",   "单音",       "لقطة" },
        //  LAS DOS DE LA TAPA DE MODO, con clave propia. La de CANCION vivia
        //  en la clave «CANCION» a secas y en espanol coincidia con la
        //  pestana que abre la ficha — el homonimo que `Tests/duplicados.md`
        //  senala. Las otras tres lenguas ya decian «modo».
        //  Y EL ROTULO SE QUEDA CORTO, QUE ES EL SEXTO ARREGLO DE ESTA CASA
        //  QUE SALE PEOR Y SE DESHACE.
        //
        //  El primer intento fue decirlo entero -«MODO CANCION» y «MODO
        //  PATRON», que es lo que las otras tres lenguas ya decian- y el banco
        //  lo tumbo con su cifra: de 0 TRUNC a 211, «MODO CANCION» pidiendo
        //  70 px con 51 en la cara de un 344x882 y «PATTERN MODE» con 54 en un
        //  360x1280. Esta casa ya tiene escrito dos veces que **cambiar un
        //  rotulo entero por uno cortado no es un arreglo**, y aqui el precio
        //  de quitar un homonimo eran doscientas once tapas cortadas.
        //
        //  Lo que SI se queda es la clave propia: la tapa de modo y la pestana
        //  que abre la ficha dejan de compartir fila, asi que tocar una no
        //  mueve la otra, y de paso `exportSourceLabel` deja de decir «Origen:
        //  SONG MODE» en tres de los cuatro idiomas. El homonimo del espanol
        //  queda, medido y escrito: cuesta menos que su arreglo.
        //  Y LA PALABRA DE ESTA TAPA NO ES LA DE NINGUN SITIO.
        //
        //  La columna de anulacion decia CANCION y PATRON — prestadas de la
        //  puerta que abre la ficha y de la pestaña de la pagina— y eso ponia
        //  DOS tapas con la misma palabra y el mismo dibujo en la MISMA
        //  pantalla: en la cara en modo cancion, `songButton` y esta; y en la
        //  pagina del piano, la pestaña PATRON y esta. Lo canto la regla nueva
        //  de `Tests/planos.py` con las dos, y la segunda no la habia visto
        //  nadie.
        //
        //  Se arreglo una vez con «MODO CANCION» y se DESHIZO: esa fila se
        //  reparte por el TEXTO y pedia 70 px donde tiene 51 — de 0 TRUNC a
        //  211. Asi que la palabra tiene que ser corta Y suya, y la que ya usa
        //  esta casa para la linea de tiempo es ARREGLO: «grabar al arreglo»,
        //  «las herramientas de arreglo». Enfrente, CICLO — el patron dando
        //  vueltas— que no es BUCLE porque BUCLE ya es el tramo de la cancion y
        //  volveria a chocar en la ficha donde esta tapa tambien vive.
        //
        //  El DIBUJO se queda: sigue significando lo mismo, y la pareja ya se
        //  separa por la palabra, que es lo que se lee primero.
        { "MODO CANCION|modo", "ARREGLO", "ARRANGE",    "编排",     "ترتيب" },
        { "MODO PATRON|modo",  "CICLO",   "CYCLE",      "循环",     "دورة" },
        { "toca un compas para poner el patron", "toca un compás para poner el patrón", "tap a bar to place the pattern",
                                        "点一个小节放置乐句",
                                        "المس مازورة لوضع النمط" },
        { "toca un compas para soltar el sonido", "toca un compás para soltar el sonido", "tap a bar to drop the sound",
                                        "点一个小节放置声音",
                                        "المس مازورة لإسقاط الصوت" },
        { "toca un bloque para borrarlo", "", "tap a block to erase it", "点块即可删除", "المس كتلة لمسحها" },
        { "PLAY toca la cancion", "PLAY toca la canción",   "PLAY plays the song", "播放键播放整首歌", "زر التشغيل يشغّل الأغنية" },
        { "PLAY toca el patron / la cadena", "PLAY toca el patrón / la cadena", "PLAY plays the pattern / the chain",
                                        "播放键播放乐句或串联",
                                        "زر التشغيل يشغّل النمط أو السلسلة" },

        // --- Export --------------------------------------------------------
        { "MASTER",         "",         "MASTER",     "总输出", "الماستر" },
        { "PISTAS",         "",         "STEMS",      "分轨",       "المسارات" },
        { "PISTA",          "",         "TRACK",      "音轨",       "مسار" },
        { "CANCELAR",       "",         "CANCEL",     "取消",       "إلغاء" },
        { "renderizando...", "exportando...", "rendering...", "正在渲染…", "جارٍ التصدير…" },
        //  EL REBOTE EN VIVO, que es el tercer modo de EXPORTAR: la cancion
        //  SUENA y lo que suena se escribe. Ver RebotVivo en Exporter.h.
        { "EN VIVO",        "",         "LIVE",       "实时",        "مباشر" },
        //  LAS DOS DEL XY SIN EFECTO PUESTO. Ver paintXySheetContent: la
        //  pagina decia «XY · FLT · EN ESPERA» con las seis ranuras a «+».
        { "PON UN EFECTO",  "",         "ADD AN EFFECT", "放一个效果", "أضف مؤثرًا" },
        //  LAS DOS DEL NAVEGADOR VACIO. Ver refrescaBrowseVacio: dos tercios
        //  de ficha en negro y ni una linea se leen como que la app no cargo.
        { "aun sin sonidos: toca EXTRAS", "aún sin sonidos: toca EXTRAS", "no sounds yet: tap EXTRAS", "还没有声音：点“附加”", "لا أصوات بعد: المس إضافات" },
        { "prueba en otra carpeta", "", "try another folder", "请试其他文件夹", "جرّب مجلدًا آخر" },
        { "vacia, pero vale",      "vacía, pero vale", "empty, but it works", "为空，但可用", "فارغ، لكنه يعمل" },
        { "toca un + para poner uno", "", "tap a + to add one", "点击 + 来添加", "المس + لإضافة واحد" },
        { "COMPARTIR",      "",         "SHARE",      "分享",        "مشاركة" },
        { "compartir es del telefono", "compartir es del teléfono", "sharing is a phone thing", "分享需要手机", "المشاركة من الهاتف" },
        { "grabando en vivo...", "",    "recording live...", "正在实时录制…",
                                        "جارٍ التسجيل المباشر…" },
        { "En vivo: %1",    "",         "Live: %1",   "实时：%1",     "مباشر: %1" },
        //  Y LO TIRADO SE DICE. Un anillo que se llena porque el disco no llega
        //  deja huecos en el fichero, y un rebote con huecos que no avisa es
        //  peor que uno que falla.
        { "En vivo: %1 con %2 muestras perdidas", "",
          "Live: %1 with %2 samples dropped", "实时：%1，丢失 %2 个采样",
          "مباشر: %1 مع فقدان %2 عينة" },
        { "no se pudo escribir el rebote en vivo", "",
          "could not write the live bounce", "无法写入实时导出",
          "تعذر كتابة التصدير المباشر" },
        { "escribiendo %1", "",         "writing %1", "正在写入 %1", "جارٍ كتابة %1" },
        { "listo: %1",      "",         "done: %1",   "完成：%1", "تمّ: %1" },
        { "destino",        "",         "goes to",    "保存到",  "إلى" },


        // --- Export panel --------------------------------------------------
        { "fuente",         "",         "source",     "来源",       "المصدر" },
        { "duracion",       "duración",         "length",     "时长",       "المدة" },
        //  La cola va dicha aparte: el fichero mide cuerpo + cola y la ficha
        //  lo anuncia igual (feria 2026-10, J1 y J2).
        { "+ %1 s de cola", "",         "+ %1 s tail", "+ %1 秒尾音", "+ ذيل %1 ث" },
        { "pistas",         "",         "tracks",     "轨道",       "المسارات" },
        //  Y ESTA FILA LA COMPARTE `lengthSlider`, que desde que la rejilla
        //  es una vista dice el largo del patron en compases y no en pasos
        //  guardados -que no son los cuadraditos que se ven-. Se escribio
        //  una segunda copia aqui arriba y `Tests/lang.py` la canto: «fila
        //  duplicada, la segunda no se usa nunca». T() busca por la cadena
        //  en espanol, asi que una fila sirve a los dos sitios.
        { "%1 compases",    "",         "%1 bars",    "%1 小节",    "%1 مازورة" },
        { "1 compas",       "1 compás",         "1 bar",      "1 小节",     "1 مازورة" },
        { "vacio",          "vacío",         "empty",      "空",         "فارغ" },
        { "%1 pads que suenan", "",     "%1 pads that play", "%1 个音垫发声", "%1 باد يصدر صوتا" },
        { "1 pad que suena", "",        "1 pad that plays", "1 个音垫发声", "باد واحد يصدر صوتا" },
        { "CADENA (%1 patrones)", "",   "CHAIN (%1 patterns)", "串联（%1 个乐句）", "سلسلة (%1 نمط)" },
        { "PATRON P%1",     "PATRÓN P%1",         "PATTERN P%1","乐句 P%1",   "نمط P%1" },
        { "no hay nada grabado en %1", "", "there is nothing recorded in %1",
                                        "%1 里没有录到任何东西",
                                        "لا يوجد شيء مسجّل في %1" },

        // --- Accessible names (TalkBack) -----------------------------------
        { "Tono",           "",         "Pitch",      "音高",       "الطبقة" },
        { "Afinado",        "",         "Fine tune",  "微调",       "ضبط دقيق" },
        { "Volumen",        "",         "Volume",     "音量",       "المستوى" },
        { "Paneo",          "",         "Pan",        "声像",       "الاتزان" },
        { "Ataque",         "",         "Attack",     "起音",       "الهجوم" },
        { "Caida",          "Caída",         "Release",    "释音",       "التلاشي" },
        { "Inicio",         "",         "Start",      "起点",       "البداية" },
        { "Fin",            "",         "End",        "终点",       "النهاية" },
        { "Choke",          "Grupo",         "Choke",      "组切",       "الخنق" },
        { "Tempo|nombre",   "Tempo",    "Tempo",      "速度",       "الإيقاع" },
        { "Patron",         "Patrón",         "Pattern",    "乐句",       "نمط" },
        { "Nota",           "",         "Note",       "音符",       "نوتة" },
        { "Compases",       "",         "Bars",       "小节数",     "عدد المازورات" },
        { "Control %1",     "",         "Control %1", "控制 %1",    "تحكم %1" },
        { "Silencio %1",    "",         "Mute %1",    "静音 %1",    "كتم %1" },
        { "Solo %1",        "",         "Solo %1",    "独奏 %1",    "منفرد %1" },
        //  DEL PAD Y NO «DEL CANAL». Estas dos nombran el fader y el pan de un
        //  PAD en la mesa, y la palabra «canal» la coge ahora la mesa que hay
        //  entre los pads y los efectos — dos cosas con el mismo nombre son dos
        //  cosas que se confunden, y para quien no ve la pantalla es lo unico
        //  que las distingue.
        { "Ganancia pad %1", "",      "Gain pad %1",   "音垫 %1 增益", "كسب الباد %1" },
        { "Paneo pad %1",  "",        "Pan pad %1",    "音垫 %1 声像", "اتزان الباد %1" },
        { "Ancho pad %1",  "",        "Width pad %1",  "音垫 %1 宽度", "عرض الباد %1" },
        { "Ganancia canal %1", "",    "Gain channel %1", "通道 %1 增益", "كسب القناة %1" },
        { "Silencio canal %1", "",    "Mute channel %1", "通道 %1 静音", "كتم القناة %1" },
        { "Cerrar",              "",    "Close",              "关闭",       "إغلاق" },
        { "Entrada MIDI",        "",    "MIDI input",         "MIDI 输入",  "إدخال MIDI" },
        { "Salida MIDI",         "",    "MIDI output",        "MIDI 输出",  "إخراج MIDI" },
        { "Canal MIDI",          "",    "MIDI channel",       "MIDI 通道",  "قناة MIDI" },
        //  accesibilidad#0: lo que TalkBack dice de los lienzos.
        { "Rejilla de pasos",    "",    "Step grid",          "步进网格",   "شبكة الخطوات" },
        { "Piano roll",          "",    "Piano roll",         "钢琴卷帘",   "لفافة البيانو" },
        { "Cancion por pistas",  "Canción por pistas", "Song by tracks", "按音轨的歌曲", "الأغنية حسب المسارات" },
        { "Pad XY",              "",    "XY pad",             "XY 面板",    "باد XY" },
        { "Curva del EQ",        "",    "EQ curve",           "均衡曲线",   "منحنى المعادل" },
        { "Teclado",             "",    "Keyboard",           "键盘",       "لوحة المفاتيح" },
        { "Desliza arriba o abajo para moverte; toque doble para tocar", "",
          "Swipe up or down to move; double tap to play",
          "上下滑动来移动；双击来演奏",
          "اسحب لأعلى أو لأسفل للتنقل؛ انقر مرتين للعزف" },
        { "Paso %1, pad %2: encendido", "", "Step %1, pad %2: on",   "步 %1，音垫 %2：开", "الخطوة %1، الباد %2: تشغيل" },
        { "Paso %1, pad %2: apagado",   "", "Step %1, pad %2: off",  "步 %1，音垫 %2：关", "الخطوة %1، الباد %2: إيقاف" },
        { "Paso %1, nota %2: puesta",   "", "Step %1, note %2: set",  "步 %1，音符 %2：已放置", "الخطوة %1، النوتة %2: موضوعة" },
        { "Paso %1, nota %2: libre",    "", "Step %1, note %2: empty", "步 %1，音符 %2：空", "الخطوة %1، النوتة %2: فارغة" },
        { "Pista %1, compas %2: bloque", "Pista %1, compás %2: bloque", "Track %1, bar %2: block", "音轨 %1，小节 %2：片段", "المسار %1، المازورة %2: كتلة" },
        { "Pista %1, compas %2: vacio",  "Pista %1, compás %2: vacío",  "Track %1, bar %2: empty", "音轨 %1，小节 %2：空", "المسار %1، المازورة %2: فارغة" },
        { "Banda %1, %2 Hz: %3 dB",     "", "Band %1, %2 Hz: %3 dB", "频段 %1，%2 Hz：%3 dB", "النطاق %1، %2 هرتز: %3 dB" },
        { "Tecla %1",                   "", "Key %1",                "琴键 %1",  "المفتاح %1" },
        { "Nombre del proyecto", "",    "Project name",       "工程名称",   "اسم المشروع" },
        { "Nombre del preset",   "",    "Preset name",        "预设名称",   "اسم الإعداد المسبق" },
        { "Nombre del canal",    "",    "Channel name",       "通道名称",   "اسم القناة" },
        { "Solo canal %1", "",    "Solo channel %1", "通道 %1 独奏", "منفرد القناة %1" },
        { "semitonos",      "",         "semitones",  "半音",       "أنصاف نغمات" },
        { "centesimas",     "centésimas",         "cents",      "音分",       "سنتات" },
        { "del pad",        "",         "of the pad", "音垫的",     "للباد" },
        { "milisegundos",   "",         "milliseconds", "毫秒",     "مللي ثانية" },
        { "recorte",        "",         "trim",       "裁剪",       "القص" },
        { "grupo de corte", "",         "choke group","组切编组",   "مجموعة الخنق" },
        { "pulsos por minuto", "",      "beats per minute", "每分钟拍数", "نبضة في الدقيقة" },
        { "del secuenciador", "",       "of the sequencer", "音序器的", "للمتتابع" },
        { "del paso",       "",         "of the step","该步的",     "للخطوة" },
        { "del patron",     "del patrón",         "of the pattern", "乐句的", "للنمط" },
        { "del efecto",     "",         "of the effect", "效果的",  "للمؤثر" },
        { "del mezclador",  "",         "of the mixer","混音器的",  "للمازج" },

        // --- Audio panel ---------------------------------------------------
        { "AUDIO",          "",         "AUDIO",      "音频",       "الصوت" },
        //  LA VISTA DE PATRONES DE LA CANCION. Clave propia y no "PATRON",
        //  que esa es la pestana del secuenciador y significa otra cosa: alli
        //  es el patron entero -cadena, swing, rejilla- y aqui son los cuatro
        //  carriles de bloques. Reaprovechar una clave porque en espanol se
        //  parece es como sale mal en las otras tres.
        { "PATRONES",       "",         "PATTERNS",   "乐句",       "الأنماط" },
        //  EL ZOOM DE LA LINEA DE TIEMPO. Clave propia -"COMPAS" ya es la fila
        //  del secuenciador- y la cifra INTERPOLADA: una sola fila para los
        //  tres pasos, que es lo que hace que anadir un cuarto no cueste tres
        //  traducciones. Es la misma decision que el subtitulo del manual.
        { "IZQ|pie",        "IZQ",      "LEFT",       "前移",       "قبل" },
        { "DER|pie",        "DER",      "RIGHT",      "后移",       "بعد" },
        { "CORTO|pie",      "CORTO",    "SHORT",      "缩短",       "أقصر" },
        { "LARGO|pie",      "LARGO",    "LONG",       "加长",       "أطول" },
        { "METER|pie",      "METER",    "ADD",        "插入",       "إدراج" },
        { "QUITAR|pie",     "QUITAR",   "REMOVE",     "删除",       "حذف" },
        { "BUCLE|pie",      "BUCLE",    "LOOP",       "循环",       "تكرار" },
        { "DOBLAR|pie",     "DOBLAR",   "DOUBLE",     "加倍",       "ضعف" },
        { "MUDO|pie",       "MUDO",     "MUTE",       "静音",       "كتم" },
        { "CORTAR|pie",     "CORTAR",   "CUT",        "剪切",       "قص" },
        { "ELEGIR|pie",     "ELEGIR",   "SELECT",     "选择",       "تحديد" },
        { "%1 COMPASES|zoom", "",       "%1 BARS",    "%1 小节",    "%1 مازورة" },
        //  La cuarta herramienta de la linea de tiempo, y las dos lineas que
        //  dice al usarla. SILENCIAR y no MUTE: la app dice SIN SOLO, VACIAR y
        //  QUITAR RUIDO en castellano, y una palabra inglesa suelta en medio de
        //  esa fila se lee como que la escribio otra persona.
        { "SILENCIAR",      "",         "MUTE",       "静音",       "كتم" },
        { "Bloque en silencio", "",     "Block muted","块已静音",   "تم كتم الكتلة" },
        { "Bloque suena",   "",         "Block plays","块发声",     "الكتلة تعمل" },
        { "BUFER",          "BÚFER",         "BUFFER",     "缓冲",       "المخزن" },
        { "RELOJ",          "",         "CLOCK",      "时钟",       "الساعة" },
        { "IDIOMA",         "",         "LANGUAGE",   "语言",       "اللغة" },
        { "EQUIPO",         "",         "DEVICE",     "设备",       "الجهاز" },
        { "muestras",       "",         "samples",    "采样",       "عينة" },
        { "%1 nucleos",     "%1 núcleos",         "%1 cores",   "%1 核",      "الأنوية: %1" },
        { "%1 voces",       "",         "%1 voices",  "%1 复音",    "%1 صوتًا" },
        { "basica",         "básica",         "entry",      "入门",       "أساسي" },
        { "media",          "",         "mid",        "中端",       "متوسط" },
        { "alta",           "",         "high",       "高端",       "عالٍ" },
        { "muy alta",       "",         "flagship",   "旗舰",       "رائد" },
        { "sin dispositivo de audio", "", "no audio device", "没有音频设备", "لا يوجد جهاز صوت" },
        { "ruta",           "",         "path",       "通路",       "المسار" },
        { "reloj",          "",         "clock",      "时钟",       "الساعة" },
        { "bufer",          "búfer",         "buffer",     "缓冲",       "المخزن" },
        { "salida",         "",         "output",     "输出",       "الخرج" },
        { "medido",         "",         "measured",   "实测",       "المقاس" },
        { "mmap",           "",         "mmap",       "mmap",       "mmap" },
        { "via",            "vía",         "via",        "通过",       "عبر" },
        { "excl",           "",         "excl",       "独占",       "حصري" },
        { "rafaga, el minimo", "ráfaga, el mínimo",      "burst, the minimum", "突发，最小值", "الدفعة، الحد الأدنى" },
        { "rafaga %1",      "ráfaga %1",         "burst %1",   "突发 %1",    "دفعة %1" },
        { "rapida",         "rápida",         "fast",       "快",         "سريع" },
        { "aceptable",      "",         "acceptable", "可接受",  "مقبول" },
        { "LENTA",          "",         "SLOW",       "慢",         "بطيء" },
        { "de esos, %1 ms son el bufer", "de esos, %1 ms son el búfer", "of that, %1 ms is the buffer",
                                        "其中 %1 毫秒是缓冲",
                                        "منها %1 ms للمخزن" },
        { "baja el bufer",  "baja el búfer",         "lower the buffer", "把缓冲调小", "قلّل المخزن" },
        { "el resto es el mezclador de Android, sin MMAP en este movil", "el resto es el mezclador de Android, sin MMAP en este móvil",
          "the rest is Android's mixer, no MMAP on this phone",
          "其余是 Android 的混音器，这台手机没有 MMAP",
          "الباقي هو مازج أندرويد، بلا MMAP في هذا الهاتف" },
        { "el resto es el telefono, no lo pone nadie mas bajo", "el resto es el teléfono, no lo pone nadie más bajo",
          "the rest is the phone, and nobody gets it lower",
          "其余是手机本身，谁也降不下来",
          "الباقي من الهاتف نفسه، ولا أحد يخفضه أكثر" },
        { "no soportado",   "",         "not supported", "不支持", "غير مدعوم" },
        { "disponible",     "",         "available",  "可用",       "متاح" },
        { "forzado",        "",         "forced",     "强制",       "مفروض" },
        { "desconocido",    "",         "unknown",    "未知",       "غير معروف" },
        { "sin respuesta",  "",         "no answer",  "无响应",  "بلا جواب" },
        { "compartida %1 - ni en %2", "compartida %1 · ni en %2", "shared %1 · not even at %2",
                                        "共享 %1 — 即使 %2 也不行",
                                        "مشترك %1 — ولا حتى %2" },
        { "MEZCLADOR",      "",         "MIXER",      "混音器",  "المازج" },
        { "compartida",     "",         "shared",     "共享",       "مشترك" },
        { "no abrio",       "no abrió",         "did not open", "没有打开", "لم يُفتح" },
        { "no arranco",     "no arrancó",         "did not start", "没有启动", "لم يبدأ" },
        { "libre",          "",         "any",        "任意",       "أي" },
        { "intentos",       "",         "attempts",   "尝试",       "المحاولات" },
        { "MMAP",           "",         "MMAP",       "MMAP",       "MMAP" },
        { "EXCLUSIVA",      "",         "EXCLUSIVE",  "独占",       "حصري" },
        { "escuchando...",  "",         "listening...", "正在监听…", "جارٍ الإنصات…" },
        { "%1 ms ida y vuelta", "",     "%1 ms round trip", "%1 毫秒往返", "ذهابًا وإيابًا: %1 ms" },
        { "con micro abierto: salida %1 + entrada %2 ms%3", "",
          "with the mic open: output %1 + input %2 ms%3",
          "麦克风开启时：输出 %1 + 输入 %2 毫秒%3",
          "والميكروفون مفتوح: خرج %1 + دخل %2 ms%3" },
        { "(por resta)",    "",         "(by subtraction)", "（相减得出）", "(بالطرح)" },
        { "Tocando solo sales %1 ms", "Latencia al tocar: %1 ms", "Play latency: %1 ms",
                                        "演奏延迟：%1 毫秒",
                                        "كمون العزف: %1 ms" },
        { "midiendo...",    "",         "measuring...", "正在测量…", "جارٍ القياس…" },
        { "MEDIR emite un click y lo escucha con el micro", "MEDIR emite un clic y lo escucha con el micro",
          "MEASURE plays a click and listens for it with the mic",
          "测量会发出一个声音并用麦克风听回来",
          "القياس يطلق نقرة ويلتقطها بالميكروفون" },
        { "no oi el click - sube el volumen y no tapes el micro", "no oí el clic · sube el volumen y no tapes el micro",
          "I did not hear the click · turn the volume up and do not cover the mic",
          "没听到声音 — 请调高音量并不要挡住麦克风",
          "لم أسمع النقرة — ارفع الصوت ولا تغطّ الميكروفون" },
    };

    juce::HashMap<juce::String, juce::String>& table()
    {
        static juce::HashMap<juce::String, juce::String> t;
        return t;
    }

    juce::CriticalSection& candado() { static juce::CriticalSection c; return c; }   // lang#hilo: el cargador traduce en su hilo

    Lang::Id currentId = Lang::es;

    juce::File preferenceFile()
    {
        return ProjectStore::home().getChildFile ("idioma.txt");
    }
}

Lang::Id Lang::current() noexcept { return currentId; }

const char* Lang::code (Id id)
{
    switch (id)
    {
        case en: return "en";
        case zh: return "zh";
        case ar: return "ar";
        case es:
        case numLanguages:
        default: return "es";
    }
}

const char* Lang::nativeName (Id id)
{
    switch (id)
    {
        case en: return "ENGLISH";
        case zh: return "中文";
        case ar: return "العربية";
        case es:
        case numLanguages:
        default: return "ESPAÑOL";
    }
}

void Lang::set (Id newLanguage)
{
    currentId = (newLanguage >= 0 && newLanguage < numLanguages) ? newLanguage : es;

    const juce::ScopedLock sl (candado());
    auto& t = table();
    t.clear();

    for (const auto& row : kTable)
    {
        const char* value = nullptr;

        switch (currentId)
        {
            case es: value = row.es; break;
            case en: value = row.en; break;
            case zh: value = row.zh; break;
            case ar: value = row.ar; break;
            case numLanguages:
            default: break;
        }

        //  An empty cell means the key is already right in this language, and
        //  storing it would only cost a lookup that returns what we had.
        if (value != nullptr && *value != 0)
            t.set (juce::String::fromUTF8 (row.key), juce::String::fromUTF8 (value));
    }
}

Lang::Id Lang::detect()
{
    const auto sys = juce::SystemStats::getUserLanguage().toLowerCase();

    if (sys.startsWith ("en")) return en;
    if (sys.startsWith ("zh")) return zh;
    if (sys.startsWith ("ar")) return ar;

    return es;
}

void Lang::loadPreference()
{
    const auto f = preferenceFile();
    const auto saved = f.existsAsFile() ? f.loadFileAsString().trim() : juce::String();

    for (int i = 0; i < numLanguages; ++i)
        if (saved == code ((Id) i))
        {
            set ((Id) i);
            return;
        }

    set (detect());
}

void Lang::savePreference()
{
    //  Por la puerta con red -temporal, validador, renombrado- como el resto de
    //  las preferencias: un proceso muerto a mitad dejaba aqui un codigo de
    //  idioma truncado y la app abria en el de por defecto sin decir nada.
    ProjectStore::escribeTexto (preferenceFile(), code (currentId));
}

// ============================================================================
//  Lookup. The bar-separated context exists so two different things can be
//  called REV; when there is no translation it is cut off, because the reader
//  wants the word and not the note we left ourselves.
// ============================================================================
juce::String Lang::ltr (const juce::String& latinRun)
{
    if (! isRightToLeft (current()))
        return latinRun;

    static const auto open  = juce::String::fromUTF8 ("\xe2\x81\xa6");   // U+2066 LRI
    static const auto close = juce::String::fromUTF8 ("\xe2\x81\xa9");   // U+2069 PDI
    return open + latinRun + close;
}

juce::String T (const juce::String& key)
{
    const juce::ScopedLock sl (candado());
    const auto& t = table();

    if (t.contains (key))
        return t[key];

    return key.upToFirstOccurrenceOf ("|", false, false);
}

juce::String T (const juce::String& key, const juce::String& a1)
{
    return T (key).replace ("%1", a1);
}

juce::String T (const juce::String& key, const juce::String& a1, const juce::String& a2)
{
    return T (key).replace ("%1", a1).replace ("%2", a2);
}

juce::String T (const juce::String& key, const juce::String& a1,
                const juce::String& a2, const juce::String& a3)
{
    return T (key).replace ("%1", a1).replace ("%2", a2).replace ("%3", a3);
}
