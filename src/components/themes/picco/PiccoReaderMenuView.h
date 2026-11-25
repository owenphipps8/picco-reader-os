#pragma once

#include <GfxRenderer.h>

#include <string>
#include <vector>

#include "components/themes/BaseTheme.h"

// Picco reader menu (design/screenshots/24_ov_rmenu.png): the book title and counts with the Aa and More buttons, a
// Chapters / Bookmarks / Highlights tab strip with the Add or Remove bookmark button, a list with the book percent at
// the right, a pager footer and the bottom bar (Back, Home, Undo). The status strip is drawn by the caller. Constants
// are measured from the mockup and checked by test/test_picco_reader_menu.py.
namespace PiccoReaderMenuView {

constexpr int kScreenWidth = 480;
constexpr int kSideInset = 20;

constexpr int kTitleCapCenterY = 67;
constexpr int kSubtitleCapCenterY = 99;
constexpr int kButtonTop = 48;
constexpr int kButtonWidth = 52;
constexpr int kButtonHeight = 46;
constexpr int kAaLeft = 408;
constexpr int kMoreLeft = 346;
constexpr int kButtonRadius = 8;

constexpr int kTabPillTop = 128;
constexpr int kTabPillHeight = 35;
constexpr int kTabPadX = 13;
constexpr int kTabBorder = 2;
constexpr int kBookmarkLeft = 338;
constexpr int kBookmarkTop = 124;
constexpr int kBookmarkWidth = 102;
constexpr int kBookmarkHeight = 38;

constexpr int kHeaderRuleY = 177;
constexpr int kRowsTop = 183;
constexpr int kRowPitch = 48;
constexpr int kRowCapCenterY = 207;  // row 0
constexpr int kRowRightInset = 20;
constexpr int kIndentStep = 14;

constexpr int kFooterRuleY = 694;
constexpr int kFooterCenterY = 720;
constexpr int kArrowLeftX = 29;
constexpr int kArrowRightX = 451;
constexpr int kArrowDepth = 8;
constexpr int kArrowHalfHeight = 8;
constexpr int kFooterTapWidth = 120;

constexpr int kBarRuleY = 744;
constexpr int kBarIconCenterY = 772;
constexpr int kBackCenterX = 78;
constexpr int kHomeCenterX = 240;
constexpr int kUndoCenterX = 400;

constexpr int kTabCount = 3;

struct Row {
  std::string label;
  std::string right;  // "13%"
  bool current = false;
  int indent = 0;  // TOC depth below the top level
};

struct View {
  std::string title;
  std::string subtitle;
  int activeTab = 0;
  bool bookmarked = false;  // the Remove button instead of Add
  const std::vector<Row>* rows = nullptr;  // this page's rows, at most 10
  int selected = -1;                       // row on this page, -1 none
  const char* message = nullptr;           // centered instead of the rows
  std::string footerText;
  int page = 0;
  int pageCount = 1;
  bool undoEnabled = false;
};

void draw(const GfxRenderer& renderer, const View& view);

enum class Hit { None, Aa, More, Tab, Bookmark, Row, Prev, Next, Back, Home, Undo };
struct HitResult {
  Hit hit = Hit::None;
  int index = -1;  // tab or row
};

Rect tabRect(const GfxRenderer& renderer, int tab);
Rect pillRect(const GfxRenderer& renderer);
HitResult hitTest(const GfxRenderer& renderer, int x, int y, int rowCount, int pageCount);

}  // namespace PiccoReaderMenuView
