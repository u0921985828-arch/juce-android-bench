#  LA CASA DE UNA CORRIDA, Y QUE SE VAYA CON ELLA (codigo#15).
#
#  Catorce pruebas hacian `mkdtemp` y no borraban nada: 486 carpetas y 13 GB en
#  /tmp en una tarde. Una sola funcion que la hace y la borra al salir.
#  Con ZATI_KEEP=1 se queda, para mirar dentro.
import atexit, os, shutil, tempfile


def casaTmp (prefijo):
    casa = tempfile.mkdtemp (prefix=prefijo)
    if not os.environ.get ("ZATI_KEEP"):
        atexit.register (shutil.rmtree, casa, ignore_errors=True)
    return casa
