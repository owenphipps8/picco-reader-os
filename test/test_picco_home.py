"""Validate the Picco Home screen against the real design assets: the measured
02_home.png mockup, the prototype CSS, the generated dock icons, Roboto metrics,
and the wiring into HomeActivity."""

import re
import unittest
from pathlib import Path

try:
    import numpy as np
    from PIL import Image
except ImportError:  # pragma: no cover
    np = Image = None
try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
DESIGN = ROOT.parent / "design"
MOCK = DESIGN / "screenshots" / "02_home.png"
PROTO = DESIGN / "prototype.html"
HOME_H = (ROOT / "src/components/themes/picco/PiccoHome.h").read_text()
HOME_CPP = (ROOT / "src/components/themes/picco/PiccoHome.cpp").read_text()
ACT_CPP = (ROOT / "src/activities/home/HomeActivity.cpp").read_text()
ACT_H = (ROOT / "src/activities/home/HomeActivity.h").read_text()
ICONS_H = (ROOT / "src/components/icons/piccoDockIcons.h").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
BUILT_SIZES = {15, 17, 18, 20, 26}


def const(name):
    if name == "kDockColumnWidth":  # declared as an expression: kScreenWidth / kDockCount
        assert "kDockColumnWidth = kScreenWidth / kDockCount;" in HOME_H
        return const("kScreenWidth") // const("kDockCount")
    return int(re.search(rf"constexpr int {name} = (\d+);", HOME_H).group(1))


def string_value(key):
    return re.search(rf'^{key}: "([^"]*)"', ENGLISH, re.M).group(1)


def runs(mask):
    out, start = [], None
    for i, v in enumerate(mask):
        if v and start is None:
            start = i
        if not v and start is not None:
            out.append((start, i - 1))
            start = None
    if start is not None:
        out.append((start, len(mask) - 1))
    return out


def width(px, style, text):
    f = TTFont(ROBOTO / f"Roboto-{style}.ttf")
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


def decode_icon(name):
    m = re.search(rf"icon_{name}_48_bits\[\] = \{{(.*?)\}};", ICONS_H, re.S)
    data = bytes(int(b, 16) for b in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1)))
    return data


