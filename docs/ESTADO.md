# Estado de Moine

**Fecha:** 27 de diciembre de 2026 · Probado solo en el ordenador y en el simulador web. No se ha flasheado nada en el FM-1. (El estado más detallado de días anteriores está en el historial de git de este archivo.)

## 1. Hecho y funciona (en el simulador)

- **Hoy (27/12/2026), v1.9**, pedida por Alberto. Se escucha y se ve en https://emrstuff.github.io/fm1-moine/:
  - **Pantalla de entrada:** el logotipo en blanco (en vector, 333 bytes) sobre su azul `#0D97C6`, `moine_v1.9` y `by mxnk.mxnk`. Barra de carga de adorno: tres empujones en 2,5 s. Al llenarse se cambia por `press any button`. Se queda hasta que se toca algo; ese primer toque solo la quita (ni suena ni escribe).
  - **Themes:** azul (el de partida) y rosa `#FF8CE2`. GLO pasa de uno a otro (sitio provisional). Se guarda solo, aparte de SAVE. Los colores, en `core/theme.h`; la versión, en `core/version.h`.
  - **Cursor de JAM:** al entrar en JAM siempre sigue el tiempo. SEL lo fija, pero solo hasta salir de JAM.
  - **Grid de 8 pasos:** 8 casillas juntas y centradas; la cola se apaga al pasar de 16 a 8.
  - **Vaivén de KNOB3 (Mano):** ir y volver con el patrón en marcha se repite solo en cada vuelta; dejar la rueda en un sitio es una decisión y manda. Parado no se borra. SAVE lo guarda.
- **Hasta la v1.8:** sonido completo, pantalla única, JAM/SEQ, SAVE, grabar en JAM, cristal sin chirrido, Espacio con Calor y caída de tono.
- **Pruebas:** motor 361 comprobaciones, 0 fallos; `app/` y web, bien. La web, probada por primera vez en un Chrome de verdad.
- **Prueba nueva, `tests/tortura.sh`:** todo al azar y datos guardados corruptos, sin fallos.
- **Instalación ensayada en un chip simulado,** con la imagen definitiva de la v1.9 sobre los V15 y V16 de fábrica: bien, sin tocar el arranque ni escribir fuera de sitio.
- **Imagen instalable creada:** `build/imagen/moine-1.9.fwsc` (identidad `FM-1_73010900`), con `tools/imagen.sh`, y `moine-1.9-mupgrade.fwsc`, la misma con el nombre corto (`FM-1_730`) que pide el programa oficial M-UPGRADE. No se suben a GitHub: en el otro ordenador, volver a crearla. **No está instalada.**
- **Autor `mxnk.mxnk`, licencia MIT** (`LICENSE`), créditos en `CREDITOS.md`, y la v1.9 apuntada en `DISENO.md`.

## 2. A medias o falla

- **Cifras del firmware:** flash 137,0 KB (24,1 %), RAM 212,1 KB (46,5 %), audio 59 % de h1. Sin avisos.
- **La pantalla gasta mucho procesador.** No se sabe si llega a 25 fps en el FM-1 hasta medirlo allí.
- **h1 mide con mucho ruido en este PC:** comparar siempre el antes y el después en la misma tanda.
- **Las letras de la pantalla** son Consolas (de Microsoft) convertidas a puntos: mirarlo antes de repartir Moine a mucha gente, o cambiar a una letra libre.

## 3. Dudas de diseño para Alberto

- Si el azul se ve bien sobre negro (es más oscuro que el rosa) o se aclaran líneas y relojes.
- El final del recorrido de Espacio (KNOB4), donde estaban las cuerdas simpáticas (DISENO.md 9).
- El recorrido de KNOB1-4: 50 clics de 0 a 100, o paso más grande, o aceleración.

## 4. Siguiente paso recomendado

1. Copia de seguridad de voces, proyectos y samples. Según el registro de M-UPGRADE, el 22/12/2026 el FM-1 pasó de un `FM-1_909` a V15 sin problemas.
   Con el FM-1 desconectado, ver si M-UPGRADE acepta `moine-1.9-mupgrade.fwsc` (`docs/INSTALAR.md`, opción A).
2. Con un «sí» de Alberto en ese momento: instalar siguiendo `docs/INSTALAR.md` y medir la pantalla y el audio (SEL + HOME). Tiene una Raspberry Pi Pico con la que ya ha restaurado firmwares, por si todo falla.
