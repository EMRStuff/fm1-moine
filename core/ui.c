/* Moine: la pantalla. 240 x 240 índices a una paleta de 16 colores; letra propia de 5 x 7 píxeles. */
#include "internal.h"

static uint8_t fb[MOINE_W * MOINE_H];

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
enum { C_BLACK, C_LINE, C_DIM, C_GRAY, C_WHITE, C_ACCENT, C_ACCENT_DIM, C_TEAL, C_NCOL };
static const uint16_t PAL[16] = {
    RGB565(10, 10, 14), RGB565(42, 42, 50), RGB565(90, 90, 102), RGB565(165, 165, 175),
    RGB565(240, 238, 232), RGB565(242, 150, 60), RGB565(110, 66, 28), RGB565(80, 200, 190),
};

const uint8_t *moine_framebuffer(void) { return fb; }
const uint16_t *moine_palette(void) { return PAL; }

/* ---- la letra: 7 filas de 5 bits por carácter ------------------------------------------------- */
static const char FONT_CHARS[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-+%:/#";
static const uint8_t FONT[][7] = {
    {0, 0, 0, 0, 0, 0, 0},
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},  /* A B */
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C},  /* C D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},  /* E F */
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  /* G H */
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},  /* I J */
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},  /* K L */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},  /* M N */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},  /* O P */
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},  /* Q R */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  /* S T */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},  /* U V */
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},  /* W X */
    {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},  /* Y Z */
    {0, 0, 0, 0, 0, 0x0C, 0x0C}, {0, 0, 0, 0x1F, 0, 0, 0}, {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0},   /* . - + */
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, {0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0},                 /* % : */
    {0, 0x01, 0x02, 0x04, 0x08, 0x10, 0}, {0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A},               /* / # */
};

static void rect(int x, int y, int w, int h, uint8_t c)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > MOINE_W) w = MOINE_W - x;
    if (y + h > MOINE_H) h = MOINE_H - y;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            fb[(y + j) * MOINE_W + x + i] = c;
}

static int glyph_index(char ch)
{
    int i;
    if (ch >= 'a' && ch <= 'z')
        ch = (char)(ch - 'a' + 'A');
    for (i = 0; FONT_CHARS[i]; i++)
        if (FONT_CHARS[i] == ch)
            return i;
    return 0;
}

static int text_w(const char *s, int scale)
{
    int n = 0;
    while (s[n])
        n++;
    return n ? n * 6 * scale - scale : 0;
}

static int text(int x, int y, int scale, const char *s, uint8_t c)   /* devuelve dónde acaba */
{
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *g = FONT[glyph_index(*s)];
        int r, b;
        for (r = 0; r < 7; r++)
            for (b = 0; b < 5; b++)
                if (g[r] >> (4 - b) & 1u)
                    rect(x + b * scale, y + r * scale, scale, scale, c);
    }
    return x;
}

static void num_text(int v, char *t)                 /* entero a texto, sin libc */
{
    char r[12];
    int n = 0, i = 0;
    if (v < 0) { t[i++] = '-'; v = -v; }
    do r[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 11);
    while (n) t[i++] = r[--n];
    t[i] = 0;
}

static int tenths(int x, int y, int v, uint8_t c)    /* 32 -> "3.2%"; -1 -> "--" (sin medida aún) */
{
    char t[16];
    int i;
    if (v < 0)
        return text(x, y, 2, "--", c);
    num_text(v / 10, t);
    for (i = 0; t[i]; i++)
        ;
    t[i++] = '.';
    t[i++] = (char)('0' + v % 10);
    t[i++] = '%';
    t[i] = 0;
    return text(x, y, 2, t, c);
}

void ui_init(void) { rect(0, 0, MOINE_W, MOINE_H, C_BLACK); }

/* ---- el osciloscopio -------------------------------------------------------------------------- */
#define SC_X 8
#define SC_Y 62
#define SC_W 224
#define SC_H 80

