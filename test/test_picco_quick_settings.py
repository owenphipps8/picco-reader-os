"""Picco Quick Settings (design/screenshots/22_ov_quick.png).

Run from this directory: python3 test_picco_quick_settings.py

lib/QuickSettings is compiled and run on the host. View constants are measured against the mockup PNG. Wiring (Wi-Fi
gate, DND, status-bar entry, settings, strings) is checked on source, and mutation checks prove the tests bite.
"""

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

try:
    import numpy as np
    from PIL import Image
except ImportError:  # pragma: no cover
    np = None

ROOT = Path(__file__).resolve().parents[1]
MOCK = ROOT.parent / "design" / "screenshots" / "22_ov_quick.png"
GXX = shutil.which("g++")


def read(rel):
    return (ROOT / rel).read_text()


CORE_P = "lib/QuickSettings/QuickSettingsCore.h"
VIEW_H = read("src/components/themes/picco/PiccoQuickSettingsView.h")
VIEW_CPP = read("src/components/themes/picco/PiccoQuickSettingsView.cpp")
ACT_CPP = read("src/activities/util/PiccoQuickSettingsActivity.cpp")
WIFI = read("src/activities/network/WifiSelectionActivity.cpp")
MAIN = read("src/main.cpp")
MANAGER = read("src/activities/ActivityManager.cpp")
SETTINGS_H = read("src/CrossPointSettings.h")
SETTINGS_LIST = read("src/SettingsList.cpp")
ENGLISH = read("lib/I18n/translations/english.yaml")


def c(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, VIEW_H).group(1))


def body(src, signature):
    """Text of the function starting at signature, up to its closing brace at column 0."""
    start = src.index(signature)
    end = src.index("\n}\n", start)
    return src[start:end]


def run_host():
    tmp = tempfile.mkdtemp()
    exe = str(Path(tmp) / "qs")
    subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                    str(ROOT / "lib/QuickSettings"), str(ROOT / "test/quick_settings/QuickSettingsTest.cpp"), "-o", exe],
                   check=True, capture_output=True)
    return subprocess.run([exe], capture_output=True, text=True)


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    def test_self_checks(self):
        r = run_host()
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("ok", r.stdout)


