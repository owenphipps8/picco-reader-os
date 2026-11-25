"""C: Downloaded tab and the arrival log.

Run from this directory: python3 test_picco_downloaded.py

lib/ArrivalLog is compiled and run on the host. Its serialized bytes are compared with an independent Python model
over scripted library histories built from the real sample books (real path hashes, sizes and modification times).
Tab wiring is checked on source.
"""

import random
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT.parent / "sample-books"
GXX = shutil.which("g++")
ACT_H = (ROOT / "src/activities/library/PiccoLibraryActivity.h").read_text()
ACT_CPP = (ROOT / "src/activities/library/PiccoLibraryActivity.cpp").read_text()
STORE_CPP = (ROOT / "src/util/ArrivalStore.cpp").read_text()
STORE_H = (ROOT / "src/util/ArrivalStore.h").read_text()
LOG_H = (ROOT / "lib/ArrivalLog/ArrivalLog.h").read_text()
ENGLISH = (ROOT / "lib/I18n/translations/english.yaml").read_text()
NEW_FILES = [
    "lib/ArrivalLog/ArrivalLog.h", "lib/ArrivalLog/ArrivalLog.cpp",
    "src/util/ArrivalStore.h", "src/util/ArrivalStore.cpp", "test/arrival_log/ArrivalLogTest.cpp",
]
MAX_BOOKS, MAX_ARRIVALS = 4096, 500


def fnv(path):
    h = 14695981039346656037
    for b in path.encode():
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


class Model:
    """Independent Python model of arrivals::Log."""

    def __init__(self):
        self.entries = {}
        self.next_seq = 1
        self.card = (0, 0)

    def reconcile(self, books, baseline):
        cur = {}
        for h, mt in books:
            cur.setdefault(h, mt)
        hashes = sorted(cur)[:MAX_BOOKS]
        nxt, fresh = {}, []
        for h in hashes:
            if h in self.entries:
                nxt[h] = self.entries[h]
            elif baseline:
                nxt[h] = 0
            else:
                fresh.append((cur[h], h))
        for _, h in sorted(fresh):
            nxt[h] = self.next_seq
            self.next_seq += 1
        seqs = sorted(s for s in nxt.values() if s)
        if len(seqs) > MAX_ARRIVALS:
            cutoff = seqs[len(seqs) - MAX_ARRIVALS - 1]
            nxt = {h: (0 if s and s <= cutoff else s) for h, s in nxt.items()}
        self.entries = nxt

    def serialize(self):
        out = b"ARV1" + len(self.entries).to_bytes(4, "little") + self.next_seq.to_bytes(4, "little")
        out += self.card[0].to_bytes(4, "little") + self.card[1].to_bytes(8, "little")
        for h in sorted(self.entries):
            out += h.to_bytes(8, "little") + self.entries[h].to_bytes(4, "little")
        return out


