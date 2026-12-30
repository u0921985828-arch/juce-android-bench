# Sampler nativo para Android (JUCE / C++)

Código de trabajo. No es una plantilla ni un ejemplo: se publica para que los
runners de CI puedan compilarlo, y no lleva licencia — todos los derechos
reservados.

Un sampler de 64 pads en cuatro bancos escrito en C++ sobre JUCE 8, con motor propio y camino de
audio de baja latencia por Oboe/AAudio. Nació como prueba de latencia contra un
prototipo en WebView y hoy es la aplicación entera: pads, secuenciador,
mezclador, efectos, proyectos y exportación.

**La referencia completa de la máquina está en [`ZATI.md`](ZATI.md)**: qué es,
la cara y las veintiuna fichas control por control, los gestos, el motor, los 384
instrumentos, la fábrica, los formatos de fichero, el aparato, la compilación y
el banco. Este fichero es la portada; ése es el manual de la máquina.

El repositorio se compila de dos formas y las dos importan:

- **Escritorio (CMake):** para desarrollar y verificar DSP y lógica sin teléfono.
- **Android (Projucer → Gradle):** el objetivo real. JUCE no soporta Android
  desde su API de CMake, así que el APK sale de `Zati.jucer` por el workflow
  `.github/workflows/build-apk.yml`.

## Qué hace

- **64 pads en cuatro bancos de 16** con color propio (zati), velocidad por
  posición del dedo y una reserva común de voces —su tamaño lo decide el
  teléfono, ver `DeviceTier`— con robo por antigüedad. La rejilla muestra un
  banco y el resto sigue sonando.
- **192 sonidos de fábrica**: los 64 con los que abre y ocho kits por estilos
  —trap, house, techno, lofi, boom bap, drum and bass, dembow y mundo— con el
  mismo papel en el mismo pad y todo en la misma nota.
- **384 instrumentos** en veinticuatro familias, multizona: lo que es de madera,
  metal o viento sale de grabaciones CC0 y lo que es de oscilador se sintetiza.
- **Motor**: acumulador de fase fraccionario + interpolación Hermite de 4
  puntos, dos modos de tono — CINTA (varispeed) y TONO (mantiene la duración
  con granos solapados) —, recorte, bucle, reverso, choke, paneo y envolvente.
- **Secuenciador** de 8 bancos, longitud variable de 16 a 64 pasos, cadena de
  bancos, nota por paso y una línea de tiempo de canción.
- **Veintiún efectos** y **seis ranuras** en la cara para ponerlos: FLT (un
  barrido bidireccional, paso bajo a un lado y paso alto al otro, con el centro
  neutro), HPF, DRV, DLY, BIT, REV, un EQ de cinco bandas con su propia cara y
  analizador, la familia de dinámica —CMP, GTE, DSS y LIM—, la de modulación
  —CHO, FLA, PHA y TRM, cuatro clientes de un mismo oscilador— y la de carácter
  —RNG, PIT, WID, EXC, TRN y FRZ—. Una ranura vacía dice «+» y abre el menú. El plato de la cara enseña lo que hay dentro del
  efecto que tengas abierto, con sus números de ahora — dibujado con la misma
  fórmula que suena, medido contra ella, y con la señal que está pasando por ese
  bus detrás. Y los efectos no son de la máquina ni de un pad sino de un
  **canal**: hay dieciséis en la mesa, cada pad elige el suyo en sus ajustes, y
  cambiar de pad cambia la fila de efectos de la cara. En el RACK cada canal
  decide cuánto de él **pasa por** cada uno, lo cambia, lo vacía y lo **apaga**,
  y la fila **dibuja** de qué familia es: dieciocho de los veintitrés son
  **insertos** —la señal atraviesa la caja, y sustituyen el sonido seco— y cinco
  **suman** encima —la señal sigue de largo y una rama baja a la caja—: DLY, REV
  y los tres de modulación que sólo existen como suma, porque el peine de un
  flanger y las muescas de un phaser SON la suma de la copia con la seca.
- **Panel XY** para tocarlos: dos parámetros a la vez, momentáneo o fijo, en la
  mitad de arriba de la cara — los pads siguen debajo y se pueden disparar
  mientras barres.
- **Cuatro carcasas** (PAPEL, GRAFITO, ACERO, LACA) y **cuatro idiomas**
  (español, inglés, chino, árabe, con la interfaz espejada en árabe). Y
  **MOVIMIENTO**, que apaga lo que se mueve solo sin parar lo que mueve el
  transporte: para quien tiene sensibilidad vestibular, «no hay forma de
  apagarlo» es «no hay forma de usarlo».
- **SOLO desde la cara**, hermano de REC: tocar arma el modo, y entonces tocar
  un pad lo aísla en vez de dispararlo — con la rejilla diciendo cuáles suenan,
  que es donde está el dedo. Los siete modos armados de la app se ven ahora
  **donde se actúa** y no sólo donde se armaron.
