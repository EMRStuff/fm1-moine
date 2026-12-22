# Moine: diseño v1.7

Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional.
Aprobado por Alberto (dueño del proyecto) el 20/12/2026.

- v1.1: respuestas a las dudas de desarrollo.
- v1.2: secuenciador Grid detallado (sección 4).
- v1.3: reparto de ruedas cerrado, qué mueve cada macro (5.1), botones aclarados (6), pantalla alineada con 4.8 (7).
- v1.4: sonido revisado. Cuerda como cuarto material, KNOB3 pasa a ser Mano y KNOB4 pasa a ser Brasa. Sonido estéreo, sin reverb (se quita el espacio fijo), notas vivas mientras suenan y cortes de voz sin clics.
- v1.5 (aprobada por Alberto el 22/12/2026): una sola pantalla y modos JAM y SEQ en lugar de Grid e Instrumento. Cambian 3, 4.5, 4.6, 4.7, 4.8 y 7; grid pequeño abajo. Voces (4.7): abre paso lo último (antes "manda el patrón").
- v1.7 (decidida por Alberto el 22/12/2026): la cinta de JAM ya no borra sola. Grabar solo suma notas; mantener REC (más de 0,3 s) con la cinta sonando borra lo de JAM de los pasos por los que pasa, hasta soltar (como el borrado de la MPC). En JAM, mantener REC 3 s ya no borra todo. Cambian 4.5, 4.6 y 6.
- v1.6 (decidida por Alberto el 22/12/2026): grabar en JAM. El patrón tiene dos capas (lo escrito en SEQ y lo grabado en JAM), REC en JAM graba, SEL cambia el cursor de JAM entre fijo y en marcha. Notas en inglés arriba a la derecha y barras de CPU y batería. Cambian 3, 4.4, 4.5, 4.6, 4.8, 4.9, 6 y 7.

Si dos secciones no coinciden, manda la sección 4 sobre la 7.

---

## 1. Espíritu

- Enciendes y suena. Un solo instrumento polifónico, con carácter muy marcado.
- Sin menús profundos, sin carpetas, sin guardar canciones ni presets, sin caja de ritmos.
- **Guardar, sin drama** (decidido por Alberto el 22/12/2026): el botón SAVE guarda al momento y la pantalla dice "SAVED". No pregunta nada: no hay huecos ni espacios de guardado, solo uno, y se sobrescribe siempre.
  - Guarda el patrón (los 32 pasos) y su largo, el sonido (Materia, Golpe, Mano y Brasa), el tempo y el swing.
  - No guarda la octava, el cursor ni el modo JAM/SEQ. Tampoco el volumen: la rueda MASTER tiene tope y manda su posición.
  - Al encender se carga lo último guardado. Si nunca se ha guardado: patrón vacío y un sonido de partida ya bonito.
  - Si el aparato se apaga sin guardar, se pierde lo hecho desde el último SAVE.

## 2. Sonido

- Concepto: "objetos junto al fuego". Tocar es golpear, puntear o redoblar un objeto que resuena.
- Motor: un excitador (golpe, pulso y ruido, basado en Plaits) que hace sonar un resonador (basado en Rings). Hay dos tipos de resonador: **cuerda** (modo String de Rings) y **objeto** (modo Modal de Rings: madera, metal o cristal). Código de Mutable Instruments, licencia MIT.
- Digital, cálido y limpio. Sin FM, sin filtro analógico clásico, sin granular, sin saturación ni lo-fi.
- **Estéreo.** El objeto se abre en estéreo con el truco de Rings: la mitad de los parciales va a un lado y la otra mitad al otro.
- **Sin reverb.** El espacio fijo se quita del todo (decidido por Alberto el 21/12/2026) porque no cabe en el chip. La sensación de espacio sale del estéreo que se mueve y de las cuerdas simpáticas (ver Brasa).
- Polifonía: 3 voces. Subir a 4 solo si el chip aguanta.
- Si faltan voces, abre paso lo último (ver 4.7): se corta la nota que empezó a sonar antes y la nueva siempre suena. **Cuando se corta una nota, se apaga en pocos milisegundos, nunca de golpe, para que no se oiga un clic.**
- **Misma nota otra vez:** si suena una nota que ya está sonando, se vuelve a golpear la misma voz sin cortar su resonancia. El golpe nuevo se suma, como en una campana de verdad. Vale en el patrón y en directo.
- **Notas vivas:** mientras una nota suena, el resonador se reajusta cada ~20 ms. Por eso, girar cualquiera de las cuatro ruedas cambia también las notas que ya suenan, como en un sinte vivo. Los cambios se suavizan para que no se oigan escalones. El brillo cae poco a poco durante la cola, como en un objeto real.
- El fuego nace del sonido (ver Brasa) y nunca es un sonido de fondo constante.

