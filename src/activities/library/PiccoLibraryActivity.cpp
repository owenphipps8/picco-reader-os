#include "PiccoLibraryActivity.h"

#include <Arduino.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <Logging.h>
#include <Memory.h>
#include <Xtc.h>

#include <algorithm>
#include <utility>
#include <variant>

#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoSortMenu.h"
#include "components/themes/picco/PiccoTheme.h"
#include "PiccoSearchActivity.h"
#include "PiccoSeriesActivity.h"
#include "activities/ActivityResult.h"
#include "util/ArrivalStore.h"
#include "util/BookProgress.h"
#include "util/SeriesStore.h"

static_assert(static_cast<uint8_t>(library::SortOrder::RecentAsc) == 0 &&
                  static_cast<uint8_t>(library::SortOrder::RecentDesc) == 1 &&
                  static_cast<uint8_t>(library::SortOrder::TitleAsc) == 2 &&
                  static_cast<uint8_t>(library::SortOrder::TitleDesc) == 3 &&
                  static_cast<uint8_t>(library::SortOrder::AuthorAsc) == 4 &&
                  static_cast<uint8_t>(library::SortOrder::AuthorDesc) == 5,
              "the saved sort setting is the numeric value of library::SortOrder");

namespace {
constexpr const char* CACHE_ROOT = "/.crosspoint";
constexpr uint16_t NO_ROW = 0xFFFF;
}  // namespace

PiccoLibraryActivity::PiccoLibraryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Library", renderer, mappedInput),
      actions(*this, renderer, mappedInput,
              [this](const PiccoBookActions::Change change, const std::string&) { onBookChanged(change); }) {}

bool PiccoLibraryActivity::rebuildIndexIfNeeded() {
  // Rebuild when the index is missing, invalid, or was built with the other metadata mode, as the list Library does.
  // Also when the books on the card differ from the last check: copying books from a computer never marks the index
  // stale. The scan reads directory entries only, so it is cheap. It runs before the rebuild, so a change made while
  // the rebuild runs is caught on the next visit.
  const bool readMetadata = SETTINGS.libraryUseMetadata != 0;
  library::CardFingerprint now;
  const bool scanned = library::scanCardFingerprint(now);
  library::CardFingerprint saved;
  const bool cardChanged = scanned && (!library::loadSavedFingerprint(saved) || saved != now);
  const bool rebuildNeeded = cardChanged || library::isLibraryIndexDirty() || !index.open(library::libraryIndexPath()) ||
                             index.header().metadataEnabled != readMetadata;
  if (!rebuildNeeded) {
    ArrivalStore::update(index, scanned ? &now : nullptr);
    return true;
  }
  index.close();
  GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
  library::BuildStats stats;
  if (!library::buildLibraryIndex("/", stats, readMetadata)) {
    LOG_ERR("LIB", "index build failed");
    return false;
  }
  if (scanned && !library::saveFingerprint(now)) LOG_ERR("LIB", "card fingerprint not saved");
  if (!index.open(library::libraryIndexPath())) {
    LOG_ERR("LIB", "cannot open library index");
    return false;
  }
  ArrivalStore::update(index, scanned ? &now : nullptr);
  return true;
}

void PiccoLibraryActivity::onEnter() {
  // One lock across the base lifecycle and the data phase: the render task must not read the index before it is open.
  RenderLock lock(*this);
  Activity::onEnter();
  sortOrder = static_cast<library::SortOrder>(library::sanitizeSortSetting(SETTINGS.piccoLibrarySort));
  rebuildIndexIfNeeded();
  // Entered while Confirm was still held (from the Home menu): ignore its release or row 0 would open.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  requestUpdate(true);
}

void PiccoLibraryActivity::resetDerivedLists() {
  // Rows are positions in the sort order, so everything keyed by row is stale after a re-sort or a rebuild.
  selected = 0;
  unreadBuilt = false;
  unreadRows.clear();
  downloadedBuilt = false;
  downloadedRows.clear();
  seriesBuilt = false;
  groups = series::Groups{};
  finishedBySeries.clear();
  noCoverRows.clear();
}

void PiccoLibraryActivity::openMenu() {
  menuOpen = true;
  menuSelected = static_cast<int>(library::sortKeyOf(static_cast<uint8_t>(sortOrder)));
  haptic_feedback::touchAction();
  requestUpdate();
}

