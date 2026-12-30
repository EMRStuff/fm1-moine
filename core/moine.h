/* Moine - firmware para el M-VAVE FM-1. La cara pública del motor portable.
 *
 * El motor (core/) no sabe nada del hardware. Un "port" le pasa el panel (teclas, botones, giros de
 * las ruedas, la rueda MASTER), le pide audio y le pide dibujar la pantalla. Tres ports lo usan sin cambiarlo:
 *   app/        el FM-1, sobre fm1-base
 *   port/host/  pruebas en el ordenador: escribe WAV e imágenes
 *   port/web/   el simulador del navegador (Emscripten)
 *
 * Reglas del motor: C99, float de precisión simple, sin libc, sin malloc.
 * Lo que hace el sinte lo decide docs/DISENO.md. Hecho: 3 voces de madera (un golpe y el resonador de
 * Rings) en el teclado y por MIDI, el Grid (DISENO.md 4), Octava - y +, MASTER y el modo de depuración. */
#pragma once
#include <stdint.h>

#define MOINE_W 240
#define MOINE_H 240
#define MOINE_NKEYS 27                  /* F3 .. G5 */
#define MOINE_MASTER_MAX 4096u          /* la rueda MASTER: 0..4096, como plat_master() de fm1-base */

/* el panel, en el orden de fm1-base (plat.h B_* y EN_*): el port del aparato lo pasa tal cual */
enum { MOINE_BTN_FX, MOINE_BTN_SEL, MOINE_BTN_ENV, MOINE_BTN_LFO, MOINE_BTN_EDIT, MOINE_BTN_GLO,
       MOINE_BTN_HOME, MOINE_BTN_SAVE, MOINE_BTN_ARP, MOINE_BTN_SEQ, MOINE_BTN_PLAY, MOINE_BTN_REC,
       MOINE_BTN_OCTDN, MOINE_BTN_OCTUP, MOINE_NBTN };
enum { MOINE_ENC_SELECT, MOINE_ENC_ALGO, MOINE_ENC_PRESET, MOINE_ENC_K1, MOINE_ENC_K2, MOINE_ENC_K3,
       MOINE_ENC_K4, MOINE_NENC };

void moine_init(uint32_t sample_rate);

/* lado del bucle principal (el panel) */
void moine_key(int key, int down, int velocity);     /* key 0 = F3; velocity 1..127 */
void moine_button(int btn, int down);
void moine_encoder(int enc, int detents);            /* + = sentido horario */
void moine_master(uint32_t pos);                     /* la posición de MASTER, 0..MOINE_MASTER_MAX */
void moine_midi(uint8_t status, uint8_t d1, uint8_t d2);
void moine_panic(void);                              /* todo en silencio ya */
void moine_toast(const char *text);                  /* un mensaje corto del port en pantalla (mayúsculas) */

/* la pantalla de entrada (el logotipo, la versión y la firma): el port la pide al encender, incluso antes de
 * moine_init, y puede enviarla ya con moine_band. moine_frame mueve su barra de carga (2,5 s, de adorno) y la deja
 * hasta que se toca una tecla, un botón o una rueda, o llega una nota MIDI: ese primer toque solo la quita. */
void moine_splash(void);
int moine_splash_now(void);                          /* 1: se ve (o se va a ver) la de entrada */

/* el theme (los colores, core/theme.h): 0 azul (el de partida), 1 rosa, 2 dorado. Un toque de GLO pasa al siguiente. Se guarda solo, sin
 * SAVE: moine_theme_pending da el número que hay que guardar (una vez, cuando se deja de tocar GLO) o -1. Al
 * encender, después de moine_init, el port le da el guardado a moine_theme_set (si no vale, no cambia nada). */
int moine_theme(void);
void moine_theme_set(int theme);
int moine_theme_pending(void);

/* SAVE (DISENO.md 1): un solo hueco. Al pulsar SAVE, moine_save_pending da 1 (una vez); el port guarda los
 * MOINE_SAVE_BYTES de moine_save_get donde pueda (el FM-1, en su memoria flash) y llama a moine_saved(1): la
 * pantalla dice "SAVED". Al encender, después de moine_init, el port le da lo guardado a moine_load (si lo hay):
 * patrón, largo, sonido, tempo y swing; parado, cursor en el paso 1, octava 0 y JAM. Reiniciar (GLO 5 s, "yes") también pide
 * guardar: el estado de partida, sin "SAVED". */
#define MOINE_SAVE_BYTES 370u
int moine_save_pending(void);
uint32_t moine_save_get(uint8_t *dst);               /* dst: MOINE_SAVE_BYTES; devuelve los bytes escritos */
void moine_saved(int ok);
int moine_load(const uint8_t *src, uint32_t n);      /* 0: cargado; -1: no vale (se queda lo de partida) */

/* lado del audio: n frames estéreo, con signo, 24 bits dentro de int32 (el formato de fm1-base).
 * gain_q12: el volumen que pone el port, 4096 = 1 (fm1-base lo calcula desde MASTER: APP_GAIN, el cuadrado). El motor
 * le da su curva y su tope (OUT_LEVEL, moine.c), y
 * lo suaviza para que girar MASTER no haga clic. */
void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
uint32_t moine_gain_q12(uint32_t pos);               /* MASTER -> volumen, la misma curva que fm1-base */

