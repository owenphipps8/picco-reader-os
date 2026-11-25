// Host test for lib/FinishedSet. No arguments: self checks. "--hash": prints clixPathHash-compatible FNV-1a of each stdin
// line; "--roundtrip": reads hashes (one per line), builds a set, prints the serialized bytes as hex.
#include <FinishedSet.h>

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);        \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

using finished::Set;

static void testSet() {
  Set s;
  CHECK(!s.contains(5));
  CHECK(s.insert(5) && s.insert(1) && s.insert(9));
  CHECK(!s.insert(5));  // duplicate
  CHECK(s.size() == 3 && s.contains(1) && s.contains(5) && s.contains(9) && !s.contains(2));
  CHECK(s.hashes()[0] == 1 && s.hashes()[1] == 5 && s.hashes()[2] == 9);  // stays sorted
  CHECK(s.erase(5) && !s.erase(5) && !s.contains(5) && s.size() == 2);
  // Extreme values.
  CHECK(s.insert(0) && s.insert(~0ULL) && s.contains(0) && s.contains(~0ULL));
}

static void testRoundTrip() {
  Set s;
  for (uint64_t h : {42ULL, 7ULL, 0xFFFFFFFFFFFFFFFFULL, 0x0123456789ABCDEFULL, 0ULL}) s.insert(h);
  const auto bytes = s.serialize();
  CHECK(bytes.size() == finished::kHeaderBytes + 5 * 8);
  CHECK(bytes[0] == 'F' && bytes[1] == 'I' && bytes[2] == 'N' && bytes[3] == '1');
  Set back;
  CHECK(back.parse(bytes.data(), bytes.size()));
  CHECK(back.hashes() == s.hashes());
  // Empty set round trips.
  Set empty, emptyBack;
  const auto eb = empty.serialize();
  CHECK(eb.size() == finished::kHeaderBytes && emptyBack.parse(eb.data(), eb.size()) && emptyBack.size() == 0);
}

static void testRejectsDamage() {
  Set s;
  s.insert(10);
  s.insert(20);
  auto bytes = s.serialize();
  Set out;
  // Wrong magic, truncated, extended, count too large, not ascending, duplicate.
  auto bad = bytes;
  bad[0] = 'X';
  CHECK(!out.parse(bad.data(), bad.size()) && out.size() == 0);
  CHECK(!out.parse(bytes.data(), bytes.size() - 1));
  bad = bytes;
  bad.push_back(0);
  CHECK(!out.parse(bad.data(), bad.size()));
  bad = bytes;
  bad[4] = 0xFF;
  bad[5] = 0xFF;
  CHECK(!out.parse(bad.data(), bad.size()));
  bad = bytes;  // swap the two hashes: descending
  for (int i = 0; i < 8; ++i) std::swap(bad[8 + i], bad[16 + i]);
  CHECK(!out.parse(bad.data(), bad.size()));
  bad = bytes;  // duplicate
  for (int i = 0; i < 8; ++i) bad[16 + i] = bad[8 + i];
  CHECK(!out.parse(bad.data(), bad.size()));
  CHECK(!out.parse(nullptr, 0));
  CHECK(!out.parse(bytes.data(), 3));
  // A failed parse leaves a previously loaded set empty rather than half loaded.
  Set loaded;
  CHECK(loaded.parse(bytes.data(), bytes.size()) && loaded.size() == 2);
  CHECK(!loaded.parse(bad.data(), bad.size()) && loaded.size() == 0);
}

static void testCapacity() {
  Set s;
  for (uint64_t i = 0; i < finished::kMaxBooks; ++i) CHECK(s.insert(i + 1));
  CHECK(!s.insert(finished::kMaxBooks + 100));
  CHECK(s.size() == finished::kMaxBooks);
  const auto bytes = s.serialize();
  Set back;
  CHECK(back.parse(bytes.data(), bytes.size()) && back.size() == finished::kMaxBooks);
}

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--roundtrip") == 0) {
    Set s;
    std::string line;
    while (std::getline(std::cin, line)) {
      if (!line.empty()) s.insert(std::stoull(line));
    }
    for (const uint8_t b : s.serialize()) std::printf("%02x", b);
    std::printf("\n");
    return 0;
  }
  testSet();
  testRoundTrip();
  testRejectsDamage();
  testCapacity();
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
