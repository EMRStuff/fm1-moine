/* Moine: la tira de abajo de la pantalla única (DISENO.md 3, 4.8 y 7, v1.5) y lo de arriba a la derecha.
 *   - a la izquierda, el recuadro: "JAM" en blanco o "CUR" en el color del theme;
 *   - en el centro, el grid pequeño: una fila de 16 casillas (con 8 pasos, 8 juntas en el centro de la
 *     pantalla: las que sobran se apagan desde el final mientras las demás se deslizan; con 32, una segunda fila que sale de la primera, la "mitosis"). Cada casilla, de 0 a 3 puntitos; el cursor
 *     es un marco y el cabezal, la casilla iluminada. En DRM enseña el sonido elegido de la batería: sus golpes, casillas en el
 *     color del theme; con 32 pasos, la mitad que no están enseñando las teclas, más apagada;
 *   - arriba a la derecha, en la fila del tempo: la CPU del audio (blanco) y la batería (el color del theme), dos barras enanas sin
 *     borde sobre una pista tenue (el color de los relojes); sin dato de batería (USB, la web), un tridente USB enano.
 *     "SAVED" las tapa mientras sale.
 * Todo va en la lista de trazos de scene.c (raster.c) como algo quieto: se dibuja en las franjas que se envían,
 * pero solo pide enviar sus filas cuando cambia lo que enseña (DISENO.md 4.8: solo se redibuja lo que cambia). */
#include "internal.h"

/* el recuadro JAM/CUR (con la palabra de scene_words.h) */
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
#define SPLIT_MS 300.0f                              /* lo que dura cada animación (32 pasos, y 8) */
#define GRID_X8 88                                   /* con 8 pasos: de 88 a 150, el centro de la pantalla */
#define STRIP_ROW0 222                               /* las filas de la tira (el recuadro y el grid) */
#define STRIP_ROW1 239

#define CELL_GREY 48                                 /* casilla */
#define CELL_BEAT 88                                 /* la primera de cada tiempo (4 pasos): 5, 9, 13... */
#define CELL_BAR 128                                 /* la primera del compás (16 pasos): 1 y 17 */
#define CELL_LIT 225                                 /* casilla del cabezal */
#define DOT_ON_GREY 255                              /* los puntitos sobre una casilla, y sobre la iluminada */
#define DOT_ON_LIT 0
#define DOT_W 1                                      /* cada puntito: DOT_W x DOT_H píxeles, nítido */
#define DOT_H 1

/* las barras de arriba a la derecha, pixel perfect: BAR_W x BAR_H px, acabando en x = 229 (como SAVED); la CPU en
 * y = CPU_Y y la batería en y = BAT_Y, dentro de la fila del tempo (sus cifras: y 10..19) */
#define BAR_X0 218
#define BAR_W 12
#define BAR_H 2
#define CPU_Y 12
#define BAT_Y 16
#define TRACK(c) (((c) * 55 + 50) / 100)             /* la pista: el color apagado de los relojes (tint(.55, 0)) */

/* lo que enseña la tira: si cambia, se vuelven a enviar sus filas */
typedef struct {
    int8_t mode, len, cursor, head, drum;
    uint8_t count[SEQ_STEPS];
    uint16_t split, half;                            /* la mitosis y el paso a 8, 0..1000 */
} shown_t;
static shown_t shown;
static int shown_ok;
static float split_x, half_x;                        /* las dos animaciones, 0..1: 1 = 32 pasos; 1 = 8 pasos */
static uint32_t anim_t;