## 3. Modos: JAM y SEQ

- Hay **una sola pantalla**: ya no existen ni la pantalla de Grid ni la de Instrumento por separado (ver 7).
- **JAM:** tocar, y grabar al vuelo con REC (ver 4.6).
- **SEQ:** escribir en el patrón. Cada gesto se escribe en el paso del cursor (ver 4.5).
- **Dos capas en el mismo patrón** (v1.6): lo escrito en SEQ y lo grabado en JAM. Suenan igual y en pantalla no se distinguen, pero se borran por separado: lo que se hace en JAM nunca toca lo de SEQ, y al revés.
- El botón SEQ (antes "Modo") cambia entre JAM y SEQ. Al encender: SEQ (decidido por Alberto el 22/12/2026).
- El patrón suena igual en los dos modos: cambiar de modo no lo para.
- JAM y SEQ se ven igual. Solo cambia el recuadro: "JAM" en blanco o "SEQ" en rosa (#ff8ce2). Siempre se ve uno solo, nunca los dos.
- Teclas del FM-1 sin sensibilidad a la fuerza. Con teclado MIDI externo, velocidad y sustain funcionan.
- MIDI: recibe notas por USB, cable y Bluetooth (lo que fm1-base ya permita). Escucha todos los canales. Sin seguir reloj MIDI externo en v1.
- Las notas MIDI funcionan igual que las teclas: suenan, en SEQ escriben y en JAM con REC graban (decidido por Alberto el 22/12/2026).
- Octava − / +: hasta 2 octavas abajo y 2 arriba.

## 4. Secuenciador

Aprobado por Alberto el 20/12/2026 (v1.2). 4.5 a 4.8, de la v1.5.

### 4.1 Qué guarda
- Un solo patrón. Se guarda solo con SAVE (ver sección 1). Al encender está como se guardó, o vacío si nunca se ha guardado.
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
- Botón EDIT (antes "Largo"): 8 → 16 → 32 → 8. Empieza en 16.
- Al acortar no se borra nada. Si el cabezal queda fuera, salta al paso 1 en el siguiente paso. Si el cursor queda fuera, va al último paso válido.

### 4.4 Cursor
- Rueda PRESETS. Un paso por clic; al pasar del último vuelve al 1, y al revés.
- **En SEQ, siempre fijo:** nunca avanza solo; solo lo mueve la rueda PRESETS, con el patrón sonando o parado.
- **En JAM, SEL lo cambia** entre fijo (lo mueve PRESETS, como en SEQ) y **en marcha** (sigue al cabezal; PRESETS no hace nada). No hay más aviso en pantalla: se ve si el cursor se mueve o no. En SEQ, SEL no hace nada.
- JAM recuerda si su cursor iba fijo o en marcha. El cursor fijo es uno solo para JAM y SEQ: al pasar de JAM en marcha a SEQ, el cursor vuelve al último paso donde se dejó a mano.
- Al encender está fijo, en el paso 1.

### 4.5 Escribir en SEQ
- Un gesto = desde la primera tecla pulsada hasta soltar todas. Todo lo pulsado en un gesto es un solo acorde.
- El gesto se escribe en el paso del cursor al soltar la última tecla.
- Suma sus notas a las que ya hay en el paso, hasta 3 en total. **Mandan las de SEQ:** si el paso está lleno con notas de JAM, una de SEQ ocupa el sitio de una de JAM. Las de SEQ que pasen de 3 no se escriben ni suenan. Una nota repetida no se duplica.
- Lo que tocas suena al pulsarlo.
- REC borra las notas de SEQ del paso del cursor y nada más (las grabadas en JAM se quedan). El cursor no se mueve.
- **Mantener REC 3 segundos borra una capa entera** (los 32 pasos), sin preguntar y sin mensaje: solo en SEQ: todo lo escrito en SEQ (en JAM ya no: ver 4.6, v1.7). No cambia el largo (8, 16 o 32), ni el tempo, ni el swing, ni el sonido. Lo guardado con SAVE no se toca hasta el siguiente SAVE.
- Funciona igual con el patrón sonando o parado. Que el cabezal pase por un paso no cambia nada de lo que hay escrito.
- Se graba con la octava activa.

### 4.6 JAM (v1.6: grabar al vuelo)
- Las teclas suenan en directo. Sin REC, no escriben.
- **REC (toque corto, menos de 0,3 s) enciende o apaga la grabación.** La luz de REC está encendida mientras graba. Pasar a SEQ la apaga. Mantener REC más tiempo no la cambia (v1.7), y mantenerlo 3 s ya no borra todo lo de JAM: para vaciarlo, se mantiene REC una vuelta entera con la cinta sonando.
- Lo grabado en JAM cabe en el sitio que dejen las notas de SEQ (3 por paso en total). Si el paso está lleno, la nota suena pero no se graba.
- **Con el cursor en marcha (como una cinta, v1.7):** grabar solo suma: lo que tocas se graba en el paso más cercano al momento en que lo tocas, y si no tocas no cambia nada. Si el paso ya tiene 3 notas, lo tocado suena pero no se graba. **Mantener REC más de 0,3 s borra:** desde ese momento, los pasos por los que pasa el cabezal (también el de ese momento) se quedan sin lo grabado en JAM, hasta soltar REC; si se suelta antes de llegar a un paso, ese paso se queda. Borra aunque la grabación esté apagada. Si mientras borras tocas y la grabación está encendida, lo que tocas se graba (borrar y grabar a la vez = sustituir). Lo de SEQ nunca se toca. Con el patrón parado, REC queda armado y empieza a grabar al darle a PLAY (desde el paso 1).
- **Con el cursor fijo:** al soltar la última tecla, el gesto sustituye las notas de JAM del paso del cursor (las de SEQ se quedan). Funciona con el patrón sonando o parado.
- Se graba con la octava activa.

### 4.7 Voces
- 3 voces para patrón y directo juntos. **Abre paso lo último** (decidido por Alberto el 22/12/2026, en lugar de "manda el patrón"): si están todas ocupadas, se corta la nota que empezó a sonar antes, por orden de sonido (sea del patrón o del directo), y la nueva siempre suena. Así se puede tocar en JAM encima del patrón.
- Si una nota del patrón es la misma que una que aún suena, se vuelve a golpear esa voz sin cortar su resonancia (ver sección 2).
- Cuando se corta una nota, se apaga sin clic (ver sección 2).

### 4.8 El grid pequeño
- Va en la tira de abajo de la pantalla única (ver 7), en el centro.
- 8 y 16 pasos ocupan el mismo ancho, en una fila. Con 8 se apagan las casillas intermedias: se ven 8 de las 16 posiciones.
- 32 pasos: la fila se desdobla y aparece debajo otra de 16, con una animación corta y barata (una "mitosis" de unos 0,3 s). Con 8 o 16 no se ven casillas grises de sobra.
- Cada casilla muestra de 0 a 3 puntitos según sus notas. Cursor = marco. Cabezal = casilla iluminada.
- Los nombres de las notas del paso del cursor, en inglés y sin octava (por ejemplo "C", "F#"), apiladas de grave (abajo) a aguda (arriba), hasta 3: a la derecha de la pantalla, alineadas a la derecha y algo por encima del 4.º reloj, sin quedar centradas con él (que no parezca que ese reloj las controla). Con el cursor en marcha, cambian con cada paso.
- Solo se redibuja lo que cambia.

### 4.9 Al encender
- Si hay algo guardado: el patrón, el largo, el sonido, el tempo y el swing tal como se guardaron, y el patrón parado.
- Si no: patrón vacío, largo 16, tempo 100, swing 0 y el sonido de partida.
- Siempre: parado, cursor fijo en el paso 1, octava 0, modo SEQ, sin grabar.

### 4.10 Fuera de v1
- Escuchar el paso al mover el cursor, polirritmos, divisiones raras, reloj MIDI, varios patrones o espacios de guardado, escalas, copiar y pegar pasos.

## 5. Ruedas (knobs)

Decididas. Por su nombre en el aparato:

| Rueda | Posición | Función |
|---|---|---|
| MASTER | arriba izquierda | Volumen (la única con tope) |
| SELECT | arriba derecha | Tempo (40–200 BPM, arranca en 100) |
| ALGORITHM | abajo derecha | Swing (0–75 %, arranca en 0) |
| PRESETS | abajo izquierda | Cursor del patrón |
| KNOB1 | derecha, 1.º | Materia: cuerda → madera → metal → cristal |
| KNOB2 | derecha, 2.º | Golpe: de entrada suave a golpe seco |
| KNOB3 | derecha, 3.º | Mano: apagar → dejar sonar → redoblar |
| KNOB4 | derecha, 4.º | Brasa: quieto y cerrado → vivo, abierto, con fuego |

- KNOB1–4 son macros: cada uno mueve varias cosas a la vez (ver 5.1).
- Al girar una rueda, la pantalla no muestra su nombre ni su valor (decidido por Alberto el 22/12/2026).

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
  - El redoble va **a tempo** del patrón: corcheas → semicorcheas → fusas. Los tramos se ajustan de oído.
  - Tocando en directo, el redoble dura lo que mantienes la tecla. Al soltar, la nota se apaga con su cola.
  - En las notas del patrón (cada nota es un disparo), el redoble dura un tiempo máximo y se apaga como una ola. Ese tiempo se ajusta de oído.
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
- Funciones: Play/Stop, REC (en SEQ, borra las notas de SEQ del paso del cursor; en JAM, toque corto = graba sí / no, y mantenido con la cinta sonando borra al paso; en SEQ, mantenido 3 s borra todo lo de SEQ), SAVE (guarda; ver sección 1), JAM/SEQ, Octava −, Octava +, largo (8 → 16 → 32 → 8), cursor fijo / en marcha en JAM (SEL).
- Botones físicos: JAM/SEQ = SEQ (antes "Modo"), largo = EDIT (antes "Largo"), cursor = SEL. Play/Stop, REC, SAVE y Octava −/+ usan sus botones propios del aparato. SEL + HOME = modo de depuración (pulsar HOME con SEL mantenido no cambia el cursor).
- El resto de botones, sin uso en v1.

## 7. Pantalla v1

- **Una sola pantalla**, igual en JAM y en SEQ. La de inicio es la animación (cristal/cámara v16): un objeto que vibra con cada nota, cambia de aspecto con Materia (también la cuerda) y suelta chispas con Brasa.
- Abajo, una tira pequeña: a la izquierda el recuadro JAM/SEQ y en el centro el grid pequeño. Las notas del paso del cursor, a la derecha, por encima de los relojes (ver 3 y 4.8; si hay diferencias, manda la 4.8).
- Arriba, a la izquierda el tempo (blanco) y el swing (rosa); a la derecha, dos barras enanas sin borde sobre una pista tenue: la CPU del audio (blanco) y la batería (rosa). Sin dato de batería (USB, la web), un tridente USB enano en su sitio. "SAVED" las tapa mientras sale (decidido por Alberto el 22/12/2026).
- Estética final y "mundo": pendiente de otro brainstorm.

## 8. Límites del chip

- El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces (ver plan B en 5.1).
- Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
- Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.
- Todo se prueba en el simulador y en el PC. Nada se instala en el aparato hasta que el firmware esté terminado y Alberto lo decida.

## 9. Pendiente para después de v1

- Del secuenciador: lo que dice 4.10.
- Del resto: otros usos de los botones libres, otros modos de Rings (aparte de Modal y String) y otros motores de Plaits, estética final y "mundo", nombre definitivo.
