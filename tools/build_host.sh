#!/bin/sh
# Compila el port de escritorio: build/host/moine_host. Solo necesita un compilador de C.
#   tools/build_host.sh [más opciones del compilador]
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
${CC:-cc} -std=c99 -O2 -g -Wall -Wextra -Wshadow -Wdouble-promotion -Wno-unused-parameter -Werror \
    -fno-fast-math -ffp-contract=off "$@" \
    core/*.c port/host/main.c -o build/host/moine_host
echo "compilado build/host/moine_host"
