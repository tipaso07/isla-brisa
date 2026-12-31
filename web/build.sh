#!/bin/sh
# Builds web/dist/isla.html, a single file. Needs: pip install ziglang pillow
# Sprites: see web/art.py
set -e
cd "$(dirname "$0")/.."
PY="${PYTHON:-python3}"
"$PY" -V >/dev/null 2>&1 || PY=python # Windows
mkdir -p web/dist
"$PY" -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -Os -s -fno-exceptions -fno-rtti \
  -Icore/include core/src/*.cpp web/wasm_api.cpp -o web/dist/isla.wasm
"$PY" - <<'PY'
import base64, json, pathlib, sys
root = pathlib.Path('web')
wasm = base64.b64encode((root / 'dist/isla.wasm').read_bytes()).decode()
sys.path.insert(0, 'web')
import art
pictures = art.collect()
print(len(pictures), 'sprites')
script = f"const WASM_BASE64='{wasm}';\nconst ART={json.dumps(pictures)};\n" + (root / 'app.js').read_text()
(root / 'dist/isla.html').write_text((root / 'template.html').read_text().replace('/*SCRIPT*/', script))
PY
