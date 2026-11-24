"""Validate the Picco list-font mapping and back-label rule against the real
sources: design/DESIGN_SPEC.md section 3.2, the activity constructors, the
English strings, and Roboto metrics."""

import re
import unittest
from pathlib import Path

try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
SPEC = ROOT.parent / "design" / "DESIGN_SPEC.md"
UISCALE = (ROOT / "src/components/UIScale.h").read_text()
THEME_CPP = (ROOT / "src/components/themes/picco/PiccoTheme.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"


def spec_sizes():
    """Typography table rows from spec 3.2 as {role: px}."""
    text = SPEC.read_text()
    section = text[text.index("### 3.2 Typography"):text.index("### 3.3")]
    rows = {}
    for m in re.finditer(r"^\| ([^|]+) \| UI sans[^|]* \| (\d+) \|", section, re.M):
        rows[m.group(1).strip()] = int(m.group(2))
    return rows


def string_value(key):
    return re.search(rf'^{key}: "([^"]*)"', ENGLISH, re.M).group(1)


class ListFonts(unittest.TestCase):
    def picco_block(self):
        m = re.search(r"if \(SETTINGS\.uiTheme == CrossPointSettings::UI_THEME::PICCO\) \{(.*?)\n  \}", UISCALE, re.S)
        self.assertIsNotNone(m, "uiScaleSpec has no Picco branch")
        return m.group(1)

    @unittest.skipUnless(SPEC.is_file(), "design/DESIGN_SPEC.md not next to the firmware repo")
    def test_picco_list_fonts_match_spec_typography(self):
        rows, block = spec_sizes(), self.picco_block()
        for field, role in (("smallFontId", "Row value / secondary"), ("bodyFontId", "Row label"),
                            ("titleFontId", "Screen title")):
            used = int(re.search(rf"spec\.{field} = PICCO_UI_(\d+)_FONT_ID", block).group(1))
            self.assertEqual(used, rows[role], f"{field} should be the spec's {role} size")

    def test_other_themes_keep_ubuntu_fonts(self):
        tail = UISCALE.split("return spec;\n  }", 1)[1]
        for field, font in (("smallFontId", "UI_10"), ("bodyFontId", "UI_12"), ("titleFontId", "UI_12")):
            self.assertRegex(tail, rf"spec\.{field} = {font}_FONT_ID")

    def test_picco_ids_are_registered(self):
        main = (ROOT / "src/main.cpp").read_text()
        for px in (17, 20, 26):
            self.assertIn(f"PICCO_UI_{px}_FONT_ID", main)


class BackLabel(unittest.TestCase):
    def table(self):
        body = THEME_CPP[THEME_CPP.index("const char* backLabelFor()"):]
        body = body[:body.index("\n}\n")]
        return dict(re.findall(r'name == "(\w+)"\) return tr\((STR_\w+)\)', body)) | {
            n: s for n, s in re.findall(r'name == "(\w+)" \|\| name == "\w+"\) return tr\((STR_\w+)\)', body)}

    def test_every_table_name_is_a_real_activity(self):
        names = set()
        for f in (ROOT / "src/activities").rglob("*"):
            if f.suffix in (".cpp", ".h"):
                names |= set(re.findall(r'Activity\("(\w+)"', f.read_text()))
        body = THEME_CPP[THEME_CPP.index("const char* backLabelFor()"):]
        body = body[:body.index("\n}\n")]
        for n in re.findall(r'"(\w+)"', body):
            self.assertIn(n, names, f"back-label table names a screen that does not exist: {n}")

    def test_table_strings_exist_and_have_no_chevron(self):
        body = THEME_CPP[THEME_CPP.index("const char* backLabelFor()"):]
        body = body[:body.index("\n}\n")]
        keys = set(re.findall(r"tr\((STR_\w+)\)", body))
        self.assertTrue({"STR_HOME_SHORTCUT", "STR_SETTINGS_TITLE", "STR_LIBRARY", "STR_BACK_LABEL"} <= keys)
        for k in keys:
            self.assertNotIn("«", string_value(k), f"{k} carries its own chevron; the theme draws one")

    def test_empty_stack_means_home_and_accessor_exists(self):
        self.assertRegex(THEME_CPP, r"parent == nullptr\) \{\s*return tr\(STR_HOME_SHORTCUT\)")
        self.assertIn("const Activity* parentActivity() const;", (ROOT / "src/activities/ActivityManager.h").read_text())
        self.assertIn("ActivityManager::parentActivity() const", (ROOT / "src/activities/ActivityManager.cpp").read_text())
        self.assertIn("getName() const", (ROOT / "src/activities/Activity.h").read_text())

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_longest_label_leaves_room_for_title(self):
        def width(px, style, text):
            f = TTFont(ROBOTO / f"Roboto-{style}.ttf")
            cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
            return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm
        labels = [string_value(k) for k in ("STR_HOME_SHORTCUT", "STR_SETTINGS_TITLE", "STR_LIBRARY",
                                            "STR_BROWSE_FILES", "STR_PLUGINS", "STR_BACK_LABEL")]
        longest = max(labels, key=lambda t: width(20, "Regular", t))
        reserve = 16 + 2 + 9 + 12 + width(20, "Regular", longest) + 16  # inset, chevron, gap, label, inset
        room = 480 - 2 * reserve  # title is centered, so both sides must clear the leading reserve
        title_width = width(26, "Bold", "Library")
        self.assertGreater(room, title_width, f"'{longest}' leaves {room:.0f}px; 'Library' needs {title_width:.0f}px")


if __name__ == "__main__":
    unittest.main()
