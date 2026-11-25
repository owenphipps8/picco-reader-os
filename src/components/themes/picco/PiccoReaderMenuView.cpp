#include "PiccoReaderMenuView.h"

#include <I18n.h>

#include <algorithm>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoReaderMenuView {

namespace {

constexpr int kFontTitle = PICCO_UI_26_FONT_ID;     // mockup 34 px bold
constexpr int kFontSubtitle = PICCO_UI_15_FONT_ID;  // mockup 15 px
constexpr int kFontTab = PICCO_UI_17_FONT_ID;
constexpr int kFontButton = PICCO_UI_15_FONT_ID;
constexpr int kFontRow = PICCO_UI_18_FONT_ID;
constexpr int kFontFooter = PICCO_UI_15_FONT_ID;
constexpr int kFontMessage = PICCO_UI_20_FONT_ID;

const char* tabLabel(const int tab) {
  switch (tab) {
    case 0:
      return tr(STR_PICCO_RMENU_CHAPTERS);
    case 1:
      return tr(STR_PICCO_RMENU_BOOKMARKS);
    default:
      return tr(STR_PICCO_RMENU_HIGHLIGHTS);
  }
}

Rect aaRect() { return Rect{kAaLeft, kButtonTop, kButtonWidth, kButtonHeight}; }
Rect moreRect() { return Rect{kMoreLeft, kButtonTop, kButtonWidth, kButtonHeight}; }
Rect bookmarkRect() { return Rect{kBookmarkLeft, kBookmarkTop, kBookmarkWidth, kBookmarkHeight}; }

void drawButtonFrame(const GfxRenderer& renderer, const Rect& r) {
  renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 2, kButtonRadius, true);
}

void drawAa(const GfxRenderer& renderer, const Rect& r) {
  drawButtonFrame(renderer, r);
  const int bigWidth = renderer.getTextWidth(PICCO_UI_26_FONT_ID, "A", EpdFontFamily::BOLD);
  const int smallWidth = renderer.getTextWidth(PICCO_UI_17_FONT_ID, "a", EpdFontFamily::BOLD);
  const int left = r.x + r.width / 2 - (bigWidth + smallWidth) / 2;
  const int centerY = r.y + r.height / 2;
  PiccoText::drawLineAt(renderer, PICCO_UI_26_FONT_ID, left, centerY, "A", true, EpdFontFamily::BOLD);
  PiccoText::drawLineAt(renderer, PICCO_UI_17_FONT_ID, left + bigWidth, centerY + 2, "a", true, EpdFontFamily::BOLD);
}

void drawMore(const GfxRenderer& renderer, const Rect& r) {
  drawButtonFrame(renderer, r);
  const int cy = r.y + r.height / 2;
  for (int i = -1; i <= 1; ++i) renderer.fillRect(r.x + r.width / 2 + i * 10 - 2, cy - 2, 5, 5, true);
}

void drawBookmarkIcon(const GfxRenderer& renderer, const int x, const int centerY, const bool filled) {
  // 10 x 14 ribbon with a notch.
  const int xs[5] = {x, x + 10, x + 10, x + 5, x};
  const int ys[5] = {centerY - 7, centerY - 7, centerY + 7, centerY + 2, centerY + 7};
  if (filled) {
    renderer.fillPolygon(xs, ys, 5, true);
    return;
  }
  for (int i = 0; i < 5; ++i) {
    const int j = (i + 1) % 5;
    renderer.drawLine(xs[i], ys[i], xs[j], ys[j], 2, true);
  }
}

void drawBookmarkButton(const GfxRenderer& renderer, const Rect& r, const bool bookmarked) {
  drawButtonFrame(renderer, r);
  const int cy = r.y + r.height / 2;
  drawBookmarkIcon(renderer, r.x + 12, cy, bookmarked);
  const char* label = bookmarked ? tr(STR_PICCO_RMENU_REMOVE) : tr(STR_PICCO_RMENU_ADD);
  PiccoText::drawLineAt(renderer, kFontButton, r.x + 12 + 10 + 10, cy, label);
}

