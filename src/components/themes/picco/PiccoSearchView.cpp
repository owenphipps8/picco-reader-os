#include "PiccoSearchView.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoSearchView {

namespace {
constexpr int kFontField = PICCO_UI_20_FONT_ID;  // mockup 21 px
constexpr int kFontHint = PICCO_UI_15_FONT_ID;   // mockup 14 px
constexpr int kFontRow = PICCO_UI_18_FONT_ID;    // mockup 18 px
constexpr int kFontKey = PICCO_UI_20_FONT_ID;    // mockup 22 px
constexpr int kFontKeyWide = PICCO_UI_18_FONT_ID;
constexpr int kKeyRadius = 8;
constexpr int kKeyFrame = 2;
constexpr int kFieldCenterY = kFieldY + kFieldHeight / 2;
constexpr int kTextRightLimit = kClearCenterX - kClearSize / 2 - 8;
constexpr int kRowPadRight = 0;

void drawShiftIcon(const GfxRenderer& renderer, const int cx, const int cy, const bool ink) {
  // Lucide style arrow, "M12 4l7 8h-4v7H9v-7H5z" in a 24 box, scaled to 22.
  const auto px = [&](const int vx) { return cx - 11 + vx * 22 / 24; };
  const auto py = [&](const int vy) { return cy - 11 + vy * 22 / 24; };
  const int xs[] = {12, 19, 15, 15, 9, 9, 5, 12};
  const int ys[] = {4, 12, 12, 19, 19, 12, 12, 4};
  for (int i = 0; i < 7; ++i) renderer.drawLine(px(xs[i]), py(ys[i]), px(xs[i + 1]), py(ys[i + 1]), 2, ink);
}

void drawDeleteIcon(const GfxRenderer& renderer, const int cx, const int cy) {
  // "M8 5h12.5v14H8l-5.5-7z" plus a cross, in a 24 box.
  const auto px = [&](const int vx) { return cx - 12 + vx; };
  const auto py = [&](const int vy) { return cy - 12 + vy; };
  renderer.drawLine(px(8), py(5), px(21), py(5), 2, true);
  renderer.drawLine(px(21), py(5), px(21), py(19), 2, true);
  renderer.drawLine(px(21), py(19), px(8), py(19), 2, true);
  renderer.drawLine(px(8), py(19), px(3), py(12), 2, true);
  renderer.drawLine(px(3), py(12), px(8), py(5), 2, true);
  renderer.drawLine(px(11), py(9), px(17), py(15), 2, true);
  renderer.drawLine(px(17), py(9), px(11), py(15), 2, true);
}

void drawKey(const GfxRenderer& renderer, const pkb::Key& key, const pkb::State& state) {
  const bool inverted = key.action == pkb::Action::Shift && state.shift;
  renderer.fillRoundedRect(key.x, key.y, key.w, key.h, kKeyRadius, inverted ? Color::Black : Color::White);
  renderer.drawRoundedRect(key.x, key.y, key.w, key.h, kKeyFrame, kKeyRadius, true);
  const int cx = key.x + key.w / 2;
  const int cy = key.y + key.h / 2;
  switch (key.action) {
    case pkb::Action::Char: {
      const char text[2] = {pkb::shownChar(key, state), '\0'};
      PiccoText::drawCenteredAt(renderer, kFontKey, cx, cy, text);
      break;
    }
    case pkb::Action::Shift:
      drawShiftIcon(renderer, cx, cy, !inverted);
      break;
    case pkb::Action::Delete:
      drawDeleteIcon(renderer, cx, cy);
      break;
    case pkb::Action::Space:
      PiccoText::drawCenteredAt(renderer, kFontKeyWide, cx, cy, tr(STR_PICCO_KEY_SPACE));
      break;
    case pkb::Action::Symbols:
      PiccoText::drawCenteredAt(renderer, kFontKeyWide, cx, cy, state.numeric ? tr(STR_PICCO_KEY_ABC) : tr(STR_PICCO_KEY_NUM));
      break;
    case pkb::Action::Go:
      PiccoText::drawCenteredAt(renderer, kFontKeyWide, cx, cy, tr(STR_PICCO_KEY_SEARCH));
      break;
  }
}

void drawClearButton(const GfxRenderer& renderer) {
  const int r = kClearSize / 2 - 2;
  renderer.drawRoundedRect(kClearCenterX - r, kFieldCenterY - r, 2 * r, 2 * r, 2, r, true);
  const int d = r / 2;
  renderer.drawLine(kClearCenterX - d, kFieldCenterY - d, kClearCenterX + d, kFieldCenterY + d, 2, true);
  renderer.drawLine(kClearCenterX + d, kFieldCenterY - d, kClearCenterX - d, kFieldCenterY + d, 2, true);
}

void drawField(const GfxRenderer& renderer, const std::string& query) {
  renderer.fillRoundedRect(kFieldX, kFieldY, kFieldWidth, kFieldHeight, kFieldRadius, Color::White);
  renderer.drawRoundedRect(kFieldX, kFieldY, kFieldWidth, kFieldHeight, kFieldFrame, kFieldRadius, true);
  drawSearchIcon(renderer, kFieldIconCenterX, kFieldCenterY, kFieldIconSize);
  // Show the end of a long query, so the caret stays visible.
  std::string shown = query;
  while (!shown.empty() && kTextX + renderer.getTextWidth(kFontField, shown.c_str()) > kTextRightLimit) {
    shown.erase(0, 1);
  }
  PiccoText::drawLineAt(renderer, kFontField, kTextX, kFieldCenterY, shown.c_str());
  const int caretX = kTextX + (shown.empty() ? 0 : renderer.getTextWidth(kFontField, shown.c_str()));
  renderer.fillRect(caretX, kCaretY, kCaretWidth, kCaretHeight, true);
  if (!query.empty()) drawClearButton(renderer);
}

void drawResultRow(const GfxRenderer& renderer, const Result& result, const int index) {
  const int top = kBodyTop + index * kRowHeight;
  const int centerY = top + (kRowHeight - 1) / 2;
  const std::string suffix = " (" + result.status + ")";
  const std::string middle = " \xC2\xB7 ";
  const int available = kRowWidth - kRowPadRight;
  const int suffixWidth = renderer.getTextWidth(kFontRow, suffix.c_str());
  const int middleWidth = renderer.getTextWidth(kFontRow, middle.c_str());
  const int authorWidth = renderer.getTextWidth(kFontRow, result.author.c_str());
  // Title gets what is left after a minimum share for the author; the author then takes the rest.
  const int authorMin = std::min(authorWidth, 90);
  const int titleRoom = std::max(40, available - suffixWidth - middleWidth - authorMin);
  const std::string title = renderer.truncatedText(kFontRow, result.title.c_str(), titleRoom, EpdFontFamily::BOLD);
  int x = kRowLeft;
  PiccoText::drawLineAt(renderer, kFontRow, x, centerY, title.c_str(), true, EpdFontFamily::BOLD);
  x += renderer.getTextWidth(kFontRow, title.c_str(), EpdFontFamily::BOLD);
  if (!result.author.empty()) {
    const int authorRoom = std::max(0, kRowLeft + available - x - suffixWidth - middleWidth);
    const std::string author = renderer.truncatedText(kFontRow, result.author.c_str(), authorRoom);
    if (!author.empty()) {
      PiccoText::drawLineAt(renderer, kFontRow, x, centerY, middle.c_str());
      x += middleWidth;
      PiccoText::drawLineAt(renderer, kFontRow, x, centerY, author.c_str());
      x += renderer.getTextWidth(kFontRow, author.c_str());
    }
  }
  PiccoText::drawLineAt(renderer, kFontRow, x, centerY, suffix.c_str());
  renderer.fillRect(kRowLeft, top + kRowHeight - 1, kRowWidth, 1, true);
}
}  // namespace

