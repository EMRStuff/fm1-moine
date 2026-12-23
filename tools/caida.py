#!/usr/bin/env python3
"""La caída de tono (Mano, DISENO.md 5.1 v1.8): el tono de la nota a lo largo del tiempo, en trozos de 20 ms,
en semitonos respecto al del final (o a NOTA, si se da). Busca el tono por autocorrelación cerca de la nota
esperada; solo Python, sin librerías.

  tools/caida.py WAV NOTA_MIDI [DESDE_S HASTA_S]   (p. ej. build/test/caida_metal.wav 41 0 3)"""
import math, struct, sys, wave

def main(path, note, t0=0.0, t1=3.0):
    w = wave.open(path)
    sr, ch = w.getframerate(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    x = struct.unpack("<%dh" % (len(raw) // 2), raw)
    mono = [sum(x[i * ch:(i + 1) * ch]) for i in range(len(x) // ch)]
    f0 = 440.0 * 2 ** ((note - 69) / 12)
    win = int(0.04 * sr)
    out = []
    t = t0
    while t + 0.04 < t1 and int((t + 0.04) * sr) < len(mono):
        a = int(t * sr)
        s = mono[a:a + win]
        e = sum(v * v for v in s)
        if e < 1e3:
            break
        best, bl = -1e30, 0.0
        lo, hi = int(sr / (f0 * 2 ** (4 / 12))), int(sr / (f0 * 2 ** (-2 / 12))) + 1   # de -2 a +4 semitonos
        for L in range(lo, hi + 1):
            c = sum(s[i] * s[i + L] for i in range(win - L))
            if c > best:
                best, bl = c, L
        out.append((t, 12 * math.log2(sr / bl / f0)))
        t += 0.02
    print(path + ": semitonos sobre la nota %d, cada 20 ms desde %.2f s" % (note, t0))
    print("  " + " ".join("%+.2f" % v for _, v in out))

if __name__ == "__main__":
    a = sys.argv
    main(a[1], int(a[2]), *(float(v) for v in a[3:5]))
