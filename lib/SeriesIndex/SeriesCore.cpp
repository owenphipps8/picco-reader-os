#include "SeriesCore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace series {
namespace {

bool isSpace(const unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

void put16(std::vector<uint8_t>& out, const uint16_t v) {
  out.push_back(static_cast<uint8_t>(v));
  out.push_back(static_cast<uint8_t>(v >> 8));
}
void put32(std::vector<uint8_t>& out, const uint32_t v) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
void put64(std::vector<uint8_t>& out, const uint64_t v) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}
uint64_t get64(const uint8_t* p) { return static_cast<uint64_t>(get32(p)) | (static_cast<uint64_t>(get32(p + 4)) << 32); }

}  // namespace

std::string normalizeName(const std::string& raw) {
  std::string out;
  out.reserve(std::min(raw.size(), MAX_NAME_BYTES + 4));
  bool pendingSpace = false;
  for (const char ch : raw) {
    if (isSpace(static_cast<unsigned char>(ch))) {
      pendingSpace = !out.empty();
      continue;
    }
    if (pendingSpace) {
      out.push_back(' ');
      pendingSpace = false;
    }
    out.push_back(ch);
  }
  if (out.size() > MAX_NAME_BYTES) {
    size_t cut = MAX_NAME_BYTES;
    // Never end inside a UTF-8 sequence: step back over continuation bytes (10xxxxxx).
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
    out.resize(cut);
    while (!out.empty() && out.back() == ' ') out.pop_back();
  }
  return out;
}

std::string foldName(const std::string& name) {
  std::string out = normalizeName(name);
  for (char& ch : out) {
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  }
  return out;
}

void serialize(std::vector<Entry> entries, std::vector<uint8_t>& out) {
  std::stable_sort(entries.begin(), entries.end(),
                   [](const Entry& a, const Entry& b) { return a.pathHash < b.pathHash; });
  entries.erase(std::unique(entries.begin(), entries.end(),
                            [](const Entry& a, const Entry& b) { return a.pathHash == b.pathHash; }),
                entries.end());
  if (entries.size() > MAX_BOOKS) entries.resize(MAX_BOOKS);

  out.clear();
  out.insert(out.end(), MAGIC, MAGIC + 4);
  out.push_back(FORMAT_VERSION);
  out.push_back(0);
  put16(out, static_cast<uint16_t>(entries.size()));
  put32(out, 0);  // selfSize, patched below
  put32(out, 0);
  for (const Entry& e : entries) {
    put64(out, e.pathHash);
    put32(out, e.fileSize);
    put32(out, e.modTime);
    const float number = e.hasNumber && std::isfinite(e.number) ? e.number : 0.0f;
    uint32_t bits;
    std::memcpy(&bits, &number, sizeof(bits));
    put32(out, bits);
    out.push_back(e.hasNumber && std::isfinite(e.number) ? FLAG_HAS_NUMBER : 0);
    const std::string name = normalizeName(e.name);
    out.push_back(static_cast<uint8_t>(name.size()));
    out.insert(out.end(), name.begin(), name.end());
  }
  const uint32_t total = static_cast<uint32_t>(out.size());
  for (int i = 0; i < 4; ++i) out[8 + i] = static_cast<uint8_t>(total >> (8 * i));
}

bool parse(const uint8_t* data, const size_t len, std::vector<Entry>& out, const bool skipUnnamed) {
  out.clear();
  if (data == nullptr || len < HEADER_BYTES) return false;
  if (std::memcmp(data, MAGIC, 4) != 0 || data[4] != FORMAT_VERSION) return false;
  const uint16_t count = get16(data + 6);
  if (count > MAX_BOOKS || get32(data + 8) != len) return false;

  constexpr size_t FIXED = 8 + 4 + 4 + 4 + 1 + 1;
  size_t at = HEADER_BYTES;
  uint64_t previousHash = 0;
  if (!skipUnnamed) out.reserve(count);
  for (uint16_t i = 0; i < count; ++i) {
    if (len - at < FIXED) {
      out.clear();
      return false;
    }
    Entry e;
    e.pathHash = get64(data + at);
    e.fileSize = get32(data + at + 8);
    e.modTime = get32(data + at + 12);
    const uint32_t bits = get32(data + at + 16);
    std::memcpy(&e.number, &bits, sizeof(bits));
    const uint8_t flags = data[at + 20];
    const uint8_t nameLen = data[at + 21];
    at += FIXED;
    if ((flags & ~FLAG_HAS_NUMBER) != 0 || nameLen > MAX_NAME_BYTES || len - at < nameLen ||
        (i > 0 && e.pathHash <= previousHash)) {
      out.clear();
      return false;
    }
    e.hasNumber = (flags & FLAG_HAS_NUMBER) != 0;
    if (e.hasNumber && !std::isfinite(e.number)) {
      out.clear();
      return false;
    }
    if (!e.hasNumber) e.number = 0.0f;
    e.name.assign(reinterpret_cast<const char*>(data + at), nameLen);
    at += nameLen;
    previousHash = e.pathHash;
    if (!(skipUnnamed && e.name.empty())) out.push_back(std::move(e));
  }
  if (at != len) {
    out.clear();
    return false;
  }
  return true;
}

const Entry* find(const std::vector<Entry>& entries, const uint64_t pathHash, const uint32_t fileSize,
                  const uint32_t modTime) {
  const auto it = std::lower_bound(entries.begin(), entries.end(), pathHash,
                                   [](const Entry& e, const uint64_t h) { return e.pathHash < h; });
  if (it == entries.end() || it->pathHash != pathHash) return nullptr;
  return it->fileSize == fileSize && it->modTime == modTime ? &*it : nullptr;
}

