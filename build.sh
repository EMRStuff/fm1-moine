#!/bin/sh
# Compila Moine con fm1-base (el submódulo en base/, con felucca-bsp en base/bsp):
#   ./build.sh            app/build/moine.fwsc: el firmware del aparato (toolchain de JieLi en base/.toolchain),
#                         y después el presupuesto: RAM, flash y tiempo de audio (tools/budget.py)
#   ./build.sh --host     app/ en el simulador de fm1-base (solo un compilador de C)
# Compilar NO instala nada en el FM-1. Instalar es otro paso, y siempre se pregunta antes.
set -eu
cd "$(dirname "$0")"
[ -f base/tools/build.py ] || git submodule update --init --recursive
python3 base/tools/build.py app "$@"
case " $* " in
    *" --host "*|*" --web "*|*" --rfm1 "*) exit 0 ;;
esac
sh tools/bench.sh >/dev/null
python3 tools/budget.py
