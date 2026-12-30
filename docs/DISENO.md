# Moine: diseño v1.14

Firmware propio para el M-VAVE FM-1. Nombre "Moine" provisional.
Aprobado por Alberto (dueño del proyecto) el 20/12/2026.

- v1.1: respuestas a las dudas de desarrollo.
- v1.2: secuenciador Grid detallado (sección 4).
- v1.3: reparto de ruedas cerrado, qué mueve cada macro (5.1), botones aclarados (6), pantalla alineada con 4.8 (7).
- v1.4: sonido revisado. Cuerda como cuarto material, KNOB3 pasa a ser Mano y KNOB4 pasa a ser Brasa. Sonido estéreo, sin reverb (se quita el espacio fijo), notas vivas mientras suenan y cortes de voz sin clics.
- v1.5 (aprobada por Alberto el 22/12/2026): una sola pantalla y modos JAM y SEQ en lugar de Grid e Instrumento. Cambian 3, 4.5, 4.6, 4.7, 4.8 y 7; grid pequeño abajo. Voces (4.7): abre paso lo último (antes "manda el patrón").
- v1.7 (decidida por Alberto el 22/12/2026): la cinta de JAM ya no borra sola. Grabar solo suma notas; mantener REC (más de 0,3 s) con la cinta sonando borra lo de JAM de los pasos por los que pasa, hasta soltar (como el borrado de la MPC). En JAM, mantener REC 3 s ya no borra todo. Cambian 4.5, 4.6 y 6.
- v1.8 (decidida por Alberto el 23/12/2026): KNOB4 pasa de Brasa a **Espacio** (estéreo y Calor al revés; sin chispas ni cuerdas simpáticas; al encender, 50 %). KNOB3 Mano suma la caída de tono. Filtro automático del cristal. Regla general: ningún mando enciende ni apaga nada de golpe, todo con curvas. Cambian 1, 2, 5, 5.1, 7 y 9.
- v1.9 (decidida por Alberto el 27/12/2026): pantalla de entrada con el logotipo, themes de color (azul de partida, y rosa) en el botón GLO, en JAM el cursor siempre empieza en marcha, el grid de 8 pasos centrado, y el vaivén de las ruedas KNOB1-4, que se repite solo. Cambian 1, 3, 4.4, 4.8, 4.9, 5.1, 6, 7 y 9.
- v1.11 (decidida por Alberto el 28/12/2026): un LFO para las ruedas KNOB1-4, en el botón LFO. El volumen de salida sube 3 dB. Cambian 5, 5.2, 6 y 7.
- v1.12 (decidida por Alberto el 28/12/2026): el modo SEQ pasa a llamarse **CUR** (de cursor) y desaparecen las dos capas: un solo patrón y dos maneras de editarlo. HOME lleva siempre a la pantalla del sonido. Cambian 3, 4.5, 4.6, 5.2 y 6.
- v1.13 (decidida por Alberto el 29/12/2026, como prueba: aún no lo tiene del todo claro; para volver atrás, el hito 2): una batería con su modo, **DRM**, y el botón FX con su primer efecto. Cambian 1, 3, 4.11, 5.3, 5.4, 6 y 7. Lo marcado con (Claude) lo eligió Claude en su ausencia: por confirmar.
- v1.14 (decidida por Alberto el 30/12/2026): la batería siempre tiene 16 pasos, sea cual sea el largo de la melodía; sus ruedas se graban como las del sonido y tienen su propio LFO; bombo sin nota y menos resonante. Cambian 1, 4.11, 5.2, 5.4 y 6.
- v1.6 (decidida por Alberto el 22/12/2026): grabar en JAM. El patrón tiene dos capas (lo escrito en SEQ y lo grabado en JAM), REC en JAM graba, SEL cambia el cursor de JAM entre fijo y en marcha. Notas en inglés arriba a la derecha y barras de CPU y batería. Cambian 3, 4.4, 4.5, 4.6, 4.8, 4.9, 6 y 7.

Si dos secciones no coinciden, manda la sección 4 sobre la 7.

---

## 1. Espíritu

