/* Moine: el vaivén de las ruedas de sonido (KNOB1-4; DISENO.md 5.1) y de las de la batería (KNOB1-4 en DRM). UNA sola
 * pieza para las ocho: los ajustes están aquí arriba y valen para todas. Las del sonido dan la vuelta con el largo del patrón; las
 * de la batería, con sus 16 pasos. Cada rueda lleva su cuenta aparte: tocar una no toca el vaivén de las demás.
 *
 * Donde se deja la rueda, manda; el ir y volver se repite en cada vuelta. Con el patrón en marcha, el primer movimiento
 * empieza a escuchar una vuelta; mientras, suena la mano. Al acabar queda, por paso, cuánto se alejó del camino entre donde
 * estaba (a) y donde se dejó (g_knob): llevar la rueda a un sitio y dejarla no deja nada; ir y volver, sí. Suena g_knob más
 * ese desvío, en línea recta de paso a paso: sin saltos, tampoco al volver al paso 1. Tocar la rueda en marcha empieza de
 * nuevo; con el patrón parado solo cambia el punto de apoyo.
 *
 * El bucle principal escribe g_knob, from y touch (vaiven_touch); lo demás, el audio. El sonido y la pantalla leen siempre
 * knob_now(k), nunca g_knob. */
#include "internal.h"

/* ---- los ajustes, para todas las ruedas ------------------------------------------------------------------------ */
#define VAIVEN_QUIET 2                               /* si al acabar la vuelta aún se está moviendo, espera estos pasos */
#define VAIVEN_MIN 6                                 /* un desvío menor (3 clics) no es un vaivén: es afinar */

typedef struct {
    volatile int8_t loop[SEQ_STEPS];                 /* el desvío de cada paso, -100..100 (lo guarda SAVE) */
    volatile float dev;                              /* el de este momento (0: parado, o mientras se toca) */
    volatile uint32_t touch;                         /* sube con cada movimiento de la rueda */
    volatile int from;                               /* dónde estaba antes de ese movimiento */
    uint32_t seen;                                   /* el último touch visto */
    int hand, count, quiet, a;                       /* escuchando; pasos escuchados; pasos sin tocar; de dónde salió */
    uint32_t mask;                                   /* los pasos escuchados */
    uint8_t rec[SEQ_STEPS];
} vaiven_t;
static vaiven_t vv[NALL];

static int turn(int k) { return k < NKNOBS ? g_len : DRUM_STEPS; }   /* los pasos de su vuelta */

float knob_now(int k) { return lfo_knob(k, m_clampf((float)g_knob[k] + vv[k].dev, 0.0f, 100.0f)); }   /* (el LFO manda) */

int vaiven_get(int k, int step) { return vv[k].loop[step]; }
void vaiven_set(int k, int step, int d) { vv[k].loop[step] = (int8_t)d; }

int vaiven_range(int k, int *lo, int *hi)            /* de dónde a dónde va sola, con el sitio donde se dejó dentro */
{
    int b = g_knob[k], n = turn(k), i, some = 0;
    *lo = *hi = b;
    if (vv[k].hand)
        return 0;                                    /* aún escuchando: no se repite nada */
    for (i = 0; i < n; i++) {
        int d = vv[k].loop[i], v = b + d;
        some |= d;
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (v < *lo) *lo = v;
        if (v > *hi) *hi = v;
    }
    return some != 0;
}

static void forget(vaiven_t *v)
{
    int i;
    for (i = 0; i < SEQ_STEPS; i++)
        v->loop[i] = 0;
}

void vaiven_clear(void)                              /* al encender y al cargar: ninguna rueda se mueve sola */
{
    int k;
    for (k = 0; k < NALL; k++) {
        forget(&vv[k]);
        vv[k].dev = 0.0f;
        vv[k].hand = 0;
        vv[k].seen = vv[k].touch;
    }
}

void vaiven_touch(int k, int from)                   /* el bucle: la rueda se ha movido (g_knob ya tiene el valor nuevo) */
{
    vv[k].from = from;
    vv[k].touch = vv[k].touch + 1u;
    vv[k].dev = 0.0f;
}

static void commit(int k)                            /* se acabó de escuchar: el vaivén, si lo hay */
{
    vaiven_t *v = &vv[k];
    int b = g_knob[k], lo = v->a < b ? v->a : b, hi = v->a < b ? b : v->a, i, big = 0;
    for (i = 0; i < SEQ_STEPS; i++) {
        int x = v->rec[i], d = !(v->mask >> i & 1u) ? 0 : x > hi ? x - hi : x < lo ? x - lo : 0;
        v->loop[i] = (int8_t)d;
        if (d >= VAIVEN_MIN || d <= -VAIVEN_MIN)
            big = 1;
    }
    if (!big)
        forget(v);
    v->hand = 0;
}

void vaiven_listen(void)                             /* el audio, en cada bloque: ¿se ha movido alguna? */
{
    int k;
    for (k = 0; k < NALL; k++) {
        vaiven_t *v = &vv[k];
        if (v->touch == v->seen)
            continue;
        v->seen = v->touch;
        if (!g_playing)
            continue;                                /* parado: solo cambia el punto de apoyo */
        v->quiet = 0;
        v->dev = 0.0f;
        if (v->hand)
            continue;
        v->hand = 1;
        v->count = 0;
        v->mask = 0u;
        v->a = v->from;
        forget(v);
    }
}

void vaiven_step(int seq_head)                       /* empieza un paso (el de la batería, g_drum_head) */
{
    int k;
    for (k = 0; k < NALL; k++) {
        vaiven_t *v = &vv[k];
        int head = k < NKNOBS ? seq_head : g_drum_head, n = turn(k);
        if (v->hand) {
            if (v->count >= n && v->mask >> head & 1u)
                v->a = v->rec[head];                 /* más de una vuelta sin parar: vale la última */
            v->rec[head] = (uint8_t)g_knob[k];
            v->mask |= 1u << head;
            v->count++;
            if (v->count >= n && v->quiet >= VAIVEN_QUIET)
                commit(k);
            v->quiet++;
        }
        v->dev = v->hand ? 0.0f : (float)v->loop[head];
    }
}

void vaiven_glide(int step, int next, float t)       /* dentro del paso (t, 0..1): hacia el desvío del siguiente */
{
    int k, dh = g_drum_head < 0 ? 0 : g_drum_head;
    for (k = 0; k < NALL; k++)
        if (!vv[k].hand) {
            int i = k < NKNOBS ? step : dh, j = k < NKNOBS ? next : (dh + 1) % DRUM_STEPS;
            float a = (float)vv[k].loop[i];
            vv[k].dev = a + ((float)vv[k].loop[j] - a) * t;
        }
}

void vaiven_stop(void)                               /* el patrón se para (o vuelve a empezar): queda lo hecho hasta aquí */
{
    int k;
    for (k = 0; k < NALL; k++) {
        if (vv[k].hand)
            commit(k);
        vv[k].dev = 0.0f;
    }
}
