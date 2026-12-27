#!/bin/sh
# Todas las pruebas que no necesitan el aparato:
#   1. el motor en el ordenador (port/host + tests/core.txt)
#   2. app/ en el simulador de fm1-base (si base/ está descargado)
#   3. la versión web (si hay Emscripten y Node)
# Las imágenes y el sonido quedan en build/test/ (y build/test/*.png si hay Python con Pillow).
set -eu
cd "$(dirname "$0")/.."
OUT=build/test
mkdir -p "$OUT"

echo "== 1. motor (port/host)"
sh tools/build_host.sh
build/host/moine_host "$OUT" tests/core.txt

if command -v python3 >/dev/null 2>&1 && python3 -c "import PIL" 2>/dev/null; then
    python3 - "$OUT" <<'EOF'
import sys, glob
from PIL import Image
for p in glob.glob(sys.argv[1] + "/*.ppm"):
    Image.open(p).save(p[:-4] + ".png")
EOF
fi

if [ -f base/tools/build.py ] && [ "${SKIP_APP:-0}" != 1 ]; then
    echo "== 2. app/ en el simulador de fm1-base"
    ${CC:-cc} -std=gnu11 -O2 -w -Ibase/include -Iapp tests/pantalla_dma.c core/*.c -o "$OUT/pantalla_dma"
    "$OUT/pantalla_dma"
    python3 base/tools/build.py app --host
    app/build/host/moine_host app/tests/basic.txt app/build/host
fi
if [ -x "$HOME/emsdk/upstream/emscripten/emcc" ] || command -v emcc >/dev/null 2>&1; then
    NODE=$(command -v node || echo base/.toolchain/node/bin/node)
    if [ -x "$NODE" ]; then
        echo "== 3. la versión web (Emscripten + Node)"
        sh tools/build_web.sh
        "$NODE" tests/web_test.mjs
    fi
fi
echo "== todo bien"
