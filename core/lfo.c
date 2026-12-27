/* Moine: el LFO (DISENO.md 5.2): una onda que mueve sola las ruedas KNOB1-4. Una sola onda para las cuatro (forma, subdivisión
 * y fase) y una cantidad para cada rueda. Con cantidad, el LFO manda sobre el vaivén de esa rueda, que espera sin borrarse.
 *
 * La rueda es el centro y la cantidad, lo que se aleja a cada lado: 40 y 20, de 20 a 60. Si no cabe, el centro se corre lo
 * justo (10 y 20: de 0 a 40): la onda nunca se recorta.
 *
 * El bucle principal escribe g_lfo_*; lo demás, el audio. El sonido y la pantalla leen knob_now (vaiven.c), que pide aquí. */
#include "internal.h"

volatile int g_lfo_amt[NKNOBS], g_lfo_shape, g_lfo_div, g_lfo_phase;
volatile float g_lfo_pos;                            /* dónde va, en negras desde Play; da la vuelta cada LFO_LOOP */

#define LFO_LOOP 16.0f                               /* 4 compases: todas las subdivisiones caben enteras */
#define LFO_GLIDE 0.03f                              /* la cantidad y la entrada / salida del LFO, sin saltos (segundos) */
/* lo que dura una vuelta de la onda, en negras: 4, 2 y 1 compases, blanca, negra y su tresillo, corchea y el suyo, semicorchea */
static const float PERIOD[LFO_DIVS] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f};

static volatile float val[NKNOBS], mix[NKNOBS];      /* a dónde lleva cada rueda, y cuánto manda (0: nada, 1: del todo) */
static float amp[NKNOBS], rate = 44100.0f;
static int count;                                    /* los pasos desde Play, 0..63 (-1: ninguno) */

static float frac(float x) { return x - m_floorf(x); }

/* la onda en el punto u de su vuelta (0..1), de -1 a 1. shape, 0..100: rampa (sube y cae de golpe) -> triángulo (34) -> seno
 * (66) -> cuadrado (100), poco a poco. Las tres primeras empiezan abajo; hacia el cuadrado se adelanta un cuarto, para que
 * empiece arriba justo en el tiempo (y un poco antes, para que el flanco ya haya acabado) */
float lfo_wave(float u, int shape)
{
    float s;
    if (shape < LFO_SENO) {
        float x = shape < LFO_TRIANGULO ? (float)shape / (float)LFO_TRIANGULO : 1.0f, w = 0.97f - 0.47f * x;
        u = frac(u);
        s = u < w ? 2.0f * u / w - 1.0f : 1.0f - 2.0f * (u - w) / (1.0f - w);
        if (shape > LFO_TRIANGULO)
            s += (-m_cosf(2.0f * M_PI_F * u) - s) * (float)(shape - LFO_TRIANGULO) / (float)(LFO_SENO - LFO_TRIANGULO);
        return s;
    } else {
        float x = (float)(shape - LFO_SENO) / (float)(100 - LFO_SENO), q = 60.0f * x * x;
        s = -m_cosf(2.0f * M_PI_F * frac(u + 0.27f * x));
        return m_clampf(s * m_sqrtf((1.0f + q * q) / (1.0f + q * q * s * s)), -1.0f, 1.0f);
    }
}

float lfo_turn(void) { return frac(g_lfo_pos / PERIOD[g_lfo_div]); }   /* dónde va en su vuelta, sin contar la fase */

static void values(void)
{
    float w = lfo_wave(lfo_turn() + (float)g_lfo_phase * (1.0f / 360.0f), g_lfo_shape);
    int k;
    for (k = 0; k < NKNOBS; k++)
        val[k] = m_clampf((float)g_knob[k], amp[k], 100.0f - amp[k]) + amp[k] * w;
}

float lfo_knob(int k, float v)                       /* la rueda k, que sin LFO valdría v */
{
    float m = mix[k];
    return m > 0.0f ? v + (val[k] - v) * m : v;
}

int lfo_range(int k, int *lo, int *hi)               /* la pantalla: 1 si la mueve el LFO, y entre qué valores */
{
    int a = g_lfo_amt[k], c = g_knob[k];
    if (!a)
        return 0;
    c = c < a ? a : c > 100 - a ? 100 - a : c;
    *lo = c - a;
    *hi = c + a;
    return 1;
}

float lfo_live_ms(float slow)                        /* lo que tardan en seguirle las notas que suenan: con el LFO rápido, menos */
{
    float ms;
    if (!(g_lfo_amt[K_MATERIA] | g_lfo_amt[K_GOLPE] | g_lfo_amt[K_MANO]))
        return slow;
    ms = PERIOD[g_lfo_div] * 60000.0f / (float)g_bpm * 0.05f;
    return m_clampf(ms, 10.0f, slow);
}

void lfo_default(float sample_rate)                  /* sin LFO: seno, de un compás */
{
    int k;
    if (sample_rate > 0.0f)
        rate = sample_rate;
    for (k = 0; k < NKNOBS; k++) {
        g_lfo_amt[k] = 0;
        amp[k] = mix[k] = val[k] = 0.0f;
    }
    g_lfo_shape = LFO_SENO;
    g_lfo_div = 2;
    g_lfo_phase = 0;
}

void lfo_play(void) { g_lfo_pos = 0.0f; count = -1; }   /* Play: la onda, desde el principio */

void lfo_step(int head)                              /* empieza un paso: la onda, justo donde toca antes de golpear sus notas */
{
    count = (count + 1) & 63;
    if (!((head | count) & 1))                       /* (los pares los mueve el swing) */
        g_lfo_pos = (float)count * 0.25f;
    values();
}

void lfo_move(uint32_t n)                            /* cada trozo de n muestras, suene o no el patrón */
{
    float k = 1.0f - m_expf(-(float)n / (LFO_GLIDE * rate)), p;
    int i;
    for (i = 0; i < NKNOBS; i++) {
        float a = (float)g_lfo_amt[i], on = a > 0.0f ? 1.0f : 0.0f, m = mix[i];
        amp[i] = a - amp[i] < 0.01f && amp[i] - a < 0.01f ? a : amp[i] + (a - amp[i]) * k;
        mix[i] = on - m < 0.001f && m - on < 0.001f ? on : m + (on - m) * k;
    }
    values();
    p = g_lfo_pos + (float)n * (float)g_bpm / (60.0f * rate);
    g_lfo_pos = p >= LFO_LOOP ? p - LFO_LOOP : p;
}
