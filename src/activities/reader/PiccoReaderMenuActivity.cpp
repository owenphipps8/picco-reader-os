#include "PiccoReaderMenuActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "EpubReaderMenuActivity.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/RenderLock.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "clippings/ClippingPreview.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoTheme.h"
#include "util/BookmarkFile.h"

namespace {
using Action = EpubReaderMenuActivity::MenuAction;
constexpr int kActionsHoldMs = 700;  // button hold that opens the long-press actions, as in the old list screens
}  // namespace

PiccoReaderMenuActivity::PiccoReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                 const std::shared_ptr<Epub>& epub, const int currentTocIndex,
                                                 const int bookmarkCount, const int highlightCount,
                                                 const bool pageBookmarked, const bool undoEnabled)
    : Activity("PiccoReaderMenu", renderer, mappedInput),
      epub(epub),
      currentTocIndex(currentTocIndex),
      bookmarkCount(bookmarkCount),
      highlightCount(highlightCount),
      pageBookmarked(pageBookmarked),
      undoEnabled(undoEnabled) {}

void PiccoReaderMenuActivity::onEnter() {
  Activity::onEnter();
  // Opened while Confirm was still held: ignore its release or the first row would open.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  BookmarkFile::load(epub ? epub->getPath() : std::string{}, bookmarks);
  const int total = tocCount();
  selected = total > 0 ? std::min(std::max(currentTocIndex, 0), total - 1) : 0;
  savedSelection[0] = selected;
  requestUpdate(true);
}

int PiccoReaderMenuActivity::highlightTotal() const { return static_cast<int>(CLIPPINGS.clippingCount()); }

int PiccoReaderMenuActivity::listCount() const {
  switch (tab) {
    case 1:
      return static_cast<int>(bookmarks.size());
    case 2:
      return highlightTotal();
    default:
      return tocCount();
  }
}

void PiccoReaderMenuActivity::setTab(const int newTab) {
  const int target = readermenu::clampTab(newTab);
  if (target == tab) return;
  savedSelection[tab] = selected;
  tab = target;
  const int count = listCount();
  selected = count > 0 ? std::min(savedSelection[tab], count - 1) : 0;
  rowsPage = -1;
  buttonUsed = false;
  requestUpdate();
}

void PiccoReaderMenuActivity::finishWithAction(const int action, const int arg) {
  setResult(MenuResult{action, SETTINGS.orientation, 0, arg});
  finish();
}

void PiccoReaderMenuActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  result.data = MenuResult{-1, SETTINGS.orientation, 0, -1};
  setResult(std::move(result));
  finish();
}

bool PiccoReaderMenuActivity::handleHomeGesture() {
  cancel();
  return true;
}

void PiccoReaderMenuActivity::moveSelection(const int delta) {
  const int total = listCount();
  if (total == 0) return;
  buttonUsed = true;
  selected = delta > 0 ? ButtonNavigator::nextIndex(selected, total) : ButtonNavigator::previousIndex(selected, total);
  requestUpdate();
}

void PiccoReaderMenuActivity::goToPage(const int page) {
  const int total = listCount();
  if (total == 0 || readermenu::pageCount(total) < 2) return;
  const int target = readermenu::clampPage(page, total);
  if (target == currentPage()) return;
  selected = readermenu::selectionAfterPageChange(selected, target, total);
  requestUpdate();
}

void PiccoReaderMenuActivity::openRow(const int row) {
  if (row < 0 || row >= rowCountOnPage()) return;
  const int index = readermenu::firstOnPage(currentPage()) + row;
  if (tab == 1) {
    haptic_feedback::touchAction();
    finishWithAction(static_cast<int>(Action::JUMP_BOOKMARK), index);
    return;
  }
  if (tab == 2) {
    haptic_feedback::touchAction();
    finishWithAction(static_cast<int>(Action::JUMP_HIGHLIGHT), index);
    return;
  }
  const int tocIndex = index;
  const auto item = epub->getTocItem(tocIndex);
  if (item.spineIndex < 0) return;  // an entry that points nowhere
  haptic_feedback::touchAction();
  finishWithAction(static_cast<int>(Action::JUMP_CHAPTER), tocIndex);
}

