"""Validate the Picco Roboto UI fonts against the real font files, the generated
headers, the font-ID table, firmware registration and design/DESIGN_SPEC.md."""

import hashlib
import re
import unittest
from pathlib import Path

try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
FONTS = ROOT / "lib/EpdFont/builtinFonts"
SOURCE = FONTS / "source/Roboto"
SPEC = ROOT.parent / "design" / "DESIGN_SPEC.md"
SIZES = [15, 17, 18, 20, 26]
STYLES = ["regular", "bold"]


def header(px, style):
    return (FONTS / f"roboto_{px}px_{style}.h").read_text()


def font_data_fields(text, name):
    """Return (advanceY, ascender, descender) from the EpdFontData initializer."""
    block = text[text.index(f"static const EpdFontData {name} = {{"):]
    values = [ln.strip().rstrip(",") for ln in block.splitlines()[1:12]]
    # order: bitmap, glyphs, intervals, intervalCount, advanceY, ascender, descender
    return int(values[4]), int(values[5]), int(values[6])


def glyph_height(text, name, char):
    pat = re.compile(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(-?\d+),\s*(-?\d+),\s*\d+,\s*\d+\s*\},\s*// " + re.escape(char) + r"\s*$", re.M)
    start = text.index(f"static const EpdGlyph {name}Glyphs[]")
    m = pat.search(text, start)
    assert m, f"glyph {char!r} not found in {name}"
    return int(m.group(2))


class PiccoFontTests(unittest.TestCase):
    def test_all_headers_exist_and_declare_pixel_size(self):
        for px in SIZES:
            for st in STYLES:
                text = header(px, st)
                self.assertIn(f"name: roboto_{px}px_{st}", text)
                self.assertIn(f"size: {px}px", text, f"{px}px {st} was not generated with --px")

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_vertical_metrics_match_roboto_at_exact_ppem(self):
        for st, file in (("regular", "Roboto-Regular.ttf"), ("bold", "Roboto-Bold.ttf")):
            f = TTFont(SOURCE / file)
            upm, hhea = f["head"].unitsPerEm, f["hhea"]
            for px in SIZES:
                adv, asc, desc = font_data_fields(header(px, st), f"roboto_{px}px_{st}")
                exp_asc, exp_desc = hhea.ascent * px / upm, hhea.descent * px / upm
                exp_h = (hhea.ascent - hhea.descent + hhea.lineGap) * px / upm
                self.assertLessEqual(abs(asc - exp_asc), 1, f"{px}px {st} ascender {asc} vs {exp_asc:.2f}")
                self.assertLessEqual(abs(desc - exp_desc), 1, f"{px}px {st} descender {desc} vs {exp_desc:.2f}")
                self.assertLessEqual(abs(adv - exp_h), 1, f"{px}px {st} line height {adv} vs {exp_h:.2f}")

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_rendered_cap_height_matches_target_size(self):
        for st, file in (("regular", "Roboto-Regular.ttf"), ("bold", "Roboto-Bold.ttf")):
            f = TTFont(SOURCE / file)
            cap = f["OS/2"].sCapHeight * 1.0 / f["head"].unitsPerEm
            for px in SIZES:
                h = glyph_height(header(px, st), f"roboto_{px}px_{st}", "H")
                self.assertLessEqual(abs(h - cap * px), 1.01, f"{px}px {st}: H is {h}px, expected {cap * px:.2f}")

    def test_sizes_are_distinct_and_ordered(self):
        heights = [font_data_fields(header(px, "regular"), f"roboto_{px}px_regular")[0] for px in SIZES]
        self.assertEqual(heights, sorted(set(heights)))

    def test_font_ids_match_content_hash_and_are_unique(self):
        ids_text = (ROOT / "src/fontIds.h").read_text()
        ids = dict((m.group(1), int(m.group(2))) for m in re.finditer(r"#define (\w+_FONT_ID) \((-?\d+)\)", ids_text))
        for px in SIZES:
            total = sum(int(hashlib.sha256((FONTS / f"roboto_{px}px_{st}.h").read_bytes()).hexdigest(), 16)
                        for st in ("regular", "bold"))
            self.assertEqual(ids[f"PICCO_UI_{px}_FONT_ID"], total % 2**32 - 2**31)
        self.assertEqual(len(set(ids.values())), len(ids), "duplicate font IDs")
        self.assertNotIn(0, ids.values())

    def test_registered_in_all_h_and_main_cpp(self):
        all_h = (FONTS / "all.h").read_text()
        main = (ROOT / "src/main.cpp").read_text()
        for px in SIZES:
            for st in STYLES:
                self.assertIn(f"#include <builtinFonts/roboto_{px}px_{st}.h>", all_h)
            self.assertIn(f"renderer.insertFont(PICCO_UI_{px}_FONT_ID, picco{px}FontFamily);", main)
            self.assertIn(f"EpdFontFamily::PixelSize{{{px}.0f}}", main)

    def test_source_fonts_and_license_present(self):
        self.assertTrue((SOURCE / "Roboto-Regular.ttf").is_file())
        self.assertTrue((SOURCE / "Roboto-Bold.ttf").is_file())
        self.assertIn("Roboto Project Authors", (SOURCE / "OFL.txt").read_text())
        self.assertIn("\nRoboto\n", (ROOT / "licenses/fonts.txt").read_text())

    @unittest.skipUnless(SPEC.is_file(), "design/DESIGN_SPEC.md not next to the firmware repo")
    def test_sizes_cover_every_ui_size_in_design_spec(self):
        text = SPEC.read_text()
        section = text[text.index("### 3.2 Typography"):text.index("### 3.3")]
        spec_sizes = set()
        for line in section.splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) >= 3 and cells[1].startswith("UI sans") and re.fullmatch(r"\d+", cells[2]):
                spec_sizes.add(int(cells[2]))
        self.assertEqual(spec_sizes, set(SIZES), "spec text sizes and built Roboto sizes differ")


if __name__ == "__main__":
    unittest.main()
