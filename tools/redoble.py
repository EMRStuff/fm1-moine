#!/usr/bin/env python3
"""¿Va el redoble a tempo? (ORDEN S3, DISENO.md 5.1): cuenta los golpes de un WAV (cada golpe es un pico de
agudos, la segunda diferencia, en trozos de 2 ms) y dice cada cuánto llegan.

  tools/redoble.py WAV [DESDE_S HASTA_S]
A 100 BPM: corcheas cada 300 ms, semicorcheas cada 150 ms, fusas cada 75 ms. Solo Python, sin librerías."""
import struct, sys, wave

def main(path, a=0.0, b=None):
    w = wave.open(path)
    sr, ch = w.getframerate(), w.getnchannels()
    raw = w.readframes(w.getnframes())
    x = struct.unpack("<%dh" % (len(raw) // 2), raw)
    mono = [sum(x[i * ch:(i + 1) * ch]) for i in range(len(x) // ch)]
    win = int(0.002 * sr)
    s0, s1 = int(a * sr), int((b or len(mono) / sr) * sr)
    e = []
    for i in range(s0, s1 - win, win):
        s = mono[i:i + win]
        e.append(sum((s[k] - 2 * s[k - 1] + s[k - 2]) ** 2 for k in range(2, win)))
    hits = []
    for k in range(3, len(e)):                       # un golpe: los agudos saltan a más del triple de lo de antes
        if e[k] > 3 * max(e[k - 3:k]) + 1e3 and (not hits or k - hits[-1] > 10):
            hits.append(k)
    gaps = [(hits[i + 1] - hits[i]) * 2 for i in range(len(hits) - 1)]
    avg = sum(gaps) / len(gaps) if gaps else 0
    print(f"{path}: {len(hits)} golpes de {a} a {b} s; cada {avg:.0f} ms de media")

if __name__ == "__main__":
    main(sys.argv[1], *(float(v) for v in sys.argv[2:4]))
