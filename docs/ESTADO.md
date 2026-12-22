# Estado de Moine

**Fecha:** 22 de diciembre de 2026 · Probado solo en el ordenador y en el simulador web. No se ha flasheado nada en el FM-1.

## 1. Hecho y funciona (en el simulador)

- **DISENO v1.7: la cinta ya no borra sola (22/12/2026, pedido por Alberto).** Por probar en la web.
  - Con el cursor en marcha, grabar solo suma: si no tocas, la vuelta siguiente no cambia nada.
  - Mantener REC más de 0,3 s con la cinta sonando borra lo de JAM de los pasos por los que pasa el cabezal (también el de ese momento), hasta soltar. Funciona con la grabación apagada; si graba y tocas, lo tocado se queda (sustituye). Mantenido no cambia la grabación; el toque corto sí.
  - En JAM, mantener REC 3 s ya no borra todo. En SEQ, igual que antes.
  - El cursor fijo en JAM, como en la v1.6 (el gesto sustituye lo de JAM del paso).
  - Pruebas: `tests/core.txt` 19 (306 comprobaciones, 0 fallos).
- **DISENO v1.6: grabar en JAM (22/12/2026, pedido por Alberto).** Por probar en la web.
  - Cada paso guarda de qué capa es cada nota: SEQ (escrita) o JAM (grabada). Suenan y se ven igual. 3 notas en total y mandan las de SEQ.
  - JAM: REC corto = grabar sí / no (luz de REC). SEL = cursor fijo / en marcha (SEL + HOME no lo cambia). Pasar a SEQ apaga la grabación; el cursor de SEQ siempre es fijo.
  - Cursor en marcha + REC + PLAY = cinta: lo que tocas cae en el paso más cercano (no se oye dos veces). (Borraba cada paso al pasar: cambiado en la v1.7.)
  - Cursor fijo + REC: al soltar la última tecla, el gesto sustituye lo de JAM del paso del cursor (también parado).
  - REC en SEQ borra solo lo de SEQ del paso del cursor. REC mantenido 3 s borra la capa del modo.
  - SAVE guarda las dos capas (formato 2; lo guardado antes se sigue cargando).
  - Las notas, a la derecha (el mismo borde que SAVED y las barras) y 8 px más arriba; en marcha cambian con el cabezal.
  - Pruebas: `tests/core.txt` 19 (294 comprobaciones, 0 fallos) y `app/tests/basic.txt`. Firmware: flash 129,7 KB (+3,3 %), RAM 220,8 KB (−0,3 %), audio −6,7 %: sin aviso.
