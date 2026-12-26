# Política de privacidad — ZATI

**Responsable:** ARTiFACTS
**Aplicación:** ZATI (`com.artifacts.zati`)
**Última actualización:** 26 de diciembre de 2026

## Resumen

ZATI no recoge, no envía y no comparte ningún dato personal. La app no tiene
servidores, no tiene cuentas y **no pide permiso de internet** — el paquete se
declara sin `android.permission.INTERNET`, así que técnicamente no puede
enviar nada a ninguna parte aunque quisiera. Un archivo sólo sale del teléfono
si lo compartes tú, con el botón COMPARTIR y a la app que tú elijas.

## Qué permisos pide y para qué

| Permiso | Para qué |
|---|---|
| `RECORD_AUDIO` (micrófono) | Grabar sonido en un pad cuando pulsas GRABAR MIC. Nada más. |
| `READ_MEDIA_AUDIO` (o `READ_EXTERNAL_STORAGE` en Android 12 y anteriores) | Ver y abrir tus propios archivos de audio para cargarlos en los pads. |
| `WRITE_EXTERNAL_STORAGE` (sólo tiene efecto en Android 9 y anteriores) | Guardar proyectos y exportaciones en tu carpeta de música. |

Si niegas un permiso la app sigue funcionando sin esa parte. Un teclado MIDI por
cable no pide permiso, y ZATI no usa Bluetooth, ubicación, contactos ni cámara.

El micrófono sólo se abre mientras estás grabando, y se cierra al parar, al
salir de la app o si el sistema le cede el audio a otra aplicación. Lo grabado
se guarda en tu teléfono y en ningún otro sitio.

## Dónde queda lo que haces

Todo — samples, proyectos, grabaciones, exportaciones y la sesión que la app
recupera al arrancar — se guarda en el almacenamiento del propio dispositivo,
bajo una carpeta `ZATI/` en tu carpeta de música (o en el área privada de la
app si el sistema no da acceso a la compartida). Nada de eso sale del
teléfono por su cuenta.

- Lo que está en `Música/ZATI/` **sigue ahí si desinstalas la app**: es tu
  trabajo. Bórralo cuando quieras con cualquier gestor de archivos.
- Lo que está en el área privada —la sesión en curso, los ajustes y un registro
  de arranques que sirve para diagnosticar un fallo— se borra al desinstalar.
  Ese registro no contiene audio ni datos personales y no se envía a nadie; el
  del arranque anterior se deja también en `ZATI/` por si quieres mandárnoslo tú.

## Datos de terceros

ZATI no incluye SDK de publicidad, ni analítica, ni informes de fallos, ni
redes sociales. No hay identificadores publicitarios ni seguimiento.

## Menores

La app no está dirigida a menores de 13 años en particular, y como no recoge
datos, tampoco recoge datos de menores.

## Cambios

Si alguna versión futura llegara a recoger algún dato, esta política se
actualizaría **antes** de publicarla y el cambio se indicaría en la ficha de
Google Play.

## Contacto

Para cualquier duda sobre privacidad: eddierealting@gmail.com
