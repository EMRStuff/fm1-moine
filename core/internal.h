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

#define M_PI_F 3.14159265f
static inline float m_floorf(float x)
{
    float i = (float)(int32_t)x;
    return i > x ? i - 1.0f : i;
}
static inline float m_sinf(float x)                  /* seno sin libc, error ~4e-7 en todo el rango */
{
    float k = m_floorf(x * 0.15915494f + 0.5f), x2;
    x = (x - k * 6.28125f) - k * 0.0019353072f;      /* x - k·2π en dos partes (6,28125 es exacto en float) */
    if (x > 1.5707964f) x = M_PI_F - x;
    else if (x < -1.5707964f) x = -M_PI_F - x;
    x2 = x * x;
    return x * (1.0f + x2 * (-1.6666667e-1f + x2 * (8.3333333e-3f + x2 * (-1.9841270e-4f +
           x2 * (2.7557319e-6f - x2 * 2.5052108e-8f)))));
}
static inline float m_cosf(float x) { return m_sinf(x + 1.5707964f); }
static inline float m_log2_fine(float x)             /* log2 de x > 0, error ~1e-5 (la pantalla) */
{
    union { float f; uint32_t u; } v;
    float m, e, t;
    v.f = x;
    e = (float)((int32_t)((v.u >> 23) & 255u) - 127);
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;         /* mantisa en [1, 2) */
    m = v.f;
    if (m > 1.41421356f) { m *= 0.5f; e += 1.0f; }    /* en [0,707, 1,414) */
    t = (m - 1.0f) / (m + 1.0f);                     /* ln m = 2 atanh t */
    m = t * t;
    return e + t * (2.8853901f + m * (0.9617967f + m * (0.5770780f + m * 0.4121985f)));
}
static inline float m_powf(float b, float p) { return b > 0.0f ? m_exp2f(p * m_log2_fine(b)) : 0.0f; }

/* ---- la pantalla de Instrumento (scene.c, el dibujo de docs/referencia/pantalla-v16.html) y el dibujante
 * de trazos con suavizado (raster.c) -------------------------------------------------------------- */
void scene_init(uint32_t now_ms);                    /* el estado de partida (como al cargar la referencia) */
int scene_draw(uint32_t now_ms, int visible);        /* draw(): 1 si hay fotograma nuevo (cada 40 ms) */
void scene_render_now(uint32_t now_ms);              /* volver a dibujar sin avanzar el tiempo */
void scene_knob_exact(int k, float pct);             /* para pruebas: una rueda a un valor con decimales */
void scene_play(int note, int velocity, uint32_t now_ms);   /* play(n, k, now): una nota empieza a sonar */
void scene_seed(uint32_t seed);                      /* la semilla de Math.random (capturas repetibles) */
/* Qué registro (n de play) le toca a cada nota MIDI, ya con la octava: < SCENE_REG_MID grave (1),
 * < SCENE_REG_HIGH media (2), el resto aguda (3). Propuesta de la ORDEN 2: fácil de cambiar aquí. */
#define SCENE_REG_MID 60
#define SCENE_REG_HIGH 72
int scene_rows(int *y0, int *y1);                    /* las filas que tocó este fotograma o el anterior */

#define RASTER_ROWS 20                               /* el dibujante trabaja por franjas de 20 filas */
/* La memoria de la pantalla, compartida: en el Grid es su imagen de 16 colores (ui.c); en Instrumento, la
 * lista de trazos y las franjas del dibujante (raster.c). Nunca hacen falta las dos a la vez: al volver al
 * Grid se redibuja entero. */
typedef union { uint8_t fb[MOINE_W * MOINE_H]; float align; } screen_mem_t;
extern screen_mem_t g_screen;
uint8_t *raster_tmp(void);                           /* una franja RGB de 8 bits para moine_band (en g_screen) */
void dl_begin(void);
void dl_poly(const float *xy, int n, float width, int r, int g, int b, float alpha);
void dl_disc(float cx, float cy, float rad, int r, int g, int b, float alpha);
void dl_arc(float cx, float cy, float rad, float a0, float a1, float width, int r, int g, int b);
void dl_glyph(int slot, int digit, int r, int g, int b);
void dl_text57(int x, int y, const char *s, int r, int g, int b);
void dl_rows(int *y0, int *y1);                      /* las filas que ocupa lo dibujado (y1 < y0: nada) */
void raster_band(int y0, int rows, uint8_t *rgb);    /* rows <= RASTER_ROWS; RGB de 8 bits, solo de */
void raster_span(int r, int *xa, int *xb);           /* xa a xb en cada fila r: lo demás es negro y no se toca */
const uint8_t *ui_font57(char ch);                   /* la letra 5 x 7 de ui.c (para el modo de depuración) */

/* ---- las voces (voice.c): golpes que hacen sonar el resonador de Rings. Solo desde el audio. ---- */
#define NVOICES 3                                    /* DISENO.md 2 y 4.7 */
void voices_init(uint32_t sample_rate);
void voices_play(int note, int live);                /* golpear una nota (live 1: directo, 0: patrón) */
void voices_release(int note);                       /* soltar una nota en directo (el roce se apaga) */
void voices_silence(void);
int voices_active(void);
int voices_sympathetic(void);                         /* 1: las cuerdas simpáticas suenan (gastan) */
void voices_render(float *l, float *r, float *tmp, uint32_t n);   /* SUMA n muestras en l y r; tmp: 3n */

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
enum { K_MATERIA, K_GOLPE, K_MANO, K_BRASA, NKNOBS };
extern volatile int g_knob[NKNOBS];
enum { MODE_GRID, MODE_INSTRUMENT };

/* ---- la pantalla (ui.c)----------------------------------------------------------------------- */
void ui_init(void);
void ui_draw(uint32_t now_ms, int parts, int *y0, int *y1);   /* dibuja las partes que cambiaron */
enum { UI_TOP = 1, UI_GRID = 2, UI_BOTTOM = 4, UI_ALL = 7 };
extern char g_toast[20];
extern uint32_t g_toast_until;
extern int g_debug, g_cpu_avg, g_cpu_max;            /* modo de depuración; CPU del audio en décimas de % */
