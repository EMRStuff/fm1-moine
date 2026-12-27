/* Moine: el resonador modal de Rings, calculado como el de Plaits. Origen, copyright y licencia (MIT):
 * ver rings.h. */
#include "rings.h"

static float interpolate(const float *table, float index, float size)   /* stmlib Interpolate */
{
    int32_t i;
    float fr;
    index *= size;
    i = (int32_t)index;
    fr = index - (float)i;
    return table[i] + (table[i + 1] - table[i]) * fr;
}

void rings_resonator_set_resolution(rings_resonator_t *r, int32_t resolution)
{
    resolution -= resolution % RINGS_BATCH;          /* tandas enteras de 4 */
    if (resolution < RINGS_BATCH) resolution = RINGS_BATCH;
    r->resolution = resolution < RINGS_MAX_MODES ? resolution : RINGS_MAX_MODES;
}

void rings_resonator_clear(rings_resonator_t *r)
{
    int32_t i;
    for (i = 0; i < RINGS_MAX_MODES; i++)
        r->s1[i] = r->s2[i] = 0.0f;
}

void rings_resonator_init(rings_resonator_t *r)
{
    r->frequency = 220.0f / 48000.0f;
    r->structure = 0.25f;
    r->brightness = 0.5f;
    r->damping = 0.3f;
    r->position = 0.999f;
    r->pan = 0.5f;
    rings_resonator_set_resolution(r, RINGS_MAX_MODES);
    rings_resonator_clear(r);
    rings_resonator_update(r);
}

/* Rings, ComputeFilters: la frecuencia, la Q y la amplitud de cada modo */
void rings_resonator_update(rings_resonator_t *r)
{
    float stiffness = interpolate(lut_stiffness, r->structure, 256.0f);
    float harmonic = r->frequency, stretch_factor = 1.0f;
    float q = 500.0f * interpolate(lut_4_decades, r->damping, 256.0f);
    float brightness_attenuation = 1.0f - r->structure, brightness, q_loss, q_loss_damping_rate;
    /* stmlib CosineOscillator (aproximado) a la frecuencia "position": cuánto suena cada modo según
     * dónde se golpea. Rings lo recalcula a cada muestra; aquí, una vez (position no cambia en un golpe). */
    float freq = r->position - 0.25f, sign = 16.0f, iir, y0 = 0.5f, y1, t;
    int32_t num_modes = 0, i;
    if (freq < 0.0f)
        freq = -freq;
    else if (freq > 0.5f)
        freq -= 0.5f;
    else
        sign = -16.0f;
    iir = sign * freq * (1.0f - 2.0f * freq);
    y1 = iir * 0.25f;
    /* con structure muy baja, menos brillo: que no sature */
    brightness_attenuation *= brightness_attenuation;
    brightness_attenuation *= brightness_attenuation;
    brightness_attenuation *= brightness_attenuation;
    brightness = r->brightness * (1.0f - 0.2f * brightness_attenuation);
    q_loss = brightness * (2.0f - brightness) * 0.85f + 0.15f;
    q_loss_damping_rate = r->structure * (2.0f - r->structure) * 0.1f;
    for (i = 0; i < r->resolution; i++) {
        float f = harmonic * stretch_factor, g, res;
        if (f >= 0.49f)
            f = 0.49f;
        else
            num_modes = i + 1;
        g = rings_tan_fast(f);
        res = 1.0f / (1.0f + f * q);
        r->g2[i] = 2.0f * g;
        r->rg[i] = res + g;
        r->gh[i] = g / (1.0f + res * g + g * g);
        t = y0; y0 = iir * y0 - y1; y1 = t;
        r->amp[i] = (t + 0.5f) * 0.125f;             /* (Rings: la entrada x 0,125) */
        stretch_factor += stiffness;
        if (stiffness < 0.0f)
            stiffness *= 0.93f;                      /* que los parciales no se doblen a frecuencias negativas */
        else
            stiffness *= 0.98f;                      /* unos cuantos parciales más arriba del todo */
        q_loss += q_loss_damping_rate * (1.0f - q_loss);   /* que los modos altos no se apaguen demasiado rápido */
        harmonic += r->frequency;
        q *= q_loss;
    }
    for (i = num_modes; i < r->resolution; i++)
        r->amp[i] = 0.0f;                            /* los que no se oyen: callados... */
    r->num_modes = (num_modes + RINGS_BATCH - 1) / RINGS_BATCH * RINGS_BATCH;   /* ...y sin calcular */
}

