#pragma once

#include <GfxRenderer.h>

#include <string>
#include <vector>

#include "components/themes/BaseTheme.h"

// Picco reader panel (design/screenshots/23_ov_panel.png): a bottom sheet with Font, Layout and Theme tabs, over the
// bottom bar (Back, Home, Undo). Constants are measured from the mockup and checked by test/test_picco_reader_panel.py.
namespace PiccoReaderPanelView {

constexpr int kScreenWidth = 480;

constexpr int kSheetLeft = 8;
constexpr int kSheetRight = 471;  // last ink column
constexpr int kSheetTop = 410;
constexpr int kSheetBottom = 741;  // last ink row
constexpr int kSheetBorder = 2;
constexpr int kSheetRadius = 22;
constexpr int kHandleLeft = 212;
constexpr int kHandleWidth = 56;
constexpr int kHandleTop = 424;
constexpr int kHandleHeight = 4;

constexpr int kTabTop = 438;
constexpr int kTabHeight = 37;
constexpr int kTabBorder = 2;
constexpr int kTabLeft[3] = {82, 178, 293};
constexpr int kTabWidth[3] = {84, 103, 106};

constexpr int kRuleY = 487;
constexpr int kRuleLeft = 28;
constexpr int kRuleRight = 451;

constexpr int kLabelLeft = 29;
constexpr int kContentRight = 451;

// Font tab.
constexpr int kChipTop = 504;
constexpr int kChipHeight = 31;
constexpr int kChipPadX = 14;
constexpr int kChipGap = 10;
constexpr int kChipRowPitch = 37;
constexpr int kChipsMaxWidth = 310;
constexpr int kTypefaceLabelCenterY = 520;
constexpr int kStepTop = 580;
constexpr int kStepHeight = 42;
constexpr int kMinusLeft = 253;
constexpr int kMinusWidth = 46;
constexpr int kPlusLeft = 401;
constexpr int kPlusWidth = 51;
constexpr int kStepCenterY = 601;
constexpr int kValueCenterX = 350;
constexpr int kNoteCenterY1 = 704;
constexpr int kNoteCenterY2 = 719;

// Segmented rows (Font tab line spacing, then the Layout rows).
constexpr int kSegHeight = 35;
constexpr int kSegPadX = 12;
constexpr int kSegBorder = 2;
constexpr int kFontSegCenterY = 659;    // line spacing
constexpr int kLayoutRowCenterY = 520;  // first Layout row
constexpr int kLayoutRowPitch = 58;

// Theme tab rows sit on the Layout row grid: Page Mode, Show Header, Show Progress Bar, Refresh Interval.
constexpr int kToggleWidth = 52;
constexpr int kToggleHeight = 28;
constexpr int kToggleBorder = 2;
constexpr int kRefreshChipHeight = 31;
constexpr int kRefreshChipPadX = 14;
constexpr int kThemeRowCount = 4;

constexpr int kBarRuleY = 744;
constexpr int kBarIconCenterY = 772;
constexpr int kBackCenterX = 78;
constexpr int kHomeCenterX = 240;
constexpr int kUndoCenterX = 400;

constexpr int kTabCount = 3;

// One labelled segmented control.
struct Segmented {
  std::string label;
  std::vector<std::string> options;
  int selected = -1;  // -1 none
};

struct View {
  int activeTab = 0;
  // Font tab.
  std::vector<std::string> chips;  // typeface chips, then the More chip
  int selectedChip = -1;
  std::string sizeText;  // "18 pt"
  bool canShrink = true;
  bool canGrow = true;
  Segmented lineSpacing;
  // Layout tab.
  std::vector<Segmented> layoutRows;
  // Theme tab.
  Segmented pageMode;
  std::string headerLabel;
  std::string barLabel;
  std::string refreshLabel;
  std::string refreshText;  // "Every 15 pages"
  bool headerOn = false;
  bool barOn = false;
  // Any tab.
  bool undoEnabled = false;
};

void draw(const GfxRenderer& renderer, const View& view);

enum class Hit { None, Outside, Tab, Chip, Shrink, Grow, Segment, Toggle, Refresh, Back, Home, Undo };
struct HitResult {
  Hit hit = Hit::None;
  int index = -1;   // tab, chip, segmented row, or toggle (0 header, 1 progress bar)
  int option = -1;  // segment within the row
};

struct ChipRect {
  int x, y, width;
};
// Chips wrap in rows at most kChipsMaxWidth wide, each row right-aligned.
std::vector<ChipRect> chipRects(const GfxRenderer& renderer, const std::vector<std::string>& chips);
// Segment rectangles of a right-aligned segmented control centered on centerY.
std::vector<Rect> segmentRects(const GfxRenderer& renderer, const Segmented& row, int centerY);
int segmentedCenterY(int activeTab, int rowIndex);
Rect toggleRect(int centerY);
Rect refreshChipRect(const GfxRenderer& renderer, const std::string& text);

HitResult hitTest(const GfxRenderer& renderer, const View& view, int x, int y);

}  // namespace PiccoReaderPanelView
