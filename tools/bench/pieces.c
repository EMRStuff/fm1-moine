/* Lo que gastaría cada pieza nueva de DISENO.md v1.4, medida POR SEPARADO en el PC (tools/bench_pieces.sh).
 * Ninguna de estas piezas suena todavía en Moine: aquí solo se mide cuánto costarían.
 *
 * Cada línea:  PIEZA us_por_bloque bytes_de_RAM
 *   - us_por_bloque: lo que AÑADE la pieza a un bloque de 256 muestras, en el peor caso (todo sonando);
 *   - bytes_de_RAM: la memoria que necesita (lo que ocuparía en el aparato; aquí, sizeof).
 * Los microsegundos son de este PC: tools/bench_pieces.sh los compara con h1 medido en el mismo PC. */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef __SSE2__
#include <pmmintrin.h>
#endif
#include "../../core/internal.h"
#include "../../core/rings.h"
#include "../../core/plaits.h"
#include "../../core/rings_string.h"

#define BLOCK 256u
#define RUNS 7
#define BLOCKS 400
#define SR 44100.0f
#define MODES 16                                    /* los de cada voz de objeto hoy (voice.c) */

static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}
static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

/* ---- el material de prueba ----------------------------------------------------------------------- */
static float in_buf[BLOCK], out_l[BLOCK], out_r[BLOCK];
static rings_resonator_t res[NVOICES];
static rings_string_t str[NVOICES + 3];             /* 3 voces de cuerda + hasta 3 simpáticas */
static volatile float sink;
static int counter;

static void excite(void)                             /* un golpe cada 16 bloques; si no, silencio */
{
    uint32_t i;
    int hit = (counter++ % 16) == 0;
    for (i = 0; i < BLOCK; i++)
        in_buf[i] = hit && i < 64 ? 2.0f * plaits_random_float() - 1.0f : 0.0f;
}
static void clear_out(void)
{
    uint32_t i;
    for (i = 0; i < BLOCK; i++)
        out_l[i] = out_r[i] = 0.0f;
}
static void drain(void)
{
    sink += out_l[0] + out_r[BLOCK - 1];
}

static void setup_objects(void)
{
    int v;
    for (v = 0; v < NVOICES; v++) {
        rings_resonator_init(&res[v]);
        rings_resonator_set_resolution(&res[v], MODES);
        res[v].frequency = 440.0f * m_exp2f((float)(v * 4 - 12) / 12.0f) / SR;   /* La3, Do#4, Fa4 */
        res[v].structure = 0.5f;
        res[v].brightness = 0.5f;
        res[v].damping = 0.8f;
        res[v].position = 0.3f;
        rings_resonator_update(&res[v]);
    }
}
static void setup_strings(void)
{
    int v;
    for (v = 0; v < NVOICES + 3; v++) {
        rings_string_init(&str[v], 1, SR);
        str[v].frequency = 110.0f * m_exp2f((float)(v * 5) / 12.0f) / SR;
        str[v].damping = 0.8f;
        str[v].brightness = 0.6f;
        str[v].dispersion = 0.4f;
        str[v].position = 0.3f;
    }
}

/* ---- lo que se mide ------------------------------------------------------------------------------ */
/* el objeto de hoy (mono): 3 voces x 16 modos (sin el ruido ni el chasquido: solo el resonador) */
static void objects_mono(void)
{
    int v;
    excite();
    clear_out();
    for (v = 0; v < NVOICES; v++)
        rings_resonator_process(&res[v], in_buf, out_l, out_l, BLOCK);   /* (impares y pares juntos: mono) */
    drain();
}

/* el objeto en estéreo (el truco de Rings): los modos pares a un lado y los impares al otro */
static void objects_stereo(void)
{
    int v;
    excite();
    clear_out();
    for (v = 0; v < NVOICES; v++) {
        rings_resonator_t *r = &res[v];
        int32_t b;
        for (b = 0; b < r->num_modes; b += RINGS_BATCH) {
            uint32_t i;
            RINGS_BATCH_LOAD(r, b);
            for (i = 0; i < BLOCK; i++) {
                float e = 0.0f, o = 0.0f, x = in_buf[i];
                RINGS_MODE_STEP(x, e, 0);
                RINGS_MODE_STEP(x, o, 1);
                RINGS_MODE_STEP(x, e, 2);
                RINGS_MODE_STEP(x, o, 3);
                out_l[i] += e;
                out_r[i] += o;
            }
            RINGS_BATCH_SAVE(r, b);
        }
    }
    drain();
}