/* Plaits, ResonatorSvf: cada tanda de 4 modos recorre el bloque entero con su estado en registros */
void rings_resonator_process_from(rings_resonator_t *r, int32_t from, const float *in, float *odd, float *even,
                                  uint32_t size)
{
    int32_t b;
    for (b = from; b < r->num_modes; b += RINGS_BATCH) {
        uint32_t i;
        if (b == 0) {                                /* el fundamental, en el centro */
            RINGS_BATCH0_LOAD(r);
            for (i = 0; i < size; i++) {
                float o = 0.0f, e = 0.0f;
                RINGS_BATCH0_STEP(in[i], o, e);
                odd[i] += o;
                even[i] += e;
            }
            RINGS_BATCH_SAVE(r, 0);
            continue;
        }
        {
            RINGS_BATCH_LOAD(r, b);
            for (i = 0; i < size; i++) {
                float o = 0.0f, e = 0.0f;
                RINGS_BATCH_STEP(in[i], o, e);
                odd[i] += o;
                even[i] += e;
            }
            RINGS_BATCH_SAVE(r, b);
        }
    }
}

void rings_resonator_process(rings_resonator_t *r, const float *in, float *odd, float *even, uint32_t size)
{
    rings_resonator_process_from(r, 0, in, odd, even, size);
}

#define TAIL_QUIET 1e-5f                             /* un modo por debajo de esto (-100 dB) no se oye */
void rings_tail_from(rings_tail_t *q, const rings_resonator_t *r)
{
    int32_t i, k;
    q->n[0] = q->n[1] = 0;
    q->pan = r->pan;
    q->first.t = q->first.d = q->first.y1 = q->first.y2 = 0.0f;
    for (i = 0; i < r->num_modes; i++) {
        float gh = r->gh[i], rg = r->rg[i], g2 = r->g2[i], p = r->s1[i], s = r->s2[i], u, bp0, bp1;
        float a = r->amp[i], loud = (p < 0.0f ? -p : p) + (s < 0.0f ? -s : s);
        rings_wave_t *w;
        if (i > 0 && loud * (a < 0.0f ? -a : a) < TAIL_QUIET)
            continue;
        k = !(i & 1);                                /* el 3.º, 5.º... (i par) van a odd */
        w = i == 0 ? &q->first : &q->w[!k][q->n[!k]++];
        u = -gh * (rg * p + s);                      /* las dos primeras muestras, con el filtro de siempre */
        bp0 = u + p;
        p = u + bp0;
        s += g2 * bp0;
        u = -gh * (rg * p + s);
        bp1 = u + p;
        w->t = 2.0f - gh * (2.0f * rg + g2);         /* y las demás, de las dos anteriores */
        w->d = 1.0f - gh * (2.0f * rg - g2);
        w->y1 = a * bp0;                             /* la que sale ahora */
        w->y2 = a * bp1;                             /* la siguiente */
    }
    for (k = 0; k < 2; k++)                          /* hasta completar la tanda, ondas en silencio */
        while (q->n[k] % RINGS_BATCH) {
            rings_wave_t *w = &q->w[k][q->n[k]++];
            w->t = w->d = w->y1 = w->y2 = 0.0f;
        }
}

#define TAIL_LOAD(w, k) float t_##k = (w)[k].t, d_##k = (w)[k].d, a_##k = (w)[k].y1, b_##k = (w)[k].y2
#define TAIL_STEP(k) do { float n_ = t_##k * b_##k - d_##k * a_##k; a_##k = b_##k; b_##k = n_; } while (0)
#define TAIL_SAVE(w, k) ((w)[k].y1 = a_##k, (w)[k].y2 = b_##k)
void rings_tail_process(rings_tail_t *q, float *odd, float *even, uint32_t size)
{
    uint32_t i;
    int32_t k, b;
    {
        float pan = q->pan;
        TAIL_LOAD(&q->first, 0);
        for (i = 0; i < size; i++) {
            float o = a_0 * pan;
            odd[i] = o;
            even[i] = a_0 - o;
            TAIL_STEP(0);
        }
        TAIL_SAVE(&q->first, 0);
    }
    for (k = 0; k < 2; k++) {
        float *out = k ? even : odd;
        for (b = 0; b < q->n[k]; b += RINGS_BATCH) {
            rings_wave_t *w = &q->w[k][b];
            TAIL_LOAD(w, 0); TAIL_LOAD(w, 1); TAIL_LOAD(w, 2); TAIL_LOAD(w, 3);
            for (i = 0; i < size; i++) {
                out[i] += (a_0 + a_1) + (a_2 + a_3);
                TAIL_STEP(0); TAIL_STEP(1); TAIL_STEP(2); TAIL_STEP(3);
            }
            TAIL_SAVE(w, 0); TAIL_SAVE(w, 1); TAIL_SAVE(w, 2); TAIL_SAVE(w, 3);
        }
    }
}
