# Moine: diseño v1.4
    
Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional.
Aprobado por Alberto (dueño del proyecto) el 20/12/2026.

- v1.1: respuestas a las dudas de desarrollo.
- v1.2: secuenciador Grid detallado (sección 4).
- v1.3: reparto de ruedas cerrado, qué mueve cada macro (5.1), botones aclarados (6), pantalla alineada con 4.8 (7).
- v1.4: sonido revisado. Cuerda como cuarto material, KNOB3 pasa a ser Mano y KNOB4 pasa a ser Brasa. Sonido estéreo, sin reverb (se quita el espacio fijo), notas vivas mientras suenan y cortes de voz sin clics.

Si dos secciones no coinciden, manda la sección 4 sobre la 7.

---

## 1. Espíritu

- Enciendes y suena. Un solo instrumento polifónico, con carácter muy marcado.
- Sin menús profundos, sin carpetas, sin guardar canciones ni presets, sin caja de ritmos.
- Al apagar se pierde el patrón. Al encender: patrón vacío y un sonido de partida ya bonito.
- Los knobs de sonido también vuelven siempre al sonido de partida al encender (no se recuerda su posición).

## 2. Sonido

- Concepto: "objetos junto al fuego". Tocar es golpear, puntear o redoblar un objeto que resuena.
- Motor: un excitador (golpe, pulso y ruido, basado en Plaits) que hace sonar un resonador (basado en Rings). Hay dos tipos de resonador: **cuerda** (modo String de Rings) y **objeto** (modo Modal de Rings: madera, metal o cristal). Código de Mutable Instruments, licencia MIT.
- Digital, cálido y limpio. Sin FM, sin filtro analógico clásico, sin granular, sin saturación ni lo-fi.
- **Estéreo.** El objeto se abre en estéreo con el truco de Rings: la mitad de los parciales va a un lado y la otra mitad al otro.
- **Sin reverb.** El espacio fijo se quita del todo (decidido por Alberto el 21/12/2026) porque no cabe en el chip. La sensación de espacio sale del estéreo que se mueve y de las cuerdas simpáticas (ver Brasa).
- Polifonía: 3 voces. Subir a 4 solo si el chip aguanta.
- Si faltan voces, manda lo que tocas en directo: se corta la nota más antigua del patrón. **Esa nota se apaga en pocos milisegundos, nunca de golpe, para que no se oiga un clic.**
- **Misma nota otra vez:** si suena una nota que ya está sonando, se vuelve a golpear la misma voz sin cortar su resonancia. El golpe nuevo se suma, como en una campana de verdad. Vale en Grid y en directo.
- **Notas vivas:** mientras una nota suena, el resonador se reajusta cada ~20 ms. Por eso, girar cualquiera de las cuatro ruedas cambia también las notas que ya suenan, como en un sinte vivo. Los cambios se suavizan para que no se oigan escalones. El brillo cae poco a poco durante la cola, como en un objeto real.
- El fuego nace del sonido (ver Brasa) y nunca es un sonido de fondo constante.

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
- Si una nota del patrón es la misma que una que aún suena, se vuelve a golpear esa voz sin cortar su resonancia (ver sección 2).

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
| KNOB1 | derecha, 1.º | Materia: cuerda → madera → metal → cristal |
| KNOB2 | derecha, 2.º | Golpe: de entrada suave a golpe seco |
| KNOB3 | derecha, 3.º | Mano: apagar → dejar sonar → redoblar |
| KNOB4 | derecha, 4.º | Brasa: quieto y cerrado → vivo, abierto, con fuego |

- KNOB1–4 son macros: cada uno mueve varias cosas a la vez (ver 5.1).
- Al girar cualquier rueda, la pantalla muestra su nombre y valor un momento.

### 5.1 Qué mueve cada macro por dentro

Cada rueda responde a una pregunta:
- **Materia:** ¿qué objeto es?
- **Golpe:** ¿con qué lo tocas?
- **Mano:** ¿qué haces con él después del golpe?
- **Brasa:** ¿dónde está y qué le rodea?

Plaits excita y Rings resuena. Plaits usa dos motores: Filtered noise, que es lo que excita cada voz y va afinado a la nota, y Particle noise, que son las chispas (uno solo para todas las voces). Las chispas pasan por el resonador, así que suenan afinadas a las notas.

**Materia (KNOB1): cuerda → madera → metal → cristal.**
- Tramo de cuerda, a la izquierda: modo String de Rings. Suena a arpa, koto o cuerda punteada.
- Tramo de madera, metal y cristal: modo Modal de Rings. Structure y Brightness van de bajo (madera) a alto (cristal). La duración se multiplica según el material: madera ×0,6, metal ×1,6, cristal ×1,2. La madera lleva compensación de volumen.
- Dentro del objeto (madera → metal → cristal), girar Materia transforma también las notas que ya suenan: el objeto se convierte en otro mientras vibra.
- Cuerda u objeto se elige al tocar cada nota, así que nunca se calculan los dos a la vez en una voz. Si cruzas el 25 % mientras suena una nota, esa nota termina con su tipo y la siguiente sale con el nuevo. Entre cuerda y madera hay un salto, como cambiar de instrumento, y es a propósito.
- Puntos de la rueda (decididos por Alberto el 21/12/2026; la imagen de la pantalla sigue los mismos puntos):
  - 0–25 %: cuerda. Dentro del tramo, la cuerda va de blanda y oscura a fina y brillante.
  - 25 %: salto a objeto (madera pura). La imagen cambia con una animación suave.
  - 25–62,5 %: de madera a metal, poco a poco (mitad madera, mitad metal hacia el 44 %).
  - 62,5 %: metal puro.
  - 62,5–100 %: de metal a cristal, poco a poco (punto medio hacia el 81 %).
  - 100 %: cristal puro.
  - Entre esos puntos el sonido cambia poco a poco. La pantalla muestra el nombre de la zona.

