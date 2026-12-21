# Moine: diseño v1.3

Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional.
Aprobado por Alberto (dueño del proyecto) el 20/12/2026.

- v1.1: respuestas a las dudas de desarrollo.
- v1.2: secuenciador Grid detallado (sección 4).
- v1.3: reparto de ruedas cerrado, qué mueve cada macro (5.1), botones aclarados (6), pantalla alineada con 4.8 (7).

Si dos secciones no coinciden, manda la sección 4 sobre la 7.

---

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

- **Grid:** secuenciador de melodía.
- **Instrumento:** tocar en directo. Si el patrón estaba sonando, sigue sonando.
- El botón Modo cambia entre los dos.
- Teclas del FM-1 sin sensibilidad a la fuerza. Con teclado MIDI externo, velocidad y sustain funcionan.
- MIDI: recibe notas por USB, cable y Bluetooth (lo que fm1-base ya permita). Escucha todos los canales. Sin seguir reloj MIDI externo en v1.
- Octava − / +: hasta 2 octavas abajo y 2 arriba.

## 4. Secuenciador Grid

Aprobado por Alberto el 20/12/2026 (v1.2).

### 4.1 Qué guarda
- Un solo patrón. No se guarda al apagar. Al encender está vacío.
- Siempre hay 32 pasos guardados, aunque el largo elegido sea 8 o 16.
- Cada paso está vacío (silencio) o tiene de 1 a 3 notas, cada una con su altura exacta (incluida la octava).
- Sin duración de nota, sin ligaduras, sin velocidad: cada nota es un disparo con la envolvente del sonido actual.
- El patrón guarda solo notas, no el sonido: si mueves los knobs de sonido, las notas siguientes suenan con el sonido nuevo.

### 4.2 Reproducción
- Play/Stop arranca y para. Play después de Stop empieza siempre desde el paso 1.
- Cada paso dura una semicorchea (16 pasos = un compás de 4/4).
- Tempo de 40 a 200 BPM (empieza en 100). Swing de 0 a 75 % (empieza en 0).
- El swing retrasa los pasos pares. Al 75 %, algo más que un tresillo. La cantidad exacta se ajusta de oído.
- Los cambios de tempo y swing se notan desde el siguiente paso, sin cortes.
- Stop no corta las notas que suenan: sus colas se apagan solas.
- El cabezal y el cursor son independientes.

### 4.3 Largo
- Botón Largo: 8 → 16 → 32 → 8. Empieza en 16.
- Al acortar no se borra nada. Si el cabezal queda fuera, salta al paso 1 en el siguiente paso. Si el cursor queda fuera, va al último paso válido.

### 4.4 Cursor
- Rueda PRESETS. Un paso por clic; al pasar del último vuelve al 1, y al revés.
- Solo se mueve si lo mueves tú, también con el patrón sonando. Al encender está en el paso 1.
- En modo Instrumento no hace nada. Al volver a Grid está donde lo dejaste.

### 4.5 Grabar con REC
- REC borra el paso del cursor y entra en grabación: se ve "REC" y el marco del cursor cambia de color.
- Si no tocas nada, el paso queda en silencio.
- Un gesto = desde la primera tecla pulsada hasta soltar todas. Todo lo pulsado en un gesto es un solo acorde.
- Máximo 3 notas por gesto. Una cuarta tecla se ignora: ni se graba ni suena.
- El gesto se escribe en el paso al soltar la última tecla.
- Lo que tocas suena al pulsarlo.
- En el mismo REC, cada gesto nuevo sustituye al anterior.
- Se sale de REC moviendo el cursor, pulsando REC otra vez o pulsando Modo. Play/Stop no saca de REC.
- REC funciona igual con el patrón sonando o parado. Si el cabezal pasa por el paso mientras grabas, suena lo que haya escrito en ese momento.
- Se graba con la octava activa.

### 4.6 Teclas fuera de REC
- En Grid sin REC, las teclas suenan en directo pero no escriben.

### 4.7 Voces
- 3 voces para patrón y directo juntos. Si faltan, manda el directo: se corta la nota más antigua del patrón.
- Si una nota del patrón es la misma que una que aún suena, se vuelve a golpear esa voz.

### 4.8 Pantalla del Grid (funcional; la estética sigue pendiente)
- Franja superior: "PASO x/y", tempo, swing y octava; "REC" en rojo al grabar.
- Rejilla: 16 casillas por fila. Con 8 pasos, una fila de 8 más grande; con 32, dos filas de 16.
- Cada casilla muestra de 1 a 3 puntos según sus notas. Cursor = marco; cabezal = columna iluminada.
- Abajo: nombres de las notas del paso del cursor (por ejemplo "Do4 Mi4 Sol4").
- Solo se redibuja lo que cambia.

### 4.9 Al encender
- Patrón vacío, largo 16, tempo 100, swing 0, parado, cursor en el paso 1, octava 0, fuera de REC, modo Grid.

### 4.10 Fuera de v1
- Escuchar el paso al mover el cursor, polirritmos, divisiones raras, reloj MIDI, guardar patrones, escalas, copiar y pegar pasos.

