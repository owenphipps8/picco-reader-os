#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Picco Reader OS design constants. Every value here comes from
// design/DESIGN_SPEC.md section 3 (visual language); test/test_picco_theme.py
// checks them against that file so the spec and the code cannot drift.
namespace PiccoDesign {
constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kStatusBarHeight = 32;     // section 3.4
constexpr int kStatusRuleThickness = 1;  // thin rule under the status bar (visible in every mockup)
constexpr int kHeaderHeight = 56;        // section 3.5
constexpr int kHeaderRuleThickness = 3;  // section 3.3: 3 px ink under screen headers
constexpr int kCornerRadius = 10;        // section 3.3: cards and tiles
constexpr int kBorderThickness = 2;      // section 3.3: cards and buttons
constexpr int kDividerThickness = 1;     // section 3.3: row dividers
constexpr int kPagingFooterHeight = 44;  // section 3.6
constexpr int kEdgeInset = 16;           // status bar and header side inset
}  // namespace PiccoDesign

namespace PiccoMetrics {
// Lyra supplies list, tab, popup and keyboard geometry; Picco overrides what the
// design spec defines. headerHeight is the whole band: status bar plus header.
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.topPadding = 0;
  v.batteryWidth = 41;
  v.batteryHeight = 20;
  v.headerHeight = PiccoDesign::kStatusBarHeight + PiccoDesign::kHeaderHeight;
  v.headerUnderlineSize = PiccoDesign::kHeaderRuleThickness;
  v.headerTitleAlign = 1;  // centered
  v.headerSidePadding = PiccoDesign::kEdgeInset;
  v.listRowRadius = PiccoDesign::kCornerRadius;
  v.popupFrameThickness = PiccoDesign::kBorderThickness;
  v.popupCornerRadius = PiccoDesign::kCornerRadius;
  v.controlRadius = PiccoDesign::kCornerRadius;
  v.sheetRadius = PiccoDesign::kCornerRadius;
  v.capsuleRadius = 255;  // full stadium: pill controls (toggles, segmented controls)
  return v;
}();
}  // namespace PiccoMetrics

// Header of the expanded series screen (design/screenshots/04_series_Oz.png): a taller band than the standard 56 px
// header, with the back link on the left and a right-aligned block on the right: bold title, then a "n of N Read" line
// with a progress bar. Measured from the mockup and checked by test/test_picco_series.py.
namespace PiccoHeader {
constexpr int kSeriesBandHeight = 86;       // below the status bar, including the 3 px rule
constexpr int kSeriesSideInset = 12;        // CSS padding of the band
constexpr int kSeriesTitleCenterOffset = 30;     // title cap center, from the band top
constexpr int kSeriesProgressCenterOffset = 58;  // "n of N Read" and bar center, from the band top
constexpr int kSeriesBarWidth = 150;
constexpr int kSeriesBarHeight = 7;
constexpr int kSeriesBarTextGap = 10;
// `top` is the first row below the status bar. Registers the back link as the header tap target.
void drawSeriesBand(const GfxRenderer& renderer, int top, const char* title, const char* progressText,
                    int progressPercent);
}  // namespace PiccoHeader

class PiccoTheme : public LyraTheme {
 public:
  // Status bar (32 px) above a 56 px header with a back link, bold centered
  // title and 3 px rule. Replaces the FreeInkUI header, which cannot place the
  // Wi-Fi icon or draw the battery percentage inside its glyph.
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                  bool backButton = true) const override;
  // Wi-Fi icon left, time centered, battery with the percentage inside right.
  void drawStatusStrip(const GfxRenderer& renderer, Rect rect) const;
};
