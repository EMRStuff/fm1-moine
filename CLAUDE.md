# Moine: firmware propio para el M-VAVE FM-1

Nombre provisional: **Moine** (el usuario puede cambiarlo). Proyecto en esta carpeta (repositorio git, rama `main`).

## Reglas (obligatorias)

1. **Nunca flashear el FM-1 sin preguntar antes.** "Flashear" = escribir firmware en el aparato
   (`fm1_install.py`, instalador web, botón "开始更新"/start update del workbench, "强制烧录"/forced flash,
   modo de actualización con REC). Antes de hacerlo: explicar qué se va a escribir y el riesgo, y esperar
   un "sí" explícito. Cada flasheo necesita su propio permiso. Compilar, simular y probar en el ordenador
   no necesita permiso.
2. **Explicar sin jerga y en pasos pequeños**, en español. Si hace falta un término técnico, explicarlo
   la primera vez. Un paso cada vez, diciendo para qué sirve.
3. Antes de cualquier flasheo: recordar hacer copia de seguridad de voces (.syx), proyectos y samples,
   y no desconectar el USB ni la corriente mientras se escribe.
4. **Presupuesto de rendimiento** (ver la sección "Presupuesto" abajo):
   - Después de cada compilación del firmware (`./build.sh`), mostrar al usuario cuánta RAM y cuánto
     flash usa, y el tiempo de audio comparado con h1 (lo imprime `tools/budget.py`).
   - Si un cambio empeora **flash, RAM o tiempo de audio más de un 10 %** respecto a lo aceptado
     (`perf/budget.json`; `tools/budget.py` sale con código 3 y escribe "AVISO"), **parar y avisar al
     usuario antes de seguir**. No ejecutar `tools/budget.py --accept` sin su visto bueno.
   - No inventar cifras del hardware: las de abajo salen de los scripts de enlazado; si falta una, decirlo.
   - El motor (`core/`) solo usa `float`, nunca `double`: el FM-1 no tiene `double` en hardware y fm1-base
     se niega a enlazar si aparece (`soft-double routines linked`).
5. **El diseño lo decide el usuario en `docs/DISENO.md`.** Las funciones del sintetizador, su sonido, su
   interfaz y su aspecto solo se deciden en `docs/DISENO.md`, y ese archivo lo edita el usuario (Claude no
   lo escribe ni lo cambia). No añadir ni cambiar nada de eso por cuenta propia. Si para avanzar hace falta
   una decisión de diseño que no está en `DISENO.md`, parar y preguntar al usuario con opciones sencillas.
   En lo técnico (estructura, compilación, empaquetado, optimización) decide Claude, sin pedir justificación
   al usuario.
6. **Al final de cada sesión de trabajo**, actualizar `docs/ESTADO.md` (fecha arriba; hecho, a medias,
   dudas de diseño, siguiente paso; español sencillo, menos de una página) y hacer commit y push
   (ver "Trabajo en dos ordenadores").

## Trabajo en dos ordenadores

Alberto trabaja en este proyecto desde dos ordenadores. Normas:

1. **Al empezar cada sesión, antes de tocar nada:** comprobar si hay cambios locales sin guardar
   (`git status`), hacer `git pull` y leer `docs/ESTADO.md`. Decirle en una frase si estamos al día.
2. **Cuando Alberto diga «cierro»:** actualizar `docs/ESTADO.md` con lo hecho y lo que falta, hacer commit y
   push, y confirmarle que está todo subido.
3. **Nunca** usar force push (`git push --force`) ni descartar cambios (`git reset --hard`, `git checkout --`,
   `git stash drop`, `git clean`...) sin su permiso.
4. **Si hay un conflicto o algo no cuadra**, parar y explicárselo sin jerga antes de hacer nada.

## El aparato

- M-VAVE FM-1: sintetizador FM pequeño. Chip JieLi AC7911B (familia AC791N), dos núcleos pi32v2.
- Memoria flash: dos modelos según la unidad: Puya P25Q80 (JEDEC `0x856014`) o UC25HQ80 (`0xB36014`).
  El firmware tiene que reconocer los dos (felucca-bsp ya lo hace).
- El cargador de arranque (bootloader) está en la ROM del chip: no se puede borrar. Eso hace que casi
  siempre se pueda recuperar el aparato.