- Enciendes y suena. Un solo instrumento polifónico, con carácter muy marcado.
- Sin menús profundos, sin carpetas, sin guardar canciones ni presets. (Hasta la v1.12, también "sin caja de ritmos": desde la v1.13 hay una pequeña, ver 5.4.)
- **Guardar, sin drama** (decidido por Alberto el 22/12/2026): el botón SAVE guarda al momento y la pantalla dice "SAVED". No pregunta nada: no hay huecos ni espacios de guardado, solo uno, y se sobrescribe siempre.
  - Guarda el patrón (los 32 pasos) y su largo, el sonido (Materia, Golpe, Mano y Espacio, cada una con su vaivén), el LFO, los efectos, la batería (con el vaivén y el LFO de sus ruedas), el tempo y el swing.
  - No guarda la octava, el cursor ni el modo JAM/CUR. Tampoco el volumen: la rueda MASTER tiene tope y manda su posición.
  - El theme (los colores) se guarda solo al elegirlo, aparte: no hace falta SAVE y no toca lo guardado con SAVE (decidido por Alberto el 27/12/2026).
  - Al encender se carga lo último guardado. Si nunca se ha guardado: patrón vacío y un sonido de partida ya bonito.
  - Si el aparato se apaga sin guardar, se pierde lo hecho desde el último SAVE.

## 2. Sonido

- Concepto: "objetos junto al fuego". Tocar es golpear, puntear o redoblar un objeto que resuena.
- Motor: un excitador (golpe, pulso y ruido, basado en Plaits) que hace sonar un resonador (basado en Rings). Hay dos tipos de resonador: **cuerda** (modo String de Rings) y **objeto** (modo Modal de Rings: madera, metal o cristal). Código de Mutable Instruments, licencia MIT.
- Digital, cálido y limpio. Sin FM, sin filtro analógico clásico, sin granular ni lo-fi. La única saturación es el **Calor** de Espacio (ver 5.1): cálida y gorda, sin que se note la distorsión (decidido por Alberto el 23/12/2026).
- **Todo con curvas** (decidido por Alberto el 23/12/2026): ningún mando enciende ni apaga nada de golpe. Cada cosa que mueve una rueda entra y sale siguiendo una curva suave, sin tramos que se oigan.
- **Estéreo.** El objeto se abre en estéreo con el truco de Rings: la mitad de los parciales va a un lado y la otra mitad al otro.
- **Sin reverb.** El espacio fijo se quita del todo (decidido por Alberto el 21/12/2026) porque no cabe en el chip. La sensación de espacio sale del estéreo que se abre (ver Espacio).
- Polifonía: 3 voces. Subir a 4 solo si el chip aguanta.
- Si faltan voces, abre paso lo último (ver 4.7): se corta la nota que empezó a sonar antes y la nueva siempre suena. **Cuando se corta una nota, se apaga en pocos milisegundos, nunca de golpe, para que no se oiga un clic.**
- **Misma nota otra vez:** si suena una nota que ya está sonando, se vuelve a golpear la misma voz sin cortar su resonancia. El golpe nuevo se suma, como en una campana de verdad. Vale en el patrón y en directo.
- **Notas vivas:** mientras una nota suena, el resonador se reajusta cada ~20 ms. Por eso, girar cualquiera de las cuatro ruedas cambia también las notas que ya suenan, como en un sinte vivo. Los cambios se suavizan para que no se oigan escalones. El brillo cae poco a poco durante la cola, como en un objeto real.
- El calor nace del sonido (ver Espacio): colorea lo que suena y nunca es un sonido de fondo.

## 3. Modos: JAM y CUR

