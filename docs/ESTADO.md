# Estado de Moine

**Fecha:** 30 de diciembre de 2026 · **La v1.14 está instalada en el FM-1 de Alberto** (30/12/2026) y todo está subido a GitHub. La v1.9, instalada antes, arrancaba y sonaba, pero la pantalla salía rota. (El estado más detallado de días anteriores está en el historial de git de este archivo.)

## 1. Hecho y funciona (en el simulador)

- **Hoy (27/12/2026), v1.9**, pedida por Alberto. Se escucha y se ve en https://emrstuff.github.io/fm1-moine/:
  - **Pantalla de entrada:** el logotipo en blanco (en vector, 333 bytes) sobre su azul `#0D97C6`, `moine_v1.9` y `by mxnk.mxnk`. Barra de carga de adorno: tres empujones en 2,5 s. Al llenarse se cambia por `press any button`. Se queda hasta que se toca algo; ese primer toque solo la quita (ni suena ni escribe).
  - **Themes:** azul (el de partida) y rosa `#FF8CE2`. GLO pasa de uno a otro (sitio provisional). Se guarda solo, aparte de SAVE. Los colores, en `core/theme.h`; la versión, en `core/version.h`.
  - **Cursor de JAM:** al entrar en JAM siempre sigue el tiempo. SEL lo fija, pero solo hasta salir de JAM.
  - **Grid de 8 pasos:** 8 casillas juntas y centradas; la cola se apaga al pasar de 16 a 8.
  - **Vaivén de KNOB3 (Mano):** ir y volver con el patrón en marcha se repite solo en cada vuelta; dejar la rueda en un sitio es una decisión y manda. Parado no se borra. SAVE lo guarda.
  - **v1.9.1:** arreglo de la pantalla rota. La franja que se estaba enviando se dibujaba encima (`app/app.c`); ahora hay dos memorias por turnos. Prueba nueva, `tests/pantalla_dma.c`: antes fallaban 400 fotogramas de 400, ahora ninguno.
  - **v1.9.2:** al encender, siempre JAM (sin grabar y con el cursor en marcha). Imagen `moine-1.9.2` (`FM-1_732`).
  - **v1.9.3:** en SEQ, REC mantenido con el patrón en marcha borra al paso lo escrito en SEQ (como en JAM, cada modo su capa); un toque corto borra el paso del cursor; 3 s borra todo lo de SEQ solo con el patrón parado. Imagen `moine-1.9.3` (`FM-1_733`).
  - **v1.9.4:** GLO mantenido 0,5 s = metrónomo sí / no (un toque sigue siendo el theme). Imagen `moine-1.9.4` (`FM-1_734`).
  - **v1.9.5:** en el grid, el principio de cada tiempo en gris más claro, y el del compás más claro aún. Imagen `moine-1.9.5` (`FM-1_735`).
  - **v1.9.6:** la pantalla de entrada sale con el color del theme guardado (azul o rosa), desde el primer instante. Imagen `moine-1.9.6` (`FM-1_736`).
  - **v1.9.7, instalada:** el vaivén, en las cuatro ruedas KNOB1-4, cada una por su cuenta. Una sola pieza común, `core/vaiven.c`, con los ajustes arriba (valen para las cuatro). SAVE los guarda todos y sigue cargando lo de antes. El metrónomo es un golpe seco sin nota (`METRO_*` en `core/moine.c`). Volumen de salida más bajo y con más recorrido útil para cascos (`OUT_LEVEL`). Imagen `moine-1.9.7` (`FM-1_737`).
  - **v1.9.8, instalada:** el metrónomo calla con el patrón parado; las teclas se iluminan con las notas del patrón; un arco fino en cada reloj marca lo que se repite solo; GLO mantenido 5 s pregunta "reset everything?" y KNOB4 contesta (izquierda "yes", derecha "no"). El estado de partida está en un solo sitio (`default_sound` y `default_panel`, `core/moine.c`): las cuatro ruedas al 50 % y 16 pasos. Imagen `moine-1.9.8` (`FM-1_738`).
  - **v1.9.9, instalada:** el corte de un acorde por otro cuesta menos y suena igual (diferencia de -95 dB o menos): las notas que se apagan se calculan con una fórmula corta (`rings_tail`, `core/rings.c`). En el PC, el pico baja de 47 a 38 µs. SEL + HOME enseña también `LCD` (% de la pantalla) y `FPS`, y ya no tapa el icono de la batería. Imagen `moine-1.9.9` (`FM-1_739`).
  - **v1.10, instalada:** la pantalla cuesta en torno a un 40 % menos en el PC, con el mismo dibujo (69 millones de puntos comparados: ninguno cambia más de un matiz, salvo las uniones de líneas largas, que antes se pintaban dos veces). Líneas rectas en un solo tramo, relojes ya calculados y lo negro sin convertir (`core/raster.c`, `moine_band_lcd`). Imagen `moine-1.10` (`FM-1_730`: M-UPGRADE solo ve tres cifras y vuelven a empezar).
  - **v1.10.1 (va dentro de la v1.11):** en SEQ, un toque de REC vacía el paso del cursor, también lo grabado en JAM. Mantener REC sigue borrando solo lo de SEQ. Fuera los nombres de las notas de encima del reloj de KNOB4. Las teclas se iluminan solo con el patrón en marcha: Alberto no quiere que enseñen la casilla del cursor en parado. Imagen `moine-1.10.1` (`FM-1_731`).
  - **v1.11, instalada:** el LFO (`core/lfo.c`, DISENO.md 5.2) el volumen de salida, 3 dB más (`OUT_LEVEL`), y un theme nuevo, dorado `#E6AC27` (GLO: azul → rosa → dorado). Con el LFO rápido, el reparto de los parciales daba chasquidos; ahora va en rampa (`rings_resonator_glide`). SAVE pasa a la versión 5: una versión anterior de Moine no entiende lo que guarde esta y arrancaría vacía. Imagen `moine-1.11` (`FM-1_732`).
  - **v1.11.1 (va dentro de la v1.12):** retoques del LFO pedidos por Alberto: forma solo de seno a cuadrado (10 clics), SELECT = subdivisión, ALGORITHM = fase, las agujas se mueven como suena y con la punta en el color del theme, y la curva pequeña a la derecha. SAVE pasa a la versión 6 (carga también lo de la v1.11). Imagen `moine-1.11.1` (`FM-1_733`).
  - **v1.12, instalada:** SEQ pasa a llamarse CUR y desaparecen las dos capas del patrón: los dos modos suman (3 notas por paso) y borran lo mismo. REC mantenido en marcha arrastra el borrado en los dos; el toque de REC vacía la casilla del cursor solo en CUR. HOME lleva a la pantalla del sonido. La cantidad del LFO va de 5 en 5 (10 clics). Imagen `moine-1.12` (`FM-1_734`).
  - **v1.12.1 (va dentro de la v1.12.2):** el LFO se descolocaba del patrón al cambiar el largo (EDIT) en marcha, hasta el siguiente Play; arreglado (`lfo_step`). La aguja de una rueda con LFO iba tarde y recorría solo parte del arco (con la negra, el 41 %); ahora va sin suavizar. Imagen `moine-1.12.1` (`FM-1_735`).
  - **v1.12.2, instalada:** Espacio (KNOB4) ya no se mueve solo, por decisión de Alberto: tardaba 5,9 s y no seguía al patrón. Solo cambia si se gira, con su vaivén o con el LFO. El fundamental queda quieto en el centro; de media, izquierda y derecha pesan casi igual (0,6 dB), pero según el Golpe un sonido puede pesar más a un lado. Imagen `moine-1.12.2` (`FM-1_736`).
  - **v1.13, instalada:** la batería (`core/drums.c`, DISENO.md 4.11 y 5.4), en el modo nuevo DRM, y el botón FX con el primer efecto en KNOB4: baja el volumen de las notas agudas (`far_gain`, `core/voice.c`). SAVE pasa a la versión 7 (carga lo anterior; una versión antigua no entiende lo nuevo y arranca vacía). Es una prueba: para volver atrás, el hito 2. Imagen `moine-1.13` (`FM-1_737`).
  - **v1.14, instalada:** la batería da siempre vueltas de 16 pasos (`advance`, `core/moine.c`), con la melodía de 8, 16 o 32. Sus cuatro ruedas usan las mismas piezas que las del sonido: el vaivén (`core/vaiven.c`) y un segundo LFO (`core/lfo.c`), que se ajusta con el botón LFO desde DRM. El bombo, rehecho: antes la nota subía de 47 a 59 Hz con la rueda; ahora es la misma en toda ella y no se asienta en ninguna, la cola baja de 500 a 300 ms a la izquierda y de 130 a 100 a la derecha, con la mitad de ruido (`KICK`, `core/drums.c`). SAVE pasa a la versión 8 (carga lo anterior; de una batería de 32 pasos valen los 16 primeros). Imagen `moine-1.14` (`FM-1_738`).
