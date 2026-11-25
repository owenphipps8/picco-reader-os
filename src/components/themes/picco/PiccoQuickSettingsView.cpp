#include "PiccoQuickSettingsView.h"

#include <QuickSettingsCore.h>

#include <cmath>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoQuickSettingsView {

namespace {

constexpr int kFontLabel = PICCO_UI_17_FONT_ID;
constexpr int kFontSeg = PICCO_UI_17_FONT_ID;
constexpr float kPi = 3.14159265f;

int tileLeft(const int tile) { return kTileLeft0 + kTilePitch * tile; }

void disc(const GfxRenderer& r, const int cx, const int cy, const int radius, const bool black) {
  r.fillRoundedRect(cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, radius, black ? Color::Black : Color::White);
}

// Arc from a0 to a1 degrees (0 = right, 90 = down, screen coordinates) as short segments.
void arc(const GfxRenderer& r, const int cx, const int cy, const int radius, const int a0, const int a1, const int w,
         const bool black) {
  int px = cx + static_cast<int>(std::lround(radius * std::cos(a0 * kPi / 180.0f)));
  int py = cy + static_cast<int>(std::lround(radius * std::sin(a0 * kPi / 180.0f)));
  for (int a = a0 + 8; a <= a1 + 7; a += 8) {
    const int ang = a > a1 ? a1 : a;
    const int x = cx + static_cast<int>(std::lround(radius * std::cos(ang * kPi / 180.0f)));
    const int y = cy + static_cast<int>(std::lround(radius * std::sin(ang * kPi / 180.0f)));
    r.drawLine(px, py, x, y, w, black);
    px = x;
    py = y;
  }
}

void headAt(const GfxRenderer& r, const int x, const int y, const int dx, const int dy, const bool black) {
  // Small triangle at (x, y) pointing along (dx, dy).
  const int xs[3] = {x + dx * 4, x - dy * 4 - dx * 3, x + dy * 4 - dx * 3};
  const int ys[3] = {y + dy * 4, y + dx * 4 - dy * 3, y - dx * 4 - dy * 3};
  r.fillPolygon(xs, ys, 3, black);
}

void drawWifiGlyph(const GfxRenderer& r, const int cx, const int cy, const bool black) {
  for (int i = 0; i < 3; ++i) arc(r, cx, cy + 14, 10 + 9 * i, 227, 313, 3, black);
  disc(r, cx, cy + 14, 3, black);
}

void drawBluetoothGlyph(const GfxRenderer& r, const int cx, const int cy, const bool black) {
  r.drawLine(cx, cy - 15, cx, cy + 15, 2, black);
  r.drawLine(cx, cy - 15, cx + 9, cy - 6, 2, black);
  r.drawLine(cx + 9, cy - 6, cx - 9, cy + 8, 2, black);
  r.drawLine(cx, cy + 15, cx + 9, cy + 6, 2, black);
  r.drawLine(cx + 9, cy + 6, cx - 9, cy - 8, 2, black);
}

void drawMoonGlyph(const GfxRenderer& r, const int cx, const int cy, const bool black) {
  disc(r, cx - 1, cy, 14, black);
  disc(r, cx + 7, cy - 5, 11, !black);
}

void drawSyncGlyph(const GfxRenderer& r, const int cx, const int cy, const bool black) {
  arc(r, cx, cy, 13, 200, 340, 3, black);
  arc(r, cx, cy, 13, 20, 160, 3, black);
  headAt(r, cx + 12, cy - 5, 1, 1, black);
  headAt(r, cx - 12, cy + 5, -1, -1, black);
}

void drawTile(const GfxRenderer& r, const int tile, const bool filled, const bool dim, const char* label) {
  const int left = tileLeft(tile);
  const int cx = left + kTileSize / 2;
  const int cy = kTileTop + kTileSize / 2;
  const bool ink = !filled;  // glyph colour
  r.drawRoundedRect(left, kTileTop, kTileSize, kTileSize, kTileBorder, kTileSize / 2, true);
  if (filled) r.fillRoundedRect(left, kTileTop, kTileSize, kTileSize, kTileSize / 2, Color::Black);
  switch (tile) {
    case quicksettings::kWifi:
      drawWifiGlyph(r, cx, cy, ink);
      break;
    case quicksettings::kBluetooth:
      drawBluetoothGlyph(r, cx, cy, ink);
      break;
    case quicksettings::kDnd:
      drawMoonGlyph(r, cx, cy, ink);
      break;
    default:
      drawSyncGlyph(r, cx, cy, ink);
      break;
  }
  if (dim) {
    // A disabled tile reads as faded: a light dither over the glyph.
    r.fillRectDither(left + 6, kTileTop + 6, kTileSize - 12, kTileSize - 12, Color::LightGray,
                     GfxRenderer::DitherMode::PreserveInk);
  }
  PiccoText::drawCenteredAt(r, kFontLabel, cx, kTileLabelCenterY, label, true);
}

void drawSun(const GfxRenderer& r, const int cx, const int cy, const int radius, const bool filled) {
  if (filled) {
    disc(r, cx, cy, radius, true);
  } else {
    r.drawRoundedRect(cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, 2, radius, true);
  }
  for (int i = 0; i < 8; ++i) {
    const float a = i * kPi / 4.0f;
    const int x0 = cx + static_cast<int>(std::lround((radius + 3) * std::cos(a)));
    const int y0 = cy + static_cast<int>(std::lround((radius + 3) * std::sin(a)));
    const int x1 = cx + static_cast<int>(std::lround((radius + 6) * std::cos(a)));
    const int y1 = cy + static_cast<int>(std::lround((radius + 6) * std::sin(a)));
    r.drawLine(x0, y0, x1, y1, 2, true);
  }
}

void drawThermometer(const GfxRenderer& r, const int cx, const int cy) {
  r.drawRoundedRect(cx - 3, cy - 12, 7, 18, 2, 3, true);
  disc(r, cx, cy + 8, 5, true);
  r.fillRect(cx - 1, cy - 3, 3, 12, true);
}

void drawHalfDisc(const GfxRenderer& r, const int cx, const int cy, const int radius) {
  r.drawRoundedRect(cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, 2, radius, true);
  for (int dy = -radius + 2; dy <= radius - 2; ++dy) {
    const int hw = static_cast<int>(std::lround(std::sqrt(static_cast<float>(radius * radius - dy * dy))));
    r.drawLine(cx, cy + dy, cx + hw - 1, cy + dy, 1, true);
  }
}

void drawSlider(const GfxRenderer& r, const int centerY, const int value, const bool active) {
  const int knob = quicksettings::knobX(value, kTravelLeft, kTravelRight);
  const int top = centerY - kTrackHeight / 2;
  r.drawRoundedRect(kTrackLeft, top, kTrackRight - kTrackLeft, kTrackHeight, 1, kTrackHeight / 2, true);
  if (active) r.fillRoundedRect(kTrackLeft, top, knob - kTrackLeft, kTrackHeight, kTrackHeight / 2, Color::Black);
  const int k = knob - kKnobSize / 2;
  r.fillRoundedRect(k, centerY - kKnobSize / 2, kKnobSize, kKnobSize, kKnobSize / 2, Color::White);
  r.drawRoundedRect(k, centerY - kKnobSize / 2, kKnobSize, kKnobSize, kKnobBorder, kKnobSize / 2, true);
}

void drawRefreshGlyph(const GfxRenderer& r, const int cx, const int cy) {
  arc(r, cx, cy, 11, 330, 560, 3, true);
  headAt(r, cx + 9, cy - 8, 1, 0, true);
}

}  // namespace