- Hay **una sola pantalla**: ya no existen ni la pantalla de Grid ni la de Instrumento por separado (ver 7).
- **JAM:** tocar, y grabar al vuelo con REC (ver 4.6).
- **CUR:** escribir en el patrón. Cada gesto se escribe en el paso del cursor (ver 4.5).
- **Un solo patrón, dos maneras de editarlo** (decidido por Alberto el 28/12/2026): CUR, con el cursor; JAM, al vuelo. Da igual en qué modo se escribió una nota: los dos modos suman a lo que haya y los dos pueden borrarlo. (Antes había dos capas, v1.6.)
- **DRM:** la batería, al estilo de una groovebox (ver 4.11) (decidido por Alberto el 29/12/2026).
- El botón SEQ (antes "Modo") pasa de JAM a CUR, a DRM y otra vez a JAM. Al encender: siempre JAM (decidido por Alberto el 27/12/2026; antes, SEQ, que es como se llamaba CUR). Lo primero que apetece es tocar, y en CUR las pruebas se quedaban escritas y llenaban el paso en 3 notas.
- El patrón suena igual en los dos modos: cambiar de modo no lo para.
- JAM y CUR se ven igual. Solo cambia el recuadro: "JAM" en blanco o "CUR" en el color del theme (ver 7). Siempre se ve uno solo, nunca los dos.
- Teclas del FM-1 sin sensibilidad a la fuerza. Con teclado MIDI externo, velocidad y sustain funcionan.
- MIDI: recibe notas por USB, cable y Bluetooth (lo que fm1-base ya permita). Escucha todos los canales. Sin seguir reloj MIDI externo en v1.
- Las notas MIDI funcionan igual que las teclas: suenan, en CUR escriben y en JAM con REC graban (decidido por Alberto el 22/12/2026).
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
- **En CUR, siempre fijo:** nunca avanza solo; solo lo mueve la rueda PRESETS, con el patrón sonando o parado.
- **En JAM, SEL lo cambia** entre fijo (lo mueve PRESETS, como en CUR) y **en marcha** (sigue al cabezal; PRESETS no hace nada). No hay más aviso en pantalla: se ve si el cursor se mueve o no. En CUR, SEL no hace nada.
- **Al entrar en JAM, el cursor siempre va en marcha**, aunque antes se dejara fijo: así no hay que recordar cómo quedó. JAM = el tiempo, CUR = tu cursor (decidido por Alberto el 27/12/2026). Si se fija con SEL, dura hasta salir de JAM. El cursor fijo es uno solo para JAM y CUR: al pasar de JAM en marcha a CUR, el cursor vuelve al último paso donde se dejó a mano.
- Al encender, en JAM y en marcha. El cursor fijo, el de CUR, está en el paso 1.

### 4.5 Escribir en CUR
- Un gesto = desde la primera tecla pulsada hasta soltar todas. Todo lo pulsado en un gesto es un solo acorde.
- El gesto se escribe en el paso del cursor al soltar la última tecla.
- Suma sus notas a las que ya hay en el paso, hasta 3 en total. Las que no caben no se escriben ni suenan: antes hay que vaciar el paso con REC. Una nota repetida no se duplica.
- Lo que tocas suena al pulsarlo.
- **REC, toque corto (menos de 0,3 s):** vacía el paso del cursor entero (decidido por Alberto el 28/12/2026). El cursor no se mueve.
- **REC mantenido con el patrón en marcha arrastra el borrado** (decidido por Alberto el 28/12/2026), igual que en JAM: desde los 0,3 s, los pasos por los que pasa el cabezal (también el de ese momento) se vacían enteros, hasta soltar REC. El paso del cursor no se borra, salvo que el cabezal pase por él.
- **Con el patrón parado, mantener REC 3 segundos vacía los 32 pasos**, sin preguntar y sin mensaje (solo en CUR). No cambia el largo (8, 16 o 32), ni el tempo, ni el swing, ni el sonido. Lo guardado con SAVE no se toca hasta el siguiente SAVE.
- Funciona igual con el patrón sonando o parado. Que el cabezal pase por un paso no cambia nada de lo que hay escrito.
- Se graba con la octava activa.

### 4.6 JAM (v1.6: grabar al vuelo)
- Las teclas suenan en directo. Sin REC, no escriben.
- **REC (toque corto, menos de 0,3 s) enciende o apaga la grabación.** La luz de REC está encendida mientras graba. Pasar a CUR la apaga. Mantener REC más tiempo no la cambia (v1.7), y mantenerlo 3 s con el patrón parado no borra nada: para vaciar el patrón, se mantiene REC una vuelta entera con la cinta sonando.
- Caben 3 notas por paso. Si el paso está lleno, la nota suena pero no se graba.
- **Con el cursor en marcha (como una cinta, v1.7):** grabar solo suma: lo que tocas se graba en el paso más cercano al momento en que lo tocas, y si no tocas no cambia nada. Si el paso ya tiene 3 notas, lo tocado suena pero no se graba. **Mantener REC más de 0,3 s borra:** desde ese momento, los pasos por los que pasa el cabezal (también el de ese momento) se vacían enteros, hasta soltar REC; si se suelta antes de llegar a un paso, ese paso se queda. Borra aunque la grabación esté apagada. Si mientras borras tocas y la grabación está encendida, lo que tocas se graba (borrar y grabar a la vez = sustituir). Con el patrón parado, REC queda armado y empieza a grabar al darle a PLAY (desde el paso 1).
- **Con el cursor fijo:** al soltar la última tecla, el gesto se suma al paso del cursor, igual que en CUR. Funciona con el patrón sonando o parado. REC mantenido en marcha borra igual, por donde pasa el cabezal.
- Se graba con la octava activa.

