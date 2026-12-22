/* Moine: la tira de abajo de la pantalla única (DISENO.md 3, 4.8 y 7, v1.5).
 *   - a la izquierda, el recuadro: "JAM" en blanco o "SEQ" en rosa;
 *   - en el centro, el grid pequeño: una fila de 16 casillas (con 8 pasos, solo las de los sitios pares; con
 *     32, una segunda fila que sale de la primera, la "mitosis"). Cada casilla, de 0 a 3 puntitos; el cursor
 *     es un marco y el cabezal, la casilla iluminada;
 *   - a la derecha, las notas del paso del cursor, de grave (abajo) a aguda (arriba), con la letra del tempo.
 *     Una sola nota queda a la altura del recuadro; las otras dos, encima (sobre el 4.º reloj: lo eligió
 *     Alberto el 22/12/2026).
 * Todo va en la lista de trazos de scene.c (raster.c) como algo quieto: se dibuja en las franjas que se envían,
 * pero solo pide enviar sus filas cuando cambia lo que enseña (DISENO.md 4.8: solo se redibuja lo que cambia). */
#include "internal.h"

/* el recuadro JAM/SEQ (con la palabra de scene_words.h) */
#define BOX_X0 6.5f
#define BOX_X1 38.5f
#define BOX_Y0 223.5f
#define BOX_Y1 238.5f
#define BOX_LINE 1.0f

/* el grid, pixel perfect (Alberto, 22/12/2026): casillas cuadradas de GRID_CELL x GRID_CELL píxeles enteros,
 * con GRID_GAP píxeles entre cada una, en horizontal y entre las dos filas. Una fila, desde GRID_Y (centrada con
 * el recuadro); con 32 pasos, la de arriba sube a SPLIT_A y la de abajo baja a SPLIT_B, de píxel en píxel
 * (la mitosis, SPLIT_MS). El cursor es un marco de 1 px por dentro de la casilla: no toca el hueco. */
#define GRID_CELL 7
#define GRID_GAP 1
#define GRID_PITCH (GRID_CELL + GRID_GAP)
#define GRID_X0 53                                   /* 16 casillas: de 53 a 179 (el centro, 116) */
#define GRID_Y 228                                   /* una fila: 228..234 (el centro, 231 = el del recuadro) */
#define SPLIT_A 224                                  /* dos filas: 224..230 y 232..238 */
#define SPLIT_B (SPLIT_A + GRID_PITCH)
#define SPLIT_MS 300u
#define STRIP_ROW0 222                               /* las filas de la tira (el recuadro y el grid) */
#define STRIP_ROW1 239

#define CELL_GREY 48                                 /* casilla */
#define CELL_LIT 225                                 /* casilla del cabezal */
#define DOT_ON_GREY 255                              /* los puntitos sobre una casilla, y sobre la iluminada */
#define DOT_ON_LIT 0
#define DOT_W 1                                      /* cada puntito: DOT_W x DOT_H píxeles, nítido */
#define DOT_H 1

/* las notas: alineadas a la derecha en NOTE_X1, la de abajo con el texto del recuadro (WORD_Y = 225 en
 * tools/screen_ref.mjs) y las demás NOTE_PITCH px más arriba cada una */
#define NOTE_X1 230.0f
#define NOTE_Y 225
#define NOTE_PITCH 15

/* lo que enseña la tira: si cambia, se vuelven a enviar sus filas */
typedef struct {
    int8_t mode, len, cursor, head;
    uint8_t count[SEQ_STEPS];
    uint16_t split;                                  /* la mitosis, 0..1000 */
    char notes[3][8];
} shown_t;
static shown_t shown;
static int shown_ok, len_seen;
static uint32_t split_t0;

