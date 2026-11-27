"""Reading page chrome (header band, progress footer, bookmark ribbon).

Run from this directory: python3 test_picco_reader.py

lib/ReaderChrome is compiled and run on the host and compared with an independent Python model. Geometry constants are
measured against design/screenshots/21_reader.png. Wiring is checked on source.
"""

import random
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
MOCK = ROOT.parent / "design" / "screenshots" / "21_reader.png"
GXX = shutil.which("g++")
CORE_H = (ROOT / "lib/ReaderChrome/ReaderChromeCore.h").read_text()
CH_H = (ROOT / "src/components/themes/picco/PiccoReaderChrome.h").read_text()
CH_CPP = (ROOT / "src/components/themes/picco/PiccoReaderChrome.cpp").read_text()
EPUB = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
SETTINGS_H = (ROOT / "src/CrossPointSettings.h").read_text()
SETTINGS_LIST = (ROOT / "src/SettingsList.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
NEW_FILES = [
    "lib/ReaderChrome/ReaderChromeCore.h", "src/components/themes/picco/PiccoReaderChrome.h",
    "src/components/themes/picco/PiccoReaderChrome.cpp", "test/reader_chrome/ReaderChromeTest.cpp",
]
W, H = 480, 800


def const(name):
    return int(re.search(r"constexpr int %s = (\d+);" % name, CORE_H).group(1))


def header_widths(avail, left, right, gap):
    room = max(0, avail - gap)
    if left + right <= room:
        return left, right
    r = min(right, max(room // 2, room - left))
    return min(left, room - r), r


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.exe = str(Path(cls.tmp) / "rc")
        subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                        str(ROOT / "lib/ReaderChrome"), str(ROOT / "test/reader_chrome/ReaderChromeTest.cpp"),
                        "-o", cls.exe], check=True)

    def test_self_checks(self):
        r = subprocess.run([self.exe], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, "OK"), r.stdout)

    def test_header_widths_match_model(self):
        rng = random.Random(7)
        cases = [(rng.randrange(0, 600), rng.randrange(0, 700), rng.randrange(0, 700), rng.choice([0, 10, 20]))
                 for _ in range(4000)]
        cases += [(444, 83, 154, 10), (418, 83, 154, 10), (444, 0, 0, 10)]
        r = subprocess.run([self.exe, "--header"], input="\n".join("%d %d %d %d" % c for c in cases),
                           capture_output=True, text=True)
        got = [tuple(map(int, line.split())) for line in r.stdout.splitlines()]
        self.assertEqual(got, [header_widths(*c) for c in cases])
        for (avail, left, right, gap), (gl, gr) in zip(cases, got):
            self.assertLessEqual(gl + gr, max(0, avail - gap) if left + right > max(0, avail - gap) else left + right)
            self.assertTrue(0 <= gl <= left and 0 <= gr <= right)


@unittest.skipIf(np is None or not MOCK.exists(), "mockup or numpy missing")
class MatchesMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.img = np.array(Image.open(MOCK).convert("L"))
        cls.dark = cls.img < 128

    def bbox(self, y0, y1, x0, x1):
        ys, xs = np.where(self.dark[y0:y1, x0:x1])
        return x0 + xs.min(), y0 + ys.min(), x0 + xs.max(), y0 + ys.max()

    def test_header_rule(self):
        rows = [y for y in range(0, 70) if self.dark[y, 40:440].mean() > 0.9]
        self.assertEqual(rows, [const("kHeaderRuleY")])
        xs = np.where(self.dark[const("kHeaderRuleY")])[0]
        self.assertEqual((xs.min(), xs.max()), (const("kSideMargin"), W - const("kSideMargin") - 1))
        self.assertEqual(const("kHeaderHeight"), const("kHeaderRuleY") + 1)

    def test_header_text_center_and_edges(self):
        # The capital T of "The Odyssey": its ink center is the header text center.
        x0, y0, x1, y1 = self.bbox(0, 36, 19, 28)
        self.assertAlmostEqual((y0 + y1) / 2, const("kHeaderCapCenterY"), delta=1.5)
        self.assertAlmostEqual(x0, const("kSideMargin"), delta=2)
        _, _, rx1, _ = self.bbox(0, 36, 240, 436)
        self.assertAlmostEqual(rx1, W - const("kSideMargin") - const("kRibbonPad"), delta=3)

    def test_ribbon(self):
        x0, y0, x1, y1 = self.bbox(0, 36, 436, 480)
        self.assertEqual((x0, y0), (W - const("kRibbonRight") - const("kRibbonWidth"), 0))
        self.assertEqual(x1, W - const("kRibbonRight") - 1)
        self.assertEqual(y1 + 1, const("kRibbonHeight"))
        self.assertEqual(const("kRibbonPad"), const("kRibbonWidth") + 8)

    def test_footer_text_and_bar(self):
        x0, y0, x1, y1 = self.bbox(750, 778, 19, 28)  # the capital P of "Page"
        self.assertAlmostEqual((y0 + y1) / 2, H - const("kFooterCapCenterFromBottom"), delta=1.5)
        px0, _, px1, _ = self.bbox(750, 778, 240, 480)
        self.assertAlmostEqual(px1, W - const("kSideMargin"), delta=3)
        rows = [y for y in range(770, 800) if self.dark[y, 30:440].mean() > 0.5]
        self.assertEqual((rows[0], rows[-1]), (H - const("kBarTopFromBottom"), H - const("kBarTopFromBottom") + const("kBarHeight") - 1))
        xs = np.where(self.dark[H - const("kBarTopFromBottom") + 3])[0]
        self.assertAlmostEqual(xs.min(), const("kSideMargin"), delta=1)
        self.assertAlmostEqual(xs.max(), W - const("kSideMargin") - 1, delta=1)

    def test_text_clears_header_and_footer(self):
        _, first, _, _ = self.bbox(95, 130, 0, 480)
        self.assertGreater(first, const("kTextTopWithHeader"))
        _, _, _, last = self.bbox(690, 745, 0, 480)
        self.assertLess(last, H - const("kFooterReserve") + 4)
        self.assertLess(H - const("kFooterReserve"), H - const("kFooterCapCenterFromBottom") - 8)