### 4.7 Voces
- 3 voces para patrón y directo juntos. **Abre paso lo último** (decidido por Alberto el 22/12/2026, en lugar de "manda el patrón"): si están todas ocupadas, se corta la nota que empezó a sonar antes, por orden de sonido (sea del patrón o del directo), y la nueva siempre suena. Así se puede tocar en JAM encima del patrón.
- Si una nota del patrón es la misma que una que aún suena, se vuelve a golpear esa voz sin cortar su resonancia (ver sección 2).
- Cuando se corta una nota, se apaga sin clic (ver sección 2).

### 4.8 El grid pequeño
- Va en la tira de abajo de la pantalla única (ver 7), en el centro.
- 16 pasos: una fila de 16 casillas. 8 pasos: 8 casillas juntas, la mitad de ancho y en el centro de la pantalla, sin huecos (decidido por Alberto el 27/12/2026). Al pasar a 8, la cola que sobra se apaga desde el final mientras las otras 8 se deslizan al centro; al volver a 16, al revés.
- 32 pasos: la fila se desdobla y aparece debajo otra de 16, con una animación corta y barata (una "mitosis" de unos 0,3 s). Con 8 o 16 no se ven casillas grises de sobra.
- **Referencia a ojo** (decidido por Alberto el 27/12/2026): la primera casilla de cada tiempo (pasos 5, 9, 13...) va en un gris más claro, y la primera del compás (1 y 17), algo más clara todavía.
- Cada casilla muestra de 0 a 3 puntitos según sus notas. Cursor = marco. Cabezal = casilla iluminada.
- Los nombres de las notas del paso del cursor ya no se escriben encima del 4.º reloj: la referencia son las teclas iluminadas, ver 6 (decidido por Alberto el 28/12/2026).
- Solo se redibuja lo que cambia.

### 4.9 Al encender
- Si hay algo guardado: el patrón, el largo, el sonido, el tempo y el swing tal como se guardaron, y el patrón parado.
- Si no (o al reiniciar con GLO): patrón vacío, largo 16, tempo 100, swing 0, las cuatro ruedas al 50 % y el theme azul (decidido por Alberto el 27/12/2026).
- Siempre: parado, modo JAM con el cursor en marcha, el cursor fijo en el paso 1, octava 0, sin grabar.

### 4.10 Fuera de v1
- Escuchar el paso al mover el cursor, polirritmos, divisiones raras, reloj MIDI, varios patrones o espacios de guardado, escalas, copiar y pegar pasos.

### 4.11 DRM: la batería (decidido por Alberto el 29/12/2026)
- Las cuatro primeras teclas negras eligen el sonido: bombo, caja, platos y percusión. Al pulsarla, suena (Claude).
- Las 16 teclas blancas, de Fa a Sol, son los 16 pasos del sonido elegido: una pulsación pone el golpe y otra lo quita. No se toca en directo.
- **Luces:** los golpes, encendidos; la primera tecla de cada tiempo (1, 5, 9 y 13), tenue, como referencia. De las negras, la elegida encendida y las otras tres tenues. El cabezal pasa encendido (Claude).
- **Siempre 16 pasos** (decidido por Alberto el 30/12/2026): los que caben en el piano, para tenerlo todo a la vista sin cambiar de ventana. Con la melodía de 32, la batería suena dos veces por vuelta; con la de 8, la melodía suena dos veces por cada vuelta de batería.
- El ritmo no da saltos al cambiar el largo de la melodía. Si la melodía se queda fuera del largo nuevo, las dos vuelven al paso 1; si pasa de 8 a 16 con la batería por su segunda mitad, la melodía sigue por la suya (Claude).
- En DRM, EDIT (el largo de la melodía) y PRESETS (el cursor) no hacen nada: lo que cambiarían no se ve ahí (Claude).
- La batería va con el patrón: mismo tempo y swing, y suena en los tres modos.
- REC en DRM (Claude): mantenido en marcha, borra solo el sonido elegido por donde pasa; con el patrón parado, 3 s, vacía toda la batería. Ni eso toca las notas, ni borrar notas en JAM o CUR toca la batería.
- Las notas MIDI siguen tocando el sinte.

## 5. Ruedas (knobs)

Decididas. Por su nombre en el aparato:

