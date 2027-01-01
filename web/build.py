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
room_blocks = {}
pictures = art.collect(room_blocks)
print(len(pictures), 'sprites')
script = f"const WASM_BASE64='{wasm}';\nconst ART={json.dumps(pictures)};\n"
script += f"const ROOM_BLOCKS={json.dumps(room_blocks)};\n"
script += (WEB / 'app.js').read_text(encoding='utf-8')
# Both fonts are OFL (see web/fonts) and travel inside the page, so it works offline.
# Silkscreen only supplies the digits: Pixelify's 2 and 5 are hard to tell apart when small.
def face(name, file, weights, extra=''):
    data = base64.b64encode((WEB / 'fonts' / f'{name}-latin-{file}-normal.woff2').read_bytes()).decode()
    return (f"@font-face{{font-family:Isla;font-weight:{weights};{extra}"
            f"src:url(data:font/woff2;base64,{data}) format('woff2')}}")


fonts = ''.join(face(name, file, weights, extra)
                for name, extra in (('pixelify-sans', ''), ('silkscreen', 'unicode-range:U+30-39;'))
                for file, weights in ((400, '100 500'), (700, '600 900')))
page = (WEB / 'template.html').read_text(encoding='utf-8').replace('/*SCRIPT*/', script)
page = page.replace('/*FONT*/', fonts)
(DIST / 'isla.html').write_text(page, encoding='utf-8')
