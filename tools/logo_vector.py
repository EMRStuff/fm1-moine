#!/usr/bin/env python3
"""El logotipo (docs/referencia/logo-moine.jpg) pasado a vector: core/logo.h, los contornos de las letras blancas.
Sin el círculo: el azul de fondo lo pone la pantalla de entrada (core/theme.h). Necesita Pillow.

    python3 tools/logo_vector.py

Sigue el borde entre el azul y el blanco (canal rojo, a medio camino) con decimales, y quita los puntos que
sobran (Douglas-Peucker). Coordenadas: 1/4 de píxel de la imagen, con el centro de la figura en (0, 0)."""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
BOX = (250, 290, 860, 900)          # dentro del círculo, alrededor de la figura
LEVEL, EPS, MIN_AREA = 129.0, 1.1, 150.0

im = Image.open(ROOT / "docs/referencia/logo-moine.jpg").convert("RGB").getchannel("R").crop(BOX)
W, H = im.size
v = im.tobytes()
at = lambda x, y: v[y * W + x]


def cross(a, b):                     # el punto entre dos centros de píxel donde se cruza LEVEL
    fa, fb = at(*a), at(*b)
    t = (LEVEL - fa) / (fb - fa)
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


# marching squares: cada celda da 0, 1 o 2 trozos, de arista a arista
link = {}
for y in range(H - 1):
    for x in range(W - 1):
        c = [(x, y), (x + 1, y), (x + 1, y + 1), (x, y + 1)]
        s = [at(*p) > LEVEL for p in c]
        cut = [i for i in range(4) if s[i] != s[(i + 1) % 4]]
        pairs = [cut] if len(cut) == 2 else [cut[:2], cut[2:]] if cut else []
        for pr in pairs:
            keys = [tuple(sorted((c[i], c[(i + 1) % 4]))) for i in pr]
            link.setdefault(keys[0], []).append(keys[1])
            link.setdefault(keys[1], []).append(keys[0])

loops, seen = [], set()
for k0 in link:
    if k0 in seen:
        continue
    loop, k, prev = [], k0, None
    while k not in seen:
        seen.add(k)
        loop.append(cross(*k))
        nxt = [n for n in link[k] if n != prev and n not in seen]
        prev, k = k, nxt[0] if nxt else k0
    loops.append(loop)

area = lambda p: sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) / 2


def simplify(p):
    if len(p) < 3:
        return p
    (ax, ay), (bx, by) = p[0], p[-1]
    n = ((bx - ax) ** 2 + (by - ay) ** 2) ** 0.5 or 1e-9
    d, i = max((abs((bx - ax) * (ay - q[1]) - (ax - q[0]) * (by - ay)) / n, i) for i, q in enumerate(p[1:-1], 1))
    return simplify(p[:i + 1])[:-1] + simplify(p[i:]) if d > EPS else [p[0], p[-1]]


out = []
for p in loops:
    if abs(area(p)) < MIN_AREA:
        continue
    i = min(range(len(p)), key=lambda i: p[i][0] + p[i][1])             # empezar en una esquina
    p = p[i:] + p[:i]
    j = max(range(len(p)), key=lambda j: (p[j][0] - p[0][0]) ** 2 + (p[j][1] - p[0][1]) ** 2)
    out.append(simplify(p[:j + 1])[:-1] + simplify(p[j:] + p[:1])[:-1])

SNAP = 2.0                           # un trazo casi recto (el JPEG lo tuerce unas décimas): recto del todo


def straighten(p):
    p = [list(q) for q in p]
    for k in (0, 1):                 # k: la coordenada que no cambia (0, vertical; 1, horizontal)
        n = len(p)
        flat = [abs(p[i][k] - p[(i + 1) % n][k]) <= SNAP and abs(p[i][1 - k] - p[(i + 1) % n][1 - k]) > 20 for i in range(n)]
        for i in range(n):
            if flat[i]:
                m = (p[i][k] + p[(i + 1) % n][k]) / 2
                p[i][k] = p[(i + 1) % n][k] = m
    return p


out = [straighten(p) for p in out]
xs = [q[0] for p in out for q in p]
ys = [q[1] for p in out for q in p]
cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
total = sum(map(len, out))
t = f"""/* Moine: el logotipo (僧, docs/referencia/logo-moine.jpg) en vector: {len(out)} contornos cerrados, {total} puntos.
 * Generado por tools/logo_vector.py: no editar a mano. (x, y) en 1/4 de píxel del original, con el centro de la
 * figura en (0, 0). Se rellena con la regla par-impar: los huecos son contornos dentro de otros. */
#pragma once
#include <stdint.h>
#define LOGO_W {round((max(xs) - min(xs)) * 4)}
#define LOGO_H {round((max(ys) - min(ys)) * 4)}
#define LOGO_LOOPS {len(out)}
static const uint8_t LOGO_N[LOGO_LOOPS] = {{{", ".join(str(len(p)) for p in out)}}};
static const int16_t LOGO_XY[{total}][2] = {{
"""
for p in out:
    t += "    " + " ".join(f"{{{round((x - cx) * 4)}, {round((y - cy) * 4)}}}," for x, y in p) + "\n"
(ROOT / "core/logo.h").write_text(t + "};\n", encoding="utf-8", newline="\n")
print(f"core/logo.h: {len(out)} contornos, {total} puntos, {total * 4 + len(out)} bytes")
