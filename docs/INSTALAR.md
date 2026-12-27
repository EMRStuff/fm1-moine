# Instalar Moine en el FM-1 (primera vez)

Guía para Alberto. Se instala desde **Windows**, con el cable USB. Claude no instala nada sin un "sí" tuyo en ese momento.

## Por qué es difícil que se rompa (que se "brickee")

- **El arranque del chip está en su ROM:** es una memoria que no se puede borrar. Ningún firmware la toca.
- **Si Moine no arranca dos veces seguidas,** el FM-1 entra solo en **SAFE MODE**: sin sonido, pero con USB. Desde ahí se puede instalar otra vez o volver al firmware de fábrica.
- **El instalador comprueba muchas cosas antes de borrar nada:** que es un FM-1, que el paquete es para él y que no hay otra instalación a medias. Después de escribir, comprueba que el aparato arranca con el firmware nuevo.
- **Si la instalación se corta,** al volver a lanzarla termina lo que faltaba.

El peligro real está en **desenchufar el cable o apagar el FM-1 mientras escribe**. No lo hagas.

## Antes de empezar (una vez)

1. **Copia de seguridad** de tus voces (.syx), proyectos y samples, con el programa de M-VAVE que uses. Instalar Moine puede borrarlos, y volver al firmware de fábrica también (V15 sobrescribe los 4 bancos de voces).
2. **Mira qué firmware tiene el FM-1:** sale al encenderlo, o en el programa de M-VAVE.
   - V15 o V16: bien.
   - **"FM1 Open"** (el del kit de desarrollo de M-VAVE): primero hay que volver a V16. El instalador lo avisa y no escribe nada.
3. **Usa un cable USB de datos** (no uno solo de carga) y un puerto del ordenador, no un hub.
4. **Cierra los programas que usen el MIDI del FM-1:** el editor de M-VAVE, un DAW o el navegador con la web de Moine.

## Lo que hay preparado en este ordenador

Está en `build/`, que no se sube a GitHub. En el otro ordenador hay que prepararlo otra vez; ver el final.

| Archivo | Qué es |
|---|---|
| `build/imagen/moine-1.10.1.fwsc` | Moine v1.10.1 (identidad `FM-1_731011001`). La crea y la ensaya `tools/imagen.sh`; su huella está al lado, en `moine-1.10.1.sha256` |
| `build/imagen/moine-1.10.1-mupgrade.fwsc` | Lo mismo, para el programa oficial **M-UPGRADE**. Solo cambia el nombre que lee el programa (`FM-1_731`); lo que llega al aparato es idéntico |
| `build/instalador/FM-1-V16.fwsc` | El firmware de fábrica V16 de M-VAVE (comprobado: SHA-256 `d017fb65…`) |
| `build/instalador/FM-1-V15.fwsc` | El de fábrica V15 (comprobado: SHA-256 `db1642b2…`) |
| `build/instalador/env/` | Python 3.12 con mido 1.3.3 y python-rtmidi 1.5.8 (las versiones de fm1-base, comprobadas por su huella) |

## Opción A: instalar con M-UPGRADE (3.11, el programa oficial)

**Paso 1. Ver si acepta el archivo, con el FM-1 DESCONECTADO.** Abre M-UPGRADE y elige `build\imagen\moine-1.10.1-mupgrade.fwsc`. Tiene que decir `Firmware ready: FM-1_731`. Si lo rechaza, no fuerces nada: usa la opción B.

**Paso 2. Instalar** (después de la copia de seguridad). Conecta el FM-1, espera a que aparezca e inicia la actualización. No actives "Force upgrade". No toques el cable hasta que diga `Upgrade complete. Verified FM-1_731`.

**Paso 3.** El de la primera vez que arranca, más abajo.

M-UPGRADE solo ve las tres primeras cifras: por eso la tercera sube con cada imagen (`id_prefix` en `app/fm1.toml`). La v1.9 era `FM-1_731`.

## Opción B: instalar con el instalador de fm1-base (en PowerShell, desde la carpeta `fm1-moine`)

**Paso 1. Que el ordenador vea el FM-1.** Este paso no escribe nada:

    build\instalador\env\Scripts\python.exe base\tools\fm1_install.py --info

Tiene que salir algo como `FM-1_016 [running]`.

**Paso 2. Instalar.** Antes de escribir, el instalador enseña el paquete y el aparato, y pregunta `Install? [y/N]`:

    build\instalador\env\Scripts\python.exe base\tools\fm1_install.py build\imagen\moine-1.10.1.fwsc

Primero el firmware que tienes lee una parte del paquete y arranca el cargador que trae Moine (el de Felucca). Luego ese cargador compara el paquete con lo que hay en el chip antes de borrar nada, y escribe solo los trozos que cambian. Tarda unos minutos. **No toques el cable.** Al final dice `done: the FM-1 runs FM-1_731011001`.

**Paso 3. La primera vez que arranca.** Volumen (MASTER) bajo y sin auriculares puestos. Tiene que salir la pantalla azul (o rosa) con el logotipo; un toque la quita. Déjalo encendido al menos 30 segundos: hasta entonces la base no da el arranque por bueno. Con SEL + HOME se ve cuánto trabaja el procesador.

## Si algo sale mal

| Qué pasa | Qué hacer |
|---|---|
| `FM-1 not found` | Otro cable o puerto. Cierra los programas MIDI. No se ha escrito nada. |
| Se cortó a medias | Vuelve a lanzar el paso 2: termina la escritura. |
| Moine no arranca | Tras dos intentos sale **SAFE MODE**. Repite el paso 2 o vuelve a fábrica (abajo). Con **PLAY** lo intenta otra vez. |
| Quieres volver a fábrica | `build\instalador\env\Scripts\python.exe base\tools\fm1_install.py build\instalador\FM-1-V16.fwsc`, o el programa oficial **M-UPGRADE** de M-VAVE (m-vave.com/download → PC Software). |
| Ni SAFE MODE arranca | El FM-1 entra solo en el modo de actualización del chip, (con Moine instalado, encender con **REC** pulsado también lo abre, pero solo si Moine llega a arrancar). Desde ahí lo recupera el rescate de felucca-bsp (`tools/fm1_rescue.sh`), que solo funciona en Mac o Linux, no directamente en Windows. Último recurso: la Raspberry Pi Pico de Alberto. |

**No instales m-bootloader** ni uses el "forced flash" (强制烧录) del programa de M-VAVE. Para esta primera prueba no hacen falta, y añaden riesgo.

## Preparar el instalador en otro ordenador (Windows)

    python -m pip install --target build\instalador\uvpkg uv
    build\instalador\uvpkg\bin\uv.exe venv --python 3.12 build\instalador\env

Después, con las huellas de `base/uv.lock`:

    $env:VIRTUAL_ENV="build\instalador\env"; build\instalador\uvpkg\bin\uv.exe pip install --require-hashes -r build\instalador\req.txt

`req.txt` lleva mido 1.3.3, packaging 26.3 y python-rtmidi 1.5.8 (la versión para Python 3.12 y Windows), cada uno con su `--hash=sha256:` de `base/uv.lock`.
