"""Tests for src/tools/png2sprite.py (run by `./build.sh --test`)."""

import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))

import png2sprite as s  # noqa: E402
from png2rgb565 import encode_png  # noqa: E402

T = (0, 0, 0, 0)
R = (220, 40, 40, 255)
G = (40, 200, 60, 255)
B = (40, 80, 230, 255)


class IndexSheet(unittest.TestCase):
    def test_frames_and_colours_in_order(self):
        # Two 2x1 frames: [R, T] and [G, R].
        frames, colours, idx = s.index_sheet(4, 1, [R, T, G, R], 2, 64)
        self.assertEqual(frames, 2)
        self.assertEqual(colours, [R[:3], G[:3]])
        self.assertEqual(idx, [1, 0, 2, 1])

    def test_faint_alpha_is_transparent(self):
        _, colours, idx = s.index_sheet(2, 1, [(1, 2, 3, 127), (1, 2, 3, 128)], 2, 64)
        self.assertEqual(idx, [0, 1])
        self.assertEqual(colours, [(1, 2, 3)])

    def test_too_many_colours(self):
        with self.assertRaises(s.SpriteError):
            s.index_sheet(3, 1, [R, G, B], 3, 2)

    def test_width_must_be_whole_frames(self):
        with self.assertRaises(s.SpriteError):
            s.index_sheet(5, 1, [R] * 5, 2, 64)


class Main(unittest.TestCase):
    def test_writes_header(self):
        with tempfile.TemporaryDirectory() as d:
            png = os.path.join(d, "two.png")
            out = os.path.join(d, "two.h")
            with open(png, "wb") as f:
                f.write(encode_png(4, 1, [R, T, G, R]))
            self.assertEqual(s.main(["--name", "kTwo", "--frame-width", "2", png, out]), 0)
            text = open(out).read()
            self.assertIn("inline constexpr gfx::Sprite kTwo{2, 1, 2, 2, kTwoPixels, kTwoColours};",
                          text)
            self.assertIn("1, 0, 2, 1,", text)

    def test_frames_option(self):
        with tempfile.TemporaryDirectory() as d:
            png = os.path.join(d, "two.png")
            out = os.path.join(d, "two.h")
            with open(png, "wb") as f:
                f.write(encode_png(4, 1, [R, T, G, R]))
            self.assertEqual(s.main(["--name", "kTwo", "--frames", "2", png, out]), 0)
            self.assertIn("kTwo{2, 1, 2,", open(out).read())
            self.assertEqual(s.main(["--name", "kTwo", "--frames", "3", png, out]), 1)

    def test_bad_input_fails_cleanly(self):
        with tempfile.TemporaryDirectory() as d:
            png = os.path.join(d, "bad.png")
            with open(png, "wb") as f:
                f.write(b"not a png")
            self.assertEqual(s.main(["--name", "kBad", png, os.path.join(d, "o.h")]), 1)


if __name__ == "__main__":
    unittest.main()