@unittest.skipUnless(GXX, "g++ needed")
class HostLog(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.exe = str(Path(cls.tmp) / "arv")
        subprocess.run([GXX, "-std=c++17", "-fsanitize=address,undefined", "-I", str(ROOT / "lib/ArrivalLog"),
                        str(ROOT / "test/arrival_log/ArrivalLogTest.cpp"), str(ROOT / "lib/ArrivalLog/ArrivalLog.cpp"),
                        "-o", cls.exe], check=True)

    def run_script(self, steps):
        text = ""
        for kind, card, books in steps:
            text += "%s %d %d\n" % (kind, card[0], card[1])
            text += "".join("%d %d\n" % b for b in books) + "end\n"
        r = subprocess.run([self.exe, "--script"], input=text, capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        return [bytes.fromhex(x) for x in r.stdout.split()]

    def compare(self, steps):
        model, expect = Model(), []
        for kind, card, books in steps:
            model.reconcile(books, kind == "baseline")
            model.card = card
            expect.append(model.serialize())
        self.assertEqual(self.run_script(steps), expect)

    def test_self_checks(self):
        r = subprocess.run([self.exe], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, "OK"), r.stdout)

    def test_real_sample_books_history(self):
        files = sorted(SAMPLES.glob("*.epub"))
        self.assertGreaterEqual(len(files), 3)
        books = [(fnv("/" + p.name), int(p.stat().st_mtime)) for p in files]
        steps = [("baseline", (len(books) - 1, 5), books[:-1]),    # first visit: everything already here
                 ("update", (len(books), 6), books),               # the last sample is sent over
                 ("update", (len(books) - 1, 7), books[1:]),       # the first sample is deleted
                 ("update", (len(books), 8), books)]               # and comes back
        self.compare(steps)
        out = self.run_script(steps)
        # After the first step nothing is an arrival; after the second exactly one is.
        self.assertEqual(sum(1 for i in range(len(books) - 1) if out[0][24 + 12 * i + 8:24 + 12 * i + 12] != b"\0" * 4), 0)

    def test_random_histories_match_model(self):
        rng = random.Random(20260124)
        universe = [fnv("/book-%d.epub" % i) for i in range(900)]
        for round_no in range(12):
            steps, present = [], set(rng.sample(universe, 40))
            steps.append(("baseline", (len(present), 1), [(h, rng.randrange(1, 10**6)) for h in present]))
            for step in range(30):
                for h in rng.sample(sorted(present), min(len(present), rng.randrange(0, 5))):
                    present.discard(h)
                present |= set(rng.sample(universe, rng.randrange(0, 12)))
                steps.append(("update", (len(present), step), [(h, rng.randrange(1, 10**6)) for h in present]))
            self.compare(steps)

    def test_arrival_cap_matches_model(self):
        universe = [fnv("/bulk-%d.epub" % i) for i in range(MAX_ARRIVALS + 80)]
        steps = [("baseline", (1, 0), [(universe[0], 1)])]
        for n in range(2, len(universe) + 1, 37):
            steps.append(("update", (n, n), [(h, 100 + i) for i, h in enumerate(universe[:n])]))
        steps.append(("update", (len(universe), 9), [(h, 100 + i) for i, h in enumerate(universe)]))
        self.compare(steps)
        last = self.run_script(steps)[-1]
        arrivals = sum(1 for i in range(len(universe)) if last[24 + 12 * i + 8:24 + 12 * i + 12] != b"\0" * 4)
        self.assertEqual(arrivals, MAX_ARRIVALS)

    def test_file_size_is_bounded(self):
        universe = [fnv("/size-%d.epub" % i) for i in range(MAX_BOOKS + 100)]
        steps = [("baseline", (0, 0), [(h, 1) for h in universe[:10]]),
                 ("update", (0, 0), [(h, 2) for h in universe])]
        out = self.run_script(steps)[-1]
        self.assertEqual(len(out), 24 + MAX_BOOKS * 12)
        self.assertLess(len(out), 50 * 1024)


class Wiring(unittest.TestCase):
    def test_files_exist_and_clean(self):
        for f in NEW_FILES:
            text = (ROOT / f).read_text()
            self.assertNotIn("—", text, f)
            self.assertFalse(re.search("[\U0001F300-\U0001FAFF]", text), f)
            for a, b in ("{}", "()", "[]"):
                self.assertEqual(text.count(a), text.count(b), (f, a))
        for line in ENGLISH.splitlines():
            if line.startswith("STR_PICCO_"):
                self.assertNotIn("—", line)

    def test_string(self):
        self.assertRegex(ENGLISH, r'(?m)^STR_PICCO_NO_DOWNLOADED: "No downloaded books yet"$')

    def test_tr_bare_ids(self):
        for text in (ACT_CPP, STORE_CPP):
            for arg in re.findall(r"\btr\(([^)]*)\)", text):
                self.assertRegex(arg, r"^STR_[A-Z0-9_]+$")

    def test_tab_is_a_list_tab(self):
        self.assertIn("DOWNLOADED_TAB = 3", ACT_H)
        self.assertRegex(ACT_H, r"isListTab\(\) const \{[^}]*DOWNLOADED_TAB")
        self.assertRegex(ACT_CPP, r"visibleCount\(\) const \{[^}]*DOWNLOADED_TAB\) return static_cast<int>\(downloadedRows\.size\(\)\)")
        self.assertTrue(re.search(r"rowAt\(const int position\) const \{.*?DOWNLOADED_TAB\).*?downloadedRows\[position\]", ACT_CPP, re.S))

    def test_rows_newest_first(self):
        body = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::buildDownloadedRows"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("ArrivalStore::seqOf(hash)", body)
        self.assertIn("a.first > b.first", body)  # larger arrival number first
        self.assertIn("if (seq != 0)", body)

    def test_reset_and_rebuild_hooks(self):
        reset = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::resetDerivedLists"):]
        reset = reset[:reset.index("\n}\n")]
        self.assertIn("downloadedBuilt = false", reset)
        self.assertIn("downloadedRows.clear()", reset)
        sel = ACT_CPP[ACT_CPP.index("void PiccoLibraryActivity::selectTab"):]
        self.assertIn("downloadedBuilt = false", sel[:sel.index("\n}\n")])
        # Every place the Library builds or reopens the index updates the log, with the card fingerprint when known.
        self.assertEqual(ACT_CPP.count("ArrivalStore::update(index, scanned ? &now : nullptr)"), 3)
        now_fn = ACT_CPP[ACT_CPP.index("bool PiccoLibraryActivity::rebuildIndexNow"):]
        self.assertIn("ArrivalStore::update", now_fn[:now_fn.index("\n}\n")])
        self.assertIn("buildDownloadedRows()", ACT_CPP[ACT_CPP.index("::render("):])

    def test_empty_message(self):
        self.assertIn("STR_PICCO_NO_DOWNLOADED", ACT_CPP)

    def test_store_is_safe(self):
        self.assertIn("arrivals.bin", STORE_CPP)
        self.assertIn("rename", STORE_CPP)
        self.assertIn("std::mutex", STORE_CPP)
        self.assertIn("return;  // a partial list would wrongly drop books from the log", STORE_CPP)
        self.assertIn("baseline=*/!fileValid", STORE_CPP.replace(" ", ""))
        self.assertIn("cache = before;", STORE_CPP)

    def test_log_header_documents_limits(self):
        self.assertIn("kMaxArrivals = 500", LOG_H)
        self.assertIn("kMaxBooks = 4096", LOG_H)


if __name__ == "__main__":
    unittest.main()