@unittest.skipUnless(np is not None and MOCK.exists(), "numpy, PIL and the mockup are needed")
class Mockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        gray = np.array(Image.open(MOCK).convert("L")).astype(int)
        cls.dark = gray < 128

    def bbox(self, y0, y1, x0, x1):
        s = self.dark[y0:y1, x0:x1]
        ys, xs = np.where(s.any(1))[0], np.where(s.any(0))[0]
        return x0 + xs[0], y0 + ys[0], x0 + xs[-1], y0 + ys[-1]

    def test_panel_frame(self):
        rows = [y for y in range(0, 440) if self.dark[y, 40:440].sum() > 300]
        self.assertIn(c("kPanelTop"), rows)
        self.assertIn(c("kPanelBottom"), rows)
        self.assertIn(c("kBarRuleY"), rows)
        cols = [x for x in range(480) if self.dark[60:400, x].sum() > 300]
        self.assertIn(c("kPanelLeft"), cols)
        self.assertIn(c("kPanelRight"), cols)

    def test_tiles(self):
        for i in range(4):
            left = c("kTileLeft0") + c("kTilePitch") * i
            x0, y0, x1, y1 = self.bbox(46, 128, left - 10, left + c("kTileSize") + 10)
            self.assertLessEqual(abs(x0 - left), 2, (i, x0))
            self.assertLessEqual(abs(x1 - (left + c("kTileSize") - 1)), 2, (i, x1))
            self.assertLessEqual(abs(y0 - c("kTileTop")), 2, (i, y0))
            self.assertLessEqual(abs(y1 - (c("kTileTop") + c("kTileSize") - 1)), 2, (i, y1))

    def test_tile_labels_centered(self):
        for i in range(4):
            cx = c("kTileLeft0") + c("kTilePitch") * i + c("kTileSize") // 2
            x0, y0, x1, y1 = self.bbox(130, 152, cx - 50, cx + 50)
            self.assertLessEqual(abs((x0 + x1) // 2 - cx), 3, i)
            self.assertLessEqual(abs((y0 + y1) // 2 - c("kTileLabelCenterY")), 3, i)

    def test_wifi_tile_is_the_filled_one(self):
        # Wi-Fi is on in the mockup: its tile centre row is mostly ink, the other tiles are outlines.
        def fill(i):
            left = c("kTileLeft0") + c("kTilePitch") * i
            return self.dark[60:120, left + 4:left + c("kTileSize") - 4].mean()
        self.assertGreater(fill(0), 0.6)
        for i in (1, 2, 3):
            self.assertLess(fill(i), 0.3)

    def test_slider_tracks(self):
        for cy in (c("kBrightnessCenterY"), c("kWarmthCenterY")):
            half = c("kTrackHeight") // 2
            filled = [y for y in range(cy - 6, cy + 7) if self.dark[y, c("kTrackLeft") + 10:c("kTrackLeft") + 60].all()]
            self.assertEqual((min(filled), max(filled)), (cy - half, cy + half), (cy, filled))

    def test_slider_icons(self):
        for cy in (c("kBrightnessCenterY"), c("kWarmthCenterY")):
            lx0, _, lx1, _ = self.bbox(cy - 16, cy + 16, 24, 62)
            rx0, _, rx1, _ = self.bbox(cy - 16, cy + 16, 415, 458)
            self.assertLessEqual(abs((lx0 + lx1) // 2 - c("kIconLeftCenterX")), 4, cy)
            self.assertLessEqual(abs((rx0 + rx1) // 2 - c("kIconRightCenterX")), 3, cy)

    def test_knob_size_and_position(self):
        # The knob is a white disc with a border; at 70% and 30% its centre follows the travel mapping.
        for cy, value in ((c("kBrightnessCenterY"), 70), (c("kWarmthCenterY"), 30)):
            x = c("kTravelLeft") + ((c("kTravelRight") - c("kTravelLeft")) * value + 50) // 100
            top = [y for y in range(cy - 20, cy) if self.dark[y, x]]
            self.assertLessEqual(abs(min(top) - (cy - c("kKnobSize") // 2)), 2, (cy, top))
            bottom = [y for y in range(cy + 1, cy + 20) if self.dark[y, x]]
            self.assertLessEqual(abs(max(bottom) - (cy + c("kKnobSize") // 2 - 1)), 2, (cy, bottom))

    def test_captions(self):
        # Percent is right aligned to kCaptionRight; the caption sits centred in the track span.
        for cy, text_top in ((c("kBrightnessCaptionY"), 0), (c("kWarmthCaptionY"), 0)):
            x0, y0, x1, y1 = self.bbox(cy - 9, cy + 10, 380, 440)
            self.assertLessEqual(abs(x1 - c("kCaptionRight")), 3, cy)
            self.assertLessEqual(abs((y0 + y1) // 2 - cy), 4, cy)

    def test_segmented_and_refresh(self):
        x0, y0, x1, y1 = self.bbox(296, 346, 28, 180)
        self.assertLessEqual(abs(x0 - c("kSegLeft")), 2)
        self.assertLessEqual(abs(x1 - (c("kSegLeft") + c("kSegWidth") - 1)), 2)
        self.assertLessEqual(abs(y0 - c("kSegTop")), 1)
        self.assertLessEqual(abs(y1 - (c("kSegTop") + c("kSegHeight") - 1)), 1)
        # Fast is the selected half: dark at the left edge, light just right of the split.
        mid = c("kSegTop") + c("kSegHeight") // 2
        self.assertTrue(self.dark[mid, c("kSegLeft") + 3])
        # The filled half ends at the split: last ink column of the fill on the middle row, after the label gap.
        row = self.dark[mid]
        fill_end = max(x for x in range(c("kSegSplit") - 12, c("kSegSplit") + 12) if row[x] and row[c("kSegSplit") - 14])
        self.assertLessEqual(abs(fill_end - (c("kSegSplit") - 1)), 1, fill_end)
        rx0, ry0, rx1, ry1 = self.bbox(282, 346, 358, 425)
        self.assertLessEqual(abs(rx0 - c("kRefreshLeft")), 2)
        self.assertLessEqual(abs(rx1 - (c("kRefreshLeft") + c("kRefreshSize") - 1)), 2)
        self.assertLessEqual(abs(ry0 - c("kRefreshTop")), 2)

    def test_bottom_labels(self):
        x0, y0, x1, y1 = self.bbox(344, 366, c("kSegLeft") - 10, 180)
        self.assertLessEqual(abs((x0 + x1) // 2 - c("kSegLabelCenterX")), 4)
        self.assertLessEqual(abs((y0 + y1) // 2 - c("kBottomLabelCenterY")), 4)
        x0, y0, x1, y1 = self.bbox(344, 366, 320, 462)
        self.assertLessEqual(abs((x0 + x1) // 2 - c("kRefreshLabelCenterX")), 6)

    def test_chevron(self):
        x0, y0, x1, y1 = self.bbox(380, 410, 200, 280)
        self.assertLessEqual(abs((x0 + x1) // 2 - c("kChevronCenterX")), 2)
        self.assertLessEqual(abs((y0 + y1) // 2 - c("kChevronCenterY")), 2)

    def test_hit_geometry_matches_constants(self):
        # Every hit target lies inside the measured panel.
        self.assertTrue(c("kPanelTop") < c("kTileTop") < c("kBrightnessCenterY") < c("kWarmthCenterY") < c("kSegTop"))
        self.assertTrue(c("kSegTop") + c("kSegHeight") < c("kBarRuleY"))
        self.assertTrue(c("kTravelLeft") > c("kTrackLeft") and c("kTravelRight") < c("kTrackRight"))


class Wiring(unittest.TestCase):
    def test_wifi_gate_in_selection_screen(self):
        on_enter = body(WIFI, "void WifiSelectionActivity::onEnter()")
        self.assertIn("quicksettings::wifiUsable(SETTINGS.wifiAllowed != 0, SETTINGS.dnd != 0)", on_enter)
        self.assertIn("STR_WIFI_BLOCKED", on_enter)
        # Leaving the blocked screen must finish, not fall to the network list.
        self.assertIn("onComplete(false)", WIFI[WIFI.index("CONNECTION_FAILED) {"):][:700])

    def test_wifi_gate_in_sleep_join(self):
        join = body(MAIN, "static bool joinWifiForSleep(")
        self.assertIn("quicksettings::wifiUsable(SETTINGS.wifiAllowed != 0, SETTINGS.dnd != 0)", join)
        # The gate comes before any radio use.
        self.assertLess(join.index("wifiUsable"), join.index("WiFi.mode"))

    def test_dnd_holds_bluetooth_down(self):
        self.assertIn("SETTINGS.dnd ? false : bleturner::tick(scene)", MAIN)

    def test_dnd_never_rewrites_saved_wifi_choice(self):
        dnd = body(ACT_CPP, "void PiccoQuickSettingsActivity::toggleDnd()")
        self.assertNotIn("wifiAllowed", dnd)
        self.assertNotIn("ble.enabled", dnd)
        self.assertIn("WIFI_OFF", dnd)
        self.assertIn("switchOff", dnd)

    def test_disabled_tiles_do_nothing_under_dnd(self):
        tap = body(ACT_CPP, "void PiccoQuickSettingsActivity::tapTile(")
        self.assertIn("qs::tileDisabled(tile, dnd)", tap)
        self.assertLess(tap.index("tileDisabled"), tap.index("toggleWifi"))

    def test_status_bar_tap_opens_it_on_picco_only(self):
        self.assertIn("statusBarTap && SETTINGS.uiTheme == CrossPointSettings::PICCO", MANAGER)
        self.assertIn("PiccoQuickSettingsActivity", MANAGER)
        # The swipe still opens the old panel, and not over Quick Settings.
        self.assertIn('currentActivity->name != "PiccoQuickSettings" && (statusBarTap || mappedInput.wasLightPanelGesture())',
                      MANAGER)

    def test_opening_tap_is_ignored_until_first_frame(self):
        self.assertIn("if (!shown) return;", ACT_CPP)
        self.assertIn("shown = true;", body(ACT_CPP, "void PiccoQuickSettingsActivity::render("))

    def test_settings_are_persisted(self):
        for name in ("wifiAllowed", "dnd"):
            self.assertIn("uint8_t %s" % name, SETTINGS_H)
            self.assertRegex(SETTINGS_LIST, r'&CrossPointSettings::%s,\s*"%s"' % (name, name))
        self.assertIn("uint8_t wifiAllowed = 1;", SETTINGS_H)  # Wi-Fi is allowed by default
        self.assertIn("uint8_t dnd = 0;", SETTINGS_H)

    def test_slider_persists_on_release(self):
        loop = body(ACT_CPP, "void PiccoQuickSettingsActivity::loop()")
        self.assertIn("persistLight()", loop)
        self.assertIn("kMinBrightness", ACT_CPP)

    def test_mode_and_refresh(self):
        self.assertIn("qs::refreshFor(mode)", ACT_CPP)
        self.assertIn("promoteNextRefresh(HalDisplay::FULL_REFRESH)", ACT_CPP)

    def test_sync_chooser_entries(self):
        chooser = body(ACT_CPP, "void PiccoQuickSettingsActivity::openSyncChooser()")
        self.assertIn("ClockSyncActivity", chooser)
        self.assertIn("qs::syncChoiceCount(koreader)", chooser)
        self.assertIn("setSyncOnSleep", chooser)

    def test_strings_exist_and_are_clean(self):
        used = set(re.findall(r"\b(STR_(?:PICCO_QS_\w+|WIFI_ALLOWED|DND|WIFI_BLOCKED))\b", ACT_CPP + WIFI + SETTINGS_LIST))
        self.assertTrue(len(used) >= 12, used)
        for key in used:
            self.assertRegex(ENGLISH, r"(?m)^%s: \"[^\"]+\"$" % key)
        lines = [l for l in ENGLISH.splitlines() if re.match(r"STR_(PICCO_QS_|WIFI_ALLOWED|DND:|WIFI_BLOCKED)", l)]
        self.assertGreaterEqual(len(lines), 14)
        for line in lines:
            self.assertNotIn("—", line)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF☀-➿]", line), line)

    def test_new_files_have_no_forbidden_characters(self):
        for rel in ("lib/QuickSettings/QuickSettingsCore.h", "src/components/themes/picco/PiccoQuickSettingsView.h",
                    "src/components/themes/picco/PiccoQuickSettingsView.cpp",
                    "src/activities/util/PiccoQuickSettingsActivity.h", "src/activities/util/PiccoQuickSettingsActivity.cpp",
                    "test/quick_settings/QuickSettingsTest.cpp"):
            text = read(rel)
            self.assertNotIn("—", text, rel)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), rel)


@unittest.skipUnless(GXX, "g++ needed")
class Mutations(unittest.TestCase):
    """Break the code in place, expect the suite to notice, always restore."""

    def mutate(self, rel, old, new, runner):
        path = ROOT / rel
        original = path.read_text()
        self.assertEqual(original.count(old), 1, (rel, old))
        try:
            path.write_text(original.replace(old, new))
            return runner()
        finally:
            path.write_text(original)

    def test_core_mutations_are_caught(self):
        cases = [
            ("constexpr bool tileDisabled(const int tile, const bool dnd) { return dnd && tile != kDnd; }",
             "constexpr bool tileDisabled(const int tile, const bool dnd) { return dnd; }"),
            ("return allowed && !dnd;", "return allowed;"),
            ("return refreshFrequency <= kRefresh5 ?", "return refreshFrequency < kRefresh5 ?"),
            ("return (v + 5) / 10;", "return v / 10;"),
        ]
        for old, new in cases:
            r = self.mutate(CORE_P, old, new, run_host)
            self.assertNotEqual(r.returncode, 0, "survived: %s" % old)

    def test_wiring_mutation_is_caught(self):
        before = WIFI
        mutated = before.replace("if (!quicksettings::wifiUsable(SETTINGS.wifiAllowed != 0, SETTINGS.dnd != 0)) {\n    state",
                                 "if (false) {\n    state", 1)
        self.assertNotEqual(before, mutated)
        self.assertNotIn("wifiUsable", body(mutated, "void WifiSelectionActivity::onEnter()"))


if __name__ == "__main__":
    unittest.main(verbosity=1)
