#!/usr/bin/env python3
"""La copia de un paquete .fwsc para M-UPGRADE, el programa oficial de M-VAVE.

    python3 tools/mupgrade.py ENTRADA.fwsc SALIDA.fwsc

M-UPGRADE 3.11 espera nombres con 1 a 3 cifras (FM-1_015), y los de fm1-base llevan 8 (FM-1_73010900). El nombre va
en 20 marcas, una detrás de cada uno de los primeros 20 trozos de 47 bytes; no llegan al aparato. Esta copia lleva el
nombre corto, el mismo que Moine contesta a M-UPGRADE (las 3 primeras cifras: bsp/chip/ota.c), y nada más cambia."""
import re
import sys

N, KEEP = 20, 0x2F


def name(b):
    m = (b[(KEEP + 1) * i + KEEP] for i in range(N))
    return "".join("" if c == 0x7D else chr((c - i - 1) & 0xFF) for i, c in enumerate(m))


def payload(b):
    return b"".join(b[(KEEP + 1) * i:(KEEP + 1) * i + KEEP] for i in range(N)) + b[(KEEP + 1) * N:]


src = open(sys.argv[1], "rb").read()
full = name(src)
m = re.fullmatch(r"(FM-1_\d{3})\d*", full)
if not m:
    raise SystemExit(f"nombre inesperado en el paquete: {full!r}")
short, out = m.group(1), bytearray(src)
for i in range(N):
    out[(KEEP + 1) * i + KEEP] = (ord(short[i]) + i + 1) & 0xFF if i < len(short) else 0x7D
assert name(out) == short and payload(out) == payload(src) and len(out) == len(src)
open(sys.argv[2], "wb").write(out)
print(f"{sys.argv[2]}: {full} -> {short}; lo que llega al aparato, idéntico")
