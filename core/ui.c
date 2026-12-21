/* Moine: la pantalla. 240 x 240 índices a una paleta de 16 colores; letra propia de 5 x 7 píxeles. */
#include "internal.h"

screen_mem_t g_screen;                               /* (internal.h: compartida con raster.c) */
#define fb (g_screen.fb)

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
enum { C_BLACK, C_LINE, C_DIM, C_GRAY, C_WHITE, C_ACCENT, C_ACCENT_DIM, C_TEAL, C_RED, C_CELL, C_HEAD, C_NCOL };
static const uint16_t PAL[16] = {
    RGB565(10, 10, 14), RGB565(42, 42, 50), RGB565(90, 90, 102), RGB565(165, 165, 175),
    RGB565(240, 238, 232), RGB565(242, 150, 60), RGB565(110, 66, 28), RGB565(80, 200, 190),
    RGB565(235, 60, 50), RGB565(30, 30, 38), RGB565(120, 74, 34),
};

/* ---- lo que el port envía a la pantalla, por franjas --------------------------------------------- *
 * Grid: la imagen de 16 colores de este archivo. Instrumento: el dibujo de scene.c (raster.c, 24 bits). */
/* 8 bits -> RGB565 redondeando (no se pierde luz): tablas en vez de 3 divisiones por píxel */
static uint16_t lut_r[256], lut_g[256], lut_b[256];
static void lut_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) {
        lut_r[i] = (uint16_t)(((i * 31u + 127u) / 255u) << 11);
        lut_g[i] = (uint16_t)(((i * 63u + 127u) / 255u) << 5);
        lut_b[i] = (uint16_t)((i * 31u + 127u) / 255u);
    }
}
#define TO565(r, g, b) (uint16_t)(lut_r[r] | lut_g[g] | lut_b[b])

void moine_band_rgb(int y0, int rows, uint8_t *rgb)
{
    while (rows > 0) {
        int n = rows > RASTER_ROWS ? RASTER_ROWS : rows, i;
        if (y0 + n > MOINE_H)
            n = MOINE_H - y0;
        if (n <= 0)
            return;
        if (g_mode == MODE_INSTRUMENT) {
            int r, xa, xb;
            raster_band(y0, n, rgb);
            for (r = 0; r < n; r++) {                /* fuera de lo dibujado: negro */
                uint8_t *row = &rgb[r * MOINE_W * 3];
                raster_span(r, &xa, &xb);
                if (xb < xa) xa = MOINE_W, xb = MOINE_W - 1;
                for (i = 0; i < xa * 3; i++) row[i] = 0;
                for (i = (xb + 1) * 3; i < MOINE_W * 3; i++) row[i] = 0;
            }
        } else
            for (i = 0; i < MOINE_W * n; i++) {
                uint32_t c = PAL[fb[y0 * MOINE_W + i] & 15u];
                rgb[3 * i] = (uint8_t)((((c >> 11) & 31u) * 255u + 15u) / 31u);
                rgb[3 * i + 1] = (uint8_t)((((c >> 5) & 63u) * 255u + 31u) / 63u);
                rgb[3 * i + 2] = (uint8_t)(((c & 31u) * 255u + 15u) / 31u);
            }
        y0 += n;
        rows -= n;
        rgb += MOINE_W * n * 3;
    }
}

void moine_band(int y0, int rows, uint16_t *out)
{
    uint8_t *tmp = raster_tmp();
    while (rows > 0) {
        int n = rows > RASTER_ROWS ? RASTER_ROWS : rows, i;
        if (y0 + n > MOINE_H)
            n = MOINE_H - y0;
        if (n <= 0)
            return;
        if (g_mode == MODE_INSTRUMENT) {
            int r, xa, xb;
            raster_band(y0, n, tmp);
            for (r = 0; r < n; r++) {
                const uint8_t *row = &tmp[r * MOINE_W * 3];
                uint16_t *o = &out[r * MOINE_W];
                raster_span(r, &xa, &xb);
                if (xb < xa) xa = MOINE_W, xb = MOINE_W - 1;
                for (i = 0; i < xa; i++) o[i] = 0;                 /* fuera de lo dibujado: negro */
                for (i = xa; i <= xb; i++)
                    o[i] = TO565(row[3 * i], row[3 * i + 1], row[3 * i + 2]);
                for (i = xb + 1; i < MOINE_W; i++) o[i] = 0;
            }
        } else
            for (i = 0; i < MOINE_W * n; i++)
                out[i] = PAL[fb[y0 * MOINE_W + i] & 15u];
        y0 += n;
        rows -= n;
        out += MOINE_W * n;
    }
}