static float sm(float x) { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

static void note_name(int n, char *out)              /* 60 -> "Do4" (el Do central: Do4) */
{
    static const char *const NAME[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
    const char *s = NAME[n % 12];
    int o = n / 12 - 1, k = 0;
    while (*s) out[k++] = *s++;
    if (o < 0) { out[k++] = '-'; o = -o; }
    out[k++] = (char)('0' + o);
    out[k] = 0;
}

static int same(const shown_t *a, const shown_t *b)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    uint32_t i;
    for (i = 0; i < sizeof *a; i++)
        if (x[i] != y[i])
            return 0;
    return 1;
}

static void cell(int x, int y, int count, int lit)
{
    static const int8_t DX[4][3] = {{0}, {3}, {2, 4}, {1, 3, 5}};   /* la columna de cada puntito en la casilla */
    int v = lit ? CELL_LIT : CELL_GREY, d = lit ? DOT_ON_LIT : DOT_ON_GREY, i, dy = (GRID_CELL - DOT_H) / 2;
    dl_rect((float)x, (float)y, (float)(x + GRID_CELL), (float)(y + GRID_CELL), v, v, v);
    for (i = 0; i < count; i++)
        dl_rect((float)(x + DX[count][i]), (float)(y + dy), (float)(x + DX[count][i] + DOT_W), (float)(y + dy + DOT_H), d, d, d);
}

static void frame(int x, int y, int r, int g, int b)   /* el marco del cursor: el borde de 1 px de la casilla */
{
    float x0 = (float)x, y0 = (float)y, x1 = (float)(x + GRID_CELL), y1 = (float)(y + GRID_CELL);
    dl_rect(x0, y0, x1, y0 + 1.0f, r, g, b);
    dl_rect(x0, y1 - 1.0f, x1, y1, r, g, b);
    dl_rect(x0, y0 + 1.0f, x0 + 1.0f, y1 - 1.0f, r, g, b);
    dl_rect(x1 - 1.0f, y0 + 1.0f, x1, y1 - 1.0f, r, g, b);
}

void strip_draw(uint32_t now)
{
    shown_t s;
    int seq = g_mode == MODE_SEQ, rr = seq ? SEQ_PINK_R : 255, gg = seq ? SEQ_PINK_G : 255, bb = seq ? SEQ_PINK_B : 255;
    int len = g_len, head = g_head, i, k, n, notes[3];
    uint32_t w;
    float split;
    int ya, yb;

    /* lo que enseña ahora */
    for (i = 0; i < (int)sizeof s; i++)
        ((uint8_t *)&s)[i] = 0;
    if (!shown_ok)
        len_seen = len;                              /* al encender (o tras cargar) con 32: sin mitosis */
    if (len == SEQ_STEPS && len_seen != SEQ_STEPS)
        split_t0 = now;
    len_seen = len;
    split = len == SEQ_STEPS ? sm((float)(now - split_t0) / (float)SPLIT_MS) : 0.0f;
    s.mode = (int8_t)seq;
    s.len = (int8_t)len;
    s.cursor = (int8_t)g_cursor;
    s.head = (int8_t)(head >= 0 && head < len ? head : -1);
    s.split = (uint16_t)(split * 1000.0f + 0.5f);
    for (i = 0; i < len; i++)
        s.count[i] = (uint8_t)STEP_COUNT(g_step[i]);
    w = g_step[g_cursor];
    n = STEP_COUNT(w);
    for (i = 0; i < n; i++) {                        /* de grave a aguda */
        int v = STEP_NOTE(w, i), j = i;
        while (j > 0 && notes[j - 1] > v) { notes[j] = notes[j - 1]; j--; }
        notes[j] = v;
    }
    for (i = 0; i < n; i++)
        note_name(notes[i], s.notes[i]);

    if (!shown_ok || !same(&s, &shown)) {            /* cambió: se envían sus filas (y las de las notas de antes) */
        int top = STRIP_ROW0, k0;
        for (k0 = 0; k0 < 3; k0++)
            if ((s.notes[k0][0] || (shown_ok && shown.notes[k0][0])) && NOTE_Y - NOTE_PITCH * k0 < top)
                top = NOTE_Y - NOTE_PITCH * k0;
        dl_touch(top, STRIP_ROW1);
        shown = s;
        shown_ok = 1;
    }

    dl_quiet(1);
    {                                                /* el recuadro */
        float bx[10] = {BOX_X0, BOX_Y0, BOX_X1, BOX_Y0, BOX_X1, BOX_Y1, BOX_X0, BOX_Y1, BOX_X0, BOX_Y0};
        dl_poly(bx, 5, BOX_LINE, rr, gg, bb, 1.0f);
        dl_word(seq);
    }

    /* el grid: con 32, la fila de abajo (pasos 17..32) sale de la de arriba, de píxel en píxel */
    ya = GRID_Y + (int)m_floorf((float)(SPLIT_A - GRID_Y) * split + 0.5f);
    yb = GRID_Y + (int)m_floorf((float)(SPLIT_B - GRID_Y) * split + 0.5f);
    if (len == SEQ_STEPS)
        for (i = 16; i < 32; i++)
            cell(GRID_X0 + GRID_PITCH * (i - 16), yb, s.count[i], i == s.head);
    for (i = 0; i < (len < 16 ? len : 16); i++)
        cell(GRID_X0 + GRID_PITCH * (len == 8 ? 2 * i : i), ya, s.count[i], i == s.head);
    {                                                /* el cursor */
        int c = g_cursor, col = len == 8 ? 2 * c : c % 16;
        frame(GRID_X0 + GRID_PITCH * col, c >= 16 ? yb : ya, rr, gg, bb);
    }

    /* las notas del paso del cursor, alineadas a la derecha */
    for (k = 0; k < n; k++)
        dl_text_right(NOTE_X1, NOTE_Y - NOTE_PITCH * k, s.notes[k], 255, 255, 255);
    dl_quiet(0);
}
