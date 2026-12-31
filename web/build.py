"""Builds web/dist/isla.html, a single file. Works on Windows, Linux and macOS.

Needs: pip install ziglang pillow. Sprites: see web/art.py.
"""
import base64
import json
import pathlib
import subprocess
import sys

import art

WEB = pathlib.Path(__file__).resolve().parent
ROOT = WEB.parent
DIST = WEB / 'dist'
DIST.mkdir(exist_ok=True)

sources = sorted((ROOT / 'core' / 'src').glob('*.cpp')) + [WEB / 'wasm_api.cpp']
subprocess.run(
    [sys.executable, '-m', 'ziglang', 'c++', '-target', 'wasm32-wasi', '-mexec-model=reactor',
     '-std=c++17', '-Os', '-s', '-fno-exceptions', '-fno-rtti', f'-I{ROOT / "core" / "include"}',
     *map(str, sources), '-o', str(DIST / 'isla.wasm')],
    check=True)

wasm = base64.b64encode((DIST / 'isla.wasm').read_bytes()).decode()
pictures = art.collect()
print(len(pictures), 'sprites')
script = f"const WASM_BASE64='{wasm}';\nconst ART={json.dumps(pictures)};\n"
script += (WEB / 'app.js').read_text(encoding='utf-8')
page = (WEB / 'template.html').read_text(encoding='utf-8').replace('/*SCRIPT*/', script)
(DIST / 'isla.html').write_text(page, encoding='utf-8')