/* ---- la letra: 7 filas de 5 bits por carácter ------------------------------------------------- */
static const char FONT_CHARS[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-+%:/#aeilo";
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
    {0, 0, 0x0E, 0x01, 0x0F, 0x11, 0x0F}, {0, 0, 0x0E, 0x11, 0x1F, 0x10, 0x0E},                     /* a e */
    {0x04, 0, 0x0C, 0x04, 0x04, 0x04, 0x0E}, {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},             /* i l */
    {0, 0, 0x0E, 0x11, 0x11, 0x11, 0x0E},                                                            /* o */
};

const uint8_t *ui_font57(char ch);
static int glyph_index(char ch);
const uint8_t *ui_font57(char ch) { return FONT[glyph_index(ch)]; }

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

static int glyph_index(char ch)                      /* las minúsculas que no hay: en mayúscula */
{
    int i;
    for (i = 0; FONT_CHARS[i]; i++)
        if (FONT_CHARS[i] == ch)
            return i;
    if (ch >= 'a' && ch <= 'z')
        return glyph_index((char)(ch - 'a' + 'A'));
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

void ui_init(void)
{
    lut_init();
    rect(0, 0, MOINE_W, MOINE_H, C_BLACK);
}

/* ---- las tres partes de la pantalla: arriba, la rejilla y abajo (filas) ------------------------- */
#define TOP_Y0 0
#define TOP_Y1 49
#define GRID_Y0 50
#define GRID_Y1 165
#define BOT_Y0 166
#define BOT_Y1 239

static void str_cpy(char *t, const char *s) { while ((*t++ = *s++) != 0) ; }
static void str_add(char *t, const char *s) { while (*t) t++; str_cpy(t, s); }
static void num_add(char *t, int v) { while (*t) t++; num_text(v, t); }

/* arriba (DISENO.md 4.8): "PASO x/y" y "REC" en rojo; debajo, tempo, swing y octava.
 * En modo depuración, la primera línea es la CPU del audio. */
static void draw_top(void)
{
    char t[32];
    int x;
    rect(0, TOP_Y0, MOINE_W, TOP_Y1 - TOP_Y0 + 1, C_BLACK);
    if (g_debug) {
        x = text(8, 6, 2, "CPU ", C_DIM);
        x = tenths(x, 6, g_cpu_avg, C_WHITE);
        x = text(x + 10, 6, 2, "MAX ", C_DIM);
        tenths(x, 6, g_cpu_max, g_cpu_max >= 700 ? C_ACCENT : C_WHITE);   /* 70 %: en naranja */
    } else if (g_mode == MODE_GRID) {
        str_cpy(t, "PASO ");
        num_add(t, g_cursor + 1);
        str_add(t, "/");
        num_add(t, g_len);
        text(8, 6, 2, t, C_WHITE);
        if (g_rec)
            text(MOINE_W - 8 - text_w("REC", 2), 6, 2, "REC", C_RED);
    }
    t[0] = 0;
    num_add(t, g_bpm);
    str_add(t, "BPM SW");
    num_add(t, g_swing);
    str_add(t, "% OCT");
    str_add(t, g_octave > 0 ? "+" : "");
    num_add(t, g_octave);
    text(8, 28, 2, t, C_GRAY);
    rect(0, TOP_Y1, MOINE_W, 1, C_LINE);
}

/* la rejilla: 16 casillas por fila; con 8 pasos, una fila de 8 más grandes; con 32, dos filas de 16.
 * Cada casilla, de 1 a 3 puntos según sus notas. Cursor = marco (rojo al grabar); cabezal = iluminada. */
static void draw_grid(void)
{
    int len = g_len, per_row = len == 8 ? 8 : 16, rows = len == 32 ? 2 : 1;
    int pitch = MOINE_W / per_row, cw = pitch - 2, ch = rows == 2 ? 44 : len == 8 ? 60 : 50;
    int y_first = rows == 2 ? GRID_Y0 + 10 : GRID_Y0 + (GRID_Y1 - GRID_Y0 + 1 - ch) / 2;
    int head = g_head, i;
    rect(0, GRID_Y0, MOINE_W, GRID_Y1 - GRID_Y0 + 1, C_BLACK);
    if (g_mode != MODE_GRID) {                       /* Instrumento: el nombre (el objeto llegará con DISENO.md 7) */
        text((MOINE_W - text_w("MOINE", 5)) / 2, 90, 5, "MOINE", C_ACCENT);
        return;
    }
    for (i = 0; i < len; i++) {
        uint32_t w = g_step[i];
        int n = STEP_COUNT(w), k;
        int x = (i % per_row) * pitch + 1, y = y_first + (i / per_row) * (ch + 12);
        int dot = len == 8 ? 8 : 5, gap = (ch - 3 * dot) / 4;
        rect(x, y, cw, ch, i == head ? C_HEAD : C_CELL);
        for (k = 0; k < n; k++)                      /* los puntos, de abajo arriba */
            rect(x + (cw - dot) / 2, y + ch - (k + 1) * (dot + gap), dot, dot, C_WHITE);
        if (i == g_cursor) {
            uint8_t c = g_rec ? C_RED : C_WHITE;
            rect(x, y, cw, 2, c);
            rect(x, y + ch - 2, cw, 2, c);
            rect(x, y, 2, ch, c);
            rect(x + cw - 2, y, 2, ch, c);
        }
    }
}

/* abajo: un mensaje de las ruedas, si lo hay, y los nombres de las notas del paso del cursor */
static const char *const NOTE_NAME[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};

static void draw_bottom(void)
{
    char t[40];
    rect(0, BOT_Y0, MOINE_W, BOT_Y1 - BOT_Y0 + 1, C_BLACK);
    if (g_toast_until && g_toast[0]) {
        int s = text_w(g_toast, 3) > MOINE_W - 16 ? 2 : 3;
        text((MOINE_W - text_w(g_toast, s)) / 2, BOT_Y0 + 6, s, g_toast, C_WHITE);
    }
    if (g_mode == MODE_GRID) {
        uint32_t w = g_step[g_cursor];
        int n = STEP_COUNT(w), k;
        t[0] = 0;
        for (k = 0; k < n; k++) {                    /* MIDI 60 = Do4 */
            int note = STEP_NOTE(w, k);
            if (k)
                str_add(t, " ");
            str_add(t, NOTE_NAME[note % 12]);
            num_add(t, note / 12 - 1);
        }
        if (!n)
            str_cpy(t, "-");
        text((MOINE_W - text_w(t, 2)) / 2, BOT_Y0 + 44, 2, t, C_GRAY);
    }
}

void ui_draw(uint32_t now_ms, int parts, int *y0, int *y1)
{
    (void)now_ms;
    *y0 = MOINE_H;
    *y1 = -1;
    if (parts & UI_TOP) { draw_top(); *y0 = TOP_Y0; *y1 = TOP_Y1; }
    if (parts & UI_GRID) {
        draw_grid();
        if (*y0 > GRID_Y0) *y0 = GRID_Y0;
        *y1 = GRID_Y1;
    }
    if (parts & UI_BOTTOM) {
        draw_bottom();
        if (*y0 > BOT_Y0) *y0 = BOT_Y0;
        *y1 = BOT_Y1;
    }
}
