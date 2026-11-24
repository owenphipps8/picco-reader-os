#pragma once

#include <GfxRenderer.h>

#include "fontIds.h"

// Small text helpers shared by the Picco screens.
namespace PiccoText {

// Top of a text line that puts the ink of capital letters on centerY (the same ink centering PiccoTheme uses).
inline int capCenteredTop(const GfxRenderer& renderer, const int fontId, const int centerY) {
  const auto it = renderer.getFontMap().find(fontId);
  if (it != renderer.getFontMap().end()) {
    if (const auto glyph = it->second.getGlyph('H', EpdFontFamily::REGULAR)) {
      const int inkTop = renderer.getFontAscenderSize(fontId) - static_cast<int>(glyph->top);
      const int inkHeight = static_cast<int>(glyph->height);
      return centerY - inkTop - inkHeight / 2;
    }
  }
  return centerY - renderer.getLineHeight(fontId) / 2;
}

inline void drawLineAt(const GfxRenderer& renderer, const int fontId, const int x, const int centerY, const char* text,
                       const bool black = true, const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  renderer.drawText(fontId, x, capCenteredTop(renderer, fontId, centerY), text, black, style);
}

inline void drawCenteredAt(const GfxRenderer& renderer, const int fontId, const int centerX, const int centerY,
                           const char* text, const bool black = true,
                           const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getTextWidth(fontId, text, style);
  drawLineAt(renderer, fontId, centerX - width / 2, centerY, text, black, style);
}

}  // namespace PiccoText
