#!/bin/sh
# La prueba de tortura (tests/tortura.c): 3 semillas a la vez, 40 s de reloj cada una (unos 15 minutos simulados).
#   tests/tortura.sh [SEGUNDOS] [PRIMERA_SEMILLA]
set -eu
cd "$(dirname "$0")/.."
SECS=${1:-40}
SEED=${2:-1}
mkdir -p build/tortura
${CC:-cc} -std=c99 -O2 -g -fno-fast-math -ffp-contract=off -Wall -Wextra -Wno-unused-parameter \
    -fsanitize=undefined,float-cast-overflow,float-divide-by-zero -fno-sanitize-recover=all \
    core/*.c tests/tortura.c -o build/tortura/tortura
bad=0
pids=
for i in 0 1 2; do
    build/tortura/tortura $((SEED + i)) "$SECS" > build/tortura/$i.txt 2>&1 &
    pids="$pids $!"
done
for p in $pids; do wait "$p" || bad=1; done
cat build/tortura/[012].txt
[ $bad = 0 ] && echo "== tortura: todo bien" || { echo "== tortura: HAY FALLOS"; exit 1; }
