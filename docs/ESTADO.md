# Estado de Moine

**Fecha:** 21 de diciembre de 2026 · Probado solo en el ordenador y en el simulador web. No se ha flasheado nada en el FM-1.

## 1. Hecho y funciona (en el simulador)

- **Pantalla y volumen:** la rueda MASTER cambia el volumen y lo enseña en pantalla. SEL + HOME abre el modo de depuración.
- **Sonido:** 3 voces de "objeto golpeado": un golpe o un roce de ruido hace sonar un resonador, como en Rings.
  - OCT− y OCT+ suben y bajan la octava (de −2 a +2).
  - Un teclado MIDI externo también suena.
- **Ruedas de sonido:** al girarlas, la pantalla enseña el nombre y el valor.
  - KNOB1 Materia: madera → metal → cristal.
  - KNOB2 Golpe: entrada suave → golpe seco.
  - KNOB3 Aliento: nota corta → sostenida tipo pad.
  - KNOB4 Inquietud: chispas en las colas.
- **Grid:** patrón de 8, 16 o 32 pasos.
  - PLAY arranca y para; REC graba una nota o un acorde en el paso del cursor.
  - SEQ cambia entre Grid e Instrumento; EDIT cambia el largo.
  - Tempo con SELECT, swing con ALGORITHM, cursor con PRESETS.
- **Luces:** PLAY se enciende mientras suena el patrón; REC, mientras grabas.
- **Gasto:**
  - procesador: 57 % de lo que gasta h1 (el firmware de referencia, que funciona en el aparato);
  - flash: 15 %;
  - RAM: 37 %.
- **Web:** se publica sola en https://emrstuff.github.io/fm1-moine/ cada vez que subo cambios.
- **Dos ordenadores:** normas en `CLAUDE.md`. Al empezar se trae lo de GitHub; al decir «cierro» se sube todo, incluido `DISENO.md`.

## 2. A medias o falla

- **El "espacio fijo"** de Aliento (una pequeña reverberación) no está hecho.
- **Probado solo en el ordenador:** la web no se ha probado en un navegador de verdad, y el firmware no se ha probado en el FM-1.
- **No se guarda nada:** al apagar se pierden el patrón y las ruedas.
- **Créditos:** falta el archivo de créditos de Mutable Instruments (Rings y Plaits) en el proyecto.
- **Datos del firmware:** faltan el autor, la licencia y la descripción que lleva el paquete.

## 3. Dudas de diseño para Alberto

1. **Espacio fijo:** ¿lo hacemos ya? Gasta bastante memoria y algo de procesador. Opciones:
   - a) una reverb pequeña y barata;
   - b) dejarlo para el final;
   - c) quitarlo.
2. **Pantalla en modo Instrumento:** ahora solo pone "MOINE". ¿Quieres que enseñe algo más, como la octava o las notas que suenan?
3. **Teclado MIDI y REC:** ahora el teclado MIDI también graba en el Grid, igual que las teclas del aparato. ¿Lo dejamos así?
4. **Guardar:** ¿qué quieres que se guarde al apagar (patrón, ruedas, tempo…) y con qué botón?

## 4. Siguiente paso recomendado

Que escuches las ruedas en la web y me digas qué ajustar de oído. Después, responder a la duda 1 (espacio fijo) y a la 4 (guardar), que son las que más cambian el trabajo que queda.