void PiccoLibraryActivity::openSearch() {
  haptic_feedback::touchAction();
  // Back from the search screen lands here unchanged; opening a result leaves the Library for the reader.
  startActivityForResult(makeUniqueNoThrow<PiccoSearchActivity>(renderer, mappedInput), [](const ActivityResult&) {});
}

void PiccoLibraryActivity::closeMenu() {
  menuOpen = false;
  requestUpdate();
}

void PiccoLibraryActivity::applySort(const uint8_t setting) {
  {
    RenderLock lock(*this);
    sortOrder = static_cast<library::SortOrder>(library::sanitizeSortSetting(setting));
    SETTINGS.piccoLibrarySort = static_cast<uint8_t>(sortOrder);
    resetDerivedLists();
  }
  // Saved after the render lock is released: the write goes to the SD card.
  if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "sort setting not saved");
}

bool PiccoLibraryActivity::rebuildIndexNow() {
  RenderLock lock(*this);
  index.close();
  GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
  library::CardFingerprint now;
  const bool scanned = library::scanCardFingerprint(now);
  library::BuildStats stats;
  const bool built = library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0);
  if (built && scanned) library::saveFingerprint(now);
  const bool opened = built && index.open(library::libraryIndexPath());
  if (opened) ArrivalStore::update(index, scanned ? &now : nullptr);
  resetDerivedLists();
  return opened;
}

void PiccoLibraryActivity::refreshLibrary() {
  const bool opened = rebuildIndexNow();
  RenderLock lock(*this);
  GUI.drawPopup(renderer, opened ? tr(STR_LIBRARY_REBUILD_DONE) : tr(STR_LIBRARY_REBUILD_FAILED));
  delay(800);
}

bool PiccoLibraryActivity::buildDetails(const int row, PiccoBookDetails& details) {
  RenderLock lock(*this);
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(row));
  if (ordinal == NO_ROW) return false;
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record)) return false;
  if (!index.readTitle(record, details.title) || details.title.empty()) index.readName(record, details.title);
  if (details.title.empty()) details.title = tr(STR_LIBRARY_UNKNOWN_TITLE);
  index.readAuthor(record, details.author);
  if (!index.readPath(record, details.path) || details.path.empty()) return false;
  details.fileSize = record.fileSize;
  // Series comes from the sidecar when the book has an entry; a library never opened on the Series tab has none yet.
  std::vector<series::Entry> entries;
  uint64_t pathHash = 0;
  if (SeriesStore::load(entries, false) && index.readPathHash(record, pathHash)) {
    const series::Entry* entry = series::find(entries, pathHash, record.fileSize, record.modificationTime);
    if (entry != nullptr && !entry->name.empty()) {
      details.series = entry->name;
      if (entry->hasNumber) details.seriesNumberTenths = static_cast<int>(entry->number * 10.0f + 0.5f);
    }
  }
  return true;
}

void PiccoLibraryActivity::fillBookExtras(const int row, series::SeriesBook& book) {
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(row));
  if (ordinal == NO_ROW) return;
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record)) return;
  index.readAuthor(record, book.author);
  book.fileSize = record.fileSize;
}

void PiccoLibraryActivity::openActionsAt(const int position) {
  if (!isListTab() || position < 0 || position >= visibleCount()) return;
  const series::Tile* tile = tileAt(position);
  if (tile != nullptr && tile->seriesId >= 0) return;  // a stack is not a book
  PiccoBookDetails details;
  if (!buildDetails(rowAt(position), details)) return;
  actions.open(details);
}

void PiccoLibraryActivity::onBookChanged(const PiccoBookActions::Change change) {
  if (change == PiccoBookActions::Change::Deleted) {
    rebuildIndexNow();
  } else {
    // Marked read or unread: bars come from saved progress, and the Unread list depends on it.
    std::fill(finishedBySeries.begin(), finishedBySeries.end(), -1);
    unreadBuilt = false;
    if (activeTab == UNREAD_TAB) selected = 0;
  }
  requestUpdate(true);
}

void PiccoLibraryActivity::activateMenuItem(const int item) {
  haptic_feedback::touchAction();
  switch (item) {
    case PiccoSortMenu::ItemTitle:
    case PiccoSortMenu::ItemAuthor:
    case PiccoSortMenu::ItemRecent:
      menuOpen = false;
      applySort(library::sortSettingAfterTap(static_cast<uint8_t>(sortOrder), static_cast<library::SortKey>(item)));
      requestUpdate(true);
      return;
    case PiccoSortMenu::ItemRefresh:
      menuOpen = false;
      refreshLibrary();
      requestUpdate(true);
      return;
    default:
      closeMenu();
      return;
  }
}