- **Grabación por micro** a un pad y grabación de la interpretación al patrón,
  con compensación de la latencia de salida, **cuenta atrás** y **monitor
  directo** — te oyes por los cascos mientras grabas, con la guarda que
  pregunta al aparato por dónde sale el sonido: sin cascos el monitor no suena,
  porque el micro saliendo por el altavoz es un acople y además imprime la
  producción dentro de la toma.
- **Proyectos** autocontenidos (audio incluido) y **sesión recuperable**: lo que
  estabas haciendo vuelve al abrir aunque el sistema matara el proceso.
- **Exportación** a WAV o a OGG —veinte veces más pequeño y sin patentes—,
  máster o pistas, a la carpeta que elijas. Y **en vivo**: la canción suena y
  lo que suena se escribe, con la misma cuenta atrás — que es lo que separa
  «rebotar» de «tocar el rebote».

## Disciplina de hilos (el núcleo)

| Hilo | Hace | Nunca hace |
| --- | --- | --- |
| **Mensajes** | interfaz, decodificación, **todas las liberaciones de memoria** | DSP |
| **Audio** (`getNextAudioBlock`) | renderizar | reservar, bloquear, E/S, `std::string`, **liberar** |
| **Fondo** | decodificar samples, escribir la sesión, exportar | tocar la interfaz directamente |

- **Disparos**: `CommandFifo`, un productor (mensajes) y un consumidor (audio).
- **Samples**: intercambio atómico de puntero. El hilo de audio sólo *lee* y sólo
  *incrementa* referencias — nunca decrementa, así que no puede provocar un
  `delete`. Los búferes retirados los borra un temporizador del hilo de mensajes
  (`AudioEngine::collectRetiredSamples`).

## Compilar en escritorio

Requisitos: CMake ≥ 3.22, compilador C++17 y, en Linux, las cabeceras de audio y
GUI que pide JUCE:

```sh
sudo apt install libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev \
     libxinerama-dev libxrandr-dev libxcursor-dev libfreetype6-dev \
     libcurl4-openssl-dev libwebkit2gtk-4.1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/Zati_artefacts/Release/Zati
```

La primera configuración clona JUCE 8.0.15 (versión fijada).

> El escritorio sólo valida DSP y fontanería. La latencia que cuenta es la del
> teléfono: en un móvil sin MMAP el mezclador del sistema pone un suelo de unos
> 40 ms que ninguna aplicación puede bajar. El panel SET lo dice con todas las
> letras — `via: compartida MEZCLADOR` significa que el camino rápido no existe
> en ese aparato.

### La latencia se mide desde la propia app

No hace falta cable ni OboeTester: **AJUSTES → AUDIO → MEDIR** emite un clic,
lo graba por el micrófono a través de la misma llamada de audio y dice los
milisegundos de ida y vuelta, con el color diciendo si son buenos (≤30),
regulares (≤60) o malos. Es una medida y no una estimación — lo que el
dispositivo *declara* es otra cosa, y la ficha enseña las dos.

Aquí va el número cuando esté tomado, y va con las cuatro cosas sin las que no
significa nada:

| teléfono | Android | vía | bloque | ida y vuelta |
|---|---|---|---|---|
| *(pendiente: una toma con MEDIR en el teléfono de referencia)* | | | | |

## Compilar el APK

El workflow es manual (`workflow_dispatch`). Construye el Projucer, genera el
proyecto Gradle desde `Zati.jucer`, compila debug y release y los cuelga de la
etiqueta `apk-latest`. Firma con la clave de subida si están configurados los
secretos, y con la de debug si no.

## Antes de publicar

Dos documentos, y ninguno es opcional:

- **`THIRD-PARTY.md`** — qué lleva dentro y con qué licencia. La decisión de
  JUCE (GPLv3 o licencia comercial) se toma **antes** del primer release.
- **`PRIVACY.md`** — la política de privacidad, lista para publicar y enlazar
  desde la ficha.

## Identidad visual — mantenerse lejos del trade dress

El motor es propiedad intelectual original y no es el problema; la presentación
sí lo sería si imitara un aparato existente. Las reglas que sigue el proyecto:

- **Estética propia.** Una rejilla de 4×4 pads es un estándar funcional de la
  industria y se puede usar; copiar los colores, la tipografía, las texturas o
  la disposición exacta de un aparato concreto, no.
- **Nombres de efecto genéricos**, que describen el DSP en lugar de tomar
  prestada la etiqueta de una marca.
- **Sin "404" ni terminología de terceros** en cadenas visibles, en el
  identificador de paquete (`com.artifacts.zati`) ni en la ficha de la tienda.
  **Medido** en cada corrida del banco: `Tests/marcas.py` lee las reglas 1 y 2
  de `Tests/marcas.md` —del propio documento, para que no sean dos listas—
  y las contrasta contra `Source/`, contra `Zati.jucer` y contra los nombres
  que `fxDefs` tiene de verdad. Era una afirmación que no comprobaba nadie, y
  era falsa: había trece nombres de pad acabados en `808`.

(Esto no es asesoramiento legal. Antes de publicar, que lo mire alguien que sepa.)
