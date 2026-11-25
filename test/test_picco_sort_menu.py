"""A4: Library sort menu, Refresh Library and the card fingerprint.

Run from this directory: python3 test_picco_sort_menu.py

The fingerprint header is compiled and run on the host, and its sums are compared with an independent Python
implementation over the real sample books and the repo's real test EPUBs (real names, sizes and modification times).
Menu geometry is checked against the real fonts and the real strings.
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

try:
    from fontTools.ttLib import TTFont
except ImportError:  # pragma: no cover
    TTFont = None

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT.parent / "sample-books"
EPUBS = ROOT / "test" / "epubs"
MENU_H = (ROOT / "src/components/themes/picco/PiccoSortMenu.h").read_text()
MENU_CPP = (ROOT / "src/components/themes/picco/PiccoSortMenu.cpp").read_text()
LIB_H = (ROOT / "src/components/themes/picco/PiccoLibrary.h").read_text()
LIB_CPP = (ROOT / "src/components/themes/picco/PiccoLibrary.cpp").read_text()
ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
BUILDER_H = (ROOT / "lib/LibraryIndex/LibraryBuilder.h").read_text()
BUILDER_CPP = (ROOT / "lib/LibraryIndex/LibraryBuilder.cpp").read_text()
SETTINGS_H = (ROOT / "src/CrossPointSettings.h").read_text()
SETTINGS_LIST = (ROOT / "src/SettingsList.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
ROBOTO = ROOT / "lib/EpdFont/builtinFonts/source/Roboto"
GXX = shutil.which("g++")
NEW_FILES = [
    "src/components/themes/picco/PiccoSortMenu.h", "src/components/themes/picco/PiccoSortMenu.cpp",
    "lib/LibraryIndex/LibraryFingerprint.h", "lib/LibraryIndex/LibrarySortChoice.h",
    "src/activities/library/PiccoLibraryActivity.cpp", "src/components/themes/picco/PiccoLibrary.cpp",
]


def const(text, name):
    m = re.search(rf"constexpr int {name} = ([^;]+);", text)
    expr = m.group(1).strip()
    expr = re.sub(r"\b(k[A-Z]\w*)\b", lambda t: str(const(text, t.group(1))), expr)
    return int(eval(expr, {}, {}))  # simple integer arithmetic of earlier constants


def text_width(px, style, text):
    f = TTFont(ROBOTO / f"Roboto-{style}.ttf")
    cmap, hmtx, upm = f.getBestCmap(), f["hmtx"], f["head"].unitsPerEm
    return sum(hmtx[cmap[ord(c)]][0] for c in text) * px / upm


def yaml_str(key):
    return re.search(rf'^{key}: "(.*)"$', ENGLISH, re.M).group(1)


def ref_mix(path, size, mtime):
    """Independent Python implementation of CardFingerprint::mix."""
    M = (1 << 64) - 1
    h = 1469598103934665603
    for b in path.encode():
        h = ((h ^ b) * 1099511628211) & M
    for word in (size, mtime):
        for shift in range(0, 32, 8):
            h = ((h ^ ((word >> shift) & 0xFF)) * 1099511628211) & M
    h ^= h >> 30
    h = (h * 0xBF58476D1CE4E5B9) & M
    h ^= h >> 27
    h = (h * 0x94D049BB133111EB) & M
    h ^= h >> 31
    return h


def ref_fingerprint(files):
    return len(files), sum(ref_mix(*f) for f in files) & ((1 << 64) - 1)


@unittest.skipUnless(GXX, "g++ not available")
class HostCore(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="fp_test_"))
        cls.exe = cls.tmp / "fp"
        r = subprocess.run(
            [GXX, "-std=c++20", "-Wall", "-Wextra", "-pedantic", "-Werror", "-fsanitize=address,undefined",
             f"-I{ROOT / 'lib/LibraryIndex'}", str(ROOT / "test/library_fingerprint/FingerprintTest.cpp"),
             "-o", str(cls.exe)], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def cpp_sum(self, files):
        text = "".join(f"{p}\t{s}\t{m}\n" for p, s, m in files)
        out = subprocess.run([str(self.exe), "--sum"], input=text, capture_output=True, text=True, check=True).stdout
        count, total = out.split()
        return int(count), int(total)

    def real_files(self, folder, card_prefix):
        files = []
        for p in sorted(folder.iterdir()):
            if p.suffix.lower() in (".epub", ".txt", ".md", ".xtc") and p.is_file():
                st = p.stat()
                files.append((f"{card_prefix}/{p.name}", st.st_size, int(st.st_mtime)))
        return files

    def test_core_self_checks(self):
        r = subprocess.run([str(self.exe)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("OK", r.stdout)

    def test_matches_python_reference_on_real_sample_books(self):
        files = self.real_files(SAMPLES, "/Books")
        self.assertGreaterEqual(len(files), 3, "sample books missing")
        self.assertEqual(self.cpp_sum(files), ref_fingerprint(files))

    def test_matches_python_reference_on_real_test_epubs(self):
        files = self.real_files(EPUBS, "/Library/Fiction")
        self.assertGreaterEqual(len(files), 3, "repo test epubs missing")
        self.assertEqual(self.cpp_sum(files), ref_fingerprint(files))

    def test_detects_realistic_card_changes_on_real_files(self):
        files = self.real_files(SAMPLES, "/Books") + self.real_files(EPUBS, "/Library")
        base = self.cpp_sum(files)
        self.assertEqual(base, self.cpp_sum(list(reversed(files))), "order must not matter")
        # A book copied in from a computer.
        added = files + [("/Books/New Book.epub", 123456, 1700000000)]
        self.assertNotEqual(base, self.cpp_sum(added))
        # A book deleted.
        self.assertNotEqual(base, self.cpp_sum(files[1:]))
        # A book replaced by a newer copy with the same name (new date) and one with a new size.
        p, s, m = files[0]
        self.assertNotEqual(base, self.cpp_sum([(p, s, m + 2)] + files[1:]))
        self.assertNotEqual(base, self.cpp_sum([(p, s + 1, m)] + files[1:]))
        # A book moved to another folder.
        self.assertNotEqual(base, self.cpp_sum([("/Moved/" + p.split("/")[-1], s, m)] + files[1:]))


class Wiring(unittest.TestCase):
    def test_sort_setting_is_persisted_and_defaults_to_title_a_to_z(self):
        self.assertIn("uint8_t piccoLibrarySort = 2;", SETTINGS_H)
        self.assertRegex(SETTINGS_LIST, r'&CrossPointSettings::piccoLibrarySort, \{0, 5, 1\}, "piccoLibrarySort"\)')
        # Hidden from the Settings screen: no category argument.
        line = re.search(r"emit\(SettingInfo::Value\(StrId::STR_PICCO_SORT_BY.*?\)\);", SETTINGS_LIST, re.S).group(0)
        self.assertNotIn("STR_CAT_", line)

    def test_sort_order_loaded_on_entry_and_saved_on_change(self):
        self.assertIn("SETTINGS.piccoLibrarySort", ACT_CPP)
        self.assertIn("sanitizeSortSetting(SETTINGS.piccoLibrarySort)", ACT_CPP)
        apply_body = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::applySort"):]
        apply_body = apply_body[:apply_body.index("\n}\n")]
        self.assertIn("saveToFile()", apply_body)
        # The SD write happens after the render lock scope closes.
        self.assertLess(apply_body.index("resetDerivedLists()"), apply_body.index("saveToFile()"))
        self.assertLess(apply_body.index("}\n  // Saved after"), apply_body.index("saveToFile()"))

    def test_sort_values_are_the_library_sort_order_values(self):
        for name, value in [("RecentAsc", 0), ("RecentDesc", 1), ("TitleAsc", 2), ("TitleDesc", 3), ("AuthorAsc", 4),
                            ("AuthorDesc", 5)]:
            self.assertIn(f"static_cast<uint8_t>(library::SortOrder::{name}) == {value}", ACT_CPP)
        enum = (ROOT / "lib/LibraryIndex/LibraryIndexFile.h").read_text()
        order = re.search(r"enum class SortOrder : uint8_t \{(.*?)\};", enum, re.S).group(1)
        names = re.findall(r"^\s*(\w+),", re.sub(r"//.*", "", order), re.M)
        self.assertEqual(names, ["RecentAsc", "RecentDesc", "TitleAsc", "TitleDesc", "AuthorAsc", "AuthorDesc"])

    def test_rows_and_derived_lists_reset_on_resort_and_rebuild(self):
        body = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::resetDerivedLists"):]
        body = body[:body.index("\n}\n")]
        for token in ["selected = 0", "unreadBuilt = false", "seriesBuilt = false", "noCoverRows.clear()",
                      "finishedBySeries.clear()"]:
            self.assertIn(token, body)
        # A5 moved the rebuild into rebuildIndexNow(), which refreshLibrary() calls.
        rebuild = ACT_CPP[ACT_CPP.index("bool PiccoLibraryActivity::rebuildIndexNow"):]
        self.assertIn("resetDerivedLists()", rebuild[:rebuild.index("\n}\n")])
        refresh = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::refreshLibrary"):]
        self.assertIn("rebuildIndexNow()", refresh[:refresh.index("\n}\n")])

    def test_menu_input_is_handled_before_anything_else_in_loop(self):
        loop = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::loop()"):]
        self.assertLess(loop.index("if (menuOpen)"), loop.index("buttonNavigator.onNext"))
        self.assertLess(loop.index("optionsAt(x, y)"), loop.index("PiccoLibrary::tabAt"))
        self.assertIn("PiccoSortMenu::draw(renderer, menu)", ACT_CPP)

    def test_menu_actions(self):
        body = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::activateMenuItem"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("sortSettingAfterTap", body)
        self.assertIn("refreshLibrary()", body)
        # Back closes the sheet instead of leaving the Library; a tap outside the card closes it.
        handler = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::handleMenuInput"):]
        handler = handler[:handler.index("\n}\n")]
        self.assertIn("Button::Back", handler)
        self.assertIn("kOutsideCard", handler)

    def test_menu_item_values_match_sort_key_values(self):
        # activateMenuItem casts the item index to library::SortKey, so the values must line up.
        keys = (ROOT / "lib/LibraryIndex/LibrarySortChoice.h").read_text()
        self.assertIn("Title = 0, Author = 1, Recent = 2", keys)
        self.assertIn("ItemTitle = 0, ItemAuthor = 1, ItemRecent = 2", MENU_H)

    def test_auto_detect_runs_before_the_rebuild_decision_and_saves_after(self):
        body = ACT_CPP[ACT_CPP.index("bool PiccoLibraryActivity::rebuildIndexIfNeeded"):]
        body = body[:body.index("\n}\n")]
        self.assertLess(body.index("scanCardFingerprint"), body.index("buildLibraryIndex"))
        self.assertLess(body.index("buildLibraryIndex"), body.index("saveFingerprint"))
        self.assertIn("loadSavedFingerprint(saved)", body)
        # No saved fingerprint (first run) counts as a change.
        self.assertIn("!library::loadSavedFingerprint(saved) || saved != now", body)

    def test_fingerprint_walk_uses_the_index_build_filters(self):
        scan = BUILDER_CPP[BUILDER_CPP.index("void scanFingerprintDir"):]
        scan = scan[:scan.index("bool scanCardFingerprint")]
        for token in ["isLibrarySkipped(path)", "isHiddenOrSidecar(nameBuf)", "isLibraryBookFile(nameBuf)",
                      "LIBRARY_MAX_DEPTH", "size == 0", "dir.close();"]:
            self.assertIn(token, scan)
        # Only one directory open at a time: subfolders are visited after dir.close().
        self.assertLess(scan.index("dir.close();"), scan.index("scanFingerprintDir(fp, joinLibraryPath"))
        self.assertIn("scanCardFingerprint", BUILDER_H)

    def test_strings_exist(self):
        for key in ["STR_PICCO_SORT_BY", "STR_PICCO_SORT_TITLE", "STR_PICCO_SORT_AUTHOR", "STR_PICCO_SORT_RECENT",
                    "STR_PICCO_SORT_AZ", "STR_PICCO_SORT_ZA", "STR_PICCO_SORT_NEWEST", "STR_PICCO_SORT_OLDEST"]:
            self.assertRegex(ENGLISH, re.compile(rf'^{key}: "[^"]+"$', re.M), key)
        # Refresh reuses the Settings wording and popups.
        self.assertEqual(yaml_str("STR_LIBRARY_REBUILD"), "Refresh Library")
        for key in ["STR_LIBRARY_REBUILDING", "STR_LIBRARY_REBUILD_DONE", "STR_LIBRARY_REBUILD_FAILED"]:
            self.assertIn(key, ACT_CPP)

    def test_tr_takes_only_bare_ids_and_no_forbidden_characters(self):
        for rel in NEW_FILES:
            text = (ROOT / rel).read_text()
            for m in re.finditer(r"\btr\(([^)]*)\)", text):
                self.assertRegex(m.group(1), r"^STR_[A-Z0-9_]+$", f"{rel}: tr({m.group(1)})")
            self.assertNotIn("—", text, rel)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF☀-➿]", text), rel)
        picco = "\n".join(x for x in ENGLISH.splitlines() if x.startswith("STR_PICCO_"))
        self.assertNotIn("\u2014", picco)


@unittest.skipUnless(TTFont, "fontTools not available")
class MenuGeometry(unittest.TestCase):
    def test_card_fits_and_is_centered(self):
        w, h = const(MENU_H, "kScreenWidth"), const(MENU_H, "kScreenHeight")
        x, cw = const(MENU_H, "kCardX"), const(MENU_H, "kCardWidth")
        self.assertEqual(x * 2 + cw, w, "card centered horizontally")
        ch = const(MENU_H, "kTitleRowHeight") + 4 * const(MENU_H, "kItemRowHeight") + const(MENU_H, "kCancelRowHeight")
        self.assertEqual(const(MENU_H, "kCardHeight"), ch)
        y = const(MENU_H, "kCardY")
        self.assertEqual(y, (h - ch) // 2)
        self.assertGreater(y, 90, "clear of the header and tab strip")
        self.assertLess(y + ch, 750, "clear of the footer")

    def test_rows_are_touch_sized(self):
        self.assertGreaterEqual(const(MENU_H, "kItemRowHeight"), 56)
        self.assertGreaterEqual(const(MENU_H, "kCancelRowHeight"), 48)

    def test_active_row_text_fits_for_every_state(self):
        # Widest case: bold label, then direction text and arrow, inside the card.
        label_x = const(MENU_CPP, "kLabelX") if "constexpr int kLabelX = kCardX" not in MENU_CPP else \
            const(MENU_H, "kCardX") + 62
        card_right = const(MENU_H, "kCardX") + const(MENU_H, "kCardWidth")
        arrow = const(MENU_CPP.replace("kCardX", "36"), "kArrowHalfWidth") if False else 6
        detail_right = card_right - 24
        detail_left_limit = {}
        pairs = [("STR_PICCO_SORT_TITLE", ["STR_PICCO_SORT_AZ", "STR_PICCO_SORT_ZA"]),
                 ("STR_PICCO_SORT_AUTHOR", ["STR_PICCO_SORT_AZ", "STR_PICCO_SORT_ZA"]),
                 ("STR_PICCO_SORT_RECENT", ["STR_PICCO_SORT_NEWEST", "STR_PICCO_SORT_OLDEST"])]
        for label_key, detail_keys in pairs:
            label_w = text_width(20, "Bold", yaml_str(label_key))
            for dk in detail_keys:
                detail_w = text_width(17, "Regular", yaml_str(dk))
                detail_left = detail_right - 2 * arrow - 10 - detail_w
                self.assertLess(label_x + label_w + 12, detail_left,
                                f"{label_key} + {dk}: label {label_w:.0f}px, detail starts {detail_left:.0f}")

    def test_title_and_refresh_fit_the_card(self):
        card_inner = const(MENU_H, "kCardWidth") - 28 - 24
        self.assertLess(text_width(20, "Bold", yaml_str("STR_PICCO_SORT_BY")), card_inner)
        self.assertLess(text_width(20, "Regular", yaml_str("STR_LIBRARY_REBUILD")) + 62, card_inner)

    def test_options_icon_sits_in_the_header_clear_of_title_and_tabs(self):
        cx, cy = const(LIB_H, "kOptionsCenterX"), const(LIB_H, "kOptionsCenterY")
        iw, tap = const(LIB_H, "kOptionsIconWidth"), const(LIB_H, "kOptionsTapSize")
        self.assertLessEqual(cx + iw // 2, 480 - 14, "inside the right edge")
        self.assertGreaterEqual(cy - tap // 2, 32, "tap target below the status bar")
        self.assertLess(cy + tap // 2, const(LIB_H, "kTabBandTop") + 1, "tap target does not reach the tabs")
        title_right = 240 + text_width(26, "Bold", "Library") / 2
        self.assertLess(title_right + 12, cx - iw // 2)
        # The search icon of phase A3 goes to the right of this one in the mockup's spot (x about 447).
        self.assertLess(cx + tap // 2, 480)


if __name__ == "__main__":
    unittest.main()
