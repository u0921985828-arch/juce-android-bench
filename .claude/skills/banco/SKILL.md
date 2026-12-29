---
name: banco
description: Correr el banco de pruebas de ZATI y juzgar lo que sale. Usar SIEMPRE antes de dar por terminado cualquier cambio en la app - interfaz, motor, idiomas, carcasas, fabrica o proyecto por defecto - y antes de compilar una APK. Tambien cuando haya que escribir una prueba nueva, porque aqui esta la regla de como se valida una prueba antes de creerla.
---

# El banco de ZATI

Nada se entrega sin medirlo. Este proyecto tiene banco propio y existe porque
cada fallo serio que ha aparecido lo encontro una medida y no una captura de
pantalla. La cabecera de cada prueba cuenta QUE encontro; esto es como se
corren y como se juzgan.

## Antes de nada

Sin pantalla virtual, JUCE se cae en `Component::centreWithSize` y parece un
fallo del codigo. Comprobar SIEMPRE primero:

```
DISPLAY=:99 xdpyinfo >/dev/null 2>&1 || nohup Xvfb :99 -screen 0 1920x1080x24 >/dev/null 2>&1 </dev/null &
cmake -B build -DZATI_BENCH=ON && cmake --build build -j"$(nproc)"
```

Y no recompilar mientras el banco corre: los procesos hijos se quedan sin
binario a medias y sale un `PermissionError` que no tiene nada que ver con el
codigo.

## Que se corre segun lo que se toco

