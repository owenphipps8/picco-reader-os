// Plain-assert host test for lib/SeriesIndex/SeriesCore (no gtest: it builds with one g++ line).
#include <SeriesCore.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

using namespace series;

static int failures = 0;
#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);        \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static Entry entry(uint64_t hash, const char* name, bool hasNumber = false, float number = 0, uint32_t size = 1000,
                   uint32_t mtime = 5) {
  Entry e;
  e.pathHash = hash;
  e.fileSize = size;
  e.modTime = mtime;
  e.hasNumber = hasNumber;
  e.number = number;
  e.name = name;
  return e;
}

static Book bookOf(const Entry& e) { return Book{e.pathHash, e.fileSize, e.modTime}; }

static void testNormalize() {
  CHECK(normalizeName("  The \n Expanse\t") == "The Expanse");
  CHECK(normalizeName("") == "");
  CHECK(normalizeName("   ") == "");
  CHECK(foldName("The EXPANSE") == "the expanse");
  CHECK(foldName("  the   expanse ") == foldName("The Expanse"));
  CHECK(foldName("\xC3\x89mile") == "\xC3\x89mile");  // non-ASCII passes through, never mangled
  // 3-byte characters: the cut must land on a boundary, never inside a sequence.
  std::string cjk;
  for (int i = 0; i < 60; ++i) cjk += "\xE6\x97\xA5";
  const std::string cut = normalizeName(cjk);
  CHECK(cut.size() <= MAX_NAME_BYTES);
  CHECK(cut.size() % 3 == 0);
  CHECK(normalizeName(std::string(500, 'S')).size() == MAX_NAME_BYTES);
}

static void testRoundTrip() {
  std::vector<Entry> in = {entry(30, "Oz", true, 2.0f), entry(10, "", false), entry(20, "Oz", true, 1.5f),
                           entry(5, "  Sherlock   Holmes ")};
  std::vector<uint8_t> bytes;
  serialize(in, bytes);
  std::vector<Entry> out;
  CHECK(parse(bytes.data(), bytes.size(), out));
  CHECK(out.size() == 4);
  CHECK(out[0].pathHash == 5 && out[0].name == "Sherlock Holmes" && !out[0].hasNumber);
  CHECK(out[1].pathHash == 10 && out[1].name.empty());
  CHECK(out[2].pathHash == 20 && out[2].hasNumber && out[2].number == 1.5f);
  CHECK(out[3].pathHash == 30 && out[3].number == 2.0f);
  CHECK(find(out, 20, 1000, 5) != nullptr);
  CHECK(find(out, 20, 1001, 5) == nullptr);  // size changed: stale
  CHECK(find(out, 20, 1000, 6) == nullptr);  // mtime changed: stale
  CHECK(find(out, 21, 1000, 5) == nullptr);  // unknown hash
  // skipUnnamed keeps only the books that are in a series, and still validates the whole file.
  CHECK(parse(bytes.data(), bytes.size(), out, true) && out.size() == 3);
  for (const Entry& e : out) CHECK(!e.name.empty());
  CHECK(find(out, 20, 1000, 5) != nullptr && find(out, 10, 1000, 5) == nullptr);
  auto cut = bytes;
  cut.pop_back();
  CHECK(!parse(cut.data(), cut.size(), out, true));
  // Duplicate hashes keep the first entry instead of corrupting the sort order.
  serialize({entry(7, "A"), entry(7, "B")}, bytes);
  CHECK(parse(bytes.data(), bytes.size(), out) && out.size() == 1 && out[0].name == "A");
  // Empty sidecar is valid.
  serialize({}, bytes);
  CHECK(bytes.size() == HEADER_BYTES && parse(bytes.data(), bytes.size(), out) && out.empty());
}

