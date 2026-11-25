#include "PiccoLibrary.h"

#include <Bitmap.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "PiccoSearchView.h"
#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoLibrary {

namespace {

constexpr int kFontTab = PICCO_UI_20_FONT_ID;     // mockup 19 px
constexpr int kFontLabel = PICCO_UI_17_FONT_ID;   // mockup 16.5 px
constexpr int kFontBadge = PICCO_UI_15_FONT_ID;   // mockup 13.5 px bold
constexpr int kFontFooter = PICCO_UI_20_FONT_ID;  // page count
constexpr int kFontMessage = PICCO_UI_20_FONT_ID;

const char* tabLabel(const int tab) {
  switch (tab) {
    case 0:
      return tr(STR_PICCO_TAB_ALL);
    case 1:
      return tr(STR_PICCO_TAB_SERIES);
    case 2:
      return tr(STR_PICCO_TAB_UNREAD);
    default:
      return tr(STR_PICCO_TAB_DOWNLOADED);
  }
}

int cellX(const int index) { return kFirstColumnX + (index % kColumns) * kColumnPitch; }
int cellY(const int index) { return kFirstRowY + (index / kColumns) * kRowPitch; }

void drawTabs(const GfxRenderer& renderer, const int activeTab) {
  for (int i = 0; i < kTabCount; ++i) {
    const Rect pill = tabRect(renderer, i);
    const bool active = i == activeTab;
    if (active) renderer.fillRoundedRect(pill.x, pill.y, pill.width, pill.height, pill.height / 2, Color::Black);
    PiccoText::drawCenteredAt(renderer, kFontTab, pill.x + pill.width / 2, pill.y + pill.height / 2, tabLabel(i),
                              !active);
  }
  renderer.fillRect(0, kTabRuleY, kScreenWidth, 1, true);
}

void drawCover(const GfxRenderer& renderer, const Cell& cell, const int x, const int y, const int width,
               const int height) {
  drawCoverImage(renderer, cell.thumbPath, x, y, width, height);
}
}  // namespace

void drawCoverImage(const GfxRenderer& renderer, const std::string& thumbPath, const int x, const int y,
                    const int width, const int height) {
  renderer.drawRect(x, y, width, height, kCoverFrame, true);
  const Rect slot{x + kCoverFrame, y + kCoverFrame, width - 2 * kCoverFrame, height - 2 * kCoverFrame};
  bool drawn = false;
  if (!thumbPath.empty()) {
    HalFile file;
    if (Storage.openFileForRead("LIB", thumbPath, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok) drawn = BaseTheme::drawCoverThumbFill(renderer, bitmap, slot);
      file.close();
    }
  }
  if (!drawn) BaseTheme::drawCoverPlaceholder(renderer, slot);
}