void PiccoLibraryActivity::handleMenuInput() {
  buttonNavigator.onNext([this] {
    menuSelected = (menuSelected + 1) % PiccoSortMenu::ItemCount;
    requestUpdate();
  });
  buttonNavigator.onPrevious([this] {
    menuSelected = (menuSelected + PiccoSortMenu::ItemCount - 1) % PiccoSortMenu::ItemCount;
    requestUpdate();
  });
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    closeMenu();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    const int item = PiccoSortMenu::itemAt(x, y);
    if (item == PiccoSortMenu::kOutsideCard) closeMenu();
    else if (item >= 0) activateMenuItem(item);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) activateMenuItem(menuSelected);
}

void PiccoLibraryActivity::onExit() {
  index.close();
  Activity::onExit();
}

int PiccoLibraryActivity::visibleCount() const {
  if (activeTab == ALL_TAB) return bookCount();
  if (activeTab == UNREAD_TAB) return static_cast<int>(unreadRows.size());
  if (activeTab == DOWNLOADED_TAB) return static_cast<int>(downloadedRows.size());
  if (activeTab == SERIES_TAB) return static_cast<int>(groups.tiles.size());
  return 0;
}

const series::Tile* PiccoLibraryActivity::tileAt(const int position) const {
  if (activeTab != SERIES_TAB || position < 0 || position >= static_cast<int>(groups.tiles.size())) return nullptr;
  return &groups.tiles[static_cast<size_t>(position)];
}

int PiccoLibraryActivity::rowAt(const int position) const {
  if (activeTab == SERIES_TAB) {
    const series::Tile* tile = tileAt(position);
    return tile != nullptr ? tile->row : -1;
  }
  if (activeTab == UNREAD_TAB) {
    return position >= 0 && position < static_cast<int>(unreadRows.size()) ? unreadRows[position] : -1;
  }
  if (activeTab == DOWNLOADED_TAB) {
    return position >= 0 && position < static_cast<int>(downloadedRows.size()) ? downloadedRows[position] : -1;
  }
  return position;
}

void PiccoLibraryActivity::buildUnreadRows() {
  unreadRows.clear();
  unreadBuilt = true;
  const int total = bookCount();
  if (total == 0) return;
  const Rect popup = GUI.drawPopup(renderer, tr(STR_PICCO_CHECKING_BOOKS));
  GUI.fillPopupProgress(renderer, popup, 0);
  unreadRows.reserve(total);
  std::string title;
  std::string path;
  int lastPercent = 0;
  for (int row = 0; row < total; ++row) {
    if (readBook(row, title, path) && !path.empty() && !hasReadingStarted(path)) {
      unreadRows.push_back(static_cast<uint16_t>(row));
    }
    const int percent = (row + 1) * 100 / total;
    if (percent >= lastPercent + 10) {
      GUI.fillPopupProgress(renderer, popup, percent);
      lastPercent = percent;
    }
  }
}

void PiccoLibraryActivity::buildDownloadedRows() {
  downloadedRows.clear();
  downloadedBuilt = true;
  const int total = bookCount();
  if (total == 0) return;
  const Rect popup = GUI.drawPopup(renderer, tr(STR_PICCO_CHECKING_BOOKS));
  GUI.fillPopupProgress(renderer, popup, 0);
  std::vector<std::pair<uint32_t, uint16_t>> arrivals;  // arrival number, row
  int lastPercent = 0;
  for (int row = 0; row < total; ++row) {
    const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(row));
    library::ClixRecord record{};
    uint64_t hash = 0;
    if (ordinal != NO_ROW && index.readRecord(ordinal, record) && index.readPathHash(record, hash)) {
      const uint32_t seq = ArrivalStore::seqOf(hash);
      if (seq != 0) arrivals.emplace_back(seq, static_cast<uint16_t>(row));
    }
    const int percent = (row + 1) * 100 / total;
    if (percent >= lastPercent + 10) {
      GUI.fillPopupProgress(renderer, popup, percent);
      lastPercent = percent;
    }
  }
  std::sort(arrivals.begin(), arrivals.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  downloadedRows.reserve(arrivals.size());
  for (const auto& arrival : arrivals) downloadedRows.push_back(arrival.second);
}

