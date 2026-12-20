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
        r->g[i] = g;
        r->rg[i] = res + g;
        r->h[i] = 1.0f / (1.0f + res * g + g * g);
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
void rings_resonator_process(rings_resonator_t *r, const float *in, float *out, uint32_t size)
{
    int32_t b;
    for (b = 0; b < r->num_modes; b += RINGS_BATCH) {
        float g0 = r->g[b], g1 = r->g[b + 1], g2 = r->g[b + 2], g3 = r->g[b + 3];
        float rg0 = r->rg[b], rg1 = r->rg[b + 1], rg2 = r->rg[b + 2], rg3 = r->rg[b + 3];
        float h0 = r->h[b], h1 = r->h[b + 1], h2 = r->h[b + 2], h3 = r->h[b + 3];
        float a0 = r->amp[b], a1 = r->amp[b + 1], a2 = r->amp[b + 2], a3 = r->amp[b + 3];
        float p0 = r->s1[b], p1 = r->s1[b + 1], p2 = r->s1[b + 2], p3 = r->s1[b + 3];
        float q0 = r->s2[b], q1 = r->s2[b + 1], q2 = r->s2[b + 2], q3 = r->s2[b + 3];
        uint32_t i;
        for (i = 0; i < size; i++) {
            float x = in[i], hp, bp, o = 0.0f;
            hp = (x - rg0 * p0 - q0) * h0; bp = g0 * hp + p0; p0 = g0 * hp + bp; q0 += 2.0f * g0 * bp; o += a0 * bp;
            hp = (x - rg1 * p1 - q1) * h1; bp = g1 * hp + p1; p1 = g1 * hp + bp; q1 += 2.0f * g1 * bp; o += a1 * bp;
            hp = (x - rg2 * p2 - q2) * h2; bp = g2 * hp + p2; p2 = g2 * hp + bp; q2 += 2.0f * g2 * bp; o += a2 * bp;
            hp = (x - rg3 * p3 - q3) * h3; bp = g3 * hp + p3; p3 = g3 * hp + bp; q3 += 2.0f * g3 * bp; o += a3 * bp;
            out[i] += o;
        }
        r->s1[b] = p0; r->s1[b + 1] = p1; r->s1[b + 2] = p2; r->s1[b + 3] = p3;
        r->s2[b] = q0; r->s2[b + 1] = q1; r->s2[b + 2] = q2; r->s2[b + 3] = q3;
    }
}
