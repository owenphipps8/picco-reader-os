"""A3: Library Search (on-screen keyboard, live results, header icons).

Run from this directory: python3 test_picco_search.py

The keyboard and field are measured from design/screenshots/05_search.png and the Library header icon from
03_library.png. Matching runs the real library::fold in a host build against the titles and authors of the real
sample books and the repo's real test EPUBs, with expectations computed by an independent Python normaliser.
"""

import re
import shutil
import subprocess
import tempfile
import unicodedata
import unittest
import zipfile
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
SHOT = DESIGN / "screenshots"
PROTO = (DESIGN / "prototype.html").read_text()
SAMPLES = ROOT.parent / "sample-books"
EPUBS = ROOT / "test" / "epubs"
VIEW_H = (ROOT / "src/components/themes/picco/PiccoSearchView.h").read_text()
VIEW_CPP = (ROOT / "src/components/themes/picco/PiccoSearchView.cpp").read_text()
LIB_H = (ROOT / "src/components/themes/picco/PiccoLibrary.h").read_text()
LIB_CPP = (ROOT / "src/components/themes/picco/PiccoLibrary.cpp").read_text()
LIB_ACT = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
SEARCH_CPP = (ROOT / "src/activities/library/PiccoSearchActivity.cpp").read_text()
KB_H = (ROOT / "lib/SearchCore/KeyboardModel.h").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
GXX = shutil.which("g++")
NEW_FILES = [
    "src/components/themes/picco/PiccoSearchView.h", "src/components/themes/picco/PiccoSearchView.cpp",
    "src/activities/library/PiccoSearchActivity.h", "src/activities/library/PiccoSearchActivity.cpp",
    "lib/SearchCore/SearchCore.h", "lib/SearchCore/SearchCore.cpp", "lib/SearchCore/KeyboardModel.h",
    "lib/SearchCore/KeyboardModel.cpp", "src/activities/library/PiccoLibraryActivity.cpp",
    "src/components/themes/picco/PiccoLibrary.cpp",
]


def const(text, name):
    m = re.search(rf"constexpr int {name} = ([^;]+);", text)
    expr = re.sub(r"\b(k[A-Z]\w*)\b", lambda t: str(const(text, t.group(1))), m.group(1).strip())
    return int(eval(expr, {}, {}))


_FONTS = {}


def text_width(px, style, text):
    if style not in _FONTS:
        _FONTS[style] = TTFont(ROBOTO / f"Roboto-{style}.ttf")
    f = _FONTS[style]
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


def norm(text):
    """Independent normaliser: decompose, drop marks, lowercase, punctuation to spaces."""
    text = unicodedata.normalize("NFKD", text)
    text = "".join(c for c in text if not unicodedata.combining(c)).lower()
    return " ".join(re.sub(r"[^\w']", " ", text).split())


def epub_meta(path):
    with zipfile.ZipFile(path) as z:
        container = z.read("META-INF/container.xml").decode("utf-8")
        opf = z.read(re.search(r'full-path="([^"]+)"', container).group(1)).decode("utf-8")
    title = re.search(r"<dc:title[^>]*>([^<]+)</dc:title>", opf)
    creator = re.search(r"<dc:creator[^>]*>([^<]+)</dc:creator>", opf)
    return (title.group(1).strip() if title else Path(path).stem, creator.group(1).strip() if creator else "")


def real_books():
    out = []
    for folder in (SAMPLES, EPUBS):
        for p in sorted(folder.glob("*.epub")):
            try:
                out.append((p.name,) + epub_meta(p))
            except Exception:
                pass
    return out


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


