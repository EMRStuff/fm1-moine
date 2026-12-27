#!/bin/sh
# Crea la imagen instalable de la versión de core/version.h y la ensaya en un chip simulado. NO toca el FM-1.
#   tools/imagen.sh        -> build/imagen/moine-X.Y.fwsc, moine-X.Y-mupgrade.fwsc (tools/mupgrade.py) y sus huellas
# El ensayo: el cargador de la base instala la imagen en una memoria simulada que lleva el V15 y el V16 de fábrica
# (build/instalador/FM-1-V15.fwsc y FM-1-V16.fwsc, ver docs/INSTALAR.md). Si algo falla, no queda imagen.
set -eu
cd "$(dirname "$0")/.."
V=$(sed -n 's/^#define MOINE_VERSION "\(.*\)"$/\1/p' core/version.h)
[ -n "$V" ] || { echo "no encuentro la versión en core/version.h"; exit 1; }
OUT=build/imagen
mkdir -p "$OUT"
rm -f "$OUT/moine-$V-mupgrade.fwsc" "$OUT/moine-$V.fwsc" "$OUT/moine-$V.sha256"
python3 base/tools/build.py app --release "$V"
IMG=app/build/moine-$V.fwsc
MUP=app/build/moine-$V-mupgrade.fwsc                 # la misma, para el programa oficial M-UPGRADE
python3 tools/mupgrade.py "$IMG" "$MUP"
${CC:-cc} -O2 -w -o "$OUT/ensayo" base/tests/ldr_test.c
bad=0
pids=
for f in V15 V16; do
    [ -f "build/instalador/FM-1-$f.fwsc" ] || { echo "falta build/instalador/FM-1-$f.fwsc"; exit 1; }
    "$OUT/ensayo" "build/instalador/FM-1-$f.fwsc" "$IMG" > "$OUT/ensayo-$f.txt" 2>&1 &
    pids="$pids $!"
    "$OUT/ensayo" "build/instalador/FM-1-$f.fwsc" "$MUP" > "$OUT/ensayo-$f-mupgrade.txt" 2>&1 &
    pids="$pids $!"
done
for p in $pids; do wait "$p" || bad=1; done
for f in V15 V16 V15-mupgrade V16-mupgrade; do echo "== ensayo sobre $f"; cat "$OUT/ensayo-$f.txt"; done
[ $bad = 0 ] || { echo "== EL ENSAYO HA FALLADO: no hay imagen"; exit 1; }
cp "$IMG" "$MUP" "$OUT/"
(cd "$OUT" && sha256sum "moine-$V.fwsc" "moine-$V-mupgrade.fwsc" | tee "moine-$V.sha256")
echo "== imagen lista: $OUT/moine-$V.fwsc (no se ha instalado nada)"
