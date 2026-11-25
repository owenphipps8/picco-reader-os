"""Picco reader panel, slice 1: Font and Layout tabs (design/screenshots/23_ov_panel.png).

Run from this directory: python3 test_picco_reader_panel.py

lib/ReaderPanel is compiled and run on the host. View constants are measured against the mockup. Wiring into the reader
(Aa opens the sheet on the Picco theme, settings written back, Undo) is checked on source.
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
MOCK = ROOT.parent / "design" / "screenshots" / "23_ov_panel.png"
GXX = shutil.which("g++")
CORE = (ROOT / "lib/ReaderPanel/ReaderPanelCore.h").read_text()
VIEW_H = (ROOT / "src/components/themes/picco/PiccoReaderPanelView.h").read_text()
VIEW_CPP = (ROOT / "src/components/themes/picco/PiccoReaderPanelView.cpp").read_text()
ACT_CPP = (ROOT / "src/activities/reader/PiccoReaderPanelActivity.cpp").read_text()
ACT_H = (ROOT / "src/activities/reader/PiccoReaderPanelActivity.h").read_text()
READER = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
NEW_FILES = [
    "lib/ReaderPanel/ReaderPanelCore.h", "src/components/themes/picco/PiccoReaderPanelView.h",
    "src/components/themes/picco/PiccoReaderPanelView.cpp", "src/activities/reader/PiccoReaderPanelActivity.h",
    "src/activities/reader/PiccoReaderPanelActivity.cpp", "test/reader_panel/ReaderPanelTest.cpp",
]


def c(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, VIEW_H).group(1))


def arr(name):
    m = re.search(r"constexpr int %s\[\d\] = \{([^}]*)\};" % name, VIEW_H)
    return [int(v) for v in m.group(1).split(",")]


def runs(vec):
    out, start = [], None
    for i, v in enumerate(vec):
        if v and start is None:
            start = i
        if not v and start is not None:
            out.append((start, i - 1))
            start = None
    if start is not None:
        out.append((start, len(vec) - 1))
    return out


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    def test_self_checks(self):
        tmp = tempfile.mkdtemp()
        exe = str(Path(tmp) / "rp")
        subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                        str(ROOT / "lib/ReaderPanel"), str(ROOT / "test/reader_panel/ReaderPanelTest.cpp"), "-o", exe],
                       check=True)
        r = subprocess.run([exe], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, "OK"), r.stdout)


@unittest.skipUnless(np is not None and MOCK.exists(), "numpy, PIL and the mockup are needed")
class Mockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        gray = np.array(Image.open(MOCK).convert("L")).astype(int)
        cls.dark = gray < 128
        cls.light = gray < 220  # the faded Undo icon

    def test_sheet_outline(self):
        # Left and right edges of the outline at mid height, top and bottom rows.
        row = runs(self.dark[600])
        self.assertEqual(row[0][0], c("kSheetLeft"))
        self.assertEqual(row[-1][1], c("kSheetRight"))
        col = self.dark[:, 240]
        ys = [y for y in range(395, 745) if col[y]]
        self.assertEqual(min(y for y in ys if y >= 405), c("kSheetTop"))
        bottom = max(y for y in range(700, 744) if self.dark[y, 30:450].any())
        self.assertEqual(bottom, c("kSheetBottom"))

    def test_handle(self):
        grey = np.array(Image.open(MOCK).convert("L")).astype(int)
        band = (grey[c("kHandleTop"):c("kHandleTop") + c("kHandleHeight"), 150:330] < 200)
        xs = np.where(band.any(0))[0] + 150
        self.assertLessEqual(abs(xs.min() - c("kHandleLeft")), 2)
        self.assertLessEqual(abs(xs.max() - (c("kHandleLeft") + c("kHandleWidth") - 1)), 2)

    def test_tabs(self):
        lefts, widths = arr("kTabLeft"), arr("kTabWidth")
        row = runs(self.dark[c("kTabTop") + c("kTabHeight") // 2])  # through the pill sides
        for left, width in zip(lefts, widths):
            self.assertTrue(any(abs(a - left) <= 2 for a, b in row), (left, row[:8]))
            self.assertTrue(any(abs(b - (left + width - 1)) <= 3 for a, b in row), (left + width, row[:8]))
        col = self.dark[:, lefts[1] + 20]
        ys = [y for y in range(430, 480) if col[y]]
        self.assertEqual(min(ys), c("kTabTop"))
        self.assertEqual(max(ys), c("kTabTop") + c("kTabHeight") - 1)

    def test_rule(self):
        r = runs(self.dark[c("kRuleY")])
        self.assertTrue(any(abs(a - c("kRuleLeft")) <= 1 and abs(b - c("kRuleRight")) <= 1 for a, b in r), r)

    def test_chips(self):
        # Chip outlines: first row at kChipTop, the wrapped More chip one pitch below.
        for row_y, expect in ((c("kChipTop"), 3), (c("kChipTop") + c("kChipRowPitch"), 1)):
            band = self.dark[row_y + c("kChipHeight") // 2, 140:455]
            # outline pixels at mid height: pairs per chip
            self.assertGreaterEqual(len(runs(band)), expect * 2 - 1)
        top = self.dark[:, 330]
        self.assertTrue(top[c("kChipTop")] or top[c("kChipTop") + 1])
        right = max(b for a, b in runs(self.dark[c("kChipTop") + c("kChipHeight") // 2, 140:465])) + 140
        self.assertLessEqual(abs(right - c("kContentRight")), 1)

    def test_stepper(self):
        mid = c("kStepTop") + c("kStepHeight") // 2
        r = runs(self.dark[mid, 240:460])
        self.assertLessEqual(abs(r[-1][1] + 240 - (c("kPlusLeft") + c("kPlusWidth") - 1)), 2)
        col = self.dark[:, c("kMinusLeft") + 10]
        ys = [y for y in range(570, 640) if col[y]]
        self.assertEqual(min(ys), c("kStepTop"))
        self.assertEqual(max(ys), c("kStepTop") + c("kStepHeight") - 1)
        left = [a for a, b in runs(self.dark[mid, 240:460])]
        self.assertLessEqual(abs(left[0] + 240 - c("kMinusLeft")), 2)

    def test_segmented_line_spacing(self):
        cy = c("kFontSegCenterY")
        col = self.dark[:, 330]
        ys = [y for y in range(625, 700) if col[y]]
        top, bottom = min(ys), max(ys)
        self.assertLessEqual(abs((top + bottom) / 2 - cy), 1.5)
        self.assertLessEqual(abs((bottom - top + 1) - c("kSegHeight")), 1)

    def test_note_lines(self):
        grey = self.dark
        lines = []
        start = None
        for y in range(695, 735):
            ink = grey[y, 30:450].any()
            if ink and start is None:
                start = y
            if not ink and start is not None:
                lines.append((start, y - 1))
                start = None
        self.assertEqual(len(lines), 2, lines)
        # Cap centers sit within the line boxes (descenders and ascenders move the box edges).
        self.assertTrue(lines[0][0] <= c("kNoteCenterY1") <= lines[0][1] + 3)
        self.assertTrue(lines[1][0] <= c("kNoteCenterY2") <= lines[1][1] + 3)

    def test_bottom_bar(self):
        self.assertTrue(self.dark[c("kBarRuleY"), 0:480].all())
        cy = c("kBarIconCenterY")
        for cx in (c("kBackCenterX"), c("kHomeCenterX"), c("kUndoCenterX")):
            box = self.light[cy - 14:cy + 14, cx - 16:cx + 16]
            self.assertTrue(box.any(), cx)


class Wiring(unittest.TestCase):
    def test_files_exist(self):
        for f in NEW_FILES:
            self.assertTrue((ROOT / f).exists(), f)

    def test_aa_opens_panel_on_picco(self):
        m = re.search(r"case EpubReaderMenuActivity::MenuAction::TEXT_SETTINGS: \{(.*?)\n    case ", READER, re.S)
        body = m.group(1)
        self.assertIn("PiccoReaderChrome::active()", body)
        self.assertIn("openPiccoReaderPanel(/*returnToMenu=*/true)", body)
        self.assertIn("TextSettingsActivity", body)  # other themes keep the old screen

    def test_panel_launcher(self):
        m = re.search(r"void EpubReaderActivity::openPiccoReaderPanel\(const bool returnToMenu\) \{(.*?)\n\}\n", READER, re.S)
        body = m.group(1)
        self.assertIn("PiccoReaderPanelActivity", body)
        self.assertIn("section.reset()", body)  # re-paginate after the sheet closes
        self.assertIn("MenuAction::GO_HOME", body)
        self.assertRegex(body, r"if \(returnToMenu\) \{\s*openReaderMenu\(\);\s*\} else \{\s*requestUpdate\(\);")

    def test_swipe_up_gesture(self):
        m = re.search(r"// Picco: swiping up from the bottom 14%.*?\n  \}\n\n", READER, re.S)
        body = m.group(0)
        self.assertIn("PiccoReaderChrome::active()", body)
        self.assertIn("SwipeDir::Up", body)
        self.assertIn("readerpanel::isPanelSwipe(swipeX, swipeY, renderer.getScreenWidth(), renderer.getScreenHeight())", body)
        self.assertIn("openPiccoReaderPanel(/*returnToMenu=*/false)", body)
        # Ahead of the menu gesture so the bottom-edge swipe is not taken by it.
        self.assertLess(READER.index("swiping up from the bottom 14%"), READER.index("const bool touchMenu = ReaderUtils::isTouchMenuGesture"))

    def test_theme_tab_wiring(self):
        self.assertIn("SETTINGS.screenInverted = static_cast<uint8_t>(panel::invertedFor(option))", ACT_CPP)
        self.assertIn("SETTINGS.statusBarTitle = static_cast<uint8_t>(panel::titleAfterToggle(SETTINGS.statusBarTitle))", ACT_CPP)
        self.assertIn("SETTINGS.statusBarProgressBar = static_cast<uint8_t>(panel::barAfterToggle(SETTINGS.statusBarProgressBar))", ACT_CPP)
        self.assertIn("SETTINGS.refreshFrequency = static_cast<uint8_t>(panel::nextRefreshMode(SETTINGS.refreshFrequency))", ACT_CPP)
        for key in ("STR_PICCO_PANEL_PAGE_MODE", "STR_PICCO_PANEL_LIGHT", "STR_PICCO_PANEL_DARK_INVERT",
                    "STR_PICCO_PANEL_SHOW_HEADER", "STR_PICCO_PANEL_SHOW_BAR", "STR_PICCO_PANEL_REFRESH"):
            self.assertRegex(ENGLISH, r"(?m)^%s: " % key)
        self.assertNotIn("THEME_SOON", ACT_CPP + VIEW_CPP + ENGLISH)

    def test_undo_covers_theme_settings(self):
        for field in ("screenInverted", "statusBarTitle", "statusBarProgressBar", "refreshFrequency"):
            self.assertIn("s.%s = SETTINGS.%s;" % (field, field), ACT_CPP)
            self.assertIn("SETTINGS.%s = s.%s;" % (field, field), ACT_CPP)

    def test_refresh_labels_match_settings_list(self):
        sl = (ROOT / "src/SettingsList.cpp").read_text()
        m = re.search(r"STR_REFRESH_FREQ.*?\{(.*?)\}", sl, re.S)
        ids = re.findall(r"StrId::(STR_\w+)", m.group(1))
        mine = re.findall(r"StrId::(STR_\w+)", re.search(r"kRefreshIds\[\] = \{(.*?)\};", ACT_CPP, re.S).group(1))
        self.assertEqual(ids, mine)

    def test_theme_rows_fit_the_sheet(self):
        first, pitch = c("kLayoutRowCenterY"), c("kLayoutRowPitch")
        last = first + (c("kThemeRowCount") - 1) * pitch
        self.assertGreater(first - c("kSegHeight") // 2, c("kRuleY"))
        self.assertLess(last + c("kSegHeight") // 2, c("kSheetBottom") - c("kSheetBorder"))
        self.assertGreaterEqual(pitch, c("kSegHeight") + 8)

    def test_tabs_and_rows(self):
        for key in ("STR_PICCO_PANEL_FONT", "STR_PICCO_PANEL_LAYOUT", "STR_PICCO_PANEL_THEME",
                    "STR_PICCO_PANEL_TYPEFACE", "STR_PICCO_PANEL_MORE", "STR_PICCO_PANEL_SIZE",
                    "STR_PICCO_PANEL_LINE_SPACING", "STR_PICCO_PANEL_MARGINS", "STR_PICCO_PANEL_PARA_GAP",
                    "STR_PICCO_PANEL_ALIGNMENT", "STR_PICCO_PANEL_NOTE_1", "STR_PICCO_PANEL_NOTE_2"):
            self.assertRegex(ENGLISH, r"(?m)^%s: " % key)
        self.assertIn('"1.2", "1.4", "1.6"', ACT_CPP)

    def test_settings_written_back(self):
        self.assertIn("SETTINGS.lineSpacing = static_cast<uint8_t>(panel::lineSlotFor(option))", ACT_CPP)
        self.assertIn("SETTINGS.screenMargin = static_cast<uint8_t>(panel::marginPxFor(option))", ACT_CPP)
        self.assertIn("SETTINGS.extraParagraphSpacing = static_cast<uint8_t>(panel::paragraphValueFor(option))", ACT_CPP)
        self.assertIn("SETTINGS.paragraphAlignment = static_cast<uint8_t>(option)", ACT_CPP)
        self.assertIn("SETTINGS.fontPointSize = sizes[next]", ACT_CPP)
        self.assertIn("SETTINGS.saveToFile()", ACT_CPP)
        self.assertIn("sdFontSystem.ensureLoaded", ACT_CPP)
        # Font loading holds the render lock.
        self.assertRegex(ACT_CPP, r"RenderLock lock;\s*sdFontSystem\.ensureLoaded")

    def test_undo(self):
        self.assertIn("undo.push(before)", ACT_CPP)
        self.assertIn("undo.pop(previous)", ACT_CPP)
        self.assertIn("restore(previous)", ACT_CPP)
        self.assertIn("view.undoEnabled = !undo.empty()", ACT_CPP)

    def test_more_chip_uses_text_settings(self):
        self.assertIn("TextSettingsActivity::Tab::Family", ACT_CPP)

    def test_no_forbidden_characters(self):
        panel_strings = "\n".join(l for l in ENGLISH.splitlines() if l.startswith("STR_PICCO_PANEL_"))
        for f, text in [(f, (ROOT / f).read_text()) for f in NEW_FILES] + [("panel strings", panel_strings)]:
            self.assertNotIn("—", text, f)
            self.assertNotIn("–", text, f)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF☀-➿]", text), f)


if __name__ == "__main__":
    unittest.main()
