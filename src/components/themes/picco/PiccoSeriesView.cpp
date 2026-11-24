#include "PiccoSeriesView.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "PiccoLibrary.h"
#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoSeriesView {

namespace {

constexpr int kFontLabel = PICCO_UI_17_FONT_ID;  // mockup 16.5 px
constexpr int kFontBadge = PICCO_UI_15_FONT_ID;  // mockup 15 px bold
constexpr int kFontStrip = PICCO_UI_15_FONT_ID;  // mockup 12.5 px medium

int cellX(const int index) { return kFirstColumnX + (index % kColumns) * kColumnPitch; }
int cellY(const int index) { return kFirstRowY + (index / kColumns) * kRowPitch; }

void drawBadge(const GfxRenderer& renderer, const Rect& badge, const std::string& number) {
  renderer.fillRect(badge.x, badge.y, badge.width, badge.height, true);
  const std::string text = "#" + number;
  PiccoText::drawCenteredAt(renderer, kFontBadge, badge.x + badge.width / 2, badge.y + badge.height / 2, text.c_str(),
                            false, EpdFontFamily::BOLD);
}

// Read: solid ink with white text. In progress: a white box with an ink fill for the percentage read. Unread: white
// with an outline and ink text.
void drawStrip(const GfxRenderer& renderer, const Rect& strip, const int progress) {
  const int centerY = strip.y + strip.height / 2;
  const int innerLeft = strip.x + kStripPadX;
  const int innerRight = strip.x + strip.width - kStripPadX;
  if (progress >= 100) {
    renderer.fillRect(strip.x, strip.y, strip.width, strip.height, true);
    PiccoText::drawLineAt(renderer, kFontStrip, innerLeft, centerY, tr(STR_PICCO_STATUS_READ), false);
    const int width = renderer.getTextWidth(kFontStrip, "100%");
    PiccoText::drawLineAt(renderer, kFontStrip, innerRight - width, centerY, "100%", false);
    return;
  }
  renderer.fillRect(strip.x, strip.y, strip.width, strip.height, false);
  renderer.drawRect(strip.x, strip.y, strip.width, strip.height, 1, true);
  if (progress <= 0) {
    PiccoText::drawLineAt(renderer, kFontStrip, innerLeft, centerY, tr(STR_PICCO_STATUS_UNREAD), true);
    return;
  }
  const int fill = std::max(1, (strip.width - 2) * progress / 100);
  renderer.fillRect(strip.x + 1, strip.y + 1, fill, strip.height - 2, true);
  char text[8];
  snprintf(text, sizeof(text), "%d%%", progress);
  // White on the ink fill when the text sits inside it, otherwise ink on the white remainder.
  const int textWidth = renderer.getTextWidth(kFontStrip, text);
  const bool insideFill = innerLeft + textWidth <= strip.x + 1 + fill;
  PiccoText::drawLineAt(renderer, kFontStrip, innerLeft, centerY, text, !insideFill);
}

}  // namespace

Rect coverRect(const int cellIndex) { return Rect{cellX(cellIndex), cellY(cellIndex), kCoverWidth, kCoverHeight}; }

Rect stripRect(const int cellIndex) {
  const Rect cover = coverRect(cellIndex);
  return Rect{cover.x + kStripInsetX, cover.y + kStripTop, kStripWidth, kStripHeight};
}

Rect badgeRect(const GfxRenderer& renderer, const int cellIndex, const std::string& number) {
  const Rect cover = coverRect(cellIndex);
  const std::string text = "#" + number;
  return Rect{cover.x, cover.y, renderer.getTextWidth(kFontBadge, text.c_str(), EpdFontFamily::BOLD) + 2 * kBadgePadX,
              kBadgeHeight};
}

std::string shortTitle(const std::string& title) {
  return title.compare(0, 4, "The ") == 0 && title.size() > 4 ? title.substr(4) : title;
}

void draw(const GfxRenderer& renderer, const View& view) {
  if (view.cells != nullptr) {
    const auto& cells = *view.cells;
    for (int i = 0; i < static_cast<int>(cells.size()) && i < kPageSize; ++i) {
      const Cell& cell = cells[i];
      const Rect cover = coverRect(i);
      if (i == view.selected) {
        const int outset = kSelectGap + kCoverFrame;
        renderer.drawRect(cover.x - outset, cover.y - outset, cover.width + 2 * outset, cover.height + 2 * outset,
                          kCoverFrame, true);
      }
      PiccoLibrary::drawCoverImage(renderer, cell.thumbPath, cover.x, cover.y, cover.width, cover.height);
      drawStrip(renderer, stripRect(i), cell.progress);
      if (!cell.number.empty()) drawBadge(renderer, badgeRect(renderer, i, cell.number), cell.number);
      const std::string label = renderer.truncatedText(kFontLabel, shortTitle(cell.title).c_str(), kLabelMaxWidth);
      PiccoText::drawCenteredAt(renderer, kFontLabel, cover.x + cover.width / 2,
                                cover.y + cover.height + kLabelCenterBelowCover, label.c_str());
    }
  }
  if (view.pageCount > 1) PiccoLibrary::drawFooter(renderer, view.page, view.pageCount);
}

int cellAt(const int x, const int y, const int cellCount) {
  if (x < kSidePadding || y < kFirstRowY || y >= kFooterRuleY) return -1;
  const int col = (x - kSidePadding) / kColumnPitch;
  const int row = (y - kFirstRowY) / kRowPitch;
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

}  // namespace PiccoSeriesView