static void testRejectsCorruption() {
  std::vector<uint8_t> good;
  serialize({entry(1, "Oz", true, 1), entry(2, "Oz", true, 2)}, good);
  std::vector<Entry> out;
  CHECK(parse(good.data(), good.size(), out));

  // Every truncation is rejected (a power cut mid-write can never be read back as valid).
  for (size_t cut = 0; cut < good.size(); ++cut) CHECK(!parse(good.data(), cut, out));

  auto mutated = [&](size_t at, uint8_t value) {
    auto copy = good;
    copy[at] = value;
    return copy;
  };
  auto bad = mutated(0, 'X');
  CHECK(!parse(bad.data(), bad.size(), out));  // magic
  bad = mutated(4, 9);
  CHECK(!parse(bad.data(), bad.size(), out));  // version
  bad = mutated(6, 3);
  CHECK(!parse(bad.data(), bad.size(), out));  // count larger than the data holds
  bad = mutated(16 + 20, 0x80);
  CHECK(!parse(bad.data(), bad.size(), out));  // unknown flag
  bad = mutated(16 + 21, 200);
  CHECK(!parse(bad.data(), bad.size(), out));  // name length over the limit
  auto trailing = good;
  trailing.push_back(0);
  CHECK(!parse(trailing.data(), trailing.size(), out));  // selfSize no longer matches

  // Non-ascending hashes would break binary search.
  std::vector<uint8_t> swapped;
  serialize({entry(1, "A"), entry(2, "B")}, swapped);
  const size_t rec = 22 + 1;  // fixed part plus a one-byte name
  for (size_t i = 0; i < 8; ++i) std::swap(swapped[HEADER_BYTES + i], swapped[HEADER_BYTES + rec + i]);
  CHECK(!parse(swapped.data(), swapped.size(), out));

  // NaN and infinity never survive a round trip as a real number.
  std::vector<uint8_t> nan;
  serialize({entry(1, "Oz", true, std::numeric_limits<float>::quiet_NaN())}, nan);
  CHECK(parse(nan.data(), nan.size(), out) && !out[0].hasNumber);
  auto inf = good;
  const float posInf = std::numeric_limits<float>::infinity();
  std::memcpy(&inf[16 + 16], &posInf, 4);
  CHECK(!parse(inf.data(), inf.size(), out));

  CHECK(!parse(nullptr, 0, out));
}

// The mockup's Series tab: Oz (6), Sherlock (4), Odyssey, Barsoom (5), Frankenstein, Anne (3), Dracula, Pride, Moby.
static void testMockupLibrary() {
  std::vector<Entry> entries;
  std::vector<Book> books;
  uint64_t hash = 100;
  auto add = [&](const char* series, int number) {
    Entry e = entry(hash++, series, number > 0, static_cast<float>(number));
    entries.push_back(e);
    books.push_back(bookOf(e));
    return books.size() - 1;
  };
  // Display order, interleaved the way a Recent sort would scatter them. Oz is added out of order on purpose.
  add("Oz", 3);         // row 0
  add("Sherlock", 1);   // row 1
  add("", 0);           // row 2  Odyssey
  add("Oz", 1);         // row 3
  add("Barsoom", 2);    // row 4
  add("", 0);           // row 5  Frankenstein
  add("Oz", 2);         // row 6
  add("Anne", 1);       // row 7
  add("Sherlock", 2);   // row 8
  add("Oz", 4);         // row 9
  add("Oz", 5);         // row 10
  add("Oz", 6);         // row 11
  add("Barsoom", 1);    // row 12
  add("Anne", 2);       // row 13
  add("Sherlock", 3);   // row 14
  add("Sherlock", 4);   // row 15
  add("Barsoom", 3);    // row 16
  add("Barsoom", 4);    // row 17
  add("Barsoom", 5);    // row 18
  add("Anne", 3);       // row 19
  add("", 0);           // row 20 Dracula
  std::vector<Entry> sorted = entries;
  std::vector<uint8_t> bytes;
  serialize(sorted, bytes);
  CHECK(parse(bytes.data(), bytes.size(), sorted));

  const Groups g = buildGroups(sorted, books);
  CHECK(g.names.size() == 4);
  // 21 books collapse into 4 stacks + 3 standalone = 7 tiles.
  CHECK(g.tiles.size() == 7);
  // A stack sits where its first member sits: Oz(row 0), Sherlock(1), Odyssey(2), Barsoom(4), Frankenstein(5), Anne(7), Dracula(20).
  CHECK(g.tiles[0].seriesId >= 0 && g.names[g.tiles[0].seriesId] == "Oz" && g.tiles[0].count == 6);
  CHECK(g.tiles[1].seriesId >= 0 && g.names[g.tiles[1].seriesId] == "Sherlock" && g.tiles[1].count == 4);
  CHECK(g.tiles[2].seriesId == -1 && g.tiles[2].row == 2);
  CHECK(g.names[g.tiles[3].seriesId] == "Barsoom" && g.tiles[3].count == 5);
  CHECK(g.tiles[4].seriesId == -1 && g.tiles[4].row == 5);
  CHECK(g.names[g.tiles[5].seriesId] == "Anne" && g.tiles[5].count == 3);
  CHECK(g.tiles[6].seriesId == -1 && g.tiles[6].row == 20);
  // The cover is book #1 of each series, wherever it sits in display order.
  CHECK(g.tiles[0].row == 3);   // Oz #1
  CHECK(g.tiles[1].row == 1);   // Sherlock #1
  CHECK(g.tiles[3].row == 12);  // Barsoom #1
  CHECK(g.tiles[5].row == 7);   // Anne #1
  // Members come back in series order.
  size_t first, last;
  g.memberRange(g.tiles[0].seriesId, first, last);
  CHECK(last - first == 6);
  for (size_t i = first; i < last; ++i) CHECK(g.members[i].number == static_cast<float>(i - first + 1));
  g.memberRange(99, first, last);
  CHECK(first == last);
  g.memberRange(-1, first, last);
  CHECK(first == last);
  // Every book is accounted for exactly once.
  size_t seen = 0;
  for (const Tile& t : g.tiles) seen += t.count;
  CHECK(seen == books.size());

  // The Series tab keeps only the stacks, in the same order, and members stay reachable.
  Groups stacks = g;
  keepStacksOnly(stacks);
  CHECK(stacks.tiles.size() == 4);
  CHECK(stacks.names[stacks.tiles[0].seriesId] == "Oz" && stacks.names[stacks.tiles[1].seriesId] == "Sherlock");
  CHECK(stacks.names[stacks.tiles[2].seriesId] == "Barsoom" && stacks.names[stacks.tiles[3].seriesId] == "Anne");
  for (const Tile& t : stacks.tiles) CHECK(t.seriesId >= 0 && t.count >= 2);
  CHECK(stacks.members.size() == g.members.size());
  // No series at all leaves an empty tab, not a crash.
  Groups none = buildGroups({}, {books[2], books[5]});
  keepStacksOnly(none);
  CHECK(none.tiles.empty());
}

