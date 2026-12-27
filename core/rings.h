/* Moine: el resonador modal de Rings (Mutable Instruments), pasado de C++ a C99 para el motor de Moine,
 * con la forma de calcular del resonador de Plaits, que gasta menos.
 *
 * Origen: https://github.com/pichenettes/eurorack:
 *   - rings/dsp/resonator.{h,cc}: cómo se afinan los modos y cuánto dura cada uno (ComputeFilters);
 *   - plaits/dsp/physical_modelling/resonator.{h,cc}: los modos en tandas de 4 (ResonatorSvf) y la amplitud
 *     de cada modo calculada una vez, no a cada muestra;
 *   - stmlib (filter.h: Svf y la aproximación de la tangente; cosine_oscillator.h; dsp.h: Interpolate).
 * Cambios: C99 en vez de C++, sin double (constantes de pi ya en float), las dos salidas de Rings (los parciales
 * impares en una y los pares en la otra: su estéreo, como OUT y AUX), los filtros
 * se recalculan solo cuando cambia la nota o el sonido, y los modos por encima de lo audible no se calculan.
 *
 * Copyright 2015 Emilie Gillet (Rings); Copyright 2016 Emilie Gillet (Plaits);
 * Copyright 2012-2014 Emilie Gillet (stmlib). Adaptación a C: Copyright 2026 los autores de Moine.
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

#define RINGS_MAX_MODES 32                           /* Rings llega a 64; Moine usa menos */

/* ---- stmlib: el filtro de estado variable (Svf) ------------------------------------------------ */
typedef struct { float g, r, h, s1, s2; } rings_svf_t;

static inline float rings_tan_fast(float f)          /* FREQUENCY_FAST: bien de 16 Hz a 16 kHz */
{
    const float a = 10.10804620f, b = 55.78738854f;  /* 3.260e-1 * pi^3, 1.823e-1 * pi^5 */
    float f2 = f * f;
    return f * (3.14159265f + f2 * (a + b * f2));
}
static inline float rings_tan_dirty(float f)         /* FREQUENCY_DIRTY: por debajo de ~8 kHz */
{
    return f * (3.14159265f + 11.58394497f * f * f); /* 3.736e-1 * pi^3 */
}
static inline void rings_svf_init(rings_svf_t *s) { s->g = rings_tan_dirty(0.01f); s->r = 0.01f; s->h = 1.0f / (1.0f + s->r * s->g + s->g * s->g); s->s1 = s->s2 = 0.0f; }
static inline void rings_svf_set(rings_svf_t *s, float g, float resonance)
{
    s->g = g;
    s->r = 1.0f / resonance;
    s->h = 1.0f / (1.0f + s->r * s->g + s->g * s->g);
}
static inline float rings_svf_bp(rings_svf_t *s, float in)   /* paso banda */
{
    float hp = (in - s->r * s->s1 - s->g * s->s1 - s->s2) * s->h;
    float bp = s->g * hp + s->s1, lp;
    s->s1 = s->g * hp + bp;
    lp = s->g * bp + s->s2;
    s->s2 = s->g * bp + lp;
    return bp;
}
static inline float rings_svf_lp(rings_svf_t *s, float in)   /* paso bajo */
{
    float hp = (in - s->r * s->s1 - s->g * s->s1 - s->s2) * s->h;
    float bp = s->g * hp + s->s1, lp;
    s->s1 = s->g * hp + bp;
    lp = s->g * bp + s->s2;
    s->s2 = s->g * bp + lp;
    return lp;
}

/* ---- el resonador modal: hasta RINGS_MAX_MODES modos (filtros paso banda afinados como un objeto) ---- */
#define RINGS_BATCH 4                                /* los modos van de 4 en 4 (Plaits) */
typedef struct {
    float frequency;                                 /* la fundamental, en ciclos por muestra */
    float structure;                                 /* 0..1: modos apretados (<0,25), armónicos, estirados */
    float brightness;                                /* 0..1: cuánto suenan los modos altos */
    float damping;                                   /* 0..1: cuánto dura (más = más largo) */
    float position;                                  /* 0..1: dónde se golpea (qué modos se excitan) */
    float pan;                                       /* 0..1: cuánto del fundamental va a odd (el resto, a even) */
    int32_t resolution;                              /* cuántos modos (múltiplo de 4) */
    /* lo calculado (rings_resonator_update) */
    int32_t num_modes;                               /* los que se calculan: los audibles, redondeado a 4 */
    /* por modo: g2 = 2g, rg = r + g, gh = g / (1 + rg·g) (el filtro de Plaits con una multiplicación menos) */
    float g2[RINGS_MAX_MODES], rg[RINGS_MAX_MODES], gh[RINGS_MAX_MODES], amp[RINGS_MAX_MODES];
    float s1[RINGS_MAX_MODES], s2[RINGS_MAX_MODES];  /* el estado de cada filtro */
    /* rings_resonator_glide (no es de Rings): amp y pan van en línea recta hacia estos en las próximas `left` muestras */
    float amp_to[RINGS_MAX_MODES], pan_to;
    int32_t modes_to;
    uint32_t left;                                   /* 0: quieto */
} rings_resonator_t;

