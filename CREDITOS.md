# Créditos

Moine es de **mxnk.mxnk**, con licencia MIT ([LICENSE](LICENSE)). Se apoya en el trabajo de otras personas:

## El sonido: Mutable Instruments

Los resonadores (cuerda, madera, metal y cristal), el golpe y el ruido vienen de **Rings**, **Plaits** y **stmlib**, de
**Emilie Gillet** ([pichenettes/eurorack](https://github.com/pichenettes/eurorack)), pasados a C para el FM-1. Moine no es un
producto de Mutable Instruments ni está avalado por Mutable Instruments. Están en `core/rings*`, `core/plaits*` y partes de
`core/voice.c` y `core/moine.c`. Su licencia:

```
MIT License

Copyright (c) 2012-2016 Emilie Gillet

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## La base del aparato

- **[fm1-base](https://github.com/charlesvestal/fm1-base)**, de Charles Vestal y colaboradores: pantalla, teclas, audio, USB,
  guardado e instalador. Licencia MPL-2.0. Se usa sin cambios; su código es la carpeta `base/`, en la versión exacta que
  apunta este repositorio. Sus propios créditos: `base/CREDITS.md` y `base/LICENSING.md`.
- **[felucca-bsp](https://github.com/hugelton/felucca-bsp)**, de Leo Kuroshita (Hügelton Instruments): el control del chip y el
  cargador de actualizaciones. Licencia MPL-2.0, también sin cambios (`base/bsp/`, `base/bsp/NOTICE`).
- Letras de las pantallas de la base: Barlow (The Barlow Project Authors) y Terminus (Dimitar Toshkov Zhekov), SIL OFL 1.1.

## Modelo e inspiración

- **[h1](https://github.com/jakehandy/h1)**, de Jake Handy (MIT): modelo de organización y referencia de velocidad. No se copia su código.

El FM-1 es de M-VAVE. Moine es un firmware independiente, sin relación con M-VAVE.