- Firmware oficial de fábrica: V15 (también existe V16). Imagen de recuperación: `FM-1_015.fwsc`
  (en `sdk/firmware/` de fm1_open) y en https://www.m-vave.com/download.
- Formato de paquete de firmware: `.fwsc`.

## Presupuesto (cifras reales, con su fuente)

| Recurso | Total | Fuente |
|---|---|---|
| Flash del chip | 1 MiB | `base/bsp/docs/FLASH.md` (`FM1_FLASH_SIZE`); h1 `docs/RESEARCH.md` |
| Hueco para la app (flash) | 581 564 B (0x8DFBC, ~568 KB) | `base/device/app_packed.ld` (`_app_xip_end`), `app_slot` de build.py |
| RAM para la app (`ram_layout = "packed"`) | 475 136 B (0x74000, 464 KB): código en RAM + .data/.bss + pool, un solo presupuesto; build.py exige dejar 8 KB libres | `base/device/app_packed.ld` (región `SRAM`) |
| Además: NOINIT / caché como RAM | 0x3D50 B / 0x7000 B (opcional) | mismo archivo |
| CPU | pi32v2 a 360 MHz (el del cargador de arranque); el SDK llega a 320 MHz | `base/bsp/docs/CPU.md`, `EXPERIMENTAL.md` |
| Bloque de audio | 256 frames a 44,1 kHz = 5,8 ms | `app/app.h` `APP_BLOCK` |
| Pantalla | 240x240; una pantalla entera tarda ~21 ms en enviarse | h1 `docs/RESEARCH.md` |

No hay cifra del tiempo de CPU del FM-1 medido en el PC: el PC es mucho más rápido. Por eso el tiempo de
audio se mide **contra h1** (que funciona en el aparato con 8 voces) en la misma máquina, y la cifra real
del FM-1 se ve en el **modo de depuración** del aparato.

Herramientas:
- `./build.sh` → compila el firmware, mide la velocidad (`tools/bench.sh`) y muestra el presupuesto (`tools/budget.py`).
- `tools/bench.sh` → Moine contra los 16 instrumentos de h1, 8 voces, bloques de 256 (h1 fijado en el commit
  `144e131c`). Escribe `build/bench.txt`.
- `perf/budget.json` → las últimas cifras aceptadas por el usuario.
- `tools/ci.sh` → después de cada push: espera a la comprobación automática de GitHub y dice si pasa (y, si
  falla, las últimas líneas del error). Usa `gh`, que está en `C:\Program Files\GitHub CLI\gh.exe` (fuera del
  PATH de Git Bash) con la sesión de EMRStuff; si no está, el permiso que git ya guarda en Windows.
- **Modo de depuración en el aparato:** mantener **SEL** + pulsar **HOME**. Arriba se ve `CPU` (media) y `MAX`
  (peor bloque) del audio, en % del tiempo del bloque, medido por `app/app.c` con `plat_ticks24`. `MAX` en
  naranja a partir del 70 %.

Cifras aceptadas (2026-12-28, v1.11): flash 149 504 B (25,7 %), RAM 230 088 B (49,3 %),
audio = 60,9 % de la media de h1 (la fuente es `perf/budget.json`). Ojo: h1 mide con mucho ruido en este PC
(41-50 µs); para ver si un cambio gasta más, comparar el programa de antes y el de ahora en la misma tanda.

## Organización del proyecto (como h1)

- `core/` → **el motor**: panel, MASTER y audio (`moine.c`), pantalla (`ui.c`). C99 portable,
  solo `float`, sin libc, sin malloc. No sabe nada del hardware. Su cara pública: `core/moine.h`.
- `app/` → el "pegamento" con el FM-1 sobre fm1-base (`app.c`, `app.h`, `fm1.toml`, `tests/basic.txt`).
- `port/host/` → el motor en el PC desde un guion (WAV + imágenes): `tests/core.txt`.
- `port/web/` → simulador en el navegador: `web.c` (puente), `worklet.js` (el motor corre en un AudioWorklet,
  el audio marca el tiempo), `index.html` (pantalla, MASTER, 7 ruedas de arrastrar, 14 botones, teclado táctil
  multidedo, botón "Arrancar audio"). `tools/build_web.sh` → `build/web/index.html`, una sola página con el
  `.wasm` dentro (Emscripten `-sSTANDALONE_WASM`, sin imports). Prueba sin navegador: `tests/web_test.mjs` (Node).