void PiccoLibraryActivity::buildSeries() {
  groups = series::Groups{};
  seriesBuilt = true;
  finishedBySeries.clear();
  const int total = bookCount();
  if (total == 0) return;
  const Rect popup = GUI.drawPopup(renderer, tr(STR_PICCO_READING_SERIES));
  GUI.fillPopupProgress(renderer, popup, 0);
  std::vector<series::Entry> entries;
  const bool saved = SeriesStore::refresh(index, entries, [this, &popup](const int percent) {
    GUI.fillPopupProgress(renderer, popup, percent);
  });
  if (!saved) LOG_ERR("LIB", "series.bin not saved; grouping from memory");
  std::vector<series::Book> books;
  SeriesStore::collectBooks(index, sortOrder, books);
  groups = series::buildGroups(entries, books);
  series::keepStacksOnly(groups);  // the Series tab lists only series of two or more books
  finishedBySeries.assign(groups.names.size(), -1);
}

void PiccoLibraryActivity::openStack(const series::Tile& tile) {
  std::vector<series::SeriesBook> members;
  {
    // The index is read under the lock: the render task must not touch it meanwhile.
    RenderLock lock(*this);
    size_t first = 0;
    size_t last = 0;
    groups.memberRange(tile.seriesId, first, last);
    members.reserve(last - first);
    for (size_t i = first; i < last; ++i) {
      series::SeriesBook book;
      if (!readBook(groups.members[i].row, book.title, book.path) || book.path.empty()) continue;
      book.hasNumber = groups.members[i].hasNumber;
      book.number = groups.members[i].number;
      fillBookExtras(groups.members[i].row, book);
      members.push_back(std::move(book));
    }
  }
  if (members.empty()) return;
  series::sortSeriesBooks(members);
  haptic_feedback::touchAction();
  const std::string name = groups.names[static_cast<size_t>(tile.seriesId)];
  // Back from the series screen lands here with the stack still selected. A finished book changes the stack's bar, so
  // the cached counts are dropped and the result handler triggers a repaint.
  startActivityForResult(makeUniqueNoThrow<PiccoSeriesActivity>(renderer, mappedInput, name, std::move(members)),
                         [this](const ActivityResult& result) {
                           std::fill(finishedBySeries.begin(), finishedBySeries.end(), -1);
                           // A book was deleted on the series screen (it hands its path back): rebuild from the card.
                           if (std::holds_alternative<FilePathResult>(result.data)) rebuildIndexNow();
                         });
}

int PiccoLibraryActivity::finishedBooksIn(const int32_t seriesId) {
  if (seriesId < 0 || static_cast<size_t>(seriesId) >= finishedBySeries.size()) return 0;
  int16_t& cached = finishedBySeries[static_cast<size_t>(seriesId)];
  if (cached >= 0) return cached;
  size_t first = 0;
  size_t last = 0;
  groups.memberRange(seriesId, first, last);
  int finished = 0;
  std::string title;
  std::string path;
  for (size_t i = first; i < last; ++i) {
    if (readBook(groups.members[i].row, title, path) && !path.empty() && loadBookProgress(path) >= 100) ++finished;
  }
  cached = static_cast<int16_t>(finished);
  return finished;
}

int PiccoLibraryActivity::pageCount() const {
  const int count = visibleCount();
  return std::max(1, (count + PiccoLibrary::kPageSize - 1) / PiccoLibrary::kPageSize);
}

int PiccoLibraryActivity::cellsOnPage() const {
  if (!isListTab()) return 0;
  const int remaining = visibleCount() - currentPage() * PiccoLibrary::kPageSize;
  return std::max(0, std::min(PiccoLibrary::kPageSize, remaining));
}

void PiccoLibraryActivity::moveSelection(const int delta) {
  if (!isListTab() || visibleCount() == 0) return;
  selected = delta > 0 ? ButtonNavigator::nextIndex(selected, visibleCount())
                       : ButtonNavigator::previousIndex(selected, visibleCount());
  requestUpdate();
}

void PiccoLibraryActivity::goToPage(const int page) {
  if (!isListTab() || visibleCount() == 0) return;
  const int target = std::max(0, std::min(page, pageCount() - 1));
  if (target == currentPage()) return;
  // Keep the same cell position on the new page where it exists, otherwise the last book.
  const int position = selected % PiccoLibrary::kPageSize;
  selected = std::min(target * PiccoLibrary::kPageSize + position, visibleCount() - 1);
  requestUpdate();
}

