/* Moine: la cuerda de Rings en C99 (ver rings_string.h: origen, cambios y licencia MIT).
 * Copyright 2015 Emilie Gillet (Rings); Copyright 2012-2014 Emilie Gillet (stmlib).
 * Adaptación a C: Copyright 2026 los autores de Moine. Licencia MIT (el texto, en rings_string.h). */
#include "internal.h"
#include "rings_string.h"
#include "plaits.h"

#define SMASK (RINGS_STRING_DELAY - 1)
#define AMASK (RINGS_STRING_STRETCH - 1)

static float absf(float x) { return x < 0.0f ? -x : x; }
static float semitones(float s) { return m_exp2f(s * (1.0f / 12.0f)); }   /* stmlib SemitonesToRatio */

void rings_string_clear(rings_string_t *s)
{
    uint32_t i;
    for (i = 0; i < RINGS_STRING_DELAY; i++)
        s->string[i] = 0.0f;
    for (i = 0; i < RINGS_STRING_STRETCH; i++)
        s->stretch[i] = 0.0f;
    s->string_ptr = s->stretch_ptr = 0;
    s->fir_x1 = s->fir_x2 = 0.0f;
    s->iir.s1 = s->iir.s2 = 0.0f;
    s->dc_x = s->dc_y = 0.0f;
    s->dispersion_noise = s->curved_bridge = 0.0f;
}

void rings_string_init(rings_string_t *s, int enable_dispersion, float sample_rate)
{
    s->sample_rate = sample_rate;
    s->enable_dispersion = enable_dispersion;
    s->snap = 0;
    s->frequency = 220.0f / sample_rate;
    s->dispersion = 0.25f;
    s->brightness = 0.5f;
    s->damping = 0.3f;
    s->position = 0.8f;
    s->delay = 1.0f / s->frequency;
    s->clamped_position = 0.0f;
    s->previous_dispersion = 0.0f;
    s->previous_damping_compensation = 0.0f;
    s->fir_brightness = s->fir_damping = 0.0f;
    rings_svf_init(&s->iir);
    s->dc_pole = 1.0f - 20.0f / sample_rate;
    rings_string_clear(s);
}

/* stmlib DelayLine con máscara: escribir y luego bajar el puntero; leer en ptr + retardo */
static float read_hermite(const float *line, uint32_t ptr, float delay)
{
    int32_t di = (int32_t)delay;
    float f = delay - (float)di, xm1, x0, x1, x2, c, v, w, a, b_neg;
    uint32_t t = ptr + (uint32_t)di;
    xm1 = line[(t - 1u) & SMASK];
    x0 = line[t & SMASK];
    x1 = line[(t + 1u) & SMASK];
    x2 = line[(t + 2u) & SMASK];
    c = (x1 - xm1) * 0.5f;
    v = x0 - x1;
    w = c + v;
    a = w + v + (x2 - x0) * 0.5f;
    b_neg = w + a;
    return (((a * f) - b_neg) * f + c) * f + x0;
}

static float read_linear(const float *line, uint32_t ptr, float delay)
{
    int32_t di = (int32_t)delay;
    float f = delay - (float)di, a = line[(ptr + (uint32_t)di) & SMASK], b = line[(ptr + (uint32_t)di + 1u) & SMASK];
    return a + (b - a) * f;
}