void drawSearchIcon(const GfxRenderer& renderer, const int centerX, const int centerY, const int size) {
  // Lucide style magnifier in a 24 unit box: circle centered (10.5, 10.5) radius 6.5, handle (15.5,15.5) to (21,21).
  const int x0 = centerX - size / 2;
  const int y0 = centerY - size / 2;
  const int stroke = std::max(2, size / 12);
  const int cx = x0 + size * 21 / 48;
  const int cy = y0 + size * 21 / 48;
  const int r = size * 13 / 48;
  renderer.drawRoundedRect(cx - r, cy - r, 2 * r, 2 * r, stroke, r, true);
  renderer.drawLine(x0 + size * 31 / 48, y0 + size * 31 / 48, x0 + size * 21 / 24, y0 + size * 21 / 24, stroke, true);
}

void draw(const GfxRenderer& renderer, const View& view) {
  const std::string empty;
  drawField(renderer, view.query != nullptr ? *view.query : empty);
  const bool anyResults = view.results != nullptr && !view.results->empty();
  if (anyResults) {
    const int count = std::min<int>(static_cast<int>(view.results->size()), kMaxResults);
    for (int i = 0; i < count; ++i) drawResultRow(renderer, (*view.results)[i], i);
  } else if (view.searched) {
    PiccoText::drawCenteredAt(renderer, kFontHint, kScreenWidth / 2, kBodyTop + 20 + 12, tr(STR_PICCO_SEARCH_NONE));
  } else {
    PiccoText::drawCenteredAt(renderer, kFontHint, kScreenWidth / 2, kHintCenterY, tr(STR_PICCO_SEARCH_HINT));
  }
  // Keyboard panel: rule across the top, then the keys.
  renderer.fillRect(0, pkb::kPanelTop, kScreenWidth, 1, true);
  if (view.layout != nullptr) {
    for (const pkb::Key& key : *view.layout) drawKey(renderer, key, view.keyboard);
  }
}

int resultAt(const int x, const int y, const int resultCount) {
  if (x < kRowLeft || x >= kRowLeft + kRowWidth || y < kBodyTop) return -1;
  const int row = (y - kBodyTop) / kRowHeight;
  const int count = std::min(resultCount, kMaxResults);
  return row < count ? row : -1;
}

bool clearAt(const int x, const int y) {
  return x >= kClearCenterX - kClearTapSize / 2 && x < kClearCenterX + kClearTapSize / 2 &&
         y >= kFieldCenterY - kClearTapSize / 2 && y < kFieldCenterY + kClearTapSize / 2;
}

}  // namespace PiccoSearchView
