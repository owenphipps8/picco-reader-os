#pragma once

#include <GfxRenderer.h>

#include <string>

// Picco book actions card (design/screenshots/26_ov_ctx.png, prototype.html OV.ctx): a cover, title, author and file
// size above Book Info, Mark as Read, Delete from Device and Cancel. Remove from Recents joins the list, between Mark
// and Delete, when the book is in the Recents list. Geometry is measured from the mockup and checked by
// test/test_picco_book_actions.py.
namespace PiccoBookMenu {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;

constexpr int kCardX = 36;
constexpr int kCardWidth = 408;
constexpr int kFrame = 2;
constexpr int kCorner = 12;

// Header block: padding 16 / 18 around a 74 x 104 cover, text 16 px to its right, closed by a 1 px rule.
constexpr int kHeaderPadTop = 16;
constexpr int kHeaderPadX = 18;
constexpr int kCoverWidth = 74;
constexpr int kCoverHeight = 104;  // also the cover thumb generation height
constexpr int kCoverGap = 16;
constexpr int kHeaderHeight = kHeaderPadTop * 2 + kCoverHeight;  // 136, then the rule

// Rows: a 1 px rule above each. Book Info has a second line, Cancel is shorter.
constexpr int kInfoRowHeight = 70;
constexpr int kRowHeight = 59;
constexpr int kCancelRowHeight = 53;
constexpr int kIconSize = 30;
constexpr int kIconX = kCardX + kFrame + kHeaderPadX;  // 56
constexpr int kLabelX = 101;
constexpr int kInfoLine1Offset = 25;  // "Book Info" centre below the row top
constexpr int kInfoLine2Offset = 47;  // "(Metadata & Size)"

enum Item : int { ItemInfo = 0, ItemMark = 1, ItemRecents = 2, ItemDelete = 3, ItemCancel = 4 };

constexpr int kOutsideCard = -1;
constexpr int kOnCardNoItem = -2;

struct View {
  std::string title;
  std::string author;
  std::string sizeText;   // "1.1 MB"
  std::string thumbPath;  // empty draws the placeholder
  bool finished = false;  // shows Mark as Unread
  bool showRecents = false;
  int selected = ItemInfo;
};

void draw(const GfxRenderer& renderer, const View& view);

// Geometry shared by drawing and touch. `showRecents` adds the Remove from Recents row.
int itemCount(bool showRecents);
Item itemAtIndex(int index, bool showRecents);
int cardHeight(bool showRecents);
int cardTop(bool showRecents);
int rowTop(int index, bool showRecents);
int rowHeightOf(Item item);
// Index of the row under a point; kOutsideCard off the card, kOnCardNoItem on its header block.
int hitRow(int x, int y, bool showRecents);

}  // namespace PiccoBookMenu
