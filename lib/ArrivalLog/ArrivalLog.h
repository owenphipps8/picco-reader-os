#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Which books arrived on the card after the Picco Library first looked at it (downloaded over OPDS or Calibre, sent
// from a computer, copied over USB). Every book in the library has one entry: its path hash and an arrival number.
// Zero means "was already here" (or an arrival old enough to be dropped from the list); 1 and up are arrivals, larger
// is newer. The Downloaded tab lists the non-zero ones, newest first. Pure code with no device dependencies (host
// tested: test/arrival_log).
//
// Size is bounded: one 12 byte entry per library book (at most 4096, so under 50 KB), and at most 500 arrivals stay
// numbered; older ones go back to zero but stay known, so they never re-appear. Entries of books no longer on the card
// are dropped on every reconcile, so the file never grows past the library.
//
// File: "ARV1", count u32, nextSeq u32, card book count u32, card sum u64 (the card fingerprint the log was last
// reconciled against), then count entries of hash u64, seq u32, in strictly ascending hash order. All little endian.
namespace arrivals {

constexpr size_t kMaxBooks = 4096;
constexpr size_t kMaxArrivals = 500;
constexpr size_t kHeaderBytes = 24;
constexpr size_t kEntryBytes = 12;

struct Book {
  uint64_t hash = 0;
  uint32_t modTime = 0;  // orders books that arrive in the same batch, oldest first
};

struct Entry {
  uint64_t hash = 0;
  uint32_t seq = 0;
  bool operator==(const Entry& o) const { return hash == o.hash && seq == o.seq; }
};

class Log {
 public:
  // Brings the log in line with the books now in the library. `baseline` (no log existed yet) makes every book
  // "already here". Returns true when anything changed.
  bool reconcile(std::vector<Book> current, bool baseline);

  // Arrival number of a book, 0 when it is not an arrival.
  uint32_t seqOf(uint64_t hash) const;
  size_t arrivalCount() const;
  size_t size() const { return entries_.size(); }
  const std::vector<Entry>& entries() const { return entries_; }

  void setCard(const uint32_t count, const uint64_t sum) {
    cardCount_ = count;
    cardSum_ = sum;
  }
  uint32_t cardCount() const { return cardCount_; }
  uint64_t cardSum() const { return cardSum_; }

  std::vector<uint8_t> serialize() const;
  // Validates the whole file; on any problem the log is left empty and false is returned.
  bool parse(const uint8_t* bytes, size_t length);

 private:
  std::vector<Entry> entries_;  // sorted by hash
  uint32_t nextSeq_ = 1;
  uint32_t cardCount_ = 0;
  uint64_t cardSum_ = 0;
};

}  // namespace arrivals
