/* Moine: lo que comparten las partes del motor (no es parte de la cara pública). */
#pragma once
#include <stdint.h>
#include "moine.h"
#include "theme.h"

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
/* Una sola pantalla (DISENO.md 7, v1.5): el dibujo de scene.c. Su memoria (la lista de trazos y las franjas
 * del dibujante) vive en raster.c; ya no hay imagen de 16 colores de la pantalla del Grid. */
uint8_t *raster_tmp(void);                           /* una franja RGB de 8 bits para moine_band */
void dl_word(int mode);                              /* la palabra del recuadro: JAM (blanco), CUR o DRM (el color del theme) */
void dl_begin(void);
void dl_splash(int bar);                             /* la pantalla de entrada, con la barra de carga a bar píxeles; llena, en su sitio dice "press any button" */
void dl_ask(int sel);                                /* reiniciar: sel -1 "yes" iluminado, 1 "no", 0 ninguno */
#define SPLASH_BAR_W 72                              /* la barra: ancho, y sus filas */
#define SPLASH_BAR_Y 187
#define SPLASH_BAR_H 3
#define SPLASH_ASK_Y 182                             /* el texto que la sustituye, y lo que ocupa de alto */
#define SPLASH_ASK_H 12
void dl_poly(const float *xy, int n, float width, int r, int g, int b, float alpha);
void dl_disc(float cx, float cy, float rad, int r, int g, int b, float alpha);
void dl_arc(float cx, float cy, float rad, float a0, float a1, float width, int r, int g, int b);
#define DIAL_RAD 15.0f                               /* el arco de los relojes de mando: radio y grosor */
#define DIAL_W 2.6f
void dl_dial(int cx, int cy, int r, int g, int b);
typedef uint32_t __attribute__((may_alias)) word_t;  /* mirar 4 bytes de una vez */
void dl_glyph(int slot, int digit, int r, int g, int b);
void dl_label(int x, const char *s, int r, int g, int b);   /* cifras, '/' y 'T' con la letra del tempo, en su fila */
void dl_rect(float x0, float y0, float x1, float y1, int r, int g, int b);   /* relleno, bordes suavizados */
void dl_quiet(int on);                               /* 1: lo que sigue no cuenta para dl_rows (la tira de abajo) */
void dl_touch(int y0, int y1);                       /* estas filas cambiaron (lo quieto que cambia) */
void strip_draw(uint32_t now_ms);                    /* la tira de abajo (strip.c): recuadro y grid pequeño */
void dl_text57(int x, int y, const char *s, int r, int g, int b);
void dl_rows(int *y0, int *y1);                      /* las filas que ocupa lo dibujado (y1 < y0: nada) */
void raster_band(int y0, int rows, uint8_t *rgb);    /* rows <= RASTER_ROWS; RGB de 8 bits, solo de */
void raster_span(int r, int *xa, int *xb);           /* xa a xb en cada fila r: lo demás es negro y no se toca */
const uint8_t *ui_font57(char ch);                   /* la letra 5 x 7 de ui.c (para el modo de depuración) */

/* ---- las voces (voice.c): golpes que hacen sonar el resonador de Rings. Solo desde el audio. ---- */
#define NVOICES 3                                    /* DISENO.md 2 y 4.7 */
void voices_init(uint32_t sample_rate);
int voices_play(int note, int live);                 /* golpear una nota (live 1: directo, 0: patrón): 1 si suena
                                                      * (sin voz libre, corta la que empezó a sonar antes) */
void voices_release(int note);                       /* soltar una nota en directo (el roce se apaga) */
void voices_silence(void);
int voices_active(void);
int voices_sounding(int note);                       /* 1: alguna voz suena con esa nota */
void voices_render(float *l, float *r, float *tmp, uint32_t n);   /* SUMA n muestras en l y r; tmp: 3n */

/* ---- la batería (drums.c, DISENO.md 5.4): cuatro voces aparte. El bucle escribe g_drum_*; lo demás, el audio ---- */
enum { D_KICK, D_SNARE, D_HAT, D_PERC, NDRUMS };
#define DRUM_STEPS 16                                /* siempre, sea cual sea el largo de la melodía: caben en las teclas */
extern volatile int g_drum_sel;
extern volatile int g_drum_head;                     /* el audio: el paso de la batería que suena, 0..15 (-1: parado) */
void drums_init(uint32_t sample_rate);
void drums_default(void);
void drums_hit(int d);
void drums_silence(void);
void drums_render(float *l, float *r, uint32_t n);
/* ---- los efectos (botón FX, DISENO.md 5.3): cuánto, uno por rueda, 0..100. De momento solo hay uno, el de KNOB4 ---- */
#define NFX 4
#define FX_LEJOS 3                                   /* baja el volumen de las notas agudas (voice.c); las graves, igual */
#define FX_READY(k) ((k) == FX_LEJOS)
extern volatile int g_fx[NFX];

/* ---- el Grid (DISENO.md 4) --------------------------------------------------------------------
 * El bucle principal escribe el patrón y los mandos; el audio lleva el reloj y lee el patrón. Cada paso es
 * una palabra de 32 bits (se escribe y se lee de una vez, sin roturas): hasta 3 notas de 7 bits y cuántas. */
