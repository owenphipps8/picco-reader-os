"""Picco Home covers row: the three books read before the Currently Reading card, each with a cover, a progress bar and
a percentage.

Run from this directory: python3 test_picco_home_recents.py

lib/HomeRecents is compiled and run on the host (column placement, bar fill, touch, rocker stepping). Geometry is checked
against the real Home constants, the real Roboto metrics and the measured 02_home.png mockup (which this row
deliberately replaces below the Library Activity heading). Wiring is checked on source, and mutation checks prove the
tests bite.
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
try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
MOCK = ROOT.parent / "design" / "screenshots" / "02_home.png"
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
GXX = shutil.which("g++")
CORE_P = "lib/HomeRecents/HomeRecentsCore.h"
DRAW_P = "src/components/themes/picco/PiccoHome.cpp"
ACT_P = "src/activities/home/HomeActivity.cpp"


def read(rel):
    return (ROOT / rel).read_text()


def cconst(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, read(CORE_P)).group(1))


def hconst(name):
    return int(re.search(r"constexpr int %s = (\d+);" % name, read("src/components/themes/picco/PiccoHome.h")).group(1))


def text_width(px, style, text):
    f = TTFont(ROBOTO / ("Roboto-%s.ttf" % style))
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


def run_host():
    exe = str(Path(tempfile.mkdtemp()) / "hr")
    subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                    str(ROOT / "lib/HomeRecents"), str(ROOT / "test/home_recents/HomeRecentsTest.cpp"), "-o", exe],
                   check=True, capture_output=True)
    return subprocess.run([exe], capture_output=True, text=True)


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    def test_self_checks(self):
        r = run_host()
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("ok", r.stdout)


class Geometry(unittest.TestCase):
    def test_covers_match_the_card_cover_so_thumbs_are_shared(self):
        # One thumb height is generated for all books on Home; a different size here would be rescaled and alias.
        self.assertEqual(cconst("kCoverWidth"), hconst("kCoverWidth"))
        self.assertEqual(cconst("kCoverHeight"), hconst("kCoverHeight"))
        self.assertEqual(cconst("kInsetX"), hconst("kInsetX"))
        self.assertEqual(cconst("kRowWidth"), hconst("kCardWidth"))

    def test_row_fills_the_card_width_exactly(self):
        self.assertIn("kColumnGap = (kRowWidth - kCount * kCoverWidth) / (kCount - 1);", read(CORE_P))
        gap = (cconst("kRowWidth") - cconst("kCount") * cconst("kCoverWidth")) // (cconst("kCount") - 1)
        self.assertEqual(gap * (cconst("kCount") - 1) + cconst("kCount") * cconst("kCoverWidth"), cconst("kRowWidth"))
        self.assertGreaterEqual(gap, 20, "covers need clear space for the selection ring")

    def test_vertical_order_has_no_overlap(self):
        heading = hconst("kActivityHeadingCenterY")
        top = cconst("kCoversTop")
        self.assertGreater(top - 5, heading + 12, "ring clears the Library Activity heading")
        self.assertIn("kBarTop = kCoversTop + kCoverHeight + kBarGap;", read(CORE_P))
        bar_top = top + cconst("kCoverHeight") + cconst("kBarGap")
        self.assertLess(bar_top + cconst("kBarHeight"), cconst("kPercentCenterY") - 8)
        touch_bottom = cconst("kPercentCenterY") + cconst("kPercentHalfHeight")
        self.assertLess(touch_bottom + 5, cconst("kSyncCenterY") - 10, "ring clears the KOReader line")
        self.assertLess(cconst("kSyncCenterY") + 12, hconst("kDockRuleY"))

    def test_selection_ring_stays_on_screen(self):
        left = cconst("kInsetX") - 5
        right = cconst("kInsetX") + cconst("kRowWidth") + 5
        self.assertGreaterEqual(left, 0)
        self.assertLessEqual(right, hconst("kScreenWidth"))

    def test_bar_inside_is_positive_and_percent_text_fits(self):
        self.assertGreater(cconst("kCoverHeight"), 0)
        self.assertGreater(cconst("kBarHeight") - 2 * cconst("kBarBorder"), 0)
        self.assertGreater(cconst("kCoverWidth") - 2 * cconst("kBarBorder"), 0)

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_percent_text_fits_under_a_cover(self):
        self.assertLess(text_width(17, "Regular", "100%"), cconst("kCoverWidth"))

    @unittest.skipUnless(np is not None and MOCK.is_file(), "02_home.png or numpy/Pillow missing")
    def test_mockup_above_the_row_is_untouched(self):
        # The row replaces the mockup's text lines only: its heading rule and heading stay where the mockup has them.
        ink = np.array(Image.open(MOCK).convert("L")) < 128
        self.assertTrue(ink[hconst("kRuleY"):hconst("kRuleY") + hconst("kRuleThickness"), 20:460].any())
        self.assertTrue(ink[hconst("kActivityHeadingCenterY") - 6:hconst("kActivityHeadingCenterY") + 6, 20:300].any())
        self.assertGreater(cconst("kCoversTop"), hconst("kActivityHeadingCenterY") + 12)

    def test_sizes_used_are_built(self):
        built = {15, 17, 18, 20, 26}
        used = {int(m) for m in re.findall(r"PICCO_UI_(\d+)_FONT_ID", read(DRAW_P))}
        self.assertTrue(used <= built, used - built)


def wiring_problems():
    draw, act, hdr, acth = read(DRAW_P), read(ACT_P), read("src/components/themes/picco/PiccoHome.h"), read("src/activities/home/HomeActivity.h")
    probs = []

    def need(cond, msg):
        if not cond:
            probs.append(msg)

    need("loadRecentBooks(1 + homerecents::kCount);" in act, "home loads the card book plus three")
    need("recentProgress[slot] = loadBookProgress(recentBooks[1 + slot].path);" in act, "progress read for books after the card")
    need("int recentProgress[3]" in acth, "progress member")
    need("content.recents[slot] = &recentBooks[1 + slot];" in act, "render passes the books after the card")
    need("content.recentProgress[slot] = recentProgress[slot];" in act, "render passes the progress")
    need("homerecents::stepItem(selectorIndex, 1, PiccoHome::ITEM_COUNT, PiccoHome::ITEM_RECENT_0, shownCovers)" in act, "rocker next skips absent covers")
    need(re.search(r"stepItem\(selectorIndex, -1, PiccoHome::ITEM_COUNT,\s*PiccoHome::ITEM_RECENT_0, shownCovers\)", act) is not None, "rocker previous skips absent covers")
    # The touch result must be computed before handleTouch is called: C++ does not order the two arguments.
    need(re.search(r"const auto coverTouch = mappedInput\.colTouch\(slot, homerecents::kInsetX, homerecents::kColumnStep, shownCovers,", act) is not None, "cover touch uses the core geometry")
    need("handleTouch(coverTouch, PiccoHome::ITEM_RECENT_0 + slot)" in act, "slot read after colTouch ran")
    need(re.search(r"case PiccoHome::ITEM_RECENT_2: \{\s*const size_t book = 1 \+ static_cast<size_t>\(item - PiccoHome::ITEM_RECENT_0\);\s*if \(book < recentBooks\.size\(\)\) onRecentBookSelected\(recentBooks\[book\]\.path\);", act) is not None, "tap opens the book after the card")
    need("drawCoverAt(renderer, book, x, homerecents::kCoversTop);" in draw, "cover drawn at the row")
    need("homerecents::barFill(content.recentProgress[slot], inner)" in draw, "bar uses the core fill")
    need('snprintf(percent, sizeof(percent), "%d%%", std::min(content.recentProgress[slot], 100));' in draw, "percent text")
    need("if (content.recentProgress[slot] >= 0) {" in draw, "no number for unknown progress")
    need("covers > 0 ? homerecents::kSyncCenterY : kActivityLineCenterY" in draw, "sync line moves below the covers")
    need("STR_PICCO_LAST_READ" not in draw, "the last read text line is gone")
    need("ITEM_RECENT_0," in hdr and "ITEM_RECENT_2," in hdr, "enum has the cover items")
    need("#include <HomeRecentsCore.h>" in hdr, "header includes the core")
    return probs


class Wiring(unittest.TestCase):
    def test_wiring(self):
        self.assertEqual(wiring_problems(), [])

    def test_dock_items_still_follow_the_covers_contiguously(self):
        # The dock draws and touches with ITEM_LIBRARY + column, so its five items must stay in a row.
        enum = re.search(r"enum Item : int \{([^}]*)\}", read("src/components/themes/picco/PiccoHome.h")).group(1)
        names = [n.split("=")[0].strip() for n in enum.split(",") if n.strip()]
        first = names.index("ITEM_LIBRARY")
        self.assertEqual(names[first:first + 5], ["ITEM_LIBRARY", "ITEM_FOLDER", "ITEM_SYNC", "ITEM_APPS", "ITEM_SETTINGS"])
        self.assertEqual(names.index("ITEM_RECENT_0"), 1)
        self.assertEqual(names.index("ITEM_RECENT_0") + cconst("kCount"), first)

    def test_no_emoji_or_em_dash_in_new_files(self):
        for rel in (CORE_P, "test/home_recents/HomeRecentsTest.cpp", DRAW_P, ACT_P):
            text = read(rel)
            self.assertNotIn("—", text, rel)
            self.assertTrue(all(ord(ch) < 0x2190 for ch in text), rel)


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

    @unittest.skipUnless(GXX, "g++ needed")
    def test_core_mutations_are_caught(self):
        cases = [
            ("if (percent >= 100) return innerWidth;", ""),
            ("if (percent <= 0) return 0;", ""),
            ("return rest < 0 ? 0 : (rest > kCount ? kCount : rest);", "return rest < 0 ? 0 : rest;"),
            ("if ((x - kInsetX) % kColumnStep >= kCoverWidth) return -1;", ""),
            ("if (slot >= count || slot >= kCount) return -1;", "if (slot >= kCount) return -1;"),
            ("if (!isCover || item - firstCover < shownCovers) return item;", "return item;"),
            ("constexpr int coverX(const int slot) { return kInsetX + slot * kColumnStep; }",
             "constexpr int coverX(const int slot) { return kInsetX + slot * kCoverWidth; }"),
        ]
        for old, new in cases:
            r = self.mutate(CORE_P, old, new, run_host)
            self.assertNotEqual(r.returncode, 0, "survived: %s" % old)

    def test_wiring_mutations_are_caught(self):
        cases = [
            (ACT_P, "loadRecentBooks(1 + homerecents::kCount);", "loadRecentBooks(1);"),
            (ACT_P, "recentProgress[slot] = loadBookProgress(recentBooks[1 + slot].path);", "recentProgress[slot] = loadBookProgress(recentBooks[slot].path);"),
            (ACT_P, "content.recents[slot] = &recentBooks[1 + slot];", "content.recents[slot] = &recentBooks[slot];"),
            (ACT_P, "handleTouch(coverTouch, PiccoHome::ITEM_RECENT_0 + slot)", "handleTouch(coverTouch, PiccoHome::ITEM_RECENT_0)"),
            (ACT_P, "if (book < recentBooks.size()) onRecentBookSelected(recentBooks[book].path);", "onRecentBookSelected(recentBooks[book].path);"),
            (DRAW_P, "if (content.recentProgress[slot] >= 0) {", "if (true) {"),
            (DRAW_P, "covers > 0 ? homerecents::kSyncCenterY : kActivityLineCenterY", "kActivityLineCenterY"),
        ]
        for rel, old, new in cases:
            probs = self.mutate(rel, old, new, wiring_problems)
            self.assertTrue(probs, "survived: %s" % old[:50])


if __name__ == "__main__":
    unittest.main(verbosity=1)