namespace {

void drawProgressBar(const GfxRenderer& renderer, const int centerX, const int y, const int progress) {
  const int x = centerX - kBarWidth / 2;
  renderer.drawRoundedRect(x, y, kBarWidth, kBarHeight, kBarBorder, kBarHeight / 2, true);
  if (progress > 0) {
    const int inner = kBarWidth - 2 * kBarBorder;
    const int fill = std::max(1, inner * std::min(progress, 100) / 100);
    renderer.fillRect(x + kBarBorder, y + kBarBorder, fill, kBarHeight - 2 * kBarBorder, true);
  }
}

// Two outlined rectangles behind the front cover, each shifted up and right by one more offset. Each is a 2 px ink ring
// centered on the shifted cover edge with a white interior, drawn back to front so the nearer layer hides the farther.
void drawStackLayers(const GfxRenderer& renderer, const Rect& front) {
  for (int layer = kStackLayers; layer >= 1; --layer) {
    const int left = front.x + layer * kStackOffset;
    const int top = front.y - layer * kStackOffset;
    renderer.fillRect(left - 1, top - 1, front.width + 2, front.height + 2, true);
    renderer.fillRect(left + 1, top + 1, front.width - 2, front.height - 2, false);
  }
}

void drawBadge(const GfxRenderer& renderer, const Rect& badge, const int count) {
  char text[24];
  snprintf(text, sizeof(text), tr(STR_PICCO_N_BOOKS), count);
  renderer.fillRoundedRect(badge.x, badge.y, badge.width, badge.height, badge.height / 2, Color::Black);
  PiccoText::drawCenteredAt(renderer, kFontBadge, badge.x + badge.width / 2, badge.y + badge.height / 2, text, false,
                            EpdFontFamily::BOLD);
}

// "Oz (6)": the name is shortened, never the count.
std::string stackLabel(const GfxRenderer& renderer, const Cell& cell) {
  char suffix[16];
  snprintf(suffix, sizeof(suffix), " (%d)", cell.stackCount);
  const int room = std::max(0, kLabelMaxWidth - renderer.getTextWidth(kFontLabel, suffix));
  return renderer.truncatedText(kFontLabel, cell.title.c_str(), room) + suffix;
}

void drawGrid(const GfxRenderer& renderer, const View& view) {
  const auto& cells = *view.cells;
  for (int i = 0; i < static_cast<int>(cells.size()) && i < kPageSize; ++i) {
    const Cell& cell = cells[i];
    const bool stack = cell.stackCount > 0;
    const int x = cellX(i);
    const int y = cellY(i);
    const int centerX = x + kCoverWidth / 2;
    const Rect front = stack ? stackFrontRect(i) : coverRect(i);
    if (i == view.selected) {
      const int outset = kSelectGap + kCoverFrame;
      if (stack) {
        // Around the whole stack, kept below the tab rule.
        const int reach = kStackLayers * kStackOffset;
        const int top = std::max(front.y - reach - outset, kTabRuleY + 2);
        renderer.drawRect(front.x - outset, top, front.width + reach + 2 * outset, front.y + front.height + outset - top,
                          kCoverFrame, true);
      } else {
        renderer.drawRect(x - outset, y - outset, kCoverWidth + 2 * outset, kCoverHeight + 2 * outset, kCoverFrame,
                          true);
      }
    }
    if (stack) drawStackLayers(renderer, front);
    drawCover(renderer, cell, front.x, front.y, front.width, front.height);
    if (stack) drawBadge(renderer, stackBadgeRect(renderer, i, cell.stackCount), cell.stackCount);
    const int barY = front.y + front.height + kBarGap;
    drawProgressBar(renderer, centerX, barY, cell.progress);
    const std::string label = stack ? stackLabel(renderer, cell)
                                    : renderer.truncatedText(kFontLabel, cell.title.c_str(), kLabelMaxWidth);
    PiccoText::drawCenteredAt(renderer, kFontLabel, centerX, barY + kBarHeight + kLabelCenterBelowBar, label.c_str());
  }
}

// Three slider lines with a knob each, at staggered positions.
void drawOptionsIcon(const GfxRenderer& renderer) {
  const int left = kOptionsCenterX - kOptionsIconWidth / 2;
  const int knobOffsets[3] = {14, 6, 12};
  for (int i = 0; i < 3; ++i) {
    const int y = kOptionsCenterY + (i - 1) * 9;
    renderer.fillRect(left, y - 1, kOptionsIconWidth, 3, true);
    renderer.fillRect(left + knobOffsets[i] - 3, y - 4, 6, 9, true);
  }
}

void drawFooterImpl(const GfxRenderer& renderer, const int page, const int pageCount) {
  renderer.fillRect(0, kFooterRuleY, kScreenWidth, 1, true);
  renderer.drawLine(kArrowLeftX + kArrowDepth / 2, kFooterCenterY - kArrowHalfHeight, kArrowLeftX - kArrowDepth / 2,
                    kFooterCenterY, 3, true);
  renderer.drawLine(kArrowLeftX - kArrowDepth / 2, kFooterCenterY, kArrowLeftX + kArrowDepth / 2,
                    kFooterCenterY + kArrowHalfHeight, 3, true);
  renderer.drawLine(kArrowRightX - kArrowDepth / 2, kFooterCenterY - kArrowHalfHeight, kArrowRightX + kArrowDepth / 2,
                    kFooterCenterY, 3, true);
  renderer.drawLine(kArrowRightX + kArrowDepth / 2, kFooterCenterY, kArrowRightX - kArrowDepth / 2,
                    kFooterCenterY + kArrowHalfHeight, 3, true);

  // "1 / 2": the current page bold, the rest regular, centered as one string.
  char current[8];
  char rest[16];
  snprintf(current, sizeof(current), "%d", page + 1);
  snprintf(rest, sizeof(rest), " / %d", std::max(1, pageCount));
  const int currentWidth = renderer.getTextWidth(kFontFooter, current, EpdFontFamily::BOLD);
  const int restWidth = renderer.getTextWidth(kFontFooter, rest);
  const int left = kScreenWidth / 2 - (currentWidth + restWidth) / 2;
  PiccoText::drawLineAt(renderer, kFontFooter, left, kFooterCenterY, current, true, EpdFontFamily::BOLD);
  PiccoText::drawLineAt(renderer, kFontFooter, left + currentWidth, kFooterCenterY, rest);
}

}  // namespace