void PiccoReaderMenuActivity::showActions(const int listIndex) {
  if (tab == 0 || listIndex < 0 || listIndex >= listCount() || popup.isActive()) return;
  selected = listIndex;
  if (tab == 1) {
    const StrId options[] = {StrId::STR_OPEN, StrId::STR_RENAME, StrId::STR_DELETE};
    popup.show(StrId::STR_BOOKMARKS, options, readermenu::actionCount(1), 0, [this, listIndex](const int choice) {
      if (choice == 0) {
        finishWithAction(static_cast<int>(Action::JUMP_BOOKMARK), listIndex);
      } else if (choice == 1) {
        startRename(listIndex);
      } else if (choice == 2) {
        showDeleteConfirmation(listIndex);
      }
    });
  } else {
    const StrId options[] = {StrId::STR_GO_TO_PASSAGE, StrId::STR_DELETE};
    popup.show(StrId::STR_CLIPPINGS, options, readermenu::actionCount(2), 0, [this, listIndex](const int choice) {
      if (choice == 0) {
        finishWithAction(static_cast<int>(Action::JUMP_HIGHLIGHT), listIndex);
      } else if (choice == 1) {
        showDeleteConfirmation(listIndex);
      }
    });
  }
  requestUpdate();
}

void PiccoReaderMenuActivity::showDeleteConfirmation(const int listIndex) {
  if (listIndex < 0 || listIndex >= listCount()) return;
  const char* options[] = {tr(STR_CANCEL), tr(STR_DELETE)};
  const char* title = tab == 1 ? tr(STR_CONFIRM_DELETE_BOOKMARK) : tr(STR_DELETE_CLIPPING_CONFIRM);
  popup.show(title, options, 2, 0, [this, listIndex](const int choice) {
    if (choice == 1) removeEntry(listIndex);
    requestUpdate();
  });
  requestUpdate();
}

void PiccoReaderMenuActivity::removeEntry(const int listIndex) {
  if (listIndex < 0 || listIndex >= listCount()) return;
  if (tab == 1) {
    bookmarks.erase(bookmarks.begin() + listIndex);
    BookmarkFile::save(epub->getPath(), bookmarks);
  } else if (tab == 2) {
    if (!CLIPPINGS.removeClippingAt(static_cast<size_t>(listIndex))) return;
  } else {
    return;
  }
  selected = readermenu::selectionAfterRemoval(listIndex, listCount());
  rowsPage = -1;
}

void PiccoReaderMenuActivity::startRename(const int listIndex) {
  if (tab != 1 || listIndex < 0 || listIndex >= static_cast<int>(bookmarks.size())) return;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_RENAME),
                                                           bookmarks[listIndex].name, BookmarkEntry::MAX_NAME_LENGTH,
                                                           InputType::Text);
  if (!keyboard) return;
  startActivityForResult(std::move(keyboard), [this, listIndex](const ActivityResult& result) {
    if (result.isCancelled || listIndex >= static_cast<int>(bookmarks.size())) {
      requestUpdate();
      return;
    }
    // The name is synced, so the bookmark must be uploaded again; a failed save restores both fields.
    BookmarkEntry& entry = bookmarks[listIndex];
    std::string previousName = std::move(entry.name);
    const bool previousSynced = entry.synced;
    entry.name = std::get<KeyboardResult>(result.data).text;
    entry.synced = false;
    if (!BookmarkFile::save(epub->getPath(), bookmarks)) {
      entry.name = std::move(previousName);
      entry.synced = previousSynced;
    }
    rowsPage = -1;
    requestUpdate();
  });
}

