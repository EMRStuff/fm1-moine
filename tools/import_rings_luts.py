#!/usr/bin/env python3
"""Copia de Rings (Mutable Instruments, licencia MIT) las tablas que usan su resonador y su cuerda y las escribe en
core/rings_luts.c, con la nota de copyright y la licencia de Rings delante.

    python3 tools/import_rings_luts.py      (necesita refs/eurorack: git clone https://github.com/pichenettes/eurorack)
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "refs/eurorack/rings/resources.cc"
OUT = ROOT / "core/rings_luts.c"
TABLES = ["lut_stiffness", "lut_4_decades", "lut_svf_shift"]

def lit(v):                                   # un número de C en float: "1.5e-02" -> "1.5e-02f"
    v = v.rstrip("fF")
    if not any(c in v for c in ".eE"):
        v += ".0"
    return v + "f"


text = SRC.read_text(encoding="utf-8")
licence = text[: text.index("// -----")].rstrip() + "\n"
out = ["/* Moine: tablas del resonador de Rings, copiadas sin cambios de rings/resources.cc",
       " * (https://github.com/pichenettes/eurorack). Generado por tools/import_rings_luts.py: no editar a mano.",
       " * Su licencia, que se conserva: */", "", licence, '#include "rings.h"', ""]
for name in TABLES:
    m = re.search(r"const float " + name + r"\[\] = \{(.*?)\};", text, re.S)
    if not m:
        sys.exit(f"no encuentro {name} en {SRC}")
    values = [v.strip() for v in m.group(1).split(",") if v.strip()]
    if len(values) != 257:
        sys.exit(f"{name}: esperaba 257 valores, hay {len(values)}")
    out.append(f"const float {name}[257] = {{")
    for i in range(0, len(values), 4):
        out.append("    " + ", ".join(lit(v) for v in values[i:i + 4]) + ",")
    out.append("};")
    out.append("")
OUT.write_text("\n".join(out), encoding="utf-8")
print(f"{OUT.relative_to(ROOT)}: {', '.join(TABLES)}")