static void scope(void)
{
    uint32_t end = g_scope_at, start = end - SC_W - 256u, i, from = end - SC_W;
    int x, y_last = -1, mid = SC_Y + SC_H / 2;
    for (i = start + 1u; i < end - SC_W; i++)        /* un cruce por cero hacia arriba: la onda quieta */
        if (g_scope[(i - 1u) % SCOPE_N] < 0.0f && g_scope[i % SCOPE_N] >= 0.0f) { from = i; break; }
    rect(SC_X, SC_Y, SC_W, SC_H, C_BLACK);
    rect(SC_X, mid, SC_W, 1, C_LINE);
    for (x = 0; x < SC_W; x++) {
        float s = m_clampf(g_scope[(from + (uint32_t)x) % SCOPE_N], -1.0f, 1.0f);
        int y = mid - (int)(s * (float)(SC_H / 2 - 3));
        int a = y_last < 0 ? y : y_last, b = y;
        if (a > b) { int t = a; a = b; b = t; }
        rect(SC_X + x, a, 1, b - a + 1, C_ACCENT);
        y_last = y;
    }
}

/* ---- todo ------------------------------------------------------------------------------------- */
void ui_draw(uint32_t now_ms)
{
    char t[24];
    int k, x;
    rect(0, 0, MOINE_W, MOINE_H, C_BLACK);
    /* arriba: el nombre y el preset; en modo depuración, la CPU del audio */
    if (g_debug) {
        x = text(12, 16, 2, "CPU ", C_DIM);
        x = tenths(x, 16, g_cpu_avg, C_WHITE);
        x = text(x + 12, 16, 2, "MAX ", C_DIM);
        tenths(x, 16, g_cpu_max, g_cpu_max >= 700 ? C_ACCENT : C_WHITE);   /* 70 %: en naranja */
    } else {
        const char *p = moine_preset_name(g_set.preset);
        text(12, 12, 3, "MOINE", C_ACCENT);
        text(MOINE_W - 12 - text_w(p, 2), 16, 2, p, C_WHITE);
    }
    /* la razón y la octava */
    x = text(12, 42, 2, "RAZON ", C_DIM);
    text(x, 42, 2, RATIO_NAME[g_set.ratio & (NRATIOS - 1)], C_GRAY);
    t[0] = g_set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (g_set.octave < 0 ? -g_set.octave : g_set.octave));
    t[2] = 0;
    x = MOINE_W - 12 - text_w(t, 2);
    text(x - text_w("OCT ", 2) - 2, 42, 2, "OCT ", C_DIM);
    text(x, 42, 2, t, C_GRAY);
    /* la onda, o un mensaje encima */
    rect(SC_X - 1, SC_Y - 1, SC_W + 2, SC_H + 2, C_LINE);
    scope();
    if (g_toast_until && g_toast[0]) {
        int w = text_w(g_toast, 3);
        int s = w > SC_W - 8 ? 2 : 3;
        w = text_w(g_toast, s);
        rect(SC_X + 4, SC_Y + SC_H / 2 - 18, SC_W - 8, 36, C_ACCENT_DIM);
        text((MOINE_W - w) / 2, SC_Y + SC_H / 2 - 7 * s / 2, s, g_toast, C_WHITE);
    }
    /* las cuatro ruedas: nombre, valor y barra; la que se giró hace poco, encendida */
    for (k = 0; k < MOINE_NKNOBS; k++) {
        int cx = 6 + (k % 2) * 120, cy = 152 + (k / 2) * 44;
        int lit = g_last_knob == k && now_ms - g_last_knob_ms < 1000u;
        int v = g_set.knob[k], w = 70;               /* la barra; el número a su derecha */
        text(cx, cy, 2, KNOB_NAME[k], lit ? C_ACCENT : C_GRAY);
        num_text(v, t);
        text(cx + 110 - text_w(t, 2), cy + 20, 2, t, lit ? C_WHITE : C_DIM);
        rect(cx, cy + 23, w, 8, C_LINE);
        rect(cx, cy + 23, v * w / 127, 8, lit ? C_ACCENT : C_TEAL);
    }
}