- **ORDEN G1 (22/12/2026): una sola pantalla y los modos JAM/SEQ.** Por revisar en la web.
  - Ya no hay pantalla de Grid: la animación es la única, igual en JAM y en SEQ.
  - Abajo a la izquierda, un recuadro con "JAM" en blanco o "SEQ" en rosa (#ff8ce2), con la letra del tempo.
  - El botón SEQ cambia de modo. Al encender, JAM.
  - En SEQ, lo que se toca se suma al paso del cursor al soltar la última tecla (hasta 3 notas, sin repetir; la que sobra ni se escribe ni suena). REC borra solo ese paso. El cursor no avanza solo (lo mueve la rueda PRESETS).
  - En JAM nada escribe y REC no hace nada. El teclado MIDI hace lo mismo que las teclas.
  - Voces: manda el patrón. Sin voz libre, una nota en directo no suena; el patrón nunca se corta por tocar.
  - Al girar las ruedas ya no sale ningún mensaje. La luz de REC ya no se usa.
- **Arriba a la derecha y notas en inglés (22/12/2026, pedido por Alberto).** Por revisar en la web.
  - Dos barras enanas (12 × 2 px, sin borde, sobre la pista tenue de los relojes) en la fila del tempo: la CPU del audio en blanco (la media que mide el aparato) y la batería en rosa (4 niveles de fm1-base). Sin dato de batería (enchufado por USB, o en la web) sale un tridente USB enano en rosa. En la web la CPU no se mide: solo la pista. "SAVED" las tapa 1,5 s.
  - Las notas del paso del cursor, en inglés y sin octava (C, F#...), apiladas encima del 4.º reloj y centradas con él, sin tocarlo. Si el paso tiene la misma nota en dos octavas, sale dos veces.
  - (Las notas pasaron a la derecha de la pantalla con la v1.6.)
- **La cuerda crece con Materia (22/12/2026, pedido por Alberto).** De Materia 0 % a 25 % la cuerda va del 70 % al 100 % de su largo, en línea recta con la rueda, encogiéndose hacia el centro; los puntos de los extremos van con ella y la vibración es igual de grande. Al 25 %, sin salto hacia la placa (`STR_LEN_MIN` en `core/scene.c`).
- **Voces: abre paso lo último que suena (22/12/2026, pedido por Alberto).** Por probar en la web.
  - Fallo arreglado: en JAM, tras 3 notas, la 4.ª no sonaba hasta que callaba alguna cola (varios segundos), aunque las 3 fueran del directo. Parecían teclas rotas.
  - Ahora, sin voz libre, se corta la nota que empezó a sonar antes (del patrón o del directo, por orden de sonido) y la nueva siempre suena, sin clic.
  - Prueba nueva en `tests/core.txt` (17): tocar 5 notas seguidas en JAM, todas suenan.
  - Apuntado en DISENO.md 2 y 4.7 (antes "manda el patrón").
- **SAVE y REC mantenido (22/12/2026).** Por revisar en la web.
  - SAVE guarda al momento el patrón (32 pasos), el largo, el sonido (4 ruedas), el tempo y el swing, y arriba a la derecha sale "SAVED" 1,5 s (letra del tempo). Un solo hueco, se sobrescribe siempre.
  - Al encender se carga lo guardado: parado, cursor en el paso 1, octava 0, SEQ. Si lo guardado no vale (o no hay), lo de partida.
  - En el FM-1, lo guarda fm1-base en su sitio reservado (`OBJ_STATE`, dos copias: un corte de corriente a medias deja la anterior). Mientras escribe en la flash el sonido puede pararse un instante: lo hace fm1-base, se verá en el aparato.
  - En la web, en el navegador (localStorage): vuelve al recargar la página.
  - Mantener REC 3 s borra los 32 pasos, en JAM y en SEQ, sin mensaje. Largo, tempo, swing, sonido y lo guardado no cambian.
  - Probado en el ordenador (`tests/core.txt` 15 y 16), en el simulador de fm1-base con su flash (apagar y encender) y la web en Node.
- **ORDEN G2 (22/12/2026): el grid pequeño y las notas.** Por revisar en la web.
  - Abajo en el centro, 16 casillas. Con 8 pasos solo se ven las de los sitios pares (mismo ancho). Con 32, una segunda fila sale de la primera en ~0,3 s (la "mitosis").
  - Cada casilla, de 0 a 3 puntitos. Cursor = marco (blanco en JAM, rosa en SEQ). Cabezal = casilla iluminada.
  - Abajo a la derecha, las notas del paso del cursor (Do4, Sol#3...), de grave (abajo) a aguda, con la letra del tempo. La de abajo, a la altura del recuadro; las otras dos, encima del 4.º reloj (lo eligió Alberto).
  - Solo se vuelven a enviar las filas de la tira cuando cambia algo (`core/strip.c`).
  - EDIT: 8 → 16 → 32 → 8 (ya estaba).
  - **Retoques pedidos por Alberto (22/12/2026):**
    - Grid pixel perfect: casillas cuadradas de 7 × 7 píxeles, con 1 píxel entre cada una (también entre las dos filas). El marco del cursor va por dentro de la casilla. La mitosis se mueve de píxel en píxel.
    - Los 4 relojes, 6 px más arriba (y = 207 en vez de 213): ya no tocan el recuadro ni el grid.
    - La web escala la pantalla por un número entero (antes, ×1,31: unos píxeles salían dobles y otros no, y los huecos parecían distintos).
    - **Al encender: SEQ.** Lo decidió Alberto; apuntado en DISENO.md 3 y 4.9.
- **Pantalla de animación (ORDEN 1):** la figura y la cámara de la referencia `docs/referencia/pantalla-v16.html`, portadas línea a línea (`core/scene.c`).
  - Materia: cuerda → placa → volumen → metal → cristal, con los saltos animados del 25 % y del 50 %.
  - Debajo, los cuatro relojes de las ruedas. Arriba, el tempo y el swing.
  - Las líneas son gruesas, con bordes suavizados y puntas redondas (`core/raster.c`).
  - **Notas (ORDEN 2):** cada nota que empieza a sonar (teclas, Grid o MIDI) llama a play().
    - En Cuerda, la cuerda vibra con un punto blanco donde se pulsa. En el resto, los pulsos viajan y se ramifican por las aristas, y el vértice de entrada se enciende en blanco.
    - k = velocidad/127 (teclas del FM-1 y Grid: k = 1). El registro: < 60 grave, 60-71 media, ≥ 72 aguda (constantes en `core/internal.h`).
    - Como mucho 4 notas animadas a la vez.
  - **Marcador y relojes (ORDEN 3):** ya estaban desde la ORDEN 1. Comprobados con 6 tempos y swings (`node tools/screen_ref.mjs hud`): las cifras salen idénticas a la referencia. En los relojes solo cambia el suavizado del borde (unos 100 píxeles).
  - Comparada con la referencia (`compare`, `notes`, `hud`): coinciden ~98,6-99,7 % de los píxeles. Las aristas salen ~2 % más apagadas: la referencia pinta dos veces el borde de cada unión entre trozos y Moine una (por la optimización).
- **Patrón:** 8, 16 o 32 pasos (EDIT cambia el largo), PLAY, tempo, swing y cursor.
- **Sonido:** 3 voces de "objeto golpeado" (madera, metal, cristal), con las ruedas Materia, Golpe, Mano y Brasa.
  - **ORDEN S1 (22/12/2026), por escuchar en la web:**
    - **Estéreo:** el truco de Rings, con los parciales impares a la izquierda y los pares a la derecha. Desde S4 el fundamental va al centro y Brasa lo abre y lo mueve.
    - **Corte sin clic:** una voz cortada para otra nota se apaga en 4 ms (`FADE_MS`). Medido con `tools/clicks.py`: antes el corte daba un golpe de agudos 5 veces más fuerte; ahora nada (0,9).
    - **Misma nota:** en el patrón o en directo, vuelve a golpear su voz sin cortar la resonancia.
  - **ORDEN S2 (22/12/2026), por escuchar en la web: notas vivas.**
    - Cada 20 ms, cada nota que suena reajusta su resonador con las cuatro ruedas de ahora. Llega a los valores nuevos en ~60 ms, sin escalones (`LIVE_MS` y `LIVE_SMOOTH_MS` en `core/voice.c`).
    - El brillo cae durante la cola hasta el 60 % (`TAIL_BRIGHT`).
    - Comprobado: bajar la tercera rueda con una nota de metal sonando la calla a 1,3 s (antes seguía a −44 dB). Un giro brusco de Materia o Golpe no da clic (`tools/clicks.py`). La cola se oscurece más que antes (`tools/brillo.py`).
  - **ORDEN S3 (22/12/2026), por escuchar en la web: KNOB3 = Mano** (sustituye a Aliento; en pantalla, MANO). Ya no hay roce de ruido.
    - Izquierda, **apagado**: resonancia corta y más oscura (madera: calla antes de 1 s).
    - Centro, **libre**: suena hasta apagarse sola, con la duración del material (madera: ~3,5 s).
    - Derecha, **redoble**: la misma voz se vuelve a golpear sola, flojito, al tempo del Grid. Corcheas, semicorcheas y fusas al girar; a 100 BPM, un golpe cada 301, 150 y 75 ms (medido con `tools/redoble.py`).
      - En Instrumento, mientras se mantiene la tecla. En el Grid, durante 1,5 s, cada vez más flojo, como una ola.
    - Los tramos se ajustan de oído arriba del todo en `core/voice.c`: `MANO_LIBRE` (50 %), `MANO_REDOBLE_8/16/32` (60, 75 y 90 %), `DAMP_APAGADO`, `DAMP_LIBRE`, `APAGADO_DARK`, `REDOBLE_LEVEL` (40 %) y `REDOBLE_GRID_MS`.
  - **ORDEN S4 (22/12/2026), por escuchar en la web: KNOB4 = Brasa** (sustituye a Inquietud; en pantalla, BRASA; al encender, 25 %). Ya no hay variaciones al azar de afinación ni de Structure.
    - Izquierda: quieto y cerrado. Los dos lados salen idénticos (mono, delante).
    - Hasta el 40 % (`BRASA_ABRE`) el estéreo se abre (`WIDTH_ABIERTO`) y se mueve despacio, una vuelta cada ~6 s (`MOVE_HZ`). Se mueven la Position de Rings (`MOVE_DEPTH`) y el fundamental, que va de un lado a otro (`PAN_MOVE`). Medido con `tools/estereo.py`: el sonido va de +10 dB a un lado a −8 dB al otro.
    - Cambio en el estéreo de S1: el fundamental ya no va solo a la izquierda. Con el estéreo abierto, la cola (casi solo fundamental) se quedaba colgada a la izquierda (+20 dB).
    - Desde el 30 % (`BRASA_CHISPAS`), las chispas, solo en las colas. Antes casi no sonaban (fallo: su fuerza salía miles de veces pequeña). Ahora duran lo que la nota (`EMBER_MUL`). A Brasa 100 suben la cola unos 5-8 dB (`SPARK_GAIN`, `SPARK_DENSITY`).
    - Las cuerdas simpáticas van en la S6. Todas las constantes, arriba en `core/voice.c`.
  - **ORDEN S5 (22/12/2026), por escuchar en la web: la cuerda en Materia** (el modo String de Rings).
    - Materia 0-25 %: cuerda, de blanda y oscura a fina y brillante. 25 %: madera pura; 62,5 %: metal puro; 100 %: cristal puro. Entre medias cambia poco a poco.
    - Cada nota elige cuerda u objeto al empezar y lo mantiene. Si la misma nota suena otra vez tras cruzar el 25 %, la vieja se corta y la nueva sale del otro tipo.
    - Golpe en la cuerda: el punto donde se puntea y la dureza, de yema (sorda) a púa (brillante). Sin el chasquido de los objetos: en la cuerda daba un golpe sordo.
    - Mano en la cuerda: pizzicato (0,2-0,4 s), libre (la blanda ~1,5 s, la fina ~4 s) o trémolo a tempo.
    - Brasa mueve el punto de punteo. La nota más grave del FM-1 (Fa1, octava −2) suena afinada; lo más grave por MIDI sube una octava.
    - Arreglado: la excitación dejaba en la cuerda una parte continua que no suena (la mayor parte de lo que salía).
    - Todo se ajusta arriba en `core/voice.c`: `MATERIA_CUERDA`, `STR_BRIGHT_*`, `STR_DISP_*`, `STR_DAMP_*`, `STR_EXCITE` y `STR_LEVEL`.
  - **ORDEN S6 (22/12/2026), por escuchar en la web: cuerdas simpáticas en Brasa.**
    - Son 2 cuerdas compartidas, en la versión barata: un eco corto con realimentación y un filtro suave, a media velocidad. Están afinadas a la nota más grave que suena y a su quinta (medido: 261 Hz con un Do4), y solo se reafinan cuando cambian las notas.
    - Desde Brasa 60 % (`BRASA_SIMPATICAS`) crecen hasta el 100 %. Con Brasa por debajo, o cuando callan las notas y su halo, se apagan y no gastan.
    - Su halo dura lo mismo en cualquier nota (`SYMP_T60`, 2 s). Con madera, a los 0,5 s suena tan fuerte como la nota. Lo que las hace vibrar es `SYMP_IN` y su volumen `SYMP_OUT`.
  - Con esto está todo el sonido de DISENO.md v1.4.
- **Medidas del sonido v1.4** (`tools/bench_pieces.sh`): todo junto, en el peor caso, ~79 % de lo que gasta h1 y 46 % de RAM. La reverb se quitó.
- **Web:** se publica sola en https://emrstuff.github.io/fm1-moine/ con cada push.

## 2. A medias o falla

- **Lo que gasta la tira (G2):** dibujar un fotograma entero cuesta unos 25-35 µs más en este PC (+7-10 % con el objeto a la vista; +25 % con Materia a 0, donde el objeto casi no gasta). Medido antes/después en la misma tanda (mediana de 9) con el peor caso de la tira: 32 pasos con 3 notas, el patrón sonando. Ejemplo: Materia 55 %, de 390 a 423 µs. En el aparato casi siempre se envían menos filas: la tira solo cuando cambia.
- **La pantalla gasta mucho procesador** (`tools/bench_screen.sh`).
  - Optimizada (21/12/2026): de ~0,7-0,8 ms a ~0,3-0,5 ms por fotograma en este PC (~40 % menos). Con 3 notas, a 25 por segundo, es ~1-1,2 veces lo que gasta el audio de h1 (antes ~1,6-1,9).
  - En el FM-1 no se sabe si llega a 25 fps: hay que medirlo en el aparato (modo de depuración).
  - Lo que más gasta siguen siendo las aristas.
- **Tras SAVE:** flash 128,8 KB (+2,6 %), RAM 220,8 KB (−0,4 %). Sin aviso.
- **Tras G2:** flash 127,6 KB (+1,6 %; las letras de las notas, 2 KB), RAM 220,6 KB (−0,4 %). Sin aviso.
- **RAM tras G1:** 220,5 KB de 456 KB (48,4 %); quedan libres unos 235 KB. Flash 122,6 KB (−2,4 %).
  - Quitar la imagen del Grid solo libera ~1 KB: esos 57,6 KB eran compartidos y la animación usa casi todos (lista de trazos ~29 KB, puntos 10 KB, franja de envío y tramos). Se podría recortar si en el aparato se ve que sobran trazos.
- **Firmware compilado (21/12/2026):** `app/build/moine.fwsc` (617 KB, identidad `FM-1_7300`).
  - Se compila en una copia limpia dentro de Ubuntu (`~/fm1-moine-build`): los archivos de esta carpeta tienen finales de línea de Windows.
  - El compilador de JieLi (lo descargó Grok) está comprobado por su huella.
  - Cifras aceptadas por Alberto: tras S1 (flash 115,5 KB, RAM 188,9 KB, audio 57 % de h1), tras S5 y tras S6 (abajo).
  - Con la ORDEN S2: flash 116,2 KB (20,5 %), RAM 189,0 KB (41,4 %), audio 54 % de h1 (mediana de 9 tandas; el PC mide con mucho ruido, de 47 a 85 %). Las notas vivas suben el audio un 3-4 % (antes/después en la misma tanda).
  - Con la ORDEN S3: flash 116,6 KB (+1,0 % sobre lo aceptado), RAM 189,0 KB (+0,1 %), audio 54 % de h1 (mediana de 7 tandas). El redoble casi no cambia el audio (antes/después: igual dentro del ruido).
  - Con la ORDEN S4: flash 117,5 KB (+1,8 %), RAM 189,0 KB (+0,1 %), audio 56 % de h1 (mediana de 7 tandas). Antes/después en la misma tanda: +1 % con Brasa al 25 %, +7-8 % con Brasa al máximo (las chispas ahora sí hacen sonar los resonadores).
  - Con la ORDEN S5: flash 123,8 KB, RAM 213,5 KB (46,8 %), audio 49 % de h1 (mediana de 7 tandas). **Aceptadas por Alberto el 22/12/2026** (la RAM subía un 13 %: 4 cuerdas, una por voz y una de repuesto para los cortes). Tres cuerdas gastan lo mismo que tres maderas gracias a un atajo en la rigidez; antes, un 33 % más.
  - Con la ORDEN S6: flash 125,6 KB (+1,4 %), RAM 221,6 KB (+3,8 %; 8 KB de las 2 cuerdas simpáticas).
    - Audio: `tools/budget.py` da una mediana de 59-60 % de h1, +22 % sobre lo aceptado. Es ruido de este PC: las tandas salieron de 45 a 118 %. Con Brasa al 25 % (lo que mide) las simpáticas ni se calculan.
    - Antes/después en la misma tanda, Brasa al 25 %: igual.
    - Peor caso (3 voces, Brasa 100, redoble en fusas): ~5 % más que antes de S6, ~1,2 veces el caso normal (unos 60 % de h1). Con cuerda: +7 %.
    - **Aceptadas por Alberto el 22/12/2026**, con una medida más tranquila: mediana de 9 tandas, 54 % de h1 (de 48 a 60 %).
  - `app/tests/basic.txt` pasa en el simulador de fm1-base, con capturas de JAM y de SEQ.
- **Instalación preparada, NO hecha:** ver `docs/INSTALAR.md`. El instalador y los firmwares de fábrica V15 y V16 (comprobados) están en `build/instalador/`.
- **Las cifras de tempo y swing** son una copia de cómo las dibuja Chrome en Windows (letra Consolas, negrita, 15 px), sacada con `node tools/screen_ref.mjs font`.
- **Probado solo en el ordenador:** la web no se ha probado en un navegador de verdad, y nada se ha probado en el FM-1.
- **Créditos:** falta el archivo de créditos de Mutable Instruments.

## 3. Dudas de diseño para Alberto

Resuelto (22/12/2026): DISENO.md v1.5 aprobada (JAM y SEQ, una sola pantalla). Al girar una rueda no se enseña su nombre. El teclado MIDI escribe en SEQ igual que las teclas. Guardar: el botón SAVE guarda patrón, largo, sonido, tempo y swing, y dice "SAVED". Mantener REC 3 s borra el patrón (antes se pensó en 4 s). Antes (21/12/2026): La línea de CPU del modo de depuración se queda arriba a la derecha.

Ninguna abierta ahora mismo.

## 4. Siguiente paso recomendado

1. **Programar lo decidido en DISENO.md v1.5** (aprobada el 22/12/2026; aún no está en el programa):
   - hecho en G1: una sola pantalla, recuadro JAM/SEQ, modos JAM y SEQ, voces, sin nombre de rueda;
   - hecho en G2: el grid pequeño con la mitosis y las notas del paso;
   - hecho: SAVE (con "SAVED" y carga al encender) y mantener REC 3 s.
   Con esto está todo lo de DISENO.md v1.5 en el programa.
2. Después, con el visto bueno de Alberto: instalar siguiendo `docs/INSTALAR.md` y medir la pantalla en el FM-1 (modo de depuración).