class Wiring(unittest.TestCase):
    def test_files_clean_and_balanced(self):
        for f in NEW_FILES:
            text = (ROOT / f).read_text()
            self.assertNotIn("—", text, f)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), f)
            for a, b in ("{}", "()", "[]"):
                self.assertEqual(text.count(a), text.count(b), (f, a))
            self.assertFalse(re.search(r"%\.?\d*[fg]", text), f)  # no float printf on the device
        for line in ENGLISH.splitlines():
            if line.startswith("STR_PICCO_"):
                self.assertNotIn("—", line)

    def test_chrome_follows_status_bar_settings(self):
        sb = (ROOT / "src/activities/settings/StatusBarSettingsActivity.cpp").read_text()
        # Enum values the host core hard codes.
        m = re.search(r"enum STATUS_BAR_TITLE \{([^}]*)\}", SETTINGS_H).group(1)
        vals = dict((k.strip(), int(v)) for k, v in re.findall(r"(\w+)\s*=\s*(\d+)", m))
        self.assertEqual((vals["BOOK_TITLE"], vals["CHAPTER_TITLE"], vals["HIDE_TITLE"], vals["BOTH_TITLES"]), (0, 1, 2, 3))
        # Every footer element is driven by a status bar setting, and nothing is locked in.
        for needle in ("showsTitle()", "showsProgressBar()", "sb.showTimeLeft", "sb.showChapterPageCount",
                       "sb.showBookProgressPercent", "sb.showBattery", "sb.showsClock()", "sb.progressBarMode",
                       "sb.progressBarHeightPx", "drawBatteryLeft", "minutesLeft(", "leftTextKind("):
            self.assertIn(needle, CH_CPP, needle)
        self.assertNotIn("piccoReader", CH_CPP + CH_H + EPUB)
        # The Title popup offers Both and the new toggle is a row of the status bar screen.
        self.assertIn("constexpr int TITLE_ITEMS = 4;", sb)
        self.assertIn("StrId::STR_PICCO_BOTH", sb)
        self.assertIn("ITEM_TIME_LEFT", sb)
        self.assertIn("MAX_STATUS_BAR_ITEMS = 9;", (ROOT / "src/activities/settings/StatusBarSettingsActivity.h").read_text())
        self.assertIn("StrId::STR_PICCO_BOTH}, \"statusBarTitle\"", SETTINGS_LIST)
        # Other themes and the XTC reader treat Both as the chapter.
        self.assertIn("BOTH_TITLES", EPUB)
        self.assertIn("BOTH_TITLES", (ROOT / "src/activities/reader/XtcReaderActivity.cpp").read_text())
        self.assertIn("footer.chapter = currentSpineIndex;", EPUB)

    def test_gesture_migration(self):
        cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
        m = re.search(r"if \(piccoGestureMigrated == 0\) \{(.*?)\n  \}", cpp, re.S)
        self.assertIsNotNone(m)
        body = m.group(1)
        for needle in ("pageTurnGesture = TAP_AND_SWIPE", "previousPageGesture = TAP_AND_SWIPE",
                       "touchReaderControls = TOUCH_READER_ON", "piccoGestureMigrated = 1", "needsResave = true"):
            self.assertIn(needle, body)
        self.assertIn("uint8_t piccoGestureMigrated = 0;", SETTINGS_H)
        self.assertIn('"piccoGestureMigrated"', SETTINGS_LIST)
        # Runs after the generic load loop so the flag read from the file is already in place.
        self.assertGreater(cpp.index("piccoGestureMigrated == 0"), cpp.index("touchReaderControls"))
        self.assertIn("footer.chapter = currentSpineIndex;", EPUB)

    def test_tap_and_swipe_default(self):
        self.assertIn("uint8_t pageTurnGesture = TAP_AND_SWIPE;", SETTINGS_H)
        self.assertIn("uint8_t previousPageGesture = TAP_AND_SWIPE;", SETTINGS_H)

    def test_strings_and_settings(self):
        for key in ("STR_PICCO_MIN_LEFT", "STR_PICCO_HR_MIN_LEFT", "STR_PICCO_UNDER_MIN_LEFT", "STR_PICCO_PAGE_OF", "STR_PICCO_BOTH", "STR_PICCO_TIME_LEFT"):
            self.assertRegex(ENGLISH, r"(?m)^%s: " % key)
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_MIN_LEFT: "%d min left in chapter"$')
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_HR_MIN_LEFT: "%d h %d min left in chapter"$')
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_PAGE_OF: "Page %d of %d"$')
        self.assertNotIn("STR_PICCO_READER_HEADER", ENGLISH)
        self.assertNotIn("piccoReaderHeader", SETTINGS_H + SETTINGS_LIST)
        self.assertNotIn("piccoReaderFooter", SETTINGS_H + SETTINGS_LIST)
        self.assertIn("uint8_t statusBarTimeLeft = 1;", SETTINGS_H)
        self.assertRegex(SETTINGS_LIST, r'Value\(StrId::STR_PICCO_TIME_LEFT, &CrossPointSettings::statusBarTimeLeft, \{0, 1, 1\}, "statusBarTimeLeft"\)')
        for arg in re.findall(r"\btr\(([^)]*)\)", CH_CPP):
            self.assertRegex(arg, r"^STR_[A-Z0-9_]+$")

    def test_every_top_margin_site_uses_the_chrome(self):
        # Every place the reader derives the page's top edge must include the header band, or taps, highlights and
        # the lookup would land a band's height away from the text.
        self.assertEqual(EPUB.count("PiccoReaderChrome::topMargin("), 6)  # six with the dictionary popup page
        self.assertNotRegex(EPUB, r"orientedMarginTop \+= SETTINGS\.screenMargin")
        self.assertNotRegex(EPUB, r"marginTop \+= SETTINGS\.screenMargin")
        for m in re.finditer(r"top \+ SETTINGS\.screenMargin", EPUB):
            self.assertTrue(EPUB[:m.start()].endswith("PiccoReaderChrome::topMargin("), EPUB[m.start() - 60:m.end()])

    def test_bottom_margin_and_status_bar_branch(self):
        self.assertIn("PiccoReaderChrome::bottomMargin(orientedMarginBottom + SETTINGS.screenMargin)", EPUB)
        body = EPUB[EPUB.index("void EpubReaderActivity::renderStatusBar"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("PiccoReaderChrome::drawHeader(", body)
        self.assertIn("PiccoReaderChrome::drawFooter(", body)
        self.assertLess(body.index("PiccoReaderChrome::active()"), body.index("GUI.drawStatusBar"))
        self.assertIn("return;", body[body.index("PiccoReaderChrome::active()"):body.index("GUI.drawStatusBar")])
        # Notes (Bluetooth, auto turn) replace the chapter in the header.
        self.assertIn("noteShown ? title : currentChapterTitle()", body)

    def test_theme_gate_and_other_themes_untouched(self):
        self.assertIn("SETTINGS.uiTheme == CrossPointSettings::PICCO", CH_CPP)
        self.assertRegex(CH_CPP, r"topMargin\(const int existing\) \{\s*return active\(\) \?")
        self.assertRegex(CH_CPP, r"bottomMargin\(const int existing\) \{\s*return active\(\) \?")

    def test_core_constants_documented_values(self):
        self.assertEqual((const("kHeaderHeight"), const("kTextTopWithHeader"), const("kFooterReserve")), (40, 54, 48))


if __name__ == "__main__":
    unittest.main()