- **Los dos LFO** (sonido y batería) se quedan como están: separados, iguales de fábrica y arrancando a la vez con Play (decidido por Alberto, 30/12/2026).
- **FX:** quedan libres KNOB1-3. No añadir ninguno sin hablarlo con Alberto; nada de efectos de siempre.
- **Medido por Alberto con la v1.10, misma prueba:** `CPU` 31, `MAX` 43, `LCD` 35, `FPS` 21. Quedan cerca de 34 puntos. Los 21 FPS no son falta de potencia: fm1-base llama a la app cada 16 ms y el dibujo pide 40, así que sale cada 48 (3 x 16), siempre igual.
- **Medido por Alberto con la v1.9.9, misma prueba:** `CPU` 31, `MAX` 40, `LCD` 45, `FPS` 21, estable mucho rato. Lo que más gasta es la pantalla. Está contento con cómo fluye y se ve: no reducir la calidad.
- **Medido por Alberto en su FM-1 (v1.9.8, 27/12/2026):** uso normal, entre 18 y 26 %; acordes de 3 a 200 BPM, máximo 51 %; la animación, bastante fluida. Es la prueba de referencia. Siguen siendo 3 voces: el margen que se gane, para otra cosa, por decidir.
- **Hasta la v1.8:** sonido completo, pantalla única, JAM/SEQ, SAVE, grabar en JAM, cristal sin chirrido, Espacio con Calor y caída de tono.
- **Pruebas:** motor 760 comprobaciones, 0 fallos; `app/` y web, bien. La web, probada por primera vez en un Chrome de verdad.
- **Prueba nueva, `tests/tortura.sh`:** todo al azar y datos guardados corruptos, sin fallos.
- **Instalación ensayada en un chip simulado,** con cada imagen, sobre los V15 y V16 de fábrica: bien, sin tocar el arranque ni escribir fuera de sitio.
- **Imagen instalable:** `build/imagen/moine-1.14.fwsc` (identidad `FM-1_738011400`), con `tools/imagen.sh`, y `moine-1.14-mupgrade.fwsc`, la misma con el nombre corto (`FM-1_738`) que pide el programa oficial M-UPGRADE. No se suben a GitHub: en el otro ordenador, volver a crearla.
- **Autor `mxnk.mxnk`, licencia MIT** (`LICENSE`), créditos en `CREDITOS.md`, y la v1.9 apuntada en `DISENO.md`.

