/* Moine: piezas de Plaits en C99. Origen, copyright y licencia (MIT): ver plaits.h. */
#include "plaits.h"
#include "internal.h"

uint32_t plaits_rng = 0x21u;

void plaits_particle_init(plaits_particle_t *p)
{
    rings_svf_init(&p->bp);
    p->pre_gain = 0.0f;
}

void plaits_particle_render(plaits_particle_t *p, float density, float gain, float frequency, float spread,
                            float q, float *out, uint32_t n)
{
    float u = plaits_random_float();
    float g = p->bp.g, r = p->bp.r, h = p->bp.h, s1 = p->bp.s1, s2 = p->bp.s2, pre = p->pre_gain;
    int can_randomize = 1;
    uint32_t i = 0;
    if (s1 * s1 + s2 * s2 < 1e-14f) {
        /* el filtro está callado: hasta el próximo chasquido no hay nada que filtrar (los números al
         * azar se sacan igual, para que la serie sea la misma) */
        while (i < n && u > density) {
            u = plaits_random_float();
            i++;
        }
        if (i == n) {
            p->bp.s1 = p->bp.s2 = 0.0f;
            return;
        }
        s1 = s2 = 0.0f;
    }
    for (; i < n; i++) {                             /* el filtro en variables locales (ver voice.c) */
        float s = 0.0f, hp, bp, lp;
        if (u <= density) {
            s = u * gain;
            if (can_randomize) {                     /* una frecuencia al azar por bloque */
                float rr = 2.0f * plaits_random_float() - 1.0f;
                float f = m_exp2f(spread * rr * (1.0f / 12.0f)) * frequency;
                if (f > 0.25f)
                    f = 0.25f;
                pre = 0.5f / m_sqrtf(q * f * m_sqrtf(density));
                rings_svf_set(&p->bp, rings_tan_dirty(f), q);
                g = p->bp.g; r = p->bp.r; h = p->bp.h;
                can_randomize = 0;
            }
        }
        hp = (pre * s - r * s1 - g * s1 - s2) * h;
        bp = g * hp + s1;
        s1 = g * hp + bp;
        lp = g * bp + s2;
        s2 = g * bp + lp;
        out[i] += bp;
        u = plaits_random_float();
    }
    p->bp.s1 = s1;
    p->bp.s2 = s2;
    p->pre_gain = pre;
}
