#include "FinishedSet.h"

#include <algorithm>

namespace finished {

bool Set::contains(const uint64_t hash) const { return std::binary_search(hashes_.begin(), hashes_.end(), hash); }

bool Set::insert(const uint64_t hash) {
  const auto it = std::lower_bound(hashes_.begin(), hashes_.end(), hash);
  if (it != hashes_.end() && *it == hash) return false;
  if (hashes_.size() >= kMaxBooks) return false;
  hashes_.insert(it, hash);
  return true;
}

bool Set::erase(const uint64_t hash) {
  const auto it = std::lower_bound(hashes_.begin(), hashes_.end(), hash);
  if (it == hashes_.end() || *it != hash) return false;
  hashes_.erase(it);
  return true;
}

std::vector<uint8_t> Set::serialize() const {
  std::vector<uint8_t> out;
  out.reserve(kHeaderBytes + hashes_.size() * 8);
  out.push_back('F');
  out.push_back('I');
  out.push_back('N');
  out.push_back('1');
  const uint32_t count = static_cast<uint32_t>(hashes_.size());
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(count >> (8 * i)));
  for (const uint64_t hash : hashes_) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(hash >> (8 * i)));
  }
  return out;
}

bool Set::parse(const uint8_t* bytes, const size_t length) {
  hashes_.clear();
  if (bytes == nullptr || length < kHeaderBytes) return false;
  if (bytes[0] != 'F' || bytes[1] != 'I' || bytes[2] != 'N' || bytes[3] != '1') return false;
  uint32_t count = 0;
  for (int i = 0; i < 4; ++i) count |= static_cast<uint32_t>(bytes[4 + i]) << (8 * i);
  if (count > kMaxBooks || length != kHeaderBytes + static_cast<size_t>(count) * 8) return false;
  std::vector<uint64_t> parsed;
  parsed.reserve(count);
  for (uint32_t n = 0; n < count; ++n) {
    uint64_t hash = 0;
    for (int i = 0; i < 8; ++i) hash |= static_cast<uint64_t>(bytes[kHeaderBytes + n * 8 + i]) << (8 * i);
    if (!parsed.empty() && hash <= parsed.back()) return false;  // must be strictly ascending
    parsed.push_back(hash);
  }
  hashes_ = std::move(parsed);
  return true;
}

}  // namespace finished
