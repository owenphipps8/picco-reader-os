#include "PiccoSearchActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryText.h>
#include <Logging.h>
#include <SearchCore.h>

#include <algorithm>
#include <cstdio>

#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoTheme.h"
#include "util/BookProgress.h"

namespace {
constexpr uint16_t NO_ROW = 0xFFFF;
}  // namespace

PiccoSearchActivity::PiccoSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Search", renderer, mappedInput) {}

void PiccoSearchActivity::onEnter() {
  RenderLock lock(*this);
  Activity::onEnter();
  if (!index.open(library::libraryIndexPath())) LOG_ERR("SEARCH", "cannot open library index");
  layout = pkb::buildLayout(keyboardState.numeric);
  // Entered while Confirm was still held: ignore its release.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  requestUpdate(true);
}

void PiccoSearchActivity::onExit() {
  index.close();
  Activity::onExit();
}

bool PiccoSearchActivity::readEntry(const uint16_t ordinal, std::string& title, std::string& author) {
  title.clear();
  author.clear();
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record)) return false;
  if (!index.readTitle(record, title) || title.empty()) index.readName(record, title);
  index.readAuthor(record, author);
  return true;
}

void PiccoSearchActivity::runSearch() {
  const std::vector<std::string> tokens = search::splitTokens(library::fold(query));
  std::vector<uint16_t> found;
  std::vector<PiccoSearchView::Result> rows;
  std::vector<std::string> paths;
  bool valid = false;

  if (!tokens.empty() && index.isOpen()) {
    const auto consider = [&](const uint16_t ordinal) {
      std::string title;
      std::string author;
      if (!readEntry(ordinal, title, author)) return;
      if (search::matches(tokens, search::haystack(library::fold(title), library::fold(author)))) {
        found.push_back(ordinal);
      }
    };
    if (matchesValid && search::narrows(lastTokens, tokens)) {
      for (const uint16_t ordinal : matches) consider(ordinal);
    } else {
      const int total = static_cast<int>(index.bookCount());
      for (int row = 0; row < total; ++row) {
        const uint16_t ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, static_cast<uint16_t>(row));
        if (ordinal != NO_ROW) consider(ordinal);
      }
    }
    valid = true;
    const size_t shownCount = std::min<size_t>(found.size(), PiccoSearchView::kMaxResults);
    for (size_t i = 0; i < shownCount; ++i) {
      library::ClixRecord record{};
      PiccoSearchView::Result result;
      std::string path;
      if (!index.readRecord(found[i], record) || !index.readPath(record, path) || path.empty()) continue;
      readEntry(found[i], result.title, result.author);
      if (result.title.empty()) result.title = tr(STR_LIBRARY_UNKNOWN_TITLE);
      const int progress = loadBookProgress(path);
      if (!hasReadingStarted(path)) {
        result.status = tr(STR_PICCO_STATUS_UNREAD);
      } else if (progress >= 100) {
        result.status = tr(STR_PICCO_STATUS_READ);
      } else {
        char percent[16];
        snprintf(percent, sizeof(percent), tr(STR_PICCO_SEARCH_PERCENT), std::max(0, progress));
        result.status = percent;
      }
      rows.push_back(std::move(result));
      paths.push_back(std::move(path));
    }
  }

  RenderLock lock(*this);
  matches = std::move(found);
  lastTokens = tokens;
  matchesValid = valid;
  searched = !tokens.empty();
  shown = std::move(rows);
  shownPaths = std::move(paths);
}

void PiccoSearchActivity::typeKey(const pkb::Key& key) {
  haptic_feedback::touchAction();
  const pkb::Result result = pkb::apply(key, keyboardState, query);
  if (result.go) {
    openResult(0);
    return;
  }
  if (result.stateChanged) {
    RenderLock lock(*this);
    layout = pkb::buildLayout(keyboardState.numeric);
  }
  if (result.textChanged) runSearch();
  if (result.textChanged || result.stateChanged) requestUpdate();
}

void PiccoSearchActivity::openResult(const int position) {
  if (position < 0 || position >= static_cast<int>(shownPaths.size())) return;
  const std::string path = shownPaths[static_cast<size_t>(position)];
  haptic_feedback::touchAction();
  index.close();
  onSelectBook(path);
}

void PiccoSearchActivity::loop() {
  // Covers the Back button, the back swipe, and a tap on the header's back link.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (!query.empty() && PiccoSearchView::clearAt(x, y)) {
      haptic_feedback::touchAction();
      query.clear();
      runSearch();
      requestUpdate();
      return;
    }
    const pkb::Key* key = pkb::keyAt(layout, x, y);
    if (key != nullptr) {
      const pkb::Key pressed = *key;  // layout may be rebuilt by the key itself
      typeKey(pressed);
      return;
    }
    const int row = PiccoSearchView::resultAt(x, y, static_cast<int>(shown.size()));
    if (row >= 0) openResult(row);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) {
      lockNextConfirmRelease = false;
      return;
    }
    openResult(0);
  }
}

void PiccoSearchActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoMetrics::values.headerHeight},
                 tr(STR_SEARCH), nullptr, true);
  PiccoSearchView::View view;
  view.query = &query;
  view.results = &shown;
  view.searched = searched;
  view.keyboard = keyboardState;
  view.layout = &layout;
  PiccoSearchView::draw(renderer, view);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