| Rueda | Posición | Función |
|---|---|---|
| MASTER | arriba izquierda | Volumen (la única con tope). Con el tope más bajo y la primera mitad del recorrido muy suave, para poder ajustar con cascos (decidido por Alberto el 27/12/2026) |
| SELECT | arriba derecha | Tempo (40–200 BPM, arranca en 100) |
| ALGORITHM | abajo derecha | Swing (0–75 %, arranca en 0) |
| PRESETS | abajo izquierda | Cursor del patrón |
| KNOB1 | derecha, 1.º | Materia: cuerda → madera → metal → cristal |
| KNOB2 | derecha, 2.º | Golpe: de entrada suave a golpe seco |
| KNOB3 | derecha, 3.º | Mano: apagar → dejar sonar → redoblar |
| KNOB4 | derecha, 4.º | Espacio: cerca y caliente → lejos, abierto y limpio |

- KNOB1–4 son macros: cada uno mueve varias cosas a la vez (ver 5.1).
- **El arco** (decidido por Alberto el 27/12/2026): cuando una rueda KNOB1-4 se repite sola (el vaivén, 5.1), una línea fina en el color del theme, por fuera de su reloj, marca de dónde a dónde se mueve, y la aguja va y viene dentro. Sin arco, no hay nada grabado en esa rueda. Con el patrón parado se queda.
- Al girar una rueda, la pantalla no muestra su nombre ni su valor (decidido por Alberto el 22/12/2026).

### 5.1 Qué mueve cada macro por dentro

Cada rueda responde a una pregunta:
- **Materia:** ¿qué objeto es?
- **Golpe:** ¿con qué lo tocas?
- **Mano:** ¿qué haces con él después del golpe?
- **Espacio:** ¿dónde está?

Plaits excita y Rings resuena. De Plaits se usa un motor: Filtered noise, que es lo que excita cada voz y va afinado a la nota. (Particle noise, las chispas de Brasa, se quita en la v1.8.)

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
- **Cristal sin chirrido** (decidido por Alberto el 23/12/2026): del metal (62,5 %) al cristal (100 %), un filtro suave sin resonancia se va cerrando solo, con una curva, y el cristal pierde algo de brillo. El usuario no toca el filtro. El corte sigue a la nota (las graves y las agudas se suavizan igual), y el golpe seco lo abre un poco en el ataque para no perder el "tic". Madera, metal y cuerda no cambian.

**El vaivén, igual en las cuatro ruedas (KNOB1-4)** (decidido por Alberto el 27/12/2026; empezó solo en KNOB3). El movimiento de una rueda se repite solo en cada vuelta del patrón, sin botón de grabar. **Donde se deja la rueda, manda.**
- Con el patrón en marcha, el sinte escucha durante una vuelta desde que se empieza a mover la rueda. Mientras, suena la mano.
- Llevar la rueda a un sitio y dejarla es una decisión: todo el patrón se queda ahí y no se repite nada.
- Ir y volver es un vaivén: se repite en los mismos pasos, apoyado en el punto donde se dejó la rueda. Se desliza de paso a paso y no salta al volver al paso 1.
- Mover la rueda otra vez con el patrón en marcha parte de lo que suena y sustituye su vaivén anterior. Si se sigue moviendo más de una vuelta, vale la última. Pasarse menos de 3 clics y corregir no cuenta.
- **Con el patrón parado no se borra nada:** girar la rueda solo cambia el punto de apoyo. Parar a media vuelta deja lo hecho hasta ahí.
- Afecta también a lo que se toca en directo, igual en JAM y en CUR. El reloj de cada rueda se mueve con su vaivén.
- Cada rueda lleva el suyo: tocar una no cambia el de las demás. Las reglas y los ajustes son los mismos para las cuatro.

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
- **Caída de tono** (decidido por Alberto el 23/12/2026): como en una percusión de verdad, al golpear la nota empieza un poco más aguda y baja a su sitio al apagarse, siguiendo la fuerza con la que vibra el objeto. No es un mando aparte: sale sola de Mano.
  - Apagado: cae rápido (golpe corto con "bup"). Libre: cae despacio con la cola. Redoble: el tono se queda un poco arriba mientras dura y cae al parar.
  - Cuánto cae lo marca **Golpe**: golpe seco = más caída; golpe suave, casi nada.
  - Cuánto le afecta a cada material, una **curva interna de Materia**, sin saltos: mucho en cuerda y metal, poco en madera, casi nada en cristal.