void drawChevron(const GfxRenderer& renderer, const int cx, const int cy, const bool pointLeft, const int thickness = 3) {
  const int tip = pointLeft ? cx - kArrowDepth / 2 : cx + kArrowDepth / 2;
  const int back = pointLeft ? cx + kArrowDepth / 2 : cx - kArrowDepth / 2;
  renderer.drawLine(back, cy - kArrowHalfHeight, tip, cy, thickness, true);
  renderer.drawLine(tip, cy, back, cy + kArrowHalfHeight, thickness, true);
}

void drawHome(const GfxRenderer& renderer, const int cx, const int cy) {
  renderer.drawLine(cx - 12, cy - 1, cx, cy - 11, 2, true);
  renderer.drawLine(cx, cy - 11, cx + 12, cy - 1, 2, true);
  renderer.drawLine(cx - 8, cy - 3, cx - 8, cy + 10, 2, true);
  renderer.drawLine(cx + 8, cy - 3, cx + 8, cy + 10, 2, true);
  renderer.drawLine(cx - 8, cy + 10, cx + 8, cy + 10, 2, true);
  renderer.drawLine(cx - 3, cy + 10, cx - 3, cy + 3, 2, true);
  renderer.drawLine(cx + 3, cy + 10, cx + 3, cy + 3, 2, true);
  renderer.drawLine(cx - 3, cy + 3, cx + 3, cy + 3, 2, true);
}

// Curved back arrow. A disabled Undo is drawn with 1 px lines so it reads as faded.
void drawUndo(const GfxRenderer& renderer, const int cx, const int cy, const bool enabled) {
  const int t = enabled ? 2 : 1;
  renderer.drawLine(cx - 9, cy - 4, cx + 6, cy - 4, t, true);
  renderer.drawLine(cx + 6, cy - 4, cx + 10, cy + 2, t, true);
  renderer.drawLine(cx + 10, cy + 2, cx + 6, cy + 9, t, true);
  renderer.drawLine(cx + 6, cy + 9, cx - 4, cy + 9, t, true);
  renderer.drawLine(cx - 9, cy - 4, cx - 3, cy - 10, t, true);
  renderer.drawLine(cx - 9, cy - 4, cx - 3, cy + 2, t, true);
}

int rowCenterY(const int row) { return kRowCapCenterY + row * kRowPitch; }

void drawRow(const GfxRenderer& renderer, const Row& row, const int index, const bool selected) {
  const int top = kRowsTop + index * kRowPitch;
  if (selected) renderer.drawRect(10, top, kScreenWidth - 20, kRowPitch - 4, 2, true);
  const auto style = row.current ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const int rightWidth = row.right.empty() ? 0 : renderer.getTextWidth(kFontRow, row.right.c_str(), style);
  const int left = kSideInset + row.indent * kIndentStep;
  const int room = kScreenWidth - kRowRightInset - rightWidth - 12 - left;
  std::string label = row.label;
  if (row.current) label += tr(STR_PICCO_RMENU_CURRENT);
  const std::string fitted = renderer.truncatedText(kFontRow, label.c_str(), std::max(0, room), style);
  PiccoText::drawLineAt(renderer, kFontRow, left, rowCenterY(index), fitted.c_str(), true, style);
  if (rightWidth > 0) {
    PiccoText::drawLineAt(renderer, kFontRow, kScreenWidth - kRowRightInset - rightWidth, rowCenterY(index),
                          row.right.c_str(), true, style);
  }
}

}  // namespace

Rect tabRect(const GfxRenderer& renderer, const int tab) {
  int x = kSideInset + kTabBorder;
  for (int i = 0; i < tab; ++i) x += renderer.getTextWidth(kFontTab, tabLabel(i)) + 2 * kTabPadX;
  return Rect{x, kTabPillTop + kTabBorder, renderer.getTextWidth(kFontTab, tabLabel(tab)) + 2 * kTabPadX,
              kTabPillHeight - 2 * kTabBorder};
}

Rect pillRect(const GfxRenderer& renderer) {
  const Rect last = tabRect(renderer, kTabCount - 1);
  return Rect{kSideInset, kTabPillTop, last.x + last.width + kTabBorder - kSideInset, kTabPillHeight};
}

