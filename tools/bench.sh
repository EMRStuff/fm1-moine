#!/bin/sh
# La prueba de velocidad del audio (tools/bench/bench.c): Moine contra h1 en este mismo PC.
#   tools/bench.sh          escribe build/bench.txt (lo lee tools/budget.py)
# h1 sale de refs/h1 si está; si no, de su repositorio, en la versión fijada abajo (siempre la misma
# referencia, para que las cifras se puedan comparar entre días).
set -eu
cd "$(dirname "$0")/.."
H1_COMMIT=144e131c909aeb47dbd3bfa72fbbc2de2a3383e9
H1=refs/h1
if [ ! -f "$H1/core/h1.h" ]; then
    H1=build/h1-ref
    if [ ! -f "$H1/core/h1.h" ]; then
        rm -rf "$H1"
        git init -q "$H1"
        git -C "$H1" fetch -q --depth 1 https://github.com/jakehandy/h1 "$H1_COMMIT"
        git -C "$H1" checkout -q FETCH_HEAD
    fi
fi
mkdir -p build/bench
FLAGS="-std=c99 -O2 -fno-fast-math -ffp-contract=off -w"
${CC:-cc} $FLAGS -DBENCH_MOINE core/*.c tools/bench/bench.c -o build/bench/moine
${CC:-cc} $FLAGS -DBENCH_H1 -I"$H1/core" "$H1"/core/*.c tools/bench/bench.c -o build/bench/h1 -lm
{
    build/bench/moine
    build/bench/h1 | sed 's/^/h1:/'
} > build/bench.txt
echo "medido: build/bench.txt"
