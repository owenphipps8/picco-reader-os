#pragma once

#include <GfxRenderer.h>

#include <string>
#include <vector>

#include "components/themes/BaseTheme.h"

// Picco Library grid (design/screenshots/03_library.png, design/prototype.html R.library): a tab strip, a 3x3 cover
// grid with a progress bar and title under each cover, and a paging footer. Constants are measured from the mockup and
// checked against it by test/test_picco_library.py. Series stacks (a front cover, two offset outlines behind it and an
// "N Books" badge) are drawn on the Series tab; the expanded series view (04_series_Oz.png) is a later phase.
namespace PiccoLibrary {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;

// Tab strip under the 88 px status + header band.
constexpr int kTabCount = 4;
constexpr int kTabBandTop = 90;
constexpr int kTabRuleY = 139;
constexpr int kTabPillY = 98;
constexpr int kTabPillHeight = 33;
constexpr int kTabStartX = 10;
constexpr int kTabPadX = 14;
constexpr int kTabGap = 6;

// Grid: row 1 starts at the band bottom plus the CSS padding, rows are 198 px apart.
constexpr int kColumns = 3;
constexpr int kRows = 3;
constexpr int kPageSize = kColumns * kRows;
constexpr int kFirstColumnX = 36;
constexpr int kColumnPitch = 152;
constexpr int kFirstRowY = 156;
constexpr int kRowPitch = 198;
constexpr int kCoverWidth = 104;
constexpr int kCoverHeight = 146;  // also the cover thumb generation height
constexpr int kCoverFrame = 2;
constexpr int kBarGap = 6;
constexpr int kBarWidth = 118;
constexpr int kBarHeight = 8;
constexpr int kBarBorder = 2;
constexpr int kLabelCenterBelowBar = 14;
constexpr int kLabelMaxWidth = 146;
constexpr int kSelectGap = 3;

// Series stack (prototype .stack): a smaller front cover centered in the cover slot, two outlines offset up and to the
// right behind it, and a pill badge hanging off its top right corner.
constexpr int kStackWidth = 98;
constexpr int kStackHeight = 138;  // also the thumb generation height for stack covers
constexpr int kStackLayers = 2;
constexpr int kStackOffset = 6;
constexpr int kBadgeHeight = 24;
constexpr int kBadgeRightOverhang = 18;
constexpr int kBadgeTopOverhang = 14;
constexpr int kBadgePadX = 7;

// Header icons: search at the right edge (mockup 03_library.png) and the options icon (sort and refresh) beside it.
constexpr int kHeaderIconCenterY = 60;
constexpr int kSearchCenterX = 447;
constexpr int kSearchIconSize = 28;
constexpr int kOptionsCenterX = 402;
constexpr int kOptionsCenterY = kHeaderIconCenterY;
constexpr int kOptionsIconWidth = 22;
constexpr int kHeaderIconTapSize = 44;
constexpr int kOptionsTapSize = kHeaderIconTapSize;

// Footer.
constexpr int kFooterRuleY = 750;
constexpr int kFooterCenterY = 776;
constexpr int kArrowLeftX = 31;
constexpr int kArrowRightX = 449;
constexpr int kArrowHalfHeight = 10;
constexpr int kArrowDepth = 10;
constexpr int kFooterTapWidth = 120;

struct Cell {
  std::string title;
  std::string thumbPath;  // empty draws the placeholder
  int progress = -1;      // saved percentage, -1 unknown; for a stack, the percentage of its books that are finished
  int stackCount = 0;     // books in the series when this cell is a stack, 0 for a single book (title is the series)
};

struct View {
  int activeTab = 0;
  const std::vector<Cell>* cells = nullptr;  // at most kPageSize, left to right then down
  int selected = -1;                          // index within cells, -1 none
  int page = 0;                               // zero based
  int pageCount = 1;
  const char* message = nullptr;  // centered instead of the grid (empty library, tab not built yet)
};

// Everything below the header band.
void draw(const GfxRenderer& renderer, const View& view);

// Pieces other Picco screens reuse. The footer is the rule, both arrows and "page / pages".
void drawFooter(const GfxRenderer& renderer, int page, int pageCount);
// A 2 px framed cover of exactly width x height with the thumbnail inside, or the placeholder when it is missing.
void drawCoverImage(const GfxRenderer& renderer, const std::string& thumbPath, int x, int y, int width, int height);

// Geometry shared by drawing and touch.
Rect tabRect(const GfxRenderer& renderer, int tab);
Rect coverRect(int cellIndex);
// Front cover of a series stack inside the cover slot of `cellIndex`.
Rect stackFrontRect(int cellIndex);
// Pill badge of a series stack ("6 Books"); width depends on the text.
Rect stackBadgeRect(const GfxRenderer& renderer, int cellIndex, int count);

// Hit tests. All return -1 (or None) when the point is on nothing.
int tabAt(const GfxRenderer& renderer, int x, int y);
int cellAt(int x, int y, int cellCount);
// The header options icon (opens the sort and refresh sheet).
Rect optionsRect();
bool optionsAt(int x, int y);
bool searchAt(int x, int y);
enum class FooterHit { None, Prev, Next };
FooterHit footerAt(int x, int y);

}  // namespace PiccoLibrary