| Se toco | Se corre |
|---|---|
| cualquier cosa de interfaz | `Tests/expo.py` (todas las pantallas por ficha e idioma; el total lo imprime ella) |
| el PRESUPUESTO de una ficha -cuantas filas se piden- | `expo.py` en los CUATRO idiomas: la regla `CELDA` solo lo caza en el idioma cuyos rotulos parten la fila |
| textos, rotulos, `T()` | `Tests/lang.py` **y** `expo.py` |
| colores, tokens, pieles | `Tests/skins.py` |
| tamano de letra, tinta sobre tapa, contraste en la foto | `Tests/legible.py` |
| motor, voces, efectos, envios | `build/StressTest_artefacts/Release/StressTest` |
| el GENERADOR de instrumentos: zonas, capas, octavas, costura, memoria | `Tests/instr.py` (mide muestras rendidas; **no** hay motor dentro, a proposito) |
| COMO SE TOCA un instrumento: suelta, sosten, caida, SENS, ESCALA, pedal CC 64, NoteOff por tecla, barrido de fuerza | `StressTest`, bloque «la suelta es la del preset» — pasa por `AudioEngine` y `Voice`, asi que no cabe en `instr.py` |
| los fundidos de un recorte: lo que el mando enseña contra lo que se aplica | `StressTest`, reglas «fundido del recorte (5 ms)» y «el fundido aplica lo que enseña» |
| guardar/abrir/sesion | `Tests/session.py` |
| arreglo, cancion, patrones, el `offset` de un bloque y el largo de una nota entre rejillas | `Tests/arr.py` (reglas `medio patron suena` y `rejilla largo`) |
| exportacion, carpetas, permisos | `Tests/export.py` |
| sonidos de fabrica | `Tests/kits.py` |
| defectos del proyecto nuevo | `Tests/nuevo.py` |
| guardar o cargar un kit | `Tests/kit.py` |
| piano roll, notas, compas, EUCLIDES | `Tests/piano.py` |
| clips de audio en la cancion, el gesto | `Tests/clips.py` |
| las seis ranuras de la fila de efectos | `Tests/ranuras.py` |
| los dieciseis canales de la mesa, el canal de un pad | `Tests/canales.py` |
| los parametros de un paso, la tira del paso, la fuerza del tapeo | `Tests/pasos.py` (0 celdas ajenas en 8 x 192 x 64) |
| el visor del plato y la familia de un efecto | `Tests/rack.py` |
| la cuenta atras y el metronomo | `Tests/cuenta.py` |
| el EQ de cinco bandas y su curva | `Tests/eq.py` |
| la familia de dinamica: CMP, GTE, DSS, LIM | `Tests/dinamica.py` |
| la automatizacion de los efectos | `Tests/auto.py` |
| instrumentos, packs, licencias | `Tests/dlc.py` |
| el tour de bienvenida | `Tests/tour.py` |
| el arranque, la portada, los margenes del sistema, la caja negra | `Tests/arranque.py` |
| iconos, la marca, la textura del chasis | `Tests/iconos.py` |
| una APK | `Tests/apk.py <fichero>` |
| el brillo del chasis, el fondo horneado | `Tests/acabado.py` |
| un lienzo propio -rejilla, piano, cancion, XY, curva, teclado- y lo que dice al lector de pantalla | `Tests/accesible.py` |
| donde vive la biblioteca y que sobreviva a desinstalar | `Tests/biblioteca.py` |
| cuantas cosas pide una pantalla a la vez a quien la mira | `Tests/carga.py` |
| el reparto del banco en CI, una prueba nueva | `Tests/cobertura.py` |
| los rotulos grabados de la cara y sus rayados | `Tests/costuras.py` |
| el tamano de lo que mas se toca: pestanas, transporte, M/S/ST | `Tests/dedo.py` |
| el patron de fabrica del primer arranque | `Tests/demo.py` |
| cualquier cosa que pise un pad: que apile deshacer | `Tests/deshacer.py` |
| proyectos, atras, segundo plano, deshacer entre proyectos: los hallazgos de la feria | `Tests/feria.py` |
| la ficha de instrumento al abrirse | `Tests/ficha.py` |
| la clave con la que se firma | `Tests/firma.py` |
| las flechas y las paginas del plato | `Tests/flechas.py` |
| un fichero de `Source/` nuevo: las dos listas, CMake y Projucer | `Tests/fuentes.py` |
| guardar: atomicidad, disco lleno, cierre a medias | `Tests/guardado.py` |
| como se ve la tarjeta de la guia | `Tests/guia.py` |
| leer un project.xml que no es de fiar | `Tests/hostil.py` |
| el informe del plano (no da veredicto) | `Tests/informe.py` |
| la tinta de una ficha contra el filo de su caja | `Tests/limites.py` |
| importar y exportar MIDI, la entrada y la salida | `Tests/midi.py` |
| SOLO, CICLO y los demas modos armados | `Tests/modos.py` |
| los lectores de audio: ficheros hostiles | `Tests/muestras.py` |
| 16 NIVELES | `Tests/niveles.py` |
| los paneles que agrupan mandos | `Tests/paneles.py` |
| el plano dibujado de cada pantalla | `Tests/planos.py` |
| el plato de tres mandos | `Tests/plato.py` |
| los presets de los efectos | `Tests/presets.py` |
| cuantos toques cuesta llegar a cada ficha | `Tests/profundidad.py` |
| NUEVO, ABRIR, BORRAR, SOBRESCRIBIR | `Tests/proyecto.py` |
| pulsacion larga, animaciones, letra grande, gestos del sistema | `Tests/sistema.py` |
| las acciones y paquetes que se trae el CI | `Tests/suministro.py` |
| AL TEMPO | `Tests/tempo.py` |
| REC: donde cae una toma | `Tests/tomas.py` |
| cerrar una tanda, antes de la APK | `Tests/entrega.py` (donde acabo el empujon) |
| repintados, coste de la cara | `Tests/cpu.py` **sola** (ver abajo) |
| la tasa de refresco, cualquier constante de tiempo visual | `Tests/fps.py` |
| que la cadencia no aletee: el salto de vblanks, el techo de dibujo | `Tests/fluidez.py` |
| el buffer de audio: cuando sube, cuando baja y que aprende | `Tests/buffer.py` |
| la sonda del carril rapido: que `usage` se le pasa a JUCE, si se fuerza 16b, y cuantos bytes mide un cuadro en cada formato de AAudio | `Tests/audio.py` |
| **cualquier cosa que corra en el hilo de mensajes**: la fabrica, guardar, maquetar, abrir un proyecto, o un troceo nuevo | `Tests/atasco.py` (presupuesto de 250 ms por tramo, y la caja negra apuntando el atasco) |
| **una tapa o un mando nuevos, en cualquier ficha** | el mismo `Tests/atasco.py`, regla 4: `ZATI_TAPAS` abre las 39 fichas y aprieta las 2442 con el reloj al lado. Diez minutos. Para perseguir una cifra, `ZATI_TAPAS=inst,rack` mide solo esas |
| las dos bandas de seleccion: los nueve campos del paso, el offset del bloque y el recorte de un clip | `Tests/sel.py` |
| titulos y rotulos pintados, los gestos escondidos | `Tests/plano.py` |
| la ANATOMIA de una ficha: marco, cabecera, pie | `Tests/maqueta.py` **y** `expo.py` (regla `ANATOMIA`) |
| los minimos de un pop-up: titulo, cruz, dedo, PLAY | `Tests/desglose.py` |
| una pantalla PROPUESTA, antes de escribirla | `Tests/maquetas.py --contraste` |
| nombres visibles, comentarios, cualquier texto de `Source/` | `Tests/marcas.py` |
| la ficha de Play | `Tests/store.py` |
| **lo que se instala**: permisos, ciclo de vida, atras, girar, sonido de Android, o la APK antes de mandarla | `Tests/telefono.py`, que corre en `telefono.yml` sobre la ultima APK publicada: tres Android de emulador, abre, toca cada ficha, gira, va y vuelve, y 4000 toques al azar |
| afinar una receta de la fabrica | `Tests/analiza.py` |
| combinaciones que nadie escribiria | `build/Soak_artefacts/Release/Soak` |
| coste por etapa del motor | `build/Cpu_artefacts/Release/Cpu` |

