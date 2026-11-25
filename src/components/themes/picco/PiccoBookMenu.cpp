#include "PiccoBookMenu.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "PiccoLibrary.h"
#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoBookMenu {

namespace {
constexpr int kFontTitle = PICCO_UI_20_FONT_ID;   // mockup 22 px bold
constexpr int kFontAuthor = PICCO_UI_18_FONT_ID;  // mockup 18 px
constexpr int kFontSize = PICCO_UI_17_FONT_ID;    // mockup 16 px
constexpr int kFontRow = PICCO_UI_20_FONT_ID;     // mockup 20 px
constexpr int kFontSub = PICCO_UI_15_FONT_ID;     // mockup 15 px

const char* itemLabel(const Item item, const View& view) {
  switch (item) {
    case ItemInfo:
      return tr(STR_PICCO_BOOK_INFO);
    case ItemMark:
      return view.finished ? tr(STR_PICCO_MARK_UNREAD) : tr(STR_PICCO_MARK_READ);
    case ItemRecents:
      return tr(STR_REMOVE_FROM_RECENTS);
    case ItemDelete:
      return tr(STR_PICCO_DELETE_DEVICE);
    default:
      return tr(STR_CANCEL);
  }
}

// Icons are drawn in a 24 unit box scaled to kIconSize (prototype.html icon paths).
struct IconBox {
  int x;
  int y;
  int px(const int v) const { return x + v * kIconSize / 24; }
  int py(const int v) const { return y + v * kIconSize / 24; }
};

void line(const GfxRenderer& r, const IconBox& b, const int x1, const int y1, const int x2, const int y2) {
  r.drawLine(b.px(x1), b.py(y1), b.px(x2), b.py(y2), 2, true);
}

void drawInfoIcon(const GfxRenderer& r, const IconBox& b) {
  const int radius = 9 * kIconSize / 24;
  r.drawRoundedRect(b.px(12) - radius, b.py(12) - radius, 2 * radius, 2 * radius, 2, radius, true);
  line(r, b, 12, 11, 12, 17);
  r.fillRect(b.px(12) - 1, b.py(7), 3, 3, true);
}

void drawMarkIcon(const GfxRenderer& r, const IconBox& b) {
  // "M3.5 5h6.5l2 2 2-2h6.5v14h-17z" (a page with a notched top) and the check "M8.5 12l2.5 2.5 4.5-4.5".
  line(r, b, 4, 5, 10, 5);
  line(r, b, 10, 5, 12, 7);
  line(r, b, 12, 7, 14, 5);
  line(r, b, 14, 5, 20, 5);
  line(r, b, 20, 5, 20, 19);
  line(r, b, 20, 19, 4, 19);
  line(r, b, 4, 19, 4, 5);
  line(r, b, 9, 12, 11, 15);
  line(r, b, 11, 15, 16, 10);
}

void drawTrashIcon(const GfxRenderer& r, const IconBox& b) {
  // "M4 6h16M9 6V4h6v2M6 6l1 15h10l1-15M10 11l4 4M14 11l-4 4"
  line(r, b, 4, 6, 20, 6);
  line(r, b, 9, 6, 9, 4);
  line(r, b, 9, 4, 15, 4);
  line(r, b, 15, 4, 15, 6);
  line(r, b, 6, 6, 7, 21);
  line(r, b, 7, 21, 17, 21);
  line(r, b, 17, 21, 18, 6);
  line(r, b, 10, 11, 14, 15);
  line(r, b, 14, 11, 10, 15);
}

void drawRecentsIcon(const GfxRenderer& r, const IconBox& b) {
  // A circle with a bar: remove from the list.
  const int radius = 9 * kIconSize / 24;
  r.drawRoundedRect(b.px(12) - radius, b.py(12) - radius, 2 * radius, 2 * radius, 2, radius, true);
  line(r, b, 8, 12, 16, 12);
}

void drawIcon(const GfxRenderer& r, const Item item, const int centerY) {
  const IconBox box{kIconX, centerY - kIconSize / 2};
  switch (item) {
    case ItemInfo:
      drawInfoIcon(r, box);
      break;
    case ItemMark:
      drawMarkIcon(r, box);
      break;
    case ItemRecents:
      drawRecentsIcon(r, box);
      break;
    case ItemDelete:
      drawTrashIcon(r, box);
      break;
    default:
      break;
  }
}
}  // namespace

int itemCount(const bool showRecents) { return showRecents ? 5 : 4; }

Item itemAtIndex(const int index, const bool showRecents) {
  if (index <= ItemMark) return static_cast<Item>(index);
  if (showRecents) return index == 2 ? ItemRecents : (index == 3 ? ItemDelete : ItemCancel);
  return index == 2 ? ItemDelete : ItemCancel;
}