@unittest.skipUnless(MOCK.is_file() and np is not None, "02_home.png or numpy/Pillow missing")
class MatchesMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ink = np.array(Image.open(MOCK).convert("L")) < 128
        cls.dark = np.array(Image.open(MOCK).convert("L")) < 160

    def test_screen_size(self):
        self.assertEqual(self.ink.shape, (const("kScreenHeight"), const("kScreenWidth")))

    def test_card_box(self):
        band = self.ink[60:290]
        ys = [i + 60 for i, v in enumerate(band.any(axis=1)) if v]
        xs = np.where(band.any(axis=0))[0]
        self.assertEqual(ys[0], const("kCardY"))
        self.assertEqual(ys[-1], const("kCardY") + const("kCardHeight") - 1)
        self.assertEqual(xs.min(), const("kInsetX"))
        self.assertEqual(xs.max(), const("kInsetX") + const("kCardWidth") - 1)

    def test_card_text_rows_and_button(self):
        region = self.dark[70:280, const("kTextX"):440]
        found = [(a + 70, b + 70) for a, b in runs(region.any(axis=1))]
        self.assertEqual(len(found), 5, found)
        (h1, h2, sub, title, button) = found
        cap_center = lambda a, cap: a + cap / 2  # a is the cap top
        # Mockup heading is 28 px (cap 19.9); ours is 26 px. Centers must agree within 2 px.
        self.assertAlmostEqual(cap_center(h1[0], 19.9), const("kHeadingCenterY1"), delta=2)
        self.assertAlmostEqual(cap_center(h2[0], 19.9), const("kHeadingCenterY2"), delta=2)
        self.assertAlmostEqual(cap_center(sub[0], 11.7), const("kSubCenterY"), delta=2)
        self.assertAlmostEqual(cap_center(title[0], 10.7), const("kTitleCenterY"), delta=2)
        self.assertEqual(button[0], const("kButtonY"))
        self.assertEqual(button[1] - button[0] + 1, const("kButtonHeight"))

    def test_button_width_matches_with_continue_label(self):
        region = self.dark[219:265, const("kTextX"):440]
        xs = np.where(region.any(axis=0))[0]
        mock_width = xs.max() - xs.min() + 1
        ours = round(width(20, "Regular", string_value("STR_PICCO_CONTINUE"))) + 2 * const("kButtonPadX")
        self.assertAlmostEqual(mock_width, ours, delta=3)

    def test_rules_and_activity_rows(self):
        rows = [(a, b) for a, b in runs(self.ink[:, 20:460].any(axis=1))]
        by_start = {a: b for a, b in rows}
        self.assertIn(const("kRuleY"), by_start)
        self.assertEqual(by_start[const("kRuleY")] - const("kRuleY") + 1, const("kRuleThickness"))
        self.assertIn(const("kDockRuleY"), by_start)
        lines = [a for a, b in rows if 395 <= a <= 480]
        self.assertEqual(len(lines), 3)
        self.assertEqual(lines[1] - lines[0], const("kActivityLinePitch"))
        self.assertEqual(lines[2] - lines[1], const("kActivityLinePitch"))
        cap_center = lines[0] + 14.2 / 2
        self.assertAlmostEqual(cap_center, const("kActivityLineCenterY"), delta=1.5)
        heading = [a for a, b in rows if 350 <= a <= 385][0]
        self.assertAlmostEqual(heading + 15 / 2, const("kActivityHeadingCenterY"), delta=2)

    def test_dock_icons_and_labels(self):
        icon_band = self.ink[705:765, :]
        ys = [i + 705 for i, v in enumerate(icon_band.any(axis=1)) if v]
        mock_center = (ys[0] + ys[-1]) / 2
        ours = const("kDockIconY") + const("kDockIconSize") / 2
        self.assertAlmostEqual(mock_center, ours, delta=2)
        label_top = [a for a, b in runs(self.ink[766:800, :].any(axis=1))][0] + 766
        self.assertAlmostEqual(label_top + 11.4 / 2, const("kDockLabelCenterY"), delta=2)

    def test_dock_columns_are_equal_fifths(self):
        self.assertEqual(const("kDockColumnWidth"), 96)
        groups = runs(self.ink[715:758, :].any(axis=0))
        centers = []
        merged = []
        for g in groups:  # merge neighbours closer than 12 px into one icon
            if merged and g[0] - merged[-1][1] < 12:
                merged[-1] = (merged[-1][0], g[1])
            else:
                merged.append(g)
        centers = [(a + b) / 2 for a, b in merged]
        self.assertEqual(len(centers), 5)
        for i, c in enumerate(centers):
            self.assertAlmostEqual(c, i * 96 + 48, delta=6, msg=f"dock icon {i}")


@unittest.skipUnless(PROTO.is_file(), "design/prototype.html missing")
class MatchesPrototype(unittest.TestCase):
    def test_cover_and_card_geometry(self):
        src = PROTO.read_text()
        self.assertIn("cover(b,128,180)", src)
        self.assertEqual((const("kCoverWidth"), const("kCoverHeight")), (128, 180))
        self.assertIn("gap:18px;padding:18px", src)
        self.assertEqual(const("kTextX") - (const("kCoverX") + const("kCoverWidth")), 18)
        self.assertIn("min-height:46px", src)
        self.assertEqual(const("kButtonHeight"), 46)

    def test_dock_order_and_labels(self):
        src = PROTO.read_text()
        dock = re.search(r'<div class="dock">\n(.*?)\n </div>', src.replace("`", "\n").replace('<div class="dock">', '<div class="dock">\n'), re.S)
        labels = re.findall(r"\)\}([A-Za-z]+)</div>", src[src.index('<div class="dock">'):])
        self.assertEqual(labels[:5], ["Library", "Folder", "Sync", "Apps", "Settings"])
        ours = [string_value("STR_LIBRARY"), string_value("STR_PICCO_FOLDER"), string_value("STR_PICCO_SYNC"),
                string_value("STR_PICCO_APPS"), string_value("STR_SETTINGS_TITLE")]
        # The owner chose "Plugins" over the mockup's "Apps": the button opens the plugin system, and the real Apps
        # launcher is a later phase. Every other label still matches the prototype.
        self.assertEqual(ours, labels[:3] + ["Plugins"] + labels[4:5])


