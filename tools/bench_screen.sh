#!/bin/sh
# Lo que gasta la pantalla de Instrumento (tools/bench/screen.c) en este PC, frente al audio de Moine y de h1.
#   tools/bench_screen.sh      escribe build/screen_bench.txt y enseña el resumen
# Primero pasa tools/bench.sh (h1 en este mismo PC: la referencia que funciona en el aparato).
set -eu
cd "$(dirname "$0")/.."
sh tools/bench.sh >/dev/null
FLAGS="-std=c99 -O2 -fno-fast-math -ffp-contract=off -w"
${CC:-cc} $FLAGS core/*.c tools/bench/screen.c -o build/bench/screen
build/bench/screen > build/screen_bench.txt
${PYTHON:-python3} - <<'EOF'
from pathlib import Path
v = dict(l.split() for l in Path("build/screen_bench.txt").read_text().splitlines())
h1 = [float(l.split()[1]) for l in Path("build/bench.txt").read_text().splitlines() if l.startswith("h1:")]
h1 = sum(h1) / len(h1)
audio = float(v.pop("audio_bloque"))
blocks_s = 44100 / 256                               # bloques de audio por segundo
print("== la pantalla de Instrumento en este PC (25 fotogramas por segundo, las 12 franjas cada vez)")
print(f"   audio de Moine: {audio:.1f} us por bloque = {audio * blocks_s / 1000:.1f} ms por segundo "
      f"({100 * audio / h1:.0f} % de h1)")
for k, us in v.items():
    us = float(us)
    if "peor" in k:                                  # un solo fotograma: el más lento de todos
        print(f"   {k:28} {us:7.1f} us (el fotograma más lento; hay 40 000 us entre fotogramas)")
        continue
    print(f"   {k:28} {us:7.1f} us por fotograma = {us * 25 / 1000:5.1f} ms por segundo = "
          f"{100 * us * 25 / (audio * blocks_s):4.0f} % de lo que gasta el audio de Moine, "
          f"{100 * us * 25 / (h1 * blocks_s):4.0f} % del de h1")
EOF