static void testRules() {
  // A series of one book is a normal cover; names match across case and spacing.
  std::vector<Entry> e = {entry(1, "Lone Series", true, 1), entry(2, "the  expanse", true, 2),
                          entry(3, "The Expanse", true, 1), entry(4, ""), entry(5, "THE EXPANSE")};
  std::vector<uint8_t> bytes;
  serialize(e, bytes);
  std::vector<Entry> parsed;
  CHECK(parse(bytes.data(), bytes.size(), parsed));
  std::vector<Book> books;
  for (const Entry& x : e) books.push_back(bookOf(x));
  const Groups g = buildGroups(parsed, books);
  CHECK(g.names.size() == 1 && g.names[0] == "the expanse");  // first spelling seen wins
  CHECK(g.tiles.size() == 3);                                 // Lone Series (standalone), stack, standalone
  CHECK(g.tiles[0].seriesId == -1 && g.tiles[0].row == 0);
  CHECK(g.tiles[1].seriesId == 0 && g.tiles[1].count == 3 && g.tiles[1].row == 2);  // #1 is row 2
  CHECK(g.tiles[2].seriesId == -1 && g.tiles[2].row == 3);
  // Numbered books come first, unnumbered last, ties by row.
  size_t first, last;
  g.memberRange(0, first, last);
  CHECK(last - first == 3);
  CHECK(g.members[first].row == 2 && g.members[first + 1].row == 1 && g.members[first + 2].row == 4);

  // Books missing from the sidecar, or whose size or mtime changed, are standalone (and never crash).
  std::vector<Book> stale = books;
  stale[1].fileSize += 1;
  const Groups g2 = buildGroups(parsed, stale);
  // Rows 2 and 4 still claim the Expanse as a stack of two; row 1 is now standalone: Lone, row 1, stack, row 3.
  CHECK(g2.tiles.size() == 4);
  size_t stacks = 0;
  for (const Tile& t : g2.tiles) stacks += t.seriesId >= 0;
  CHECK(stacks == 1);

  const Groups empty = buildGroups({}, {});
  CHECK(empty.tiles.empty() && empty.names.empty() && empty.members.empty());
  const Groups noSidecar = buildGroups({}, books);
  CHECK(noSidecar.tiles.size() == books.size());
}

