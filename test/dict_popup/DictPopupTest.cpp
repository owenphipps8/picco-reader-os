#include <DictPopupCore.h>

#include <cstdio>

using namespace dictpopup;
static int fails = 0;
#define CHECK(c)                                       \
  do {                                                 \
    if (!(c)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #c); \
      ++fails;                                         \
    }                                                  \
  } while (0)

static bool overlaps(const Box& card, const Box& word) {
  return word.x < card.x + card.w && word.x + word.w > card.x && word.y < card.y + card.h && word.y + word.h > card.y;
}

int main() {
  // One line is 192, each extra line adds one pitch of 30, capped at four lines.
  CHECK(cardHeight(1) == 192 && cardHeight(2) == 222 && cardHeight(3) == 252 && cardHeight(4) == 282);
  CHECK(cardHeight(0) == 192 && cardHeight(9) == 282);
  // The mockup's case: the word 'that' at y 100..123 puts the card at the lower spot, ending on row 556.
  CHECK(cardTop(Box{242, 100, 32, 24}, cardHeight(1)) == 365);
  CHECK(cardTop(Box{242, 100, 32, 24}, cardHeight(4)) == 275);
  // A word near the lower card moves it to the top.
  CHECK(cardTop(Box{100, 450, 40, 24}, cardHeight(1)) == kUpperTop);
  // For every word height on the page and every card height the card never covers the word.
  for (int lines = 1; lines <= kMaxLines; ++lines) {
    const int h = cardHeight(lines);
    for (int y = 0; y + 24 <= kScreenHeight; ++y) {
      const Box word{200, y, 40, 24};
      const int top = cardTop(word, h);
      const Box card{kCardLeft, top, kCardWidth, h};
      CHECK(!overlaps(card, word));
      CHECK(top >= 0 && top + h <= kScreenHeight);
    }
  }
  // Button columns: thirds of the card, none outside it.
  CHECK(buttonAt(kCardLeft - 1) == -1 && buttonAt(kCardLeft + kCardWidth) == -1);
  CHECK(buttonAt(15) == 0 && buttonAt(164) == 0 && buttonAt(165) == 1 && buttonAt(314) == 1 && buttonAt(315) == 2 &&
        buttonAt(464) == 2);
  // Notes: escaping round trip over awkward text.
  const std::string odd = std::string("tab\there\nnew line\r\\ back \\n literal caf\xC3\xA9 ") + "end";
  CHECK(unescapeNote(escapeNote(odd)) == odd);
  CHECK(escapeNote(odd).find('\n') == std::string::npos && escapeNote(odd).find('\t') == std::string::npos);
  std::vector<Note> notes;
  CHECK(upsertNote(notes, 10, 15, "first") && upsertNote(notes, 20, 24, odd));
  CHECK(notes.size() == 2);
  const std::vector<Note> back = parseNotes(serializeNotes(notes));
  CHECK(back.size() == 2 && back[0].start == 10 && back[0].end == 15 && back[0].text == "first");
  CHECK(back[1].text == odd && back[1].start == 20 && back[1].end == 24);
  // Same word replaces; empty text removes.
  CHECK(upsertNote(notes, 10, 15, "changed") && notes.size() == 2 && findNote(notes, 10, 15)->text == "changed");
  CHECK(upsertNote(notes, 10, 15, "") && notes.size() == 1 && findNote(notes, 10, 15) == nullptr);
  CHECK(upsertNote(notes, 99, 100, "") && notes.size() == 1);
  // A word with offsets 4294967295 (unknown) is still a distinct key.
  CHECK(upsertNote(notes, 4294967295u, 4294967295u, "x") && findNote(notes, 4294967295u, 4294967295u) != nullptr);
  // Malformed lines are skipped and good ones kept.
  const std::vector<Note> mixed =
      parseNotes("bad line\n1\t2\tok\n\t\tmissing\nx\t2\tnope\n3\t4\n5\t6\tfine\n99999999999\t1\ttoo long\n");
  CHECK(mixed.size() == 2 && mixed[0].text == "ok" && mixed[1].start == 5);
  CHECK(parseNotes("").empty());
  CHECK(parseNotes("1\t2\tno final newline").size() == 1);
  // Length clamp keeps UTF-8 whole.
  std::string longText(kNoteMax - 1, 'a');
  longText += "\xC3\xA9\xC3\xA9";  // two bytes each, straddling the limit
  const std::string cut = clampNote(longText);
  CHECK(cut.size() <= kNoteMax);
  CHECK((static_cast<unsigned char>(cut.back()) & 0xC0) != 0x80 && cut.size() == kNoteMax - 1);
  // The per-book limit refuses a new note but still edits an existing one.
  std::vector<Note> full;
  for (size_t i = 0; i < kNotesPerBook; ++i) CHECK(upsertNote(full, static_cast<uint32_t>(i), static_cast<uint32_t>(i + 1), "n"));
  CHECK(!upsertNote(full, 9000, 9001, "overflow") && full.size() == kNotesPerBook);
  CHECK(upsertNote(full, 0, 1, "edited") && findNote(full, 0, 1)->text == "edited");
  if (fails == 0) std::printf("dict popup core: ok\n");
  return fails ? 1 : 0;
}
