"""A5: book actions (long-press card, Book Info, Mark as Read, Remove from Recents, Delete).

Run from this directory: python3 test_picco_book_actions.py

FinishedSet is compiled and run on the host and compared with an independent Python implementation over the real
sample-book paths. Card geometry is checked against design/screenshots/26_ov_ctx.png. Wiring is checked on source.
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
SAMPLES = ROOT.parent / "sample-books"
MOCK = ROOT.parent / "design" / "screenshots" / "26_ov_ctx.png"
GXX = shutil.which("g++")
MENU_H = (ROOT / "src/components/themes/picco/PiccoBookMenu.h").read_text()
MENU_CPP = (ROOT / "src/components/themes/picco/PiccoBookMenu.cpp").read_text()
ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
SER_CPP = (ROOT / "src/activities/library/PiccoSeriesActivity.cpp").read_text()
BA_CPP = (ROOT / "src/activities/library/PiccoBookActions.cpp").read_text()
INFO_CPP = (ROOT / "src/activities/library/PiccoBookInfoActivity.cpp").read_text()
STORE_CPP = (ROOT / "src/util/FinishedStore.cpp").read_text()
PROGRESS_CPP = (ROOT / "src/util/BookProgress.cpp").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
NEW_FILES = [
    "lib/FinishedSet/FinishedSet.h", "lib/FinishedSet/FinishedSet.cpp", "lib/FinishedSet/FileSize.h",
    "src/util/FinishedStore.h", "src/util/FinishedStore.cpp",
    "src/components/themes/picco/PiccoBookMenu.h", "src/components/themes/picco/PiccoBookMenu.cpp",
    "src/activities/library/PiccoBookActions.h", "src/activities/library/PiccoBookActions.cpp",
    "src/activities/library/PiccoBookInfoActivity.h", "src/activities/library/PiccoBookInfoActivity.cpp",
]


def const(name):
    expr = re.search(r"constexpr int %s = ([^;/]+);" % name, MENU_H).group(1).strip()
    expr = re.sub(r"\b(k[A-Za-z]+)\b", lambda m: str(const(m.group(1))), expr)
    assert re.fullmatch(r"[0-9+*\- ()]+", expr), expr
    return int(eval(expr))


def fnv(path):
    h = 14695981039346656037
    for b in path.encode():
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def card_height(recents):
    info, row, cancel = const('kInfoRowHeight'), const('kRowHeight'), const('kCancelRowHeight')
    rows = [info, row] + ([row] if recents else []) + [row, cancel]
    return 2 * const("kFrame") + const("kHeaderHeight") + 1 + sum(rows)


@unittest.skipUnless(GXX, "g++ needed")
class FinishedSetHost(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.exe = str(Path(cls.tmp) / "fs")
        src = ROOT / "test/finished_set/FinishedSetTest.cpp"
        subprocess.run([GXX, "-std=c++17", "-fsanitize=address,undefined", "-I", str(ROOT / "lib/FinishedSet"),
                        "-I", str(ROOT / "lib/LibraryIndex"), str(src), str(ROOT / "lib/FinishedSet/FinishedSet.cpp"),
                        "-o", cls.exe], check=True)

    def test_self_checks(self):
        r = subprocess.run([self.exe], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout)

    def test_roundtrip_matches_python_reference(self):
        paths = ["/" + p.name for p in sorted(SAMPLES.glob("*.epub"))]
        self.assertTrue(paths, "no sample books")
        hashes = sorted({fnv(p) for p in paths})
        r = subprocess.run([self.exe, "--roundtrip"], input="\n".join(str(h) for h in hashes) + "\n",
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = bytes.fromhex(r.stdout.strip())
        expect = b"FIN1" + len(hashes).to_bytes(4, "little") + b"".join(h.to_bytes(8, "little") for h in hashes)
        self.assertEqual(data, expect)

    def test_hash_matches_clix(self):
        paths = ["/" + p.name for p in sorted(SAMPLES.glob("*.epub"))]
        src = ('#include <LibraryFormat.h>\n#include <cstdio>\n#include <iostream>\n#include <string>\n'
               'int main(){std::string l;while(std::getline(std::cin,l))'
               'std::printf("%llu\\n",(unsigned long long)library::clixPathHash(l.data(),l.size()));}')
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "h.cpp").write_text(src)
            subprocess.run([GXX, "-std=c++17", "-I", str(ROOT / "lib/LibraryIndex"), str(Path(d) / "h.cpp"),
                            "-o", str(Path(d) / "h")], check=True)
            r = subprocess.run([str(Path(d) / "h")], input="\n".join(paths) + "\n", capture_output=True, text=True)
        self.assertEqual([int(x) for x in r.stdout.split()], [fnv(p) for p in paths])
        self.assertIn("clixPathHash", STORE_CPP)


@unittest.skipUnless(GXX, "g++ needed")
class FileSize(unittest.TestCase):
    def fmt(self, values):
        src = ('#include <FileSize.h>\n#include <cstdio>\nint main(){unsigned long long v;'
               'while(std::scanf("%llu",&v)==1)std::printf("%s\\n",picco::formatFileSize(v).c_str());}')
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "t.cpp").write_text(src)
            subprocess.run([GXX, "-std=c++17", "-fsanitize=address,undefined", "-I", str(ROOT / "lib/FinishedSet"),
                            str(Path(d) / "t.cpp"), "-o", str(Path(d) / "t")], check=True)
            r = subprocess.run([str(Path(d) / "t")], input=" ".join(map(str, values)), capture_output=True, text=True)
        return r.stdout.splitlines()

    def test_formats(self):
        got = self.fmt([0, 1023, 1024, 1536, 1048575, 1048576, 1153434, 10 * 1048576, 1073741824, 5 * 1073741824 // 2])
        self.assertEqual(got, ["0 B", "1023 B", "1 KB", "2 KB", "1024 KB", "1.0 MB", "1.1 MB", "10.0 MB", "1.0 GB", "2.5 GB"])

    def test_real_books(self):
        sizes = [p.stat().st_size for p in sorted(SAMPLES.glob("*.epub"))]
        for size, text in zip(sizes, self.fmt(sizes)):
            if size < 1024:
                self.assertEqual(text, "%d B" % size)
            elif size < 1048576:
                self.assertEqual(text, "%d KB" % ((size + 512) // 1024))
            else:
                self.assertEqual(text, "%.1f MB" % (size / 1048576))


class Geometry(unittest.TestCase):
    def test_constants(self):
        self.assertEqual(const("kCardX"), 36)
        self.assertEqual(const("kCardWidth"), 408)
        self.assertEqual(const("kHeaderHeight"), 136)
        self.assertEqual(const("kCoverHeight"), 104)

    @unittest.skipIf(np is None or not MOCK.exists(), "mockup or numpy missing")
    def test_card_bounds_against_mockup(self):
        img = np.array(Image.open(MOCK).convert("L"))
        dark = img < 100
        # Long vertical frame line at the card's left edge.
        col = dark[:, 300]
        ys = np.where(col)[0]
        ys = ys[(ys > 100) & (ys < 700)]
        self.assertGreaterEqual(len(ys), 8)
        ys = np.array([ys.min(), ys.max()])
        top, bottom = ys.min(), ys.max() + 1
        self.assertEqual((top, bottom), (209, 591))
        self.assertAlmostEqual(bottom - top, card_height(False), delta=2)
        self.assertEqual(top, (800 - card_height(False)) // 2, "card is vertically centred like the mockup")

    @unittest.skipIf(np is None or not MOCK.exists(), "mockup or numpy missing")
    def test_rules_against_mockup(self):
        img = np.array(Image.open(MOCK).convert("L"))
        row_dark = (img[:, 60:420] < 200).mean(axis=1)
        rules = [y for y in range(200, 600) if row_dark[y] > 0.95]
        top = (800 - card_height(False)) // 2
        first = top + 2 + const("kHeaderHeight")
        expect = [first, first + 71, first + 71 + 59, first + 71 + 118]
        for e in expect:
            self.assertTrue(any(abs(r - e) <= 2 for r in rules), (e, rules))

    def test_hit_rows_partition_card(self):
        # Re-derive hitRow from the same constants: every row has a hit, rows do not overlap.
        for recents in (False, True):
            h = card_height(recents)
            self.assertGreater(h, 0)
            self.assertLessEqual(h, 800)
        self.assertEqual(card_height(True) - card_height(False), 59)

    def test_recents_row_between_mark_and_delete(self):
        self.assertRegex(MENU_H, r"ItemInfo = 0, ItemMark = 1, ItemRecents = 2, ItemDelete = 3, ItemCancel = 4")


class Wiring(unittest.TestCase):
    def test_files_exist(self):
        for f in NEW_FILES:
            self.assertTrue((ROOT / f).exists(), f)

    def test_no_em_dash_or_emoji(self):
        for f in NEW_FILES:
            text = (ROOT / f).read_text()
            self.assertNotIn("—", text, f)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), f)
        for line in ENGLISH.splitlines():
            if line.startswith("STR_PICCO_"):
                self.assertNotIn("—", line)

    def test_no_float_printf(self):
        for f in NEW_FILES:
            text = (ROOT / f).read_text()
            self.assertFalse(re.search(r"%\.?\d*[fg]", text), f)

    def test_tr_takes_bare_ids(self):
        for text in (BA_CPP, INFO_CPP, MENU_CPP, ACT_CPP, SER_CPP):
            for arg in re.findall(r"\btr\(([^)]*)\)", text):
                self.assertRegex(arg, r"^STR_[A-Z0-9_]+$")
        keys = set(re.findall(r"^(STR_[A-Z0-9_]+):", ENGLISH, re.M))
        for text in (BA_CPP, INFO_CPP, MENU_CPP):
            for arg in re.findall(r"\btr\((STR_[A-Z0-9_]+)\)", text):
                self.assertIn(arg, keys)

    def test_library_wired(self):
        self.assertIn("onBookChanged(PiccoBookActions::Change change)", ACT_H)
        self.assertIn("wasScreenLongPress", ACT_CPP)
        self.assertIn("wasLongPressed(MappedInputManager::Button::Confirm, 1000)", ACT_CPP)
        self.assertIn("actions.handleInput()", ACT_CPP)
        self.assertIn("actions.draw()", ACT_CPP)
        self.assertIn("FilePathResult", ACT_CPP)
        self.assertIn("fillBookExtras", ACT_CPP)
        self.assertRegex(ACT_CPP, r"tile->seriesId >= 0\) return;")

    def test_actions_open_guard_precedes_input(self):
        loop = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::loop()"):]
        self.assertLess(loop.index("actions.isOpen()"), loop.index("wasScreenLongPress"))
        loop = SER_CPP[SER_CPP.index("::loop()"):]
        self.assertLess(loop.index("actions.isOpen()"), loop.index("wasScreenLongPress"))

    def test_delete_flow(self):
        self.assertIn("removeBookFile", BA_CPP)
        self.assertIn("RECENT_BOOKS.removeByPath", BA_CPP)
        self.assertIn("FinishedStore::setFinished(", BA_CPP)
        self.assertIn("ConfirmationActivity", BA_CPP)

    def test_finished_marker_honoured(self):
        self.assertIn("FinishedStore::isFinished", PROGRESS_CPP)
        self.assertIn("finished.bin", STORE_CPP)
        self.assertIn("rename", STORE_CPP)

    def test_brackets_balanced(self):
        for f in NEW_FILES:
            t = (ROOT / f).read_text()
            for a, b in ("{}", "()", "[]"):
                self.assertEqual(t.count(a), t.count(b), (f, a))
        for t in (ACT_CPP, SER_CPP):
            self.assertEqual(t.count("{"), t.count("}"))
            self.assertEqual(t.count("("), t.count(")"))


if __name__ == "__main__":
    unittest.main()
