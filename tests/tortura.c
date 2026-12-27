/* Prueba de tortura del motor: teclas, botones, ruedas, MIDI, SAVE y datos guardados corruptos, todo al azar.
 * Se compila con los avisos de "comportamiento indefinido" (tests/tortura.sh): si el motor lee fuera de una tabla,
 * divide mal o el sonido deja de ser un número, el programa para con error.
 *   tortura SEMILLA SEGUNDOS_DE_RELOJ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../core/moine.h"

static uint32_t s;
static uint32_t rnd(uint32_t n)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s % n;
}

static void fail(const char *what, double t)
{
    printf("FALLO: %s (segundo simulado %.2f)\n", what, t);
    exit(1);
}

/* el vaivén de Mano: se repite, sin saltos en ningún punto de la vuelta, y se guarda; lo guardado antes (140 bytes, sin
 * vaivén) se sigue cargando */
static void vaiven(void)
{
    static int32_t lr[512];
    uint8_t r[MOINE_SAVE_BYTES];
    int i, last, top = 0, low = 100;
    moine_init(44100);
    moine_button(MOINE_BTN_PLAY, 1);
    for (i = 0; i < 1000; i++) {                         /* 100 BPM, 16 pasos: una vuelta, 413 bloques */
        if (i >= 100 && i < 120) moine_encoder(MOINE_ENC_K3, 1);
        if (i >= 180 && i < 200) moine_encoder(MOINE_ENC_K3, -1);
        moine_render(lr, 256, 4096);
    }
    last = moine_mano();
    for (i = 0; i < 1300; i++) {
        int m;
        moine_render(lr, 256, 4096);
        m = moine_mano();
        if (m - last > 4 || last - m > 4)
            fail("Mano salta al repetir su vaivén", i * 256.0 / 44100.0);
        last = m;
        top = m > top ? m : top;
        low = m < low ? m : low;
    }
    if (top != 80 || low != 40)
        fail("el vaivén de Mano no se repite entero", 0);
    moine_save_get(r);
    moine_init(44100);
    if (moine_load(r, 140) == 0)
        fail("acepta un registro nuevo cortado", 0);
    r[4] = 2;
    if (moine_load(r, 140) != 0 || moine_knob(2) != 40)
        fail("no carga lo guardado con la versión anterior", 0);
}

int main(int argc, char **argv)
{
    static int32_t lr[2 * 256 + 2];
    static uint16_t band[MOINE_W * 24 + 1];
    uint8_t save[MOINE_SAVE_BYTES], bad[MOINE_SAVE_BYTES];
    uint32_t blocks = 0, loads = 0, taken = 0, i, sounding = 0;
    int32_t peak = 0;
    time_t end;
    if (argc < 3)
        return 2;
    s = (uint32_t)atoi(argv[1]) * 2654435761u | 1u;
    end = time(0) + atoi(argv[2]);
    moine_init(44100);
    moine_save_get(save);
    while ((blocks & 1023u) || time(0) < end) {
        double t = blocks * 256.0 / 44100.0;
        /* el reloj empieza cerca del final de sus 32 bits: pasa por cero durante la prueba */
        uint32_t ms = (uint32_t)((uint64_t)blocks * 256000u / 44100u) + 0xFFFF0000u, n = rnd(8) ? 0 : 1 + rnd(6);
        while (n--)
            switch (rnd(9)) {
            case 0: case 1: case 2: moine_key((int)rnd(MOINE_NKEYS), (int)rnd(2), 1 + (int)rnd(127)); break;
            case 3: moine_button((int)rnd(MOINE_NBTN), (int)rnd(2)); break;
            case 4: case 5: moine_encoder((int)rnd(MOINE_NENC), (int)rnd(rnd(20) ? 9 : 2001) - (int)rnd(9)); break;
            case 6: moine_midi((uint8_t)rnd(256), (uint8_t)rnd(128), (uint8_t)rnd(128)); break;
            case 7: moine_master(rnd(MOINE_MASTER_MAX + 1)); break;
            case 8: moine_battery((int)rnd(6) - 1); moine_cpu((int)rnd(2000), (int)rnd(5000)); break;
            }
        if (moine_save_pending()) {
            if (moine_save_get(save) > MOINE_SAVE_BYTES)
                fail("SAVE escribe de más", t);
            moine_saved((int)rnd(2));
        }
        if (!rnd(2000)) {                               /* encender con datos buenos, tocados o basura */
            uint32_t kind = rnd(3);
            memcpy(bad, save, sizeof bad);
            if (kind == 1)
                for (i = 1 + rnd(4); i; i--)
                    bad[rnd(sizeof bad)] = (uint8_t)rnd(256);
            if (kind == 2)
                for (i = 5; i < sizeof bad; i++)
                    bad[i] = (uint8_t)rnd(256);
            if (rnd(2))
                moine_splash();
            moine_init(44100);
            loads++;
            if (moine_load(bad, sizeof bad) == 0)
                taken++;
            else if (kind == 0)
                fail("no acepta lo que guardó", t);
        }
        lr[512] = lr[513] = 0x55AA1234;
        moine_render(lr, 256, moine_gain_q12(rnd(200) ? MOINE_MASTER_MAX : 0));
        if (lr[512] != 0x55AA1234 || lr[513] != 0x55AA1234)
            fail("el audio escribe fuera de su bloque", t);
        for (i = 0; i < 512; i++) {
            int32_t a = lr[i] < 0 ? -lr[i] : lr[i];
            if (a > peak)
                peak = a;
        }
        if (peak > 8388607)
            fail("el sonido pasa del máximo", t);
        if (moine_voices_active() < 0 || moine_voices_active() > 3)
            fail("número de voces imposible", t);
        sounding += moine_voices_active() > 0;
        if (blocks % 7u == 0 && moine_frame(ms) && !rnd(20)) {
            int y = 24 * (int)rnd(10);
            band[MOINE_W * 24] = 0x5AA5;
            moine_band(y, 24, band);
            if (band[MOINE_W * 24] != 0x5AA5)
                fail("la pantalla escribe fuera de su franja", t);
        }
        if (moine_mano() < 0 || moine_mano() > 100)
            fail("Mano fuera de sitio", t);
        blocks++;
    }
    vaiven();
    /* después de todo eso: el pánico calla y una nota vuelve a sonar */
    moine_init(44100);
    moine_panic();
    for (i = 0; i < 400; i++)
        moine_render(lr, 256, 4096);
    for (i = 0; i < 512; i++)
        if (lr[i] > 2000 || lr[i] < -2000)
            fail("no se calla", 0);
    printf("semilla %s: %.0f minutos simulados, con sonido el %u %%, %u encendidos (%u con datos aceptados), pico %.3f: bien\n",
           argv[1], blocks * 256.0 / 44100.0 / 60.0, (unsigned)(100.0 * sounding / blocks), loads, taken,
           peak / 8388607.0);
    return 0;
}