void draw(const GfxRenderer& renderer, const View& view) {
  // Header: title and counts on the left, More and Aa on the right.
  const int titleRoom = kMoreLeft - kSideInset - 12;
  const std::string title = renderer.truncatedText(kFontTitle, view.title.c_str(), titleRoom, EpdFontFamily::BOLD);
  PiccoText::drawLineAt(renderer, kFontTitle, kSideInset, kTitleCapCenterY, title.c_str(), true, EpdFontFamily::BOLD);
  const std::string subtitle = renderer.truncatedText(kFontSubtitle, view.subtitle.c_str(), titleRoom);
  PiccoText::drawLineAt(renderer, kFontSubtitle, kSideInset, kSubtitleCapCenterY, subtitle.c_str());
  drawMore(renderer, moreRect());
  drawAa(renderer, aaRect());

  // Tab strip: a pill outline, the active tab filled.
  const Rect pill = pillRect(renderer);
  renderer.drawRoundedRect(pill.x, pill.y, pill.width, pill.height, kTabBorder, pill.height / 2, true);
  for (int i = 0; i < kTabCount; ++i) {
    const Rect tab = tabRect(renderer, i);
    const bool active = i == view.activeTab;
    if (active) renderer.fillRoundedRect(tab.x, tab.y, tab.width, tab.height, tab.height / 2, Color::Black);
    PiccoText::drawCenteredAt(renderer, kFontTab, tab.x + tab.width / 2, tab.y + tab.height / 2, tabLabel(i), !active);
  }
  drawBookmarkButton(renderer, bookmarkRect(), view.bookmarked);
  renderer.fillRect(0, kHeaderRuleY, kScreenWidth, 1, true);

  // List.
  if (view.message != nullptr) {
    PiccoText::drawCenteredAt(renderer, kFontMessage, kScreenWidth / 2, (kHeaderRuleY + kFooterRuleY) / 2, view.message);
  } else if (view.rows != nullptr) {
    for (int i = 0; i < static_cast<int>(view.rows->size()); ++i) drawRow(renderer, (*view.rows)[i], i, i == view.selected);
  }

  // Pager footer.
  renderer.fillRect(0, kFooterRuleY, kScreenWidth, 1, true);
  if (view.pageCount > 1) {
    drawChevron(renderer, kArrowLeftX, kFooterCenterY, true);
    drawChevron(renderer, kArrowRightX, kFooterCenterY, false);
  }
  PiccoText::drawCenteredAt(renderer, kFontFooter, kScreenWidth / 2, kFooterCenterY, view.footerText.c_str());

  // Bottom bar.
  renderer.fillRect(0, kBarRuleY, kScreenWidth, 1, true);
  drawChevron(renderer, kBackCenterX, kBarIconCenterY, true);
  drawHome(renderer, kHomeCenterX, kBarIconCenterY);
  drawUndo(renderer, kUndoCenterX, kBarIconCenterY, view.undoEnabled);
}

HitResult hitTest(const GfxRenderer& renderer, const int x, const int y, const int rowCount, const int pageCount) {
  const auto inRect = [x, y](const Rect& r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
  HitResult result;
  if (y >= kBarRuleY) {
    result.hit = x < 160 ? Hit::Back : x < 320 ? Hit::Home : Hit::Undo;
    return result;
  }
  if (y >= kFooterRuleY) {
    if (pageCount > 1 && x < kFooterTapWidth) result.hit = Hit::Prev;
    if (pageCount > 1 && x >= kScreenWidth - kFooterTapWidth) result.hit = Hit::Next;
    return result;
  }
  if (inRect(aaRect())) {
    result.hit = Hit::Aa;
    return result;
  }
  if (inRect(moreRect())) {
    result.hit = Hit::More;
    return result;
  }
  if (inRect(bookmarkRect())) {
    result.hit = Hit::Bookmark;
    return result;
  }
  for (int i = 0; i < kTabCount; ++i) {
    if (inRect(tabRect(renderer, i))) {
      result.hit = Hit::Tab;
      result.index = i;
      return result;
    }
  }
  if (y >= kRowsTop) {
    const int row = (y - kRowsTop) / kRowPitch;
    if (row < rowCount) {
      result.hit = Hit::Row;
      result.index = row;
    }
  }
  return result;
}

}  // namespace PiccoReaderMenuView
