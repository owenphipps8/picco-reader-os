#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// The set of books the reader marked as read from the Library menu, kept as sorted path hashes (clixPathHash of the
// full path). Stored in its own file, never in a book's reader progress, so marking a book cannot disturb the reading
// position. Pure code with no device dependencies (host tested: test/finished_set).
//
// File: "FIN1", count (u32 LE), then count hashes (u64 LE) in strictly ascending order.
namespace finished {

constexpr size_t kMaxBooks = 4096;
constexpr size_t kHeaderBytes = 8;

class Set {
 public:
  bool contains(uint64_t hash) const;
  // False when the hash was already present (or the set is full).
  bool insert(uint64_t hash);
  // False when the hash was not present.
  bool erase(uint64_t hash);
  size_t size() const { return hashes_.size(); }
  const std::vector<uint64_t>& hashes() const { return hashes_; }

  std::vector<uint8_t> serialize() const;
  // Validates the whole file; on any problem the set is left empty and false is returned.
  bool parse(const uint8_t* bytes, size_t length);

 private:
  std::vector<uint64_t> hashes_;
};

}  // namespace finished
