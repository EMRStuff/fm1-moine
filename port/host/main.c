/* Moine, port de escritorio: ejecuta el motor desde un guion y escribe lo que hizo (imágenes PPM y
 * sonido WAV). Sin hardware ni navegador: aquí se prueban el sonido y la pantalla.
 *
 *   moine_host CARPETA_SALIDA GUION.txt
 *
 * Palabras del guion (una orden por línea; # comenta):
 *   key K 1|0 [VEL]   pulsar / soltar la tecla K (0 = F3)
 *   btn B 1|0         pulsar / soltar el botón B (MOINE_BTN_*)
 *   enc E D           girar la rueda E (MOINE_ENC_*) D pasos
 *   midi S D1 D2      un mensaje MIDI (números en hexadecimal)
 *   run MS            avanzar MS milisegundos
 *   shot NOMBRE       guardar la pantalla en CARPETA/NOMBRE.ppm (los colores del FM-1, RGB565)
 *   shot888 NOMBRE    lo mismo en 24 bits (para compararla con la referencia)
 *   frames N          N fotogramas de pantalla de 40 ms, sin sonido
 *   knob K PCT        la rueda de sonido K (0..3) a PCT %, con decimales
 *   reset             el motor como recién encendido: patrón vacío, ruedas de partida (sin cargar nada)
 *   reboot            apagar y encender: lo de partida y después lo guardado con SAVE (si se guardó)
 *   splash            la pantalla de entrada, como al encender
 *   scenereset        la pantalla de Instrumento como recién encendida (con las ruedas de ahora)
 *   scenenote N V     la nota N con velocidad V, solo para la pantalla (play() de la referencia), ya
 *   wav NOMBRE        empezar a grabar el sonido en CARPETA/NOMBRE.wav (wavstop lo cierra)
 *   master POS        poner la rueda MASTER en POS (0..4096; al empezar, 3277 = 80 %)
 *   expect QUE N      comprobar: volume (0..100), octave, debug, toast (1 = hay un mensaje en pantalla),
 *                     mode (0 JAM, 1 CUR, 2 DRM), cursor, length, tempo, swing, playing, head (el paso
 *                     que suena, 0 parado), voices, notesP (cuántas notas tiene el paso P), noteP.I (su nota I),
 *                     knob0..knob3 (Materia, Golpe, Mano, Espacio: 0..100), leds (los botones encendidos),
 *                     saved (1: "SAVED" en pantalla), soundingN (1: la nota MIDI N suena en alguna voz),
 *                     rec (1: grabando en JAM), follow (1: el cursor de JAM en marcha), view (el paso que enseña el
 *                     cursor, 1..32),
 *                     theme (0 azul, 1 rosa, 2 dorado), splash (1: se ve la pantalla de entrada),
 *                     now0..now3 (las ruedas de sonido como suenan ahora, con su vaivén: 0..100)
 *                     page (1: la página del LFO; 2: la de FX), fx0..fx3, drumsel, drumknob0..3, drumhead (el paso de la batería que suena), drumP (los sonidos del paso P,
 *                     un bit cada uno), keys y dim (las teclas encendidas y las tenues), lfo0..lfo3 (su cantidad, 0..50), lfoshape, lfodiv, lfophase
 *                     (now, arc y lfo, del 4 al 7: las ruedas de la batería; lfoshape, lfodiv y lfophase, en DRM, los de su LFO)
 *   cpu AVG MAX       darle al motor una medida de CPU (décimas de %), como hace el port del aparato
 *   battery N         la batería como la da fm1-base: 0..3 (llena), 4 USB, -1 sin leer
 *   loud / quiet      comprobar que lo último que sonó (desde el último run) fue fuerte / silencio
 *   stereo            comprobar que en lo último que sonó la izquierda y la derecha son distintas
 *   mono              comprobar que en lo último que sonó la izquierda y la derecha son iguales
 *   level NOMBRE      escribir el pico de lo último que sonó, en dB (para medir, no comprueba nada)
 * Sale con 1 si alguna comprobación falla. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/moine.h"

#define SR 44100u
static uint32_t now_ms;
static FILE *wav;
static uint32_t wav_frames;
static const char *outdir = ".";
static int32_t peak, side;                           /* el pico, y el de la diferencia izquierda - derecha */
static int fails, checks;
static uint32_t master = 3277;