**Espacio (KNOB4): dónde está.** Sustituye a Brasa (decidido por Alberto el 23/12/2026). Se quitan las chispas y las cuerdas simpáticas.
- Izquierda: **cerca y caliente.** Mono y delante, con el máximo de **Calor**: el sonido cálido y gordo, sin que se note la distorsión.
- Al subir, a la vez y con curvas: el estéreo se abre y el Calor baja.
- **No se mueve solo:** funciona igual que las otras tres ruedas. Solo cambia si se gira, con su vaivén o con el LFO (decidido por Alberto el 28/12/2026; antes tenía un movimiento propio de 5,9 s que no seguía al patrón).
- Derecha: **lejos, abierto y limpio.** El estéreo, abierto del todo; sin Calor.
- Así, en los momentos de más espacio el sonido es el menos caliente.
- El final del recorrido queda libre: más adelante se decide si se añade algo más (ver 9).
- No hay reverb: el estéreo que se abre es lo que da la sensación de espacio.

**Sonido de partida:** las cuatro ruedas al 50 % (decidido por Alberto el 27/12/2026).

### 5.2 El LFO (decidido por Alberto el 28/12/2026)

Una onda que mueve sola las ruedas KNOB1-4. Es una sola para las cuatro; cada rueda decide cuánto le afecta.
- **Botón LFO:** entra y sale. Dentro, su luz está encendida y las ruedas cambian de trabajo:
  - **KNOB1-4:** cuánto mueve el LFO a esa misma rueda, de nada al máximo en 10 clics. Así no hay nada nuevo que memorizar.
  - **PRESETS:** la forma: de seno a cuadrado, con sus intermedios y ninguna otra, en 10 clics.
  - **SELECT:** la subdivisión: 4, 2 y 1 compases, blanca, negra, negra de tresillo, corchea, corchea de tresillo y semicorchea.
  - **ALGORITHM:** la fase, de 0 a 360 grados, de 10 en 10. Es la misma para las cuatro ruedas.
- **El centro** es donde está la rueda en la pantalla de siempre, y se puede mover con el LFO en marcha. Rueda al 40 % y LFO al 20 %: de 20 a 60 %.
- **Si no cabe, el centro se corre lo justo** (10 % y 20 %: de 0 a 40 %) y la onda conserva su forma. Al máximo, el LFO barre la rueda entera.
- **Manda sobre el vaivén:** el movimiento grabado a mano no se borra; espera y vuelve al bajar el LFO a cero.
- Va clavado al patrón: empieza de nuevo en cada Play, y si cambia el largo (EDIT) su principio vuelve a caer en el paso 1 (decidido por Alberto el 28/12/2026). Sigue moviéndose con el patrón parado. El swing no le afecta.
- SAVE lo guarda. De fábrica: sin LFO, en seno y de un compás.
- **La batería tiene su propio LFO** (decidido por Alberto el 30/12/2026), sin otra ventana: el botón LFO actúa sobre lo que está elegido. En DRM, mueve las cuatro ruedas de la batería; en JAM y CUR, las del sonido. Otra vez LFO, y se vuelve a donde se estaba. Cada uno tiene su forma, subdivisión, fase y cantidades. Pasar con SEQ de la batería a JAM (o de CUR a la batería) sale del LFO, para no cambiar de uno a otro sin querer (Claude).

### 5.3 Los efectos: botón FX (decidido por Alberto el 29/12/2026)

- El botón FX entra y sale, sin otra pantalla: igual que con el LFO, KNOB1-4 pasan a ser los cuatro efectos, y sus relojes enseñan cuánto hay de cada uno. Los que aún no existen salen sin aguja.
- No se añade ninguno que no se haya hablado con Alberto. Nada de reverb, delay, chorus, phaser o distorsión de siempre: han de servir para diseñar el sonido.
- **KNOB4: atenuar los agudos.** Baja el volumen de las **notas** agudas, no sus frecuencias: no es un filtro. El bajo manda con todo su brillo y la melodía queda detrás. Hasta Do3 no cambia nada; desde Do5, todo; entre medias, una curva. A tope, 24 dB menos (Claude: las notas y la cantidad). No afecta a la batería.
- KNOB1-3: libres.

### 5.4 La batería (decidido por Alberto el 29/12/2026)

Cuatro sonidos calculados, con voces aparte: el sinte conserva sus 3 notas. En DRM, KNOB1-4 son sus cuatro ruedas, una por sonido y sin más ajustes. Cambian el golpe siguiente.
- **KNOB1, bombo:** de 808 redondo, con algo de color hacia los 900 Hz y sus armónicos para que se oiga sin cascos (no es distorsión), a acústico, más corto, con membrana, maza y golpe en el pecho.
  - **Sin nota** (decidido por Alberto el 30/12/2026): el tono es el mismo en toda la rueda y no se queda quieto en ninguna nota; baja un poco mientras se apaga. Poco resonante, y sin una cola larga ni mucho ruido en el lado acústico.
