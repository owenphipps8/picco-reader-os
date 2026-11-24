"""Expanded series screen (B3): geometry measured from design/screenshots/04_series_Oz.png and the prototype CSS,
the header band, the strip states, series ordering, and the wiring from the Library stack to the new screen."""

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
MOCK = DESIGN / "screenshots" / "04_series_Oz.png"
PROTO = DESIGN / "prototype.html"
VIEW_H = (ROOT / "src/components/themes/picco/PiccoSeriesView.h").read_text()
VIEW_CPP = (ROOT / "src/components/themes/picco/PiccoSeriesView.cpp").read_text()
THEME_H = (ROOT / "src/components/themes/picco/PiccoTheme.h").read_text()
THEME_CPP = (ROOT / "src/components/themes/picco/PiccoTheme.cpp").read_text()
ACT_H = (ROOT / "src/activities/library/PiccoSeriesActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoSeriesActivity.cpp").read_text()
LIB_ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
LIB_ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
LIB_CPP = (ROOT / "src/components/themes/picco/PiccoLibrary.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"


def const(name, src=None):
    src = VIEW_H if src is None else src
    m = re.search(rf"constexpr int {name} = ([^;/]+);", src)
    expr = m.group(1).strip()
    if re.fullmatch(r"-?\d+", expr):
        return int(expr)
    for op in ("+", "*"):
        if op in expr:
            a, b = [t.strip() for t in expr.split(op)]
            av = int(a) if a.isdigit() else const(a, src)
            bv = int(b) if b.isdigit() else const(b, src)
            return av + bv if op == "+" else av * bv
    raise ValueError(expr)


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


def text_width(px, style, text):
    f = TTFont(ROBOTO / f"Roboto-{style}.ttf")
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


def cover_x(col):
    return const("kFirstColumnX") + col * const("kColumnPitch")


def cover_y(row):
    return const("kFirstRowY") + row * const("kRowPitch")


@unittest.skipUnless(MOCK.is_file() and np is not None, "04_series_Oz.png or numpy/Pillow missing")
class MatchesMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ink = np.array(Image.open(MOCK).convert("L")) < 128

    def test_header_band_and_rule(self):
        rows = {a: b for a, b in runs(self.ink[:, 5:475].all(axis=1))}
        top = const("kStatusBarHeight") + const("kBandHeight")
        self.assertEqual(rows.get(top - 3), top - 1)  # 3 px rule closing the band: rows 115..117
        self.assertEqual(const("kGridTop"), top)
        self.assertEqual(const("kFirstRowY"), top + 22)  # .sgrid padding-top

    def test_cover_boxes_and_columns(self):
        for col in range(3):
            x = cover_x(col)
            y = cover_y(0)
            mid = self.ink[y + 100, :]
            self.assertTrue(mid[x] and mid[x + 1], f"left frame col {col}")
            self.assertTrue(mid[x + const("kCoverWidth") - 1] and mid[x + const("kCoverWidth") - 2], f"right frame col {col}")
            self.assertFalse(mid[x - 1] and mid[x - 2] and mid[x - 3])
        for row in range(2):
            y = cover_y(row)
            for col in range(3):
                x = cover_x(col)
                colpix = self.ink[:, x + 80]
                self.assertTrue(colpix[y] and colpix[y + 1], f"top frame {row},{col}")
                self.assertTrue(colpix[y + const("kCoverHeight") - 1], f"bottom frame {row},{col}")
        self.assertEqual(cover_y(1) - cover_y(0), 300)

    def test_number_badge_on_a_white_cover(self):
        # Cover 5 (Road to Oz, row 2, column 2) is white at the corner, so the badge block is unambiguous.
        x, y = cover_x(1), cover_y(1)
        text = "#5"
        width = round(text_width(15, "Bold", text)) + 2 * const("kBadgePadX")
        block = self.ink[y:y + 40, x:x + 60]
        self.assertTrue(block[2, 2] and block[10, 2])
        col = runs(block[:, 2])
        self.assertEqual(col[0], (0, const("kBadgeHeight") - 1))  # 24 px tall, flush with the cover corner
        row = runs(block[1, :])
        self.assertTrue(row[0][1] + 1 >= 28)  # mockup block is 29 px wide
        self.assertAlmostEqual(width, 29, delta=3)

    def test_read_strip(self):
        x, y = cover_x(0), cover_y(0)
        sx, sy = x + const("kStripInsetX"), y + const("kStripTop")
        self.assertEqual((sx, sy), (28, 318))
        for dy in (0, 1, 18, 19):  # the top and bottom rows are solid ink
            self.assertTrue(self.ink[sy + dy, sx:sx + const("kStripWidth")].all(), dy)
        middle = self.ink[sy + 5:sy + 15, sx:sx + const("kStripWidth")]
        self.assertGreater(middle.mean(), 0.75)  # ink with white "Read" and "100%" text knocked out
        self.assertFalse(self.ink[sy + const("kStripHeight") + 2, sx + 40])  # white below it, inside the cover

    def test_in_progress_strip(self):
        # Ozma of Oz at 68%: black fill, then a white remainder with a 1 px outline.
        x, y = cover_x(2), cover_y(0)
        sx, sy = x + const("kStripInsetX"), y + const("kStripTop")
        fill = (const("kStripWidth") - 2) * 68 // 100
        self.assertTrue(self.ink[sy + 10, sx + 1 + fill - 2])
        self.assertFalse(self.ink[sy + 10, sx + 1 + fill + 3])
        self.assertTrue(self.ink[sy, sx + const("kStripWidth") - 10])  # top outline over the remainder
        self.assertTrue(self.ink[sy + const("kStripHeight") - 1, sx + const("kStripWidth") - 10])

    def test_unread_strip(self):
        # Dorothy and the Wizard in Oz: white strip, 1 px outline, ink text.
        x, y = cover_x(0), cover_y(1)
        sx, sy = x + const("kStripInsetX"), y + const("kStripTop")
        self.assertTrue(self.ink[sy, sx + 60] and self.ink[sy + const("kStripHeight") - 1, sx + 60])
        self.assertTrue(self.ink[sy + 8, sx] and self.ink[sy + 8, sx + const("kStripWidth") - 1])
        self.assertFalse(self.ink[sy + 5, sx + 90])  # white interior away from the text

    def test_title_label_center(self):
        for row, expect_top in ((0, 356), (1, 656)):
            y = cover_y(row) + const("kCoverHeight")
            rows = [i for i in range(y + 3, y + 40) if self.ink[i, 15:460].any()]
            centre = (rows[0] + rows[-1]) / 2
            self.assertAlmostEqual(centre, y + const("kLabelCenterBelowCover"), delta=4, msg=f"row {row}")
            self.assertAlmostEqual(rows[0], expect_top, delta=3)

    def test_back_link_is_vertically_centered_in_the_taller_band(self):
        rows = [i for i in range(40, 112) if self.ink[i, 18:50].any()]
        centre = (rows[0] + rows[-1]) / 2
        band = const("kStatusBarHeight") + (const("kBandHeight") - 3) / 2
        self.assertAlmostEqual(centre, band, delta=2)

    def test_right_block_geometry(self):
        top = const("kStatusBarHeight")
        right = 480 - const("kSeriesSideInset", THEME_H)
        bar_x = right - const("kSeriesBarWidth", THEME_H)
        bar_y = top + const("kSeriesProgressCenterOffset", THEME_H) - const("kSeriesBarHeight", THEME_H) // 2
        # The mockup bar spans x 318..467, y 87..93.
        self.assertEqual((bar_x, bar_y), (318, 87))
        bar = self.ink[bar_y - 1:bar_y + const("kSeriesBarHeight", THEME_H) + 1, bar_x - 2:right + 2]
        ys = [i + bar_y - 1 for i in range(bar.shape[0]) if bar[i].any()]
        self.assertEqual((ys[0], ys[-1]), (bar_y, bar_y + const("kSeriesBarHeight", THEME_H) - 1))
        xs = np.where(bar.any(axis=0))[0] + bar_x - 2
        self.assertEqual((xs.min(), xs.max()), (bar_x, right - 1))
        # Title ink centre and right edge.
        rows = [i for i in range(40, 80) if self.ink[i, 300:480].any()]
        self.assertAlmostEqual((rows[0] + rows[-1]) / 2, top + const("kSeriesTitleCenterOffset", THEME_H), delta=2.5)
        cols = np.where(self.ink[44:76, 200:480].any(axis=0))[0] + 200
        self.assertAlmostEqual(cols.max(), right - 1, delta=2)
        # "2 of 6 Read" ends where the bar gap begins.
        text_cols = np.where(self.ink[80:100, 150:bar_x - 2].any(axis=0))[0] + 150
        self.assertAlmostEqual(text_cols.max(), bar_x - const("kSeriesBarTextGap", THEME_H), delta=3)
        self.assertEqual(const("kSeriesBandHeight", THEME_H), const("kBandHeight"))


@unittest.skipUnless(PROTO.is_file(), "design/prototype.html missing")
class MatchesPrototype(unittest.TestCase):
    def test_css(self):
        src = PROTO.read_text()
        self.assertIn("height:86px;flex:none;display:flex;align-items:center;justify-content:space-between;padding:0 12px;border-bottom:3px solid #000", src)
        self.assertIn(".sgrid{display:grid;grid-template-columns:repeat(3,1fr);grid-auto-rows:300px;padding:22px 10px 0}", src)
        self.assertIn("${cover(b,138,208,", src)
        self.assertEqual((const("kCoverWidth"), const("kCoverHeight"), const("kRowPitch")), (138, 208, 300))
        self.assertIn("padding:3px 6px", src[src.index(".cv .nb"):src.index(".cv .nb") + 120])
        self.assertEqual(const("kBadgePadX"), 6)
        self.assertIn("left:6%;right:6%;bottom:4%;height:20px", src)
        self.assertEqual((const("kStripWidth"), const("kStripHeight")), (118, 20))
        self.assertIn("b.t.replace(/^The /,'')", src)
        self.assertIn("${done} of ${bs.length} Read ${pbar(done/bs.length*100,150)}", src)
        self.assertEqual(const("kSeriesBarWidth", THEME_H), 150)
        self.assertIn("${name} (${bs.length} Books)", src)


class Wiring(unittest.TestCase):
    def test_thumb_height_is_the_cover_height(self):
        self.assertEqual(ACT_CPP.count("PiccoSeriesView::kCoverHeight"), 2)
        self.assertIn("thumbFor(book.path, false, PiccoSeriesView::kCoverHeight)", ACT_CPP)
        self.assertIn("PiccoLibraryActivity::thumbFor(books[bookIndex].path, true, PiccoSeriesView::kCoverHeight)", ACT_CPP)
        self.assertIn("static std::string thumbFor(", LIB_ACT_H.split("private:")[0])  # public

    def test_stack_opens_the_series_screen_and_never_a_book(self):
        body = LIB_ACT_CPP[LIB_ACT_CPP.index("void PiccoLibraryActivity::openBookAt"):]
        body = body[:body.index("onSelectBook")]
        self.assertIn("openStack(*tile);", body)
        self.assertLess(body.index("openStack"), body.index("readBook"))
        self.assertNotIn("SERIES_VIEW_SOON", LIB_ACT_CPP)
        self.assertNotIn("SERIES_VIEW_SOON", ENGLISH)

    def test_open_stack_sorts_and_pushes_with_a_refresh_handler(self):
        body = LIB_ACT_CPP[LIB_ACT_CPP.index("void PiccoLibraryActivity::openStack"):]
        body = body[:body.index("int PiccoLibraryActivity::finishedBooksIn")]
        self.assertIn("RenderLock lock(*this);", body)
        self.assertIn("series::sortSeriesBooks(members);", body)
        self.assertIn("startActivityForResult(makeUniqueNoThrow<PiccoSeriesActivity>", body)
        self.assertIn("std::fill(finishedBySeries.begin(), finishedBySeries.end(), -1)", body)
        self.assertLess(body.index("RenderLock lock"), body.index("sortSeriesBooks"))

    def test_back_returns_and_the_back_link_tap_is_registered(self):
        self.assertIn("MappedInputManager::Button::Back", ACT_CPP)
        self.assertIn("finish();", ACT_CPP)
        self.assertIn("HeaderBackTapTarget::set(0, top, leadingReserve, contentHeight);", THEME_CPP)
        # The label comes from the parent activity name, which the Library registers as "Library".
        self.assertIn('if (name == "Library") return tr(STR_LIBRARY);', THEME_CPP)
        self.assertIn('Activity("Library", renderer, mappedInput)', LIB_ACT_CPP)

    def test_confirm_release_is_swallowed_on_entry(self):
        self.assertIn("lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);", ACT_CPP)

    def test_footer_only_when_more_than_one_page(self):
        self.assertIn("if (view.pageCount > 1) PiccoLibrary::drawFooter(renderer, view.page, view.pageCount);", VIEW_CPP)
        self.assertIn("if (pageCount() > 1) {", ACT_CPP)
        self.assertIn("if (bookCount() == 0 || pageCount() < 2) return;", ACT_CPP)
        # Two rows of 300 px from the grid top end above the footer rule.
        self.assertLessEqual(const("kFirstRowY") + const("kRows") * const("kRowPitch"), const("kFooterRuleY"))
        self.assertEqual(const("kPageSize"), 6)

    def test_page_math(self):
        def pages(n):
            return max(1, (n + 5) // 6)
        for n, expected in ((0, 1), (1, 1), (6, 1), (7, 2), (12, 2), (13, 3)):
            self.assertEqual(pages(n), expected)
        self.assertIn("(bookCount() + PiccoSeriesView::kPageSize - 1) / PiccoSeriesView::kPageSize", ACT_CPP)

    def test_strip_states(self):
        self.assertIn("if (progress >= 100) {", VIEW_CPP)
        self.assertIn("if (progress <= 0) {", VIEW_CPP)
        self.assertIn('"100%"', VIEW_CPP)
        # An unknown progress (-1, no saved position) reads as Unread, like a book at 0%.
        self.assertIn("cell.progress = progress[", ACT_CPP)

    def test_strings_exist_and_formats_match_the_mockup(self):
        for source in (VIEW_CPP, ACT_CPP, THEME_CPP):
            for key in re.findall(r"tr\((STR_\w+)\)", source):
                self.assertRegex(ENGLISH, rf"(?m)^{key}:", key)
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_SERIES_TITLE: "%s \(%d Books\)"$')
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_SERIES_PROGRESS: "%d of %d Read"$')
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_STATUS_READ: "Read"$')
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_STATUS_UNREAD: "Unread"$')

    def test_tr_gets_bare_ids_only(self):
        for text in (VIEW_CPP, ACT_CPP, THEME_CPP, LIB_ACT_CPP, LIB_CPP):
            for arg in re.findall(r"\btr\(([^()]*)\)", text):
                self.assertRegex(arg, r"^STR_[A-Z0-9_]+$", f"tr({arg})")

    def test_sizes_used_are_built(self):
        used = set(int(m) for src in (VIEW_CPP, THEME_CPP) for m in re.findall(r"PICCO_UI_(\d+)_FONT_ID", src))
        self.assertTrue(used <= {15, 17, 18, 20, 26}, used)

    def test_no_float_printf(self):
        # The firmware's printf has no float support; series numbers go through formatSeriesNumber.
        for src in (VIEW_CPP, ACT_CPP):
            self.assertNotRegex(src, r"%[0-9.]*[fgeE]")
        self.assertIn("formatSeriesNumber(book.number)", ACT_CPP)

    def test_view_clears_the_status_strip_and_band_order(self):
        self.assertLess(ACT_CPP.index("GUI.drawHeader"), ACT_CPP.index("drawSeriesBand"))
        self.assertIn("PiccoDesign::kStatusBarHeight", ACT_CPP)


if __name__ == "__main__":
    unittest.main()
