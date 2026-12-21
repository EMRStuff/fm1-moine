# Estado de Moine

**Fecha:** 21 de diciembre de 2026 · Probado solo en el ordenador y en el simulador web. No se ha flasheado nada en el FM-1.

## 1. Hecho y funciona (en el simulador)

- **Pantalla de Instrumento (ORDEN 1):** la figura y la cámara de la referencia `docs/referencia/pantalla-v16.html`, portadas línea a línea (`core/scene.c`).
  - Materia: cuerda → placa → volumen → metal → cristal, con los saltos animados del 25 % y del 50 %.
  - Debajo, los cuatro relojes de las ruedas. Arriba, el tempo y el swing.
  - Las líneas son gruesas, con bordes suavizados y puntas redondas (`core/raster.c`).
  - Todavía sin notas: la figura no vibra al tocar.
  - Comparada con la referencia (`node tools/screen_ref.mjs compare`): más del 99 % de los píxeles coinciden; solo cambia el suavizado de algunos bordes.
- **Grid:** como antes. Patrón de 8, 16 o 32 pasos, REC, PLAY, tempo, swing, cursor y largo.
- **Sonido:** 3 voces de "objeto golpeado" (madera, metal, cristal), con las ruedas Materia, Golpe, Aliento e Inquietud.
  - Aún sin los cambios de DISENO.md v1.4 (cuerda, Mano, Brasa, estéreo).
- **Medidas del sonido v1.4** (`tools/bench_pieces.sh`): todo junto, en el peor caso, ~79 % de lo que gasta h1 y 46 % de RAM. La reverb se quitó.
- **Web:** se publica sola en https://emrstuff.github.io/fm1-moine/ con cada push.

## 2. A medias o falla

- **La pantalla de Instrumento gasta mucho procesador** (`tools/bench_screen.sh`).
  - Con la figura en 3D, un fotograma tarda ~0,6 ms en este PC. A 25 por segundo, es ~1,3-1,6 veces lo que gasta el audio de h1.
  - Casi todo se va en las 384 líneas cortas de las aristas.
  - Hay margen para optimizar: Alberto acepta ~95 % de parecido.
- **RAM de la pantalla nueva:** casi nada de más. Usa la memoria de la imagen del Grid (57,6 KB), que en Instrumento no hace falta.
- **El firmware no se ha compilado en este ordenador:** falta la toolchain de JieLi (`base/.toolchain`). Las cifras de RAM y flash del aparato salen del otro ordenador o cuando se instale aquí.
- **Las cifras de tempo y swing** son una copia de cómo las dibuja Chrome en Windows (letra Consolas, negrita, 15 px), sacada con `node tools/screen_ref.mjs font`.
- **Probado solo en el ordenador:** la web no se ha probado en un navegador de verdad, y nada se ha probado en el FM-1.
- **Créditos:** falta el archivo de créditos de Mutable Instruments.

## 3. Dudas de diseño para Alberto

1. **Mensajes de las ruedas en Instrumento:** DISENO.md 5 dice que al girar una rueda la pantalla enseña su nombre y valor un momento. La referencia no lo hace, así que ahora no se ve. ¿Lo añadimos encima de la figura?
2. **Modo de depuración (SEL + HOME) en Instrumento:** la línea de CPU sale pequeña, arriba a la derecha, encima de la figura. ¿Te vale ahí?
3. **Teclado MIDI y REC:** ahora el teclado MIDI también graba en el Grid. ¿Lo dejamos así?
4. **Guardar:** ¿qué se guarda al apagar, y con qué botón?

## 4. Siguiente paso recomendado

Optimizar las líneas de la pantalla (con el margen del 95 %) y seguir con la ORDEN 2 (las notas).
