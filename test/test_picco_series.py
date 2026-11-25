"""Series data layer (B1) and Series tab grid (B2).

B1: compiles and runs the C++ core test under sanitizers, and checks the firmware's real ContentOpfParser against
real EPUB archives (the repo's test EPUBs plus generated Calibre and EPUB 3 style books).
B2: stack geometry and badge measured from the 03_library.png mockup and the prototype CSS, plus wiring checks.
"""

import re
import shutil
import subprocess
import tempfile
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
MOCK = DESIGN / "screenshots" / "03_library.png"
PROTO = DESIGN / "prototype.html"
LIB_H = (ROOT / "src/components/themes/picco/PiccoLibrary.h").read_text()
LIB_CPP = (ROOT / "src/components/themes/picco/PiccoLibrary.cpp").read_text()
ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
STORE_CPP = (ROOT / "src/util/SeriesStore.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
SERIES_DIR = ROOT / "test" / "series_index"
EPUBS = ROOT / "test" / "epubs"
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
GXX = shutil.which("g++")


def const(name):
    m = re.search(rf"constexpr int {name} = ([^;]+);", LIB_H)
    expr = m.group(1).strip()
    if re.fullmatch(r"\d+", expr):
        return int(expr)
    a, b = [t.strip() for t in expr.split("*")]
    return const(a) * const(b)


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


@unittest.skipUnless(GXX, "g++ not available")
class CoreAndRealEpubs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="series_test_"))
        core = cls.tmp / "core"
        r = subprocess.run(
            [GXX, "-std=c++20", "-Wall", "-Wextra", "-pedantic", "-Werror", "-fsanitize=address,undefined",
             f"-I{ROOT / 'lib/SeriesIndex'}", str(SERIES_DIR / "SeriesCoreTest.cpp"),
             str(ROOT / "lib/SeriesIndex/SeriesCore.cpp"), "-o", str(core)],
            capture_output=True, text=True)
        assert r.returncode == 0, r.stderr
        cls.core = core
        probe = cls.tmp / "probe"
        r = subprocess.run(
            [GXX, "-std=c++20", "-O1", f"-I{SERIES_DIR / 'stubs'}", f"-I{ROOT / 'lib/Epub/Epub/parsers'}",
             f"-I{ROOT / 'lib/XmlParserUtils'}", f"-I{ROOT}", f"-I{ROOT / 'lib'}", str(SERIES_DIR / "OpfSeriesProbe.cpp"),
             str(ROOT / "lib/Epub/Epub/parsers/ContentOpfParser.cpp"), "-lexpat", "-o", str(probe)],
            capture_output=True, text=True)
        assert r.returncode == 0, r.stderr
        cls.probe = probe

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def opf_series(self, epub_path, member_hint=None):
        """Extract the package document from a real EPUB archive and run the firmware's parser on it."""
        with zipfile.ZipFile(epub_path) as z:
            container = z.read("META-INF/container.xml").decode("utf-8")
            opf_name = re.search(r'full-path="([^"]+)"', container).group(1)
            out = self.tmp / (Path(epub_path).stem + ".opf")
            out.write_bytes(z.read(opf_name))
        line = subprocess.run([str(self.probe), str(out)], capture_output=True, text=True, check=True).stdout.strip()
        _, series, number = line.split("\t")
        return series, None if number == "-" else float(number)

    def make_epub(self, name, metadata):
        path = self.tmp / f"{name}.epub"
        opf = f"""<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" xmlns:dc="http://purl.org/dc/elements/1.1/" version="3.0" unique-identifier="id">
<metadata>
<dc:identifier id="id">urn:uuid:{name}</dc:identifier><dc:title>{name}</dc:title><dc:language>en</dc:language>
{metadata}
</metadata><manifest><item id="c" href="c.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="c"/></spine></package>"""
        with zipfile.ZipFile(path, "w") as z:
            z.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
            z.writestr("META-INF/container.xml",
                       '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
                       '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
                       "</rootfiles></container>")
            z.writestr("OEBPS/content.opf", opf)
            z.writestr("OEBPS/c.xhtml", "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>x</p></body></html>")
        return path

    def test_core_host_test_passes_under_sanitizers(self):
        r = subprocess.run([str(self.core)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("all checks passed", r.stdout)

    def test_repo_epubs_have_no_series(self):
        epubs = sorted(EPUBS.glob("*.epub"))
        self.assertGreater(len(epubs), 10)
        for path in epubs:
            self.assertEqual(self.opf_series(path), ("", None), path.name)

    def test_calibre_series_metadata(self):
        path = self.make_epub("oz1", '<meta name="calibre:series" content="Oz"/><meta name="calibre:series_index" content="1.0"/>')
        self.assertEqual(self.opf_series(path), ("Oz", 1.0))
        path = self.make_epub("oz_half", '<meta name="calibre:series" content="Oz"/><meta name="calibre:series_index" content="2.5"/>')
        self.assertEqual(self.opf_series(path), ("Oz", 2.5))

    def test_epub3_collection_metadata(self):
        path = self.make_epub(
            "mb2",
            '<meta property="belongs-to-collection" id="c1">Murderbot Diaries</meta>'
            '<meta refines="#c1" property="collection-type">series</meta>'
            '<meta refines="#c1" property="group-position">2</meta>')
        self.assertEqual(self.opf_series(path), ("Murderbot Diaries", 2.0))

    def test_non_series_collection_is_ignored(self):
        path = self.make_epub(
            "col",
            '<meta property="belongs-to-collection" id="c1">Anthology Set</meta>'
            '<meta refines="#c1" property="collection-type">set</meta>')
        self.assertEqual(self.opf_series(path)[0], "")

    def test_series_without_number(self):
        path = self.make_epub("nonum", '<meta name="calibre:series" content="Oz"/>')
        self.assertEqual(self.opf_series(path), ("Oz", None))

    def test_series_name_goes_through_the_core_rules(self):
        # The device stores normalizeName(series); the grouping key is its case-folded form.
        path = self.make_epub("ws", '<meta name="calibre:series" content="  The   Expanse "/>')
        series, _ = self.opf_series(path)
        self.assertEqual(" ".join(series.split()), "The Expanse")


class DeviceGlue(unittest.TestCase):
    def test_store_reuses_unchanged_books_and_retries_failures(self):
        self.assertIn("series::find(previous, hash, record.fileSize, record.modificationTime)", STORE_CPP)
        self.assertIn("if (readSeries(path, entry)) fresh.push_back(std::move(entry));", STORE_CPP)

    def test_store_writes_atomically_and_bounds_the_read(self):
        self.assertIn("SERIES_TMP_PATH", STORE_CPP)
        self.assertIn("Storage.rename(SERIES_TMP_PATH, SERIES_PATH)", STORE_CPP)
        self.assertIn("size > MAX_FILE_BYTES", STORE_CPP)
        self.assertIn("makeUniqueNoThrow<uint8_t[]>(size)", STORE_CPP)

    def test_only_epubs_are_parsed_and_on_the_heap(self):
        self.assertIn("hasEpubExtension(path)", STORE_CPP)
        self.assertIn("makeUniqueNoThrow<Epub>(path, CACHE_DIR)", STORE_CPP)
        self.assertIn("loadSyncMetadata", STORE_CPP)
        self.assertNotIn("->load(", STORE_CPP)  # never builds the reading cache

    def test_epub_api_used_exists(self):
        epub_h = (ROOT / "lib/Epub/Epub.h").read_text()
        self.assertIn("bool loadSyncMetadata(SyncMetadata& metadata);", epub_h)
        self.assertIn("std::optional<float> seriesIndex;", epub_h)
        index_h = (ROOT / "lib/LibraryIndex/LibraryIndexFile.h").read_text()
        for needle in ("bool readPathHash(", "bool readPath(", "uint16_t ordinalForRow("):
            self.assertIn(needle, index_h)
        fmt = (ROOT / "lib/LibraryIndex/LibraryFormat.h").read_text()
        self.assertIn("uint32_t fileSize;", fmt)
        self.assertIn("uint32_t modificationTime;", fmt)

    def test_book_cap_matches_the_library_index(self):
        fmt = (ROOT / "lib/LibraryIndex/LibraryFormat.h").read_text()
        core = (ROOT / "lib/SeriesIndex/SeriesCore.h").read_text()
        self.assertEqual(re.search(r"CLIX_MAX_RECORDS = (\d+)", fmt).group(1),
                         re.search(r"MAX_BOOKS = (\d+)", core).group(1))


@unittest.skipUnless(MOCK.is_file() and np is not None, "03_library.png or numpy/Pillow missing")
class StackMatchesMockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ink = np.array(Image.open(MOCK).convert("L")) < 128

    def front(self):
        x = const("kFirstColumnX") + (const("kCoverWidth") - const("kStackWidth")) // 2
        return x, const("kFirstRowY"), const("kStackWidth"), const("kStackHeight")

    def test_front_cover_box_is_exact(self):
        x, y, w, h = self.front()
        # Row through the middle of the Oz cover: frame pixels at the left and right edges.
        mid = self.ink[y + h // 2, :]
        self.assertTrue(mid[x] and mid[x + 1] and mid[x + w - 1] and mid[x + w - 2])
        col = self.ink[:, x + w // 2]
        self.assertTrue(col[y] and col[y + 1] and col[y + h - 1] and col[y + h - 2])

    def test_back_layers_are_offset_outlines(self):
        x, y, w, h = self.front()
        off = const("kStackOffset")
        # Right edge ring of each layer (2 px wide) at mid height of the visible part of the layer.
        row = y + h // 2 - const("kStackOffset") * 2
        for layer in (1, 2):
            right = x + w + layer * off  # exclusive right edge of the shifted rectangle
            self.assertTrue(self.ink[row, right - 1] and self.ink[row, right], f"layer {layer}")
            self.assertFalse(self.ink[row, right + 2], f"layer {layer} outside")
        # Bottom ring of layer 1 sits just above the front cover's bottom.
        bottom = y + h - off  # exclusive bottom edge of the shifted rectangle
        col = x + w + 1
        self.assertTrue(self.ink[bottom - 1, col + 3] or self.ink[bottom, col + 3])

    def test_layers_stay_inside_the_cell(self):
        x, y, w, h = self.front()
        self.assertLess(x + w + const("kStackLayers") * const("kStackOffset") + 1, const("kFirstColumnX") + const("kColumnPitch"))
        self.assertGreater(y - const("kStackLayers") * const("kStackOffset") - 1, const("kTabRuleY"))

    def test_stack_bar_and_label_follow_the_shorter_cover(self):
        x, y, w, h = self.front()
        bar_y = y + h + const("kBarGap")
        col = self.ink[:, x + 20]
        self.assertTrue(col[bar_y] and col[bar_y + const("kBarHeight") - 1])
        self.assertFalse(col[bar_y - 2])
        # Label ink sits 14 px below the bar (cap height 11.7 at the mockup's 16.5 px).
        label_rows = [i for i in range(bar_y + const("kBarHeight") + 2, bar_y + 40) if self.ink[i, 40:140].any()]
        centre = (label_rows[0] + label_rows[-1]) / 2
        self.assertAlmostEqual(centre, bar_y + const("kBarHeight") + const("kLabelCenterBelowBar"), delta=4)

    @unittest.skipIf(TTFont is None, "fontTools not installed")
    def test_badge_box(self):
        x, y, w, h = self.front()
        width = round(text_width(15, "Bold", "6 Books")) + 2 * const("kBadgePadX")
        right = x + w + const("kBadgeRightOverhang")
        top = y - const("kBadgeTopOverhang")
        left = right - width
        # The mockup badge: solid black pill, top 142, right 155 (exclusive), 24 px tall.
        col = self.ink[:, right - 6]
        self.assertTrue(col[top + 2], "badge top")
        self.assertTrue(col[top + const("kBadgeHeight") - 3], "badge bottom")
        self.assertFalse(col[top - 1])
        row = self.ink[top + 3, :]
        pill = runs(row[60:170])
        self.assertTrue(any(a + 60 <= left + 14 and b + 60 >= right - 12 for a, b in pill), pill)
        # Width within a few px of the mockup's 73 px pill (82..154).
        self.assertAlmostEqual(width, 73, delta=4)
        self.assertEqual(const("kBadgeHeight"), 24)

    def test_prototype_stack_css(self):
        src = PROTO.read_text()
        self.assertIn("box-shadow:6px -6px 0 -1px #fff,6px -6px 0 1px #000,12px -12px 0 -1px #fff,12px -12px 0 1px #000", src)
        self.assertEqual((const("kStackOffset"), const("kStackLayers")), (6, 2))
        self.assertIn("right:-18px;top:-14px", src)
        self.assertEqual((const("kBadgeRightOverhang"), const("kBadgeTopOverhang")), (18, 14))
        self.assertIn("${cover(bs[0],98,138)}", src)
        self.assertEqual((const("kStackWidth"), const("kStackHeight")), (98, 138))
        self.assertIn("${bs.length} Books", src)
        self.assertIn("(${bs.length})", src)


class Wiring(unittest.TestCase):
    def test_series_tab_is_index_one_and_in_the_list_tabs(self):
        self.assertEqual(int(re.search(r"SERIES_TAB = (\d+);", ACT_H).group(1)), 1)
        self.assertRegex(ACT_H, r"isListTab\(\) const \{ return activeTab == ALL_TAB \|\| activeTab == SERIES_TAB")

    def test_series_built_once_per_screen_and_not_reset_by_tab_switch(self):
        body = ACT_CPP[ACT_CPP.index("::selectTab"):]
        body = body[:body.index("\n}\n")]
        self.assertNotIn("seriesBuilt", body)
        self.assertIn("activeTab == SERIES_TAB && index.isOpen() && !seriesBuilt", ACT_CPP)

    def test_series_tab_lists_only_stacks(self):
        self.assertIn("series::keepStacksOnly(groups);", ACT_CPP)
        self.assertLess(ACT_CPP.index("series::buildGroups(entries, books)"), ACT_CPP.index("series::keepStacksOnly(groups)"))
        core_h = (ROOT / "lib/SeriesIndex/SeriesCore.h").read_text()
        core_cpp = (ROOT / "lib/SeriesIndex/SeriesCore.cpp").read_text()
        self.assertIn("void keepStacksOnly(Groups& groups);", core_h)
        self.assertIn("t.seriesId < 0", core_cpp)

    def test_empty_series_tab_has_its_own_message(self):
        # Phase C added a third message for the Downloaded tab; the Series and Unread messages are unchanged.
        self.assertRegex(ACT_CPP, r"activeTab == SERIES_TAB\s*\? tr\(STR_PICCO_NO_SERIES\)")
        self.assertRegex(ACT_CPP, r": tr\(STR_PICCO_NO_UNREAD\);")
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_NO_SERIES: "No series found"$')

    def test_stack_tap_never_opens_a_book(self):
        body = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::openBookAt"):]
        body = body[:body.index("onSelectBook")]
        self.assertIn("tile->seriesId >= 0", body)
        self.assertIn("return;", body)
        self.assertLess(body.index("seriesId >= 0"), body.index("readBook"))

    def test_stack_cell_uses_series_name_count_and_finished_share(self):
        for needle in ("cell.title = groups.names[", "cell.stackCount = tile->count", "finishedBooksIn(tile->seriesId) * 100",
                       "height = PiccoLibrary::kStackHeight"):
            self.assertIn(needle, ACT_CPP, needle)
        self.assertIn("loadBookProgress(path) >= 100", ACT_CPP)

    def test_thumbs_are_generated_at_the_height_they_are_drawn(self):
        self.assertIn("thumbFor(path, false, height)", ACT_CPP)
        self.assertIn("thumbFor(paths[i], true, heights[i])", ACT_CPP)
        self.assertIn("front.width, front.height", LIB_CPP)
        self.assertEqual(const("kStackHeight"), 138)

    def test_failed_cover_memory_distinguishes_heights(self):
        self.assertIn("std::vector<uint32_t> noCoverRows", ACT_H)
        self.assertIn("(static_cast<uint32_t>(heights[i]) << 16)", ACT_CPP)

    def test_strings_exist_and_badge_is_a_format(self):
        for key in re.findall(r"tr\((STR_\w+)\)", LIB_CPP + ACT_CPP):
            self.assertRegex(ENGLISH, rf"(?m)^{key}:", key)
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_N_BOOKS: "%d Books"$')

    def test_tr_macro_only_gets_a_bare_string_id(self):
        # tr(id) expands to I18n::get(StrId::id), so anything but a plain STR_ name breaks the build.
        files = [ACT_CPP, LIB_CPP, STORE_CPP, (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text(),
                 (ROOT / "src/components/themes/picco/PiccoHome.cpp").read_text(),
                 (ROOT / "src/components/themes/picco/PiccoTheme.cpp").read_text(),
                 (ROOT / "src/activities/home/HomeActivity.cpp").read_text()]
        for text in files:
            for arg in re.findall(r"\btr\(([^()]*)\)", text):
                self.assertRegex(arg, r"^STR_[A-Z0-9_]+$", f"tr({arg})")

    def test_sizes_used_are_built(self):
        used = {int(m) for m in re.findall(r"PICCO_UI_(\d+)_FONT_ID", LIB_CPP)}
        self.assertTrue(used <= {15, 17, 18, 20, 26}, used)

    def test_stack_selection_stays_below_the_tab_rule(self):
        self.assertIn("kTabRuleY + 2", LIB_CPP)


if __name__ == "__main__":
    unittest.main()
