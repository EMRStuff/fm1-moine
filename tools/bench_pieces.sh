#!/bin/sh
# Cuánto gastaría cada pieza nueva de DISENO.md v1.4 (estéreo, notas vivas, cuerda, cuerdas simpáticas,
# cortes sin clic), cada una POR SEPARADO, comparada con h1 en este mismo PC.
#   tools/bench_pieces.sh      escribe build/pieces.txt y enseña la tabla (tools/pieces.py)
# Solo mide: no cambia cómo suena Moine. Primero pasa tools/bench.sh (Moine de hoy y h1).
set -eu
cd "$(dirname "$0")/.."
sh tools/bench.sh >/dev/null
FLAGS="-std=c99 -O2 -fno-fast-math -ffp-contract=off -w"
${CC:-cc} $FLAGS core/rings.c core/rings_luts.c core/plaits.c core/rings_string.c \
    tools/bench/pieces.c -o build/bench/pieces
build/bench/pieces > build/pieces.txt
# Moine de hoy con KNOB4 (Brasa; hoy Inquietud) al máximo: las chispas a tope
${CC:-cc} $FLAGS -DBENCH_MOINE -DBENCH_K4_MAX core/*.c tools/bench/bench.c -o build/bench/moine_k4max
build/bench/moine_k4max > build/bench_k4max.txt
${PYTHON:-python3} tools/pieces.py