- `.github/workflows/pages.yml` → en cada push a `main`: pruebas, web, prueba de la web y publicación en
  GitHub Pages. En GitHub hay que activar una vez Settings > Pages > Source: "GitHub Actions".
- `base/` → submódulo git de fm1-base (no se toca). `refs/` → copias de consulta (fuera de git).
- `tests/run_tests.sh` → todas las pruebas sin aparato (motor + `app/` en el simulador de fm1-base).

## Recuperación (si algo sale mal)

- h1 indica: mantener **REC** pulsado al encender = modo de actualización del chip. Tras dos arranques
  fallidos el aparato entra en **SAFE MODE**.
- fm1-base: el "modo MIDI" de m-bootloader (menú de recuperación, o solo si el firmware no arranca)
  instala un paquete sin usar el cargador del paquete.
- Volver a V15/V16: workbench oficial ("刷回原厂 V15") o el instalador web de Felucca.
  Ojo: volver a V15 sobrescribe los 4 bancos de voces y puede borrar datos guardados.
- Aviso oficial: el flasheo forzado puede borrar datos, dejar el aparato sin arrancar y necesitar una
  herramienta especial para recuperarlo.

## Fuentes de referencia

| Repo | Qué es | Licencia |
|---|---|---|
| [m-vave/fm1_open](https://github.com/m-vave/fm1_open) | Kit oficial "FM1 Open V14": app en C + SDK binario (`sdk/lib/libfm1_engine.a`). Solo Windows. | GPLv3 + excepción de enlace del SDK |
| [charlesvestal/fm1-base](https://github.com/charlesvestal/fm1-base) | Base y plantilla para firmwares propios: pantalla, teclas, LEDs, audio, MIDI, guardado, simulador en PC y emulador web. Usa felucca-bsp por debajo. En beta. | MPL-2.0 |
| [hugelton/felucca-bsp](https://github.com/hugelton/felucca-bsp) | Capa de bajo nivel del hardware (submódulo de fm1-base). | MPL-2.0 |
| [hugelton/Felucca](https://github.com/hugelton/Felucca) | Firmware sinte multimotor completo (ahora "legacy", sucesor: Fune). | GPL-3.0-only |
| [jakehandy/h1](https://github.com/jakehandy/h1) | Firmware "handy-1" sobre fm1-base. **Modelo de estructura** y referencia de rendimiento. | MIT |

fm1-base en breve: `tools/build.py APP` → `.fwsc`; `--host` simulador en PC; `--web` emulador; `fm1.toml`
configura; `include/plat.h` es la interfaz con el hardware. `tools/fm1_install.py` y `tools/fm1_remote.py`
**tocan el aparato: preguntar siempre antes.**

## Entorno

- Windows 10 Pro con WSL 2 → Ubuntu 24.04. Todo se compila **dentro de Ubuntu**
  (`wsl.exe -d Ubuntu -- bash -c '...'`). Desde PowerShell las comillas se lían: usar la herramienta Bash.
- En Ubuntu: `build-essential` (gcc 13.3), `python3-pil` (Pillow 10.2), Emscripten 7.0.5 en `~/emsdk`
  (`. ~/emsdk/emsdk_env.sh`).
- Toolchain de JieLi y 3 archivos del SDK AC79 en `base/.toolchain/` (de `base/tools/setup_toolchain.sh`,
  verificados por SHA-256; el paso de Python falló por falta de `uv`, que no hace falta).
- git en Ubuntu sin nombre ni email configurados todavía: preguntar al usuario antes del primer commit.

## Pendiente

- **El sinte: seguir `docs/DISENO.md` (ahora v1.13, regla 5).** Alberto es el dueño del proyecto (el usuario): lo
  que diga vale como aprobado. El estado al día está en `docs/ESTADO.md`; la historia, en git.
  Hecho hasta la v1.8 (2026-12-23): sonido (cuerda/madera/metal/cristal en Materia, Golpe, Mano con
  apagado/libre/redoble y caída de tono, Espacio = estéreo + Calor), filtro automático del cristal, pantalla
  única con animación y grid pequeño, JAM/SEQ, SAVE, grabar en JAM. Las chispas (Particle noise) y las cuerdas
  simpáticas se quitaron en la v1.8; no hay reverb. Constantes para ajustar de oído arriba en `core/voice.c`.
  Pendiente de Alberto: qué poner al final del recorrido de Espacio, y el recorrido de KNOB1-4 (ahora 2 % por clic).
  El 2026-12-23, a petición de Alberto, Claude escribió la v1.8 en `DISENO.md` (excepción a la regla 5).
- Código de Mutable Instruments en `refs/eurorack` (+ `stmlib`), solo consulta. MIT salvo `plaits/test` y
  `rings/test` (GPL-3: no copiar). Créditos: aviso MIT en cada archivo copiado (hecho) + `CREDITOS.md`,
  que hay que enlazar al repartir el firmware.
- De Plaits solo se usa el ruido filtrado (`engine/noise_engine`); las partículas se quitaron en la v1.8
  (su código sigue en `core/plaits.*`, sin usar).
- v1.9 (2026-12-27, pedida por Alberto; Claude la apuntó en `DISENO.md` con su permiso): pantalla de entrada (`moine_splash`, `core/logo.h` de
  `tools/logo_vector.py`), themes (`core/theme.h`, GLO, objeto OBJ_THEME aparte de SAVE), versión en
  `core/version.h`, el cursor de JAM siempre en marcha al entrar.
- **Versiones e hitos** (pedido por Alberto, 2026-12-27): cada imagen que se instala lleva un número nuevo, se guarda con
  `tools/archivar.sh X.Y.Z` en `versiones/` (fuera de git; nunca se reemplaza ni se borra) y se apunta en `docs/VERSIONES.md` con
  una línea sencilla. Los hitos los decide Alberto; llevan ⭐ y una etiqueta de git (`hito-1` = v1.9.6, `hito-2` = v1.12.2).
- v1.13 (2026-12-29), instalada en el FM-1 de Alberto. Para instalar otra (cada vez con su «sí»): subir `core/version.h` y la
  tercera cifra de `id_prefix` en `app/fm1.toml`, `tools/imagen.sh`, y con M-UPGRADE cerrado
  `build/instalador/env/Scripts/python.exe base/tools/fm1_install.py build/imagen/moine-X.fwsc --yes` (`--info` solo lee la versión).
  En el FM-1, `lcd_blit` vuelve antes de acabar de enviar: no tocar esa memoria (prueba `tests/pantalla_dma.c`; el simulador no lo ve).
- En el ordenador de Windows de Alberto: se compila en `~/fm1-moine-build` (copia en Ubuntu, con fm1-base y
  `base/.toolchain` copiados). Ahí no hay `gcc` (sudo pide contraseña) ni hace falta: el compilador es `~/bin/cc` (zig) y
  Pillow está en `base/.venv`: `PATH=$HOME/bin:$HOME/fm1-moine-build/base/.venv/bin:$PATH`. Emscripten, en `~/emsdk`. La
  página web no arranca abierta como archivo: servirla (`python -m http.server --directory build/web`). Para subir a GitHub, desde Git Bash:
  `git -c credential.helper= -c credential.helper='!"/c/Program Files/GitHub CLI/gh.exe" auth git-credential' push origin main`
  (sin eso, git se queda esperando credenciales; esa Ubuntu no las tiene).
- GitHub: repositorio público https://github.com/EMRStuff/fm1-moine (git firma como EMRStuff con el email
  noreply de GitHub; `gh` en Windows hace de credencial, en `C:\Program Files\GitHub CLI\gh.exe`). Pages ya activado (Source: GitHub Actions):
  https://emrstuff.github.io/fm1-moine/ (funciona desde el 2026-12-20; push desde WSL con
  `git push`, `gh` tiene el permiso `workflow`). Vista previa privada antigua en Claude:
  https://claude.ai/artifact/BxDpn9BykhFEvZgfm3M7WP (slug `58b13266-67b5-4868-a4f5-90f081a85f40`).
- La web no se ha probado aún en un navegador real (solo en Node).
- `app/fm1.toml`: `id_prefix = "FM-1_73"` es provisional. Autor `mxnk.mxnk`, licencia MIT (`LICENSE`, `CREDITOS.md`).
- Imagen instalable: `tools/imagen.sh` (compila con `--release` la versión de `core/version.h` y ensaya la instalación en
  un chip simulado con los V15 y V16) -> `build/imagen/`. No toca el aparato.
- `app/words.tsv`: la dirección `# url:` es provisional.
