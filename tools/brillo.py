#!/usr/bin/env python3
"""¿Cae el brillo durante la cola? (ORDEN S2, DISENO.md 2): en trozos de 50 ms, la parte aguda del sonido (su
segunda diferencia, un pasa altos) frente al sonido entero. Un número más bajo = más oscuro.

  tools/brillo.py WAV        (p. ej. build/test/cola.wav, de tests/core.txt)
Solo Python, sin librerías."""
import struct, sys, wave

def main(path):
    w = wave.open(path)
    sr, ch = w.getframerate(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    x = struct.unpack("<%dh" % (len(raw) // 2), raw)
    mono = [sum(x[i * ch:(i + 1) * ch]) for i in range(len(x) // ch)]
    win = int(0.05 * sr)
    out = []
    for t in (0.05, 0.25, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0):
        a = int(t * sr)
        s = mono[a:a + win]
        if len(s) < win:
            break
        e = sum(v * v for v in s)
        h = sum((s[i] - 2 * s[i - 1] + s[i - 2]) ** 2 for i in range(2, len(s)))
        if e <= 0:
            break
        out.append(f"{t:.2f}s {100 * h / e:6.2f}")
    print(path + ": brillo (agudos / total, %) a lo largo de la nota")
    print("  " + "   ".join(out))

if __name__ == "__main__":
    main(sys.argv[1])
