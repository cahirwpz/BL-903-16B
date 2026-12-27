"""Synthetic unit tests for tools/png2c.py."""

import tempfile
import unittest
from pathlib import Path

from PIL import Image

import png2c


class Png2CTests(unittest.TestCase):
    def test_pack_rgb565_and_hex(self):
        self.assertEqual(png2c.pack_rgb565(255, 0, 0), 0xF800)
        self.assertEqual(png2c.pack_rgb565(0, 255, 0), 0x07E0)
        self.assertEqual(png2c.pack_rgb565(0, 0, 255), 0x001F)
        self.assertEqual(png2c.parse_hex_rgb("#102030"), (0x10, 0x20, 0x30))
        with self.assertRaises(ValueError):
            png2c.parse_hex_rgb("12345")

    def test_font1_conversion(self):
        im = Image.new("RGB", (8, 8), (0, 0, 0))
        im.putpixel((0, 0), (255, 255, 255))
        im.putpixel((7, 0), (255, 255, 255))
        im.putpixel((3, 7), (255, 255, 255))
        header = png2c.convert_font1(im, "tiny", tile_w=8, tile_h=8, first_char=65)
        self.assertIn("#define TINY_FIRST_CHAR 65", header)
        self.assertIn("#define TINY_COUNT 1", header)
        self.assertIn("0x81u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x10u", header)

    def test_font2_conversion_and_range_check(self):
        im = Image.new("P", (8, 8), 0)
        im.putpalette([255, 0, 255, 0, 0, 0, 255, 255, 255, 255, 0, 0])
        im.putpixel((0, 0), 2)  # bits 15..14 -> 0x8000
        im.putpixel((1, 0), 1)  # bits 13..12 -> 0x1000
        im.putpixel((7, 0), 3)  # bits 1..0   -> 0x0003
        header = png2c.convert_font2(im, "shadow")
        self.assertIn("static const uint16_t shadow_glyphs[1][8]", header)
        self.assertIn("0x9003u", header)

        im.putpixel((0, 1), 4)
        with self.assertRaises(ValueError):
            png2c.convert_font2(im, "shadow")

    def test_rgb565_and_pal8_and_cli(self):
        rgb = Image.new("RGB", (2, 1))
        rgb.putpixel((0, 0), (255, 0, 0))
        rgb.putpixel((1, 0), (0, 0, 255))
        h_rgb = png2c.convert_rgb565(rgb, "spr")
        self.assertIn("#define SPR_WIDTH 2", h_rgb)
        self.assertIn("0xF800u, 0x001Fu", h_rgb)

        pal = Image.new("P", (2, 1))
        pal.putpalette([0, 255, 0, 0, 0, 255])
        pal.putpixel((0, 0), 0)
        pal.putpixel((1, 0), 1)
        h_pal = png2c.convert_pal8(pal, "idx")
        self.assertIn("#define IDX_COLORS 2", h_pal)
        self.assertIn("0x07E0u, 0x001Fu", h_pal)
        self.assertIn("0x00u, 0x01u", h_pal)

        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "in.png"
            dst = Path(tmp) / "out.h"
            pal.save(src)
            rc = png2c.main([str(src), str(dst), "--name", "cli_pal", "--format", "pal8"])
            self.assertEqual(rc, 0)
            self.assertIn("cli_pal_palette", dst.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
