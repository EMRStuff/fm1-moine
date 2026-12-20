/* Moine: lo que comparten las partes del motor (no es parte de la cara pública). */
#pragma once
#include <stdint.h>
#include "moine.h"

/* ---- matemáticas propias (sin libc) ---------------------------------------------------------- */
static inline float m_exp2f(float x)                 /* 2^x, error relativo ~1e-6 */
{
    union { float f; uint32_t u; } r;
    int32_t i;
    float f, p;
    if (x < -126.0f) x = -126.0f;
    if (x > 126.0f) x = 126.0f;
    i = (int32_t)x;
    if ((float)i > x) i--;                           /* floor */
    f = x - (float)i;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    r.u = (uint32_t)(i + 127) << 23;
    return r.f * p;
}

/* ---- la voz (voice.c): un golpe que hace sonar el resonador de Rings -------------------------- */
void voice_init(uint32_t sample_rate);
void voice_strike(int note);                         /* bucle principal: golpear con esta nota MIDI */
void voice_silence(void);                            /* bucle principal: callar ya */
void voice_render(float *out, float *tmp, uint32_t n);   /* audio: n muestras mono en out (tmp: trabajo) */

/* ---- la pantalla (ui.c)----------------------------------------------------------------------- */
void ui_init(void);
void ui_draw(uint32_t now_ms);
extern char g_toast[20];
extern uint32_t g_toast_until;
extern int g_debug, g_cpu_avg, g_cpu_max;            /* modo de depuración; CPU del audio en décimas de % */
