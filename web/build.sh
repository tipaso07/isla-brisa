#!/bin/sh
# Builds web/dist/isla.html, a single file. Needs: pip install ziglang
set -e
cd "$(dirname "$0")/.."
mkdir -p web/dist
python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -Os -s -fno-exceptions -fno-rtti \
  -Icore/include core/src/*.cpp web/wasm_api.cpp -o web/dist/isla.wasm
python3 - <<'PY'
import base64, pathlib
root = pathlib.Path('web')
wasm = base64.b64encode((root / 'dist/isla.wasm').read_bytes()).decode()
script = f"const WASM_BASE64='{wasm}';\n" + (root / 'app.js').read_text()
(root / 'dist/isla.html').write_text((root / 'template.html').read_text().replace('/*SCRIPT*/', script))
PY
