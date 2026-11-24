#include "SeriesStore.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>

namespace {
constexpr char CACHE_DIR[] = "/.crosspoint";
constexpr char SERIES_PATH[] = "/.crosspoint/series.bin";
constexpr char SERIES_TMP_PATH[] = "/.crosspoint/series.tmp";
// Largest valid file: header plus MAX_BOOKS records of the fixed part and a full-length name.
constexpr size_t MAX_FILE_BYTES = series::HEADER_BYTES + static_cast<size_t>(series::MAX_BOOKS) * (22 + series::MAX_NAME_BYTES);

bool readWholeFile(std::vector<uint8_t>& bytes) {
  bytes.clear();
  HalFile file;
  if (!Storage.openFileForRead("SERIES", SERIES_PATH, file)) return false;
  const size_t size = file.size();
  if (size < series::HEADER_BYTES || size > MAX_FILE_BYTES) {
    file.close();
    return false;
  }
  auto buffer = makeUniqueNoThrow<uint8_t[]>(size);
  if (!buffer) {
    LOG_ERR("SERIES", "OOM reading series.bin (%u bytes)", static_cast<unsigned>(size));
    file.close();
    return false;
  }
  const int got = file.read(buffer.get(), size);
  file.close();
  if (got < 0 || static_cast<size_t>(got) != size) return false;
  bytes.assign(buffer.get(), buffer.get() + size);
  return true;
}

bool writeWholeFile(const std::vector<uint8_t>& bytes) {
  Storage.mkdir(CACHE_DIR);
  Storage.remove(SERIES_TMP_PATH);
  HalFile file;
  if (!Storage.openFileForWrite("SERIES", SERIES_TMP_PATH, file)) return false;
  const size_t written = file.write(bytes.data(), bytes.size());
  file.flush();
  file.close();
  if (written != bytes.size()) {
    Storage.remove(SERIES_TMP_PATH);
    return false;
  }
  Storage.remove(SERIES_PATH);
  if (!Storage.rename(SERIES_TMP_PATH, SERIES_PATH)) {
    LOG_ERR("SERIES", "rename series.tmp failed");
    return false;
  }
  return true;
}

// Series name and number for one book; false when its metadata could not be read at all.
bool readSeries(const std::string& path, series::Entry& entry) {
  if (!FsHelpers::hasEpubExtension(path)) return true;  // XTC, TXT and MD carry no series
  // EPUB parsers exceed the stack budget; keep them on the heap.
  auto epub = makeUniqueNoThrow<Epub>(path, CACHE_DIR);
  if (!epub) return false;
  Epub::SyncMetadata metadata;
  if (!epub->loadSyncMetadata(metadata)) return false;
  entry.name = series::normalizeName(metadata.series);
  if (!entry.name.empty() && metadata.seriesIndex.has_value() && std::isfinite(*metadata.seriesIndex)) {
    entry.hasNumber = true;
    entry.number = *metadata.seriesIndex;
  }
  return true;
}
}  // namespace

namespace SeriesStore {

bool load(std::vector<series::Entry>& out, const bool keepUnnamed) {
  out.clear();
  std::vector<uint8_t> bytes;
  if (!readWholeFile(bytes)) return false;
  if (!series::parse(bytes.data(), bytes.size(), out, !keepUnnamed)) {
    LOG_ERR("SERIES", "series.bin failed validation; it will be rebuilt");
    out.clear();
    return false;
  }
  return true;
}

bool refresh(library::LibraryIndexFile& index, std::vector<series::Entry>& out,
             const std::function<void(int)>& progress) {
  out.clear();
  std::vector<series::Entry> previous;
  load(previous, true);  // a missing or invalid file just means every book is parsed

  const int total = index.bookCount();
  std::vector<series::Entry> fresh;
  fresh.reserve(static_cast<size_t>(total));
  int parsed = 0;
  int reused = 0;
  int lastPercent = -1;
  std::string path;
  for (int ordinal = 0; ordinal < total; ++ordinal) {
    library::ClixRecord record{};
    uint64_t hash = 0;
    if (index.readRecord(static_cast<uint16_t>(ordinal), record) && index.readPathHash(record, hash)) {
      if (const series::Entry* known = series::find(previous, hash, record.fileSize, record.modificationTime)) {
        fresh.push_back(*known);
        ++reused;
      } else if (index.readPath(record, path) && !path.empty()) {
        series::Entry entry;
        entry.pathHash = hash;
        entry.fileSize = record.fileSize;
        entry.modTime = record.modificationTime;
        // A book whose metadata cannot be read is left out, not recorded as "no series", so the next refresh retries it.
        if (readSeries(path, entry)) fresh.push_back(std::move(entry));
        ++parsed;
      }
    }
    const int percent = total > 0 ? (ordinal + 1) * 100 / total : 100;
    if (progress && percent != lastPercent && (percent % 5 == 0 || percent == 100)) {
      progress(percent);
      lastPercent = percent;
    }
  }
  LOG_DBG("SERIES", "%d books: %d reused, %d parsed", total, reused, parsed);

  std::vector<uint8_t> bytes;
  series::serialize(fresh, bytes);
  const bool wrote = writeWholeFile(bytes);
  for (auto& entry : fresh) {
    if (!entry.name.empty()) out.push_back(std::move(entry));
  }
  std::sort(out.begin(), out.end(),
            [](const series::Entry& a, const series::Entry& b) { return a.pathHash < b.pathHash; });
  return wrote;
}

bool collectBooks(library::LibraryIndexFile& index, const library::SortOrder order, std::vector<series::Book>& books) {
  books.clear();
  const int total = index.bookCount();
  books.reserve(static_cast<size_t>(total));
  for (int row = 0; row < total; ++row) {
    series::Book book;
    const uint16_t ordinal = index.ordinalForRow(order, static_cast<uint16_t>(row));
    library::ClixRecord record{};
    // Keep every row, even an unreadable one, so a book's index here is always its display row.
    if (ordinal != 0xFFFF && index.readRecord(ordinal, record) && index.readPathHash(record, book.pathHash)) {
      book.fileSize = record.fileSize;
      book.modTime = record.modificationTime;
    }
    books.push_back(book);
  }
  return true;
}

}  // namespace SeriesStore
