#include "PiccoSeriesActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "PiccoLibraryActivity.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoTheme.h"
#include "util/BookProgress.h"

PiccoSeriesActivity::PiccoSeriesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                         std::string seriesName, std::vector<series::SeriesBook> books)
    : Activity("PiccoSeries", renderer, mappedInput),
      seriesName(std::move(seriesName)),
      books(std::move(books)),
      actions(*this, renderer, mappedInput, [this](const PiccoBookActions::Change change, const std::string& path) { onBookChanged(change, path); }) {
  progress.assign(this->books.size(), -1);
  noCover.assign(this->books.size(), 0);
}

void PiccoSeriesActivity::onEnter() {
  Activity::onEnter();
  // Entered while Confirm was still held (opening the stack with the button): ignore its release or book 1 would open.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  requestUpdate(true);
}

int PiccoSeriesActivity::pageCount() const {
  return std::max(1, (bookCount() + PiccoSeriesView::kPageSize - 1) / PiccoSeriesView::kPageSize);
}

int PiccoSeriesActivity::cellsOnPage() const {
  const int remaining = bookCount() - currentPage() * PiccoSeriesView::kPageSize;
  return std::max(0, std::min(PiccoSeriesView::kPageSize, remaining));
}

void PiccoSeriesActivity::moveSelection(const int delta) {
  if (bookCount() == 0) return;
  selected = delta > 0 ? ButtonNavigator::nextIndex(selected, bookCount())
                       : ButtonNavigator::previousIndex(selected, bookCount());
  requestUpdate();
}

void PiccoSeriesActivity::goToPage(const int page) {
  if (bookCount() == 0 || pageCount() < 2) return;
  const int target = std::max(0, std::min(page, pageCount() - 1));
  if (target == currentPage()) return;
  const int position = selected % PiccoSeriesView::kPageSize;
  selected = std::min(target * PiccoSeriesView::kPageSize + position, bookCount() - 1);
  requestUpdate();
}

void PiccoSeriesActivity::openBookAt(const int position) {
  if (position < 0 || position >= bookCount()) return;
  haptic_feedback::touchAction();
  onSelectBook(books[static_cast<size_t>(position)].path);
}

void PiccoSeriesActivity::loadProgress() {
  progressLoaded = true;
  finished = 0;
  if (books.empty()) return;
  const Rect popup = GUI.drawPopup(renderer, tr(STR_PICCO_CHECKING_BOOKS));
  GUI.fillPopupProgress(renderer, popup, 0);
  for (size_t i = 0; i < books.size(); ++i) {
    progress[i] = static_cast<int16_t>(loadBookProgress(books[i].path));
    if (progress[i] >= 100) ++finished;
    GUI.fillPopupProgress(renderer, popup, static_cast<int>((i + 1) * 100 / books.size()));
  }
}

void PiccoSeriesActivity::openActionsAt(const int position) {
  if (position < 0 || position >= bookCount()) return;
  const series::SeriesBook& book = books[static_cast<size_t>(position)];
  PiccoBookDetails details;
  details.path = book.path;
  details.title = book.title;
  details.author = book.author;
  details.series = seriesName;
  if (book.hasNumber) details.seriesNumberTenths = static_cast<int>(book.number * 10.0f + 0.5f);
  details.fileSize = book.fileSize;
  actions.open(details);
}

void PiccoSeriesActivity::onBookChanged(const PiccoBookActions::Change change, const std::string& path) {
  if (change == PiccoBookActions::Change::ProgressMarked) {
    progressLoaded = false;  // strips and the header count are read again on the next paint
    requestUpdate(true);
    return;
  }
  // Deleted: the Library owns the index, so hand the path back and leave; it rebuilds when it resumes.
  deletedPath = path.empty() ? std::string("/") : path;
  requestUpdate(true);
}

