#!/usr/bin/env python3
"""¿Hace clic el corte de una voz? (ORDEN S1, DISENO.md 2): mide el sonido muy agudo (por encima de ~8 kHz)
alrededor de un momento del WAV, en trozos de 2 ms, frente a lo que había justo antes.
Un clic es un golpe seco de agudos: sale como un pico que no estaba, y que no se queda.

  tools/clicks.py WAV SEGUNDO       (p. ej. build/test/corte.wav 0.4: la cuarta nota de tests/core.txt)
Solo Python, sin librerías."""
import struct, sys, wave

def main(path, t0):
    w = wave.open(path)
    sr, ch = w.getframerate(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    x = struct.unpack("<%dh" % (len(raw) // 2), raw)
    win = int(0.002 * sr)
    c = int(t0 * sr)
    def hf(a, b):                                    # energía del agudo: la segunda diferencia (pasa altos)
        e = 0.0
        for k in range(ch):
            s = [x[i * ch + k] for i in range(a - 2, b)]
            e += sum((s[i] - 2 * s[i - 1] + s[i - 2]) ** 2 for i in range(2, len(s)))
        return e / (b - a) / ch
    before = max(hf(c - win * (j + 1), c - win * j) for j in range(10))   # los 20 ms de antes: lo normal
    after = max(hf(c + win * j, c + win * (j + 1)) for j in range(10))    # los 20 ms del corte
    # si el sonido cambia a propósito (otro material, más brillante), lo de después sube y se queda; un clic es
    # un pico que no se queda: los primeros 10 ms frente a lo ya asentado (de 100 a 300 ms después)
    first = max(hf(c + win * j, c + win * (j + 1)) for j in range(5))
    settled = max(hf(c + win * j, c + win * (j + 1)) for j in range(50, 150))
    print(f"{path} a {t0} s: agudos / antes = {after / max(before, 1e-9):.1f} veces;"
          f" pico de los primeros 10 ms / lo asentado = {first / max(settled, 1e-9):.1f} veces")

if __name__ == "__main__":
    main(sys.argv[1], float(sys.argv[2]))