@unittest.skipUnless(GXX, "g++ not available")
class HostCore(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="search_test_"))
        cls.exe = cls.tmp / "sc"
        r = subprocess.run(
            [GXX, "-std=c++20", "-Wall", "-Wextra", "-pedantic", "-Werror", "-fsanitize=address,undefined",
             f"-I{ROOT / 'lib/SearchCore'}", f"-I{ROOT / 'lib/LibraryIndex'}", f"-I{ROOT / 'lib/Utf8'}",
             str(ROOT / "test/search_core/SearchCoreTest.cpp"), str(ROOT / "lib/SearchCore/SearchCore.cpp"),
             str(ROOT / "lib/SearchCore/KeyboardModel.cpp"), str(ROOT / "lib/LibraryIndex/LibraryText.cpp"),
             str(ROOT / "lib/Utf8/Utf8.cpp"), "-o", str(cls.exe)], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def layout(self, name):
        out = subprocess.run([str(self.exe), "--layout", name], capture_output=True, text=True, check=True).stdout
        keys = []
        for line in out.strip().splitlines():
            action, ch, x, y, w, h = line.split("\t")
            keys.append((action, ch, int(x), int(y), int(w), int(h)))
        return keys

    def search(self, query, books):
        text = "".join(f"{t}\t{a}\n" for _, t, a in books)
        out = subprocess.run([str(self.exe), "--search", query], input=text, capture_output=True, text=True,
                             check=True).stdout.split()
        return [int(n) for n in out]

    def test_core_self_checks(self):
        r = subprocess.run([str(self.exe)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("OK", r.stdout)

    def test_real_books_are_found_by_title_author_and_any_order(self):
        books = real_books()
        self.assertGreaterEqual(len(books), 5, "need the real sample and test books")
        for _, title, author in books:
            words = norm(title).split()
            if not words:
                continue
            expected = lambda q: [i for i, (_, t, a) in enumerate(books)
                                  if all(w in norm(t + " " + a) for w in norm(q).split())]
            queries = [title.upper(), words[-1], " ".join(reversed(words[:3]))]
            if author:
                surname = norm(author).split()[-1]
                queries += [surname, f"{surname} {words[0]}", f"{words[0]} {surname}"]
            for q in queries:
                if not norm(q):
                    continue
                got = self.search(q, books)
                self.assertEqual(got, expected(q), f"query {q!r}")
                if q in (title, title.upper()):
                    self.assertIn([b[1] for b in books].index(title), got, f"{title!r} must find itself")

    def test_real_books_negative_and_partial_queries(self):
        books = real_books()
        self.assertEqual(self.search("qqqzzzxxx", books), [])
        self.assertEqual(self.search("", books), [])
        self.assertEqual(self.search("   ", books), [])
        title = books[0][1]
        prefix = norm(title).split()[0][:3]
        self.assertIn(0, self.search(prefix, books), "a half typed word matches")

    def test_keyboard_matches_the_mockup(self):
        if Image is None:
            self.skipTest("PIL not available")
        im = np.array(Image.open(SHOT / "05_search.png").convert("L")).astype(int)
        ink = im < 110
        alpha = self.layout("alpha")
        self.assertEqual(len(alpha), 10 + 9 + 7 + 2 + 3)
        for action, ch, x, y, w, h in alpha:
            label = f"{action}:{ch} at {x},{y} {w}x{h}"
            mid_y, mid_x = y + h // 2, x + w // 2
            # Frame: 2 px ink on all four sides (looked for at points away from the corner curves and glyphs).
            self.assertTrue(ink[y:y + 2, x + w // 4].all() or ink[y:y + 2, x + 3 * w // 4].all(), f"top {label}")
            self.assertTrue(ink[y + h - 2:y + h, x + w // 4].all() or ink[y + h - 2:y + h, x + 3 * w // 4].all(),
                            f"bottom {label}")
            self.assertTrue(ink[y + h // 4, x:x + 2].all(), f"left {label}")
            self.assertTrue(ink[y + h // 4, x + w - 2:x + w].all(), f"right {label}")
            # Just outside the frame is background, not ink.
            self.assertFalse(ink[y - 2, x + w // 4], f"above {label}") if y > 560 else None
            self.assertFalse(ink[y + h // 4, x - 2], f"outside left {label}")
            self.assertFalse(ink[y + h // 4, x + w + 1], f"outside right {label}")
        # Every inked key edge of the mockup keyboard belongs to a modelled key: count top edges per row.
        for row_top in (568, 624, 680, 736):
            expected = sorted(x for _, _, x, y, _, _ in alpha if y == row_top)
            mask = ink[row_top + 1, :]
            starts = [r[0] for r in runs(mask) if r[1] - r[0] >= 20]
            # Each key's top edge is one run of about its width minus the corner radii.
            self.assertEqual(len(starts), len(expected), f"row {row_top}: {starts} vs {expected}")
            for s, e in zip(starts, expected):
                self.assertLessEqual(abs(s - (e + 6)), 3, f"row {row_top} key at {e}")
        # Panel rule: a full width ink row at the top, background above it.
        self.assertTrue(ink[557, :].all())
        self.assertFalse(ink[556, 100:380].any())

    def test_numeric_layout_fits_and_does_not_collide(self):
        num = self.layout("num")
        self.assertEqual(len(num), 10 + 10 + 9 + 1 + 3)
        for action, ch, x, y, w, h in num:
            self.assertGreaterEqual(x, 0)
            self.assertLessEqual(x + w, 480)
        chars = "".join(ch for a, ch, *_ in num if a == "char")
        self.assertEqual(chars, "1234567890" + "-/:;()$&@." + ",?!'#%*+=")


@unittest.skipUnless(np is not None, "numpy/PIL not available")
class Mockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ink = np.array(Image.open(SHOT / "05_search.png").convert("L")).astype(int) < 110
        cls.lib = np.array(Image.open(SHOT / "03_library.png").convert("L")).astype(int) < 110

    def test_field_box(self):
        x, y, w, h = (const(VIEW_H, n) for n in ("kFieldX", "kFieldY", "kFieldWidth", "kFieldHeight"))
        ink = self.ink
        self.assertTrue(ink[y:y + 2, x + 60:x + w - 60].all(), "top frame")
        self.assertTrue(ink[y + h - 2:y + h, x + 60:x + w - 60].all(), "bottom frame")
        self.assertTrue(ink[y + 20:y + h - 20, x:x + 2].all(), "left frame")
        self.assertTrue(ink[y + 20:y + h - 20, x + w - 2:x + w].all(), "right frame")
        self.assertFalse(ink[y - 3, x + 60:x + w - 60].any())
        self.assertFalse(ink[y + h + 2, x + 60:x + w - 60].any())

    def test_caret_and_icon_positions(self):
        ink = self.ink
        cx = const(VIEW_H, "kTextX")
        ch = const(VIEW_H, "kCaretHeight")
        cy = const(VIEW_H, "kFieldY") + const(VIEW_H, "kFieldHeight") // 2
        top = const(VIEW_H, "kCaretY")
        self.assertTrue(ink[top:top + ch, cx:cx + const(VIEW_H, "kCaretWidth")].all(), "caret rectangle is ink")
        self.assertFalse(ink[top - 2, cx], "caret is not taller")
        self.assertFalse(ink[top + ch + 1, cx])
        # Magnifier bounding box centre = field icon centre.
        region = ink[108:152, 24:62]
        ys, xs = np.nonzero(region)
        bx0, bx1, by0, by1 = xs.min() + 24, xs.max() + 24, ys.min() + 108, ys.max() + 108
        self.assertLessEqual(abs((bx0 + bx1) / 2 - const(VIEW_H, "kFieldIconCenterX")), 2)
        self.assertLessEqual(abs((by0 + by1) / 2 - cy), 2)

    def icon_bbox(self, size, cx, cy):
        """Bounding box of the magnifier as PiccoSearchView::drawSearchIcon constructs it."""
        x0, y0 = cx - size // 2, cy - size // 2
        stroke = max(2, size // 12)
        ccx, ccy = x0 + size * 21 // 48, y0 + size * 21 // 48
        r = size * 13 // 48
        hx1, hy1 = x0 + size * 21 // 24, y0 + size * 21 // 24
        half = stroke // 2
        return ccx - r, ccy - r, max(ccx + r, hx1 + half), max(ccy + r, hy1 + half)

    def test_field_icon_geometry_matches_mockup(self):
        ys, xs = np.nonzero(self.ink[108:152, 24:62])
        measured = (xs.min() + 24, ys.min() + 108, xs.max() + 24, ys.max() + 108)
        cy = const(VIEW_H, "kFieldY") + const(VIEW_H, "kFieldHeight") // 2
        mine = self.icon_bbox(const(VIEW_H, "kFieldIconSize"), const(VIEW_H, "kFieldIconCenterX"), cy)
        for m, c in zip(measured, mine):
            self.assertLessEqual(abs(int(m) - c), 3, f"{measured} vs {mine}")

    def test_header_search_icon_matches_library_mockup(self):
        ys, xs = np.nonzero(self.lib[36:84, 420:476])
        measured = (xs.min() + 420, ys.min() + 36, xs.max() + 420, ys.max() + 36)
        mine = self.icon_bbox(const(LIB_H, "kSearchIconSize"), const(LIB_H, "kSearchCenterX"),
                              const(LIB_H, "kHeaderIconCenterY"))
        for m, c in zip(measured, mine):
            self.assertLessEqual(abs(int(m) - c), 3, f"{measured} vs {mine}")

    def test_hint_text_position(self):
        rows = [y for y in range(160, 230) if self.ink[y, 100:380].any()]
        cols = [x for x in range(0, 480) if self.ink[170:210, x].any()]
        self.assertLessEqual(abs((cols[0] + cols[-1]) / 2 - 240), 2, "hint is centered")
        self.assertLessEqual(abs((rows[0] + rows[-1]) / 2 - const(VIEW_H, "kHintCenterY")), 2)


@unittest.skipUnless(TTFont, "fontTools not available")
class Layout(unittest.TestCase):
    def test_rows_follow_the_prototype(self):
        self.assertIn("min-height:56px;font-size:18px", PROTO)
        self.assertEqual(const(VIEW_H, "kRowHeight"), 56)
        self.assertEqual(const(VIEW_H, "kRowLeft"), 18)  # .pad is 0 18px
        self.assertEqual(const(VIEW_H, "kRowLeft") * 2 + const(VIEW_H, "kRowWidth"), 480)
        self.assertEqual(const(VIEW_H, "kMaxResults"), 5)
        self.assertIn(".slice(0,5)", PROTO)
        # Results start right under the field's block (field bottom 156 in the mockup).
        self.assertEqual(const(VIEW_H, "kBodyTop"), const(VIEW_H, "kFieldY") + const(VIEW_H, "kFieldHeight"))

    def test_five_rows_fit_above_the_keyboard(self):
        bottom = const(VIEW_H, "kBodyTop") + const(VIEW_H, "kMaxResults") * const(VIEW_H, "kRowHeight")
        self.assertLessEqual(bottom, const(KB_H, "kPanelTop"))

    def test_worst_case_row_fits(self):
        # Fixed parts of a row must leave room for a title and part of an author.
        fixed = text_width(18, "Regular", " (Unread)") + text_width(18, "Regular", " · ") + 90 + 40
        self.assertLess(fixed, const(VIEW_H, "kRowWidth"))
        self.assertLess(text_width(18, "Regular", " (100%)"), text_width(18, "Regular", " (Unread)") + 10)

    def test_field_text_room(self):
        room = (const(VIEW_H, "kClearCenterX") - const(VIEW_H, "kClearSize") // 2 - 8) - const(VIEW_H, "kTextX")
        self.assertGreater(room, 300, "a long query still has room before the clear button")
        for label in ("space", "search", "?123", "abc"):
            self.assertLess(text_width(18, "Regular", label), 64 - 8)

    def test_header_icons_do_not_overlap(self):
        tap = const(LIB_H, "kHeaderIconTapSize")
        opt, srch = const(LIB_H, "kOptionsCenterX"), const(LIB_H, "kSearchCenterX")
        self.assertGreaterEqual(srch - opt, tap, "tap targets do not overlap")
        self.assertLessEqual(srch + tap // 2, 480)
        self.assertGreaterEqual(const(LIB_H, "kHeaderIconCenterY") - tap // 2, 32)


class Wiring(unittest.TestCase):
    def test_library_opens_search_from_the_header_icon_after_the_menu_check(self):
        self.assertIn("PiccoLibrary::searchAt(x, y)", LIB_ACT)
        self.assertIn("makeUniqueNoThrow<PiccoSearchActivity>", LIB_ACT)
        self.assertIn("drawSearchIcon(renderer, kSearchCenterX", LIB_CPP)
        loop = LIB_ACT[LIB_ACT.index("void PiccoLibraryActivity::loop()"):]
        self.assertLess(loop.index("searchAt(x, y)"), loop.index("PiccoLibrary::tabAt"))

    def test_search_activity_behaviour(self):
        for token in ["finish();", "onSelectBook(path)", "index.close();", "search::narrows(lastTokens, tokens)",
                      "library::fold(query)", "ordinalForRow(library::SortOrder::TitleAsc", "kMaxResults",
                      "lockNextConfirmRelease"]:
            self.assertIn(token, SEARCH_CPP + (ROOT / "src/activities/library/PiccoSearchActivity.h").read_text())
        # Results are swapped in under the render lock, after the index scan.
        body = SEARCH_CPP[SEARCH_CPP.index("void PiccoSearchActivity::runSearch"):]
        body = body[:body.index("\n}\n")]
        self.assertLess(body.index("consider(ordinal)"), body.index("RenderLock lock(*this)"))
        # The Go key and Confirm open the first result; Back leaves.
        self.assertIn("openResult(0)", SEARCH_CPP)

    def test_strings_exist(self):
        for key in ["STR_PICCO_SEARCH_HINT", "STR_PICCO_SEARCH_NONE", "STR_PICCO_SEARCH_PERCENT", "STR_PICCO_KEY_SPACE",
                    "STR_PICCO_KEY_SEARCH", "STR_PICCO_KEY_NUM", "STR_PICCO_KEY_ABC"]:
            self.assertRegex(ENGLISH, re.compile(rf'^{key}: "[^"]+"$', re.M), key)
        self.assertIn('STR_PICCO_SEARCH_HINT: "Search titles and authors in your library."', ENGLISH)
        self.assertIn('STR_PICCO_SEARCH_NONE: "No books match."', ENGLISH)
        self.assertRegex(ENGLISH, re.compile(r'^STR_SEARCH: "Search"$', re.M))

    def test_tr_takes_only_bare_ids_and_no_forbidden_characters(self):
        for rel in NEW_FILES:
            text = (ROOT / rel).read_text()
            for m in re.finditer(r"\btr\(([^)]*)\)", text):
                self.assertRegex(m.group(1), r"^STR_[A-Z0-9_]+$", f"{rel}: tr({m.group(1)})")
            self.assertNotIn("—", text, rel)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF☀-➿]", text), rel)
        picco = "\n".join(x for x in ENGLISH.splitlines() if x.startswith("STR_PICCO_"))
        self.assertNotIn("—", picco)

    def test_no_float_printf(self):
        for rel in NEW_FILES:
            text = (ROOT / rel).read_text()
            self.assertFalse(re.search(r"%\.?\d*[fFgGeE]\b", text), rel)


if __name__ == "__main__":
    unittest.main()
