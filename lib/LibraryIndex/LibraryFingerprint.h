#pragma once

#include <cstddef>
#include <cstdint>

// A cheap summary of the book files on the card: how many, and an order independent sum of one hash per file over its
// full path, size and modification time. The Library compares it with the one saved at the last check to notice books
// copied onto or removed from the card from a computer, which never mark the library index stale. Pure code with no
// device dependencies, so it is unit tested on the host (test/library_fingerprint).
namespace library {

struct CardFingerprint {
  uint32_t count = 0;
  uint64_t sum = 0;

  static uint64_t mix(const char* path, const size_t length, const uint32_t size, const uint32_t modificationTime) {
    uint64_t h = 1469598103934665603ULL;  // FNV-1a 64
    for (size_t i = 0; i < length; ++i) {
      h ^= static_cast<uint8_t>(path[i]);
      h *= 1099511628211ULL;
    }
    const uint32_t words[2] = {size, modificationTime};
    for (const uint32_t word : words) {
      for (int shift = 0; shift < 32; shift += 8) {
        h ^= (word >> shift) & 0xFFu;
        h *= 1099511628211ULL;
      }
    }
    // Final avalanche (splitmix64) so that summing many hashes does not cancel structure.
    h ^= h >> 30;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;
    h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
  }

  void add(const char* path, const size_t length, const uint32_t size, const uint32_t modificationTime) {
    ++count;
    sum += mix(path, length, size, modificationTime);
  }

  bool operator==(const CardFingerprint& other) const { return count == other.count && sum == other.sum; }
  bool operator!=(const CardFingerprint& other) const { return !(*this == other); }
};

// Saved form: "LFP1", count (u32 LE), sum (u64 LE).
constexpr size_t kFingerprintBytes = 16;

inline void serializeFingerprint(const CardFingerprint& fp, uint8_t out[kFingerprintBytes]) {
  out[0] = 'L';
  out[1] = 'F';
  out[2] = 'P';
  out[3] = '1';
  for (int i = 0; i < 4; ++i) out[4 + i] = static_cast<uint8_t>(fp.count >> (8 * i));
  for (int i = 0; i < 8; ++i) out[8 + i] = static_cast<uint8_t>(fp.sum >> (8 * i));
}

inline bool parseFingerprint(const uint8_t in[kFingerprintBytes], CardFingerprint& fp) {
  if (in[0] != 'L' || in[1] != 'F' || in[2] != 'P' || in[3] != '1') return false;
  fp.count = 0;
  fp.sum = 0;
  for (int i = 0; i < 4; ++i) fp.count |= static_cast<uint32_t>(in[4 + i]) << (8 * i);
  for (int i = 0; i < 8; ++i) fp.sum |= static_cast<uint64_t>(in[8 + i]) << (8 * i);
  return true;
}

}  // namespace library
