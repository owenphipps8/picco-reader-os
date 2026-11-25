#include "PiccoBookInfoActivity.h"

#include <FileSize.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "components/themes/picco/PiccoText.h"
#include "components/themes/picco/PiccoTheme.h"
#include "fontIds.h"
#include "util/BookProgress.h"

namespace {
constexpr int kRowsTop = 90;
constexpr int kSideInset = 18;
constexpr int kLabelCenterOffset = 18;  // label centre below the row top
constexpr int kValueCenterOffset = 44;  // first value line centre below the row top
constexpr int kLineStep = 24;
constexpr int kRowPad = 14;
constexpr int kLabelFont = PICCO_UI_17_FONT_ID;
constexpr int kValueFont = PICCO_UI_20_FONT_ID;

const char* formatName(const std::string& path) {
  if (FsHelpers::hasEpubExtension(path)) return "EPUB";
  if (FsHelpers::hasXtcExtension(path)) return "XTC";
  if (FsHelpers::hasTxtExtension(path)) return "TXT";
  if (FsHelpers::hasMarkdownExtension(path)) return "Markdown";
  return "";
}
}  // namespace

PiccoBookInfoActivity::PiccoBookInfoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                             PiccoBookDetails book)
    : Activity("PiccoBookInfo", renderer, mappedInput), book(std::move(book)) {}

void PiccoBookInfoActivity::onEnter() {
  Activity::onEnter();
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  // Saved progress only; this never builds reading caches.
  if (!hasReadingStarted(book.path)) {
    progressText = tr(STR_PICCO_STATUS_UNREAD);
  } else {
    const int percent = loadBookProgress(book.path);
    if (percent >= 100) {
      progressText = tr(STR_PICCO_STATUS_READ);
    } else if (percent >= 0) {
      char text[16];
      snprintf(text, sizeof(text), tr(STR_PICCO_SEARCH_PERCENT), percent);
      progressText = text;
    } else {
      progressText = tr(STR_PICCO_INFO_UNKNOWN);
    }
  }
  requestUpdate(true);
}

void PiccoBookInfoActivity::loop() {
  // Back button, back swipe, and a tap on the header's back link all arrive as Back.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) {
      lockNextConfirmRelease = false;
      return;
    }
    finish();
  }
}

void PiccoBookInfoActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, UITheme::getInstance().getMetrics().topPadding, renderer.getScreenWidth(),
                                PiccoMetrics::values.headerHeight},
                 tr(STR_PICCO_BOOK_INFO), nullptr, true);

  std::string seriesText = tr(STR_PICCO_INFO_NO_SERIES);
  if (!book.series.empty()) {
    seriesText = book.series;
    if (book.seriesNumberTenths >= 0) {
      char number[16];
      if (book.seriesNumberTenths % 10 == 0) {
        snprintf(number, sizeof(number), " #%d", book.seriesNumberTenths / 10);
      } else {
        snprintf(number, sizeof(number), " #%d.%d", book.seriesNumberTenths / 10, book.seriesNumberTenths % 10);
      }
      seriesText += number;
    }
  }
  struct Row {
    const char* label;
    std::string value;
    int maxLines;
  };
  const Row rows[] = {
      {tr(STR_PICCO_INFO_TITLE), book.title, 2},
      {tr(STR_PICCO_INFO_AUTHOR), book.author.empty() ? std::string(tr(STR_PICCO_INFO_UNKNOWN)) : book.author, 2},
      {tr(STR_PICCO_INFO_SERIES), seriesText, 1},
      {tr(STR_PICCO_INFO_FORMAT), formatName(book.path), 1},
      {tr(STR_PICCO_INFO_SIZE), picco::formatFileSize(book.fileSize), 1},
      {tr(STR_PICCO_INFO_PROGRESS), progressText, 1},
      {tr(STR_PICCO_INFO_LOCATION), book.path, 3},
  };
  const int width = renderer.getScreenWidth() - 2 * kSideInset;
  int y = kRowsTop;
  for (const Row& row : rows) {
    const std::vector<std::string> lines = renderer.wrappedText(kValueFont, row.value.c_str(), width, row.maxLines);
    const int lineCount = std::max<int>(1, static_cast<int>(lines.size()));
    PiccoText::drawLineAt(renderer, kLabelFont, kSideInset, y + kLabelCenterOffset, row.label);
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
      PiccoText::drawLineAt(renderer, kValueFont, kSideInset, y + kValueCenterOffset + i * kLineStep, lines[i].c_str(),
                            true, EpdFontFamily::REGULAR);
    }
    y += kValueCenterOffset + (lineCount - 1) * kLineStep + kRowPad + kLineStep / 2;
    renderer.fillRect(kSideInset, y, width, 1, true);
    y += 1;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
