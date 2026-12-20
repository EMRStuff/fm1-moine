/* Moine: la voz. Un golpe (el pulso filtrado que Rings usa como excitador interno, rings/dsp/part.cc:
 * RenderModalVoice y Process) hace sonar el resonador modal de Rings (rings.c). Una sola voz por ahora;
 * gasta solo mientras suena: en silencio no calcula nada.
 * el sonido es fijo, "madera", hasta que lleguen las ruedas de sonido (docs/DISENO.md).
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
#define OUT_GAIN 2.2f                                /* el golpe más fuerte (las notas graves) a ~ -2 dB */

static rings_resonator_t res;
static rings_svf_t exciter;                          /* el filtro del golpe */
static float sample_rate = 44100.0f;
static float freq;                                   /* la nota, en ciclos por muestra */
static float pulse;                                  /* la fuerza del golpe (depende del filtro del golpe) */
static int awake, exciting;                          /* la voz suena / el golpe aún entra en el resonador */

/* bucle principal -> audio: la última nota pulsada (una voz). El bucle escribe la nota y después sube el
 * contador; el audio, al ver el contador nuevo, lee la nota. */
static volatile int32_t strike_note;
static volatile uint32_t strike_seq;
static uint32_t strike_done;

static float semitones_to_ratio(float s) { return m_exp2f(s * (1.0f / 12.0f)); }

void voice_init(uint32_t sr)
{
    sample_rate = (float)sr;
    rings_resonator_init(&res);
    rings_resonator_set_resolution(&res, VOICE_MODES);
    res.structure = WOOD_STRUCTURE;
    res.brightness = WOOD_BRIGHTNESS * WOOD_BRIGHTNESS;   /* (Rings le pasa el brillo al cuadrado) */
    res.damping = WOOD_DAMPING;
    res.position = WOOD_POSITION;
    rings_svf_init(&exciter);
    freq = 220.0f / sample_rate;
    awake = exciting = 0;
    strike_seq = strike_done = 0;
}

/* una nota nueva: los filtros del resonador y del golpe se calculan aquí, una vez, no a cada bloque */
static void set_note(int note)
{
    float cutoff = WOOD_BRIGHTNESS * (2.0f - WOOD_BRIGHTNESS), fc;
    freq = 440.0f * semitones_to_ratio((float)note - 69.0f) / sample_rate;
    res.frequency = freq;
    rings_resonator_update(&res);
    fc = freq * semitones_to_ratio((cutoff - 0.5f) * 96.0f);   /* más brillo, más agudo el golpe */
    if (fc > 0.499f)
        fc = 0.499f;
    rings_svf_set(&exciter, rings_tan_dirty(fc), 1.5f);
    pulse = 0.25f * semitones_to_ratio(fc * fc * 24.0f) / fc;
    awake = exciting = 1;
}

void voice_strike(int note)                          /* bucle principal */
{
    strike_note = note;
    strike_seq = strike_seq + 1u;
}

void voice_silence(void)                             /* bucle principal: el pánico (lo aplica el audio) */
{
    strike_note = -1;
    strike_seq = strike_seq + 1u;
}

void voice_render(float *out, float *tmp, uint32_t n)   /* audio */
{
    uint32_t i, seq = strike_seq;
    float peak = 0.0f;
    int strike = 0;
    for (i = 0; i < n; i++)
        out[i] = 0.0f;
    if (seq != strike_done) {
        int note = strike_note;
        strike_done = seq;
        if (note < 0) {                              /* pánico: todo en silencio ya */
            rings_resonator_clear(&res);
            exciter.s1 = exciter.s2 = 0.0f;
            awake = exciting = 0;
            return;
        }
        set_note(note);
        strike = 1;
    }
    if (!awake)
        return;                                      /* en silencio: no se calcula nada */
    /* el golpe: un pulso, filtrado paso bajo cerca de la nota; solo mientras el filtro aún suena */
    if (exciting) {
        for (i = 0; i < n; i++)
            tmp[i] = 0.0f;
        if (strike)
            tmp[0] = pulse;
        for (i = 0; i < n; i++)
            tmp[i] = rings_svf_lp(&exciter, tmp[i]);
        if (exciter.s1 * exciter.s1 + exciter.s2 * exciter.s2 < 1e-14f) {
            exciter.s1 = exciter.s2 = 0.0f;          /* el golpe ya pasó */
            exciting = 0;
        }
        rings_resonator_process(&res, tmp, out, n);
    } else {
        for (i = 0; i < n; i++)
            tmp[i] = 0.0f;
        rings_resonator_process(&res, tmp, out, n);
    }
    for (i = 0; i < n; i++) {
        float a;
        out[i] *= OUT_GAIN;
        a = out[i] < 0.0f ? -out[i] : out[i];
        if (a > peak)
            peak = a;
    }
    if (!exciting && peak < 1e-5f) {                 /* por debajo de -100 dB: la voz descansa */
        rings_resonator_clear(&res);
        awake = 0;
    }
}