void PiccoReaderMenuActivity::loop() {
  // A popup (actions or delete confirmation) owns input while it is up.
  if (popup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  buttonNavigator.onNext([this] { moveSelection(+1); });
  buttonNavigator.onPrevious([this] { moveSelection(-1); });

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    cancel();
    return;
  }

  if (tab != 0 && listCount() > 0 && mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, kActionsHoldMs)) {
    lockNextConfirmRelease = true;  // the release that ends the hold must not also open the row
    showActions(selected);
    return;
  }

  int pressX = 0;
  int pressY = 0;
  if (tab != 0 && mappedInput.wasScreenLongPress(pressX, pressY)) {
    const auto pressed = PiccoReaderMenuView::hitTest(renderer, pressX, pressY, rowCountOnPage(),
                                                      readermenu::pageCount(listCount()));
    if (pressed.hit == PiccoReaderMenuView::Hit::Row) {
      haptic_feedback::touchAction();
      showActions(readermenu::firstOnPage(currentPage()) + pressed.index);
      return;
    }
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
    const auto hit =
        PiccoReaderMenuView::hitTest(renderer, x, y, rowCountOnPage(), readermenu::pageCount(listCount()));
    using Hit = PiccoReaderMenuView::Hit;
    switch (hit.hit) {
      case Hit::Aa:
        haptic_feedback::touchAction();
        finishWithAction(static_cast<int>(Action::TEXT_SETTINGS));
        return;
      case Hit::More:
        haptic_feedback::touchAction();
        finishWithAction(static_cast<int>(Action::OPEN_LEGACY_MENU));
        return;
      case Hit::Bookmark:
        haptic_feedback::touchAction();
        finishWithAction(static_cast<int>(Action::TOGGLE_BOOKMARK));
        return;
      case Hit::Tab:
        if (hit.index != tab) {
          haptic_feedback::touchAction();
          setTab(hit.index);
        }
        return;
      case Hit::Row:
        selected = readermenu::firstOnPage(currentPage()) + hit.index;
        openRow(hit.index);
        return;
      case Hit::Prev:
        haptic_feedback::touchAction();
        goToPage(currentPage() - 1);
        return;
      case Hit::Next:
        haptic_feedback::touchAction();
        goToPage(currentPage() + 1);
        return;
      case Hit::Back:
        cancel();
        return;
      case Hit::Home:
        haptic_feedback::touchAction();
        finishWithAction(static_cast<int>(Action::GO_HOME));
        return;
      case Hit::Undo:
        if (undoEnabled) {
          haptic_feedback::touchAction();
          finishWithAction(static_cast<int>(Action::UNDO_JUMP));
        }
        return;
      case Hit::None:
        return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) {
      lockNextConfirmRelease = false;
      return;
    }
    openRow(selected - readermenu::firstOnPage(currentPage()));
  }
}

void PiccoReaderMenuActivity::buildChapterRows(const int first, const int count) {
  for (int i = 0; i < count; ++i) {
    const auto item = epub->getTocItem(first + i);
    PiccoReaderMenuView::Row row;
    row.label = item.title;
    row.indent = item.level > 0 ? item.level - 1 : 0;
    row.current = first + i == currentTocIndex;
    if (item.spineIndex >= 0) {
      char percent[8];
      std::snprintf(percent, sizeof(percent), "%d%%",
                    readermenu::percentOfFraction(epub->calculateProgress(item.spineIndex, 0.0f)));
      row.right = percent;
    }
    rows.push_back(std::move(row));
  }
}

// A bookmark shows its name, or the title of the chapter it sits in, with the book percent at the right.
void PiccoReaderMenuActivity::buildBookmarkRows(const int first, const int count) {
  for (int i = 0; i < count; ++i) {
    const BookmarkEntry& bookmark = bookmarks[first + i];
    PiccoReaderMenuView::Row row;
    if (!bookmark.name.empty()) {
      row.label = bookmark.name;
    } else {
      const int toc = epub->getTocIndexForSpineIndex(bookmark.computedSpineIndex);
      row.label = toc >= 0 ? epub->getTocItem(toc).title : std::string(tr(STR_UNNAMED));
    }
    char percent[8];
    std::snprintf(percent, sizeof(percent), "%d%%", readermenu::percentOfFraction(bookmark.percentage));
    row.right = percent;
    rows.push_back(std::move(row));
  }
}