void PiccoSeriesActivity::loop() {
  if (!deletedPath.empty()) {
    ActivityResult result;
    result.data = FilePathResult{deletedPath};
    setResult(std::move(result));
    finish();
    return;
  }
  if (actions.isOpen()) {
    actions.handleInput();
    return;
  }
  buttonNavigator.onNext([this] { moveSelection(+1); });
  buttonNavigator.onPrevious([this] { moveSelection(-1); });

  // Covers the Back button, the back swipe, and a tap on the header's back link.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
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

  int pressX = 0;
  int pressY = 0;
  if (mappedInput.wasScreenLongPress(pressX, pressY)) {
    const int cell = PiccoSeriesView::cellAt(pressX, pressY, cellsOnPage());
    if (cell >= 0) openActionsAt(currentPage() * PiccoSeriesView::kPageSize + cell);
    return;
  }
  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, 1000)) {
    openActionsAt(selected);
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (pageCount() > 1) {
      const auto footer = PiccoSeriesView::footerAt(x, y);
      if (footer != PiccoSeriesView::FooterHit::None) {
        haptic_feedback::touchAction();
        goToPage(currentPage() + (footer == PiccoSeriesView::FooterHit::Next ? 1 : -1));
        return;
      }
    }
    const int cell = PiccoSeriesView::cellAt(x, y, cellsOnPage());
    if (cell >= 0) {
      selected = currentPage() * PiccoSeriesView::kPageSize + cell;
      openBookAt(selected);
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) {
      lockNextConfirmRelease = false;
      return;
    }
    openBookAt(selected);
  }
}

void PiccoSeriesActivity::render(RenderLock&&) {
  if (!progressLoaded) loadProgress();

  const int first = currentPage() * PiccoSeriesView::kPageSize;
  const int count = cellsOnPage();
  std::vector<PiccoSeriesView::Cell> cells;
  cells.reserve(static_cast<size_t>(count));
  std::vector<int> missing;
  for (int i = 0; i < count; ++i) {
    const series::SeriesBook& book = books[static_cast<size_t>(first + i)];
    PiccoSeriesView::Cell cell;
    cell.title = book.title;
    if (book.hasNumber) cell.number = series::formatSeriesNumber(book.number);
    cell.progress = progress[static_cast<size_t>(first + i)];
    cell.thumbPath = PiccoLibraryActivity::thumbFor(book.path, false, PiccoSeriesView::kCoverHeight);
    if (cell.thumbPath.empty() && noCover[static_cast<size_t>(first + i)] == 0) missing.push_back(i);
    cells.push_back(std::move(cell));
  }
  if (!missing.empty()) {
    const Rect popup = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
    GUI.fillPopupProgress(renderer, popup, 0);
    int done = 0;
    for (const int i : missing) {
      const size_t bookIndex = static_cast<size_t>(first + i);
      cells[static_cast<size_t>(i)].thumbPath =
          PiccoLibraryActivity::thumbFor(books[bookIndex].path, true, PiccoSeriesView::kCoverHeight);
      if (cells[static_cast<size_t>(i)].thumbPath.empty()) noCover[bookIndex] = 1;
      ++done;
      GUI.fillPopupProgress(renderer, popup, done * 100 / static_cast<int>(missing.size()));
    }
  }

  renderer.clearScreen();
  // Status strip only (a short band), then the taller series band.
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoDesign::kStatusBarHeight},
                 nullptr, nullptr, false);
  char title[160];
  snprintf(title, sizeof(title), tr(STR_PICCO_SERIES_TITLE), seriesName.c_str(), bookCount());
  char progressText[32];
  snprintf(progressText, sizeof(progressText), tr(STR_PICCO_SERIES_PROGRESS), finished, bookCount());
  PiccoHeader::drawSeriesBand(renderer, PiccoDesign::kStatusBarHeight, title, progressText,
                              bookCount() > 0 ? finished * 100 / bookCount() : 0);

  PiccoSeriesView::View view;
  view.cells = &cells;
  view.selected = selected % PiccoSeriesView::kPageSize;
  view.page = currentPage();
  view.pageCount = pageCount();
  PiccoSeriesView::draw(renderer, view);

  actions.draw();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