static void wav_header(FILE *f, uint32_t frames)
{
    uint32_t sr = SR, data = frames * 4u, riff = 36u + data, br = SR * 4u, fmtlen = 16;
    uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmtlen, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f);
    fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    fseek(f, 0, SEEK_END);
}

static void wav_close(void)
{
    if (!wav) return;
    wav_header(wav, wav_frames);
    fclose(wav);
    wav = NULL;
}

/* SAVE: lo guardado vive en la memoria del programa mientras dura el guion (reboot lo carga, como el FM-1 al
 * encender) */
static uint8_t saved[MOINE_SAVE_BYTES];
static int have_saved, saved_theme = -1;
static void frame(uint32_t ms)
{
    int t;
    moine_frame(ms);
    if ((t = moine_theme_pending()) >= 0)
        saved_theme = t;
    if (moine_save_pending()) {
        moine_save_get(saved);
        have_saved = 1;
        moine_saved(1);
    }
}

static void run(uint32_t ms)
{
    static int32_t buf[256 * 2];
    uint32_t target = now_ms + ms, made = 0, i;
    peak = side = 0;
    while (now_ms < target) {
        moine_render(buf, 256, moine_gain_q12(master));   /* 256 frames: el bloque del FM-1 (5,8 ms) */
        made += 256;
        for (i = 0; i < 512; i++) {
            int32_t a = buf[i] < 0 ? -buf[i] : buf[i];
            if (a > peak) peak = a;
            if (i & 1u) {
                int32_t d = buf[i] - buf[i - 1];
                if (d < 0) d = -d;
                if (d > side) side = d;
            }
            if (wav) { int16_t s = (int16_t)(buf[i] >> 8); fwrite(&s, 2, 1, wav); }
        }
        if (wav) wav_frames += 256;
        now_ms = (uint32_t)((uint64_t)made * 1000u / SR) + (target - ms);
        frame(now_ms);
    }
}

static void shot(const char *name, int full)        /* full: 24 bits; si no, lo que verá el FM-1 (RGB565) */
{
    char path[512];
    static uint16_t px[MOINE_W * MOINE_H];
    static unsigned char rgb[MOINE_W * MOINE_H * 3];
    FILE *f;
    int i;
    snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
    if (!(f = fopen(path, "wb"))) { perror(path); exit(2); }
    fprintf(f, "P6\n%d %d\n255\n", MOINE_W, MOINE_H);
    if (full)
        moine_band_rgb(0, MOINE_H, rgb);
    else {
        moine_band(0, MOINE_H, px);
        for (i = 0; i < MOINE_W * MOINE_H; i++) {
            unsigned c = px[i];
            rgb[3 * i] = (unsigned char)((((c >> 11) & 31u) * 255u + 15u) / 31u);
            rgb[3 * i + 1] = (unsigned char)((((c >> 5) & 63u) * 255u + 31u) / 63u);
            rgb[3 * i + 2] = (unsigned char)(((c & 31u) * 255u + 15u) / 31u);
        }
    }
    fwrite(rgb, 1, sizeof rgb, f);
    fclose(f);
}

static void frames(int n)                            /* n fotogramas de 40 ms, sin sonido (capturas) */
{
    while (n-- > 0) {
        now_ms += 40u;
        frame(now_ms);
    }
}

static void check(int line, const char *what, int got, int want)
{
    checks++;
    if (got == want) { printf("  ok %s == %d\n", what, want); return; }
    printf("  FALLO (línea %d) %s: esperaba %d, salió %d\n", line, what, want, got);
    fails++;
}