/* la pantalla: moine_frame devuelve 1 si el dibujo cambió y hay que enviarlo; moine_dirty_rows dice qué filas
 * (y0..y1, incluidas) pueden haber cambiado: basta con enviar esas. El port las pide por franjas: el motor no
 * guarda la pantalla de Instrumento entera, la dibuja franja a franja cuando se le pide. */
int moine_frame(uint32_t now_ms);
void moine_dirty_rows(int *y0, int *y1);
void moine_band(int y0, int rows, uint16_t *rgb565);     /* filas y0..y0+rows-1 en RGB565 (redondeado) */
uint32_t moine_band_lcd(int y0, uint16_t *out);       /* 20 filas desde y0 (múltiplo de 20) para la pantalla del FM-1 (bytes al
                                                      * revés); devuelve su resumen: igual que el de antes, igual dibujo */
void moine_band_rgb(int y0, int rows, uint8_t *rgb);     /* lo mismo en RGB de 8 bits (pruebas) */

/* luces */
uint32_t moine_key_leds(void);                       /* bit k = tecla k: las notas que toca el patrón; en DRM, sus pasos */
uint32_t moine_key_dim(void);                        /* las tenues (DRM: el principio de cada tiempo, los sonidos sin elegir) */
uint32_t moine_button_leds(void);                    /* bit b = MOINE_BTN_b */

/* modo de depuración: SEL mantenido + HOME lo enciende y lo apaga. Encendido, la pantalla muestra el % de
 * CPU que gasta el audio, que mide el port (el motor no sabe de relojes): avg y max en décimas de %. */
int moine_debug(void);                               /* 1 = encendido */
void moine_cpu(int avg_tenths, int max_tenths);
void moine_lcd(int pct, int fps);                    /* lo que gasta la pantalla, en %, y los fotogramas por segundo de verdad */
/* la batería, para su barra de arriba a la derecha: 0 (vacía) .. 3 (llena), como plat_battery de fm1-base; 4 (USB)
 * o -1 (sin leer): sin dato, se ve un tridente USB enano. La barra de CPU enseña la media de moine_cpu */
void moine_battery(int level);

/* para pruebas y simuladores */
int moine_volume(void);                              /* el volumen que se ve en pantalla, 0..100 */
int moine_octave(void);                              /* -2..+2 */
int moine_mode(void);                                /* 0 JAM, 1 CUR (el cursor), 2 DRM (la batería); botón SEQ */
int moine_cursor(void);                              /* el paso del cursor, 1..32 */
int moine_length(void);                              /* 8, 16 o 32 */
int moine_tempo(void);                               /* BPM */
int moine_swing(void);                               /* % */
int moine_playing(void);                             /* 1 = Play */
int moine_head(void);                                /* el paso que suena, 1..32 (0: parado) */
int moine_sounding(int note);                        /* 1: esa nota (MIDI) suena en alguna voz */
int moine_voices_active(void);                       /* voces que suenan, 0..3 */
int moine_knob(int k);                               /* ruedas de sonido 0..3 (Materia, Golpe, Mano, Espacio): 0..100 */
int moine_knob_now(int k);                           /* la rueda 0..3 como suena ahora (con su vaivén), 0..100 */
int moine_step_notes(int step);                      /* cuántas notas tiene el paso (1..32) */
int moine_step_note(int step, int i);                /* la nota i del paso (MIDI), -1 si no hay */
const char *moine_toast_now(void);                   /* "" si no hay */
int moine_saved_now(void);                           /* 1: "SAVED" en pantalla */
int moine_rec(void);                                 /* 1: grabando en JAM (la luz de REC) */
int moine_metro(void);                               /* 1: el metrónomo, encendido (GLO mantenido); suena con el patrón */
int moine_asking(void);                              /* la pregunta de reiniciar (GLO 5 s): 0 no se ve, 1 abierta, 2 yes, 3 no */
int moine_knob_range(int k, int *lo, int *hi);       /* 1: la rueda 0..3 se repite sola, entre lo y hi (0..100) */
int moine_page(void);                                /* 0 las ruedas mueven el sonido (en DRM, la batería), 1 el LFO, 2 los efectos (FX) */
int moine_fx(int k);                                 /* el efecto de la rueda 0..3: 0..100 */
int moine_drum_knob(int d);                          /* bombo, caja, platos y percusión: 0..100 */
int moine_drum_sel(void);                            /* el sonido que se escribe en DRM, 0..3 */
int moine_drum_step(int step);                       /* los sonidos del paso 1..16, un bit cada uno */
int moine_drum_head(void);                           /* el paso de la batería que suena, 1..16 (0: parado) */
int moine_lfo(int k);                                /* lo que mueve el LFO la rueda 0..3, a cada lado: 0..50 */
int moine_lfo_shape(void);                           /* 0 seno .. 100 cuadrado */
int moine_lfo_div(void);                             /* 0..8: 4, 2 y 1 compases, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16 */
int moine_lfo_phase(void);                           /* 0..350 grados */
int moine_follow(void);                              /* 1: el cursor de JAM va en marcha (sigue al cabezal) */
int moine_cursor_view(void);                         /* el paso que enseña el cursor, 1..32 */
void moine_knob_exact(int k, float pct);             /* una rueda de sonido a un valor con decimales (capturas) */
void moine_scene_reset(void);                        /* la pantalla de Instrumento como recién encendida (capturas) */
void moine_scene_note(int note, int velocity);       /* una nota solo para la pantalla, ya (capturas) */