#define SEQ_STEPS 32
#define STEP_COUNT(w) ((int)((w) >> 24 & 3u))
#define STEP_NOTE(w, i) ((int)((w) >> (8 * (i)) & 0x7Fu))
extern volatile uint32_t g_step[SEQ_STEPS];
extern volatile uint8_t g_drum[DRUM_STEPS];          /* la batería: un bit por sonido */
extern volatile int g_len;                           /* 8, 16 o 32 */
extern volatile int g_bpm;                           /* 40..200 */
extern volatile int g_swing;                         /* 0..75 (%) */
extern volatile int g_playing;                       /* el bucle: 1 = Play */
extern volatile uint32_t g_play_seq;                 /* el bucle lo sube en cada Play: empezar desde el paso 1 */
extern volatile int g_head;                          /* el audio: el paso que suena (-1: parado) */
extern int g_cursor, g_mode, g_octave;               /* el bucle: cursor 0..31 (el fijo), modo (JAM/CUR), octava */
extern volatile int g_rec, g_follow, g_erase;        /* grabando en JAM; el cursor de JAM en marcha; REC mantenido
                                                      * con la cinta (v1.7: borra al paso) */
int cursor_view(void);                               /* el paso que enseña el cursor (en JAM en marcha, el cabezal) */

/* ---- las ruedas de sonido (DISENO.md 5): 0..100. El bucle las escribe; el audio las lee al golpear. --- */
enum { K_MATERIA, K_GOLPE, K_MANO, K_ESPACIO, NKNOBS };
#define NALL (NKNOBS + NDRUMS)                       /* las ruedas que se mueven solas (vaivén y LFO): las 4 del sonido y las 4 de la batería */
extern volatile int g_knob[NALL];
#define g_drum_knob (g_knob + NKNOBS)
#define KNOB_BASE (g_mode == MODE_DRM ? NKNOBS : 0)  /* la primera de las que mueven KNOB1-4: en DRM, las de la batería */
/* el vaivén de las ruedas (vaiven.c). El sonido y la pantalla leen knob_now, no g_knob */
float knob_now(int k);                               /* la rueda como suena ahora: donde está más su vaivén, 0..100 */
void vaiven_clear(void);
void vaiven_touch(int k, int from);                  /* el bucle: se ha girado */
void vaiven_listen(void);                            /* el audio: en cada bloque, */
void vaiven_step(int head);                          /* al empezar cada paso, */
void vaiven_glide(int step, int next, float t);      /* dentro de él, */
void vaiven_stop(void);                              /* y al parar */
int vaiven_get(int k, int step);                     /* SAVE */
void vaiven_set(int k, int step, int d);
int vaiven_range(int k, int *lo, int *hi);            /* la pantalla: 1 si se repite sola, y entre qué valores */
/* el LFO (lfo.c): mueve solas las ruedas, con prioridad sobre el vaivén */
#define LFO_DIVS 9                                   /* las subdivisiones, de lenta a rápida */
#define LFO_MAX 50                                   /* la cantidad: hasta +-50, la rueda entera */
enum { LFO_SOUND, LFO_DRUMS, NLFOS };                /* dos LFO, cada uno con lo suyo: el del sonido y el de la batería */
#define LFO_SEEN (g_mode == MODE_DRM ? LFO_DRUMS : LFO_SOUND)   /* el que mueve y enseña el botón LFO */
extern volatile int g_lfo_amt[NALL];                 /* 0..LFO_MAX (0: esa rueda, sin LFO) */
extern volatile int g_lfo_shape[NLFOS], g_lfo_div[NLFOS], g_lfo_phase[NLFOS];   /* 0 seno..100 cuadrado; 0..LFO_DIVS - 1; grados, 0..359 */
extern volatile float g_lfo_pos;
extern int g_page;                                   /* lo que mueven las ruedas: PAGE_SOUND, PAGE_LFO (botón LFO) o PAGE_FX (FX) */
enum { PAGE_SOUND, PAGE_LFO, PAGE_FX };
float lfo_wave(float u, int shape);
float lfo_turn(int g);
float lfo_knob(int k, float v);
int lfo_range(int k, int *lo, int *hi);
float lfo_live_ms(float slow);
void lfo_default(float sample_rate);
void lfo_play(void);
void lfo_step(int head);
void lfo_move(uint32_t n);
enum { MODE_JAM, MODE_CUR, MODE_DRM, NMODES };       /* DISENO.md 3: JAM toca; CUR escribe donde está el cursor; DRM, la batería */
#define DRUM_KNOBS (g_mode == MODE_DRM && g_page == PAGE_SOUND)   /* KNOB1-4 son los cuatro sonidos de la batería */
extern int g_theme;                                  /* los colores (theme.h): THEME_AZUL, THEME_ROSA */
#define THEME_R (THEMES[g_theme].c[0])               /* el color base: el de CUR, el swing y la batería */
#define THEME_G (THEMES[g_theme].c[1])
#define THEME_B (THEMES[g_theme].c[2])

/* ---- la pantalla (ui.c): de la lista de trazos a lo que se envía --------------------------------- */
void ui_init(void);
extern char g_toast[20];
extern uint32_t g_toast_until, g_saved_until;       /* g_saved_until: "SAVED" en pantalla (0: no) */
void dl_saved(void);                                 /* la palabra SAVED, arriba a la derecha */
extern int g_lcd, g_fps;                             /* depuración: % que gasta la pantalla y fotogramas por segundo (-1 sin dato) */
extern int g_debug, g_cpu_avg, g_cpu_max, g_battery;   /* g_battery: 0..3 (llena), 4 USB, -1 sin dato */            /* modo de depuración; CPU del audio en décimas de % */
