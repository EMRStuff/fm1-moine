#!/usr/bin/env python3
"""La tabla de tools/bench_pieces.sh: lo que AÑADIRÍA cada pieza nueva de DISENO.md v1.4, en % de lo que gasta
h1 de media (medido en este mismo PC) y en RAM, y la suma de todo junto contra el presupuesto.

Fuentes: build/pieces.txt (tools/bench/pieces.c), build/bench.txt (tools/bench.sh) y perf/budget.json
(las cifras aceptadas). La RAM de cada pieza es su sizeof en el PC: en el aparato es la misma (float de 4
bytes), salvo pequeños rellenos."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRAM_MAX = 0x74000 - 8192           # lo que puede usar la app (ver tools/budget.py y CLAUDE.md)

pieces = {}
for line in (ROOT / "build/pieces.txt").read_text().splitlines():
    name, us, ram = line.split()
    pieces[name] = (float(us), int(ram))
moine_us, h1 = None, []
for line in (ROOT / "build/bench.txt").read_text().splitlines():
    name, avg, _worst, _voices = line.split()
    if name.startswith("h1:"):
        h1.append(float(avg))
    else:
        moine_us = float(avg)
h1_avg = sum(h1) / len(h1)
base = json.loads((ROOT / "perf/budget.json").read_text())


def pct(us):
    return 100.0 * us / h1_avg


def kb(b):
    return f"{b / 1024:.1f} KB" if b else "-"


rows = [
    ("Estéreo (objeto a dos lados + salida estéreo)", "estereo"),
    ("Notas vivas, cada 20 ms (3 voces)", "vivas_20ms"),
    ("Notas vivas, cada 40 ms (3 voces)", "vivas_40ms"),
    ("Cuerda en vez de objeto (3 voces, la diferencia)", "cuerda_3voces"),
    ("Simpáticas BARATAS: 2 (eco + filtro, media vel.)", "simpaticas_baratas_2"),
    ("(descartadas) Simpáticas de Rings: 2", "simpaticas_2"),
    ("(descartadas) Simpáticas de Rings: 3", "simpaticas_3"),
]
print("== lo que añadiría cada pieza (peor caso: todo sonando), medido en este PC")
print(f"   Moine de hoy: {pct(moine_us):.0f} % de h1   (h1 de media: {h1_avg:.1f} us por bloque)")
print(f"   {'pieza':50} {'procesador':>12} {'RAM':>10}")
for label, key in rows:
    us, ram = pieces[key]
    print(f"   {label:50} {pct(us):+10.1f} % {kb(ram):>10}")
# cortar una voz sin clic: durante el bloque del corte suenan 4 voces (la que se apaga y la nueva)
cut = moine_us / 3.0
print(f"   {'Corte sin clic (solo en el bloque del corte)':50} {pct(cut):+10.1f} % {kb(0):>10}")
print("   Redoble y misma nota sin cortar: casi nada (volver a golpear la misma voz).")

# DISENO.md v1.4 entero, en el peor caso: Moine con Brasa (KNOB4) al máximo, estéreo, vivas a 20 ms,
# 3 voces de cuerda (la elección más cara) y 2 simpáticas baratas. Sin reverb (quitada en v1.4).
k4 = ROOT / "build/bench_k4max.txt"
k4_us = float(k4.read_text().split()[1]) if k4.exists() else moine_us
cuerda = max(pieces["cuerda_3voces"][0], 0.0)
total_us = k4_us + pieces["estereo"][0] + pieces["vivas_20ms"][0] + cuerda + pieces["simpaticas_baratas_2"][0]
total_ram = base["sram"] + pieces["cuerda_3voces"][1] + pieces["simpaticas_baratas_2"][1]
print()
print("== DISENO.md v1.4 entero, peor caso (Brasa al máximo, estéreo, vivas a 20 ms, 3 voces de cuerda,")
print("   2 simpáticas baratas; sin reverb)")
print(f"   Moine de hoy con Brasa al máximo: {pct(k4_us):.0f} % de h1")
print(f"   procesador: {pct(total_us):.0f} % de h1;  con el pico de un corte sin clic: {pct(total_us + cut):.0f} %"
      "  (h1 funciona en el aparato)")
print(f"   RAM: {kb(total_ram)} de {kb(SRAM_MAX)} ({100 * total_ram / SRAM_MAX:.0f} %; hoy "
      f"{100 * base['sram'] / SRAM_MAX:.0f} %), antes de la memoria que pida la pantalla nueva")
