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

static inline float m_expf(float x) { return m_exp2f(x * 1.4426950f); }
static inline float m_clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float m_sqrtf(float x)                 /* raíz cuadrada sin libc (Newton, 3 vueltas) */
{
    union { float f; uint32_t u; } v;
    float y;
    if (x <= 0.0f)
        return 0.0f;
    v.f = x;
    v.u = (v.u >> 1) + 0x1FC00000u;
    y = v.f;
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    return 0.5f * (y + x / y);
}

/* ---- las voces (voice.c): golpes que hacen sonar el resonador de Rings. Solo desde el audio. ---- */
#define NVOICES 3                                    /* DISENO.md 2 y 4.7 */
void voices_init(uint32_t sample_rate);
void voices_play(int note, int live);                /* golpear una nota (live 1: directo, 0: patrón) */
void voices_release(int note);                       /* soltar una nota en directo (el roce se apaga) */
void voices_silence(void);
int voices_active(void);
void voices_render(float *out, float *tmp, uint32_t n);   /* SUMA n muestras en out; tmp: 2n de trabajo */

/* ---- el Grid (DISENO.md 4) --------------------------------------------------------------------
 * El bucle principal escribe el patrón y los mandos; el audio lleva el reloj y lee el patrón. Cada paso es
 * una palabra de 32 bits (se escribe y se lee de una vez, sin roturas): hasta 3 notas de 7 bits y cuántas. */
#define SEQ_STEPS 32
#define STEP_COUNT(w) ((int)((w) >> 24 & 3u))
#define STEP_NOTE(w, i) ((int)((w) >> (8 * (i)) & 0x7Fu))
extern volatile uint32_t g_step[SEQ_STEPS];
extern volatile int g_len;                           /* 8, 16 o 32 */
extern volatile int g_bpm;                           /* 40..200 */
extern volatile int g_swing;                         /* 0..75 (%) */
extern volatile int g_playing;                       /* el bucle: 1 = Play */
extern volatile uint32_t g_play_seq;                 /* el bucle lo sube en cada Play: empezar desde el paso 1 */
extern volatile int g_head;                          /* el audio: el paso que suena (-1: parado) */
extern int g_cursor, g_rec, g_mode, g_octave;        /* el bucle: cursor 0..31, grabando, modo, octava */

/* ---- las ruedas de sonido (DISENO.md 5): 0..100. El bucle las escribe; el audio las lee al golpear. --- */
enum { K_MATERIA, K_GOLPE, K_ALIENTO, K_INQUIETUD, NKNOBS };
extern volatile int g_knob[NKNOBS];
enum { MODE_GRID, MODE_INSTRUMENT };

/* ---- la pantalla (ui.c)----------------------------------------------------------------------- */
void ui_init(void);
void ui_draw(uint32_t now_ms, int parts, int *y0, int *y1);   /* dibuja las partes que cambiaron */
enum { UI_TOP = 1, UI_GRID = 2, UI_BOTTOM = 4, UI_ALL = 7 };
extern char g_toast[20];
extern uint32_t g_toast_until;
extern int g_debug, g_cpu_avg, g_cpu_max;            /* modo de depuración; CPU del audio en décimas de % */