- **KNOB2, caja:** de 808/909 con clic, por una acústica seca y acartonada en el centro, a una acústica abierta.
- **KNOB3, platos:** cerrado → ride → abierto → crash, y todo lo de en medio.
- **KNOB4, percusión:** shaker → semillas con madera → caja china → conga (Claude: el recorrido).
- De fábrica: bombo y caja al 30 %, plato cerrado y shaker (Claude).
- **Sus ruedas se graban** igual que las del sonido (el vaivén, 5.1), con sus 16 pasos como vuelta, y las mueve su LFO (5.2) (decidido por Alberto el 30/12/2026). Como la rueda se lee al golpear, cada golpe sale con el valor de ese momento.

**Límites del chip:** las piezas nuevas (notas vivas, estéreo, Calor, caída de tono) se miden cada una por separado en el PC. Si no llega, se recorta en este orden:
1. notas vivas cada más tiempo (por ejemplo, cada 40 ms);
2. más tarde, el plan B: el resonador de objeto pasa al Modal de Plaits, que es más ligero.

Antes de quitar voces, se simplifica todo lo anterior.

## 6. Botones v1

- Las ruedas ya están decididas en la sección 5. Esta sección es solo de botones.
- Funciones: Play/Stop, REC (en CUR, un toque vacía el paso del cursor; en JAM, un toque = graba sí / no; mantenido en marcha, en los dos modos, vacía los pasos por los que pasa; en CUR, mantenido 3 s con el patrón parado, vacía todo), SAVE (guarda; ver sección 1), JAM/CUR, Octava −, Octava +, largo (8 → 16 → 32 → 8), cursor fijo / en marcha en JAM (SEL).
- Botones físicos: JAM/CUR = SEQ (antes "Modo"), largo = EDIT (antes "Largo"), cursor = SEL. Play/Stop, REC, SAVE y Octava −/+ usan sus botones propios del aparato. SEL + HOME = modo de depuración: CPU y MAX, lo que gasta el sonido; LCD, lo que gasta la pantalla; FPS, sus fotogramas por segundo (pulsar HOME con SEL mantenido no cambia el cursor).
- GLO, toque corto: cambia al theme siguiente, al soltar. Es un sitio provisional, a falta de otro uso (decidido por Alberto el 27/12/2026).
- **GLO, mantenido medio segundo: metrónomo sí / no** (decidido por Alberto el 27/12/2026). Su luz se queda encendida mientras suena.
  - Un golpe seco, **sin nota reconocible**, para que no empuje a ninguna tonalidad. Siempre el mismo sonido: solo cambia la fuerza, un poco más fuerte el primer tiempo del compás y más suaves los demás. No gasta ninguna de las 3 voces.
  - Marca las negras. Por debajo de 80 BPM, también las corcheas, más flojas.
  - Suena solo con el patrón en marcha, con sus pasos; con el patrón parado, callado (decidido por Alberto el 27/12/2026). No se graba ni se guarda, y al encender está apagado.
- **GLO, mantenido 5 segundos: reiniciar el aparato** (decidido por Alberto el 27/12/2026). Pregunta en inglés, "reset everything?", en una pantalla limpia, sin nada superpuesto: "yes" a la izquierda y "no" a la derecha, los dos en gris.
  - Se contesta solo con KNOB4: un clic hacia el lado del botón. El elegido se ilumina medio segundo con el color del theme, el texto en blanco, y se hace. Mientras pregunta, el resto del panel no hace nada.
  - "yes" borra el patrón, lo grabado en las ruedas y lo guardado con SAVE, y deja todo como de fábrica (ver 4.9), con el theme azul. "no" no cambia nada, tampoco el metrónomo.
- **HOME:** desde cualquier sitio, a la pantalla inicial, la del sonido (decidido por Alberto el 28/12/2026).
- **FX:** entra y sale de los efectos (ver 5.3) (decidido por Alberto el 29/12/2026).
- HOME también sale de DRM, a JAM (Claude).
- **LFO:** entra y sale de los ajustes del LFO (ver 5.2) (decidido por Alberto el 28/12/2026). En DRM, del de la batería (decidido por Alberto el 30/12/2026).
- El resto de botones, sin uso en v1.
- **Las teclas se iluminan** con las notas que va tocando el patrón, para ver en qué escala está al improvisar (decidido por Alberto el 27/12/2026). Lo que tocas tú no las enciende. Si una nota cae fuera del teclado con la octava activa, se ilumina la misma nota en la octava más cercana.

