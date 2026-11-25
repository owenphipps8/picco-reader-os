#include "ArrivalStore.h"

#include <ArrivalLog.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <mutex>
#include <vector>

namespace {
constexpr char CACHE_DIR[] = "/.crosspoint";
constexpr char ARRIVALS_PATH[] = "/.crosspoint/arrivals.bin";
constexpr char ARRIVALS_TMP_PATH[] = "/.crosspoint/arrivals.tmp";

std::mutex storeMutex;
arrivals::Log cache;
bool loaded = false;
bool fileValid = false;  // the saved file existed and passed validation

// Caller holds storeMutex. A missing or damaged file is an empty log, and fileValid stays false (a first run).
void ensureLoaded() {
  if (loaded) return;
  loaded = true;
  fileValid = false;
  cache = arrivals::Log{};
  HalFile file;
  if (!Storage.openFileForRead("ARRIVALS", ARRIVALS_PATH, file)) return;
  const size_t size = file.size();
  if (size < arrivals::kHeaderBytes || size > arrivals::kHeaderBytes + arrivals::kMaxBooks * arrivals::kEntryBytes) {
    file.close();
    return;
  }
  auto buffer = makeUniqueNoThrow<uint8_t[]>(size);
  if (!buffer) {
    file.close();
    return;
  }
  const int got = file.read(buffer.get(), size);
  file.close();
  if (got < 0 || static_cast<size_t>(got) != size) return;
  if (!cache.parse(buffer.get(), size)) {
    LOG_ERR("ARRIVALS", "arrivals.bin failed validation; starting over");
    cache = arrivals::Log{};
    return;
  }
  fileValid = true;
}

bool save() {
  const std::vector<uint8_t> bytes = cache.serialize();
  Storage.mkdir(CACHE_DIR);
  Storage.remove(ARRIVALS_TMP_PATH);
  HalFile file;
  if (!Storage.openFileForWrite("ARRIVALS", ARRIVALS_TMP_PATH, file)) return false;
  const size_t written = file.write(bytes.data(), bytes.size());
  file.flush();
  file.close();
  if (written != bytes.size()) {
    Storage.remove(ARRIVALS_TMP_PATH);
    return false;
  }
  Storage.remove(ARRIVALS_PATH);
  if (!Storage.rename(ARRIVALS_TMP_PATH, ARRIVALS_PATH)) {
    LOG_ERR("ARRIVALS", "rename arrivals.tmp failed");
    return false;
  }
  return true;
}
}  // namespace

namespace ArrivalStore {

void update(library::LibraryIndexFile& index, const library::CardFingerprint* card) {
  std::lock_guard<std::mutex> lock(storeMutex);
  ensureLoaded();
  if (!index.isOpen()) return;
  const uint16_t total = index.bookCount();
  // Nothing on the card changed since the log was last reconciled: skip reading every record.
  if (fileValid && card != nullptr && cache.cardCount() == card->count && cache.cardSum() == card->sum &&
      cache.size() == total) {
    return;
  }
  std::vector<arrivals::Book> current;
  current.reserve(total);
  for (uint16_t ordinal = 0; ordinal < total; ++ordinal) {
    library::ClixRecord record{};
    uint64_t hash = 0;
    if (!index.readRecord(ordinal, record) || !index.readPathHash(record, hash)) {
      LOG_ERR("ARRIVALS", "index read failed at %u; log left as it was", static_cast<unsigned>(ordinal));
      return;  // a partial list would wrongly drop books from the log
    }
    current.push_back(arrivals::Book{hash, record.modificationTime});
  }
  const arrivals::Log before = cache;
  const bool wasValid = fileValid;
  const bool changed = cache.reconcile(std::move(current), /*baseline=*/!fileValid);
  cache.setCard(card != nullptr ? card->count : 0, card != nullptr ? card->sum : 0);
  const bool cardChanged = cache.cardCount() != before.cardCount() || cache.cardSum() != before.cardSum();
  if (wasValid && !changed && !cardChanged) return;
  if (!save()) {
    LOG_ERR("ARRIVALS", "arrivals.bin not saved");
    cache = before;  // memory follows the file, so the next call retries
    return;
  }
  fileValid = true;
}

uint32_t seqOf(const uint64_t pathHash) {
  std::lock_guard<std::mutex> lock(storeMutex);
  ensureLoaded();
  return cache.seqOf(pathHash);
}

}  // namespace ArrivalStore