- **Versiones e hitos:** la lista está en `docs/VERSIONES.md`; los archivos, en `versiones/` (solo en este ordenador). Hito 1 = v1.9.6; hito 2 = v1.12.2.

## 2. A medias o falla

- **Cifras del firmware (v1.14):** flash 155,5 KB (27,4 %), RAM 228,8 KB (50,2 %), audio 56 % de h1 con la batería callada. **Con la batería sonando, el audio gasta en el PC un 23 % más que el sinte solo** (33 % si suenan los cuatro en todos los pasos): pasa del 10 % de la norma. Alberto lo acepta (29/12/2026) **si el FM-1 lo aguanta**: falta que lo mida con SEL + HOME. Hasta entonces, `perf/budget.json` sigue con las cifras de la v1.11. En el FM-1, sin medir; por lo medido en la v1.10, se espera un `MAX` de 53-57.
- **h1 mide con mucho ruido en este PC:** comparar siempre el antes y el después en la misma tanda.
- **Las letras de la pantalla** son Consolas (de Microsoft) convertidas a puntos: mirarlo antes de repartir Moine a mucha gente, o cambiar a una letra libre.

## 3. Dudas de diseño para Alberto

- Lo marcado con (Claude) en las secciones 4.11, 5.2, 5.3, 5.4 y 6 de `DISENO.md`: lo eligió Claude sin preguntar.
- Si el azul se ve bien sobre negro (es más oscuro que el rosa) o se aclaran líneas y relojes.
- El final del recorrido de Espacio (KNOB4), donde estaban las cuerdas simpáticas (DISENO.md 9).
- El recorrido de KNOB1-4: 50 clics de 0 a 100, o paso más grande, o aceleración.

## 4. Siguiente paso recomendado

1. Alberto prueba la v1.14: el bombo nuevo de punta a punta, grabar movimientos en las ruedas de la batería, su LFO, y la batería con melodías de 8 y 32. La caja, los platos y la percusión ya le gustan (30/12/2026). Falta saber su volumen frente al sinte, las luces tenues de las blancas y KNOB4 en FX. También, si después de tocar un rato todo sigue a tiempo, cómo suena Espacio quieto (con cascos), el LFO (y si le basta ir de 5 en 5), CUR y JAM borrando lo mismo, el theme dorado y el volumen nuevo, con cascos.
2. Medir con SEL + HOME la batería entera sonando con acordes de 3, y después el caso más duro: LFO en las cuatro ruedas a semicorcheas, acordes de 3 a 200 BPM. En la v1.10, sin LFO: CPU 31, MAX 43, LCD 35, FPS 21.
3. Decidir qué efectos van en KNOB1-3 de FX.
