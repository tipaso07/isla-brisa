"""python -m unittest discover -s web/tests. No licensed graphics required."""
import pathlib
import sys
import unittest
from unittest.mock import patch

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import art


class FurnitureTest(unittest.TestCase):
    def test_render_and_floor_differ_only_by_shadow_after_trimming(self):
        # Transparent padding and a solid-colour shadow must not shift the obstacle.
        sheet = Image.new('RGBA', (20, 20))
        sheet.paste((255, 0, 0, 255), (4, 6, 10, 13))
        sheet.paste(art.SHADOW, (3, 13, 12, 15))
        tiles = Image.new('RGBA', (48, 32), (0, 0, 0, 255))
        with patch.object(art, 'load', side_effect=[tiles, sheet]):
            walls = []
            image = art.room((0, 0), (0, 0), [('desk', (2, 2, 15, 17), 80, 99)], blocks=walls)

        self.assertEqual(walls, [(77, 90, 83, 97)])
        self.assertEqual(image.getchannel('R').point(lambda c: 255 if c == 255 else 0).getbbox(), walls[0])
        self.assertLess(image.getpixel((80, 98))[0], 255)

    def test_missing_sheet_creates_no_invisible_furniture(self):
        with patch.object(art, 'load', return_value=None):
            blocks = {}
            pictures = art.collect(blocks)
            self.assertFalse(blocks)
            self.assertFalse(any(f'room{k}' in pictures for k in art.ROOMS))