/* el final en estéreo: el limitador y la salida para dos canales en vez de uno (lo que se duplica) */
static float lim_peak = 0.5f;
static int32_t lr[2 * BLOCK];
static void output_mono(void)
{
    uint32_t i;
    for (i = 0; i < BLOCK; i++) {
        float s = out_l[i] * 0.7f, a = (s < 0.0f ? -s : s) * (1.0f / 0.89f);
        if (a > lim_peak) lim_peak = a; else lim_peak += 0.00002f * (a - lim_peak);
        if (lim_peak > 1.0f) s /= lim_peak;
        lr[2 * i] = lr[2 * i + 1] = (int32_t)(s * 8388607.0f);
    }
    sink += (float)lr[3];
}
static void output_stereo(void)
{
    uint32_t i;
    for (i = 0; i < BLOCK; i++) {
        float l = out_l[i] * 0.7f, r = out_r[i] * 0.7f;
        float a = (l < 0.0f ? -l : l), b = (r < 0.0f ? -r : r);
        a = (a > b ? a : b) * (1.0f / 0.89f);        /* un solo limitador para los dos lados (no mueve la imagen) */
        if (a > lim_peak) lim_peak = a; else lim_peak += 0.00002f * (a - lim_peak);
        if (lim_peak > 1.0f) { l /= lim_peak; r /= lim_peak; }
        lr[2 * i] = (int32_t)(l * 8388607.0f);
        lr[2 * i + 1] = (int32_t)(r * 8388607.0f);
    }
    sink += (float)lr[3];
}

/* notas vivas: recalcular los filtros de las 3 voces (rings_resonator_update) una vez */
static void live_update(void)
{
    int v;
    for (v = 0; v < NVOICES; v++) {
        res[v].structure += 0.0001f;                 /* (que cambie algo, como al girar una rueda) */
        if (res[v].structure > 0.9f) res[v].structure = 0.3f;
        res[v].brightness *= 0.999f;                 /* el brillo que cae en la cola */
        rings_resonator_update(&res[v]);
    }
    sink += res[0].gh[0];
}

/* la cuerda: 3 voces con dispersión (el peor caso), con su salida "aux" para el estéreo */
static void strings_voices(void)
{
    int v;
    excite();
    clear_out();
    for (v = 0; v < NVOICES; v++)
        rings_string_process(&str[v], in_buf, out_l, out_r, BLOCK);
    drain();
}

/* las cuerdas simpáticas: n cuerdas que escuchan la mezcla (en el peor caso, todas suenan) */
static int n_symp;
static void strings_sympathetic(void)
{
    int v;
    excite();
    clear_out();
    for (v = 0; v < n_symp; v++)
        rings_string_process(&str[NVOICES + v], in_buf, out_l, out_r, BLOCK);
    drain();
}

/* las cuerdas simpáticas BARATAS (propuesta del diseñador de sonido, 21/12/2026): 2 cuerdas compartidas
 * hechas como un eco corto con realimentación y un filtro suave en el bucle (sin la dispersión de Rings),
 * a media velocidad (22 050 Hz). Afinadas a la nota más grave que suena y a su quinta; se reafinan solo
 * cuando cambian las notas (aquí, para el peor caso, en cada bloque). En Moine solo funcionarían con
 * Brasa > 60 % y con algo sonando: aquí se mide el peor caso, siempre activas. */
#define CHEAP_LEN 1024                               /* a 22 050 Hz: notas de hasta ~22 Hz */
typedef struct {
    float line[CHEAP_LEN];
    float delay, lp;
    int32_t w;
} cheap_string_t;
static cheap_string_t cheap[2];
static float cheap_prev[2];

