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

#define SINE_BITS 10
#define SINE_N (1 << SINE_BITS)
extern float g_sine[SINE_N + 1];                     /* un ciclo, con el primero repetido al final */
static inline float m_sin_phase(uint32_t ph)         /* ph: un ciclo = 2^32 */
{
    uint32_t i = ph >> (32 - SINE_BITS);
    float fr = (float)(ph & ((1u << (32 - SINE_BITS)) - 1u)) * (1.0f / (float)(1u << (32 - SINE_BITS)));
    return g_sine[i] + (g_sine[i + 1] - g_sine[i]) * fr;
}

/* ---- el sonido (synth.c) ---------------------------------------------------------------------- */
#define NVOICES 8
#define NRATIOS 8
extern const float RATIO[NRATIOS];
extern const char *const RATIO_NAME[NRATIOS];

void synth_init(uint32_t sample_rate);
void synth_note_on(int note, int velocity);
void synth_note_off(int note);
void synth_all_off(void);
void synth_render(int32_t *lr, uint32_t n);
int synth_voices_active(void);
#define SCOPE_N 512
extern float g_scope[SCOPE_N];                       /* la salida reciente, para dibujarla */
extern volatile uint32_t g_scope_at;

/* ---- los ajustes (moine.c) --------------------------------------------------------------------
 * Solo el bucle principal los escribe; el audio solo los lee (enteros de 32 bits: sin roturas). */
typedef struct {
    uint32_t magic;
    int8_t preset, ratio, octave, rsv;
    uint8_t knob[MOINE_NKNOBS];                      /* 0..127: BRILLO, CAIDA, ATAQUE, SOLTAR */
} moine_set_t;
extern moine_set_t g_set;
extern const char *const KNOB_NAME[MOINE_NKNOBS];

/* ---- la pantalla (ui.c) ----------------------------------------------------------------------- */
void ui_init(void);
void ui_draw(uint32_t now_ms);
extern int g_last_knob;                              /* la rueda girada hace poco (-1 ninguna) */
extern uint32_t g_last_knob_ms;
extern char g_toast[20];
extern uint32_t g_toast_until;
extern int g_debug, g_cpu_avg, g_cpu_max;            /* modo de depuración; CPU del audio en décimas de % */
