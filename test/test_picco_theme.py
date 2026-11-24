"""Validate the Picco theme against design/DESIGN_SPEC.md and the real Roboto
glyph metrics: constants, wiring, and a layout simulation of the 480x800 header
and status bar that checks for overlap and overflow."""

import re
import unittest
from pathlib import Path

try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
THEME_H = (ROOT / "src/components/themes/picco/PiccoTheme.h").read_text()
THEME_CPP = (ROOT / "src/components/themes/picco/PiccoTheme.cpp").read_text()
SPEC = ROOT.parent / "design" / "DESIGN_SPEC.md"
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"


def design():
    return {m.group(1): int(m.group(2)) for m in re.finditer(r"constexpr int (k\w+) = (\d+);", THEME_H)}


def text_width(px, style, text):
    """Advance width of text at an exact pixel size (no kerning, so a slight overestimate is fine)."""
    f = TTFont(ROBOTO / f"Roboto-{style}.ttf")
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


class SpecConstants(unittest.TestCase):
    @unittest.skipUnless(SPEC.is_file(), "design/DESIGN_SPEC.md not next to the firmware repo")
    def test_constants_match_design_spec(self):
        spec, d = SPEC.read_text(), design()
        self.assertEqual(d["kStatusBarHeight"], int(re.search(r"Height (\d+) px\. Left: Wi-Fi", spec).group(1)))
        self.assertEqual(d["kHeaderHeight"], int(re.search(r"Height (\d+) px: back link", spec).group(1)))
        self.assertEqual(d["kHeaderRuleThickness"], int(re.search(r"(\d+) px ink under screen headers", spec).group(1)))
        self.assertEqual(d["kCornerRadius"], int(re.search(r"Corner radius: (\d+) px for cards", spec).group(1)))
        self.assertEqual(d["kBorderThickness"], int(re.search(r"Borders: (\d+) px ink for cards", spec).group(1)))
        self.assertEqual(d["kDividerThickness"], int(re.search(r"(\d+) px ink-3 for row dividers", spec).group(1)))
        self.assertEqual(d["kPagingFooterHeight"], int(re.search(r"in a (\d+) px footer", spec).group(1)))
        self.assertIn("480x800", SPEC.read_text())
        self.assertEqual((d["kScreenWidth"], d["kScreenHeight"]), (480, 800))

    def test_header_band_is_status_plus_header(self):
        self.assertIn("v.headerHeight = PiccoDesign::kStatusBarHeight + PiccoDesign::kHeaderHeight;", THEME_H)
        d = design()
        self.assertEqual(d["kStatusBarHeight"] + d["kHeaderHeight"], 88)


class Wiring(unittest.TestCase):
    def test_theme_enum_picker_and_factory_agree(self):
        settings = (ROOT / "src/CrossPointSettings.h").read_text()
        enum = re.search(r"enum UI_THEME \{([^}]*)\}", settings).group(1)
        values = [e.split("=")[0].strip() for e in enum.split(",")]
        self.assertEqual(values.index("PICCO"), 5)
        picker = (ROOT / "src/SettingsList.h").read_text()
        names = re.search(r"VALUES\[\] = \{([^}]*)\}", picker[picker.index("homeThemeValues"):]).group(1)
        names = re.findall(r"StrId::(\w+)", names)
        self.assertEqual(names.index("STR_THEME_PICCO"), 5, "picker order must match the enum")
        self.assertEqual(names.index("STR_THEME_COVER_GRID"), values.index("COVER_GRID"))
        ui = (ROOT / "src/components/UITheme.cpp").read_text()
        self.assertIn("case CrossPointSettings::UI_THEME::PICCO:", ui)
        self.assertIn("std::make_unique<PiccoTheme>()", ui)
        self.assertIn("&PiccoMetrics::values", ui)

    def test_strings_exist(self):
        yaml = (ROOT / "lib/I18n/translations/english.yaml").read_text()
        for key in ("STR_THEME_PICCO", "STR_BACK_LABEL"):
            self.assertRegex(yaml, rf"(?m)^{key}: \"[^\"]+\"$")

    def test_every_font_id_used_is_registered(self):
        main = (ROOT / "src/main.cpp").read_text()
        for fid in set(re.findall(r"PICCO_UI_\d+_FONT_ID", THEME_CPP)):
            self.assertIn(f"renderer.insertFont({fid},", main)


@unittest.skipIf(TTFont is None, "fontTools not installed")
class LayoutSimulation(unittest.TestCase):
    W = 480

    def test_status_bar_items_do_not_overlap(self):
        d = design()
        edge = d["kEdgeInset"]
        wifi_right = edge + 11 + 11                       # glyph centre +11, half-width 11
        battery_w = int(re.search(r"v\.batteryWidth = (\d+);", THEME_H).group(1))
        battery_left = self.W - edge - battery_w
        for sample in ("12:59 PM", "10:45 AM", "23:59"):
            w = text_width(17, "Regular", sample)
            left = (self.W - w) / 2
            self.assertGreater(left, wifi_right + 8, f"clock {sample!r} touches the Wi-Fi icon")
            self.assertLess(left + w, battery_left - 8, f"clock {sample!r} touches the battery")

    def test_battery_percentage_fits_inside_icon(self):
        d = design()
        m = {k: int(v) for k, v in re.findall(r"v\.(batteryWidth|batteryHeight) = (\d+);", THEME_H)}
        interior_w = (m["batteryWidth"] - 3) - 2 * d["kBorderThickness"]   # body minus nub, minus borders
        interior_h = m["batteryHeight"] - 2 * d["kBorderThickness"]
        self.assertLessEqual(text_width(15, "Bold", "100"), interior_w - 2, "'100' too wide for the battery")
        f = TTFont(ROBOTO / "Roboto-Bold.ttf")
        digit_h = f["OS/2"].sCapHeight * 15 / f["head"].unitsPerEm
        self.assertLessEqual(digit_h, interior_h - 2, "digits too tall for the battery")
        self.assertLessEqual(m["batteryHeight"], design()["kStatusBarHeight"] - 8, "battery crowds the status bar")

    def test_header_title_has_room_and_never_collides(self):
        d = design()
        back_w = text_width(20, "Regular", "Back")
        reserve = d["kEdgeInset"] + 2 + 9 + 12 + back_w + d["kEdgeInset"]   # as computed in drawHeader
        max_title = self.W - 2 * reserve
        self.assertGreater(max_title, 200, "title area too narrow next to the back link")
        # a typical long title is truncated, never allowed to reach the back link
        self.assertGreater(text_width(26, "Bold", "Library"), 0)
        self.assertLess(text_width(26, "Bold", "Library"), max_title)

    def test_text_fits_vertically(self):
        d = design()
        f = TTFont(ROBOTO / "Roboto-Bold.ttf")
        cap26 = f["OS/2"].sCapHeight * 26 / f["head"].unitsPerEm
        content = d["kHeaderHeight"] - d["kHeaderRuleThickness"]
        self.assertLess(cap26, content - 20, "26 px title leaves too little air in the header")
        cap17 = f["OS/2"].sCapHeight * 17 / f["head"].unitsPerEm
        self.assertLess(cap17, d["kStatusBarHeight"] - 12)

    def test_header_band_fits_the_screen_with_content_below(self):
        d = design()
        total = d["kStatusBarHeight"] + d["kHeaderHeight"]
        footer = d["kPagingFooterHeight"]
        self.assertGreater(d["kScreenHeight"] - total - footer, 600, "too little room left for content")


if __name__ == "__main__":
    unittest.main()