int rowHeightOf(const Item item) {
  if (item == ItemInfo) return kInfoRowHeight;
  if (item == ItemCancel) return kCancelRowHeight;
  return kRowHeight;
}

int cardHeight(const bool showRecents) {
  int h = kFrame + kHeaderHeight + 1 + kFrame;  // frame, header, its rule, frame
  for (int i = 0; i < itemCount(showRecents); ++i) h += rowHeightOf(itemAtIndex(i, showRecents));
  return h;
}

int cardTop(const bool showRecents) { return (kScreenHeight - cardHeight(showRecents)) / 2; }

int rowTop(const int index, const bool showRecents) {
  int y = cardTop(showRecents) + kFrame + kHeaderHeight + 1;  // first row starts under the header rule
  for (int i = 0; i < index; ++i) y += rowHeightOf(itemAtIndex(i, showRecents));
  return y;
}

int hitRow(const int x, const int y, const bool showRecents) {
  const int top = cardTop(showRecents);
  if (x < kCardX || x >= kCardX + kCardWidth || y < top || y >= top + cardHeight(showRecents)) return kOutsideCard;
  for (int i = 0; i < itemCount(showRecents); ++i) {
    const int rowY = rowTop(i, showRecents);
    if (y >= rowY && y < rowY + rowHeightOf(itemAtIndex(i, showRecents))) return i;
  }
  return kOnCardNoItem;
}

void draw(const GfxRenderer& renderer, const View& view) {
  const int top = cardTop(view.showRecents);
  const int height = cardHeight(view.showRecents);
  renderer.fillRoundedRect(kCardX, top, kCardWidth, height, kCorner, Color::White);
  renderer.drawRoundedRect(kCardX, top, kCardWidth, height, kFrame, kCorner, true);

  // Header block.
  const int coverX = kCardX + kFrame + kHeaderPadX;
  const int coverY = top + kFrame + kHeaderPadTop;
  PiccoLibrary::drawCoverImage(renderer, view.thumbPath, coverX, coverY, kCoverWidth, kCoverHeight);
  const int textX = coverX + kCoverWidth + kCoverGap;
  const int textRight = kCardX + kCardWidth - kFrame - kHeaderPadX;
  const int textWidth = textRight - textX;
  const std::string title = renderer.truncatedText(kFontTitle, view.title.c_str(), textWidth, EpdFontFamily::BOLD);
  PiccoText::drawLineAt(renderer, kFontTitle, textX, coverY + 12, title.c_str(), true, EpdFontFamily::BOLD);
  const std::string author = renderer.truncatedText(kFontAuthor, view.author.c_str(), textWidth);
  PiccoText::drawLineAt(renderer, kFontAuthor, textX, coverY + 41, author.c_str());
  char size[48];
  snprintf(size, sizeof(size), tr(STR_PICCO_FILE_SIZE), view.sizeText.c_str());
  PiccoText::drawLineAt(renderer, kFontSize, textX, coverY + 67, size);
  renderer.fillRect(kCardX + kFrame, top + kFrame + kHeaderHeight, kCardWidth - 2 * kFrame, 1, true);

  for (int i = 0; i < itemCount(view.showRecents); ++i) {
    const Item item = itemAtIndex(i, view.showRecents);
    const int rowY = rowTop(i, view.showRecents);
    const int rowH = rowHeightOf(item);
    if (i > 0) renderer.fillRect(kCardX + kFrame, rowY - 1, kCardWidth - 2 * kFrame, 1, true);
    if (i == view.selected) {
      renderer.drawRect(kCardX + kFrame + 4, rowY + 3, kCardWidth - 2 * kFrame - 8, rowH - 7, 2, true);
    }
    const int centerY = rowY + rowH / 2;
    if (item == ItemCancel) {
      PiccoText::drawCenteredAt(renderer, kFontRow, kCardX + kCardWidth / 2, centerY, itemLabel(item, view), true,
                                EpdFontFamily::BOLD);
      continue;
    }
    drawIcon(renderer, item, centerY);
    if (item == ItemInfo) {
      PiccoText::drawLineAt(renderer, kFontRow, kLabelX, rowY + kInfoLine1Offset, itemLabel(item, view));
      PiccoText::drawLineAt(renderer, kFontSub, kLabelX, rowY + kInfoLine2Offset, tr(STR_PICCO_BOOK_INFO_SUB));
    } else {
      PiccoText::drawLineAt(renderer, kFontRow, kLabelX, centerY, itemLabel(item, view));
    }
  }
}

}  // namespace PiccoBookMenu
