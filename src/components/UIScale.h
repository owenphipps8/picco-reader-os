#pragma once
#include "CrossPointSettings.h"
#include "fontIds.h"

// FreeInkUI font slots. Row heights, header height, and touch sizes are not
// chosen here: FreeInkApp derives all metric tokens from the body font's line
// height (themeTokensForLineHeight). One fixed tier for every board — the
// user-facing UI-scale setting was removed.
struct UIScaleSpec {
  int smallFontId;
  int bodyFontId;
  int titleFontId;
};

inline UIScaleSpec uiScaleSpec() {
  UIScaleSpec spec{};
  if (SETTINGS.uiTheme == CrossPointSettings::UI_THEME::PICCO) {
    // Spec 3.2: row secondary 17, row label 20, screen title 26 (Roboto, exact pixels).
    spec.smallFontId = PICCO_UI_17_FONT_ID;
    spec.bodyFontId = PICCO_UI_20_FONT_ID;
    spec.titleFontId = PICCO_UI_26_FONT_ID;
    return spec;
  }
  spec.smallFontId = UI_10_FONT_ID;
  spec.bodyFontId = UI_12_FONT_ID;
  // Titles use the UI font, not a reader font: fui headers draw book and
  // directory titles, and the built-in Ubuntu UI fonts cover Hebrew (plus the
  // size-matched SD CJK fallback) where the NotoSans reader subsets do not.
  // Same font develop's drawHeader used, so script coverage matches develop.
  spec.titleFontId = UI_12_FONT_ID;
  return spec;
}
