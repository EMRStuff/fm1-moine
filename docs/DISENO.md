Moine: diseño v1.1
Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional. Aprobado por Alberto (dueño del proyecto) el 20/12/2026. v1.1: añade respuestas a las dudas de desarrollo.

1. Espíritu
Enciendes y suena. Un solo instrumento polifónico, con carácter muy marcado.
Sin menús profundos, sin carpetas, sin guardar canciones ni presets, sin caja de ritmos.
Al apagar se pierde el patrón. Al encender: patrón vacío y un sonido de partida ya bonito.
Los knobs de sonido también vuelven siempre al sonido de partida al encender (no se recuerda su posición).
2. Sonido
Concepto: "objetos junto al fuego". Tocar = golpear un objeto que resuena.
Motor: un excitador (golpe, pulso, ruido; basado en Plaits) que hace sonar un resonador (madera, metal, cristal; basado en Rings). Código de Mutable Instruments, licencia MIT.
Digital, cálido y limpio. Sin FM, sin filtro analógico clásico, sin granular, sin saturación ni lo-fi.
Polifonía: 3 voces. Subir a 4 solo si el chip aguanta.
Si faltan voces, manda lo que tocas en directo: se corta la nota más antigua del patrón.
El fuego nace del sonido (ver Inquietud), nunca como sonido de fondo constante.
3. Modos
Grid: secuenciador de melodía.
Instrumento: tocar en directo. Si el patrón estaba sonando, sigue sonando.
El botón Modo cambia entre los dos.
Teclas del FM-1 sin sensibilidad a la fuerza. Con teclado MIDI externo, velocidad y sustain funcionan.
MIDI: recibe notas por USB, cable y Bluetooth (lo que fm1-base ya permita). Escucha todos los canales. Sin seguir reloj MIDI externo en v1.
Octava − / +: hasta 2 octavas abajo y 2 arriba.

4. Secuenciador Grid
Aprobado por Alberto el 20/12/2026 (v1.2). Sustituye a la sección 4 anterior.

4.1 Qué guarda
Un solo patrón. No se guarda al apagar. Al encender está vacío.
Siempre hay 32 pasos guardados, aunque el largo elegido sea 8 o 16.
Cada paso está vacío (silencio) o tiene de 1 a 3 notas, cada una con su altura exacta (incluida la octava).
Sin duración de nota, sin ligaduras, sin velocidad: cada nota es un disparo con la envolvente del sonido actual.
El patrón guarda solo notas, no el sonido: si mueves los knobs de sonido, las notas siguientes suenan con el sonido nuevo.
4.2 Reproducción
Play/Stop arranca y para. Play después de Stop empieza siempre desde el paso 1.
Cada paso dura una semicorchea (16 pasos = un compás de 4/4).
Tempo de 40 a 200 BPM (empieza en 100). Swing de 0 a 75 % (empieza en 0).
El swing retrasa los pasos pares. Al 75 %, algo más que un tresillo. La cantidad exacta se ajusta de oído.
Los cambios de tempo y swing se notan desde el siguiente paso, sin cortes.
Stop no corta las notas que suenan: sus colas se apagan solas.
El cabezal y el cursor son independientes.
4.3 Largo
Botón Largo: 8 → 16 → 32 → 8. Empieza en 16.
Al acortar no se borra nada. Si el cabezal queda fuera, salta al paso 1 en el siguiente paso. Si el cursor queda fuera, va al último paso válido.
4.4 Cursor
Knob PRESETS. Un paso por clic; al pasar del último vuelve al 1, y al revés.
Solo se mueve si lo mueves tú, también con el patrón sonando. Al encender está en el paso 1.
En modo Instrumento no hace nada. Al volver a Grid está donde lo dejaste.
4.5 Grabar con REC
REC borra el paso del cursor y entra en grabación: se ve "REC" y el marco del cursor cambia de color.
Si no tocas nada, el paso queda en silencio.
Un gesto = desde la primera tecla pulsada hasta soltar todas. Todo lo pulsado en un gesto es un solo acorde.
Máximo 3 notas por gesto. Una cuarta tecla se ignora: ni se graba ni suena.
El gesto se escribe en el paso al soltar la última tecla.
Lo que tocas suena al pulsarlo.
En el mismo REC, cada gesto nuevo sustituye al anterior.
Se sale de REC moviendo el cursor, pulsando REC otra vez o pulsando Modo. Play/Stop no saca de REC.
REC funciona igual con el patrón sonando o parado. Si el cabezal pasa por el paso mientras grabas, suena lo que haya escrito en ese momento.
Se graba con la octava activa.
4.6 Teclas fuera de REC
En Grid sin REC, las teclas suenan en directo pero no escriben.
4.7 Voces
3 voces para patrón y directo juntos. Si faltan, manda el directo: se corta la nota más antigua del patrón.
Si una nota del patrón es la misma que una que aún suena, se vuelve a golpear esa voz.
4.8 Pantalla del Grid (funcional; la estética sigue pendiente)
Franja superior: "PASO x/y", tempo, swing y octava; "REC" en rojo al grabar.
Rejilla: 16 casillas por fila. Con 8 pasos, una fila de 8 más grande; con 32, dos filas de 16.
Cada casilla muestra de 1 a 3 puntos según sus notas. Cursor = marco; cabezal = columna iluminada.
Abajo: nombres de las notas del paso del cursor (por ejemplo "Do4 Mi4 Sol4").
Solo se redibuja lo que cambia.
4.9 Al encender
Patrón vacío, largo 16, tempo 100, swing 0, parado, cursor en el paso 1, octava 0, fuera de REC, modo Grid.