void Groups::memberRange(const int32_t seriesId, size_t& first, size_t& last) const {
  first = last = 0;
  if (seriesId < 0) return;
  const auto lo = std::lower_bound(members.begin(), members.end(), seriesId,
                                   [](const Member& m, const int32_t id) { return static_cast<int32_t>(m.seriesId) < id; });
  auto hi = lo;
  while (hi != members.end() && static_cast<int32_t>(hi->seriesId) == seriesId) ++hi;
  first = static_cast<size_t>(lo - members.begin());
  last = static_cast<size_t>(hi - members.begin());
}

void sortSeriesBooks(std::vector<SeriesBook>& books) {
  std::stable_sort(books.begin(), books.end(), [](const SeriesBook& a, const SeriesBook& b) {
    if (a.hasNumber != b.hasNumber) return a.hasNumber;
    if (a.hasNumber && a.number != b.number) return a.number < b.number;
    const std::string ta = foldName(a.title);
    const std::string tb = foldName(b.title);
    if (ta != tb) return ta < tb;
    return a.path < b.path;
  });
}

std::string formatSeriesNumber(const float number) {
  if (!std::isfinite(number)) return "0";
  const bool negative = number < 0;
  // Tenths as an integer, rounded half away from zero; clamp so the cast below cannot overflow.
  const double magnitude = std::fabs(static_cast<double>(number));
  const long long tenths = magnitude > 1.0e9 ? 10000000000LL : static_cast<long long>(magnitude * 10.0 + 0.5);
  std::string out = negative && tenths != 0 ? "-" : "";
  out += std::to_string(tenths / 10);
  if (tenths % 10 != 0) {
    out += '.';
    out += static_cast<char>('0' + tenths % 10);
  }
  return out;
}

void keepStacksOnly(Groups& groups) {
  groups.tiles.erase(std::remove_if(groups.tiles.begin(), groups.tiles.end(),
                                    [](const Tile& t) { return t.seriesId < 0; }),
                     groups.tiles.end());
}

Groups buildGroups(const std::vector<Entry>& entries, const std::vector<Book>& books) {
  Groups g;
  const size_t total = std::min<size_t>(books.size(), MAX_BOOKS);

  // Pass 1: the series each book claims, and how many books each series has in this library.
  std::unordered_map<std::string, int32_t> idByFold;
  std::vector<int32_t> seriesOfRow(total, -1);
  std::vector<const Entry*> entryOfRow(total, nullptr);
  std::vector<uint16_t> bookCount;
  for (size_t row = 0; row < total; ++row) {
    const Book& b = books[row];
    const Entry* e = find(entries, b.pathHash, b.fileSize, b.modTime);
    if (e == nullptr || e->name.empty()) continue;
    const std::string key = foldName(e->name);
    if (key.empty()) continue;
    auto [it, added] = idByFold.try_emplace(key, static_cast<int32_t>(g.names.size()));
    if (added) {
      g.names.push_back(normalizeName(e->name));
      bookCount.push_back(0);
    }
    seriesOfRow[row] = it->second;
    entryOfRow[row] = e;
    ++bookCount[static_cast<size_t>(it->second)];
  }

  // Pass 2: only series of two or more books become stacks. Renumber them densely so ids index `names`.
  std::vector<int32_t> stackId(g.names.size(), -1);
  std::vector<std::string> stackNames;
  for (size_t id = 0; id < g.names.size(); ++id) {
    if (bookCount[id] < 2) continue;
    stackId[id] = static_cast<int32_t>(stackNames.size());
    stackNames.push_back(g.names[id]);
  }
  g.names = std::move(stackNames);

  for (size_t row = 0; row < total; ++row) {
    if (seriesOfRow[row] < 0) continue;
    const int32_t id = stackId[static_cast<size_t>(seriesOfRow[row])];
    seriesOfRow[row] = id;  // -1 when the series is too small to stack
    if (id < 0) continue;
    Member m;
    m.seriesId = static_cast<uint16_t>(id);
    m.row = static_cast<uint16_t>(row);
    m.hasNumber = entryOfRow[row]->hasNumber;
    m.number = m.hasNumber ? entryOfRow[row]->number : 0.0f;
    g.members.push_back(m);
  }
  std::sort(g.members.begin(), g.members.end(), [](const Member& a, const Member& b) {
    if (a.seriesId != b.seriesId) return a.seriesId < b.seriesId;
    if (a.hasNumber != b.hasNumber) return a.hasNumber;  // numbered books first
    if (a.hasNumber && a.number != b.number) return a.number < b.number;
    return a.row < b.row;
  });

  // Pass 3: tiles in display order. A stack sits where its first book sits; its cover is the lowest-numbered book.
  std::vector<bool> placed(g.names.size(), false);
  for (size_t row = 0; row < total; ++row) {
    const int32_t id = seriesOfRow[row];
    Tile t;
    if (id < 0) {
      t.row = static_cast<uint16_t>(row);
      g.tiles.push_back(t);
      continue;
    }
    if (placed[static_cast<size_t>(id)]) continue;
    placed[static_cast<size_t>(id)] = true;
    size_t first, last;
    g.memberRange(id, first, last);
    t.seriesId = id;
    t.row = g.members[first].row;
    t.count = static_cast<uint16_t>(last - first);
    g.tiles.push_back(t);
  }
  return g;
}

}  // namespace series