Ante la duda, todo. El banco entero son unos quince minutos y una APK mal son
doce de CI mas el tiempo de la persona que se la instala.

**Y `cpu.py` mide dos veces: quieta y SONANDO.** En un escritorio no hay
tarjeta de sonido, asi que el motor no renderiza, el osciloscopio ve silencio y
la pieza mas grande de la cara no se repinta nunca: `ZATI_SONANDO` bombea los
bloques que le tocan a cada tick y el camino entero corre de verdad. Y la
segunda pasada cuenta **pixeles y no llamadas**, que es lo unico que separa el
cabezal pidiendo su banda -correcto- de una ficha pidiendo la ventana.

**Y `cpu.py` HAY QUE CORRERLA, que es la otra mitad.** No esta en
`banco.yml` -mide por RELOJ, y en un runner compartido eso no es una medida- asi
que depende de que alguien se acuerde, que es exactamente lo que este banco
existe para no depender. Se pago: la ficha SEC llevaba varias tandas pintando
**18.5 fotogramas equivalentes** con la maquina sonando -contra un tope de 8.0, y
ninguna otra ficha pasaba de 0.5- porque `StepGrid::setSource` se caia al
`repaint()` entero cuando NADA habia cambiado y no habia cabezal que mover. De
18.5 a 3.8. **Se corre al cerrar cada tanda, antes de compilar la APK.**

**Y `cpu.py` se corre SOLA.** Es la unica prueba de esta casa que mide por
RELOJ, y con las 1456 corridas de `expo.py` compartiendo nucleos saco nueve
fichas «repintandose solas» —la cara a 19 fotogramas contra un tope de 3— con el
codigo intacto. Una medida de tiempo con la maquina ocupada no es una medida.

**Y `fluidez.py` mide lo que la MEDIA no puede ver.** «Cincuenta y tres cuadros
por segundo» y «va a tirones» son compatibles: una app que pinta 100, 50, 100,
50 da la misma media que una que pinta 75 siempre, y solo la primera se ve dar
saltos. Lo que cuenta son los CAMBIOS de cadencia y las columnas del histograma
de huecos. Y la condicion es una entrada y no una esperanza: en el escritorio la
cara sale a 0.3 ms de fotograma y la rama que decide la cadencia no se ejecuta
ni una vez, asi que `ZATI_LASTRE=ms` pone el cuadro a costar lo que cuesta en un
telefono -con temblor, que es lo que hace cambiar de opinion a un umbral sin
memoria- y `ZATI_VBLANK=hz` pone el panel. Con la ley vieja: **56 cambios en 10
segundos** y el histograma partido en dos.

**Y `buffer.py`, la ley de la latencia, que llevaba desde el primer dia sin
medir** porque depende de `getXRunCount` y en el escritorio no hay aparato que
lo cuente. `ZATI_XRUN="ms:cuantos,..."` inyecta los chasquidos por el MISMO
camino por el que llegan los de verdad -la ley corre una vez y no dos- y
`ZATI_XRUN_ESCALA` acelera el reloj, porque medir cuarenta y cinco segundos de
tramo limpio costaria cuarenta y cinco segundos de banco. Y la prueba borra
`buffer.txt` antes de cada corrida: la app RECUERDA el multiplicador, asi que sin
eso la segunda corrida empieza donde acabo la primera.

**Y todas devuelven codigo de salida.** `expo.py`, `session.py` y `apk.py` no lo
hacian: imprimian sus numeros y terminaban con cero pasara lo que pasara, o sea
que los juzgaba un ojo humano leyendo texto. `expo.py` no cuenta TOUCH -esa
escalera esta medida y escrita- y si todo lo demas.