4.10 Fuera de v1
Escuchar el paso al mover el cursor, polirritmos, divisiones raras, reloj MIDI, guardar patrones, escalas, copiar y pegar pasos.

5. Knobs
Ruedas de la izquierda (tiempo), por su nombre en el aparato:
MASTER (arriba izquierda): Volumen. Es la única con tope.
SELECT (arriba derecha): Tempo.
ALGORITHM (abajo derecha): Swing.
PRESETS (abajo izquierda): Cursor. No tiene función en modo Instrumento.
Ruedas de la derecha (sonido), de izquierda a derecha: KNOB1 = Materia, KNOB2 = Toque, KNOB3 = Vida, KNOB4 = Inquietud.
Los cuatro de sonido son macros que mueven varias cosas a la vez:
Materia: madera → metal → cristal.
Toque: mazo blando → pellizco → golpe seco.
Vida: cuánto dura y resuena (incluye un poco de espacio fijo).
Inquietud: a cero, suena limpio y quieto. Al subir, chispas (chasquidos cortos afinados a las notas que suenan) en las colas de las notas y pequeñas variaciones vivas. Cuanto más suena, más chispas.
Tempo: de 40 a 200 BPM, arranca en 100. Swing: de 0 a 75 %, arranca en 0.
Al girar un knob, la pantalla muestra su nombre y valor un momento.
6. Botones v1
Play/Stop, REC, Modo, Octava −, Octava +, Largo (8 → 16 → 32).
El resto, sin uso en v1. Qué botón físico es cada uno: pendiente (Cursor pasa la lista de los 14 botones con su nombre impreso y se decide).
7. Pantalla v1
Un objeto sencillo que vibra con cada nota, cambia de aspecto con Materia y suelta chispas con Inquietud.
En Grid, la rejilla encima: cursor = marco, cabezal = columna iluminada, pasos con notas rellenos, "REC" visible al grabar.
Estética final y "mundo": pendiente de otro brainstorm.
8. Límites del chip
El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces.
Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.
9. Pendiente para después de v1
Polirritmos, reloj MIDI externo, escalas, otros usos del knob Cursor y de los botones libres, estética final, nombre definitivo.
