#!/usr/bin/env python3
"""El presupuesto de Moine: cuánta memoria y cuánto tiempo de audio gasta, contra lo que hay y contra la
última cifra aceptada (perf/budget.json). Lo ejecuta ./build.sh después de cada compilación del firmware.

  tools/budget.py            muestra las cifras; sale con 3 si alguna empeora más de un 10 %
  tools/budget.py --accept   guarda las cifras de ahora como las aceptadas (solo con el visto bueno del usuario)

Fuentes: app/build/sizes.json (lo escribe base/tools/build.py al compilar para el FM-1) y build/bench.txt
(tools/bench.sh: Moine contra h1 en este PC)."""
import json, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SIZES = ROOT / "app/build/sizes.json"
BENCH = ROOT / "build/bench.txt"
BASE = ROOT / "perf/budget.json"
LIMIT = 10.0                        # % de empeoramiento que pide parar y preguntar

# lo que hay en el FM-1 (base/device/app_packed.ld, ram_layout = "packed"): ver CLAUDE.md "Presupuesto"
SRAM_TOTAL = 0x74000                # 475 136 B: código en RAM + datos + pool, un solo presupuesto
SRAM_SPARE = 8192                   # lo que build.py exige dejar libre
BLOCK_US = 256 * 1e6 / 44100        # un bloque de audio: 5 805 us


def kb(b):
    return f"{b / 1024:.1f} KB"


def read_sizes():
    if not SIZES.exists():
        return None
    s = json.loads(SIZES.read_text())
    return {"flash": s["flash"], "flash_max": s["app_slot"],
            "sram": s["ramtext"] + s["ram"] + s["pool"], "sram_max": SRAM_TOTAL - SRAM_SPARE}


def read_bench():
    if not BENCH.exists():
        return None
    moine, h1 = None, {}
    for line in BENCH.read_text().splitlines():
        name, avg, worst, voices = line.split()
        if name.startswith("h1:"):
            h1[name[3:]] = float(avg)
        else:
            moine = float(avg)
    if moine is None or not h1:
        return None
    h1_avg = sum(h1.values()) / len(h1)
    heavy = max(h1, key=h1.get)
    return {"moine_us": moine, "h1_avg_us": h1_avg, "h1_heavy": heavy, "h1_heavy_us": h1[heavy],
            "vs_h1_pct": 100.0 * moine / h1_avg}


def main():
    sizes, bench = read_sizes(), read_bench()
    base = json.loads(BASE.read_text()) if BASE.exists() else {}
    now = {}
    print("== presupuesto de Moine")
    if sizes:
        now["flash"], now["sram"] = sizes["flash"], sizes["sram"]
        print(f"  flash  {kb(sizes['flash']):>9} de {kb(sizes['flash_max'])}  "
              f"({100 * sizes['flash'] / sizes['flash_max']:.1f} %)")
        print(f"  RAM    {kb(sizes['sram']):>9} de {kb(sizes['sram_max'])}  "
              f"({100 * sizes['sram'] / sizes['sram_max']:.1f} %)   (sin contar los 8 KB de reserva)")
    else:
        print("  flash y RAM: sin datos (compila el firmware con ./build.sh)")
    if bench:
        now["audio_vs_h1_pct"] = round(bench["vs_h1_pct"], 1)
        print(f"  audio  {bench['moine_us']:.1f} us por bloque en este PC, con 8 teclas pulsadas "
              f"({100 * bench['moine_us'] / BLOCK_US:.2f} % del tiempo del bloque EN EL PC, no en el FM-1)")
        print(f"         = {bench['vs_h1_pct']:.0f} % de lo que gasta h1 de media "
              f"({bench['h1_avg_us']:.1f} us; su instrumento más caro, {bench['h1_heavy']}: {bench['h1_heavy_us']:.1f} us)")
    else:
        print("  audio: sin datos (tools/bench.sh)")

    worse = []
    labels = {"flash": "flash", "sram": "RAM", "audio_vs_h1_pct": "tiempo de audio"}
    for k, v in now.items():
        if k in base and base[k] > 0:
            ch = 100.0 * (v - base[k]) / base[k]
            mark = "  <-- AVISO" if ch > LIMIT else ""
            print(f"  {labels[k]:>16}: {ch:+.1f} % desde lo aceptado{mark}")
            if ch > LIMIT:
                worse.append(f"{labels[k]} {ch:+.1f} %")

    if "--accept" in sys.argv:
        BASE.parent.mkdir(exist_ok=True)
        base.update(now)
        BASE.write_text(json.dumps(base, indent=1, sort_keys=True) + "\n")
        print(f"  aceptado: {BASE.relative_to(ROOT)}")
        return 0
    if worse:
        print("AVISO: empeora más de un 10 %: " + ", ".join(worse) + ". Parar y preguntar al usuario (CLAUDE.md).")
        return 3
    return 0


if __name__ == "__main__":
    sys.exit(main())
