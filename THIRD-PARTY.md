# Terceros — qué lleva ZATI dentro y con qué permiso

Todo lo que se distribuye dentro del APK y no es código de ARTiFACTS. Los
textos completos de licencia están en `LICENSES/`, y esos textos **tienen que
viajar con la app**: la tipografía es OFL, y la OFL obliga a incluir su
licencia allí donde se redistribuya el tipo.

| Qué | Versión | Licencia | Dónde está |
|---|---|---|---|
| JUCE | 8.0.15 | GPLv3 **o** licencia comercial de JUCE — ver abajo | se compila dentro del binario |
| Oboe (dentro de JUCE) | 1.10.0 | Apache 2.0 | `LICENSES/Oboe-Apache-2.0.txt` |
| 192 sonidos de fábrica | — | CC0 1.0 y síntesis propia | `LICENSES/CC0-1.0.txt`, y uno a uno en `Tools/fabrica/PROCEDENCIA.md` |
| 70 tonos de los instrumentos | — | CC0 1.0 y síntesis propia | `LICENSES/CC0-1.0.txt`, y uno a uno en `Tools/instrumentos/PROCEDENCIA.md` |
| Oswald (Bold, Medium), con cifras del mismo ancho y dos flechas añadidas por `Tools/letra.py` | Google Fonts | SIL OFL 1.1 | `LICENSES/Oswald-OFL.txt` |

## Audio de fábrica — grabaciones CC0 y síntesis propia

Los 192 sonidos de fábrica van dentro del APK, en `Source/kit/`, como Ogg Vorbis:
**4 822 599 bytes**. Y los 70 tonos de los instrumentos, en `Source/inst/`:
**15 695 369 bytes**. Salen de dos sitios y de ninguno más:

- **grabaciones en dominio público (CC0 1.0)**: la batería, el bajo, las
  guitarras, las cuerdas, los metales, el piano y los efectos. La CC0 no pide
  nada, ni siquiera citar; aun así cada fichero está nombrado con su autor y el
  sitio de donde se bajó en **`Tools/fabrica/PROCEDENCIA.md`** y en
  **`Tools/instrumentos/PROCEDENCIA.md`**, sonido a sonido;
- **síntesis propia**: casi todo el banco B, los colchones, los bajos de
  oscilador, el piano eléctrico, buena parte de TECHNO, quince de los setenta
  tonos —acordeón, sitar, clave, voces— y la sala que llevan todos.

El texto de la licencia está en `LICENSES/CC0-1.0.txt`. Las recetas que los
mezclan y acaban están en `Tools/fabrica/` y `Tools/instrumentos/`, y el `procede.py` de cada una escribe la tabla de
procedencia **mirando qué fichero abre cada receta**: no se rellena a mano, así
que no puede decir una cosa y sonar otra.

**Qué no entra, aunque sea libre**: nada con licencia que pida citar al autor
(CC-BY), compartir igual (CC-BY-SA) o acompañar un texto (MIT). Se probó un banco
MIT y se descartó: la regla 5 de `Tests/marcas.md` dice original o CC0. Y un
sonido suelto sin ficha propia en su colección se cambió por otro que sí la tiene.

**Dos veces fue de otra manera, y conviene que conste.** Primero la app llevó 31
grabaciones de máquinas reales —916 250 bytes— **sin una sola línea de licencia
por escrito**, mientras este apartado afirmaba que «la app sale vacía»: se
quitaron. Después los 64 se sintetizaban enteros al arrancar, que no debía nada a
nadie y **sonaba a juguete**: una batería, un contrabajo o una sección de cuerdas
no se imitan con osciladores. Lo que hay ahora cumple la condición que faltó la
primera vez: cada sonido, con su licencia escrita antes de entrar.

## Lo de JUCE es una decisión, no un trámite

Ahora mismo el proyecto compila en el modo GPL/prueba de JUCE
(`JUCE_DISPLAY_SPLASH_SCREEN=1`, `JUCE_REPORT_APP_USAGE=1` en `CMakeLists.txt`).
En ese modo JUCE se usa bajo **GPLv3**, y la GPLv3 es vírica: publicar la app
así obliga a publicar también el código fuente completo de ZATI bajo GPLv3 y a
ofrecérselo a cualquiera que tenga el APK. Se puede subir a Google Play — no lo
prohíbe — pero hay que asumir que el proyecto queda abierto.

La alternativa es adquirir una licencia de JUCE que permita distribuir en
binario sin abrir el código. Cuál corresponde y qué cuesta depende de la
facturación y de las condiciones vigentes de JUCE: **hay que mirarlo en
juce.com antes de publicar**, no darlo por sabido. Este archivo no fija esas
condiciones porque cambian.

Sea cual sea el camino, es una decisión que se toma **antes** del primer
release público, no después: cambiarla luego significa retirar la app.

**Y con ella va un fichero `LICENSE` que hoy no existe.** En la raíz no hay
ninguno: si se publica en modo GPLv3, la obligación de licenciar ZATI bajo
GPLv3 no está materializada en ninguna parte, y si se compra la licencia
comercial hace falta el aviso de copyright propio. `LICENSES/` sólo lleva los
textos de los terceros que viajan dentro.
