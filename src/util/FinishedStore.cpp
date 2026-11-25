#include "FinishedStore.h"

#include <FinishedSet.h>
#include <HalStorage.h>
#include <LibraryFormat.h>
#include <Logging.h>
#include <Memory.h>

#include <mutex>
#include <vector>

namespace {
constexpr char CACHE_DIR[] = "/.crosspoint";
constexpr char FINISHED_PATH[] = "/.crosspoint/finished.bin";
constexpr char FINISHED_TMP_PATH[] = "/.crosspoint/finished.tmp";

std::mutex storeMutex;
finished::Set cache;
bool loaded = false;

uint64_t hashOf(const std::string& path) { return library::clixPathHash(path.data(), path.size()); }

// Caller holds storeMutex. A missing or damaged file is an empty set.
void ensureLoaded() {
  if (loaded) return;
  loaded = true;
  cache = finished::Set{};
  HalFile file;
  if (!Storage.openFileForRead("FINISHED", FINISHED_PATH, file)) return;
  const size_t size = file.size();
  if (size < finished::kHeaderBytes || size > finished::kHeaderBytes + finished::kMaxBooks * 8) {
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
  if (got < 0 || static_cast<size_t>(got) != size || !cache.parse(buffer.get(), size)) {
    LOG_ERR("FINISHED", "finished.bin failed validation; starting empty");
    cache = finished::Set{};
  }
}

bool save() {
  const std::vector<uint8_t> bytes = cache.serialize();
  Storage.mkdir(CACHE_DIR);
  Storage.remove(FINISHED_TMP_PATH);
  HalFile file;
  if (!Storage.openFileForWrite("FINISHED", FINISHED_TMP_PATH, file)) return false;
  const size_t written = file.write(bytes.data(), bytes.size());
  file.flush();
  file.close();
  if (written != bytes.size()) {
    Storage.remove(FINISHED_TMP_PATH);
    return false;
  }
  Storage.remove(FINISHED_PATH);
  if (!Storage.rename(FINISHED_TMP_PATH, FINISHED_PATH)) {
    LOG_ERR("FINISHED", "rename finished.tmp failed");
    return false;
  }
  return true;
}
}  // namespace

namespace FinishedStore {

bool isFinished(const std::string& bookPath) {
  std::lock_guard<std::mutex> lock(storeMutex);
  ensureLoaded();
  return cache.contains(hashOf(bookPath));
}

bool setFinished(const std::string& bookPath, const bool finishedState) {
  std::lock_guard<std::mutex> lock(storeMutex);
  ensureLoaded();
  const uint64_t hash = hashOf(bookPath);
  const bool changed = finishedState ? cache.insert(hash) : cache.erase(hash);
  if (!changed) return finishedState ? cache.contains(hash) : true;  // already in the wanted state
  if (!save()) {
    // Keep memory and file in step: undo the change that could not be saved.
    if (finishedState) cache.erase(hash); else cache.insert(hash);
    return false;
  }
  return true;
}

}  // namespace FinishedStore