void PiccoLibraryActivity::selectTab(const int tab) {
  if (tab < 0 || tab >= PiccoLibrary::kTabCount || tab == activeTab) return;
  activeTab = tab;
  selected = 0;
  unreadBuilt = false;
  downloadedBuilt = false;
  requestUpdate();
}

bool PiccoLibraryActivity::readBook(const int row, std::string& title, std::string& path) {
  title.clear();
  path.clear();
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(row));
  if (ordinal == NO_ROW) return false;
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record)) return false;
  if (!index.readTitle(record, title) || title.empty()) index.readName(record, title);
  if (title.empty()) title = tr(STR_LIBRARY_UNKNOWN_TITLE);
  return index.readPath(record, path) && !path.empty();
}

void PiccoLibraryActivity::openBookAt(const int row) {
  const series::Tile* tile = tileAt(row);
  if (tile != nullptr && tile->seriesId >= 0) {
    openStack(*tile);
    return;
  }
  std::string title;
  std::string path;
  {
    RenderLock lock(*this);
    if (!readBook(rowAt(row), title, path)) return;
  }
  haptic_feedback::touchAction();
  index.close();
  onSelectBook(path);
}

std::string PiccoLibraryActivity::thumbFor(const std::string& bookPath, const bool generate, const int height) {
  if (FsHelpers::hasReflowableBookExtension(bookPath)) {
    // EPUB parsers exceed the stack budget; keep them on the heap.
    auto epub = makeUniqueNoThrow<Epub>(bookPath, CACHE_ROOT);
    if (!epub) {
      LOG_ERR("LIB", "OOM: cover EPUB");
      return {};
    }
    std::string thumb = epub->getThumbBmpPath(height);
    if (Storage.exists(thumb.c_str())) return thumb;
    return generate && epub->generateThumbBmpFromSource(height) ? thumb : std::string{};
  }
  if (FsHelpers::hasXtcExtension(bookPath)) {
    auto xtc = makeUniqueNoThrow<Xtc>(bookPath, CACHE_ROOT);
    if (!xtc) {
      LOG_ERR("LIB", "OOM: cover XTC");
      return {};
    }
    std::string thumb = xtc->getThumbBmpPath(height);
    if (Storage.exists(thumb.c_str())) return thumb;
    return generate && xtc->load() && xtc->generateThumbBmp(height) ? thumb : std::string{};
  }
  return {};
}

void PiccoLibraryActivity::loop() {
  if (menuOpen) {
    handleMenuInput();
    return;
  }
  if (actions.isOpen()) {
    actions.handleInput();
    return;
  }
  // Long-press a cover, or hold Confirm on the selected one: the book actions card.
  int pressX = 0;
  int pressY = 0;
  if (mappedInput.wasScreenLongPress(pressX, pressY)) {
    const int cell = PiccoLibrary::cellAt(pressX, pressY, cellsOnPage());
    if (cell >= 0) openActionsAt(currentPage() * PiccoLibrary::kPageSize + cell);
    return;
  }
  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, 1000)) {
    openActionsAt(selected);
    return;
  }
  buttonNavigator.onNext([this] { moveSelection(+1); });
  buttonNavigator.onPrevious([this] { moveSelection(-1); });

  // Covers the Back button, the back swipe, and a tap on the header's back link (recorded by the Picco header).
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
    return;
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    goToPage(currentPage() + 1);
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right) {
    goToPage(currentPage() - 1);
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (PiccoLibrary::optionsAt(x, y)) {
      openMenu();
      return;
    }
    if (PiccoLibrary::searchAt(x, y)) {
      openSearch();
      return;
    }
    const int tab = PiccoLibrary::tabAt(renderer, x, y);
    if (tab >= 0) {
      haptic_feedback::touchAction();
      selectTab(tab);
      return;
    }
    const auto footer = PiccoLibrary::footerAt(x, y);
    if (footer != PiccoLibrary::FooterHit::None) {
      haptic_feedback::touchAction();
      goToPage(currentPage() + (footer == PiccoLibrary::FooterHit::Next ? 1 : -1));
      return;
    }
    const int cell = PiccoLibrary::cellAt(x, y, cellsOnPage());
    if (cell >= 0) {
      selected = currentPage() * PiccoLibrary::kPageSize + cell;
      openBookAt(selected);
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) {
      lockNextConfirmRelease = false;
      return;
    }
    if (isListTab() && visibleCount() > 0) openBookAt(selected);
  }
}