void drawFooter(const GfxRenderer& renderer, const int page, const int pageCount) {
  drawFooterImpl(renderer, page, pageCount);
}

Rect tabRect(const GfxRenderer& renderer, const int tab) {
  int x = kTabStartX;
  for (int i = 0; i < tab; ++i) x += renderer.getTextWidth(kFontTab, tabLabel(i)) + 2 * kTabPadX + kTabGap;
  return Rect{x, kTabPillY, renderer.getTextWidth(kFontTab, tabLabel(tab)) + 2 * kTabPadX, kTabPillHeight};
}

Rect coverRect(const int cellIndex) { return Rect{cellX(cellIndex), cellY(cellIndex), kCoverWidth, kCoverHeight}; }

Rect stackFrontRect(const int cellIndex) {
  return Rect{cellX(cellIndex) + (kCoverWidth - kStackWidth) / 2, cellY(cellIndex), kStackWidth, kStackHeight};
}

Rect stackBadgeRect(const GfxRenderer& renderer, const int cellIndex, const int count) {
  char text[24];
  snprintf(text, sizeof(text), tr(STR_PICCO_N_BOOKS), count);
  const Rect front = stackFrontRect(cellIndex);
  const int width = renderer.getTextWidth(kFontBadge, text, EpdFontFamily::BOLD) + 2 * kBadgePadX;
  return Rect{front.x + front.width + kBadgeRightOverhang - width, front.y - kBadgeTopOverhang, width, kBadgeHeight};
}

void draw(const GfxRenderer& renderer, const View& view) {
  drawTabs(renderer, view.activeTab);
  drawOptionsIcon(renderer);
  PiccoSearchView::drawSearchIcon(renderer, kSearchCenterX, kHeaderIconCenterY, kSearchIconSize);
  if (view.message != nullptr) {
    PiccoText::drawCenteredAt(renderer, kFontMessage, kScreenWidth / 2, (kTabRuleY + kFooterRuleY) / 2, view.message);
  } else if (view.cells != nullptr) {
    drawGrid(renderer, view);
  }
  drawFooter(renderer, view.page, view.pageCount);
}

Rect optionsRect() {
  return Rect{kOptionsCenterX - kOptionsTapSize / 2, kOptionsCenterY - kOptionsTapSize / 2, kOptionsTapSize,
              kOptionsTapSize};
}

bool searchAt(const int x, const int y) {
  return x >= kSearchCenterX - kHeaderIconTapSize / 2 && x < kSearchCenterX + kHeaderIconTapSize / 2 &&
         y >= kHeaderIconCenterY - kHeaderIconTapSize / 2 && y < kHeaderIconCenterY + kHeaderIconTapSize / 2;
}

bool optionsAt(const int x, const int y) {
  const Rect r = optionsRect();
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

int tabAt(const GfxRenderer& renderer, const int x, const int y) {
  if (y < kTabBandTop || y > kTabRuleY) return -1;
  for (int i = 0; i < kTabCount; ++i) {
    const Rect r = tabRect(renderer, i);
    // Pills are short; the whole band height is the touch target, split at the gap midpoints.
    const int right = r.x + r.width + kTabGap / 2;
    const int left = i == 0 ? 0 : r.x - kTabGap / 2;
    if (x >= left && x < right) return i;
  }
  return -1;
}

int cellAt(const int x, const int y, const int cellCount) {
  const int gridLeft = kFirstColumnX - (kColumnPitch - kCoverWidth) / 2;  // 12, the CSS side padding
  const int gridTop = kTabRuleY + 1;
  if (x < gridLeft || y < gridTop || y >= kFooterRuleY) return -1;
  const int col = (x - gridLeft) / kColumnPitch;
  const int row = (y - gridTop) / kRowPitch;
  if (col >= kColumns || row >= kRows) return -1;
  const int index = row * kColumns + col;
  return index < cellCount ? index : -1;
}

FooterHit footerAt(const int x, const int y) {
  if (y < kFooterRuleY) return FooterHit::None;
  if (x < kFooterTapWidth) return FooterHit::Prev;
  if (x >= kScreenWidth - kFooterTapWidth) return FooterHit::Next;
  return FooterHit::None;
}

}  // namespace PiccoLibrary
