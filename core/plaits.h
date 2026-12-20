/* Moine: las piezas de Plaits (Mutable Instruments) que usa Moine, pasadas de C++ a C99.
 *
 * Origen: https://github.com/pichenettes/eurorack:
 *   - stmlib/utils/random.h: el generador de números al azar (Random::GetWord / GetFloat);
 *   - plaits/dsp/engine/noise_engine.cc (Filtered noise): ruido pasado por un filtro paso banda afinado a la
 *     nota, con la ganancia que lo iguala (1 / sqrt((0.5 + q) * 40 * f));
 *   - plaits/dsp/noise/particle.h y dust.h (Particle noise): chasquidos al azar, cada uno por un filtro paso
 *     banda de frecuencia al azar.
 * Cambios: C99, sin double, un solo filtro en el ruido (el de la nota), el filtro de stmlib de rings.h.
 *
 * Copyright 2016 Emilie Gillet (Plaits); Copyright 2012 Emilie Gillet (stmlib).
 * Adaptación a C: Copyright 2026 los autores de Moine.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE. */
#pragma once
#include <stdint.h>
#include "rings.h"

/* ---- stmlib Random: congruencial lineal (los mismos números que Plaits) -------------------------- */
extern uint32_t plaits_rng;
static inline uint32_t plaits_random_word(void) { plaits_rng = plaits_rng * 1664525u + 1013904223u; return plaits_rng; }
static inline float plaits_random_float(void) { return (float)(plaits_random_word() >> 8) * (1.0f / 16777216.0f); }   /* 0..1 */

/* ---- Filtered noise: ruido por un paso banda afinado ------------------------------------------- */
typedef struct { rings_svf_t bp; float gain; } plaits_noise_t;
/* f: el centro del filtro (ciclos por muestra, < 0,5); q: la resonancia */
static inline void plaits_noise_set(plaits_noise_t *n, float f, float q, float qsqrt_inv)
{
    if (f > 0.45f) f = 0.45f;
    rings_svf_set(&n->bp, rings_tan_fast(f), q);
    n->gain = qsqrt_inv;                             /* 1 / sqrt((0.5 + q) * 40 * f): lo calcula quien llama */
}
static inline float plaits_noise_next(plaits_noise_t *n)
{
    return rings_svf_bp(&n->bp, (2.0f * plaits_random_float() - 1.0f) * n->gain);
}

/* ---- Particle noise: chasquidos al azar (Dust) por un paso banda de frecuencia al azar ----------- */
typedef struct { rings_svf_t bp; float pre_gain; } plaits_particle_t;
void plaits_particle_init(plaits_particle_t *p);
/* SUMA n muestras en out. density: probabilidad de un chasquido por muestra; frequency: el centro
 * (ciclos por muestra); spread: semitonos al azar alrededor; q: la resonancia del filtro */
void plaits_particle_render(plaits_particle_t *p, float density, float gain, float frequency, float spread,
                            float q, float *out, uint32_t n);
