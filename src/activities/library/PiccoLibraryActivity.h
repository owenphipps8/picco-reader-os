#pragma once

#include <LibraryIndexFile.h>
#include <LibrarySortChoice.h>
#include <SeriesCore.h>

#include <cstdint>
#include <string>
#include <vector>

#include "PiccoBookActions.h"
#include "activities/Activity.h"
#include "components/themes/picco/PiccoLibrary.h"
#include "util/ButtonNavigator.h"

// Picco Library: a 3x3 cover grid over the CLX1 library index (design/screenshots/03_library.png). Chosen by
// ActivityManager::goToLibrary() when the Picco theme is active; the other themes keep LibraryListActivity.
//
// Phase A1: the All tab, covers, progress bars, paging and opening a book.
// Phase A2: the Unread tab (books never opened, or opened and still at their first page).
// Phase B2: the Series tab, which shows only series of two or more books, one stack each (books with no series, and
// series of a single book, are listed in All only). Phase B3: opening a stack pushes PiccoSeriesActivity, the expanded series screen.
// Phase C: the Downloaded tab lists books that arrived after the first Library visit (downloaded, sent from a computer or
// copied over USB), newest first, from the arrival log (util/ArrivalStore).
class PiccoLibraryActivity final : public Activity {
 public:
  PiccoLibraryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // Thumbnail path for a book at an exact height (thumbs must be drawn at the height they were generated at, or the
  // dither aliases); generates it when `generate` is set and it is missing. Shared with the series screen.
  static std::string thumbFor(const std::string& bookPath, bool generate, int height);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int ALL_TAB = 0;
  static constexpr int SERIES_TAB = 1;
  static constexpr int UNREAD_TAB = 2;
  static constexpr int DOWNLOADED_TAB = 3;

  // Rebuilds the index when it is missing, stale, built for the other metadata mode, or when the books on the card
  // differ from the last check (files copied from a computer).
  bool rebuildIndexIfNeeded();
  // Menu (header options icon): sort order, Refresh Library, Cancel.
  void openMenu();
  // Book actions card (long-press or Confirm hold on a book); stacks have none.
  void openActionsAt(int position);
  void onBookChanged(PiccoBookActions::Change change);
  // Fills author and file size of a series member from the index row.
  void fillBookExtras(int row, series::SeriesBook& book);
  // Fills the card details for an index row: author, size and series.
  bool buildDetails(int row, PiccoBookDetails& details);
  // Rebuilds the index from the card and resets every list derived from it.
  bool rebuildIndexNow();
  void openSearch();
  void closeMenu();
  void handleMenuInput();
  void activateMenuItem(int item);
  void applySort(uint8_t setting);
  void refreshLibrary();
  // Drops everything built from the index (unread rows, series groups, cover failures) after the list changed.
  void resetDerivedLists();
  int bookCount() const { return static_cast<int>(index.bookCount()); }
  // A tab that lists books as a paged grid, and the number of books it lists.
  bool isListTab() const { return activeTab == ALL_TAB || activeTab == SERIES_TAB || activeTab == UNREAD_TAB ||
                                activeTab == DOWNLOADED_TAB; }
  int visibleCount() const;
  // Sort-order row of the book at a position in the active tab's list.
  int rowAt(int position) const;
  void buildUnreadRows();
  // Downloaded tab: books that arrived after the first Library visit, newest first (util/ArrivalStore).
  void buildDownloadedRows();
  // Series tab: read series info for any new or changed book, then group the library into tiles.
  void buildSeries();
  // Open the expanded series screen for the stack at a list position.
  void openStack(const series::Tile& tile);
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

  library::LibraryIndexFile index;
  ButtonNavigator buttonNavigator;
  library::SortOrder sortOrder = library::SortOrder::TitleAsc;  // loaded from SETTINGS.piccoLibrarySort on entry
  bool menuOpen = false;
  int menuSelected = 0;
  int activeTab = ALL_TAB;
  int selected = 0;  // row in sort order, across all pages
  // Rows whose cover could not be generated, so a page visit does not retry them every render.
  // Key: row | (thumb height << 16), because a book can have a plain cover and a stack cover.
  std::vector<uint32_t> noCoverRows;
  // Unread tab: sort-order rows of unread books, built once per visit by buildUnreadRows().
  std::vector<uint16_t> unreadRows;
  bool unreadBuilt = false;
  // Downloaded tab: sort-order rows of arrivals, newest first, built once per visit by buildDownloadedRows().
  std::vector<uint16_t> downloadedRows;
  bool downloadedBuilt = false;
  // Series tab: built once per visit to this screen (the library cannot change while it is open).
  series::Groups groups;
  bool seriesBuilt = false;
  std::vector<int16_t> finishedBySeries;  // -1 not counted yet
  bool lockNextConfirmRelease = false;
  PiccoBookActions actions;
};
