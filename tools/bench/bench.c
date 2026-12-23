/* Prueba de velocidad del audio en el PC: cuánto tarda un bloque de 256 frames (5,8 ms de sonido, lo
 * que el FM-1 pide cada vez) con todas las voces sonando. Se compila dos veces (tools/bench.sh):
 *   -DBENCH_MOINE   el motor de Moine (core/)
 *   -DBENCH_H1      el motor de h1 como referencia (el mismo número de voces: 8), un instrumento a la vez
 * Escribe una línea por medida:  NOMBRE us_medio us_peor
 * Los microsegundos son del PC, no del FM-1: lo que vale es la comparación con h1 en la misma máquina. */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef __SSE2__
#include <pmmintrin.h>
#endif

#define BLOCK 256u
#define RUNS 7
#define BLOCKS 400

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

#ifdef BENCH_MOINE
#include "../../core/moine.h"
#define NINST 1
static void setup(int inst)
{
    int k;
    (void)inst;
    moine_init(44100);
    moine_button(9, 1);                          /* SEQ -> JAM: las teclas solo suenan (al encender, SEQ) */
    moine_button(9, 0);
    moine_master(MOINE_MASTER_MAX);
    for (k = 0; k < 8; k++)
        moine_key(k * 3, 1, 127);                /* 8 teclas: todas las voces que tenga Moine (3) */
#ifdef BENCH_CUERDA
    moine_encoder(MOINE_ENC_K1, -10);            /* KNOB1 en la cuerda (Materia 10 %): las 3 voces, cuerdas */
#endif
#ifdef BENCH_CRISTAL
    moine_encoder(MOINE_ENC_K1, 1000);           /* KNOB1 al máximo (cristal puro): el paso bajo del cristal */
#endif
#ifdef BENCH_MANO_MAX
    moine_encoder(MOINE_ENC_K3, 1000);           /* KNOB3 al máximo: Mano en redoble (fusas) */
#endif
#ifdef BENCH_K4_MAX
    moine_encoder(MOINE_ENC_K4, 1000);           /* KNOB4 al máximo (las chispas a tope): tools/bench_pieces.sh */
#endif
}
static void render(int *lr)                      /* el peor caso: las voces siempre sonando (descansan en */
{                                                /* silencio, así que se vuelven a golpear cada 16 bloques) */
    static int n;
    if (++n % 16 == 0) {
        int k;
        for (k = 0; k < 8; k++) {
            moine_key(k * 3, 0, 0);
            moine_key(k * 3, 1, 127);
        }
    }
    moine_render(lr, BLOCK, 4096u);
}
static const char *name(int inst) { (void)inst; return "moine"; }
static int voices(void) { return moine_voices_active(); }   /* las 3: el resonador calcula sus modos siempre */
#endif

#ifdef BENCH_H1
#include "h1.h"
#define NINST h1_instrument_count()
static void setup(int inst)
{
    static int lr[BLOCK * 2];
    unsigned t;
    int k;
    for (k = 0; k < 8; k++)                      /* las del instrumento anterior, sueltas */
        h1_key(k * 3, 0);
    h1_init(44100);
    for (t = 0; t < 60; t++) {                   /* el cambio de instrumento pasa en h1_frame: 1 s de fotogramas */
        if (t == 5)
            h1_encoder(H1_ENC_PRESET, inst - h1_instrument());
        h1_render(lr, BLOCK);
        h1_frame(t * 17u);
    }
    for (k = 0; k < 8; k++)
        h1_key(k * 3, 1);
    h1_frame(t * 17u);
}
static void render(int *lr) { h1_render(lr, BLOCK); }
static const char *name(int inst) { return h1_instrument_name(inst); }
static int voices(void) { return (int)h1_voices_active(); }
#endif

int main(void)
{
    static int lr[BLOCK * 2];
    int inst, r, b;
#ifdef __SSE2__
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);           /* como el FM-1: los números diminutos no cuestan */
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
    for (inst = 0; inst < NINST; inst++) {
        double avg[RUNS], worst = 0.0;
        setup(inst);
        for (b = 0; b < 40; b++)                          /* calentar: las notas ya en marcha */
            render(lr);
        for (r = 0; r < RUNS; r++) {
            double t0 = now_us(), sum = 0.0;
            for (b = 0; b < BLOCKS; b++) {
                double t1 = now_us(), d;
                render(lr);
                d = now_us() - t1;
                if (d > worst && r > 0) worst = d;
                sum += d;
            }
            (void)t0;
            avg[r] = sum / BLOCKS;
        }
        qsort(avg, RUNS, sizeof avg[0], cmp);
        printf("%s %.2f %.2f %d\n", name(inst), avg[RUNS / 2], worst, voices());
    }
    return 0;
}
