/* Moine: lo que la pantalla envía al port (DISENO.md 7, v1.5: una sola pantalla, el dibujo de scene.c) y la
 * letra propia de 5 x 7 píxeles (el modo de depuración). */
#include "internal.h"

/* 8 bits -> RGB565 redondeando (no se pierde luz): tablas en vez de 3 divisiones por píxel */
static uint16_t lut_r[256], lut_g[256], lut_b[256];
static uint16_t sw_r[256], sw_g[256], sw_b[256];     /* los mismos, con los bytes al revés */
#define SWAP(v) (uint16_t)((v) >> 8 | (v) << 8)
static void lut_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) {
        lut_r[i] = (uint16_t)(((i * 31u + 127u) / 255u) << 11);
        lut_g[i] = (uint16_t)(((i * 63u + 127u) / 255u) << 5);
        lut_b[i] = (uint16_t)((i * 31u + 127u) / 255u);
        sw_r[i] = SWAP(lut_r[i]);
        sw_g[i] = SWAP(lut_g[i]);
        sw_b[i] = SWAP(lut_b[i]);
    }
}
#define SW565(b) (uint32_t)(sw_r[(b)[0]] | sw_g[(b)[1]] | sw_b[(b)[2]])
#define TO565(r, g, b) (uint16_t)(lut_r[r] | lut_g[g] | lut_b[b])

void moine_band_rgb(int y0, int rows, uint8_t *rgb)
{
    while (rows > 0) {
        int n = rows > RASTER_ROWS ? RASTER_ROWS : rows, i, r, xa, xb;
        if (y0 + n > MOINE_H)
            n = MOINE_H - y0;
        if (n <= 0)
            return;
        raster_band(y0, n, rgb);
        for (r = 0; r < n; r++) {                    /* fuera de lo dibujado: negro */
            uint8_t *row = &rgb[r * MOINE_W * 3];
            raster_span(r, &xa, &xb);
            if (xb < xa) xa = MOINE_W, xb = MOINE_W - 1;
            for (i = 0; i < xa * 3; i++) row[i] = 0;
            for (i = (xb + 1) * 3; i < MOINE_W * 3; i++) row[i] = 0;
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
        int n = rows > RASTER_ROWS ? RASTER_ROWS : rows, i, r, xa, xb;
        if (y0 + n > MOINE_H)
            n = MOINE_H - y0;
        if (n <= 0)
            return;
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
        y0 += n;
        rows -= n;
        out += MOINE_W * n;
    }
}

/* lo mismo, listo para la pantalla del FM-1: cada color con sus dos bytes al revés, y devuelve una cifra que resume la franja (si
 * no cambia, no hace falta enviarla). Casi todo es negro: se mira de 4 en 4 píxeles. out, alineado a 4 bytes */
uint32_t moine_band_lcd(int y0, uint16_t *out)
{
    const uint8_t *tmp = raster_tmp();
    uint32_t h = 2166136261u;
    int r, i, xa, xb;
    raster_band(y0, RASTER_ROWS, raster_tmp());
    for (r = 0; r < RASTER_ROWS; r++) {
        const word_t *s = (const word_t *)(const void *)&tmp[r * MOINE_W * 3];
        word_t *o = (word_t *)(void *)&out[r * MOINE_W];
        raster_span(r, &xa, &xb);                    /* xa y xb + 1, múltiplos de 4 */
        if (xb < xa) xa = MOINE_W, xb = MOINE_W - 1;
        for (i = 0; i < xa / 2; i++) o[i] = 0u;
        for (i = (xb + 1) / 2; i < MOINE_W / 2; i++) o[i] = 0u;
        s += xa / 4 * 3;
        o += xa / 2;
        for (i = xa; i <= xb; i += 4, s += 3, o += 2) {
            if (!(s[0] | s[1] | s[2])) {
                o[0] = o[1] = 0u;
                continue;
            }
            {
                const uint8_t *b = (const uint8_t *)s;
                uint32_t p0 = SW565(b), p1 = SW565(b + 3), p2 = SW565(b + 6), p3 = SW565(b + 9);
                p0 |= p1 << 16;                      /* (el FM-1, el PC y la web: el byte bajo, primero) */
                p2 |= p3 << 16;
                o[0] = p0;
                o[1] = p2;
                h = (h ^ p0 ^ (uint32_t)((r << 8 | i) + 1)) * 16777619u;   /* y dónde está: lo negro no cuenta */
                h ^= h >> 15;
                h = (h ^ p2) * 16777619u;
                h ^= h >> 13;
            }
        }
    }
    return h;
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

void ui_init(void) { lut_init(); }
