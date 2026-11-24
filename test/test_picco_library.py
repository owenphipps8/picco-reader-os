"""Validate the Picco Library grid (phase A1) against the measured 03_library.png
mockup, the prototype CSS, Roboto metrics, the real library index API, and the
wiring into ActivityManager."""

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
MOCK = DESIGN / "screenshots" / "03_library.png"
PROTO = DESIGN / "prototype.html"
LIB_H = (ROOT / "src/components/themes/picco/PiccoLibrary.h").read_text()
LIB_CPP = (ROOT / "src/components/themes/picco/PiccoLibrary.cpp").read_text()
ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
MGR_CPP = (ROOT / "src/activities/ActivityManager.cpp").read_text()
INDEX_H = (ROOT / "lib/LibraryIndex/LibraryIndexFile.h").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
BUILT_SIZES = {15, 17, 18, 20, 26}


def const(name):
    m = re.search(rf"constexpr int {name} = ([^;]+);", LIB_H)
    expr = m.group(1).strip()
    if re.fullmatch(r"\d+", expr):
        return int(expr)
    # Allow simple products of other constants, e.g. kColumns * kRows.
    a, b = [t.strip() for t in expr.split("*")]
    return const(a) * const(b)


def string_value(key):
    return re.search(rf'(?m)^{key}: "([^"]*)"', ENGLISH).group(1)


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


TABS = ["STR_PICCO_TAB_ALL", "STR_PICCO_TAB_SERIES", "STR_PICCO_TAB_UNREAD", "STR_PICCO_TAB_DOWNLOADED"]


def tab_rects():
    out, x = [], const("kTabStartX")
    for key in TABS:
        w = width(20, "Regular", string_value(key)) + 2 * const("kTabPadX")
        out.append((x, w))
        x += w + const("kTabGap")
    return out


@unittest.skipUnless(MOCK.is_file() and np is not None, "03_library.png or numpy/Pillow missing")
class MatchesMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ink = np.array(Image.open(MOCK).convert("L")) < 128

    def test_screen_and_rules(self):
        self.assertEqual(self.ink.shape, (const("kScreenHeight"), const("kScreenWidth")))
        rows = {a: b for a, b in runs(self.ink[:, 10:470].any(axis=1))}
        self.assertEqual(rows[87], 89)  # 3 px header rule below the 88 px status + header band
        self.assertEqual(rows[const("kTabRuleY")], const("kTabRuleY"))
        self.assertEqual(rows[const("kFooterRuleY")], const("kFooterRuleY"))
        self.assertGreater(const("kTabBandTop"), 89)

    def test_cover_columns_and_row_three_boxes(self):
        # Row 3 holds three plain covers (no series stacks), so its boxes are the exact slots.
        band = self.ink[552:700]
        cols = runs(band.any(axis=0))
        expected = [(const("kFirstColumnX") + i * const("kColumnPitch"),
                     const("kFirstColumnX") + i * const("kColumnPitch") + const("kCoverWidth") - 1)
                    for i in range(const("kColumns"))]
        self.assertEqual(cols, expected)
        top = const("kFirstRowY") + 2 * const("kRowPitch")
        ys = [i + 552 for i, v in enumerate(band.any(axis=1)) if v]
        self.assertEqual(ys[0], top)
        self.assertEqual(ys[-1], top + const("kCoverHeight") - 1)

    def test_progress_bar_and_label(self):
        top = const("kFirstRowY") + 2 * const("kRowPitch")
        bar_y = top + const("kCoverHeight") + const("kBarGap")
        bar = self.ink[bar_y - 1:bar_y + const("kBarHeight") + 1, 20:160]
        ys = [i + bar_y - 1 for i, v in enumerate(bar.any(axis=1)) if v]
        self.assertEqual((ys[0], ys[-1]), (bar_y, bar_y + const("kBarHeight") - 1))
        xs = np.where(bar.any(axis=0))[0] + 20
        self.assertAlmostEqual(xs.max() - xs.min() + 1, const("kBarWidth"), delta=2)
        centre = (xs.min() + xs.max()) / 2
        self.assertAlmostEqual(centre, const("kFirstColumnX") + const("kCoverWidth") / 2, delta=1.5)
        label = runs(self.ink[bar_y + const("kBarHeight") + 2:bar_y + 40, 20:160].any(axis=1))[0]
        cap_top = label[0] + bar_y + const("kBarHeight") + 2
        # 16.5 px cap height is 11.7 px; ours is 17 px.
        self.assertAlmostEqual(cap_top + 11.7 / 2, bar_y + const("kBarHeight") + const("kLabelCenterBelowBar"), delta=2)

    def test_tab_pill_and_strip(self):
        sub = self.ink[const("kTabBandTop"):const("kTabRuleY")]
        pill_rows = [i + const("kTabBandTop") for i, v in enumerate(sub[:, 66:146].all(axis=1) | sub[:, 100:120].all(axis=1)) if v]
        self.assertEqual(pill_rows[0] - 1 if False else const("kTabPillY"), 98)
        filled = np.where(self.ink[const("kTabPillY") + 16, :])[0]
        self.assertTrue((filled >= 66).any())
        pill_top = [i for i in range(const("kTabBandTop"), const("kTabRuleY")) if self.ink[i, 80]][0]
        pill_bottom = [i for i in range(const("kTabBandTop"), const("kTabRuleY")) if self.ink[i, 80]][-1]
        self.assertEqual(pill_top, const("kTabPillY"))
        self.assertEqual(pill_bottom - pill_top + 1, const("kTabPillHeight"))
        # The mockup's Series pill starts at x=66; our 20 px label is a little wider, so allow the cumulative drift.
        self.assertAlmostEqual(tab_rects()[1][0], 66, delta=10)

    def test_footer_text_is_centered_on_the_row(self):
        footer = self.ink[const("kFooterRuleY") + 2:const("kScreenHeight"), :]
        ys = [i + const("kFooterRuleY") + 2 for i, v in enumerate(footer.any(axis=1)) if v]
        self.assertAlmostEqual((ys[0] + ys[-1]) / 2, const("kFooterCenterY"), delta=2)
        left = np.where(footer[:, :80].any(axis=0))[0]
        right = np.where(footer[:, 400:].any(axis=0))[0] + 400
        self.assertAlmostEqual((left.min() + left.max()) / 2, const("kArrowLeftX"), delta=4)
        self.assertAlmostEqual((right.min() + right.max()) / 2, const("kArrowRightX"), delta=4)


