#!/usr/bin/env bash
#  INSTALA PAQUETES CON RELOJ. El espejo de Ubuntu que usa GitHub se arrastra a ratos: 35 minutos para lo que tarda uno, y
#  el trabajo muere por tiempo con pinta de prueba que falla. Aqui la BAJADA tiene limite; si no llega, se quita ese espejo
#  y se sigue por el de Ubuntu -lo ya bajado se aprovecha-. Instalar va sin limite: cortarlo a medias rompe dpkg.
set -u
ESPEJOS=${ESPEJOS:-/etc/apt/apt-mirrors.txt}
OPC=(-y -qq --no-install-recommends -o Acquire::Retries=2 -o Acquire::http::Timeout=20 -o Acquire::https::Timeout=20)
for vez in 1 2 3; do
    sudo timeout "${LIMITE_LISTA:-90}" apt-get update -qq \
        && sudo timeout "${LIMITE_BAJADA:-240}" apt-get install "${OPC[@]}" --download-only "$@" && break
    echo "::warning::los paquetes no han llegado a tiempo (vez $vez)"
    if [ -f "$ESPEJOS" ] && grep -qv azure "$ESPEJOS"; then sudo sed -i '/azure/d' "$ESPEJOS"; fi
done
sudo apt-get install "${OPC[@]}" "$@"