## 5. Ruedas (knobs)

Decididas. Por su nombre en el aparato:

| Rueda | Posición | Función |
|---|---|---|
| MASTER | arriba izquierda | Volumen (la única con tope) |
| SELECT | arriba derecha | Tempo (40–200 BPM, arranca en 100) |
| ALGORITHM | abajo derecha | Swing (0–75 %, arranca en 0) |
| PRESETS | abajo izquierda | Cursor del Grid (sin función en Instrumento) |
| KNOB1 | derecha, 1.º | Materia: madera → metal → cristal |
| KNOB2 | derecha, 2.º | Golpe: de entrada suave a golpe seco |
| KNOB3 | derecha, 3.º | Aliento: de nota corta a nota sostenida tipo pad |
| KNOB4 | derecha, 4.º | Inquietud: de limpio y quieto a vivo, con chispas |

- KNOB1–4 son macros: cada uno mueve varias cosas a la vez (ver 5.1).
- Al girar cualquier rueda, la pantalla muestra su nombre y valor un momento.

### 5.1 Qué mueve cada macro por dentro

Plaits excita; Rings es el objeto que resuena.
Rings en un solo modo: Modal resonator. Plaits en dos motores: Filtered noise (lo que excita cada voz, afinado a la nota) y Particle noise (las chispas, uno solo para todas las voces).
Plaits puede excitar el objeto de dos formas: con un golpe (ráfaga corta que se apaga) o con un roce (ruido suave y continuo, como un arco o un soplido, que mantiene el objeto sonando).
Las chispas pasan por el mismo resonador, así que salen afinadas a las notas que suenan.
Materia (KNOB1): madera → metal → cristal. Rings Structure y Brightness de bajo (madera) a alto (cristal). La duración se multiplica según el material: madera ×0,6, metal ×1,6, cristal ×1,2.

Golpe (KNOB2), el ataque: de entrada suave a golpe seco.

Izquierda: entrada suave, como una ola. El ruido de Plaits entra poco a poco, sordo y grave. Rings Position en el centro (redondo). Brightness baja un poco.
Centro: pellizco. Ataque rápido y medio brillante.
Derecha: golpe seco. Ráfaga muy corta, brillante y aguda, con chasquido. Rings Position en el borde (fino). Brightness sube un poco.
Aliento (KNOB3), la cola: de nota corta a nota sostenida.

Mueve Rings Damping de corto a largo, y el espacio fijo sube un poco.
Además, al subir, Plaits pasa de golpear a rozar: la excitación dura cada vez más.
Abajo: solo el golpe y una resonancia corta. Brightness baja un poco para que suene más seco.
Medio: el golpe deja una cola larga.
Arriba: roce continuo, nota sostenida tipo pad.
En modo Instrumento, con Aliento alto, la nota se sostiene mientras mantienes la tecla y se apaga con la cola al soltar.
En Grid (cada nota es un disparo), con Aliento alto la nota crece y se apaga sola, como una ola larga. Su duración máxima se ajusta de oído.
Golpe a la izquierda + Aliento arriba = pad puro. Golpe a la derecha + Aliento abajo = percusión seca.
Inquietud (KNOB4): densidad de chispas de cero a muchas. Hay más chispas cuantas más notas suenan, y aparecen en las colas. Además, pequeñas variaciones de afinación y de Structure en cada nota, sin llegar a desafinar. Si no suena nada, no hay chispas.

Sonido de partida: Materia 30 %, Golpe 45 %, Aliento 40 %, Inquietud 20 %. Se ajusta de oído en el simulador.

Límites del chip: con Aliento alto las voces suenan más tiempo y el resonador trabaja todo el rato. Con 3 voces, vigilar el procesador. Si no llega, primero se acorta la duración máxima del roce. Plan B si 3 voces no caben: cambiar Rings por el motor Modal resonator de Plaits, que es más ligero.

## 6. Botones v1

- Las ruedas ya están decididas en la sección 5. Esta sección es solo de botones.
- Funciones: Play/Stop, REC, Modo, Octava −, Octava +, Largo (8 → 16 → 32 → 8).
- Botones físicos: Modo = SEQ, Largo = EDIT. Play/Stop, REC y Octava −/+ usan sus botones propios del aparato. SEL y HOME quedan reservados (juntos = modo de depuración).
- El resto de botones, sin uso en v1.

## 7. Pantalla v1

- Un objeto sencillo que vibra con cada nota, cambia de aspecto con Materia y suelta chispas con Inquietud.
- En Grid, la rejilla encima, tal como describe 4.8 (si hay diferencias, manda la 4.8).
- Estética final y "mundo": pendiente de otro brainstorm.

## 8. Límites del chip

- El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces (ver plan B en 5.1).
- Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
- Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.
- Todo se prueba en el simulador y en el PC. Nada se instala en el aparato hasta que el firmware esté terminado y Alberto lo decida.

## 9. Pendiente para después de v1

- Del secuenciador: lo que dice 4.10.
- Del resto: otros usos de los botones libres, otros modos de Rings y motores de Plaits, estética final y "mundo", nombre definitivo.
