"""Picco dictionary popup (design/screenshots/25_ov_dict.png).

Run from this directory: python3 test_picco_dict_popup.py

lib/DictPopup is compiled and run on the host (placement, buttons, the notes file format). View constants are measured
against the mockup PNG. Wiring is checked on source, and mutation checks prove the tests bite.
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
SHOT = ROOT.parent / "design" / "screenshots" / "25_ov_dict.png"
GXX = shutil.which("g++")
CORE_P = "lib/DictPopup/DictPopupCore.h"


def read(rel):
    return (ROOT / rel).read_text()


def vconst(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, read("src/components/themes/picco/PiccoDictPopupView.h")).group(1))


def cconst(name):
    return int(re.search(r"constexpr int %s = (-?\d+);" % name, read(CORE_P)).group(1))


def runs(vec, offset=0):
    out, start = [], None
    for i, v in enumerate(vec):
        if v and start is None:
            start = i
        if not v and start is not None:
            out.append((start + offset, i - 1 + offset))
            start = None
    if start is not None:
        out.append((start + offset, len(vec) - 1 + offset))
    return out


def run_host():
    exe = str(Path(tempfile.mkdtemp()) / "dp")
    subprocess.run([GXX, "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-I",
                    str(ROOT / "lib/DictPopup"), str(ROOT / "test/dict_popup/DictPopupTest.cpp"), "-o", exe],
                   check=True, capture_output=True)
    return subprocess.run([exe], capture_output=True, text=True)


@unittest.skipUnless(GXX, "g++ needed")
class HostCore(unittest.TestCase):
    def test_self_checks(self):
        r = run_host()
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("ok", r.stdout)


# The mockup card, in its own numbers. The shipped card is enlarged (see ENLARGED below), so these stay literal.
MOCK_LEFT, MOCK_WIDTH, MOCK_TOP, MOCK_BASE_HEIGHT = 30, 420, 372, 185


@unittest.skipUnless(np is not None and SHOT.exists(), "numpy, PIL and the mockup are needed")
class Mockup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        gray = np.array(Image.open(SHOT).convert("L")).astype(int)
        cls.dark = gray < 128

    def bbox(self, mask, y0, y1, x0, x1):
        s = mask[y0:y1, x0:x1]
        ys, xs = np.where(s.any(1))[0], np.where(s.any(0))[0]
        return x0 + xs[0], y0 + ys[0], x0 + xs[-1], y0 + ys[-1]

    def test_mockup_card_edges_and_rules(self):
        row = runs(self.dark[450, :])
        self.assertIn((MOCK_LEFT, MOCK_LEFT + 1), row)
        self.assertIn((MOCK_LEFT + MOCK_WIDTH - 2, MOCK_LEFT + MOCK_WIDTH - 1), row)
        col = runs(self.dark[360:570, 240], 360)
        self.assertLessEqual(abs(col[0][0] - MOCK_TOP), 1, col)
        self.assertIn((50, 429), runs(self.dark[MOCK_TOP + 46, :]))   # title rule
        self.assertEqual(runs(self.dark[MOCK_TOP + 131, :]), [(MOCK_LEFT, MOCK_LEFT + MOCK_WIDTH - 1)])  # separator

    def test_title_matches_the_mockup(self):
        _, y0, _, y1 = self.bbox(self.dark, 386, 414, 40, 300)
        self.assertLessEqual(abs((y0 + y1) // 2 - (MOCK_TOP + vconst("kTitleCenterY"))), 4)
        self.assertEqual(vconst("kTitleRuleY"), 46)

    def test_selected_word_is_black_and_clear_of_the_card(self):
        box = self.dark[100:124, 242:274]
        self.assertGreater(box.mean(), 0.6)  # a black box with the word knocked out in white
        self.assertTrue(box[0].all() and box[-1].all())
        self.assertLess(123, MOCK_TOP)

    def test_mockup_card_height_matches_the_base_constants(self):
        # The one-line mockup card ends on row 556; the shipped one-line card ends on the same row when it sits low.
        self.assertEqual(MOCK_TOP + MOCK_BASE_HEIGHT - 1, 556)
        self.assertEqual(cconst("kLowerBottom"), 556)


class Enlarged(unittest.TestCase):
    """The shipped card is larger than the mockup: wider card, 26 px headword, 20 px text, four lines."""

    def test_sizes(self):
        self.assertEqual((vconst("kCardLeft"), vconst("kCardWidth")), (15, 450))
        self.assertEqual((cconst("kCardLeft"), cconst("kCardWidth")), (15, 450))
        self.assertEqual(cconst("kMaxLines"), 4)
        self.assertEqual(vconst("kLinePitch"), cconst("kLinePitch"))
        self.assertIn("PICCO_UI_26_FONT_ID", re.search(r"kFontHeadword = (\w+);", read("src/components/themes/picco/PiccoDictPopupView.cpp")).group(0))
        view = read("src/components/themes/picco/PiccoDictPopupView.cpp")
        self.assertIn("kFontBody = PICCO_UI_20_FONT_ID", view)
        self.assertIn("wrappedText(PICCO_UI_20_FONT_ID", read("src/activities/reader/PiccoDictPopupActivity.cpp"))

    def test_vertical_rhythm(self):
        sep, btn = vconst("kSeparatorY"), vconst("kButtonCenterY")
        self.assertEqual(sep, vconst("kDefinitionCenterY") + 28)   # the mockup's gap below the last line
        self.assertEqual(btn, sep + 26)
        self.assertEqual(cconst("kBaseHeight"), btn + 28)

    def test_horizontal_margins_are_symmetric(self):
        left, width = vconst("kCardLeft"), vconst("kCardWidth")
        self.assertEqual(vconst("kTextLeft") - left, 21)
        self.assertEqual(vconst("kRuleLeft") - left, 20)
        self.assertEqual(left + width - 1 - vconst("kRuleRight"), 20)
        self.assertEqual(width % cconst("kButtons"), 0)              # equal button columns, no remainder
        self.assertGreaterEqual(left, 10)
        self.assertLessEqual(left + width, cconst("kScreenWidth") - 10)

    def font(self, px, style):
        text = (ROOT / "lib/EpdFont/builtinFonts" / ("roboto_%dpx_%s.h" % (px, style))).read_text()
        name = "roboto_%dpx_%s" % (px, style)
        block = text[text.index("static const EpdFontData %s = {" % name):]
        vals = [ln.strip().rstrip(",") for ln in block.splitlines()[1:12]]
        advance = int(vals[4])
        m = re.search(r"\{\s*(\d+),\s*(\d+),\s*\d+,\s*-?\d+,\s*-?\d+,\s*\d+,\s*\d+\s*\},\s*// H\s*$",
                      text[text.index("%sGlyphs[]" % name):], re.M)
        return advance, int(m.group(2))

    def test_text_fits_the_rhythm_using_the_real_fonts(self):
        adv20, cap20 = self.font(20, "regular")
        _, cap26 = self.font(26, "bold")
        self.assertLessEqual(adv20, vconst("kLinePitch") + 2, adv20)          # lines do not collide
        rule, head, first = vconst("kTitleRuleY"), vconst("kHeadwordCenterY"), vconst("kDefinitionCenterY")
        self.assertGreater(head - cap26 / 2, rule + 6)                          # headword clear of the rule
        self.assertGreater(first - cap20 / 2, head + cap26 / 2 + 6)             # first line clear of the headword

    def text_width(self, px, style, text):
        src = (ROOT / "lib/EpdFont/builtinFonts" / ("roboto_%dpx_%s.h" % (px, style))).read_text()
        glyphs = src[src.index("Glyphs[]"):]
        adv = {m.group(2): int(m.group(1)) / 16.0 for m in
               re.finditer(r"\{\s*\d+,\s*\d+,\s*(\d+),\s*-?\d+,\s*-?\d+,\s*\d+,\s*\d+\s*\},\s*// (.)\s*$", glyphs, re.M)}
        return sum(adv[ch] for ch in text)

    def test_button_labels_fit_their_columns(self):
        colw = vconst("kCardWidth") // cconst("kButtons")
        for label in ("Highlight", "Note", "Close"):
            self.assertLessEqual(self.text_width(20, "bold", label), colw - 24, label)

    def test_a_long_headword_fits_the_title_line(self):
        # An ordinary long headword fits whole; anything longer is cut with an ellipsis by the view.
        self.assertIn("truncatedText(kFontHeadword", read("src/components/themes/picco/PiccoDictPopupView.cpp"))
        self.assertLess(self.text_width(26, "bold", "magnificently"), vconst("kRuleRight") - vconst("kTextLeft"))


def wiring_problems():
    probs = []
    reader = read("src/activities/reader/EpubReaderActivity.cpp")
    header = read("src/activities/reader/EpubReaderActivity.h")
    clip = read("src/activities/reader/ClipSelectionActivity.cpp")
    cliph = read("src/activities/reader/ClipSelectionActivity.h")
    res = read("src/activities/ActivityResult.h")
    act = read("src/activities/reader/PiccoDictPopupActivity.cpp")
    view = read("src/components/themes/picco/PiccoDictPopupView.cpp")
    notes = read("src/util/WordNotes.cpp")
    store = read("src/ClippingStore.h")
    english = read("lib/I18n/translations/english.yaml")

    def need(cond, msg):
        if not cond:
            probs.append(msg)

    need("Clip, Lookup, DefinitionLookup, Popup" in cliph, "Mode::Popup missing")
    need(re.search(r"mode == Mode::Popup\) \{[^}]*confirmSelection\(ClippingResult::Action::Lookup\)", clip, re.S),
         "popup does not confirm a lookup right away")
    need(all(("result.box%s = " % f) in clip for f in "XYWH"), "word box not copied to the result")
    need("words[first].y + textOffset()" in clip, "box y must include the scroll offset")
    need("int16_t boxX" in res and "std::string note;" in res, "ClippingResult lacks box or note")
    need(re.search(r"SETTINGS\.uiTheme == CrossPointSettings::PICCO\s*\?\s*ClipSelectionActivity::Mode::Popup", reader),
         "long-press is not routed to the popup on Picco")
    need("mode == ClipSelectionActivity::Mode::Popup" in reader and "makeUniqueNoThrow<PiccoDictPopupActivity>" in reader,
         "reader does not open the popup")
    need("void commitClipping" in header and reader.count("commitClipping(") >= 3, "commitClipping not shared")
    need("WordNotes::save(epub->getPath(), clipping.startOffset, clipping.endOffset, clipping.note)" in reader,
         "note not saved")
    need("clipping.startOffset != UINT32_MAX" in reader, "notes on unknown offsets must be skipped")
    need("note" not in store.lower().replace("notes", ""), "the clippings store must not change for notes")
    need("if (!shown) return;" in act, "opening long-press must not act as a tap")
    need("finishWithWord({})" in act and "askNote()" in act, "Highlight and Note actions missing")
    need("VocabularyStore::append" in act and "vocabularyHistoryEnabled" in act, "vocabulary history not kept")
    need("openFullDefinition()" in act and "enableLookup" in act, "definition tap does not open the full viewer")
    need("dictpopup::cardTop" in act, "card placement not from the core")
    need("fillRect(target.boxX" in act, "selected word not inverted")
    need("dictpopup::buttonAt" in view and "dictpopup::cardHeight" in view, "view must use the core")
    need("WordNotes" in act and "Storage.rename" in notes and ".tmp" in notes, "notes must be written atomically")
    for key in ("STR_PICCO_DICT_HIGHLIGHT", "STR_PICCO_DICT_NOTE", "STR_PICCO_DICT_CLOSE", "STR_PICCO_DICT_NOTE_TITLE"):
        need(key + ":" in english, key)
    return probs


class Wiring(unittest.TestCase):
    def test_wiring(self):
        self.assertEqual(wiring_problems(), [])

    def test_no_emoji_or_em_dash_in_new_files(self):
        for rel in ("src/activities/reader/PiccoDictPopupActivity.cpp", "src/activities/reader/PiccoDictPopupActivity.h",
                    "src/components/themes/picco/PiccoDictPopupView.cpp", "src/util/WordNotes.cpp", CORE_P):
            text = read(rel)
            self.assertNotIn("\u2014", text, rel)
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
            ("if (!overlapsRows(lowerTop, height, word, kCardGap)) return lowerTop;", "return lowerTop;"),
            ("if (!overlapsRows(kUpperTop, height, word, kCardGap)) return kUpperTop;", "return kUpperTop;"),
            ("return (x - kCardLeft) * kButtons / kCardWidth;", "return (x - kCardLeft) * kButtons / (kCardWidth + 40);"),
            ("case '\\t':\n        out += \"\\\\t\";", "case '\\t':\n        out += \"\\t\";"),
            ("if (text.empty()) return true;\n  if (notes.size()", "if (notes.size()"),
            ("notes[i].text = clampNote(text);", "notes[i].text = text + text;"),
            ("while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;", ""),
            ("if (notes.size() >= kNotesPerBook) return false;", ""),
            ("const int n = definitionLines < 1 ? 1 : (definitionLines > kMaxLines ? kMaxLines : definitionLines);",
             "const int n = definitionLines;"),
        ]
        for old, new in cases:
            r = self.mutate(CORE_P, old, new, run_host)
            self.assertNotEqual(r.returncode, 0, "survived: %s" % old)

    def test_wiring_mutations_are_caught(self):
        cases = [
            ("src/activities/reader/ClipSelectionActivity.cpp", "      confirmSelection(ClippingResult::Action::Lookup);\n      return;\n    }\n  }\n  requestUpdate();",
             "      requestUpdate();\n      return;\n    }\n  }\n  requestUpdate();"),
            ("src/activities/reader/EpubReaderActivity.cpp", "SETTINGS.uiTheme == CrossPointSettings::PICCO ? ClipSelectionActivity::Mode::Popup",
             "false ? ClipSelectionActivity::Mode::Popup"),
            ("src/activities/reader/EpubReaderActivity.cpp", "clipping.startOffset != UINT32_MAX &&", ""),
            ("src/activities/reader/PiccoDictPopupActivity.cpp", "if (!shown) return;", ""),
            ("src/activities/reader/PiccoDictPopupActivity.cpp", "finishWithWord({});", "close();"),
            ("src/activities/reader/ClipSelectionActivity.cpp", "words[first].y + textOffset()", "words[first].y"),
        ]
        for rel, old, new in cases:
            probs = self.mutate(rel, old, new, wiring_problems)
            self.assertTrue(probs, "survived: %s" % old[:50])


if __name__ == "__main__":
    unittest.main(verbosity=1)
