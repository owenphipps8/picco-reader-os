#pragma once

#include <LibraryIndexFile.h>
#include <SeriesCore.h>

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/picco/PiccoLibrary.h"
#include "util/ButtonNavigator.h"

// Picco Library: a 3x3 cover grid over the CLX1 library index (design/screenshots/03_library.png). Chosen by
// ActivityManager::goToLibrary() when the Picco theme is active; the other themes keep LibraryListActivity.
//
// Phase A1: the All tab, covers, progress bars, paging and opening a book.
// Phase A2: the Unread tab (books never opened, or opened and still at their first page).
// Phase B2: the Series tab, which shows only series of two or more books, one stack each (books with no series, and
// series of a single book, are listed in All only). A stack does not open anything yet (the expanded series view is next). The Downloaded tab shows "Coming soon".
class PiccoLibraryActivity final : public Activity {
 public:
  PiccoLibraryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int ALL_TAB = 0;
  static constexpr int SERIES_TAB = 1;
  static constexpr int UNREAD_TAB = 2;

  bool rebuildIndexIfNeeded();
  int bookCount() const { return static_cast<int>(index.bookCount()); }
  // A tab that lists books as a paged grid, and the number of books it lists.
  bool isListTab() const { return activeTab == ALL_TAB || activeTab == SERIES_TAB || activeTab == UNREAD_TAB; }
  int visibleCount() const;
  // Sort-order row of the book at a position in the active tab's list.
  int rowAt(int position) const;
  void buildUnreadRows();
  // Series tab: read series info for any new or changed book, then group the library into tiles.
  void buildSeries();
  const series::Tile* tileAt(int position) const;
  // Books in a series that are finished (100%), cached per series for the life of this screen.
  int finishedBooksIn(int32_t seriesId);
  int pageCount() const;
  int currentPage() const { return selected / PiccoLibrary::kPageSize; }
  int cellsOnPage() const;
  void moveSelection(int delta);
  void goToPage(int page);
  void selectTab(int tab);
  void openBookAt(int row);
  bool readBook(int row, std::string& title, std::string& path);
  // Thumbnail path for a book at the grid's exact height; generates it when `generate` is set and it is missing.
  static std::string thumbFor(const std::string& bookPath, bool generate, int height);

  library::LibraryIndexFile index;
  ButtonNavigator buttonNavigator;
  library::SortOrder sortOrder = library::SortOrder::RecentDesc;
  int activeTab = ALL_TAB;
  int selected = 0;  // row in sort order, across all pages
  // Rows whose cover could not be generated, so a page visit does not retry them every render.
  // Key: row | (thumb height << 16), because a book can have a plain cover and a stack cover.
  std::vector<uint32_t> noCoverRows;
  // Unread tab: sort-order rows of unread books, built once per visit by buildUnreadRows().
  std::vector<uint16_t> unreadRows;
  bool unreadBuilt = false;
  // Series tab: built once per visit to this screen (the library cannot change while it is open).
  series::Groups groups;
  bool seriesBuilt = false;
  std::vector<int16_t> finishedBySeries;  // -1 not counted yet
  bool lockNextConfirmRelease = false;
};
