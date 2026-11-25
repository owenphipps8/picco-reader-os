#include "PiccoReaderMenuActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "EpubReaderMenuActivity.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoTheme.h"

namespace {
using Action = EpubReaderMenuActivity::MenuAction;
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
  const int total = tocCount();
  selected = total > 0 ? std::min(std::max(currentTocIndex, 0), total - 1) : 0;
  requestUpdate(true);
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
  const int total = tocCount();
  if (total == 0) return;
  buttonUsed = true;
  selected = delta > 0 ? ButtonNavigator::nextIndex(selected, total) : ButtonNavigator::previousIndex(selected, total);
  requestUpdate();
}

void PiccoReaderMenuActivity::goToPage(const int page) {
  const int total = tocCount();
  if (total == 0 || readermenu::pageCount(total) < 2) return;
  const int target = readermenu::clampPage(page, total);
  if (target == currentPage()) return;
  selected = readermenu::selectionAfterPageChange(selected, target, total);
  requestUpdate();
}

void PiccoReaderMenuActivity::openRow(const int row) {
  if (row < 0 || row >= rowCountOnPage()) return;
  const int tocIndex = readermenu::firstOnPage(currentPage()) + row;
  const auto item = epub->getTocItem(tocIndex);
  if (item.spineIndex < 0) return;  // an entry that points nowhere
  haptic_feedback::touchAction();
  finishWithAction(static_cast<int>(Action::JUMP_CHAPTER), tocIndex);
}

void PiccoReaderMenuActivity::loop() {
  buttonNavigator.onNext([this] { moveSelection(+1); });
  buttonNavigator.onPrevious([this] { moveSelection(-1); });

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    cancel();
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
    const auto hit = PiccoReaderMenuView::hitTest(renderer, x, y, rowCountOnPage(), readermenu::pageCount(tocCount()));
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
        // The Bookmarks and Highlights lists live in their own screens until they move into this one.
        if (hit.index == 1 && bookmarkCount > 0) {
          haptic_feedback::touchAction();
          finishWithAction(static_cast<int>(Action::BOOKMARKS));
        } else if (hit.index == 2 && highlightCount > 0) {
          haptic_feedback::touchAction();
          finishWithAction(static_cast<int>(Action::VIEW_CLIPPINGS));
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

void PiccoReaderMenuActivity::buildRows() {
  const int page = currentPage();
  if (page == rowsPage) return;
  rowsPage = page;
  rows.clear();
  const int total = tocCount();
  const int first = readermenu::firstOnPage(page);
  const int count = readermenu::rowsOnPage(page, total);
  rows.reserve(static_cast<size_t>(count));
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

void PiccoReaderMenuActivity::render(RenderLock&&) {
  buildRows();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoDesign::kStatusBarHeight},
                 nullptr, nullptr, false);

  PiccoReaderMenuView::View view;
  view.title = epub ? epub->getTitle() : std::string{};
  char counts[64];
  std::snprintf(counts, sizeof(counts), tr(STR_PICCO_RMENU_COUNTS), bookmarkCount, highlightCount);
  view.subtitle = counts;
  view.activeTab = 0;
  view.bookmarked = pageBookmarked;
  view.rows = &rows;
  view.selected = (buttonUsed || !mappedInput.hasTouch()) ? selected - readermenu::firstOnPage(currentPage()) : -1;
  if (tocCount() == 0) view.message = tr(STR_NO_CHAPTERS);
  char footer[64];
  const int shownChapter = tocCount() > 0 ? std::min(std::max(currentTocIndex, 0), tocCount() - 1) + 1 : 0;
  std::snprintf(footer, sizeof(footer), tr(STR_PICCO_RMENU_FOOTER), shownChapter, tocCount(), currentPage() + 1,
                readermenu::pageCount(tocCount()));
  view.footerText = footer;
  view.page = currentPage();
  view.pageCount = readermenu::pageCount(tocCount());
  view.undoEnabled = undoEnabled;
  PiccoReaderMenuView::draw(renderer, view);

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
