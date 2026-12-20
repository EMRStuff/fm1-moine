/* Moine: el sonido. FM de dos operadores, 8 voces.
 *
 * Cada voz tiene una portadora (el tono que se oye) y un modulador que mueve su fase (el brillo).
 * El modulador va a RATIO[ALGO] veces la frecuencia de la nota. Su fuerza (BRILLO) cae con el
 * tiempo (CAIDA), como en un piano o una campana. El volumen sube (ATAQUE) y baja al soltar (SOLTAR).
 *
 * Hilos: synth_note_on/off y synth_all_off vienen del bucle principal y van a una cola; synth_render
 * (el audio) la vacía al empezar cada bloque. Así el audio es el único que toca las voces. */
#include "internal.h"

const float RATIO[NRATIOS] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 3.5f, 4.0f, 7.0f};
const char *const RATIO_NAME[NRATIOS] = {"0.5", "1", "1.5", "2", "3", "3.5", "4", "7"};

float g_sine[SINE_N + 1];
float g_scope[SCOPE_N];
volatile uint32_t g_scope_at;

static float sr = 44100.0f;

/* ---- la cola: un escritor (bucle principal), un lector (audio) -------------------------------- */
enum { EV_ON, EV_OFF, EV_ALL_OFF };
typedef struct { uint8_t type, note, vel, rsv; } ev_t;
#define QN 64u
static ev_t q[QN];
static volatile uint32_t q_head, q_tail;

static void push(uint8_t type, int note, int vel)
{
    uint32_t h = q_head;
    if (h - q_tail >= QN)
        return;                                       /* llena: se pierde (no debería pasar) */
    q[h % QN].type = type;
    q[h % QN].note = (uint8_t)(note & 127);
    q[h % QN].vel = (uint8_t)(vel & 127);
    q_head = h + 1u;
}

void synth_note_on(int note, int velocity) { push(EV_ON, note, velocity < 1 ? 1 : velocity); }
void synth_note_off(int note) { push(EV_OFF, note, 0); }
void synth_all_off(void) { push(EV_ALL_OFF, 0, 0); }

/* ---- las voces -------------------------------------------------------------------------------- */
enum { ST_OFF, ST_ATTACK, ST_HOLD, ST_RELEASE };
typedef struct {
    uint8_t state, note;
    uint32_t age;                                     /* para robar la más vieja */
    uint32_t ph_c, ph_m, inc_c, inc_m;
    float amp, vel, mod;                              /* volumen, fuerza de la nota, envolvente del brillo */
} voice_t;
static voice_t v[NVOICES];
static uint32_t age_now;
static int active;

static float note_hz(int note) { return 440.0f * m_exp2f((float)(note - 69) * (1.0f / 12.0f)); }
static uint32_t hz_inc(float hz) { return (uint32_t)(hz * (4294967296.0f / sr)); }

static void voice_start(int note, int vel)
{
    int i, pick = -1;
    uint32_t oldest = 0;
    for (i = 0; i < NVOICES; i++)                     /* la misma nota otra vez: esa voz */
        if (v[i].state != ST_OFF && v[i].note == note) { pick = i; break; }
    if (pick < 0)
        for (i = 0; i < NVOICES; i++)
            if (v[i].state == ST_OFF) { pick = i; break; }
    if (pick < 0)                                     /* todas ocupadas: la más vieja */
        for (i = 0; i < NVOICES; i++)
            if (age_now - v[i].age >= oldest) { oldest = age_now - v[i].age; pick = i; }
    {
        voice_t *w = &v[pick];
        float hz = note_hz(note);
        w->note = (uint8_t)note;
        w->age = age_now++;
        w->inc_c = hz_inc(hz);
        w->inc_m = hz_inc(hz * RATIO[g_set.ratio & (NRATIOS - 1)]);
        w->vel = (float)vel * (1.0f / 127.0f);
        w->mod = 1.0f;
        if (w->state == ST_OFF) {
            w->ph_c = 0;
            w->ph_m = 0;
            w->amp = 0.0f;
        }
        w->state = ST_ATTACK;
    }
}