class Assets(unittest.TestCase):
    def test_dock_icons_decode_and_have_ink(self):
        names = ["dock_library", "dock_folder", "dock_sync", "dock_apps", "dock_settings"]
        for name in names:
            data = decode_icon(name)
            self.assertEqual(len(data), 48 * 6, name)  # 48 rows of 6 bytes
            ink = sum(8 - bin(b).count("1") for b in data)
            self.assertGreater(ink, 150, f"{name} has almost no ink")
            self.assertLess(ink, 1000, f"{name} is mostly ink")
            rows = [r for r in range(48) if any(b != 0xFF for b in data[r * 6:(r + 1) * 6])]
            self.assertGreaterEqual(rows[0], 0)
            self.assertLess(rows[-1], 48)

    def test_icons_are_the_ones_the_draw_code_uses(self):
        for name in ("library", "folder", "sync", "apps", "settings"):
            self.assertIn(f"icon_dock_{name}_48", HOME_CPP)
            self.assertIn(f"icon_dock_{name}_48 =", ICONS_H)

    def test_manifest_uses_lucide_names_that_exist(self):
        manifest = (ROOT / "src/components/icons/piccoDockIcons.manifest").read_text()
        svgdir = ROOT / "freeink-sdk/libs/assets/Icons/lucide/icons"
        if not svgdir.is_dir():
            self.skipTest("freeink-sdk submodule not checked out")
        for line in manifest.splitlines():
            if "=" in line and not line.startswith("#"):
                self.assertTrue((svgdir / f"{line.split('=')[1].strip()}.svg").is_file(), line)


class Layout(unittest.TestCase):
    def test_sizes_used_are_built(self):
        used = {int(m) for m in re.findall(r"PICCO_UI_(\d+)_FONT_ID", HOME_CPP)}
        self.assertTrue(used <= BUILT_SIZES, used - BUILT_SIZES)

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_text_fits(self):
        col = const("kTextRight") - const("kTextX")
        self.assertLessEqual(width(26, "Bold", "Currently"), col)
        self.assertLessEqual(width(26, "Bold", "Reading"), col)
        self.assertLessEqual(width(17, "Regular", "100% Read"), col)
        for key in ("STR_LIBRARY", "STR_PICCO_FOLDER", "STR_PICCO_SYNC", "STR_PICCO_APPS", "STR_SETTINGS_TITLE"):
            self.assertLess(width(17, "Regular", string_value(key)), const("kDockColumnWidth") - 8, key)
        for key in ("STR_PICCO_CONTINUE", "STR_PICCO_OPEN_LIBRARY"):
            button = width(20, "Regular", string_value(key)) + 2 * const("kButtonPadX")
            self.assertLessEqual(const("kTextX") + button, const("kTextRight"), key)
        self.assertLessEqual(width(20, "Bold", string_value("STR_PICCO_LIBRARY_ACTIVITY")), const("kCardWidth"))
        self.assertLessEqual(width(20, "Regular", string_value("STR_PICCO_KOREADER_SYNC_ON")), const("kCardWidth"))

    def test_vertical_order_has_no_overlap(self):
        self.assertLess(const("kCardY") + const("kCardHeight"), const("kRuleY"))
        self.assertLess(const("kRuleY") + const("kRuleThickness"), const("kActivityHeadingCenterY") - 10)
        last_line = const("kActivityLineCenterY") + 2 * const("kActivityLinePitch")
        self.assertLess(last_line + 10, const("kDockRuleY"))
        self.assertLess(const("kDockIconY") + const("kDockIconSize"), const("kDockLabelCenterY") - 6)
        self.assertLessEqual(const("kDockLabelCenterY") + 12, const("kScreenHeight"))
        self.assertLess(const("kButtonY") + const("kButtonHeight"), const("kCardY") + const("kCardHeight"))
        self.assertEqual(const("kCoverY") + const("kCoverHeight"), const("kButtonY") + const("kButtonHeight"))

    def test_status_strip_height_is_what_home_passes(self):
        theme_h = (ROOT / "src/components/themes/picco/PiccoTheme.h").read_text()
        status = int(re.search(r"kStatusBarHeight = (\d+)", theme_h).group(1))
        self.assertLess(status, const("kCardY"))
        self.assertIn("PiccoDesign::kStatusBarHeight", ACT_CPP)


