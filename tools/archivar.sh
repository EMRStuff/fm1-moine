#!/bin/sh
# Guarda para siempre la imagen de una versión en versiones/ (en este ordenador; fuera de git). Nunca reemplaza una que ya
# esté. Se usa cada vez que se instala una versión en el FM-1; después, apuntarla en docs/VERSIONES.md.
#   tools/archivar.sh 1.9.6
set -eu
cd "$(dirname "$0")/.."
V=${1:?falta la versión}
mkdir -p versiones
(cd build/imagen && sha256sum -c "moine-$V.sha256" >/dev/null) || { echo "la imagen $V no está o no coincide con su huella"; exit 1; }
for f in "moine-$V.fwsc" "moine-$V-mupgrade.fwsc" "moine-$V.sha256"; do
    [ -f "build/imagen/$f" ] || continue
    if [ -e "versiones/$f" ]; then
        cmp -s "build/imagen/$f" "versiones/$f" && continue
        echo "versiones/$f ya existe y es distinta: no se toca. Una imagen nueva necesita un número nuevo"; exit 1
    fi
    cp "build/imagen/$f" "versiones/$f"
    chmod a-w "versiones/$f"
done
(cd versiones && sha256sum -c "moine-$V.sha256")