## Como se juzga

- **Cero es cero.** `expo.py` tiene que salir con 0 solapes, 0 fuera de ventana,
  0 celdas por debajo del dedo minimo, 0 rotulos cortados, 0 sin traducir, 0
  encendidos de cero pixeles, 0 rotulos pintados debajo de un control y 0
  residuo al cambiar de pagina. Los apretones se
  quedaron ademas en CERO desde que el hueco del rotulo lo calcula una sola
  funcion -`ZatiLookAndFeel::reparteTapa`- y no dos con dos numeros distintos.
- **Un numero que empeora es un fallo aunque el resto pase.** Dos arreglos de
  maquetado se revirtieron por eso: cambiaban 73 apretones por 126 cortes.
  Cambiar un apreton por un corte no es un arreglo.
- **Se compara con la corrida anterior**, no solo con el umbral. Un banco que
  pasa con menos margen que ayer esta avisando.

## LA PRUEBA SE PRUEBA ANTES DE CREERLA

Una prueba que nunca se ha visto fallar no es una prueba: es una linea que
imprime OK. Antes de fiarse de una nueva, o de una que acaba de empezar a pasar,
**se rompe el codigo a proposito y se comprueba que sale FALLA**, con el numero
que se esperaba.

Se ha pagado cuatro veces por saltarse esto y se ha usado bien varias:

- El defecto de los envios: se volvio a poner el uno de antes y salio
  `envios max 1.000 suma 384.000` -64 x 6- y ademas "los dos caminos a un
  proyecto vacio no coinciden". Sin esa vuelta, un cero podria ser un getter roto.
- El master contra el aviso del sistema: con los dos escribiendo en el mismo
  numero sale `puesto 1.00` donde tiene que salir 0.50.
- La tabla de sonidos vieja saca cinco pares como FALLA.

Y su reverso, que es la regla hermana: **cuando una prueba falle, primero se
duda de la prueba**. Dieciseis senos en fase metian el saturador en accion
permanente; una muestra con envolvente hacia que "volvio el nivel?" dependiera
de cuando se preguntaba; una prueba de pan medio cero porque la muestra empieza
con medio segundo de silencio. Una medida que no se ha corregido antes de
creerla no es una medida.

## Al escribir una prueba nueva

- **Los umbrales y las respuestas van en la prueba, no en el codigo que se
  prueba.** Una prueba que lee la constante que juzga cambia de opinion a la vez
  que el fallo.
- **Y su reverso: lo que la app SABE lo dice la app.** Cuantas lineas tiene un
  pie, que lado mide un icono, cuantas columnas dibuja una rejilla, de que
  papel es un rotulo. Un banco que repite la constante del codigo no prueba el
  codigo — `Tests/icono.py` dio verde dos veces con la mascara del lanzador
  rota, y `Tests/maquetas.py` llevaba tandas dibujando una tarjeta noventa
  pixeles mas corta que la de la app por haber copiado el tope.
- **La ANATOMIA de una ficha vive en `Tests/maqueta.md`** y dice que PIEZA usa
  que TOKEN, nunca cuanto vale: el valor lo tiene `Metrics`. `maqueta.py` lo
  parsea y `expo.py` lo importa de ahi. Una lista, un dueño.
- **Los coeficientes se escriben desde la norma**, no se copian del C++, y la
  FFT del banco esta escrita ahi y no importada: el banco no puede depender de
  un paquete que puede no estar en la maquina que lo corre.
- **Dos numeros a la vez cuando uno solo se puede enganar.** Quitar ruido se
  juzga por cuanto baja el suelo Y cuanto sobrevive el tono: solo el primero lo
  saca un silenciador, solo el segundo lo saca no hacer nada.
- **Con HOME temporal** cuando lo que se mide es un arranque limpio, o la app
  restaura la sesion que hubiera y no pasa nunca por el camino de la primera vez.
- **La corrida de control no toca el parametro** en vez de ponerlo a su valor
  por defecto: una maquina recien encendida y una que alguien ha puesto a cero
  no son lo mismo aunque den el mismo numero.
- **Medir la forma, no el nivel**, cuando lo que se compara son timbres. Y en
  decibelios: un coseno sobre bandas normalizadas da siempre un numero altisimo
  y no separa "parecido" de "identico".

## Al terminar

Los numeros van en el mensaje de commit, en espanol y sin tildes, contando el
fallo antes que el arreglo. Y una APK al final de la tanda, no una por commit.
