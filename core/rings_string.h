/* Moine: la cuerda de Rings (Mutable Instruments), pasada de C++ a C99 (DISENO.md v1.4: el material
 * "cuerda" y las cuerdas simpáticas de Brasa).
 *
 * Origen: https://github.com/pichenettes/eurorack, rings/dsp/string.{h,cc} (y de stmlib: DelayLine con su
 * lectura Hermite y Allpass, DCBlocker, Svf). Una línea de retardo que se realimenta (Karplus-Strong) con
 * dispersión (la rigidez de la cuerda), su filtro de amortiguación y el punto donde se puntea.
 * Cambios: C99 en vez de C++, sin double ni libc, líneas de retardo de tamaño potencia de 2 (máscara en vez
 * de %), sin el "upsampler" de Rings para notas por debajo de lo que cabe (Moine no baja tanto).
 *
 * Copyright 2015 Emilie Gillet (Rings); Copyright 2012-2014 Emilie Gillet (stmlib).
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

/* Rings: 2048 muestras (a 48 kHz, hasta ~23 Hz). Moine usa 1024 (a 44,1 kHz, hasta ~43 Hz: Fa1, la tecla más
 * grave del FM-1 con la octava -2) para que quepan 4 cuerdas en la RAM; lo más grave (por MIDI), una octava arriba. */
#ifndef RINGS_STRING_DELAY
#define RINGS_STRING_DELAY 1024
#endif
#define RINGS_STRING_STRETCH (RINGS_STRING_DELAY / 2)

typedef struct {
    /* lo que se ajusta (como en Rings): frecuencia en ciclos por muestra; el resto, 0..1 (dispersion, -1..1) */
    float frequency, dispersion, brightness, damping, position;
    /* el estado */
    float delay, clamped_position, previous_dispersion, previous_damping_compensation;
    float dispersion_noise, curved_bridge;
    float fir_x1, fir_x2, fir_brightness, fir_damping;          /* DampingFilter */
    rings_svf_t iir;                                             /* el paso bajo de la amortiguación */
    float dc_x, dc_y, dc_pole;                                   /* DCBlocker */
    float sample_rate;
    int enable_dispersion;
    int snap;                                        /* 1: el próximo bloque empieza ya en los valores (nota nueva) */
    uint32_t string_ptr, stretch_ptr;
    float string[RINGS_STRING_DELAY];
    float stretch[RINGS_STRING_STRETCH];
} rings_string_t;

void rings_string_init(rings_string_t *s, int enable_dispersion, float sample_rate);
void rings_string_clear(rings_string_t *s);
/* in: la excitación; out: el sonido; aux: lo que se oye en el punto de punteo (Rings lo usa para el
 * estéreo; 0 si no hace falta). Los dos se SUMAN. */
void rings_string_process(rings_string_t *s, const float *in, float *out, float *aux, uint32_t size);