static int value_of(const char *w)
{
    if (!strcmp(w, "volume")) return moine_volume();
    if (!strcmp(w, "octave")) return moine_octave();
    if (!strcmp(w, "mode")) return moine_mode();
    if (!strcmp(w, "cursor")) return moine_cursor();
    if (!strcmp(w, "length")) return moine_length();
    if (!strcmp(w, "tempo")) return moine_tempo();
    if (!strcmp(w, "swing")) return moine_swing();
    if (!strncmp(w, "now", 3)) return moine_knob_now(atoi(w + 3));   /* con su vaivén */
    if (!strcmp(w, "playing")) return moine_playing();
    if (!strcmp(w, "head")) return moine_head();
    if (!strcmp(w, "voices")) return moine_voices_active();
    if (!strncmp(w, "sounding", 8)) return moine_sounding(atoi(w + 8));
    if (!strncmp(w, "knob", 4)) return moine_knob(atoi(w + 4));
    if (!strcmp(w, "leds")) return (int)moine_button_leds();
    if (!strncmp(w, "notes", 5)) return moine_step_notes(atoi(w + 5));
    if (!strncmp(w, "note", 4)) {                    /* noteP.I: la nota I (0..2) del paso P */
        const char *dot = strchr(w, '.');
        return dot ? moine_step_note(atoi(w + 4), atoi(dot + 1)) : -1;
    }
    if (!strcmp(w, "debug")) return moine_debug();
    if (!strcmp(w, "toast")) return moine_toast_now()[0] != 0;
    if (!strcmp(w, "theme")) return moine_theme();
    if (!strcmp(w, "splash")) return moine_splash_now();
    if (!strcmp(w, "saved")) return moine_saved_now();
    if (!strcmp(w, "rec")) return moine_rec();
    if (!strcmp(w, "metro")) return moine_metro();    /* 1: el metrónomo */
    if (!strcmp(w, "ask")) return moine_asking();
    if (!strcmp(w, "keys")) return (int)moine_key_leds();   /* las teclas iluminadas */
    if (!strncmp(w, "arc", 3)) { int lo, hi; return moine_knob_range(w[3] - '0', &lo, &hi) ? lo * 1000 + hi : 0; }   /* 20080: de 20 a 80 */
    if (!strcmp(w, "dim")) return (int)moine_key_dim();     /* las teclas tenues (DRM) */
    if (!strncmp(w, "fx", 2)) return moine_fx(atoi(w + 2));
    if (!strcmp(w, "drumhead")) return moine_drum_head();
    if (!strcmp(w, "drumsel")) return moine_drum_sel();
    if (!strncmp(w, "drumknob", 8)) return moine_drum_knob(atoi(w + 8));
    if (!strncmp(w, "drum", 4)) return moine_drum_step(atoi(w + 4));
    if (!strcmp(w, "page")) return moine_page();
    if (!strcmp(w, "lfoshape")) return moine_lfo_shape();
    if (!strcmp(w, "lfodiv")) return moine_lfo_div();
    if (!strcmp(w, "lfophase")) return moine_lfo_phase();
    if (!strncmp(w, "lfo", 3)) return moine_lfo(atoi(w + 3));
    if (!strcmp(w, "follow")) return moine_follow();
    if (!strcmp(w, "view")) return moine_cursor_view();
    fprintf(stderr, "expect: no conozco '%s'\n", w);
    exit(2);
}

