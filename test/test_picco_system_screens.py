"""Picco sleep pill, Battery Low and USB Drive screens (design/screenshots/28_sleep.png, 29_lowbat.png, 30_usb.png).

Run from this directory: python3 test_picco_system_screens.py

lib/SystemScreens is compiled and run on the host. View constants are measured against the three mockup PNGs. Wiring is
checked on source, and mutation checks prove the tests bite.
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
SHOTS = ROOT.parent / "design" / "screenshots"
GXX = shutil.which("g++")


def read(rel):
    return (ROOT / rel).read_text()


CORE_P = "lib/SystemScreens/SystemScreensCore.h"
VIEW_H = read("src/components/themes/picco/PiccoSystemScreensView.h")
VIEW_CPP = read("src/components/themes/picco/PiccoSystemScreensView.cpp")
SLEEP_CPP = read("src/activities/boot_sleep/SleepActivity.cpp")
SLEEP_H = read("src/activities/boot_sleep/SleepActivity.h")
USB_CPP = read("src/activities/network/UsbDriveActivity.cpp")
MAIN = read("src/main.cpp")
ENGLISH = read("lib/I18n/translations/english.yaml")


def c(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, VIEW_H).group(1))


def body(src, signature):
    start = src.index(signature)
    return src[start:src.index("\n}\n", start)]


def runs(vec, offset=0):
    out, start = [], None
    for i, v in enumerate(vec):
        if v and start is None:
            start = i
        if not v and start is not None:
            out.append((start + offset, i - 1 + offset))
            start = None
    if start is not None:
        out.append((start + offset, len(vec) - 1 + offset))
    return out


def run_host():
    exe = str(Path(tempfile.mkdtemp()) / "ss")
    subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                    str(ROOT / "lib/SystemScreens"), str(ROOT / "test/system_screens/SystemScreensTest.cpp"), "-o", exe],
                   check=True, capture_output=True)
    return subprocess.run([exe], capture_output=True, text=True)


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    def test_self_checks(self):
        r = run_host()
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("ok", r.stdout)


def load(name):
    return np.array(Image.open(SHOTS / name).convert("L")).astype(int)


def bbox(mask, y0, y1, x0, x1):
    s = mask[y0:y1, x0:x1]
    ys, xs = np.where(s.any(1))[0], np.where(s.any(0))[0]
    return x0 + xs[0], y0 + ys[0], x0 + xs[-1], y0 + ys[-1]


@unittest.skipUnless(np is not None and (SHOTS / "28_sleep.png").exists(), "numpy, PIL and the mockups are needed")
class SleepMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        gray = load("28_sleep.png")
        cls.dark, cls.white = gray < 128, gray > 200

    def test_pill_edges(self):
        col = runs(self.dark[:120, 330])
        pill = [r for r in col if r[0] >= c("kPillTop") - 1]
        self.assertEqual(pill[0][0], c("kPillTop"))
        self.assertEqual(pill[-1][1], c("kPillTop") + c("kPillHeight") - 1)
        row = [r for r in runs(self.dark[65, :]) if r[0] >= 200]
        self.assertEqual(row[0][0], c("kPillLeft"))
        right = max(b for a, b in row if b < 447)
        self.assertLessEqual(abs(right - (c("kPillLeft") + c("kPillWidth") - 1)), 2, right)

    def test_pill_text_centered(self):
        x0, y0, x1, y1 = bbox(self.white, 48, 82, 232, 432)
        self.assertLessEqual(abs((x0 + x1) // 2 - c("kPillTextCenterX")), 3)
        self.assertLessEqual(abs((y0 + y1) // 2 - c("kPillTextCenterY")), 4)


@unittest.skipUnless(np is not None and (SHOTS / "29_lowbat.png").exists(), "numpy, PIL and the mockups are needed")
class LowBatteryMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dark = load("29_lowbat.png") < 128

    def test_battery_outline(self):
        row = runs(self.dark[300, 140:330], 140)
        self.assertEqual(row[0], (c("kBatteryLeft"), c("kBatteryLeft") + c("kBatteryBorder") - 1))
        col = runs(self.dark[240:360, 182], 240)
        self.assertEqual(col[0][0], c("kBatteryTop"))
        self.assertEqual(col[-1][1], c("kBatteryTop") + c("kBatteryHeight") - 1)
        self.assertEqual(col[0][1] - col[0][0] + 1, c("kBatteryBorder"))

    def test_terminal_bar_and_mark(self):
        term = runs(self.dark[240:360, 315], 240)
        self.assertEqual(term, [(c("kTerminalTop"), c("kTerminalTop") + c("kTerminalHeight") - 1)])
        self.assertEqual(runs(self.dark[300, 140:330], 140)[1], (c("kBarLeft"), c("kBarLeft") + c("kBarWidth") - 1))
        bar = runs(self.dark[270:340, 182], 270)
        self.assertIn((c("kBarTop"), c("kBarTop") + c("kBarHeight") - 1), bar)
        mark = runs(self.dark[270:340, 240], 270)
        self.assertEqual(mark[0], (c("kMarkTop"), c("kMarkTop") + c("kMarkHeight") - 1))
        self.assertEqual(mark[1], (c("kDotTop"), c("kDotTop") + c("kDotHeight") - 1))
        self.assertEqual(runs(self.dark[300, 140:330], 140)[2][0], c("kMarkLeft"))

    def test_text_centers(self):
        for name, region in (("kLowTitleCenterY", (380, 424)), ("kLowLine1CenterY", (432, 462)),
                             ("kLowLine2CenterY", (464, 494)), ("kFooterCenterY", (736, 760))):
            x0, y0, x1, y1 = bbox(self.dark, region[0], region[1], 40, 440)
            self.assertLessEqual(abs((x0 + x1) // 2 - 240), 3, name)
            self.assertLessEqual(abs((y0 + y1) // 2 - c(name)), 6, (name, y0, y1))

    def test_footer_rule(self):
        self.assertTrue(self.dark[c("kFooterRuleY"), c("kFooterRuleLeft"):c("kFooterRuleRight") + 1].all())
        self.assertFalse(self.dark[c("kFooterRuleY") + 2, 100:300].any())


@unittest.skipUnless(np is not None and (SHOTS / "30_usb.png").exists(), "numpy, PIL and the mockups are needed")
class UsbMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dark = load("30_usb.png") < 128

    def test_plug_head(self):
        row = runs(self.dark[300, 190:300], 190)
        self.assertEqual(row[0], (c("kPlugLeft"), c("kPlugLeft") + c("kPlugBorder") - 1))
        self.assertEqual(row[1][1], c("kPlugLeft") + c("kPlugWidth") - 1)
        col = runs(self.dark[220:370, 240], 220)
        self.assertEqual(col[0][0], c("kPlugTop"))
        self.assertEqual(col[1], (262, 269))  # the socket shelf drawn in the view
        x0, y0, x1, y1 = bbox(self.dark, 220, 370, 150, 330)
        self.assertLessEqual(abs(y1 - 357), 1)
        self.assertLessEqual(abs(x1 - 281), 1)

    def test_text_centers(self):
        for name, region in (("kUsbTitleCenterY", (400, 436)), ("kUsbLine1CenterY", (448, 478)),
                             ("kUsbLine2CenterY", (480, 508))):
            x0, y0, x1, y1 = bbox(self.dark, region[0], region[1], 40, 440)
            self.assertLessEqual(abs((x0 + x1) // 2 - 240), 3, name)
            self.assertLessEqual(abs((y0 + y1) // 2 - c(name)), 6, (name, y0, y1))

    def test_button(self):
        x0, y0, x1, y1 = bbox(self.dark, 700, 790, 10, 470)
        self.assertEqual((x0, y0), (c("kButtonLeft"), c("kButtonTop")))
        self.assertEqual((x1, y1), (c("kButtonLeft") + c("kButtonWidth") - 1, c("kButtonTop") + c("kButtonHeight") - 1))
        tx0, ty0, tx1, ty1 = bbox(self.dark, 722, 758, 60, 420)
        self.assertLessEqual(abs((tx0 + tx1) // 2 - 240), 3)
        self.assertLessEqual(abs((ty0 + ty1) // 2 - c("kButtonTextCenterY")), 6)


class Wiring(unittest.TestCase):
    def test_low_battery_screen_replaces_sleep_screen(self):
        on_enter = body(SLEEP_CPP, "void SleepActivity::onEnter()")
        self.assertIn("lowBatteryPercent >= 0", on_enter)
        # Before any other sleep-screen decision.
        self.assertLess(on_enter.index("lowBatteryPercent"), on_enter.index("renderQuickResume"))
        self.assertIn("static inline int lowBatteryPercent = -1;", SLEEP_H)

    def test_pill_only_on_plain_picco_covers(self):
        self.assertIn("pillWanted = !withOverlay && SETTINGS.uiTheme == CrossPointSettings::PICCO;", SLEEP_CPP)
        # Drawn in the B/W pass and again in each gray plane, nowhere else.
        self.assertEqual(SLEEP_CPP.count("drawSleepPillIfWanted();"), 2)
        bitmap = body(SLEEP_CPP, "void SleepActivity::renderBitmapSleepScreen(")
        self.assertLess(bitmap.index("drawSleepPillIfWanted();"), bitmap.index("overlayCover == &bitmap"))
        plane = bitmap[bitmap.index("for (const auto plane"):]
        self.assertIn("drawSleepPillIfWanted();", plane)
        self.assertIn("pillWanted = false;", body(SLEEP_CPP, "void SleepActivity::renderCoverSleepScreen()"))

    def test_main_low_battery_monitor(self):
        self.assertIn("systemscreens::nextLowStreak(lowStreak, level, gpio.isUsbConnected())", MAIN)
        i = MAIN.index("SleepActivity::lowBatteryPercent = level;")
        self.assertIn("enterDeepSleep();", MAIN[i:i + 120])
        self.assertIn("systemscreens::shouldShutDown(lowStreak)", MAIN)
        # A failed reading never counts as low.
        self.assertIn("if (powerManager.readBatteryPercentage(level))", MAIN)

    def test_usb_picco_path_only(self):
        self.assertIn("if (SETTINGS.uiTheme == CrossPointSettings::PICCO) return renderPicco();", USB_CPP)
        loop = body(USB_CPP, "void UsbDriveActivity::loop()")
        self.assertIn("usbButtonVisible(piccoScreen())", loop)
        i = loop.index("usbButtonVisible(piccoScreen())")
        block = loop[i:i + 700]
        for needle in ("usbButtonHit", "Button::Back", "Button::Confirm", "restartToHome()"):
            self.assertIn(needle, block)
        # The legacy exit rule is untouched.
        self.assertIn("const bool canExitWithInput = state == State::WaitingForHost || startFailed;", loop)

    def test_strings_exist_and_are_clean(self):
        keys = set(re.findall(r"STR_PICCO_(?:SLEEPING_PILL|LOWBAT_\w+|USB_\w+)", SLEEP_CPP + USB_CPP))
        self.assertGreaterEqual(len(keys), 8, keys)
        for key in keys:
            self.assertRegex(ENGLISH, r"(?m)^STR_PICCO_%s: \"[^\"]+\"$" % key[len("STR_PICCO_"):])
        for line in (l for l in ENGLISH.splitlines() if re.match(r"STR_PICCO_(SLEEPING_PILL|LOWBAT_|USB_)", l)):
            self.assertNotIn("—", line)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF☀-➿]", line), line)

    def test_new_files_have_no_forbidden_characters(self):
        for rel in ("lib/SystemScreens/SystemScreensCore.h", "src/components/themes/picco/PiccoSystemScreensView.h",
                    "src/components/themes/picco/PiccoSystemScreensView.cpp", "test/system_screens/SystemScreensTest.cpp"):
            text = read(rel)
            self.assertNotIn("—", text, rel)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), rel)


@unittest.skipUnless(GXX, "g++ needed")
class Mutations(unittest.TestCase):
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
            ("percent <= kLowBatteryPercent", "percent < kLowBatteryPercent"),
            ("return !usbConnected && percent", "return percent"),
            ("return isLow(percent, usbConnected) ? streak + 1 : 0;", "return isLow(percent, usbConnected) ? streak + 1 : streak;"),
            ("return streak >= kLowStreakNeeded;", "return streak >= 1;"),
            ("return screen == kUsbWaiting || screen == kUsbConnected;", "return screen == kUsbWaiting;"),
        ]
        for old, new in cases:
            r = self.mutate(CORE_P, old, new, run_host)
            self.assertNotEqual(r.returncode, 0, "survived: %s" % old)


if __name__ == "__main__":
    unittest.main(verbosity=1)
