#!/bin/sh
# Compila la versión web: build/web/index.html, una sola página con todo dentro (el motor en WebAssembly,
# el AudioWorklet y los controles). Necesita Emscripten (emcc); si no está en el PATH, usa ~/emsdk.
#   tools/build_web.sh
set -eu
cd "$(dirname "$0")/.."
if ! command -v emcc >/dev/null 2>&1 && [ -x "$HOME/emsdk/upstream/emscripten/emcc" ]; then
    PATH="$HOME/emsdk/upstream/emscripten:$PATH"
fi
mkdir -p build/web
# el motor sin JavaScript de Emscripten alrededor: un .wasm suelto que el AudioWorklet carga él mismo
emcc -std=c99 -O2 -fno-fast-math -ffp-contract=off -Wall -Wextra -Wno-unused-parameter \
    core/*.c port/web/web.c \
    --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=1MB -sSTACK_SIZE=64KB -sALLOW_MEMORY_GROWTH=0 \
    -sEXPORTED_FUNCTIONS=_moine_init,_moine_key,_moine_button,_moine_encoder,_moine_panic,_moine_frame,_moine_key_leds,_moine_key_dim,_moine_button_leds,_web_master,_web_render,_web_rgba,_web_save_buf,_web_save_take,_web_load,_web_saved,_web_boot,_web_theme_take \
    -o build/web/moine.wasm
python3 - <<'EOF'
import base64
from pathlib import Path
page = Path("port/web/index.html").read_text(encoding="utf-8")
worklet = Path("port/web/worklet.js").read_text(encoding="utf-8")
wasm = base64.b64encode(Path("build/web/moine.wasm").read_bytes()).decode()
assert "/*__WORKLET__*/" in page and "__WASM_B64__" in page
page = page.replace("/*__WORKLET__*/", worklet).replace("__WASM_B64__", wasm)
Path("build/web/index.html").write_text(page, encoding="utf-8")
print(f"build/web/index.html  {len(page)} B (motor {len(wasm) * 3 // 4} B)")
EOF
