"""Moine: el estéreo de un WAV a lo largo del tiempo (Brasa, DISENO.md 5.1).

python tools/estereo.py WAV [PASO_S]
Por cada trozo (0,25 s por defecto): la apertura (lo que difieren los lados frente a lo que comparten, en %)
y hacia qué lado cae el sonido (dB: + izquierda, - derecha). Quieto y cerrado: apertura ~0 y lado fijo.
"""
import math, struct, sys, wave

def main():
    path = sys.argv[1]
    step = float(sys.argv[2]) if len(sys.argv) > 2 else 0.25
    w = wave.open(path, 'rb')
    ch, sw, sr, nf = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    raw = w.readframes(nf)
    if ch != 2:
        sys.exit('hace falta un WAV estéreo')
    if sw == 2:
        data = struct.unpack('<%dh' % (nf * 2), raw)
    elif sw == 3:
        data = [int.from_bytes(raw[i:i + 3], 'little', signed=True) for i in range(0, len(raw), 3)]
    else:
        sys.exit('WAV de 16 o 24 bits')
    L, R = data[0::2], data[1::2]
    n = int(step * sr)
    print('%s: apertura (%%) y lado (dB, + izquierda) cada %.2f s' % (path, step))
    for a in range(0, nf - n + 1, n):
        el = sum(x * x for x in L[a:a + n]) + 1e-9
        er = sum(x * x for x in R[a:a + n]) + 1e-9
        es = sum((L[i] - R[i]) ** 2 for i in range(a, a + n))
        em = sum((L[i] + R[i]) ** 2 for i in range(a, a + n)) + 1e-9
        if em < n * 100.0:
            continue
        print('  %5.2fs  apertura %5.1f  lado %+5.1f' % (a / sr, 100.0 * math.sqrt(es / em),
                                                       10.0 * math.log10(el / er)))

if __name__ == '__main__':
    main()
