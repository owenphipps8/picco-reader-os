// Host test for lib/ArrivalLog. No arguments: self checks. "--script": reads steps from stdin and prints the serialized
// log (hex) after each one, so test_picco_downloaded.py can compare it with an independent Python model.
//   step := ("baseline" | "update") card_count card_sum, then lines "hash modtime", then a line "end"
#include <ArrivalLog.h>

#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
      ++failures;                                                  \
    }                                                              \
  } while (0)

using arrivals::Book;
using arrivals::Log;

static std::vector<Book> books(std::initializer_list<std::pair<uint64_t, uint32_t>> list) {
  std::vector<Book> out;
  for (const auto& p : list) out.push_back(Book{p.first, p.second});
  return out;
}

static void testBaselineAndArrivals() {
  Log log;
  CHECK(log.reconcile(books({{10, 1}, {20, 2}, {30, 3}}), true));
  CHECK(log.size() == 3 && log.arrivalCount() == 0);
  CHECK(!log.reconcile(books({{10, 1}, {20, 2}, {30, 3}}), false));  // nothing new, nothing changes
  // Two new books in one batch: the newer file gets the higher number. Order of the input does not matter.
  CHECK(log.reconcile(books({{50, 900}, {10, 1}, {40, 100}, {20, 2}, {30, 3}}), false));
  CHECK(log.seqOf(10) == 0 && log.seqOf(20) == 0 && log.seqOf(30) == 0);
  CHECK(log.seqOf(40) == 1 && log.seqOf(50) == 2);
  // A later batch continues the numbering.
  CHECK(log.reconcile(books({{60, 5}, {10, 1}, {40, 100}, {50, 900}, {20, 2}, {30, 3}}), false));
  CHECK(log.seqOf(60) == 3);
  // Same modification time: ties break by hash, so the result is deterministic.
  Log tie;
  tie.reconcile(books({{1, 1}}), true);
  tie.reconcile(books({{1, 1}, {9, 7}, {5, 7}}), false);
  CHECK(tie.seqOf(5) == 1 && tie.seqOf(9) == 2);
}

static void testRemovalPrunes() {
  Log log;
  log.reconcile(books({{1, 1}, {2, 2}}), true);
  log.reconcile(books({{1, 1}, {2, 2}, {3, 3}}), false);
  CHECK(log.seqOf(3) == 1);
  CHECK(log.reconcile(books({{1, 1}, {2, 2}}), false));  // book 3 deleted
  CHECK(log.size() == 2 && log.seqOf(3) == 0);
  // The same path coming back later is a fresh arrival with a new number, never the old one.
  log.reconcile(books({{1, 1}, {2, 2}, {3, 3}}), false);
  CHECK(log.seqOf(3) == 2);
}

static void testDuplicatesAndLimits() {
  Log log;
  log.reconcile(books({{7, 1}, {7, 2}, {7, 3}}), true);
  CHECK(log.size() == 1);
  Log big;
  std::vector<Book> many;
  for (uint64_t i = 1; i <= arrivals::kMaxBooks + 50; ++i) many.push_back(Book{i, 1});
  big.reconcile(many, true);
  CHECK(big.size() == arrivals::kMaxBooks);
  const auto bytes = big.serialize();
  CHECK(bytes.size() == arrivals::kHeaderBytes + arrivals::kMaxBooks * arrivals::kEntryBytes);
}

