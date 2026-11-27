"""Picco built-in sleep and boot images (design/images/sleeping screen.jpeg, bootingscreen.jpg).

Run from this directory: python3 test_picco_boot_sleep_images.py

The generated BMP and the C arrays are checked against the real source images: BMP structure and palette, decoded
pixels against the source, the embedded bytes against the BMP file, the flat page color, the border, and the wiring
in SleepActivity and BootActivity. Mutation checks prove the wiring checks bite.
"""
import re
import struct
import unittest
from pathlib import Path

try:
    import numpy as np
    from PIL import Image
except ImportError:  # pragma: no cover
    np = None

ROOT = Path(__file__).resolve().parents[1]
IMG = ROOT.parent / "images"
SLEEP_SRC, BOOT_SRC, BMP = IMG / "sleeping screen.jpeg", IMG / "bootingscreen.jpg", IMG / "picco_sleep.bmp"
W, H = 480, 800


def read(rel):
    return (ROOT / rel).read_text()


def header_bytes(rel, name):
    text = read(rel)
    m = re.search(name + r"\[\] = \{(.*?)\};", text, re.S)
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", m.group(1)))


def decode_bmp(data):
    off = struct.unpack("<I", data[10:14])[0]
    w, h, planes, bpp = struct.unpack("<iiHH", data[18:30])
    pal = [data[54 + 4 * i] for i in range(4)]
    rb = (w * bpp + 31) // 32 * 4
    a = np.zeros((h, w), np.uint8)
    for y in range(h):
        row = data[off + (h - 1 - y) * rb: off + (h - y) * rb]
        for x in range(w):
            a[y, x] = pal[(row[x // 4] >> (6 - 2 * (x % 4))) & 3]
    return a, (w, h, planes, bpp, off, pal)


@unittest.skipUnless(np is not None and SLEEP_SRC.exists() and BMP.exists(), "numpy, PIL and the images are needed")
class SleepImage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = BMP.read_bytes()
        cls.pix, cls.info = decode_bmp(cls.data)
        src = Image.open(SLEEP_SRC).convert("L").resize((W, H), Image.LANCZOS)
        cls.src = np.array(src).astype(float)

    def test_bmp_structure(self):
        w, h, planes, bpp, off, pal = self.info
        self.assertEqual((w, h, planes, bpp, off), (W, H, 1, 2, 70))
        self.assertEqual(pal, [0, 85, 170, 255])
        self.assertEqual(len(self.data), 70 + 120 * H)
        self.assertEqual(struct.unpack("<I", self.data[2:6])[0], len(self.data))

    def test_matches_source_tones(self):
        # Mean brightness within a few levels of the source after the same squeeze and a tone map to the 4 levels.
        blur = lambda a: np.array(Image.fromarray(a.astype(np.uint8)).resize((60, 100), Image.BOX)).astype(float)
        bg = int(np.argmax(np.bincount(self.src.astype(int).ravel(), minlength=256)[120:250])) + 120
        mapped = np.where(self.src <= bg, self.src * 170 / bg, 170 + (self.src - bg) * 85 / (255 - bg))
        err = np.abs(blur(self.pix) - blur(mapped)).mean()
        self.assertLess(err, 6.0, err)

    def test_flat_page_color_and_border(self):
        self.assertGreater((self.pix[300:340, 60:90] == 170).mean(), 0.99)  # empty page area is exactly level 170
        self.assertLess(self.pix[0:800:7, 8:20].mean(), 120)               # the left border runs the full height
        self.assertLess(self.pix[8:20, 40:440].mean(), 120)                # top border

    def test_text_is_dark(self):
        title = self.pix[455:525, 100:380]
        self.assertGreater((title <= 85).mean(), 0.06)

    def test_header_equals_bmp(self):
        self.assertEqual(header_bytes("src/images/PiccoSleepBmp.h", "kPiccoSleepBmp"), self.data)
        self.assertIn("kPiccoSleepBmpSize = %d" % len(self.data), read("src/images/PiccoSleepBmp.h"))


@unittest.skipUnless(np is not None and BOOT_SRC.exists(), "numpy, PIL and the images are needed")
class BootImage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        raw = header_bytes("src/images/PiccoBootImage.h", "kPiccoBootImage")
        cls.raw = raw
        bits = np.unpackbits(np.frombuffer(raw, np.uint8)).reshape(H, W)
        cls.ink = bits == 0
        cls.src = np.array(Image.open(BOOT_SRC).convert("L").resize((W, H), Image.LANCZOS)).astype(float)

    def test_size(self):
        self.assertEqual(len(self.raw), 60 * H)

    def test_page_is_white_and_border_is_ink(self):
        self.assertLess(self.ink[300:340, 60:90].mean(), 0.01)
        self.assertGreater(self.ink[100:650, 6:26].mean(axis=0).max(), 0.7)  # left border line (measured 0.79)

    def test_ink_follows_source(self):
        small = lambda a: np.array(Image.fromarray(a.astype(np.uint8)).resize((60, 100), Image.BOX)).astype(float)
        got = small(np.where(self.ink, 0, 255))
        want = small(np.where(self.src >= 190, 255, self.src * 255 / 204))
        self.assertLess(np.abs(got - want).mean(), 14.0)

    def test_bar_removed_text_kept(self):
        self.assertEqual(self.ink[670:747, :].sum(), 0)              # nothing left of the static progress bar
        self.assertGreater(self.ink[748:790, 170:310].mean(), 0.03)  # "Loading..." is still there
        self.assertGreater(self.ink[455:525, 100:380].mean(), 0.04)  # the title
        self.assertGreater(self.ink[600:668, 10:470].sum(), 0)       # the frame's bottom edge is untouched


def wiring_problems():
    probs = []
    sleep = read("src/activities/boot_sleep/SleepActivity.cpp")
    sleeph = read("src/activities/boot_sleep/SleepActivity.h")
    boot = read("src/activities/boot_sleep/BootActivity.cpp")

    def need(cond, msg):
        if not cond:
            probs.append(msg)

    need("SETTINGS.uiTheme == CrossPointSettings::PICCO && renderPiccoSleepImage()" in sleep, "default sleep not routed")
    need("bool renderPiccoSleepImage() const;" in sleeph, "declaration missing")
    need("existing.size() == kPiccoSleepBmpSize" in sleep, "stale copy on the card must be rewritten")
    need("kPiccoSleepBmpSize;" in sleep and "Storage.rename(tmpPath.c_str(), kPath)" in sleep, "atomic write missing")
    need("return renderCustomSleepBmp(kPath);" in sleep, "must draw through the custom image path")
    need("#include \"images/PiccoSleepBmp.h\"" in sleep, "sleep header not included")
    need("SETTINGS.uiTheme == CrossPointSettings::PICCO" in boot and "kPiccoBootImage" in boot, "boot not routed")
    need("renderer.displayBuffer();\n    return;" in boot, "Picco boot must return before the logo")
    need("Logo120" in boot and "STR_BOOTING" in boot, "other themes keep the old boot screen")
    need(not re.search(r"pillWanted\s*=\s*true", sleep.split("renderPiccoSleepImage")[1].split("renderDefaultSleepScreen")[0]),
         "no pill on the built-in image")
    return probs


class Wiring(unittest.TestCase):
    def test_wiring(self):
        self.assertEqual(wiring_problems(), [])


class Mutations(unittest.TestCase):
    def mutate(self, rel, old, new):
        path = ROOT / rel
        original = path.read_text()
        self.assertEqual(original.count(old), 1, (rel, old))
        try:
            path.write_text(original.replace(old, new))
            return wiring_problems()
        finally:
            path.write_text(original)

    def test_wiring_mutations_are_caught(self):
        S, B = "src/activities/boot_sleep/SleepActivity.cpp", "src/activities/boot_sleep/BootActivity.cpp"
        for rel, old, new in (
            (S, "existing.size() == kPiccoSleepBmpSize", "true"),
            (S, "return renderCustomSleepBmp(kPath);", "return true;"),
            (S, "SETTINGS.uiTheme == CrossPointSettings::PICCO && renderPiccoSleepImage()", "renderPiccoSleepImage()"),
            (S, "ok = Storage.rename(tmpPath.c_str(), kPath);", "ok = true;"),
            (B, "    renderer.displayBuffer();\n    return;", "    renderer.displayBuffer();"),
            (B, "SETTINGS.uiTheme == CrossPointSettings::PICCO && ", ""),
        ):
            self.assertTrue(self.mutate(rel, old, new), "survived: %s" % old[:50])


if __name__ == "__main__":
    unittest.main(verbosity=1)
