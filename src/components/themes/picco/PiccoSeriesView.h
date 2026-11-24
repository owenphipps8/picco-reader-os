#pragma once

#include <GfxRenderer.h>

#include <string>
#include <vector>

#include "components/themes/BaseTheme.h"

// Expanded series screen (design/screenshots/04_series_Oz.png): the Picco header band with the series name and how many
// books are read, then a 3 x 2 grid of larger covers. Each cover carries a "#n" badge top left and a status strip at the
// bottom (Read 100%, a percentage, or Unread), with the title under it. A paging footer appears only when the series
// has more than one page of books. Constants are measured from the mockup and checked by test/test_picco_series.py.
namespace PiccoSeriesView {

constexpr int kScreenWidth = 480;
constexpr int kStatusBarHeight = 32;
constexpr int kBandHeight = 86;  // header band below the status bar, rule included
constexpr int kGridTop = kStatusBarHeight + kBandHeight;

constexpr int kColumns = 3;
constexpr int kRows = 2;
constexpr int kPageSize = kColumns * kRows;
constexpr int kSidePadding = 10;
constexpr int kFirstColumnX = 18;  // cover left edge in column 1: padding plus half the column slack
constexpr int kFirstRowY = 140;  // band bottom plus the 22 px CSS padding
constexpr int kRowPitch = 300;
constexpr int kColumnPitch = 153;  // (480 - 2 * 10) / 3, rounded down
constexpr int kCoverWidth = 138;
constexpr int kCoverHeight = 208;  // also the thumb generation height
constexpr int kCoverFrame = 2;
constexpr int kSelectGap = 3;

constexpr int kBadgeHeight = 24;
constexpr int kBadgePadX = 6;

constexpr int kStripInsetX = 10;  // from the cover's outer left edge
constexpr int kStripWidth = 118;
constexpr int kStripHeight = 20;
constexpr int kStripTop = 178;  // from the cover's outer top edge
constexpr int kStripPadX = 6;

constexpr int kLabelCenterBelowCover = 14;
constexpr int kLabelMaxWidth = 146;

constexpr int kFooterRuleY = 750;
constexpr int kFooterTapWidth = 120;

struct Cell {
  std::string title;
  std::string thumbPath;  // empty draws the placeholder
  std::string number;     // "1", "2.5"; empty when the book has no series number
  int progress = -1;      // saved percentage, -1 unknown (counts as unread)
};

struct View {
  const std::vector<Cell>* cells = nullptr;  // at most kPageSize
  int selected = -1;
  int page = 0;
  int pageCount = 1;
};

// Header band (status bar excluded) plus grid plus footer. The status strip is drawn by the caller.
void draw(const GfxRenderer& renderer, const View& view);

Rect coverRect(int cellIndex);
Rect badgeRect(const GfxRenderer& renderer, int cellIndex, const std::string& number);
Rect stripRect(int cellIndex);
// Index of the cell under (x, y), or -1.
int cellAt(int x, int y, int cellCount);
// Footer tap zones, only meaningful when the series has more than one page.
enum class FooterHit { None, Prev, Next };
FooterHit footerAt(int x, int y);

// "Wonderful Wizard of Oz", not "The Wonderful Wizard of Oz": the mockup drops a leading "The ".
std::string shortTitle(const std::string& title);

}  // namespace PiccoSeriesView