static void testArrivalCap() {
  Log log;
  log.reconcile(books({{1, 1}}), true);
  std::vector<Book> current = {{1, 1}};
  for (uint64_t i = 0; i < arrivals::kMaxArrivals + 25; ++i) {
    current.push_back(Book{1000 + i, static_cast<uint32_t>(10 + i)});
    log.reconcile(current, false);  // one arrival per step
  }
  CHECK(log.arrivalCount() == arrivals::kMaxArrivals);
  CHECK(log.size() == current.size());                 // demoted books stay known
  CHECK(log.seqOf(1000) == 0);                         // the oldest arrivals were demoted
  CHECK(log.seqOf(1000 + arrivals::kMaxArrivals + 24) == arrivals::kMaxArrivals + 25);  // newest keeps its number
  const uint32_t before = log.seqOf(1000 + 100);
  CHECK(before != 0 && before == 101);
  // A demoted book does not come back as a new arrival.
  CHECK(!log.reconcile(current, false));
  // One big batch over the cap keeps the newest files.
  Log batch;
  batch.reconcile(books({{1, 1}}), true);
  std::vector<Book> all = {{1, 1}};
  for (uint64_t i = 0; i < arrivals::kMaxArrivals + 10; ++i) all.push_back(Book{5000 + i, static_cast<uint32_t>(100 + i)});
  batch.reconcile(all, false);
  CHECK(batch.arrivalCount() == arrivals::kMaxArrivals);
  CHECK(batch.seqOf(5000) == 0 && batch.seqOf(5009) == 0 && batch.seqOf(5010) != 0);
}

static void testSerialize() {
  Log log;
  log.reconcile(books({{10, 1}, {20, 2}}), true);
  log.reconcile(books({{10, 1}, {20, 2}, {30, 9}, {25, 4}}), false);
  log.setCard(4, 0x1122334455667788ULL);
  const auto bytes = log.serialize();
  CHECK(bytes.size() == arrivals::kHeaderBytes + 4 * arrivals::kEntryBytes);
  CHECK(std::memcmp(bytes.data(), "ARV1", 4) == 0);
  Log back;
  CHECK(back.parse(bytes.data(), bytes.size()));
  CHECK(back.entries() == log.entries() && back.cardCount() == 4 && back.cardSum() == 0x1122334455667788ULL);
  CHECK(back.seqOf(25) == 1 && back.seqOf(30) == 2);
  // The numbering continues after a reload.
  back.reconcile(books({{10, 1}, {20, 2}, {30, 9}, {25, 4}, {40, 50}}), false);
  CHECK(back.seqOf(40) == 3);

  Log bad;
  auto corrupt = bytes;
  corrupt[0] = 'X';
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;
  corrupt.push_back(0);
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;
  corrupt.pop_back();
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;  // swap two entries: not ascending
  for (size_t i = 0; i < arrivals::kEntryBytes; ++i) std::swap(corrupt[24 + i], corrupt[36 + i]);
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;  // duplicate hash
  for (size_t i = 0; i < 8; ++i) corrupt[36 + i] = corrupt[24 + i];
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;  // arrival number not below nextSeq
  corrupt[24 + 8] = 0xFF;
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;  // count over the limit
  corrupt[4] = 0xFF;
  corrupt[5] = 0xFF;
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  corrupt = bytes;  // nextSeq of zero
  corrupt[8] = corrupt[9] = corrupt[10] = corrupt[11] = 0;
  CHECK(!bad.parse(corrupt.data(), corrupt.size()));
  CHECK(!bad.parse(nullptr, 0));
  CHECK(!bad.parse(bytes.data(), 5));
  // A failed parse leaves a previously loaded log empty and the numbering reset.
  Log loaded;
  CHECK(loaded.parse(bytes.data(), bytes.size()) && loaded.size() == 4);
  CHECK(!loaded.parse(corrupt.data(), corrupt.size()) && loaded.size() == 0 && loaded.cardCount() == 0);
}

static int runScript() {
  Log log;
  std::string word;
  while (std::cin >> word) {
    uint32_t count = 0;
    unsigned long long sum = 0;
    std::cin >> count >> sum;
    std::vector<Book> current;
    std::string a;
    while (std::cin >> a && a != "end") {
      unsigned long long mt = 0;
      std::cin >> mt;
      current.push_back(Book{std::stoull(a), static_cast<uint32_t>(mt)});
    }
    log.reconcile(current, word == "baseline");
    log.setCard(count, sum);
    for (const uint8_t b : log.serialize()) std::printf("%02x", b);
    std::printf("\n");
  }
  return 0;
}

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--script") == 0) return runScript();
  testBaselineAndArrivals();
  testRemovalPrunes();
  testDuplicatesAndLimits();
  testArrivalCap();
  testSerialize();
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