int main(int argc, char **argv)
{
    char line[256], w[32], a[64];
    int b, c, n = 0;
    FILE *in;
    if (argc < 3) { fprintf(stderr, "uso: moine_host CARPETA GUION.txt\n"); return 2; }
    outdir = argv[1];
    if (!(in = fopen(argv[2], "r"))) { perror(argv[2]); return 2; }
    moine_init(SR);
    moine_master(master);
    while (fgets(line, sizeof line, in)) {
        int k;
        n++;
        a[0] = 0; b = c = 0;
        k = sscanf(line, "%31s %63s %d %d", w, a, &b, &c);
        if (k < 1 || w[0] == '#') continue;
        if (!strcmp(w, "key")) moine_key(atoi(a), b, k >= 4 ? c : 100);
        else if (!strcmp(w, "btn")) moine_button(atoi(a), b);
        else if (!strcmp(w, "enc")) moine_encoder(atoi(a), b);
        else if (!strcmp(w, "midi")) {
            unsigned s, d1, d2;
            if (sscanf(line, "%*s %x %x %x", &s, &d1, &d2) == 3) moine_midi((uint8_t)s, (uint8_t)d1, (uint8_t)d2);
        } else if (!strcmp(w, "cpu")) moine_cpu(atoi(a), b);
        else if (!strcmp(w, "lcd")) moine_lcd(atoi(a), b);
        else if (!strcmp(w, "battery")) moine_battery(atoi(a));
        else if (!strcmp(w, "run")) run((uint32_t)atoi(a));
        else if (!strcmp(w, "shot")) shot(a, 0);
        else if (!strcmp(w, "shot888")) shot(a, 1);
        else if (!strcmp(w, "frames")) frames(atoi(a));
        else if (!strcmp(w, "splash")) moine_splash();
        else if (!strcmp(w, "scenereset")) moine_scene_reset();
        else if (!strcmp(w, "reset")) moine_init(SR);    /* como recién encendido (el reloj sigue) */
        else if (!strcmp(w, "reboot")) {                  /* apagar y encender: carga lo guardado con SAVE */
            moine_init(SR);
            if (have_saved) moine_load(saved, sizeof saved);
            moine_theme_set(saved_theme);
        }
        else if (!strcmp(w, "ruedas")) {                  /* las cuatro ruedas a la vez, sin girarlas */
            int p[4], q;
            if (sscanf(line, "%*s %d %d %d %d", p, p + 1, p + 2, p + 3) == 4)
                for (q = 0; q < 4; q++) moine_knob_exact(q, (float)p[q]);
        }
        else if (!strcmp(w, "scenenote")) moine_scene_note(atoi(a), b);
        else if (!strcmp(w, "knob")) {
            float pct = 0.0f;
            if (sscanf(line, "%*s %*s %f", &pct) == 1) moine_knob_exact(atoi(a), pct);
        }
        else if (!strcmp(w, "wav")) {
            char path[512];
            wav_close();
            snprintf(path, sizeof path, "%s/%s.wav", outdir, a);
            if ((wav = fopen(path, "wb"))) wav_header(wav, 0);
            wav_frames = 0;
        } else if (!strcmp(w, "wavstop")) wav_close();
        else if (!strcmp(w, "master")) moine_master(master = (uint32_t)atoi(a));
        else if (!strcmp(w, "expect")) check(n, a, value_of(a), b);
        else if (!strcmp(w, "loud")) check(n, "suena", peak > 205000, 1);       /* > -32 dB, con MASTER al 80 % */
        else if (!strcmp(w, "quiet")) check(n, "silencio", peak < 520, 1);
        else if (!strcmp(w, "stereo")) check(n, "estéreo", side > peak / 10, 1);   /* los lados, distintos */
        else if (!strcmp(w, "mono")) check(n, "mono", side <= peak / 1000, 1);   /* los lados, iguales */
        else if (!strcmp(w, "level")) {                  /* el pico desde el último run, en dB (0 dB = el máximo) */
            int db = 0;
            float p = (float)peak / 8388607.0f;
            while (p < 1.0f && db > -120) { p *= 1.1220185f; db--; }   /* (1,122 = +1 dB) */
            printf("  nivel %s: pico %d dB\n", a, db);
        }
        else { fprintf(stderr, "línea %d: no conozco '%s'\n", n, w); return 2; }
    }
    fclose(in);
    wav_close();
    printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
