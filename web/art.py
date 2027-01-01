"""Packs the LimeZu sprites the web version needs into a JS object.

The sprites are licensed and are not in this repository. Unzip your copy anywhere
under assets/ (files are found by name); without them the game uses plain shapes.
"""
import base64, io, json, os, pathlib

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent / 'assets'
files = {p.name: p for p in ROOT.rglob('*.png')}
# Optional, read-only source. Never copy the graphics packs into Git.
extra = os.environ.get('ISLA_BRISA_RESOURCES')
packs = pathlib.Path(extra) if extra else ROOT.parent.parent / 'resources'
if packs.is_dir():
    for p in packs.rglob('*.png'):
        if '16x16' in p.parts and 'Character_Generator' in p.parts:
            files.setdefault(p.name, p)



def load(name):
    return Image.open(files[name]).convert('RGBA') if name in files else None


def single(theme, name):
    return load(f'ME_Singles_{theme}_16x16_{name}.png')


def terrain(group, i):
    return single('Terrains_and_Fences', f'{group}_{i}')


# Rooms are 240x160 pictures: (wall tile, floor tile) in Room_Builder and
# (theme sheet, pixel box, centre x, bottom y) for each piece of furniture.
LIVING, BED, KITCHEN, GROCERY = '2_LivingRoom', '4_Bedroom', '12_Kitchen', '16_Grocery_store'
ROOMS = {
    2: ((23, 19), (34, 37), [  # house
        (BED, (55, 107, 108, 152), 120, 118),
        (LIVING, (112, 64, 144, 108), 26, 58), (LIVING, (34, 76, 62, 107), 64, 56),
        (LIVING, (167, 8, 185, 39), 98, 54), (BED, (118, 80, 138, 123), 210, 76),
        (LIVING, (192, 152, 208, 185), 184, 56), (LIVING, (52, 180, 77, 203), 18, 120),
        (BED, (6, 37, 26, 54), 222, 120)]),
    3: ((23, 35), (42, 37), [  # shop
        (GROCERY, (5, 243, 27, 288), 20, 62), (GROCERY, (5, 290, 27, 336), 46, 62),
        (GROCERY, (27, 130, 54, 168), 88, 58), (GROCERY, (27, 130, 54, 168), 120, 58),
        (GROCERY, (97, 322, 128, 346), 170, 58), (GROCERY, (5, 243, 27, 288), 220, 62),
        (GROCERY, (97, 322, 128, 346), 34, 130), (GROCERY, (27, 130, 54, 168), 208, 130)]),
    5: ((12, 11), (42, 19), [  # café
        (KITCHEN, (144, 375, 160, 409), 18, 60), (KITCHEN, (128, 178, 144, 206), 40, 56),
        (KITCHEN, (144, 273, 176, 291), 72, 52), (KITCHEN, (240, 379, 256, 399), 72, 40),
        (LIVING, (167, 8, 185, 39), 222, 58),
        (BED, (48, 208, 80, 246), 40, 124), (BED, (48, 208, 80, 246), 200, 124),
        (BED, (48, 208, 80, 246), 180, 66)]),
    6: ((1, 41), (38, 37), [  # workshop
        (KITCHEN, (57, 289, 87, 329), 32, 72), (LIVING, (52, 180, 77, 203), 74, 54),
        (LIVING, (112, 64, 144, 108), 208, 58), (LIVING, (192, 352, 207, 375), 168, 54),
        (KITCHEN, (144, 273, 176, 291), 204, 126), (LIVING, (167, 8, 185, 39), 20, 134)]),
}


SHADOW, SHADE = (167, 151, 150, 255), (35, 25, 40, 75)


def room(wall, floor, furniture, blocks=None):
    tiles = load('Room_Builder_16x16.png')
    sheets = {name: load(f'{name}_16x16.png') for name, *_ in furniture}
    if tiles is None or None in sheets.values():
        return None

    def block(column, row, width, height):
        return tiles.crop((column * 16, row * 16, (column + width) * 16, (row + height) * 16))

    picture = Image.new('RGBA', (240, 160), (43, 38, 52, 255))
    for x in range(0, 240, 48):
        for y in range(40, 160, 32):
            picture.alpha_composite(block(*floor, 3, 2), (x, y))
    for x in range(0, 240, 16):
        picture.alpha_composite(block(*wall, 1, 2), (x, 8))
    for name, box, centre, bottom in sorted(furniture, key=lambda f: f[3]):
        piece = sheets[name].crop(box)
        piece = piece.crop(piece.getbbox())
        # The furniture's shadow is painted solid; let the room's own floor show through it.
        piece.putdata([SHADE if px == SHADOW else px for px in piece.getdata()])
        x, y = centre - piece.width // 2, bottom - piece.height
        picture.alpha_composite(piece, (x, y))
        if blocks is not None:
            # Same trimmed sprite and origin as the drawing. Shadows are floor, not furniture.
            solid = piece.getchannel('A').point(lambda a: 255 if a > SHADE[3] else 0).getbbox()
            if solid:
                left, top, right, base = solid
                blocks.append((x + left, y + top, x + right, y + base))
    return picture