class Wiring(unittest.TestCase):
    def test_strings_exist(self):
        for key in re.findall(r"tr\((STR_\w+)\)", HOME_CPP):
            self.assertRegex(ENGLISH, rf"(?m)^{key}:", key)

    def test_item_order_matches_dock(self):
        enum = re.search(r"enum Item : int \{([^}]*)\}", HOME_H).group(1)
        names = [n.split("=")[0].strip() for n in enum.split(",")]
        # The card, then the three previous-book covers (selectable only when shown), then the dock left to right.
        self.assertEqual(names, ["ITEM_PRIMARY", "ITEM_RECENT_0", "ITEM_RECENT_1", "ITEM_RECENT_2", "ITEM_LIBRARY",
                                 "ITEM_FOLDER", "ITEM_SYNC", "ITEM_APPS", "ITEM_SETTINGS", "ITEM_COUNT"])

    def test_home_activity_routes_picco_to_its_own_path(self):
        self.assertIn("piccoHome = SETTINGS.uiTheme == CrossPointSettings::PICCO;", ACT_CPP)
        self.assertRegex(ACT_CPP, r"void HomeActivity::loop\(\) \{\s*if \(piccoHome\) \{\s*loopPicco\(\);")
        self.assertRegex(ACT_CPP, r"void HomeActivity::render\(RenderLock&&\) \{\s*if \(piccoHome\) \{\s*renderPicco\(\);")
        for decl in ("void loopPicco();", "void renderPicco();", "void activatePiccoItem(int item);", "bool piccoHome = false;"):
            self.assertIn(decl, ACT_H)

    def test_every_dock_target_is_wired(self):
        body = ACT_CPP[ACT_CPP.index("void HomeActivity::activatePiccoItem"):]
        body = body[:body.index("\n}\n")]
        for item, call in (("LIBRARY", "onLibraryOpen"), ("FOLDER", "onFileBrowserOpen"), ("SYNC", "onFileTransferOpen"),
                           ("APPS", "onPluginsOpen"), ("SETTINGS", "onSettingsOpen")):
            self.assertRegex(body, rf"case PiccoHome::ITEM_{item}:[\s\S]*?{call}\(\)", item)

    def test_apps_button_is_never_a_dead_end(self):
        body = ACT_CPP[ACT_CPP.index("void HomeActivity::activatePiccoItem"):]
        body = body[:body.index("\n}\n")]
        apps = body[body.index("case PiccoHome::ITEM_APPS:"):body.index("case PiccoHome::ITEM_SETTINGS:")]
        self.assertNotIn("if (", apps, "Apps must open its screen unconditionally")
        self.assertIn("onPluginsOpen();", apps)

    def test_dock_touch_geometry_matches_drawn_dock(self):
        self.assertIn("PiccoHome::kDockColumnWidth, PiccoHome::kDockCount", ACT_CPP)
        self.assertIn("PiccoHome::kDockRuleY, PiccoHome::kScreenHeight", ACT_CPP)
        self.assertIn("kDockColumnWidth = kScreenWidth / kDockCount", HOME_H)


if __name__ == "__main__":
    unittest.main()