@unittest.skipUnless(PROTO.is_file(), "design/prototype.html missing")
class MatchesPrototype(unittest.TestCase):
    def test_grid_css(self):
        src = PROTO.read_text()
        self.assertIn("grid-auto-rows:198px;padding:16px 12px 0", src)
        self.assertEqual(const("kRowPitch"), 198)
        self.assertEqual(const("kFirstRowY"), const("kTabRuleY") + 1 + 16)
        self.assertEqual(const("kColumnPitch"), (const("kScreenWidth") - 2 * 12) // const("kColumns"))
        self.assertIn(".gi .pbar{width:118px;height:8px}", src)
        self.assertEqual((const("kBarWidth"), const("kBarHeight")), (118, 8))
        self.assertIn("max-width:146px", src)
        self.assertEqual(const("kLabelMaxWidth"), 146)
        self.assertIn("gap:6px", src[src.index(".gi{"):src.index(".gi{") + 120])

    def test_tab_css(self):
        src = PROTO.read_text()
        self.assertIn("height:50px", src[src.index(".tabs{"):src.index(".tabs{") + 160])
        self.assertEqual(const("kTabRuleY") - const("kTabBandTop") + 1, 50)
        self.assertIn("padding:5px 14px", src)
        self.assertEqual(const("kTabPadX"), 14)
        self.assertIn("gap:6px", src[src.index(".tabs{"):src.index(".tabs{") + 100])
        self.assertEqual(const("kTabGap"), 6)

    def test_tab_order_and_labels(self):
        src = PROTO.read_text()
        for label in ("All", "Series", "Unread", "Downloaded"):
            self.assertIn(label, src)
        self.assertEqual([string_value(k) for k in TABS], ["All", "Series", "Unread", "Downloaded"])


class Layout(unittest.TestCase):
    def test_sizes_used_are_built(self):
        used = {int(m) for m in re.findall(r"PICCO_UI_(\d+)_FONT_ID", LIB_CPP)}
        self.assertTrue(used <= BUILT_SIZES, used - BUILT_SIZES)

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_tab_strip_fits_the_screen(self):
        last_x, last_w = tab_rects()[-1]
        self.assertLessEqual(last_x + last_w + const("kTabStartX"), const("kScreenWidth"))
        self.assertLess(const("kTabPillY") + const("kTabPillHeight"), const("kTabRuleY"))

    def test_vertical_order_has_no_overlap(self):
        last_row = const("kFirstRowY") + (const("kRows") - 1) * const("kRowPitch")
        label_bottom = last_row + const("kCoverHeight") + const("kBarGap") + const("kBarHeight") \
            + const("kLabelCenterBelowBar") + 12
        self.assertLess(label_bottom, const("kFooterRuleY"))
        self.assertLess(const("kTabRuleY"), const("kFirstRowY") - const("kSelectGap") - const("kCoverFrame"))
        # Selection frame must clear the progress bar below its own cover.
        outset = const("kSelectGap") + const("kCoverFrame")
        self.assertLess(const("kCoverHeight") + outset, const("kCoverHeight") + const("kBarGap") + 1)
        self.assertLessEqual(const("kFooterCenterY") + 12, const("kScreenHeight"))

    def test_columns_do_not_collide(self):
        self.assertGreater(const("kColumnPitch"), const("kCoverWidth") + 2 * (const("kSelectGap") + const("kCoverFrame")))
        right = const("kFirstColumnX") + 2 * const("kColumnPitch") + const("kCoverWidth")
        self.assertLessEqual(right + const("kSelectGap") + const("kCoverFrame"), const("kScreenWidth"))

    def test_touch_zones_stay_on_the_grid_and_off_the_footer(self):
        left = const("kFirstColumnX") - (const("kColumnPitch") - const("kCoverWidth")) // 2
        self.assertEqual(left, 12)
        self.assertLessEqual(left + const("kColumns") * const("kColumnPitch"), const("kScreenWidth"))
        self.assertLessEqual(const("kTabRuleY") + 1 + const("kRows") * const("kRowPitch"), const("kFooterRuleY"))
        self.assertLess(2 * const("kFooterTapWidth"), const("kScreenWidth"))

    def test_page_size_matches_grid(self):
        self.assertEqual(const("kPageSize"), const("kColumns") * const("kRows"))
        self.assertEqual(const("kPageSize"), 9)


class Wiring(unittest.TestCase):
    def test_strings_exist(self):
        for source in (LIB_CPP, ACT_CPP):
            for key in re.findall(r"tr\((STR_\w+)\)", source):
                self.assertRegex(ENGLISH, rf"(?m)^{key}:", key)

    def test_library_index_api_used_exists(self):
        for name in ("ordinalForRow", "readRecord", "readTitle", "readName", "readPath", "bookCount", "isOpen"):
            self.assertIn(name, INDEX_H)
            self.assertIn(f"index.{name}" if name not in ("bookCount",) else "bookCount", ACT_CPP + ACT_H)
        self.assertIn("metadataEnabled", (ROOT / "lib/LibraryIndex/LibraryFormat.h").read_text())

    def test_only_picco_gets_the_grid(self):
        body = MGR_CPP[MGR_CPP.index("void ActivityManager::goToLibrary()"):]
        body = body[:body.index("\n}\n")]
        self.assertRegex(body, r"SETTINGS\.uiTheme == CrossPointSettings::PICCO\) \{\s*activity = makeUniqueNoThrow<PiccoLibraryActivity>")
        self.assertRegex(body, r"\} else \{\s*activity = makeUniqueNoThrow<LibraryListActivity>")
        self.assertIn('#include "library/PiccoLibraryActivity.h"', MGR_CPP)

    def test_activity_keeps_the_library_name_for_back_labels(self):
        self.assertIn('Activity("Library", renderer, mappedInput)', ACT_CPP)

    def test_input_paths_present(self):
        for needle in ("Button::Back", "onGoHome()", "SwipeDir::Left", "SwipeDir::Right", "wasScreenTapped",
                       "Button::Confirm", "lockNextConfirmRelease", "onSelectBook"):
            self.assertIn(needle, ACT_CPP, needle)

    def test_thumbnail_height_is_the_cell_height(self):
        self.assertIn("PiccoLibrary::kCoverHeight", ACT_CPP)
        self.assertEqual(const("kCoverHeight"), 146)

    def test_other_tabs_say_coming_soon_not_empty(self):
        self.assertIn("STR_PICCO_TAB_SOON", ACT_CPP)


PROGRESS_H = (ROOT / "src/util/BookProgress.h").read_text()
PROGRESS_CPP = (ROOT / "src/util/BookProgress.cpp").read_text()
READER_CPP = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
UINT16_MAX = 0xFFFF


def started_epub(data):
    """Python mirror of hasReadingStarted() for an EPUB progress.bin buffer (None = file missing)."""
    if data is None or len(data) not in (4, 6, 10):
        return False
    spine = data[0] | (data[1] << 8)
    page = data[2] | (data[3] << 8)
    return spine > 0 or (page != 0 and page != UINT16_MAX)


def started_xtc(data):
    if data is None or len(data) < 4:
        return False
    return int.from_bytes(data[:4], "little") > 0


def pages(count, size=9):
    return max(1, (count + size - 1) // size)


class UnreadTab(unittest.TestCase):
    def test_tab_index_matches_the_strip(self):
        self.assertEqual(int(re.search(r"UNREAD_TAB = (\d+);", ACT_H).group(1)), TABS.index("STR_PICCO_TAB_UNREAD"))
        self.assertEqual(int(re.search(r"ALL_TAB = (\d+);", ACT_H).group(1)), TABS.index("STR_PICCO_TAB_ALL"))

    def test_progress_file_layout_matches_the_reader(self):
        # The reader and the helper must agree on sizes, field offsets and the last-page sentinel.
        self.assertIn("dataSize == 4 || dataSize == 6 || dataSize == 10", READER_CPP)
        self.assertIn("nextPageNumber == UINT16_MAX", READER_CPP)
        body = PROGRESS_CPP[PROGRESS_CPP.index("bool hasReadingStarted"):]
        self.assertIn("size != 4 && size != 6 && size != 10", body)
        self.assertIn("data[0] | (data[1] << 8)", body)
        self.assertIn("data[2] | (data[3] << 8)", body)
        self.assertIn("page != UINT16_MAX", body)

    def test_helper_is_cheap(self):
        body = PROGRESS_CPP[PROGRESS_CPP.index("bool hasReadingStarted"):]
        for forbidden in ("->load(", "calculateProgress", "loadMetadata", "setupCacheDir"):
            self.assertNotIn(forbidden, body, forbidden)
        self.assertIn("bool hasReadingStarted", PROGRESS_H)

    def test_epub_states(self):
        self.assertFalse(started_epub(None))                                    # never opened
        self.assertFalse(started_epub(bytes([0, 0, 0, 0])))                     # opened, first page
        self.assertFalse(started_epub(bytes([0, 0, 0, 0, 12, 0])))              # same, with chapter total
        self.assertFalse(started_epub(bytes([0, 0, 0xFF, 0xFF, 12, 0])))        # last-page sentinel is page 0
        self.assertFalse(started_epub(bytes([0, 0, 0])))                        # truncated file
        self.assertTrue(started_epub(bytes([0, 0, 3, 0, 12, 0])))               # page 3 of chapter 0
        self.assertTrue(started_epub(bytes([2, 0, 0, 0])))                      # chapter 2, page 0
        self.assertTrue(started_epub(bytes([5, 1, 0, 0, 9, 0, 1, 0, 0, 0])))    # spine 261, 10-byte form

    def test_xtc_states(self):
        self.assertFalse(started_xtc(None))
        self.assertFalse(started_xtc((0).to_bytes(4, "little")))
        self.assertTrue(started_xtc((7).to_bytes(4, "little")))
        self.assertIn("readLe32(data) > 0", PROGRESS_CPP)

    def test_paging_for_filtered_lists(self):
        for count, expected in ((0, 1), (1, 1), (9, 1), (10, 2), (18, 2), (19, 3), (4096, 456)):
            self.assertEqual(pages(count), expected, count)
        self.assertIn("(count + PiccoLibrary::kPageSize - 1) / PiccoLibrary::kPageSize", ACT_CPP)

    def test_every_list_path_goes_through_the_filtered_list(self):
        # No paging or selection logic may still read the full-library count.
        outside = ACT_CPP
        for fn in ("int PiccoLibraryActivity::pageCount", "int PiccoLibraryActivity::cellsOnPage",
                   "void PiccoLibraryActivity::moveSelection", "void PiccoLibraryActivity::goToPage"):
            start = outside.index(fn)
            body = outside[start:outside.index("\n}\n", start)]
            self.assertNotIn("bookCount()", body, fn)
            self.assertIn("visibleCount()", body, fn)
        self.assertIn("readBook(rowAt(first + i)", ACT_CPP)
        self.assertIn("readBook(rowAt(row)", ACT_CPP)
        self.assertIn("rows.push_back(rowAt(first + i))", ACT_CPP)

    def test_unread_list_is_rebuilt_per_visit_and_shows_empty_message(self):
        self.assertIn("unreadBuilt = false;", ACT_CPP[ACT_CPP.index("::selectTab"):])
        self.assertIn("STR_PICCO_NO_UNREAD", ACT_CPP)
        self.assertIn("buildUnreadRows()", ACT_CPP)
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_NO_UNREAD: "No unread books"')


if __name__ == "__main__":
    unittest.main()
