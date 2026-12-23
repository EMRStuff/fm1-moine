# Estado de Moine

**Fecha:** 23 de diciembre de 2026 · Probado solo en el ordenador y en el simulador web. No se ha flasheado nada en el FM-1. (El estado más detallado de días anteriores está en el historial de git de este archivo.)

## 1. Hecho y funciona (en el simulador)

- **Hoy (23/12/2026), DISENO.md v1.8**, por escuchar en la web (https://emrstuff.github.io/fm1-moine/):
  - **Cristal sin chirrido.** Medido: el sonido se iba a los agudos de golpe entre Materia 70 y 75 %. Ahora, del metal (62,5 %) al cristal, una curva cierra sola un filtro suave sin resonancia (sigue a la nota, de 3 a 9 kHz; el golpe seco lo abre en el ataque), quita algo de brillo y devuelve +3 dB. Hasta el 60 %, idéntico a antes.
  - **KNOB4 = Espacio** (antes Brasa; al encender, 50 %). Izquierda: mono, delante y con todo el **Calor** (saturación suave tipo válvula: lo flojo igual, los picos redondeados). Derecha: estéreo abierto que se mueve, sin Calor. Todo con curvas. Fuera las chispas y las cuerdas simpáticas (−8 KB de RAM).
  - **KNOB3 Mano + caída de tono.** La nota empieza más aguda y baja a su sitio: hasta 2 semitonos con golpe seco, casi nada con golpe suave; mucho en cuerda y metal, poco en madera, casi nada en cristal. Medido en la cuerda: libre cae en ~0,6 s, apagado en ~0,2 s, en redoble se queda ~0,3 semitonos arriba.
  - Herramienta nueva: `tools/caida.py` (el tono a lo largo de una nota). En el bench, `-DBENCH_CRISTAL`.
- **Hasta la v1.7 (22/12/2026):** todo DISENO.md en el programa:
  - el sonido (cuerda, madera, metal y cristal; Golpe; Mano con apagado, libre y redoble; estéreo; notas vivas; cortes sin clic);
  - la pantalla única con la animación, el grid pequeño, JAM/SEQ y las notas;
  - SAVE, y grabar en JAM con la cinta.
- **Pruebas:** `tests/core.txt` 302 comprobaciones, 0 fallos; `app/tests/basic.txt` y la web en Node, bien.

## 2. A medias o falla

- **Cifras del firmware ahora:** flash 129,3 KB (22,8 %), RAM 212,0 KB (46,5 %), audio 70 % de h1 (+5,9 % sobre lo aceptado hoy: sin aviso).
  - Aceptadas por Alberto hoy: flash 133 872 B, RAM 226 308 B, audio 65,6 %.
  - La v1.8 sube el audio un 5,5 % (comparando antes y después en la misma tanda).
- **h1 mide con mucho ruido en este PC** (de 40 a 50 µs según el día): para saber si algo gasta más, comparar el programa de antes y el de ahora en la misma tanda.
- **Este ordenador:** se compila en `~/fm1-moine-build` (copia en Ubuntu, con fm1-base y el compilador de JieLi copiados). Subir a GitHub desde Ubuntu: desde Windows, git se queda esperando las credenciales.
- **La pantalla gasta mucho procesador** (~0,3-0,5 ms por fotograma en el PC). No se sabe si llega a 25 fps en el FM-1 hasta medirlo allí.
- **Instalación preparada, NO hecha:** ver `docs/INSTALAR.md` (instalador y firmwares V15/V16 en `build/instalador/`).
- **Falta el archivo de créditos** de Mutable Instruments.
- La web no se ha probado en un navegador de verdad desde aquí. Nada se ha probado en el FM-1.

## 3. Dudas de diseño para Alberto

- **El final del recorrido de Espacio (KNOB4):** qué poner donde estaban las cuerdas simpáticas (DISENO.md 9).
- **El recorrido de KNOB1-4:** ahora 50 clics de 0 a 100 (2 % por clic). Opciones: paso más grande (4-5 %) o aceleración (despacio = fino, rápido = saltos). Falta saber cuántos clics tiene una vuelta en el FM-1.

## 4. Siguiente paso recomendado

1. Escuchar en la web el cristal, Espacio/Calor y la caída de tono, y ajustar de oído los valores de arriba de `core/voice.c`: `GLASS_*`, `CALOR_DRIVE`, `CALOR_BIAS`, `DROP_ST`, `DROP_SLOW`, `DROP_MADERA/METAL/CRISTAL/BLANDA/FINA`.
2. Decidir las dos dudas de la sección 3.
3. Después, con el visto bueno de Alberto: instalar siguiendo `docs/INSTALAR.md` y medir la pantalla en el FM-1 (modo de depuración).
