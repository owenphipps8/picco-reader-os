#pragma once

#include <cstdint>

// The Library sort menu's rules, kept free of device types so they are unit tested on the host. A sort setting is the
// numeric value of library::SortOrder (checked by a static_assert in PiccoLibraryActivity.cpp):
// 0 RecentAsc, 1 RecentDesc, 2 TitleAsc, 3 TitleDesc, 4 AuthorAsc, 5 AuthorDesc.
namespace library {

enum class SortKey : uint8_t { Title = 0, Author = 1, Recent = 2 };

constexpr uint8_t kSortSettingCount = 6;
constexpr uint8_t kDefaultSortSetting = 2;  // Title A to Z

// A stored value that is out of range (a damaged settings file) falls back to the default.
constexpr uint8_t sanitizeSortSetting(const uint8_t value) { return value < kSortSettingCount ? value : kDefaultSortSetting; }

constexpr SortKey sortKeyOf(const uint8_t setting) {
  switch (sanitizeSortSetting(setting)) {
    case 0:
    case 1:
      return SortKey::Recent;
    case 4:
    case 5:
      return SortKey::Author;
    default:
      return SortKey::Title;
  }
}

constexpr bool sortIsDescending(const uint8_t setting) {
  const uint8_t value = sanitizeSortSetting(setting);
  return value == 1 || value == 3 || value == 5;
}

constexpr uint8_t sortSettingFor(const SortKey key, const bool descending) {
  switch (key) {
    case SortKey::Recent:
      return descending ? 1 : 0;
    case SortKey::Author:
      return descending ? 5 : 4;
    default:
      return descending ? 3 : 2;
  }
}

// Tapping the active key flips its direction; tapping another key selects it in its natural direction (titles and
// authors A to Z, recent newest first).
constexpr uint8_t sortSettingAfterTap(const uint8_t current, const SortKey tapped) {
  if (sortKeyOf(current) == tapped) return sortSettingFor(tapped, !sortIsDescending(current));
  return sortSettingFor(tapped, tapped == SortKey::Recent);
}

}  // namespace library