static void cheap_tune(float lowest_hz)              /* la nota más grave y su quinta */
{
    cheap[0].delay = (0.5f * SR) / lowest_hz;
    cheap[1].delay = (0.5f * SR) / (lowest_hz * 1.5f);
}
static float cheap_step(cheap_string_t *c, float x)
{
    float rp = (float)c->w - c->delay, f, d, y;
    int32_t i0, i1;
    if (rp < 0.0f) rp += (float)CHEAP_LEN;
    i0 = (int32_t)rp;
    f = rp - (float)i0;
    i1 = i0 + 1 < CHEAP_LEN ? i0 + 1 : 0;
    d = c->line[i0] + f * (c->line[i1] - c->line[i0]);   /* eco con afinación fina (interpolado) */
    c->lp += 0.45f * (d - c->lp);                         /* el filtro suave del bucle */
    y = x + 0.96f * c->lp;                                /* realimentación */
    c->line[c->w] = y;
    if (++c->w >= CHEAP_LEN) c->w = 0;
    return y;
}
static void sympathetic_cheap(void)
{
    uint32_t i;
    excite();
    clear_out();
    cheap_tune(110.0f);
    for (i = 0; i < BLOCK; i += 2) {                     /* media velocidad: una muestra de cada dos */
        float x = 0.05f * (in_buf[i] + in_buf[i + 1]);    /* lo que suena, poco, como excitación */
        float a = cheap_step(&cheap[0], x), b = cheap_step(&cheap[1], x);
        out_l[i] += 0.5f * (cheap_prev[0] + a);           /* de vuelta a velocidad entera, interpolando */
        out_r[i] += 0.5f * (cheap_prev[1] + b);
        out_l[i + 1] += a;
        out_r[i + 1] += b;
        cheap_prev[0] = a;
        cheap_prev[1] = b;
    }
    drain();
}

static double measure(void (*fn)(void))
{
    double avg[RUNS];
    int r, b;
    for (b = 0; b < 40; b++)
        fn();
    for (r = 0; r < RUNS; r++) {
        double t0 = now_us();
        for (b = 0; b < BLOCKS; b++)
            fn();
        avg[r] = (now_us() - t0) / BLOCKS;
    }
    qsort(avg, RUNS, sizeof avg[0], cmp);
    return avg[RUNS / 2];
}

int main(void)
{
    double mono, stereo, out_m, out_s, upd, strv, symp2, symp3, cheap2;
#ifdef __SSE2__
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
    setup_objects();
    setup_strings();

    mono = measure(objects_mono);
    stereo = measure(objects_stereo);
    out_m = measure(output_mono);
    out_s = measure(output_stereo);
    upd = measure(live_update);                      /* una vez: luego se reparte por bloque */
    strv = measure(strings_voices);
    n_symp = 2;
    symp2 = measure(strings_sympathetic);
    n_symp = 3;
    symp3 = measure(strings_sympathetic);
    cheap2 = measure(sympathetic_cheap);

    /* lo que AÑADE cada pieza por bloque de 256 (5,8 ms) */
    printf("objeto_3voces %.3f %u\n", mono, (unsigned)(NVOICES * sizeof(rings_resonator_t)));
    printf("estereo %.3f 0\n", (stereo - mono) + (out_s - out_m));
    printf("vivas_20ms %.3f 0\n", upd * (256.0 / (0.020 * SR)));
    printf("vivas_40ms %.3f 0\n", upd * (256.0 / (0.040 * SR)));
    printf("cuerda_3voces %.3f %u\n", strv - mono, (unsigned)(NVOICES * sizeof(rings_string_t)));
    printf("cuerda_3voces_total %.3f 0\n", strv);
    printf("simpaticas_2 %.3f %u\n", symp2, (unsigned)(2 * sizeof(rings_string_t)));
    printf("simpaticas_3 %.3f %u\n", symp3, (unsigned)(3 * sizeof(rings_string_t)));
    printf("simpaticas_baratas_2 %.3f %u\n", cheap2, (unsigned)sizeof(cheap));
    return sink == 12345.0f;
}
