// Host test for lib/LibraryIndex/LibraryFingerprint.h and LibrarySortChoice.h (no device types, one g++ line).
// With no arguments it runs the self checks. With "--sum" it reads "path<TAB>size<TAB>mtime" lines from stdin and
// prints "count sum" so a Python reference implementation can be compared against the real header on real files.
#include <LibraryFingerprint.h>
#include <LibrarySortChoice.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

using namespace library;

static int failures = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                  \
    }                                                              \
  } while (0)

static CardFingerprint make(const std::vector<std::tuple<std::string, uint32_t, uint32_t>>& files) {
  CardFingerprint fp;
  for (const auto& f : files) fp.add(std::get<0>(f).data(), std::get<0>(f).size(), std::get<1>(f), std::get<2>(f));
  return fp;
}

static void testFingerprint() {
  const auto base = make({{"/Books/a.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}});
  CHECK(base.count == 3);
  // Same files in another order: same fingerprint.
  CHECK(base == make({{"/c.epub", 3000, 70}, {"/Books/a.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}}));
  // A book added, removed, replaced in place, renamed, moved, or touched changes it.
  CHECK(base != make({{"/Books/a.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}}));
  CHECK(base != make({{"/Books/a.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}, {"/d.epub", 1, 1}}));
  CHECK(base != make({{"/Books/a.epub", 1001, 50}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}}));
  CHECK(base != make({{"/Books/a.epub", 1000, 51}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}}));
  CHECK(base != make({{"/Books/a2.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}}));
  CHECK(base != make({{"/Other/a.epub", 1000, 50}, {"/Books/b.epub", 2000, 60}, {"/c.epub", 3000, 70}}));
  // Swapping two files' sizes between them is a change (the sum is over per-file hashes, not over fields).
  CHECK(base != make({{"/Books/a.epub", 2000, 50}, {"/Books/b.epub", 1000, 60}, {"/c.epub", 3000, 70}}));
  // An empty card.
  CHECK(CardFingerprint{} == make({}));
  CHECK(CardFingerprint{} != base);
  // Saved form round trips; a damaged one is refused.
  uint8_t bytes[kFingerprintBytes];
  serializeFingerprint(base, bytes);
  CardFingerprint back;
  CHECK(parseFingerprint(bytes, back));
  CHECK(back == base);
  bytes[0] = 'X';
  CHECK(!parseFingerprint(bytes, back));
}

static void testSortChoice() {
  // Every setting maps to a key and direction and back.
  for (uint8_t s = 0; s < kSortSettingCount; ++s) CHECK(sortSettingFor(sortKeyOf(s), sortIsDescending(s)) == s);
  CHECK(kDefaultSortSetting == 2 && sortKeyOf(2) == SortKey::Title && !sortIsDescending(2));
  CHECK(sanitizeSortSetting(6) == kDefaultSortSetting && sanitizeSortSetting(255) == kDefaultSortSetting);
  CHECK(sanitizeSortSetting(5) == 5 && sanitizeSortSetting(0) == 0);
  // Tapping the active key flips direction, twice returns to the start.
  for (uint8_t s = 0; s < kSortSettingCount; ++s) {
    const uint8_t flipped = sortSettingAfterTap(s, sortKeyOf(s));
    CHECK(sortKeyOf(flipped) == sortKeyOf(s));
    CHECK(sortIsDescending(flipped) != sortIsDescending(s));
    CHECK(sortSettingAfterTap(flipped, sortKeyOf(s)) == s);
  }
  // Tapping another key selects it in its natural direction, from any starting setting.
  for (uint8_t s = 0; s < kSortSettingCount; ++s) {
    for (const SortKey key : {SortKey::Title, SortKey::Author, SortKey::Recent}) {
      if (key == sortKeyOf(s)) continue;
      const uint8_t next = sortSettingAfterTap(s, key);
      CHECK(sortKeyOf(next) == key);
      CHECK(sortIsDescending(next) == (key == SortKey::Recent));
    }
  }
  // Documented values.
  CHECK(sortSettingFor(SortKey::Recent, false) == 0 && sortSettingFor(SortKey::Recent, true) == 1);
  CHECK(sortSettingFor(SortKey::Title, false) == 2 && sortSettingFor(SortKey::Title, true) == 3);
  CHECK(sortSettingFor(SortKey::Author, false) == 4 && sortSettingFor(SortKey::Author, true) == 5);
}

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--sum") == 0) {
    CardFingerprint fp;
    std::string line;
    while (std::getline(std::cin, line)) {
      const size_t t1 = line.find('\t');
      const size_t t2 = line.find('\t', t1 + 1);
      if (t1 == std::string::npos || t2 == std::string::npos) continue;
      const std::string path = line.substr(0, t1);
      fp.add(path.data(), path.size(), static_cast<uint32_t>(std::stoul(line.substr(t1 + 1, t2 - t1 - 1))),
             static_cast<uint32_t>(std::stoul(line.substr(t2 + 1))));
    }
    std::printf("%u %llu\n", fp.count, static_cast<unsigned long long>(fp.sum));
    return 0;
  }
  testFingerprint();
  testSortChoice();
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
