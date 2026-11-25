#pragma once

// Series sidecar for the Picco Library: which books belong to which series, and the pure grouping rules.
//
// Free of Arduino, HalStorage and Epub so the whole thing is host-testable (test/series_index). File I/O and the
// EPUB metadata pass live in src/util/SeriesStore.
//
// File layout (SRS1, little-endian), kept apart from the CLX1 library index on purpose so the stock index format and
// its tests are untouched:
//   header   16 bytes: magic "SRS1", u8 version, u8 reserved, u16 count, u32 selfSize, u32 reserved
//   records  count x { u64 pathHash, u32 fileSize, u32 modTime, f32 number, u8 flags, u8 nameLen, name[nameLen] }
// Records are strictly ascending by pathHash so a reader can binary search. A record with an empty name is a book
// that was checked and has no series; keeping it stops the next refresh from parsing the same book again.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace series {

inline constexpr char MAGIC[4] = {'S', 'R', 'S', '1'};
inline constexpr uint8_t FORMAT_VERSION = 1;
inline constexpr size_t HEADER_BYTES = 16;
inline constexpr size_t MAX_NAME_BYTES = 96;
inline constexpr uint16_t MAX_BOOKS = 4096;  // same bound as the CLX1 index
inline constexpr uint8_t FLAG_HAS_NUMBER = 1;

struct Entry {
  uint64_t pathHash = 0;
  uint32_t fileSize = 0;
  uint32_t modTime = 0;
  bool hasNumber = false;
  float number = 0.0f;
  std::string name;  // normalized display name; empty means "not in a series"
};

// Trim, collapse runs of whitespace to one space, and cut to MAX_NAME_BYTES on a UTF-8 boundary.
std::string normalizeName(const std::string& raw);
// Grouping key: the normalized name with ASCII letters lowercased. Non-ASCII bytes pass through unchanged.
std::string foldName(const std::string& name);

// Sorts by pathHash internally. Entries with a duplicate hash keep the first one.
void serialize(std::vector<Entry> entries, std::vector<uint8_t>& out);
// Validates everything it reads and fails closed: wrong magic or version, size mismatch, count over MAX_BOOKS,
// out-of-bounds names, unknown flags, non-finite numbers, or hashes that are not strictly ascending.
// With `skipUnnamed`, "not in a series" records are validated but not kept, which is all the Series tab needs and
// keeps the resident list to the books that matter. The refresh pass keeps them (it must not re-parse those books).
bool parse(const uint8_t* data, size_t len, std::vector<Entry>& out, bool skipUnnamed = false);
// `entries` must be sorted by pathHash (parse() guarantees it). Matches on all three identity fields.
const Entry* find(const std::vector<Entry>& entries, uint64_t pathHash, uint32_t fileSize, uint32_t modTime);

// One library book, in the order the Library displays them. `row` is its display row (sort-order position).
struct Book {
  uint64_t pathHash = 0;
  uint32_t fileSize = 0;
  uint32_t modTime = 0;
};

struct Member {
  uint16_t seriesId = 0;
  uint16_t row = 0;
  bool hasNumber = false;
  float number = 0.0f;
};

// seriesId -1 is a standalone book. For a stack, `row` is the cover book's row and `count` is its book count.
struct Tile {
  int32_t seriesId = -1;
  uint16_t row = 0;
  uint16_t count = 1;
};

struct Groups {
  std::vector<std::string> names;  // by seriesId, display name of the first book seen
  std::vector<Tile> tiles;         // display order: a stack sits where its first book sits
  std::vector<Member> members;     // sorted by seriesId, then number (unnumbered last), then row
  // Member range of a series: [first, last). Empty range for an unknown id.
  void memberRange(int32_t seriesId, size_t& first, size_t& last) const;
};

// Drops the standalone tiles, leaving only stacks (the Series tab lists nothing else). Order is unchanged.
void keepStacksOnly(Groups& groups);

// One book inside an opened series, as the expanded series screen needs it.
struct SeriesBook {
  std::string title;
  std::string path;
  bool hasNumber = false;
  float number = 0.0f;
  std::string author;  // for the book actions card and Book Info
  uint64_t fileSize = 0;
};

// Series order: numbered books by number, then unnumbered books; ties and the unnumbered group go by title
// (case-folded), then path, so the order is the same on every visit.
void sortSeriesBooks(std::vector<SeriesBook>& books);

// "1", "2", "2.5", "10": whole numbers without a decimal point, otherwise one decimal. Integer arithmetic only,
// because the firmware's printf has no float support.
std::string formatSeriesNumber(float number);

// Series with fewer than 2 books in the library, and books without a series, stay standalone tiles in their own
// position. `entries` is the parsed sidecar (sorted by pathHash); `books` is in display order.
Groups buildGroups(const std::vector<Entry>& entries, const std::vector<Book>& books);

}  // namespace series