void draw(const GfxRenderer& r, const View& v) {
  // Panel body and frame.
  const int pw = kPanelRight - kPanelLeft + 1;
  const int ph = kPanelBottom - kPanelTop + 1;
  r.fillRoundedRect(kPanelLeft, kPanelTop, pw, ph, kPanelRadius, Color::White);
  // The close bar is a light dither inside the bottom corners.
  r.fillRoundedRect(kPanelLeft, kBarRuleY + 1, pw, kPanelBottom - kBarRuleY, kPanelRadius, false, false, true, true,
                    Color::LightGray);
  r.drawRoundedRect(kPanelLeft, kPanelTop, pw, ph, kPanelBorder, kPanelRadius, true);
  r.drawLine(kPanelLeft + 1, kBarRuleY, kPanelRight - 1, kBarRuleY, 1, true);
  r.drawLine(kChevronCenterX - 9, kChevronCenterY - 4, kChevronCenterX, kChevronCenterY + 4, 3, true);
  r.drawLine(kChevronCenterX, kChevronCenterY + 4, kChevronCenterX + 9, kChevronCenterY - 4, 3, true);

  // Tiles.
  drawTile(r, quicksettings::kWifi, v.wifiOn, v.tilesDisabled, v.wifiLabel.c_str());
  drawTile(r, quicksettings::kBluetooth, v.bluetoothOn, v.tilesDisabled || !v.bluetoothAvailable,
           v.bluetoothLabel.c_str());
  drawTile(r, quicksettings::kDnd, v.dndOn, false, v.dndLabel.c_str());
  drawTile(r, quicksettings::kSync, false, v.tilesDisabled, v.syncLabel.c_str());

  // Brightness.
  drawSun(r, kIconLeftCenterX, kBrightnessCenterY, 5, false);
  drawSun(r, kIconRightCenterX, kBrightnessCenterY, 8, true);
  drawSlider(r, kBrightnessCenterY, v.brightness, v.lightPresent && v.lightOn);
  const int bw = r.getTextWidth(kFontLabel, v.brightnessPercent.c_str());
  PiccoText::drawCenteredAt(r, kFontLabel, (kTrackLeft + kTrackRight) / 2 - 20, kBrightnessCaptionY,
                            v.brightnessCaption.c_str(), true);
  PiccoText::drawLineAt(r, kFontLabel, kCaptionRight - bw, kBrightnessCaptionY, v.brightnessPercent.c_str(), true);

  // Warmth.
  drawThermometer(r, kIconLeftCenterX, kWarmthCenterY);
  drawHalfDisc(r, kIconRightCenterX, kWarmthCenterY, 11);
  drawSlider(r, kWarmthCenterY, v.warmth, v.hasWarmth);
  const int ww = r.getTextWidth(kFontLabel, v.warmthPercent.c_str());
  PiccoText::drawCenteredAt(r, kFontLabel, (kTrackLeft + kTrackRight) / 2 - 20, kWarmthCaptionY,
                            v.warmthCaption.c_str(), true);
  PiccoText::drawLineAt(r, kFontLabel, kCaptionRight - ww, kWarmthCaptionY, v.warmthPercent.c_str(), true);

  // E-Ink Mode.
  r.drawRoundedRect(kSegLeft, kSegTop, kSegWidth, kSegHeight, 2, kSegHeight / 2, true);
  const bool fast = v.mode == 0;
  if (fast) {
    r.fillRoundedRect(kSegLeft, kSegTop, kSegSplit - kSegLeft, kSegHeight, kSegHeight / 2, Color::Black);
  } else {
    r.fillRoundedRect(kSegSplit, kSegTop, kSegLeft + kSegWidth - kSegSplit, kSegHeight, kSegHeight / 2, Color::Black);
  }
  const int segCy = kSegTop + kSegHeight / 2;
  PiccoText::drawCenteredAt(r, kFontSeg, (kSegLeft + kSegSplit) / 2, segCy, v.fastLabel.c_str(), !fast,
                            fast ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  PiccoText::drawCenteredAt(r, kFontSeg, (kSegSplit + kSegLeft + kSegWidth) / 2, segCy, v.qualityLabel.c_str(), fast,
                            fast ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
  PiccoText::drawCenteredAt(r, kFontLabel, kSegLabelCenterX, kBottomLabelCenterY, v.modeLabel.c_str(), true);

  // Screen Refresh.
  r.drawRoundedRect(kRefreshLeft, kRefreshTop, kRefreshSize, kRefreshSize, 2, kRefreshSize / 2, true);
  drawRefreshGlyph(r, kRefreshLeft + kRefreshSize / 2, kRefreshTop + kRefreshSize / 2);
  PiccoText::drawCenteredAt(r, kFontLabel, kRefreshLabelCenterX, kBottomLabelCenterY, v.refreshLabel.c_str(), true);
}

bool inBrightnessRow(const int y) { return y >= kBrightnessCenterY - kSliderHitHalfHeight && y <= kBrightnessCenterY + 20; }
bool inWarmthRow(const int y) { return y >= kWarmthCenterY - 20 && y <= kWarmthCenterY + 20; }

HitResult hitTest(const int x, const int y) {
  HitResult res;
  if (y < kPanelTop || y > kPanelBottom || x < kPanelLeft || x > kPanelRight) {
    res.hit = Hit::Outside;
    return res;
  }
  if (y > kBarRuleY) {
    res.hit = Hit::Close;
    return res;
  }
  if (y >= kTileTop - 4 && y < kTileLabelCenterY + 14) {
    for (int t = 0; t < quicksettings::kTileCount; ++t) {
      if (x >= tileLeft(t) - 12 && x < tileLeft(t) + kTileSize + 12) {
        res.hit = Hit::Tile;
        res.index = t;
        return res;
      }
    }
    return res;
  }
  if (inBrightnessRow(y)) {
    res.hit = Hit::Brightness;
    res.sliderX = x;
    return res;
  }
  if (inWarmthRow(y)) {
    res.hit = Hit::Warmth;
    res.sliderX = x;
    return res;
  }
  if (y >= kSegTop - 6 && y < kBottomLabelCenterY + 14) {
    if (x >= kSegLeft && x < kSegLeft + kSegWidth) {
      res.hit = Hit::Mode;
      res.index = x < kSegSplit ? 0 : 1;
      return res;
    }
    if (x >= kRefreshLeft - 14 && x < kRefreshLeft + kRefreshSize + 14) {
      res.hit = Hit::Refresh;
      return res;
    }
  }
  return res;
}

}  // namespace PiccoQuickSettingsView
