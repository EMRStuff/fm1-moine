# Moine: diseño v1.1

Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional. Aprobado por Alberto (dueño del proyecto) el 20/12/2026. v1.1: añade respuestas a las dudas de desarrollo.

## 1. Espíritu
- Enciendes y suena. Un solo instrumento polifónico, con carácter muy marcado.
- Sin menús profundos, sin carpetas, sin guardar canciones ni presets, sin caja de ritmos.
- Al apagar se pierde el patrón. Al encender: patrón vacío y un sonido de partida ya bonito.
- Los knobs de sonido también vuelven siempre al sonido de partida al encender (no se recuerda su posición).

## 2. Sonido
- Concepto: "objetos junto al fuego". Tocar = golpear un objeto que resuena.
- Motor: un excitador (golpe, pulso, ruido; basado en Plaits) que hace sonar un resonador (madera, metal, cristal; basado en Rings). Código de Mutable Instruments, licencia MIT.
- Digital, cálido y limpio. Sin FM, sin filtro analógico clásico, sin granular, sin saturación ni lo-fi.
- Polifonía: 3 voces. Subir a 4 solo si el chip aguanta.
- Si faltan voces, manda lo que tocas en directo: se corta la nota más antigua del patrón.
- El fuego nace del sonido (ver Inquietud), nunca como sonido de fondo constante.

## 3. Modos
- Grid: secuenciador de melodía.
- Instrumento: tocar en directo. Si el patrón estaba sonando, sigue sonando.
- El botón Modo cambia entre los dos.
- Teclas del FM-1 sin sensibilidad a la fuerza. Con teclado MIDI externo, velocidad y sustain funcionan.
- MIDI: recibe notas por USB, cable y Bluetooth (lo que fm1-base ya permita). Escucha todos los canales. Sin seguir reloj MIDI externo en v1.
- Octava − / +: hasta 2 octavas abajo y 2 arriba.

## 4. Escritura en el Grid
1. El patrón suena en bucle; el cabezal avanza paso a paso.
2. El knob Cursor mueve un cursor independiente del cabezal.
3. REC borra el paso del cursor y entra en grabación (visible en pantalla).
4. Todo lo que pulses hasta soltar todas las teclas cuenta como un acorde (máx. 3 notas). Si no tocas nada, el paso queda en silencio.
5. En REC, cada acorde nuevo sustituye al anterior. Lo que tocas se oye al pulsar.
6. Mover el cursor sale de grabación.
- Se edita con el patrón sonando y también con el patrón parado (REC funciona en los dos casos).
- Play después de Stop vuelve a empezar desde el paso 1.
- Sin duración de nota, sin ties, sin piano roll: cada paso es un disparo con la envolvente del sonido.
- Largo: 16 pasos por defecto; 8, 16 o 32. Al acortar, los pasos que quedan fuera no se borran.
- Escala libre (cromática).

## 5. Knobs
- Izquierda (tiempo): Volumen máster (arriba izquierda, fijo), Tempo, Swing, Cursor.
- Cursor no tiene función en modo Instrumento.
- Derecha (sonido), macros que mueven varias cosas a la vez:
  - Materia: madera → metal → cristal.
  - Toque: mazo blando → pellizco → golpe seco.
  - Vida: cuánto dura y resuena (incluye un poco de espacio fijo).
  - Inquietud: a cero, suena limpio y quieto. Al subir, chispas (chasquidos cortos afinados a las notas que suenan) en las colas de las notas y pequeñas variaciones vivas. Cuanto más suena, más chispas.
- Tempo: de 40 a 200 BPM, arranca en 100. Swing: de 0 a 75 %, arranca en 0.
- Al girar un knob, la pantalla muestra su nombre y valor un momento.

## 6. Botones v1
- Play/Stop, REC, Modo, Octava −, Octava +, Largo (8 → 16 → 32).
- El resto, sin uso en v1. Qué botón físico es cada uno: pendiente (Cursor pasa la lista de los 14 botones con su nombre impreso y se decide).

## 7. Pantalla v1
- Un objeto sencillo que vibra con cada nota, cambia de aspecto con Materia y suelta chispas con Inquietud.
- En Grid, la rejilla encima: cursor = marco, cabezal = columna iluminada, pasos con notas rellenos, "REC" visible al grabar.
- Estética final y "mundo": pendiente de otro brainstorm.

## 8. Límites del chip
- El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces.
- Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
- Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.

## 9. Pendiente para después de v1
- Polirritmos, reloj MIDI externo, escalas, otros usos del knob Cursor y de los botones libres, estética final, nombre definitivo.