void PiccoLibraryActivity::render(RenderLock&&) {
  // Cells for the visible page: text and progress first, then any missing cover thumbnails (with a popup), so the
  // page paints once instead of once per cover.
  std::vector<PiccoLibrary::Cell> cells;
  std::vector<std::string> paths;
  std::vector<int> rows;
  std::vector<int> heights;  // thumb height per cell: stack covers are smaller than plain ones
  const char* message = nullptr;
  if (activeTab == UNREAD_TAB && index.isOpen() && !unreadBuilt) buildUnreadRows();
  if (activeTab == DOWNLOADED_TAB && index.isOpen() && !downloadedBuilt) buildDownloadedRows();
  if (activeTab == SERIES_TAB && index.isOpen() && !seriesBuilt) buildSeries();
  if (!isListTab()) {
    message = tr(STR_PICCO_TAB_SOON);
  } else if (!index.isOpen() || bookCount() == 0) {
    message = tr(STR_LIBRARY_EMPTY);
  } else if (visibleCount() == 0) {
    message = activeTab == SERIES_TAB       ? tr(STR_PICCO_NO_SERIES)
              : activeTab == DOWNLOADED_TAB ? tr(STR_PICCO_NO_DOWNLOADED)
                                            : tr(STR_PICCO_NO_UNREAD);
  } else {
    const int first = currentPage() * PiccoLibrary::kPageSize;
    const int count = cellsOnPage();
    cells.reserve(count);
    for (int i = 0; i < count; ++i) {
      PiccoLibrary::Cell cell;
      std::string path;
      const series::Tile* tile = tileAt(first + i);
      const bool stack = tile != nullptr && tile->seriesId >= 0;
      if (!readBook(rowAt(first + i), cell.title, path)) cell.title = tr(STR_LIBRARY_UNKNOWN_TITLE);
      int height = PiccoLibrary::kCoverHeight;
      if (stack) {
        // The stack shows its first book's cover, named and counted as the series, with the share of books finished.
        cell.title = groups.names[static_cast<size_t>(tile->seriesId)];
        cell.stackCount = tile->count;
        cell.progress = finishedBooksIn(tile->seriesId) * 100 / std::max<int>(1, tile->count);
        height = PiccoLibrary::kStackHeight;
      } else {
        cell.progress = path.empty() ? -1 : loadBookProgress(path);
      }
      cell.thumbPath = path.empty() ? std::string{} : thumbFor(path, false, height);
      cells.push_back(std::move(cell));
      paths.push_back(std::move(path));
      rows.push_back(rowAt(first + i));
      heights.push_back(height);
    }

    std::vector<int> missing;
    for (int i = 0; i < count; ++i) {
      const uint32_t key = static_cast<uint32_t>(rows[i]) | (static_cast<uint32_t>(heights[i]) << 16);
      const bool failedBefore = std::find(noCoverRows.begin(), noCoverRows.end(), key) != noCoverRows.end();
      if (cells[i].thumbPath.empty() && !paths[i].empty() && !failedBefore) missing.push_back(i);
    }
    if (!missing.empty()) {
      const Rect popup = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
      GUI.fillPopupProgress(renderer, popup, 0);
      int done = 0;
      for (const int i : missing) {
        cells[i].thumbPath = thumbFor(paths[i], true, heights[i]);
        if (cells[i].thumbPath.empty()) {
          noCoverRows.push_back(static_cast<uint32_t>(rows[i]) | (static_cast<uint32_t>(heights[i]) << 16));
        }
        ++done;
        GUI.fillPopupProgress(renderer, popup, done * 100 / static_cast<int>(missing.size()));
      }
    }
  }

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoMetrics::values.headerHeight},
                 tr(STR_LIBRARY), nullptr, true);

  PiccoLibrary::View view;
  view.activeTab = activeTab;
  view.cells = &cells;
  view.selected = message == nullptr ? selected % PiccoLibrary::kPageSize : -1;
  view.page = isListTab() ? currentPage() : 0;
  view.pageCount = isListTab() ? pageCount() : 1;
  view.message = message;
  PiccoLibrary::draw(renderer, view);
  if (menuOpen) {
    PiccoSortMenu::View menu;
    menu.sortSetting = static_cast<uint8_t>(sortOrder);
    menu.selected = menuSelected;
    PiccoSortMenu::draw(renderer, menu);
  }
  actions.draw();

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
