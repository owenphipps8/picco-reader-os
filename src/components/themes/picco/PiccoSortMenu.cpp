#include "PiccoSortMenu.h"

#include <I18n.h>
#include <LibrarySortChoice.h>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoSortMenu {

namespace {
constexpr int kFontRow = PICCO_UI_20_FONT_ID;
constexpr int kFontDetail = PICCO_UI_17_FONT_ID;
constexpr int kRadioX = kCardX + 34;      // radio circle center
constexpr int kRadioRadius = 10;
constexpr int kLabelX = kCardX + 62;
constexpr int kDetailRightInset = 24;
constexpr int kArrowHalfWidth = 6;

const char* keyLabel(const int item) {
  switch (item) {
    case ItemTitle:
      return tr(STR_PICCO_SORT_TITLE);
    case ItemAuthor:
      return tr(STR_PICCO_SORT_AUTHOR);
    case ItemRecent:
      return tr(STR_PICCO_SORT_RECENT);
    case ItemRefresh:
      return tr(STR_LIBRARY_REBUILD);
    default:
      return tr(STR_CANCEL);
  }
}

const char* directionLabel(const library::SortKey key, const bool descending) {
  if (key == library::SortKey::Recent) return descending ? tr(STR_PICCO_SORT_NEWEST) : tr(STR_PICCO_SORT_OLDEST);
  return descending ? tr(STR_PICCO_SORT_ZA) : tr(STR_PICCO_SORT_AZ);
}

library::SortKey keyOfItem(const int item) {
  return item == ItemAuthor ? library::SortKey::Author
                            : (item == ItemRecent ? library::SortKey::Recent : library::SortKey::Title);
}

// Small triangle: up for ascending (A to Z, oldest first), down for descending.
void drawDirectionArrow(const GfxRenderer& renderer, const int centerX, const int centerY, const bool descending) {
  for (int row = 0; row <= kArrowHalfWidth; ++row) {
    const int half = descending ? kArrowHalfWidth - row : row;
    renderer.fillRect(centerX - half, centerY - kArrowHalfWidth / 2 + row, 2 * half + 1, 1, true);
  }
}

void drawRadio(const GfxRenderer& renderer, const int centerY, const bool active) {
  renderer.drawRoundedRect(kRadioX - kRadioRadius, centerY - kRadioRadius, 2 * kRadioRadius, 2 * kRadioRadius, 2,
                           kRadioRadius, true);
  if (active) {
    renderer.fillRoundedRect(kRadioX - 5, centerY - 5, 10, 10, 5, Color::Black);
  }
}
}  // namespace

int rowTop(const int item) {
  if (item <= ItemRefresh) return kCardY + kTitleRowHeight + item * kItemRowHeight;
  return kCardY + kTitleRowHeight + 4 * kItemRowHeight;  // Cancel
}

int rowHeight(const int item) { return item == ItemCancel ? kCancelRowHeight : kItemRowHeight; }

void draw(const GfxRenderer& renderer, const View& view) {
  const int sortKeyItem = static_cast<int>(library::sortKeyOf(view.sortSetting));
  const bool descending = library::sortIsDescending(view.sortSetting);

  // Card: white fill, 2 px frame.
  renderer.fillRoundedRect(kCardX, kCardY, kCardWidth, kCardHeight, kCorner, Color::White);
  renderer.drawRoundedRect(kCardX, kCardY, kCardWidth, kCardHeight, kFrame, kCorner, true);

  // Title row.
  PiccoText::drawLineAt(renderer, kFontRow, kCardX + 28, kCardY + kTitleRowHeight / 2, tr(STR_PICCO_SORT_BY), true,
                        EpdFontFamily::BOLD);

  for (int item = 0; item < ItemCount; ++item) {
    const int top = rowTop(item);
    const int height = rowHeight(item);
    const int centerY = top + height / 2;
    renderer.fillRect(kCardX + kFrame, top, kCardWidth - 2 * kFrame, 1, true);  // separator above the row
    if (item == view.selected) {
      renderer.drawRect(kCardX + kFrame + 4, top + 4, kCardWidth - 2 * kFrame - 8, height - 8, 2, true);
    }
    if (item == ItemCancel) {
      PiccoText::drawCenteredAt(renderer, kFontRow, kCardX + kCardWidth / 2, centerY, keyLabel(item), true,
                                EpdFontFamily::BOLD);
      continue;
    }
    if (item == ItemRefresh) {
      PiccoText::drawLineAt(renderer, kFontRow, kLabelX, centerY, keyLabel(item));
      continue;
    }
    const bool active = item == sortKeyItem;
    drawRadio(renderer, centerY, active);
    PiccoText::drawLineAt(renderer, kFontRow, kLabelX, centerY, keyLabel(item), true,
                          active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    if (active) {
      const char* detail = directionLabel(keyOfItem(item), descending);
      const int detailWidth = renderer.getTextWidth(kFontDetail, detail);
      const int right = kCardX + kCardWidth - kDetailRightInset;
      const int arrowCenterX = right - kArrowHalfWidth;
      PiccoText::drawLineAt(renderer, kFontDetail, arrowCenterX - kArrowHalfWidth - 10 - detailWidth, centerY, detail);
      drawDirectionArrow(renderer, arrowCenterX, centerY, descending);
    }
  }
}

int itemAt(const int x, const int y) {
  if (x < kCardX || x >= kCardX + kCardWidth || y < kCardY || y >= kCardY + kCardHeight) return kOutsideCard;
  for (int item = 0; item < ItemCount; ++item) {
    if (y >= rowTop(item) && y < rowTop(item) + rowHeight(item)) return item;
  }
  return kOnCardNoItem;
}

}  // namespace PiccoSortMenu
