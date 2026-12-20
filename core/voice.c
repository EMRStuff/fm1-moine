/* Moine: las voces. Cada voz es un golpe (el pulso filtrado que Rings usa como excitador interno,
 * rings/dsp/part.cc: RenderModalVoice y Process) que hace sonar su resonador modal de Rings (rings.c).
 * 3 voces para el patrón y el directo juntos (docs/DISENO.md 4.7). Una voz gasta solo mientras suena.
 * El sonido es fijo, "madera", hasta que lleguen las ruedas de sonido (DISENO.md 5.1).
 * Todo esto corre en el audio: el bucle principal le habla por la cola de moine.c.
 * La parte de Rings: Copyright 2015 Emilie Gillet, licencia MIT (el texto entero en rings.h). */
#include "internal.h"
#include "rings.h"

/* "madera": modos algo apretados (no armónicos, como una tabla), oscuros y cortos; golpe cerca del borde.
 * Valores de las ruedas de Rings (0..1). */
#define WOOD_STRUCTURE 0.18f
#define WOOD_BRIGHTNESS 0.38f
#define WOOD_DAMPING 0.42f
#define WOOD_POSITION 0.27f
#define VOICE_MODES 16                               /* los de Rings con 3 voces (64 / 3 - 4, en tandas de 4) */
#define OUT_GAIN 1.6f                                /* una nota grave a ~ -6 dB; los acordes, al limitador */

typedef struct {
    rings_resonator_t res;
    rings_svf_t exciter;                             /* el filtro del golpe */
    float pulse;                                     /* la fuerza del golpe (depende del filtro del golpe) */
    int note;                                        /* la nota MIDI que suena (-1: ninguna) */
    int live;                                        /* 1: la tocas en directo; 0: es del patrón */
    int awake, exciting, strike;                     /* suena / el golpe aún entra / golpear en este bloque */
    uint32_t age;                                    /* cuándo se golpeó (más alto = más nuevo) */
} voice_t;

static voice_t voice[NVOICES];
static float sample_rate = 44100.0f;
static uint32_t clock_age;

static float semitones_to_ratio(float s) { return m_exp2f(s * (1.0f / 12.0f)); }

void voices_init(uint32_t sr)
{
    int v;
    sample_rate = (float)sr;
    clock_age = 0;
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        rings_resonator_init(&p->res);
        rings_resonator_set_resolution(&p->res, VOICE_MODES);
        p->res.structure = WOOD_STRUCTURE;
        p->res.brightness = WOOD_BRIGHTNESS * WOOD_BRIGHTNESS;   /* (Rings le pasa el brillo al cuadrado) */
        p->res.damping = WOOD_DAMPING;
        p->res.position = WOOD_POSITION;
        rings_svf_init(&p->exciter);
        p->note = -1;
        p->live = p->awake = p->exciting = p->strike = 0;
        p->age = 0;
    }
}

/* golpear la voz v con una nota: los filtros se calculan aquí, una vez, no a cada bloque */
static void strike(voice_t *p, int note, int live)
{
    float cutoff = WOOD_BRIGHTNESS * (2.0f - WOOD_BRIGHTNESS), fc;
    float freq = 440.0f * semitones_to_ratio((float)note - 69.0f) / sample_rate;
    p->res.frequency = freq;
    rings_resonator_update(&p->res);
    fc = freq * semitones_to_ratio((cutoff - 0.5f) * 96.0f);   /* más brillo, más agudo el golpe */
    if (fc > 0.499f)
        fc = 0.499f;
    rings_svf_set(&p->exciter, rings_tan_dirty(fc), 1.5f);
    p->pulse = 0.25f * semitones_to_ratio(fc * fc * 24.0f) / fc;
    p->note = note;
    p->live = live;
    p->awake = p->exciting = p->strike = 1;
    p->age = ++clock_age;
}

/* qué voz usa una nota nueva (DISENO.md 4.7):
 *   - del patrón: si esa nota aún suena, se vuelve a golpear esa voz;
 *   - una voz libre (en silencio), si la hay;
 *   - si no, se corta la nota más antigua del patrón;
 *   - si las 3 son del directo: el directo corta su nota más antigua; el patrón no corta el directo. */
void voices_play(int note, int live)
{
    voice_t *best = 0;
    int v;
    if (note < 0 || note > 127)
        return;
    if (!live)
        for (v = 0; v < NVOICES; v++)
            if (voice[v].awake && voice[v].note == note) {
                strike(&voice[v], note, 0);
                return;
            }
    for (v = 0; v < NVOICES; v++)
        if (!voice[v].awake) {
            strike(&voice[v], note, live);
            return;
        }
    for (v = 0; v < NVOICES; v++)                    /* la más antigua del patrón */
        if (!voice[v].live && (!best || voice[v].age < best->age))
            best = &voice[v];
    if (!best && live)
        for (v = 0; v < NVOICES; v++)                /* todas en directo: la más antigua */
            if (!best || voice[v].age < best->age)
                best = &voice[v];
    if (best)
        strike(best, note, live);
}

void voices_silence(void)
{
    int v;
    for (v = 0; v < NVOICES; v++) {
        rings_resonator_clear(&voice[v].res);
        voice[v].exciter.s1 = voice[v].exciter.s2 = 0.0f;
        voice[v].awake = voice[v].exciting = voice[v].strike = 0;
        voice[v].note = -1;
    }
}

int voices_active(void)
{
    int v, n = 0;
    for (v = 0; v < NVOICES; v++)
        n += voice[v].awake;
    return n;
}

/* n muestras: SUMA las voces en out (tmp: trabajo) */
void voices_render(float *out, float *tmp, uint32_t n)
{
    int v;
    uint32_t i;
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        float peak = 0.0f;
        if (!p->awake)
            continue;                                /* en silencio: no se calcula nada */
        for (i = 0; i < n; i++)
            tmp[i] = 0.0f;
        if (p->exciting) {                           /* el golpe: un pulso, filtrado paso bajo cerca de la nota */
            if (p->strike)
                tmp[0] = p->pulse;
            p->strike = 0;
            for (i = 0; i < n; i++)
                tmp[i] = rings_svf_lp(&p->exciter, tmp[i]);
            if (p->exciter.s1 * p->exciter.s1 + p->exciter.s2 * p->exciter.s2 < 1e-14f) {
                p->exciter.s1 = p->exciter.s2 = 0.0f;   /* el golpe ya pasó */
                p->exciting = 0;
            }
        }
        for (i = 0; i < n; i++)
            tmp[i + n] = 0.0f;
        rings_resonator_process(&p->res, tmp, tmp + n, n);
        for (i = 0; i < n; i++) {
            float s = tmp[i + n] * OUT_GAIN, a = s < 0.0f ? -s : s;
            out[i] += s;
            if (a > peak)
                peak = a;
        }
        if (!p->exciting && peak < 1e-5f) {          /* por debajo de -100 dB: la voz descansa */
            rings_resonator_clear(&p->res);
            p->awake = 0;
            p->note = -1;
        }
    }
}
