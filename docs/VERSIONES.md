# Versiones de Moine

Una línea por cada firmware instalado en el FM-1. ⭐ = **hito**: una versión que funciona bien y a la que se puede volver.
Los archivos están en la carpeta `versiones/` y nunca se reemplazan.

| Versión | Fecha | Qué cambió | Archivo para M-UPGRADE |
|---|---|---|---|
| 1.14 | 30/12/2026 | La batería siempre tiene 16 pasos, con cualquier largo de melodía. Sus ruedas se graban al moverlas y tienen su propio LFO (botón LFO desde DRM). Bombo sin nota, menos resonante y más corto | `moine-1.14-mupgrade.fwsc` |
| 1.13 | 29/12/2026 | Batería: SEQ pasa también a DRM, con bombo, caja, platos y percusión. Botón FX: KNOB4 baja el volumen de las notas agudas | `moine-1.13-mupgrade.fwsc` |
| ⭐ **1.12.2** | 28/12/2026 | **HITO 2. Antes de la batería: todo funciona bien.** Espacio (KNOB4) ya no se mueve solo: funciona como las otras tres ruedas | `moine-1.12.2-mupgrade.fwsc` |
| 1.12.1 | 28/12/2026 | *(Guardada; no se instaló por separado, va dentro de la 1.12.2.)* El LFO ya no se descoloca al cambiar el largo en marcha. Con el LFO, las agujas van justo con el sonido | `moine-1.12.1-mupgrade.fwsc` |
| 1.12 | 28/12/2026 | SEQ se llama ahora CUR. Un solo patrón: JAM y CUR suman y borran lo mismo. HOME vuelve siempre a la pantalla del sonido. La cantidad del LFO, en 10 clics | `moine-1.12-mupgrade.fwsc` |
| 1.11.1 | 28/12/2026 | *(Guardada; no se instaló por separado, va dentro de la 1.12.)* LFO: solo de seno a cuadrado, en 10 clics; SELECT = subdivisión y ALGORITHM = fase; las agujas se mueven como suena, con la punta de color; la curva, más pequeña y a la derecha | `moine-1.11.1-mupgrade.fwsc` |
| 1.11 | 28/12/2026 | LFO para las cuatro ruedas, en el botón LFO. Volumen de salida, 3 dB más. Theme nuevo: dorado | `moine-1.11-mupgrade.fwsc` |
| 1.10.1 | 28/12/2026 | *(Guardada; no se instaló por separado, va dentro de la 1.11.)* En SEQ, un toque de REC vacía la casilla entera, también lo de JAM. Fuera las notas de encima del KNOB4 | `moine-1.10.1-mupgrade.fwsc` |
| 1.10 | 27/12/2026 | La pantalla gasta bastante menos y se ve igual | `moine-1.10-mupgrade.fwsc` |
| 1.9.9 | 27/12/2026 | Los acordes seguidos gastan menos y suenan igual. SEL + HOME enseña también lo que gasta la pantalla (LCD) y las imágenes por segundo (FPS) | `moine-1.9.9-mupgrade.fwsc` |
| 1.9.8 | 27/12/2026 | Arco en las ruedas que se mueven solas. Las teclas se iluminan con el patrón. Reiniciar: GLO 5 segundos. El metrónomo calla en pausa. Ruedas al 50 % de fábrica | `moine-1.9.8-mupgrade.fwsc` |
| 1.9.7 | 27/12/2026 | Las cuatro ruedas repiten solas su movimiento. Metrónomo: golpe seco, sin nota. Volumen de salida más bajo | `moine-1.9.7-mupgrade.fwsc` |
| ⭐ **1.9.6** | 27/12/2026 | **HITO 1. Todo funciona bien.** La pantalla de entrada sale en azul o rosa, según el color guardado | `moine-1.9.6-mupgrade.fwsc` |
| 1.9.5 | 27/12/2026 | El grid marca en gris claro el principio de cada tiempo y del compás | `moine-1.9.5-mupgrade.fwsc` |
| 1.9.4 | 27/12/2026 | Metrónomo, manteniendo GLO | `moine-1.9.4-mupgrade.fwsc` |
| 1.9.3 | 27/12/2026 | En SEQ, mantener REC borra al paso | `moine-1.9.3-mupgrade.fwsc` |
| 1.9.2 | 27/12/2026 | Pantalla arreglada. Al encender, siempre JAM | `moine-1.9.2-mupgrade.fwsc` |
| 1.9 | 27/12/2026 | La primera en el aparato. **No usar: la pantalla sale rota** | `moine-1.9-mupgrade.fwsc` |

## Cómo volver a una versión

Pídeselo a Claude ("vuelve al hito 1") o instala su archivo de `versiones/` con M-UPGRADE.
Se cambia solo el programa. Ojo con lo guardado con SAVE: una versión antigua puede no entender lo que guardó una más nueva; en ese caso arranca vacía.

El código de cada hito también está marcado en git: `hito-1` = v1.9.6, `hito-2` = v1.12.2.
