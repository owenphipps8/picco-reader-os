#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

// "1.1 MB" style file sizes with integer math only (the device printf has no float support). Pure, host tested.
namespace picco {

inline std::string formatFileSize(const uint64_t bytes) {
  char text[24];
  if (bytes < 1024) {
    std::snprintf(text, sizeof(text), "%u B", static_cast<unsigned>(bytes));
  } else if (bytes < 1024ULL * 1024) {
    std::snprintf(text, sizeof(text), "%u KB", static_cast<unsigned>((bytes + 512) / 1024));
  } else if (bytes < 1024ULL * 1024 * 1024) {
    // Tenths of a megabyte, rounded half up.
    const uint64_t tenths = (bytes * 10 + 1024ULL * 1024 / 2) / (1024ULL * 1024);
    std::snprintf(text, sizeof(text), "%u.%u MB", static_cast<unsigned>(tenths / 10), static_cast<unsigned>(tenths % 10));
  } else {
    const uint64_t tenths = (bytes * 10 + 1024ULL * 1024 * 1024 / 2) / (1024ULL * 1024 * 1024);
    std::snprintf(text, sizeof(text), "%u.%u GB", static_cast<unsigned>(tenths / 10), static_cast<unsigned>(tenths % 10));
  }
  return text;
}

}  // namespace picco
