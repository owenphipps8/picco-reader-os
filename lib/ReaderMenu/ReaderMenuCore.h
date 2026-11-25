#pragma once

#include <algorithm>

// Paging and undo rules of the Picco reader menu (design/screenshots/24_ov_rmenu.png). Pure integer code with no device
// dependencies, so it is unit tested on the host (test/reader_menu).
namespace readermenu {

constexpr int kRowsPerPage = 10;  // rows that fit between the header rule and the footer rule

inline int pageCount(const int total) { return total <= 0 ? 1 : (total + kRowsPerPage - 1) / kRowsPerPage; }
inline int pageOf(const int index) { return index < 0 ? 0 : index / kRowsPerPage; }
inline int clampPage(const int page, const int total) { return std::min(std::max(page, 0), pageCount(total) - 1); }
inline int firstOnPage(const int page) { return page * kRowsPerPage; }
inline int rowsOnPage(const int page, const int total) {
  return std::max(0, std::min(kRowsPerPage, total - firstOnPage(page)));
}

// Selection after the page changes: the same row position on the new page, or the last row when that page is shorter.
inline int selectionAfterPageChange(const int selected, const int newPage, const int total) {
  if (total <= 0) return 0;
  const int position = selected < 0 ? 0 : selected % kRowsPerPage;
  return std::min(firstOnPage(clampPage(newPage, total)) + position, total - 1);
}

// Book percent for a fraction 0..1, rounded half up and clamped.
inline int percentOfFraction(const float fraction) {
  const int percent = static_cast<int>(fraction * 100.0f + 0.5f);
  return std::min(100, std::max(0, percent));
}

// The position to return to after a jump. Set before a jump, cleared by Undo or when the book changes.
struct UndoPosition {
  bool valid = false;
  int spineIndex = 0;
  int page = 0;
  bool hasOffset = false;
  unsigned offset = 0;
};

// A jump only counts as one when it lands somewhere else: jumping to where you already are leaves Undo as it was.
inline bool shouldRecordJump(const bool hasCurrent, const int currentSpine, const int targetSpine, const int currentPage,
                             const int targetPage) {
  if (!hasCurrent) return false;
  return currentSpine != targetSpine || currentPage != targetPage;
}

// Selection after the list shrank to `countAfter` entries: it stays on the same index, or on the new last entry.
inline int selectionAfterRemoval(const int selected, const int countAfter) {
  if (countAfter <= 0) return 0;
  if (selected < 0) return 0;
  return selected >= countAfter ? countAfter - 1 : selected;
}

// Tabs: 0 Chapters, 1 Bookmarks, 2 Highlights.
constexpr int kTabCount = 3;
inline int clampTab(const int tab) { return tab < 0 ? 0 : tab >= kTabCount ? kTabCount - 1 : tab; }

// Which row the long-press actions offer. Bookmarks can be renamed; highlights only opened or deleted.
inline int actionCount(const int tab) { return tab == 1 ? 3 : tab == 2 ? 2 : 0; }

}  // namespace readermenu
