"""Packs the LimeZu sprites the web version needs into a JS object.

The sprites are licensed and are not in this repository. Unzip your copy anywhere
under assets/ (files are found by name); without them the game uses plain shapes.
"""
import base64, io, json, pathlib

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent / 'assets'
files = {p.name: p for p in ROOT.rglob('*.png')}


def load(name):
    return Image.open(files[name]).convert('RGBA') if name in files else None


def single(theme, name):
    return load(f'ME_Singles_{theme}_16x16_{name}.png')


def terrain(group, i):
    return single('Terrains_and_Fences', f'{group}_{i}')


def collect():
    art = {}

    def add(key, image, trim=True):
        if image is None:
            return
        if trim:
            image = image.crop(image.getbbox())
        out = io.BytesIO()
        image.save(out, 'PNG', optimize=True)
        art[key] = 'data:image/png;base64,' + base64.b64encode(out.getvalue()).decode()

    # 22 and 23 pieces: grass edges against dirt and against water
    for key, group, count in (('dirt', 'Grass_1', 22), ('water', 'Grass_Water_1', 23)):
        for i in range(1, count + 1):
            add(f'{key}{i}', terrain(group, i), trim=False)
    add('tree', single('City_Props', 'Tree_1'))
    add('bench', single('City_Props', 'Bench_1'))
    add('fountain', single('City_Props', 'Fountain_1'))
    add('house0', single('Villas', 'Toy_House_4'))
    add('house1', single('Villas', 'Toy_House_6'))
    add('house2', single('Villas', 'Toy_House_2'))
    shop = single('Shopping_Center_and_Markets', 'Market_Small_1')
    if shop is not None:  # shorten the flat roof
        shop = shop.crop(shop.getbbox())
        short = Image.new('RGBA', (shop.width, 16 + shop.height - 56))
        short.paste(shop.crop((0, 0, shop.width, 16)), (0, 0))
        short.paste(shop.crop((0, 56, shop.width, shop.height)), (0, 16))
        add('shop', short)
    add('cafe', single('City_Props', 'Kiosk_Coffee_Cup'))
    add('workshop', single('Villas', 'Tree_House_House_1'))
    for i in range(20):
        sheet = load(f'Premade_Character_{i + 1:02d}.png')
        if sheet is not None:  # only the standing and walking rows
            add(f'person{i}', sheet.crop((0, 0, 384, 96)), trim=False)
    return art


if __name__ == '__main__':
    print(json.dumps(collect()))
