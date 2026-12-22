/* Cuánto gasta la pantalla en el PC (tools/bench_screen.sh): un fotograma entero = mover el
 * dibujo (scene_draw: la cámara y la lista de trazos) + dibujar las 12 franjas de 20 filas en RGB565
 * (moine_band), con Materia en varios puntos. Se compara con el audio de Moine en el mismo PC: lo que gasta
 * la pantalla en un segundo (25 fotogramas) frente a lo que gasta el audio en un segundo.
 * Escribe:  NOMBRE us_por_fotograma */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef __SSE2__
#include <pmmintrin.h>
#endif
#include "../../core/moine.h"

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

int main(void)
{
    static uint16_t band[240 * 20];
    static int32_t lr[512];
    static const float MAT[] = {0.0f, 30.0f, 55.0f, 100.0f};
    uint32_t t = 0;
    int m, r, f, k;
#ifdef __SSE2__
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
    moine_init(44100);
                                                     /* (al encender ya está en SEQ) */
    /* la tira de abajo en su peor caso (DISENO.md 4.8): 32 pasos con 3 notas cada uno (3 puntitos en cada
     * casilla y 3 nombres de nota), y el patrón sonando (el cabezal iluminado) */
    moine_button(4, 1); moine_button(4, 0);          /* EDIT: 16 -> 32 */
    for (f = 0; f < 32; f++) {
        moine_key(7, 1, 127); moine_key(11, 1, 127); moine_key(14, 1, 127);
        moine_key(7, 0, 0); moine_key(11, 0, 0); moine_key(14, 0, 0);
        moine_encoder(2, 1);                         /* PRESETS: el cursor, paso a paso (vuelve al 1) */
    }
    moine_button(10, 1); moine_button(10, 0);        /* PLAY */
    for (f = 0; f < 40; f++)
        moine_render(lr, 256, 4096u);
    moine_frame(t += 40);                            /* (las notas que han sonado: fuera de la pantalla) */
    for (m = 0; m < 4; m++) {
        double avg[7];
        moine_knob_exact(0, MAT[m]);
        moine_scene_reset();
        for (f = 0; f < 30; f++)
            moine_frame(t += 40);
        for (r = 0; r < 7; r++) {
            double t0 = now_us();
            for (f = 0; f < 50; f++) {
                moine_frame(t += 40);
                for (k = 0; k < 12; k++)
                    moine_band(k * 20, 20, band);
            }
            avg[r] = (now_us() - t0) / 50.0;
        }
        qsort(avg, 7, sizeof avg[0], cmp);
        printf("pantalla_materia_%d %.2f\n", (int)MAT[m], avg[3]);
    }
    for (m = 0; m < 4; m++) {                        /* ORDEN 2: 3 notas sonando a la vez todo el rato */
        double avg[7], worst = 0.0;
        moine_knob_exact(0, MAT[m]);
        moine_scene_reset();
        for (f = 0; f < 30; f++)
            moine_frame(t += 40);
        for (r = 0; r < 7; r++) {
            double sum = 0.0;
            for (f = 0; f < 50; f++) {
                double t0;
                if (f % 12 == 0) {                   /* un acorde de 3 cada 0,48 s: siempre hay 3 vivas */
                    moine_scene_note(50, 127);
                    moine_scene_note(65, 127);
                    moine_scene_note(80, 127);
                }
                t0 = now_us();
                moine_frame(t += 40);
                for (k = 0; k < 12; k++)
                    moine_band(k * 20, 20, band);
                t0 = now_us() - t0;
                sum += t0;
                if (t0 > worst && r > 0) worst = t0;
            }
            avg[r] = sum / 50.0;
        }
        qsort(avg, 7, sizeof avg[0], cmp);
        printf("tres_notas_materia_%d %.2f\n", (int)MAT[m], avg[3]);
        printf("tres_notas_peor_materia_%d %.2f\n", (int)MAT[m], worst);
    }
    {                                                /* el audio de Moine: 3 voces sonando, como tools/bench.sh */
        double avg[7];
        moine_button(10, 1); moine_button(10, 0);    /* STOP y JAM: aquí solo las teclas, sonando */
        moine_button(9, 1); moine_button(9, 0);
        for (k = 0; k < 8; k++)
            moine_key(k * 3, 1, 127);
        for (r = 0; r < 7; r++) {
            double t0 = now_us();
            for (f = 0; f < 400; f++) {
                if (f % 16 == 0)
                    for (k = 0; k < 8; k++) { moine_key(k * 3, 0, 0); moine_key(k * 3, 1, 127); }
                moine_render(lr, 256, 4096u);
            }
            avg[r] = (now_us() - t0) / 400.0;
        }
        qsort(avg, 7, sizeof avg[0], cmp);
        printf("audio_bloque %.2f\n", avg[3]);
    }
    return 0;
}
