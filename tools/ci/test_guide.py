"""A tiny colour change must not hide a real change to a README capture."""
from pathlib import Path
import sys
import unittest
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import guide


class Guide(unittest.TestCase):
    def setUp(self):
        self.image = Image.new("RGBA", (256, 256), (48, 88, 100, 255))

    def test_sparse_rounding(self):
        near = self.image.copy()
        for x in range(20):
            near.putpixel((x, 0), (49, 89, 101, 255))
        near.putpixel((0, 1), (48, 88, 105, 255))
        self.assertTrue(guide.rounding_only(self.image, near))

    def test_one_visible_pixel_or_changed_opacity(self):
        for pixel in ((48, 88, 106, 255), (48, 88, 100, 254)):
            changed = self.image.copy()
            changed.putpixel((3, 14), pixel)
            self.assertFalse(guide.rounding_only(self.image, changed))

    def test_faint_but_contiguous_changes(self):
        for count, level in ((17, 102), (80, 101)):
            changed = self.image.copy()
            for x in range(count):
                changed.putpixel((x, 0), (48, 88, level, 255))
            self.assertFalse(guide.rounding_only(self.image, changed))

    def test_stale_or_corrupt_files(self):
        with TemporaryDirectory() as temp:
            target = Path(temp) / "phone.png"
            data = (guide.SCREENS / "phone.png").read_bytes()
            target.write_bytes(data[:-1])
            self.assertEqual(data, guide.stable_capture("phone", target, data))
            target.write_bytes(data)
            with self.assertRaises(ValueError):
                guide.stable_capture("phone", target, data[:-1])

    def test_auto_captures_match_their_display_sizes(self):
        for name, capture in guide.AUTO.items():
            with self.subTest(name=name):
                data = (guide.SCREENS / (name + ".png")).read_bytes()
                guide.validate(name, data)
                self.assertIn(capture.alt, guide.image(name, 396))
        trip = (guide.SCREENS / "widget-trip.png").read_bytes()
        with self.assertRaisesRegex(ValueError, "unexpected capture size"):
            guide.validate("widget-trip-wide", trip)
        with self.assertRaisesRegex(ValueError, "unexpected capture size"):
            guide.validate("navigation-960", trip)


if __name__ == "__main__":
    unittest.main()