static float sm(float x) { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

static void bar(int y, int fill, int r, int g, int b)   /* una barra: la pista y, encima, fill píxeles llenos */
{
    if (fill < BAR_W)
        dl_rect((float)(BAR_X0 + fill), (float)y, (float)(BAR_X0 + BAR_W), (float)(y + BAR_H), TRACK(THEME_R), TRACK(THEME_G), TRACK(THEME_B));
    if (fill > 0)
        dl_rect((float)BAR_X0, (float)y, (float)(BAR_X0 + fill), (float)(y + BAR_H), r, g, b);
}

static void usb_icon(int r, int g, int b)            /* el tridente USB, 12 x 5 px, donde va la batería */
{
    static const char *const ICON[5] = {
        "......##....",
        ".....#....#.",
        "############",
        "...#......#.",
        "....##......",
    };
    int x, y;
    for (y = 0; y < 5; y++)
        for (x = 0; x < BAR_W; x++)
            if (ICON[y][x] == '#') {
                int x1 = x;
                while (x1 + 1 < BAR_W && ICON[y][x1 + 1] == '#') x1++;   /* un rectángulo por tramo */
                dl_rect((float)(BAR_X0 + x), (float)(BAT_Y - 1 + y), (float)(BAR_X0 + x1 + 1), (float)(BAT_Y + y), r, g, b);
                x = x1;
            }
}

/* arriba a la derecha: SAVED (DISENO.md 1) o las barras de CPU y batería. Cambian poco y van en filas que se
 * envían siempre (las del tempo): no son quietas */
static void hud_draw(void)
{
    int cpu = g_cpu_avg, bat = g_battery;
    if (g_saved_until) {
        dl_saved();
        return;
    }
    if (g_debug)
        return;                                      /* ahí van las cifras de depuración */
    bar(CPU_Y, cpu < 0 ? 0 : (cpu * BAR_W + 500) / 1000 > BAR_W ? BAR_W : (cpu * BAR_W + 500) / 1000, 255, 255, 255);
    if (bat >= 0 && bat <= 3)
        bar(BAT_Y, bat * BAR_W / 3, THEME_R, THEME_G, THEME_B);
    else
        usb_icon(THEME_R, THEME_G, THEME_B);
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

static float toward(float x, float to, float d)     /* x hacia to, d como mucho */
{
    return x < to ? (x + d > to ? to : x + d) : (x - d < to ? to : x - d);
}

static void cell(int x, int y, int step, int count, int lit, float on, int hit)   /* on: 1 entera .. 0 apagada (la cola al pasar a 8); hit: un golpe de batería */
{
    static const int8_t DX[4][3] = {{0}, {3}, {2, 4}, {1, 3, 5}};   /* la columna de cada puntito en la casilla */
    int v = lit ? CELL_LIT : step % 16 == 0 ? CELL_BAR : step % 4 == 0 ? CELL_BEAT : CELL_GREY;
    int d = lit ? DOT_ON_LIT : DOT_ON_GREY, i, dy = (GRID_CELL - DOT_H) / 2;
    if (on <= 0.0f)
        return;
    v = (int)((float)v * on);
    d = (int)((float)d * on);
    if (hit) {
        if (!lit) {
            dl_rect((float)x, (float)y, (float)(x + GRID_CELL), (float)(y + GRID_CELL), (int)((float)THEME_R * on),
                    (int)((float)THEME_G * on), (int)((float)THEME_B * on));
            return;
        }
        dl_rect((float)x, (float)y, (float)(x + GRID_CELL), (float)(y + GRID_CELL), v, v, v);   /* el cabezal: el golpe, dentro */
        dl_rect((float)(x + 2), (float)(y + 2), (float)(x + GRID_CELL - 2), (float)(y + GRID_CELL - 2), THEME_R, THEME_G, THEME_B);
        return;
    }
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
    int seq = g_mode != MODE_JAM, drm = g_mode == MODE_DRM, rr = seq ? THEME_R : 255, gg = seq ? THEME_G : 255, bb = seq ? THEME_B : 255;
    int len = g_len, head = g_head, i;
    float split, half, cols, d;
    int ya, yb, gx, cur, nshow;

    /* lo que enseña ahora */
    for (i = 0; i < (int)sizeof s; i++)
        ((uint8_t *)&s)[i] = 0;
    d = shown_ok ? (float)(now - anim_t) / SPLIT_MS : 1.0f;   /* la primera vez, ya en su sitio: sin animación */
    if (d > 1.0f) d = 1.0f;
    anim_t = now;
    split_x = toward(split_x, len == SEQ_STEPS ? 1.0f : 0.0f, d);
    half_x = toward(half_x, len == 8 ? 1.0f : 0.0f, d);
    split = sm(split_x);
    half = sm(half_x);
    nshow = split_x > 0.0f ? SEQ_STEPS : half_x < 1.0f ? 16 : 8;   /* los pasos que se ven (también los que se van) */
    s.mode = (int8_t)g_mode;
    s.drum = (int8_t)(drm ? 1 + g_drum_sel : 0);
    s.len = (int8_t)len;
    cur = cursor_view();                             /* en JAM con el cursor en marcha, el cabezal */
    if (drm)
        cur = 16 * g_drum_page;                      /* (en DRM no hay cursor: la mitad que se ve en las teclas) */
    s.cursor = (int8_t)cur;
    s.head = (int8_t)(head >= 0 && head < len ? head : -1);
    s.split = (uint16_t)(split * 1000.0f + 0.5f);
    s.half = (uint16_t)(half * 1000.0f + 0.5f);
    for (i = 0; i < nshow; i++)
        s.count[i] = (uint8_t)(drm ? g_drum[i] >> g_drum_sel & 1 : STEP_COUNT(g_step[i]));
    hud_draw();
    if (!shown_ok || !same(&s, &shown)) {            /* cambió: se envían sus filas */
        dl_touch(STRIP_ROW0, STRIP_ROW1);
        shown = s;
        shown_ok = 1;
    }

    dl_quiet(1);
    {                                                /* el recuadro */
        float bx[10] = {BOX_X0, BOX_Y0, BOX_X1, BOX_Y0, BOX_X1, BOX_Y1, BOX_X0, BOX_Y1, BOX_X0, BOX_Y0};
        dl_poly(bx, 5, BOX_LINE, rr, gg, bb, 1.0f);
        dl_word(g_mode);
    }

    /* el grid: con 32, la fila de abajo (pasos 17..32) sale de la de arriba, de píxel en píxel */
    ya = GRID_Y + (int)m_floorf((float)(SPLIT_A - GRID_Y) * split + 0.5f);
    yb = GRID_Y + (int)m_floorf((float)(SPLIT_B - GRID_Y) * split + 0.5f);
    gx = GRID_X0 + (int)m_floorf((float)(GRID_X8 - GRID_X0) * half + 0.5f);
    cols = 16.0f - 8.0f * half;                      /* hasta qué columna se ve: la última, a medias */
#define HALF_ON(i) (drm && nshow > 16 && (i) / 16 != g_drum_page ? 0.45f : 1.0f)
#define COUNT(i) (drm ? 0 : s.count[i]), i == s.head
#define COL_ON(c) (cols - (float)(c) >= 1.0f ? 1.0f : cols - (float)(c))
    for (i = 16; i < nshow; i++)
        cell(gx + GRID_PITCH * (i - 16), yb, i, COUNT(i), COL_ON(i - 16) * HALF_ON(i), drm && s.count[i]);
    for (i = 0; i < (nshow < 16 ? nshow : 16); i++)
        cell(gx + GRID_PITCH * i, ya, i, COUNT(i), COL_ON(i) * HALF_ON(i), drm && s.count[i]);
#undef COL_ON
#undef COUNT
#undef HALF_ON
    if (!drm)
        frame(gx + GRID_PITCH * (cur % 16), cur >= 16 ? yb : ya, rr, gg, bb);   /* el cursor */
    dl_quiet(0);
}