**Golpe (KNOB2): con qué lo tocas.** De entrada suave a golpe seco.
- Izquierda: yema o mazo blando. El ruido de Plaits entra poco a poco, sordo y grave. Rings Position en el centro (redondo). Brightness baja un poco.
- Centro: pellizco. Ataque rápido y medio brillante.
- Derecha: púa o golpe seco. Ráfaga muy corta, brillante y aguda, con chasquido (el pulso de Rings). Position en el borde (fino). Brightness sube un poco.
- En la cuerda, Position es el punto donde se puntea.
- También afecta a las notas que suenan y al redoble.

**Mano (KNOB3): qué haces después del golpe.** Sustituye a Aliento. El roce de ruido continuo desaparece.
- Izquierda, **apagado:** la mano frena el objeto. La resonancia es corta y algo más oscura, como una marimba apagada o un pizzicato.
- Centro, **libre:** el objeto suena hasta apagarse solo. La duración depende del material.
- Derecha, **redoble:** el objeto se vuelve a golpear solo, muy rápido y flojito, como un redoble de mazas o un trémolo de mandolina. La velocidad sube al girar a la derecha.
  - El redoble va **a tempo** del Grid: corcheas → semicorcheas → fusas. Los tramos se ajustan de oído.
  - En modo Instrumento, el redoble dura lo que mantienes la tecla. Al soltar, la nota se apaga con su cola.
  - En Grid (cada nota es un disparo), el redoble dura un tiempo máximo y se apaga como una ola. Ese tiempo se ajusta de oído.
  - El redoble usa la misma voz: no gasta voces extra.
- Golpe suave + redoble = pad, una ola continua sin siseo. Golpe seco + apagado = percusión seca.

**Brasa (KNOB4): dónde está y qué le rodea.** Sustituye a Inquietud.
- Izquierda: un objeto quieto, cerrado y delante de ti.
- Al subir, en este orden:
  1. el estéreo se abre y se mueve despacio (Position de Rings animada lentamente);
  2. aparecen las chispas. Su densidad crece con Brasa y con el número de notas que suenan. Salen en las colas, nunca en el ataque y nunca si no suena nada;
  3. a partir de Brasa ~60 %, **cuerdas simpáticas:** 2 cuerdas compartidas que nadie toca y que vibran solas con lo que suena, como en un sitar o una zanfona. Forman un halo alrededor de cada nota, con cualquier material.
     - Versión barata (aprobada 21/12/2026): cada cuerda es un eco corto con realimentación y un filtro suave, sin la dispersión de Rings, a media velocidad.
     - Afinadas a la nota más grave que suena y a su quinta. Solo se reafinan cuando cambian las notas.
     - Por debajo del 60 % de Brasa, o si no suena nada, están apagadas y no gastan.
- Derecha: un objeto vivo, abierto, con fuego y con cuerdas que le responden.
- No hay reverb: el estéreo que se mueve y el halo de las cuerdas simpáticas son los que dan la sensación de espacio.

**Sonido de partida (provisional, se ajusta de oído en el simulador):** Materia hacia el 30 % (madera), Golpe 45 %, Mano entre apagado y libre, Brasa 25 %.

**Límites del chip:** las piezas nuevas (cuerdas simpáticas, notas vivas, estéreo) se miden cada una por separado en el PC. Si no llega, se recorta en este orden:
1. cuerdas simpáticas de 2 a 1, o se quitan;
2. notas vivas cada más tiempo (por ejemplo, cada 40 ms);
3. más tarde, el plan B: el resonador de objeto pasa al Modal de Plaits, que es más ligero.

Antes de quitar voces, se simplifica todo lo anterior.

## 6. Botones v1

- Las ruedas ya están decididas en la sección 5. Esta sección es solo de botones.
- Funciones: Play/Stop, REC, Modo, Octava −, Octava +, Largo (8 → 16 → 32 → 8).
- Botones físicos: Modo = SEQ, Largo = EDIT. Play/Stop, REC y Octava −/+ usan sus botones propios del aparato. SEL y HOME quedan reservados (juntos = modo de depuración).
- El resto de botones, sin uso en v1.

## 7. Pantalla v1

- Un objeto sencillo que vibra con cada nota, cambia de aspecto con Materia (también la cuerda) y suelta chispas con Brasa.
- En Grid, la rejilla encima, tal como describe 4.8 (si hay diferencias, manda la 4.8).
- Estética final y "mundo": pendiente de otro brainstorm.

## 8. Límites del chip

- El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces (ver plan B en 5.1).
- Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
- Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.
- Todo se prueba en el simulador y en el PC. Nada se instala en el aparato hasta que el firmware esté terminado y Alberto lo decida.

## 9. Pendiente para después de v1

- Del secuenciador: lo que dice 4.10.
- Del resto: otros usos de los botones libres, otros modos de Rings (aparte de Modal y String) y otros motores de Plaits, estética final y "mundo", nombre definitivo.
