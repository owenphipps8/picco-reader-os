#include "ArrivalLog.h"

#include <algorithm>

namespace arrivals {

bool Log::reconcile(std::vector<Book> current, const bool baseline) {
  std::sort(current.begin(), current.end(), [](const Book& a, const Book& b) { return a.hash < b.hash; });
  current.erase(std::unique(current.begin(), current.end(), [](const Book& a, const Book& b) { return a.hash == b.hash; }),
                current.end());
  if (current.size() > kMaxBooks) current.resize(kMaxBooks);

  std::vector<Entry> next;
  next.reserve(current.size());
  std::vector<Book> fresh;  // books the log has not seen
  size_t known = 0;
  for (const Book& book : current) {
    while (known < entries_.size() && entries_[known].hash < book.hash) ++known;
    if (known < entries_.size() && entries_[known].hash == book.hash) {
      next.push_back(entries_[known]);
    } else if (baseline) {
      next.push_back(Entry{book.hash, 0});
    } else {
      fresh.push_back(book);
    }
  }

  uint32_t nextSeq = nextSeq_;
  if (!fresh.empty()) {
    // Oldest file first, so the newest file of a batch gets the highest number.
    std::sort(fresh.begin(), fresh.end(), [](const Book& a, const Book& b) {
      return a.modTime != b.modTime ? a.modTime < b.modTime : a.hash < b.hash;
    });
    for (const Book& book : fresh) next.push_back(Entry{book.hash, nextSeq++});
    std::sort(next.begin(), next.end(), [](const Entry& a, const Entry& b) { return a.hash < b.hash; });
  }

  // Keep at most kMaxArrivals numbered: the oldest go back to zero but stay known.
  size_t arrivalsNow = 0;
  for (const Entry& e : next) arrivalsNow += e.seq != 0 ? 1 : 0;
  if (arrivalsNow > kMaxArrivals) {
    std::vector<uint32_t> seqs;
    seqs.reserve(arrivalsNow);
    for (const Entry& e : next) {
      if (e.seq != 0) seqs.push_back(e.seq);
    }
    std::sort(seqs.begin(), seqs.end());
    const uint32_t cutoff = seqs[arrivalsNow - kMaxArrivals - 1];  // this and everything older goes to zero
    for (Entry& e : next) {
      if (e.seq != 0 && e.seq <= cutoff) e.seq = 0;
    }
  }

  const bool changed = next != entries_ || nextSeq != nextSeq_;
  entries_ = std::move(next);
  nextSeq_ = nextSeq;
  return changed;
}

uint32_t Log::seqOf(const uint64_t hash) const {
  const auto it = std::lower_bound(entries_.begin(), entries_.end(), hash,
                                   [](const Entry& e, const uint64_t h) { return e.hash < h; });
  return it != entries_.end() && it->hash == hash ? it->seq : 0;
}

size_t Log::arrivalCount() const {
  size_t n = 0;
  for (const Entry& e : entries_) n += e.seq != 0 ? 1 : 0;
  return n;
}

namespace {
void put32(std::vector<uint8_t>& out, const uint32_t v) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
void put64(std::vector<uint8_t>& out, const uint64_t v) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
uint32_t get32(const uint8_t* p) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(p[i]) << (8 * i);
  return v;
}
uint64_t get64(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
  return v;
}
}  // namespace

std::vector<uint8_t> Log::serialize() const {
  std::vector<uint8_t> out;
  out.reserve(kHeaderBytes + entries_.size() * kEntryBytes);
  out.push_back('A');
  out.push_back('R');
  out.push_back('V');
  out.push_back('1');
  put32(out, static_cast<uint32_t>(entries_.size()));
  put32(out, nextSeq_);
  put32(out, cardCount_);
  put64(out, cardSum_);
  for (const Entry& e : entries_) {
    put64(out, e.hash);
    put32(out, e.seq);
  }
  return out;
}

bool Log::parse(const uint8_t* bytes, const size_t length) {
  entries_.clear();
  nextSeq_ = 1;
  cardCount_ = 0;
  cardSum_ = 0;
  if (bytes == nullptr || length < kHeaderBytes) return false;
  if (bytes[0] != 'A' || bytes[1] != 'R' || bytes[2] != 'V' || bytes[3] != '1') return false;
  const uint32_t count = get32(bytes + 4);
  const uint32_t nextSeq = get32(bytes + 8);
  if (count > kMaxBooks || length != kHeaderBytes + static_cast<size_t>(count) * kEntryBytes) return false;
  if (nextSeq == 0) return false;
  std::vector<Entry> parsed;
  parsed.reserve(count);
  size_t arrivalsSeen = 0;
  for (uint32_t n = 0; n < count; ++n) {
    const uint8_t* p = bytes + kHeaderBytes + static_cast<size_t>(n) * kEntryBytes;
    Entry e{get64(p), get32(p + 8)};
    if (!parsed.empty() && e.hash <= parsed.back().hash) return false;  // strictly ascending
    if (e.seq >= nextSeq) return false;                                  // numbers below the next one to hand out
    arrivalsSeen += e.seq != 0 ? 1 : 0;
    parsed.push_back(e);
  }
  if (arrivalsSeen > kMaxArrivals) return false;
  // Arrival numbers are unique.
  std::vector<uint32_t> seqs;
  for (const Entry& e : parsed) {
    if (e.seq != 0) seqs.push_back(e.seq);
  }
  std::sort(seqs.begin(), seqs.end());
  if (std::adjacent_find(seqs.begin(), seqs.end()) != seqs.end()) return false;
  entries_ = std::move(parsed);
  nextSeq_ = nextSeq;
  cardCount_ = get32(bytes + 12);
  cardSum_ = get64(bytes + 16);
  return true;
}

}  // namespace arrivals