## 7. Pantalla v1

- **Una sola pantalla**, igual en JAM y en CUR. La de inicio es la animación (cristal/cámara v16): un objeto que vibra con cada nota, cambia de aspecto con Materia (también la cuerda).
- Abajo, una tira pequeña: a la izquierda el recuadro JAM/CUR y en el centro el grid pequeño. (ver 3 y 4.8; si hay diferencias, manda la 4.8).
- Arriba, a la izquierda el tempo (blanco) y el swing (el color del theme); a la derecha, dos barras enanas sin borde sobre una pista tenue: la CPU del audio (blanco) y la batería (el color del theme). Sin dato de batería (USB, la web), un tridente USB enano en su sitio. "SAVED" las tapa mientras sale (decidido por Alberto el 22/12/2026).
- **El LFO en pantalla** (decidido por Alberto el 28/12/2026): el arco de una rueda que mueve el LFO va en blanco (el del vaivén, en el color del theme). Con el botón LFO, las agujas se mueven igual que en la pantalla de siempre, pero con la punta en el color del theme: lo que se cambia es el arco. Arriba, en lugar del tempo y el swing, la subdivisión (blanco) y la fase (el color del theme); a la derecha, la onda, pequeña, donde la figura no la toca.
- **DRM y FX en pantalla** (decidido por Alberto el 29/12/2026): la misma pantalla. El recuadro dice "DRM" en el color del theme y el grid enseña el sonido elegido: sus golpes, casillas en ese color. Las agujas de los relojes enseñan la batería (o los efectos), con la punta en el color del theme.
- **Themes** (decidido por Alberto el 27/12/2026): cambia el color de la figura, los relojes, el swing, CUR, el cursor en CUR y la batería; el blanco, los grises y el negro no cambian. Hay tres y habrá más:
  - **Azul**, el de partida: `#0D97C6`, el azul del logotipo.
  - **Rosa**: `#FF8CE2`, el de antes.
  - **Dorado**: `#E6AC27`, un amarillo dorado algo cálido, sin llegar a naranja (decidido por Alberto el 28/12/2026).
- **Pantalla de entrada** (decidido por Alberto el 27/12/2026):
  - El logotipo (僧, "monje") en blanco, sin el círculo, sobre el color del theme guardado en toda la pantalla: su azul `#0D97C6`, el rosa o el dorado (decidido por Alberto el 27/12/2026). Un poco a la izquierda del centro, para que no parezca que pesa hacia la derecha.
  - El logotipo va algo por encima del centro, separado de lo de abajo.
  - Casi en el borde inferior, pequeño y con la letra del tempo: a la izquierda la versión ("moine_v1.9") y a la derecha "by mxnk.mxnk".
  - Debajo del logotipo, una barra de carga pequeña, de adorno: avanza en tres tropezones y se llena en 2,5 segundos. Al llenarse se cambia por el texto "press any button" (llena y quieta parecía un trazo más del símbolo).
  - Se queda hasta que se toca algo (tecla, botón o rueda) o llega una nota MIDI. Ese primer toque solo la quita: ni suena ni escribe.
- Estética final y "mundo": pendiente de otro brainstorm.

## 8. Límites del chip

- El resonador es lo más pesado. Probar con 1 voz y luego con 3. Si no llega, se simplifica el resonador antes que quitar voces (ver plan B en 5.1).
- Lo visual depende de la memoria: primero el objeto simple; nada de animaciones por fotogramas hasta medir cuánta memoria queda.
- Pantalla confirmada: 240×240, color. Caben como mucho dos imágenes completas en memoria: redibujar solo lo que se mueve.
- Todo se prueba en el simulador y en el PC. Nada se instala en el aparato hasta que el firmware esté terminado y Alberto lo decida.

## 9. Pendiente para después de v1

- Del secuenciador: lo que dice 4.10.
- Más themes, y dónde se eligen (GLO es provisional).
- El final del recorrido de Espacio (KNOB4): qué añadir en lugar de las cuerdas simpáticas (Alberto, 23/12/2026: "ya pensamos qué meter").
- Del resto: otros usos de los botones libres, otros modos de Rings (aparte de Modal y String) y otros motores de Plaits, estética final y "mundo", nombre definitivo.