void rings_resonator_init(rings_resonator_t *r);
void rings_resonator_set_resolution(rings_resonator_t *r, int32_t resolution);
void rings_resonator_update(rings_resonator_t *r);   /* tras cambiar frequency, structure, brightness... */
/* lo mismo con la nota sonando: si el reparto de los modos (amp, pan) cambia de forma que se oiga, llega en n muestras, sin
 * chasquido. Mientras left > 0, el sonido lo calcula rings_resonator_process_glide */
void rings_resonator_glide(rings_resonator_t *r, float pan, uint32_t n);
void rings_resonator_process_glide(rings_resonator_t *r, const float *in, float *odd, float *even, uint32_t size);
void rings_resonator_clear(rings_resonator_t *r);    /* silencio: el estado a cero */
/* in: la excitación; odd y even: el sonido (se SUMA a lo que haya). Como Rings: los modos 3.º, 5.º... van a odd, y
 * 2.º, 4.º... a even; su truco de estéreo es mandar cada uno a un lado. El fundamental, repartido (pan) */
void rings_resonator_process(rings_resonator_t *r, const float *in, float *odd, float *even, uint32_t size);
/* lo mismo desde el modo `from` (múltiplo de 4): quien llama ya calculó los modos de antes */
void rings_resonator_process_from(rings_resonator_t *r, int32_t from, const float *in, float *odd, float *even,
                                  uint32_t size);

/* La cola de un resonador al que ya no se le golpea (la voz fantasma; no es de Rings). Sin entrada, cada modo es una onda que
 * se apaga sola, y = t·y1 - d·y2: el mismo sonido que rings_resonator_process con la entrada a cero (salvo el redondeo), con
 * menos de la mitad de cuentas. Los modos que ya no se oyen no se calculan */
typedef struct { float t, d, y1, y2; } rings_wave_t;
typedef struct {
    rings_wave_t first;                              /* el fundamental, repartido entre odd (pan) y even */
    float pan;
    int32_t n[2];                                    /* cuántas ondas en odd y en even, de 4 en 4 */
    rings_wave_t w[2][RINGS_MAX_MODES / 2];
} rings_tail_t;
void rings_tail_from(rings_tail_t *q, const rings_resonator_t *r);   /* desde como suena ahora */
void rings_tail_process(rings_tail_t *q, float *odd, float *even, uint32_t size);   /* ESCRIBE odd y even */

/* una tanda de 4 modos con su estado en variables locales (b: el primer modo de la tanda). Plaits,
 * ResonatorSvf, con u = g·hp: hp = (x - rg·s1 - s2)·h; bp = g·hp + s1; s1 = g·hp + bp; s2 += 2g·bp */
#define RINGS_MODE_LOAD(r, b, k) float g2_##k = (r)->g2[(b) + k], rg_##k = (r)->rg[(b) + k], \
    gh_##k = (r)->gh[(b) + k], a_##k = (r)->amp[(b) + k], p_##k = (r)->s1[(b) + k], q_##k = (r)->s2[(b) + k]
#define RINGS_MODE_STEP(x, o, k) do { float u_ = gh_##k * ((x) - rg_##k * p_##k - q_##k), bp_ = u_ + p_##k; \
    p_##k = u_ + bp_; q_##k += g2_##k * bp_; (o) += a_##k * bp_; } while (0)
#define RINGS_MODE_SAVE(r, b, k) ((r)->s1[(b) + k] = p_##k, (r)->s2[(b) + k] = q_##k)
#define RINGS_BATCH_LOAD(r, b) RINGS_MODE_LOAD(r, b, 0); RINGS_MODE_LOAD(r, b, 1); RINGS_MODE_LOAD(r, b, 2); \
    RINGS_MODE_LOAD(r, b, 3)
#define RINGS_BATCH_STEP(x, o, e) RINGS_MODE_STEP(x, o, 0); RINGS_MODE_STEP(x, e, 1); RINGS_MODE_STEP(x, o, 2); \
    RINGS_MODE_STEP(x, e, 3)                         /* o: modos impares (1.º y 3.º de la tanda); e: pares */
/* la primera tanda (b = 0): el fundamental se reparte entre odd (pan) y even (1 - pan); con 0,5, en el centro:
 * que una nota abierta no se quede colgada de un lado cuando su cola es casi solo el fundamental */
#define RINGS_MODE_STEP_C(x, o, e, k) do { float u_ = gh_##k * ((x) - rg_##k * p_##k - q_##k), bp_ = u_ + p_##k; \
    p_##k = u_ + bp_; q_##k += g2_##k * bp_; (o) += c_##k * bp_; (e) += a_##k * bp_; } while (0)
#define RINGS_BATCH0_LOAD(r) RINGS_BATCH_LOAD(r, 0); float c_0 = a_0 * (r)->pan; a_0 -= c_0
#define RINGS_BATCH0_STEP(x, o, e) RINGS_MODE_STEP_C(x, o, e, 0); RINGS_MODE_STEP(x, e, 1); \
    RINGS_MODE_STEP(x, o, 2); RINGS_MODE_STEP(x, e, 3)
#define RINGS_BATCH_SAVE(r, b) RINGS_MODE_SAVE(r, b, 0); RINGS_MODE_SAVE(r, b, 1); RINGS_MODE_SAVE(r, b, 2); \
    RINGS_MODE_SAVE(r, b, 3)

/* las tablas de Rings (rings_luts.c) */
extern const float lut_stiffness[257];
extern const float lut_4_decades[257];
extern const float lut_svf_shift[257];          /* (la cuerda: rings_string.c) */