// A highlight shows its quoted text, with the book percent of its first page at the right.
void PiccoReaderMenuActivity::buildHighlightRows(const int first, const int count) {
  char preview[clippingPreview::BUFFER_BYTES];
  for (int i = 0; i < count; ++i) {
    const size_t index = static_cast<size_t>(first + i);
    PiccoReaderMenuView::Row row;
    size_t length = 0;
    if (CLIPPINGS.readClippingPreview(index, preview, sizeof(preview), length)) {
      row.label = std::string("\"") + preview + "\"";
    }
    if (const Clipping* clipping = CLIPPINGS.clippingAt(index)) {
      const float within = clipping->pageCount > 0 ? static_cast<float>(clipping->startPage) / clipping->pageCount : 0.0f;
      char percent[8];
      std::snprintf(percent, sizeof(percent), "%d%%",
                    readermenu::percentOfFraction(epub->calculateProgress(clipping->spineIndex, within)));
      row.right = percent;
    }
    rows.push_back(std::move(row));
  }
}

void PiccoReaderMenuActivity::buildRows() {
  const int page = currentPage();
  if (page == rowsPage && tab == rowsTab) return;
  rowsPage = page;
  rowsTab = tab;
  rows.clear();
  const int total = listCount();
  const int first = readermenu::firstOnPage(page);
  const int count = readermenu::rowsOnPage(page, total);
  rows.reserve(static_cast<size_t>(count));
  if (tab == 1) {
    buildBookmarkRows(first, count);
  } else if (tab == 2) {
    buildHighlightRows(first, count);
  } else {
    buildChapterRows(first, count);
  }
}

void PiccoReaderMenuActivity::render(RenderLock&&) {
  if (popup.processRender(renderer, mappedInput)) return;  // the popup draws over the menu
  buildRows();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoDesign::kStatusBarHeight},
                 nullptr, nullptr, false);

  PiccoReaderMenuView::View view;
  view.title = epub ? epub->getTitle() : std::string{};
  char counts[64];
  std::snprintf(counts, sizeof(counts), tr(STR_PICCO_RMENU_COUNTS), static_cast<int>(bookmarks.size()),
                highlightTotal());
  view.subtitle = counts;
  view.activeTab = tab;
  view.bookmarked = pageBookmarked;
  view.rows = &rows;
  view.selected = (buttonUsed || !mappedInput.hasTouch()) ? selected - readermenu::firstOnPage(currentPage()) : -1;
  const int total = listCount();
  if (total == 0) view.message = tab == 1 ? tr(STR_NO_BOOKMARKS) : tab == 2 ? tr(STR_NO_CLIPPINGS) : tr(STR_NO_CHAPTERS);
  char footer[64];
  if (tab == 0) {
    const int shownChapter = total > 0 ? std::min(std::max(currentTocIndex, 0), total - 1) + 1 : 0;
    std::snprintf(footer, sizeof(footer), tr(STR_PICCO_RMENU_FOOTER), shownChapter, total, currentPage() + 1,
                  readermenu::pageCount(total));
  } else {
    std::snprintf(footer, sizeof(footer), tab == 1 ? tr(STR_PICCO_RMENU_FOOTER_BOOKMARKS) : tr(STR_PICCO_RMENU_FOOTER_HIGHLIGHTS),
                  total, currentPage() + 1, readermenu::pageCount(total));
  }
  view.footerText = footer;
  view.page = currentPage();
  view.pageCount = readermenu::pageCount(total);
  view.undoEnabled = undoEnabled;
  PiccoReaderMenuView::draw(renderer, view);

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