static SeriesBook sb(const char* title, const char* path, bool hasNumber, float number) {
  SeriesBook b;
  b.title = title;
  b.path = path;
  b.hasNumber = hasNumber;
  b.number = number;
  return b;
}

static void testSeriesOrder() {
  // Numbered books first by number, ties by title, then unnumbered by title: Oz as it sits scattered on a card.
  std::vector<SeriesBook> books = {sb("Road to Oz", "/e.epub", true, 5),      sb("Ozma of Oz", "/c.epub", true, 3),
                                   sb("Extra Story", "/z.epub", false, 0),    sb("Wonderful Wizard", "/a.epub", true, 1),
                                   sb("Another Extra", "/y.epub", false, 0),  sb("Marvelous Land", "/b.epub", true, 2),
                                   sb("Tie B", "/t2.epub", true, 4),          sb("tie a", "/t1.epub", true, 4)};
  sortSeriesBooks(books);
  const char* expected[] = {"Wonderful Wizard", "Marvelous Land", "Ozma of Oz", "tie a", "Tie B", "Road to Oz",
                            "Another Extra",    "Extra Story"};
  CHECK(books.size() == 8);
  for (size_t i = 0; i < 8; ++i) CHECK(books[i].title == expected[i]);
  // Same title and number: the path decides, so repeated sorts agree.
  std::vector<SeriesBook> twins = {sb("Same", "/b", true, 1), sb("Same", "/a", true, 1)};
  sortSeriesBooks(twins);
  CHECK(twins[0].path == "/a");
  // Fractions sort between their neighbours.
  std::vector<SeriesBook> frac = {sb("c", "/c", true, 3), sb("b", "/b", true, 2.5f), sb("a", "/a", true, 2)};
  sortSeriesBooks(frac);
  CHECK(frac[0].title == "a" && frac[1].title == "b" && frac[2].title == "c");
  std::vector<SeriesBook> none;
  sortSeriesBooks(none);
  CHECK(none.empty());
}

static void testNumberFormat() {
  CHECK(formatSeriesNumber(1) == "1");
  CHECK(formatSeriesNumber(10) == "10");
  CHECK(formatSeriesNumber(2.5f) == "2.5");
  CHECK(formatSeriesNumber(0) == "0");
  CHECK(formatSeriesNumber(0.5f) == "0.5");
  CHECK(formatSeriesNumber(3.04f) == "3");      // rounds to a tenth, so no ".0" tail
  CHECK(formatSeriesNumber(3.96f) == "4");      // carry into the whole part
  CHECK(formatSeriesNumber(1.25f) == "1.3");    // half rounds up
  CHECK(formatSeriesNumber(-1) == "-1");
  CHECK(formatSeriesNumber(-0.01f) == "0");
  CHECK(formatSeriesNumber(std::numeric_limits<float>::quiet_NaN()) == "0");
  CHECK(formatSeriesNumber(std::numeric_limits<float>::infinity()) == "0");
  CHECK(formatSeriesNumber(1.0e12f).size() > 0);  // never crashes on absurd values
}

static void testLimits() {
  // The CLX1 bound: 4096 books, all in one series, still groups and keeps uint16 rows valid.
  std::vector<Entry> entries;
  std::vector<Book> books;
  for (uint64_t i = 1; i <= MAX_BOOKS; ++i) {
    entries.push_back(entry(i, "Big", true, static_cast<float>(i)));
    books.push_back(bookOf(entries.back()));
  }
  std::vector<uint8_t> bytes;
  serialize(entries, bytes);
  std::vector<Entry> parsed;
  CHECK(parse(bytes.data(), bytes.size(), parsed) && parsed.size() == MAX_BOOKS);
  const Groups g = buildGroups(parsed, books);
  CHECK(g.tiles.size() == 1 && g.tiles[0].count == MAX_BOOKS && g.tiles[0].row == 0);
  // Past the bound the extra books are ignored, not wrapped around.
  books.push_back(Book{999999, 1, 1});
  CHECK(buildGroups(parsed, books).tiles.size() == 1);
}

int main() {
  testNormalize();
  testRoundTrip();
  testRejectsCorruption();
  testMockupLibrary();
  testRules();
  testSeriesOrder();
  testNumberFormat();
  testLimits();
  if (failures == 0) std::printf("series core: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