static void drain(void)
{
    while (q_tail != q_head) {
        ev_t e = q[q_tail % QN];
        int i;
        q_tail++;
        if (e.type == EV_ON)
            voice_start(e.note, e.vel);
        else if (e.type == EV_OFF) {
            for (i = 0; i < NVOICES; i++)
                if (v[i].note == e.note && (v[i].state == ST_ATTACK || v[i].state == ST_HOLD))
                    v[i].state = ST_RELEASE;
        } else
            for (i = 0; i < NVOICES; i++)
                v[i].state = ST_RELEASE;
    }
}

void synth_init(uint32_t sample_rate)
{
    /* la tabla de seno sin libc y solo con float (el FM-1 no tiene double en hardware): cada valor con
     * su serie de Taylor hasta x^11 en [-pi/2, pi/2], donde el error es menor de 1e-7 */
    int i;
    for (i = 0; i < SINE_N; i++) {
        float x = 6.2831853f * (float)i / (float)SINE_N, x2;
        if (x > 3.1415927f) x -= 6.2831853f;             /* a [-pi, pi] */
        if (x > 1.5707963f) x = 3.1415927f - x;          /* sin(pi - x) = sin(x): a [-pi/2, pi/2] */
        else if (x < -1.5707963f) x = -3.1415927f - x;
        x2 = x * x;
        g_sine[i] = x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f *
                    (1.0f - x2 / 110.0f)))));
    }
    g_sine[SINE_N] = g_sine[0];
    sr = (float)(sample_rate ? sample_rate : 44100u);
    for (i = 0; i < NVOICES; i++)
        v[i].state = ST_OFF;
    q_head = q_tail = 0;
}

int synth_voices_active(void) { return active; }

static float knob01(int k) { return (float)g_set.knob[k] * (1.0f / 127.0f); }

/* un tiempo de 0..1 de rueda: de lo, cuadrático, hasta lo + span segundos */
static float knob_time(int k, float lo, float span) { float t = knob01(k); return lo + span * t * t; }

void synth_render(int32_t *lr, uint32_t n)
{
    uint32_t i;
    int k, act = 0;
    /* los coeficientes, una vez por bloque, de las ruedas */
    float b = knob01(0), index = 9.0f * b * b;                        /* BRILLO: radianes de modulación */
    float mod_k = m_expf(-1.0f / (knob_time(1, 0.02f, 3.0f) * sr));    /* CAIDA */
    float att = 1.0f / (knob_time(2, 0.002f, 2.0f) * sr);              /* ATAQUE: subida lineal */
    float rel = m_expf(-5.0f / (knob_time(3, 0.01f, 3.0f) * sr));      /* SOLTAR: 5 constantes de tiempo */
    uint32_t at = g_scope_at;
    drain();
    for (i = 0; i < n; i++) {
        float mix = 0.0f;
        for (k = 0; k < NVOICES; k++) {
            voice_t *w = &v[k];
            float m, off, s;
            if (w->state == ST_OFF)
                continue;
            if (w->state == ST_ATTACK) {
                w->amp += att;
                if (w->amp >= 1.0f) { w->amp = 1.0f; w->state = ST_HOLD; }
            } else if (w->state == ST_RELEASE) {
                w->amp *= rel;
                if (w->amp < 0.0005f) { w->state = ST_OFF; continue; }
            }
            w->mod = 0.12f + (w->mod - 0.12f) * mod_k;             /* cae hasta un 12% del brillo */
            m = m_sin_phase(w->ph_m) * index * w->mod * (0.4f + 0.6f * w->vel);
            off = m * 0.15915494f;                                  /* radianes -> vueltas */
            off -= (float)(int32_t)off;
            if (off < 0.0f) off += 1.0f;
            s = m_sin_phase(w->ph_c + (uint32_t)(off * 4294967040.0f));
            mix += s * w->amp * w->vel;
            w->ph_c += w->inc_c;
            w->ph_m += w->inc_m;
        }
        mix *= 0.3f;
        /* un recorte suave: varias voces fuertes no se rompen */
        if (mix > 3.0f) mix = 1.0f;
        else if (mix < -3.0f) mix = -1.0f;
        else mix = mix * (27.0f + mix * mix) / (27.0f + 9.0f * mix * mix);
        g_scope[at++ % SCOPE_N] = mix;
        lr[2 * i] = lr[2 * i + 1] = (int32_t)(mix * 7549746.0f);   /* 0.9 de la escala de 24 bits */
    }
    g_scope_at = at;
    for (k = 0; k < NVOICES; k++)
        act += v[k].state != ST_OFF;
    active = act;
}
