"""Picco reader menu, first slice (design/screenshots/24_ov_rmenu.png).

Run from this directory: python3 test_picco_reader_menu.py

lib/ReaderMenu is compiled and run on the host. View constants are measured against the mockup. Wiring into the reader
(result type, actions, Undo, the list menu behind More) is checked on source.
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
MOCK = ROOT.parent / "design" / "screenshots" / "24_ov_rmenu.png"
GXX = shutil.which("g++")
CORE = (ROOT / "lib/ReaderMenu/ReaderMenuCore.h").read_text()
VIEW_H = (ROOT / "src/components/themes/picco/PiccoReaderMenuView.h").read_text()
VIEW_CPP = (ROOT / "src/components/themes/picco/PiccoReaderMenuView.cpp").read_text()
ACT_H = (ROOT / "src/activities/reader/PiccoReaderMenuActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/reader/PiccoReaderMenuActivity.cpp").read_text()
READER = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
READER_H = (ROOT / "src/activities/reader/EpubReaderActivity.h").read_text()
MENU_H = (ROOT / "src/activities/reader/EpubReaderMenuActivity.h").read_text()
RESULT_H = (ROOT / "src/activities/ActivityResult.h").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
NEW_FILES = [
    "lib/ReaderMenu/ReaderMenuCore.h", "src/components/themes/picco/PiccoReaderMenuView.h",
    "src/components/themes/picco/PiccoReaderMenuView.cpp", "src/activities/reader/PiccoReaderMenuActivity.h",
    "src/activities/reader/PiccoReaderMenuActivity.cpp", "test/reader_menu/ReaderMenuTest.cpp",
]


def c(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, VIEW_H).group(1))


def core(name):
    return int(re.search(r"constexpr int %s = (\d+);" % name, CORE).group(1))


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
        exe = str(Path(tmp) / "rm")
        subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                        str(ROOT / "lib/ReaderMenu"), str(ROOT / "test/reader_menu/ReaderMenuTest.cpp"), "-o", exe],
                       check=True)
        r = subprocess.run([exe], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, "OK"), r.stdout)


@unittest.skipUnless(np is not None and MOCK.exists(), "numpy, PIL and the mockup are needed")
class Mockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dark = np.array(Image.open(MOCK).convert("L")).astype(int) < 128

    def bbox(self, x0, x1, y0, y1):
        sub = self.dark[y0:y1 + 1, x0:x1 + 1]
        ys = np.where(sub.any(axis=1))[0]
        xs = np.where(sub.any(axis=0))[0]
        return xs.min() + x0, xs.max() + x0, ys.min() + y0, ys.max() + y0

    def test_full_width_rules(self):
        full = [y for y in range(800) if self.dark[y].sum() == 480]
        self.assertIn(c("kHeaderRuleY"), full)
        self.assertIn(c("kFooterRuleY"), full)
        self.assertIn(c("kBarRuleY"), full)

    def test_buttons(self):
        x0, x1, y0, y1 = self.bbox(400, 479, 40, 110)
        self.assertEqual((x0, x1, y0, y1), (c("kAaLeft"), c("kAaLeft") + c("kButtonWidth") - 1, c("kButtonTop"),
                                            c("kButtonTop") + c("kButtonHeight") - 1))
        # More sits left of Aa with a gap, same size and top.
        self.assertEqual(c("kMoreLeft") + c("kButtonWidth") + 10, c("kAaLeft"))

    def test_tab_pill_and_bookmark_button(self):
        x0, _, y0, y1 = self.bbox(15, 330, 120, 170)
        self.assertEqual((x0, y0, y1), (c("kSideInset"), c("kTabPillTop"), c("kTabPillTop") + c("kTabPillHeight") - 1))
        x0, x1, y0, y1 = self.bbox(334, 479, 120, 170)
        self.assertEqual((x0, x1, y0, y1), (c("kBookmarkLeft"), c("kBookmarkLeft") + c("kBookmarkWidth") - 1,
                                            c("kBookmarkTop"), c("kBookmarkTop") + c("kBookmarkHeight") - 1))

    def test_title_and_subtitle_centers(self):
        # First glyphs: the capital T of the title and the digit of the counts line.
        _, _, t0, t1 = self.bbox(20, 41, 45, 90)
        self.assertAlmostEqual((t0 + t1) / 2, c("kTitleCapCenterY"), delta=2)
        _, _, s0, s1 = self.bbox(20, 27, 88, 112)
        self.assertAlmostEqual((s0 + s1) / 2, c("kSubtitleCapCenterY"), delta=2)

    def test_rows(self):
        # The roman numeral I of each row is a clean capital: its ink center is the row's cap center.
        centers = {}
        for i in (0, 1, 2, 3, 8):  # rows whose title starts with the numeral I
            _, _, a, b = self.bbox(20, 25, c("kRowsTop") + i * c("kRowPitch"), c("kRowsTop") + (i + 1) * c("kRowPitch") - 1)
            centers[i] = (a + b) / 2
        for i, center in centers.items():
            self.assertAlmostEqual(center, c("kRowCapCenterY") + i * c("kRowPitch"), delta=1.6, msg=str(i))
        x0, x1, _, _ = self.bbox(0, 479, 195, 220)
        self.assertEqual(x0, c("kSideInset") + 1)  # glyph side bearing
        self.assertAlmostEqual(479 - x1, c("kRowRightInset"), delta=2)

    def test_footer(self):
        x0, x1, y0, y1 = self.bbox(0, 60, 700, 740)
        self.assertAlmostEqual((y0 + y1) / 2, c("kFooterCenterY"), delta=1.5)
        self.assertAlmostEqual((x0 + x1) / 2, c("kArrowLeftX"), delta=1.5)
        self.assertAlmostEqual(x1 - x0 + 1, c("kArrowDepth") + 2, delta=1.5)
        self.assertAlmostEqual(y1 - y0 + 1, 2 * c("kArrowHalfHeight") + 3, delta=2)
        x0, x1, _, _ = self.bbox(420, 479, 700, 740)
        self.assertAlmostEqual((x0 + x1) / 2, c("kArrowRightX"), delta=1.5)
        x0, x1, _, _ = self.bbox(100, 380, 700, 740)
        self.assertAlmostEqual((x0 + x1) / 2, 240, delta=3)  # the text is centered

    def test_bottom_bar(self):
        gray = np.array(Image.open(MOCK).convert("L")).astype(int) < 200
        for name, (a, b), center in (("back", (60, 100), c("kBackCenterX")), ("home", (210, 270), c("kHomeCenterX")),
                                     ("undo", (370, 430), c("kUndoCenterX"))):
            sub = gray[750:795, a:b]
            xs = np.where(sub.any(axis=0))[0] + a
            ys = np.where(sub.any(axis=1))[0] + 750
            self.assertAlmostEqual((xs.min() + xs.max()) / 2, center, delta=2, msg=name)
            self.assertAlmostEqual((ys.min() + ys.max()) / 2, c("kBarIconCenterY"), delta=2, msg=name)

    def test_row_area_fits(self):
        self.assertLessEqual(c("kRowsTop") + core("kRowsPerPage") * c("kRowPitch"), c("kFooterRuleY"))
        self.assertGreater(c("kRowsTop") + (core("kRowsPerPage") + 1) * c("kRowPitch"), c("kFooterRuleY"))
        self.assertEqual(c("kRowsTop"), c("kHeaderRuleY") + 6)


class Wiring(unittest.TestCase):
    def test_hygiene(self):
        for f in NEW_FILES + ["lib/I18n/translations/english.yaml"]:
            text = (ROOT / f).read_text()
            if f.endswith(".yaml"):
                text = "\n".join(l for l in text.splitlines() if "RMENU" in l)
            self.assertNotIn("—", text, f)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), f)
            if not f.endswith(".yaml"):
                for a, b in ("{}", "()", "[]"):
                    self.assertEqual(text.count(a), text.count(b), (f, a))
                self.assertFalse(re.search(r"%\.?\d*[fg]", text), f)
        for arg in re.findall(r"\btr\(([^)]*)\)", VIEW_CPP + ACT_CPP):
            self.assertRegex(arg, r"^STR_[A-Z0-9_]+$")

    def test_strings(self):
        for key in ("CHAPTERS", "BOOKMARKS", "HIGHLIGHTS", "ADD", "REMOVE", "CURRENT", "COUNTS", "FOOTER"):
            self.assertRegex(ENGLISH, r"(?m)^STR_PICCO_RMENU_%s: " % key)
        self.assertIn('STR_PICCO_RMENU_FOOTER: "Chapter %d of %d', ENGLISH)
        for key in re.findall(r"STR_PICCO_RMENU_[A-Z]+", VIEW_CPP + ACT_CPP):
            self.assertRegex(ENGLISH, r"(?m)^%s: " % key)

    def test_result_and_actions(self):
        self.assertRegex(RESULT_H, r"struct MenuResult \{[^}]*int arg = -1;")
        for name in ("JUMP_CHAPTER", "UNDO_JUMP", "OPEN_LEGACY_MENU"):
            self.assertIn(name, MENU_H)
            self.assertIn("MenuAction::%s" % name, READER)
        # Every action the Picco menu can return is handled by the reader.
        for name in set(re.findall(r"Action::([A-Z_]+)\)", ACT_CPP)):
            self.assertIn("MenuAction::%s" % name, READER, name)

    def test_reader_opens_picco_menu_only_for_picco(self):
        m = re.search(r"void EpubReaderActivity::openReaderMenu\(\) \{(.*?)\n\}\n", READER, re.S).group(1)
        self.assertLess(m.index("usesToolbarMenu()"), m.index("PiccoReaderChrome::active()"))  # the toolbar style wins
        self.assertIn("openPiccoReaderMenu();", m)
        self.assertIn("openLegacyReaderMenu();", m)
        self.assertIn("EpubReaderMenuActivity>(", READER)  # the list menu is still constructed, behind More

    def test_undo(self):
        body = re.search(r"case EpubReaderMenuActivity::MenuAction::JUMP_CHAPTER: \{(.*?)\n    \}", READER, re.S).group(1)
        self.assertLess(body.index("recordUndoPosition("), body.index("section.reset()"))  # before the section goes
        self.assertIn("pendingAnchor = toc.anchor;", body)
        undo = re.search(r"case EpubReaderMenuActivity::MenuAction::UNDO_JUMP: \{(.*?)\n    \}", READER, re.S).group(1)
        self.assertIn("applyProgressChange(back);", undo)
        self.assertIn("undoPosition = {};", undo)  # one level
        self.assertNotIn("rememberCurrentContentOffset", READER[READER.index("void EpubReaderActivity::recordUndoPosition"):
                                                                READER.index("void EpubReaderActivity::openLegacyReaderMenu")])
        self.assertIn("undoPosition.valid", READER)

    def test_bookmark_button_reopens_menu(self):
        self.assertRegex(READER, r"action == EpubReaderMenuActivity::MenuAction::TOGGLE_BOOKMARK\) openReaderMenu\(\);")

    def test_activity_input(self):
        for needle in ("Hit::Aa", "Hit::More", "Hit::Bookmark", "Hit::Tab", "Hit::Row", "Hit::Prev", "Hit::Next",
                       "Hit::Back", "Hit::Home", "Hit::Undo", "wasSwipe", "handleHomeGesture", "lockNextConfirmRelease"):
            self.assertIn(needle, ACT_CPP, needle)
        # Undo does nothing while it is disabled.
        self.assertRegex(ACT_CPP, r"case Hit::Undo:\s*if \(undoEnabled\)")
        # Cancel always carries a MenuResult, because the reader reads it even when cancelled.
        self.assertRegex(ACT_CPP, re.compile(r"void PiccoReaderMenuActivity::cancel\(\) \{.*?result\.data = MenuResult\{", re.S))

    def test_tab_zones_do_not_overlap(self):
        # Header buttons are disjoint from each other and from the bookmark button.
        aa = (c("kAaLeft"), c("kAaLeft") + c("kButtonWidth"))
        more = (c("kMoreLeft"), c("kMoreLeft") + c("kButtonWidth"))
        self.assertLessEqual(more[1], aa[0])
        self.assertLess(c("kButtonTop") + c("kButtonHeight"), c("kBookmarkTop"))
        self.assertLess(c("kTabPillTop") + c("kTabPillHeight"), c("kHeaderRuleY"))
        self.assertLess(c("kBookmarkTop") + c("kBookmarkHeight"), c("kHeaderRuleY"))



class SecondSlice(unittest.TestCase):
    """Bookmarks and Highlights tabs inside the menu (slice R2)."""

    def test_tabs_switch_inside_the_menu(self):
        self.assertIn("setTab(hit.index)", ACT_CPP)
        # The old hand-off to separate screens is gone.
        self.assertNotIn("Action::BOOKMARKS", ACT_CPP)
        self.assertNotIn("Action::VIEW_CLIPPINGS", ACT_CPP)
        self.assertIn("view.activeTab = tab;", ACT_CPP)

    def test_list_count_per_tab(self):
        m = re.search(r"int PiccoReaderMenuActivity::listCount\(\) const \{(.*?)\n\}", ACT_CPP, re.S)
        body = m.group(1)
        self.assertIn("case 1:", body)
        self.assertIn("bookmarks.size()", body)
        self.assertIn("highlightTotal()", body)
        self.assertIn("tocCount()", body)
        # Paging and selection use the active list, not the chapter list.
        for fn in ("moveSelection", "goToPage"):
            body = re.search(r"void PiccoReaderMenuActivity::%s\(.*?\{\s*const int total = (\w+)\(\);" % fn, ACT_CPP, re.S)
            self.assertEqual(body.group(1), "listCount", fn)
        self.assertNotIn("readermenu::pageCount(tocCount())", ACT_CPP)

    def test_rows_per_tab(self):
        self.assertRegex(ACT_CPP, r"if \(tab == 1\) \{\s*buildBookmarkRows\(first, count\);\s*\} else if \(tab == 2\) \{\s*buildHighlightRows")
        self.assertIn("if (page == rowsPage && tab == rowsTab) return;", ACT_CPP)
        # Bookmark: name, else the chapter title; highlight: quoted text. Both carry a book percent at the right.
        self.assertIn("if (!bookmark.name.empty())", ACT_CPP)
        self.assertIn("epub->getTocItem(toc).title", ACT_CPP)
        self.assertIn('row.label = std::string("\\"") + preview + "\\""', ACT_CPP)
        self.assertGreaterEqual(ACT_CPP.count("row.right = percent;"), 3)

    def test_tap_jumps_and_long_press_actions(self):
        self.assertIn("Action::JUMP_BOOKMARK), index", ACT_CPP)
        self.assertIn("Action::JUMP_HIGHLIGHT), index", ACT_CPP)
        self.assertIn("wasScreenLongPress(pressX, pressY)", ACT_CPP)
        self.assertIn("wasLongPressed(MappedInputManager::Button::Confirm, kActionsHoldMs)", ACT_CPP)
        self.assertIn("lockNextConfirmRelease = true;", ACT_CPP)
        self.assertIn("STR_RENAME", ACT_CPP)
        self.assertIn("STR_DELETE", ACT_CPP)
        # The popup owns input before anything else.
        loop = ACT_CPP[ACT_CPP.index("void PiccoReaderMenuActivity::loop()"):]
        self.assertLess(loop.index("popup.handleInput"), loop.index("buttonNavigator.onNext"))

    def test_rename_and_delete_persist(self):
        remove = re.search(r"void PiccoReaderMenuActivity::removeEntry\(.*?\n\}\n", ACT_CPP, re.S).group(0)
        self.assertRegex(remove, r"bookmarks\.erase\(bookmarks\.begin\(\) \+ listIndex\);\s*BookmarkFile::save\(epub->getPath\(\), bookmarks\);")
        rename = re.search(r"void PiccoReaderMenuActivity::startRename\(.*?\n\}\n", ACT_CPP, re.S).group(0)
        self.assertIn("BookmarkFile::save(epub->getPath(), bookmarks)", rename)
        self.assertIn("CLIPPINGS.removeClippingAt(static_cast<size_t>(listIndex))", ACT_CPP)
        self.assertIn("entry.synced = false;", ACT_CPP)  # a renamed bookmark uploads again
        self.assertIn("entry.synced = previousSynced;", ACT_CPP)  # and a failed save restores it
        self.assertIn("readermenu::selectionAfterRemoval(listIndex, listCount())", ACT_CPP)
        self.assertIn("rowsPage = -1;", ACT_CPP)

    def test_reader_handlers(self):
        m = re.search(r"case EpubReaderMenuActivity::MenuAction::JUMP_BOOKMARK: \{(.*?)\n    case EpubReaderMenuActivity::MenuAction::JUMP_HIGHLIGHT: \{(.*?)\n    \}\n  \}\n\}", READER, re.S)
        bookmark, highlight = m.group(1), m.group(2)
        for body in (bookmark, highlight):
            self.assertIn("recordUndoPosition(target.spineIndex);", body)
            self.assertIn("applyProgressChange(target);", body)
        self.assertIn("BookmarkFile::load(epub->getPath(), list);", bookmark)
        self.assertIn("target.visibleTextOffset = bookmark.visibleTextOffset;", bookmark)
        self.assertIn("target.visibleTextOffset = clipping->startOffset;", highlight)
        self.assertIn("clipping->startOffset != UINT32_MAX", highlight)
        # The reader refreshes its bookmark cache when the menu closes.
        self.assertRegex(READER, r"loadCachedBookmarks\(\);  // the menu can rename or delete bookmarks")

    def test_actions_exist(self):
        self.assertRegex(MENU_H, r"JUMP_BOOKMARK,\s*JUMP_HIGHLIGHT")

    def test_footer_strings(self):
        for key in ("STR_PICCO_RMENU_FOOTER_BOOKMARKS", "STR_PICCO_RMENU_FOOTER_HIGHLIGHTS"):
            self.assertRegex(ENGLISH, r"(?m)^%s: .*%%d.*%%d.*%%d" % key)
        self.assertIn("tr(STR_NO_BOOKMARKS)", ACT_CPP)
        self.assertIn("tr(STR_NO_CLIPPINGS)", ACT_CPP)

    def test_no_forbidden_characters(self):
        text = ACT_CPP + ACT_H + "\n".join(l for l in ENGLISH.splitlines() if "RMENU_FOOTER_" in l)
        self.assertNotIn("\u2014", text)
        self.assertNotIn("\u2013", text)

if __name__ == "__main__":
    unittest.main()
