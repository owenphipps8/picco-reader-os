#pragma once

#include <GfxRenderer.h>

#include <cstdint>

// Picco Library options sheet: a centered card in the style of the book context menu (design/screenshots/26_ov_ctx.png:
// 2 px frame, rounded corners, hairline row separators, bold centered Cancel). There is no mockup for this sheet, so it
// reuses that card. Rows: the three sort keys (the active one shows its direction), Refresh Library, Cancel.
namespace PiccoSortMenu {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;

constexpr int kCardX = 36;
constexpr int kCardWidth = 408;
constexpr int kFrame = 2;
constexpr int kCorner = 18;
constexpr int kTitleRowHeight = 56;
constexpr int kItemRowHeight = 64;
constexpr int kCancelRowHeight = 56;

enum Item : int { ItemTitle = 0, ItemAuthor = 1, ItemRecent = 2, ItemRefresh = 3, ItemCancel = 4, ItemCount = 5 };

constexpr int kCardHeight = kTitleRowHeight + 4 * kItemRowHeight + kCancelRowHeight;
constexpr int kCardY = (kScreenHeight - kCardHeight) / 2;

// Hit results besides an item index.
constexpr int kOutsideCard = -1;
constexpr int kOnCardNoItem = -2;

struct View {
  uint8_t sortSetting = 2;  // library::SortOrder value of the current sort
  int selected = ItemTitle;  // keyboard or button focus
};

void draw(const GfxRenderer& renderer, const View& view);

// Row geometry shared by drawing and touch.
int rowTop(int item);
int rowHeight(int item);
// Item under a point, kOutsideCard when off the card, kOnCardNoItem on its title row.
int itemAt(int x, int y);

}  // namespace PiccoSortMenu