def house(floor, roof):
    """A house built from the same modular pieces as the shop: tiled roof over a facade."""
    wall = single('Floor_Modular_Building', f'Ground_Floor_Condo_{floor}')
    top = single('Floor_Modular_Building', f'Roof_{roof}')
    if wall is None or top is None:
        return None
    wall, top = wall.crop(wall.getbbox()), top.crop(top.getbbox())
    picture = Image.new('RGBA', (80, 80))
    x = 0  # window, door and corner, without the plain wall in between
    for left, right in ((0, 38), (42, 70), (98, 112)):
        picture.paste(wall.crop((left, 0, right, 48)), (x, 32))
        x += right - left
    for y, (upper, lower) in ((0, (22, 38)), (16, (80, 96))):
        picture.paste(top.crop((0, upper, 40, lower)), (0, y))
        picture.paste(top.crop((top.width - 40, upper, top.width, lower)), (40, y))
    return picture


SAND = (232, 200, 120)


def recolor(image, match, base, target):
    """Repaints the pixels chosen by `match`, keeping how light or dark each one is."""
    if image is None:
        return None
    out = image.copy()
    px = out.load()
    for x in range(out.width):
        for y in range(out.height):
            r, g, b, a = px[x, y]
            if a and match(r, g, b):
                light = (r + g + b) / sum(base)
                px[x, y] = (*(min(255, round(c * light)) for c in target), a)
    return out


def grassy(r, g, b):
    return g > r and g > b


def earthy(r, g, b):
    return r > g > b and r - b > 40


def character_layers(add):
    """Pack interchangeable 16×32 layers, never whole dressed characters."""
    def layer(name):
        src = load(name)
        if src is None or src.width < 384 or src.height < 96:
            return None
        return src.crop((0, 0, 384, 96))

    # Pack each part once. Eyes must remain separate from skin for live editing.
    parts = {
        'skin': [f'Body_{i:02d}.png' for i in range(1, 7)],
        'eyes': [f'Eyes_{i:02d}.png' for i in range(1, 5)],
        'hair': [f'Hairstyle_{n:02d}_{t:02d}.png' for n in range(1, 11) for t in (1, 2)],
        'outfit': [f'Outfit_01_{i:02d}.png' for i in range(1, 6)],
    }
    layers = {f'{kind}{i}': layer(name) for kind, names in parts.items()
              for i, name in enumerate(names)}
    if any(image is None for image in layers.values()):
        return False
    for key, image in layers.items():
        add(key, image, trim=False)
    # Keep the first sheets' keys stable and accept optional extra layers.
    # Missing variants must not disable an otherwise usable base pack.
    for kind, prefix, start, count in [('skin', 'Body', 6, 9), ('eyes', 'Eyes', 4, 7)]:
        for i in range(start, count):
            add(f'{kind}{i}', layer(f'{prefix}_{i+1:02d}.png'), trim=False)
    for cut in range(29):
        for tone in range(7 if cut < 26 else 6):
            if cut < 10 and tone < 2:
                continue
            add(f'hair{cut}_{tone}', layer(f'Hairstyle_{cut+1:02d}_{tone+1:02d}.png'), trim=False)
    return True


def collect(room_blocks=None):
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
    # The pack only draws grass against things: paths and sand reuse those edges, repainted.
    dirt, grass = terrain('Grass_1', 21), terrain('Grass_1', 22)
    if dirt is not None and grass is not None:
        dirt, grass = dirt.getpixel((8, 8))[:3], grass.getpixel((8, 8))[:3]
        for i in range(1, 23):
            add(f'sand{i}', recolor(terrain('Grass_1', i), earthy, dirt, SAND), trim=False)
        for i in range(1, 24):
            bank = terrain('Grass_Water_1', i)
            add(f'pathwater{i}', recolor(bank, grassy, grass, dirt), trim=False)
            add(f'sandwater{i}', recolor(bank, grassy, grass, SAND), trim=False)
    add('tree', single('City_Props', 'Tree_1'))
    add('bench', single('City_Props', 'Bench_1'))
    add('fountain', single('City_Props', 'Fountain_1'))
    for i, (floor, roof) in enumerate(((4, 2), (8, 4), (12, 6))):
        add(f'house{i}', house(floor, roof), trim=False)
    shop = single('Shopping_Center_and_Markets', 'Market_Small_1')
    if shop is not None:  # shorten the flat roof
        shop = shop.crop(shop.getbbox())
        short = Image.new('RGBA', (shop.width, 16 + shop.height - 56))
        short.paste(shop.crop((0, 0, shop.width, 16)), (0, 0))
        short.paste(shop.crop((0, 56, shop.width, shop.height)), (0, 16))
        add('shop', short)
    add('cafe', single('City_Props', 'Kiosk_Coffee_Cup'))
    add('workshop', single('Villas', 'Tree_House_House_1'))
    for kind, design in ROOMS.items():
        blocks = []
        image = room(*design, blocks=blocks)
        add(f'room{kind}', image, trim=False)
        if room_blocks is not None and image is not None:
            room_blocks[kind] = blocks
    # Do not substitute pre-dressed sheets: they tie clothing to appearance.
    character_layers(add)
    return art


if __name__ == '__main__':
    print(json.dumps(collect()))