void rings_string_process(rings_string_t *s, const float *in, float *out, float *aux, uint32_t size)
{
    float delay = 1.0f / s->frequency, clamped_position, step = 1.0f / (float)size;
    float lf_damping, rt60, rt60_base_2_12, damping_coefficient, brightness, noise_filter, damping_cutoff, damping_f;
    float d_delay, d_pos, d_disp, d_comp, comp_target, d_fir_damping, d_fir_brightness, g;
    float cut_index;
    int32_t ci;
    uint32_t i;
    if (delay < 4.0f) delay = 4.0f;
    if (delay > (float)RINGS_STRING_DELAY - 4.0f) delay = (float)RINGS_STRING_DELAY - 4.0f;
    clamped_position = 0.5f - 0.98f * absf(s->position - 0.5f);
    /* ParameterInterpolator: todo lo del peine, interpolado muestra a muestra */
    d_delay = (delay - s->delay) * step;
    d_pos = (clamped_position - s->clamped_position) * step;
    d_disp = (s->dispersion - s->previous_dispersion) * step;

    lf_damping = s->damping * (2.0f - s->damping);
    rt60 = 0.07f * semitones(lf_damping * 96.0f) * s->sample_rate;
    rt60_base_2_12 = -120.0f * delay / rt60;
    if (rt60_base_2_12 < -127.0f) rt60_base_2_12 = -127.0f;
    damping_coefficient = semitones(rt60_base_2_12);
    brightness = s->brightness * s->brightness;
    noise_filter = semitones((s->brightness - 1.0f) * 48.0f);
    damping_cutoff = 24.0f + s->damping * s->damping * 48.0f + s->brightness * s->brightness * 24.0f;
    if (damping_cutoff > 84.0f) damping_cutoff = 84.0f;
    damping_f = s->frequency * semitones(damping_cutoff);
    if (damping_f > 0.499f) damping_f = 0.499f;
    if (s->damping >= 0.95f) {                        /* hacia una cola infinita */
        float to_infinite = 20.0f * (s->damping - 0.95f);
        damping_coefficient += to_infinite * (1.0f - damping_coefficient);
        brightness += to_infinite * (1.0f - brightness);
        damping_f += to_infinite * (0.4999f - damping_f);
        damping_cutoff += to_infinite * (128.0f - damping_cutoff);
    }
    /* DampingFilter::Configure */
    d_fir_damping = (damping_coefficient - s->fir_damping) * step;
    d_fir_brightness = (brightness - s->fir_brightness) * step;
    /* Svf FREQUENCY_ACCURATE con Q 0,5 (la tangente rápida: muy cerca de 0,5 se queda corta, da igual) */
    g = rings_tan_fast(damping_f > 0.45f ? 0.45f : damping_f);
    rings_svf_set(&s->iir, g, 0.5f);
    cut_index = damping_cutoff;
    ci = (int32_t)cut_index;
    comp_target = 1.0f - (lut_svf_shift[ci] + (lut_svf_shift[ci + 1] - lut_svf_shift[ci]) * (cut_index - (float)ci));
    d_comp = (comp_target - s->previous_damping_compensation) * step;
    if (s->snap) {                                   /* una nota nueva: sin deslizarse desde la anterior */
        s->delay = delay;
        s->clamped_position = clamped_position;
        s->previous_dispersion = s->dispersion;
        s->previous_damping_compensation = comp_target;
        s->fir_damping = damping_coefficient;
        s->fir_brightness = brightness;
        d_delay = d_pos = d_disp = d_comp = d_fir_damping = d_fir_brightness = 0.0f;
        s->snap = 0;
    }

    if (s->enable_dispersion && s->previous_dispersion > 0.0f && s->dispersion > 0.0f
        && s->previous_dispersion <= 0.75f && s->dispersion <= 0.75f) {
        /* lo de siempre en Moine (rigidez entre 0 y 0,75): Rings no usa aquí ni el ruido de la dispersión
         * (noise_amount = 0) ni el puente curvo (bridge_curving = 0), así que no se calculan. El punto de
         * estiramiento y la ganancia del allpass van en línea recta de principio a fin del bloque (en Rings,
         * muestra a muestra desde la dispersión, que también va en línea recta: casi lo mismo, sin dividir) */
        float d0 = s->previous_dispersion, d1 = s->dispersion;
        float sp0 = d0 * (2.0f - d0) * 0.475f, sp1 = d1 * (2.0f - d1) * 0.475f;
        float g0 = -0.618f * d0 / (0.15f + d0), g1 = -0.618f * d1 / (0.15f + d1);
        float d_sp = (sp1 - sp0) * step, d_g = (g1 - g0) * step, stp = sp0, apg = g0;
        float dl = s->delay, pos = s->clamped_position, comp = s->previous_damping_compensation;
        float fd = s->fir_damping, fb = s->fir_brightness, x1 = s->fir_x1, x2 = s->fir_x2;
        uint32_t sp = s->string_ptr, ap = s->stretch_ptr;
        for (i = 0; i < size; i++) {
            float d, comb_delay, smp, h0, h1, y, ap_delay, main_delay;
            dl += d_delay;
            pos += d_pos;
            comp += d_comp;
            stp += d_sp;
            apg += d_g;
            d = dl;
            comb_delay = d * pos;
            d *= comp;
            d -= 1.0f;
            ap_delay = d * stp;
            main_delay = d - ap_delay;
            if (ap_delay >= 4.0f && main_delay >= 4.0f) {
                float rd, wr;
                smp = read_hermite(s->string, sp, main_delay);
                rd = s->stretch[(ap + (uint32_t)ap_delay) & AMASK];
                wr = smp + apg * rd;
                s->stretch[ap] = wr;
                ap = (ap - 1u) & AMASK;
                smp = -wr * apg + rd;
            } else
                smp = read_hermite(s->string, sp, d);
            smp += in[i];
            h0 = (1.0f + fb) * 0.5f;
            h1 = (1.0f - fb) * 0.25f;
            y = fd * (h0 * x1 + h1 * (smp + x2));
            x2 = x1;
            x1 = smp;
            fb += d_fir_brightness;
            fd += d_fir_damping;
            smp = rings_svf_lp(&s->iir, y);
            s->string[sp] = smp;
            sp = (sp - 1u) & SMASK;
            out[i] += smp;
            if (aux)
                aux[i] += read_linear(s->string, sp, comb_delay);
        }
        s->delay = dl;
        s->clamped_position = pos;
        s->previous_dispersion = d1;
        s->previous_damping_compensation = comp;
        s->fir_damping = fd;
        s->fir_brightness = fb;
        s->fir_x1 = x1;
        s->fir_x2 = x2;
        s->string_ptr = sp;
        s->stretch_ptr = ap;
        return;
    }
    {
        float dl = s->delay, pos = s->clamped_position, disp = s->previous_dispersion, comp = s->previous_damping_compensation;
        float fd = s->fir_damping, fb = s->fir_brightness, x1 = s->fir_x1, x2 = s->fir_x2;
        float dn = s->dispersion_noise, cb = s->curved_bridge, dcx = s->dc_x, dcy = s->dc_y, pole = s->dc_pole;
        uint32_t sp = s->string_ptr, ap = s->stretch_ptr;
        for (i = 0; i < size; i++) {
            float d, comb_delay, smp, h0, h1, y;
            dl += d_delay;
            pos += d_pos;
            comp += d_comp;
            disp += d_disp;
            d = dl;
            comb_delay = d * pos;
            d *= comp;                                /* el retardo del filtro IIR */
            d -= 1.0f;                                /* el del FIR */
            if (s->enable_dispersion) {
                float noise = 2.0f * plaits_random_float() - 1.0f, stretch_point, noise_amount, bridge_curving;
                float ac_blocking, ap_gain, delay_fm, ap_delay, main_delay, s_ac, old, value, sign;
                noise *= 1.0f / (0.2f + noise_filter);
                dn += noise_filter * (noise - dn);
                stretch_point = disp <= 0.0f ? 0.0f : disp * (2.0f - disp) * 0.475f;
                noise_amount = disp > 0.75f ? 4.0f * (disp - 0.75f) : 0.0f;
                bridge_curving = disp < 0.0f ? -disp : 0.0f;
                noise_amount = noise_amount * noise_amount * 0.025f;
                ac_blocking = bridge_curving;
                bridge_curving = bridge_curving * bridge_curving * 0.01f;
                ap_gain = -0.618f * disp / (0.15f + absf(disp));
                delay_fm = 1.0f + dn * noise_amount - cb * bridge_curving;
                d *= delay_fm;
                ap_delay = d * stretch_point;
                main_delay = d - ap_delay;
                if (ap_delay >= 4.0f && main_delay >= 4.0f) {
                    float rd, wr;
                    smp = read_hermite(s->string, sp, main_delay);
                    /* stmlib DelayLine::Allpass (retardo entero) */
                    rd = s->stretch[(ap + (uint32_t)ap_delay) & AMASK];
                    wr = smp + ap_gain * rd;
                    s->stretch[ap] = wr;
                    ap = (ap - 1u) & AMASK;
                    smp = -wr * ap_gain + rd;
                } else
                    smp = read_hermite(s->string, sp, d);
                old = dcx;                            /* DCBlocker */
                dcx = smp;
                dcy = dcy * pole + dcx - old;
                s_ac = dcy;
                smp += ac_blocking * (s_ac - smp);
                value = absf(smp) - 0.025f;
                sign = smp > 0.0f ? 1.0f : -1.5f;
                cb = (absf(value) + value) * sign;
            } else
                smp = read_hermite(s->string, sp, d);
            smp += in[i];
            /* DampingFilter::Process */
            h0 = (1.0f + fb) * 0.5f;
            h1 = (1.0f - fb) * 0.25f;
            y = fd * (h0 * x1 + h1 * (smp + x2));
            x2 = x1;
            x1 = smp;
            fb += d_fir_brightness;
            fd += d_fir_damping;
            smp = rings_svf_lp(&s->iir, y);
            s->string[sp] = smp;
            sp = (sp - 1u) & SMASK;
            out[i] += smp;
            if (aux)
                aux[i] += read_linear(s->string, sp, comb_delay);
        }
        s->delay = dl;
        s->clamped_position = pos;
        s->previous_dispersion = disp;
        s->previous_damping_compensation = comp;
        s->fir_damping = fd;
        s->fir_brightness = fb;
        s->fir_x1 = x1;
        s->fir_x2 = x2;
        s->dispersion_noise = dn;
        s->curved_bridge = cb;
        s->dc_x = dcx;
        s->dc_y = dcy;
        s->string_ptr = sp;
        s->stretch_ptr = ap;
    }
}
