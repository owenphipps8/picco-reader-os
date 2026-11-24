#include "PiccoTheme.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <WiFi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "CrossPointSettings.h"
#include "I18n.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "PiccoText.h"
#include "fontIds.h"

namespace {

// Label for the back link: where Back actually goes. Top-level screens are opened by replacement, so the activity
// stack is empty and Back returns to Home. A pushed sub-screen names its parent when the parent is in the table;
// anything unlisted falls back to the generic label.
const char* backLabelFor() {
  const Activity* parent = activityManager.parentActivity();
  if (parent == nullptr) {
    return tr(STR_HOME_SHORTCUT);
  }
  const std::string& name = parent->getName();
  if (name == "Settings" || name == "SettingsList") return tr(STR_SETTINGS_TITLE);
  if (name == "Library") return tr(STR_LIBRARY);
  if (name == "FileBrowser") return tr(STR_BROWSE_FILES);
  if (name == "PluginCatalog") return tr(STR_PLUGINS);
  if (name == "Home") return tr(STR_HOME_SHORTCUT);
  return tr(STR_BACK_LABEL);
}

// Top of a text line that puts the ink of capital letters in the vertical middle
// of [areaTop, areaTop + areaHeight). Same ink-centering BaseTheme uses for the
// battery icon, so text and icons share one optical centre.
int inkCenteredTop(const GfxRenderer& renderer, const int fontId, const int areaTop, const int areaHeight) {
  const auto it = renderer.getFontMap().find(fontId);
  if (it != renderer.getFontMap().end()) {
    if (const auto glyph = it->second.getGlyph('H', EpdFontFamily::REGULAR)) {
      const int inkTop = renderer.getFontAscenderSize(fontId) - static_cast<int>(glyph->top);
      return areaTop + (areaHeight - static_cast<int>(glyph->height)) / 2 - inkTop;
    }
  }
  return areaTop + (areaHeight - renderer.getLineHeight(fontId)) / 2;
}

// Original Wi-Fi glyph: a dot and three arcs inside a 90 degree cone. (cx, cy) is the dot centre.
void drawWifiGlyph(const GfxRenderer& renderer, const int cx, const int cy) {
  constexpr float kRings[] = {6.0f, 10.0f, 14.0f};
  for (int dy = -15; dy <= 3; ++dy) {
    for (int dx = -11; dx <= 11; ++dx) {
      const float dist = std::sqrt(static_cast<float>(dx * dx + dy * dy));
      bool on = dist <= 2.3f;
      if (!on && dy <= 0 && -dy >= std::abs(dx)) {
        for (const float ring : kRings) {
          if (std::fabs(dist - ring) <= 1.1f) {
            on = true;
            break;
          }
        }
      }
      if (on) renderer.drawPixel(cx + dx, cy + dy);
    }
  }
}

// Original charging bolt, drawn in ink over the battery body.
void drawBoltGlyph(const GfxRenderer& renderer, const int cx, const int top, const int height) {
  const int mid = top + height / 2;
  renderer.drawLine(cx + 3, top, cx - 3, mid, 2, true);
  renderer.drawLine(cx - 3, mid, cx + 3, mid, 2, true);
  renderer.drawLine(cx + 3, mid, cx - 3, top + height, 2, true);
}

}  // namespace

void PiccoTheme::drawStatusStrip(const GfxRenderer& renderer, const Rect rect) const {
  using namespace PiccoDesign;
  const int bandHeight = std::min(rect.height, kStatusBarHeight);
  const int left = rect.x + kEdgeInset;
  const int right = rect.x + rect.width - kEdgeInset;

  // Wi-Fi: shown only while connected. DND strike-through arrives with the DND feature.
  if (WiFi.status() == WL_CONNECTED) {
    drawWifiGlyph(renderer, left + 11, rect.y + bandHeight / 2 + 7);
  }

  // Time, centered on the screen. Hidden when the board has no RTC.
  static char clockText[12];
  if (halClock.isAvailable() && halClock.formatTime(clockText, sizeof(clockText), SETTINGS.clockFormat == 1)) {
    const int textWidth = renderer.getTextWidth(PICCO_UI_17_FONT_ID, clockText);
    const int textX = rect.x + (rect.width - textWidth) / 2;
    renderer.drawText(PICCO_UI_17_FONT_ID, textX, inkCenteredTop(renderer, PICCO_UI_17_FONT_ID, rect.y, bandHeight),
                      clockText);
  }

  // Battery: outlined body with a nub, light-gray level fill, percentage inside (bolt while charging).
  const ThemeMetrics& m = PiccoMetrics::values;
  constexpr int kNubWidth = 3;
  const int bodyWidth = m.batteryWidth - kNubWidth;
  const int bodyHeight = m.batteryHeight;
  const int bodyX = right - m.batteryWidth;
  const int bodyY = rect.y + (bandHeight - bodyHeight) / 2;
  const uint16_t percentage = std::min<uint16_t>(powerManager.getBatteryPercentage(), 100);
  const bool charging = gpio.isUsbConnected();

  const int fillMaxWidth = bodyWidth - 2 * kBorderThickness;
  const int fillWidth = std::max(1, percentage * fillMaxWidth / 100);
  renderer.fillRectDither(bodyX + kBorderThickness, bodyY + kBorderThickness, fillWidth,
                          bodyHeight - 2 * kBorderThickness, Color::LightGray);
  renderer.drawRoundedRect(bodyX, bodyY, bodyWidth, bodyHeight, kBorderThickness, 4, true);
  renderer.fillRect(bodyX + bodyWidth, bodyY + bodyHeight / 2 - 4, kNubWidth, 8);

  if (charging) {
    drawBoltGlyph(renderer, bodyX + bodyWidth / 2, bodyY + 4, bodyHeight - 8);
  } else if (SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_ALWAYS) {
    char percentText[6];
    snprintf(percentText, sizeof(percentText), "%u", static_cast<unsigned>(percentage));
    const int textWidth = renderer.getTextWidth(PICCO_UI_15_FONT_ID, percentText, EpdFontFamily::BOLD);
    renderer.drawText(PICCO_UI_15_FONT_ID, bodyX + (bodyWidth - textWidth) / 2,
                      inkCenteredTop(renderer, PICCO_UI_15_FONT_ID, bodyY, bodyHeight), percentText, true,
                      EpdFontFamily::BOLD);
  }

  // Thin rule under the status bar.
  renderer.fillRect(rect.x, rect.y + bandHeight - kStatusRuleThickness, rect.width, kStatusRuleThickness);
}

void PiccoTheme::drawHeader(const GfxRenderer& renderer, const Rect rect, const char* title, const char* subtitle,
                            const bool backButton) const {
  using namespace PiccoDesign;
  drawStatusStrip(renderer, Rect{rect.x, rect.y, rect.width, kStatusBarHeight});

  // Short bands (the Home screen) carry only the status bar; the Picco Home draws its own heading.
  const int headerTop = rect.y + kStatusBarHeight;
  const int headerHeight = std::min(rect.height - kStatusBarHeight, kHeaderHeight);
  if (title == nullptr || rect.height < PiccoMetrics::values.headerHeight) {
    HeaderBackTapTarget::clear();
    return;
  }
  const int contentHeight = headerHeight - kHeaderRuleThickness;  // area above the rule

  // Back link: chevron plus label, leading the band on touch boards.
  int leadingReserve = kEdgeInset;
  if (backButton && gpio.hasTouch()) {
    const char* backLabel = backLabelFor();
    const int chevronX = rect.x + kEdgeInset + 2;
    const int centerY = headerTop + contentHeight / 2;
    renderer.drawLine(chevronX + 9, centerY - 10, chevronX, centerY, 3, true);
    renderer.drawLine(chevronX, centerY, chevronX + 9, centerY + 10, 3, true);
    const int labelX = chevronX + 9 + 12;
    renderer.drawText(PICCO_UI_20_FONT_ID, labelX, inkCenteredTop(renderer, PICCO_UI_20_FONT_ID, headerTop, contentHeight),
                      backLabel);
    const int labelRight = labelX + renderer.getTextWidth(PICCO_UI_20_FONT_ID, backLabel);
    leadingReserve = labelRight - rect.x + kEdgeInset;
    HeaderBackTapTarget::set(rect.x, headerTop, leadingReserve, contentHeight);
  } else {
    HeaderBackTapTarget::clear();
  }

  // Secondary text on the right edge.
  int trailingReserve = kEdgeInset;
  if (subtitle != nullptr && subtitle[0] != '\0') {
    const int width = renderer.getTextWidth(PICCO_UI_17_FONT_ID, subtitle);
    renderer.drawText(PICCO_UI_17_FONT_ID, rect.x + rect.width - kEdgeInset - width,
                      inkCenteredTop(renderer, PICCO_UI_17_FONT_ID, headerTop, contentHeight), subtitle);
    trailingReserve = kEdgeInset + width + kEdgeInset;
  }

  // Title: bold 26 px, centered on the band, truncated clear of both sides.
  const int sideReserve = std::max(leadingReserve, trailingReserve);
  const int maxTitleWidth = rect.width - 2 * sideReserve;
  const std::string fitted = renderer.truncatedText(PICCO_UI_26_FONT_ID, title, maxTitleWidth, EpdFontFamily::BOLD);
  const int titleWidth = renderer.getTextWidth(PICCO_UI_26_FONT_ID, fitted.c_str(), EpdFontFamily::BOLD);
  renderer.drawText(PICCO_UI_26_FONT_ID, rect.x + (rect.width - titleWidth) / 2,
                    inkCenteredTop(renderer, PICCO_UI_26_FONT_ID, headerTop, contentHeight), fitted.c_str(), true,
                    EpdFontFamily::BOLD);

  // 3 px ink rule closing the header.
  renderer.fillRect(rect.x, headerTop + headerHeight - kHeaderRuleThickness, rect.width, kHeaderRuleThickness);
}

namespace PiccoHeader {

void drawSeriesBand(const GfxRenderer& renderer, const int top, const char* title, const char* progressText,
                    const int progressPercent) {
  using namespace PiccoDesign;
  const int contentHeight = kSeriesBandHeight - kHeaderRuleThickness;
  const int screenWidth = renderer.getScreenWidth();

  // Back link, same glyph and label as the standard header, centered in the taller band.
  int leadingReserve = kEdgeInset;
  if (gpio.hasTouch()) {
    const char* backLabel = backLabelFor();
    const int chevronX = kEdgeInset + 2;
    const int centerY = top + contentHeight / 2;
    renderer.drawLine(chevronX + 9, centerY - 10, chevronX, centerY, 3, true);
    renderer.drawLine(chevronX, centerY, chevronX + 9, centerY + 10, 3, true);
    const int labelX = chevronX + 9 + 12;
    renderer.drawText(PICCO_UI_20_FONT_ID, labelX, inkCenteredTop(renderer, PICCO_UI_20_FONT_ID, top, contentHeight),
                      backLabel);
    leadingReserve = labelX + renderer.getTextWidth(PICCO_UI_20_FONT_ID, backLabel) + kEdgeInset;
    HeaderBackTapTarget::set(0, top, leadingReserve, contentHeight);
  } else {
    HeaderBackTapTarget::clear();
  }

  const int right = screenWidth - kSeriesSideInset;
  const std::string fitted =
      renderer.truncatedText(PICCO_UI_26_FONT_ID, title, std::max(0, right - leadingReserve), EpdFontFamily::BOLD);
  const int titleWidth = renderer.getTextWidth(PICCO_UI_26_FONT_ID, fitted.c_str(), EpdFontFamily::BOLD);
  PiccoText::drawLineAt(renderer, PICCO_UI_26_FONT_ID, right - titleWidth, top + kSeriesTitleCenterOffset,
                        fitted.c_str(), true, EpdFontFamily::BOLD);

  // "2 of 6 Read" then the bar, both ending at the right inset.
  const int barX = right - kSeriesBarWidth;
  const int barY = top + kSeriesProgressCenterOffset - kSeriesBarHeight / 2;
  renderer.drawRoundedRect(barX, barY, kSeriesBarWidth, kSeriesBarHeight, 2, kSeriesBarHeight / 2, true);
  if (progressPercent > 0) {
    const int inner = kSeriesBarWidth - 4;
    renderer.fillRect(barX + 2, barY + 2, std::max(1, inner * std::min(progressPercent, 100) / 100),
                      kSeriesBarHeight - 4, true);
  }
  if (progressText != nullptr) {
    const int textWidth = renderer.getTextWidth(PICCO_UI_17_FONT_ID, progressText);
    PiccoText::drawLineAt(renderer, PICCO_UI_17_FONT_ID, barX - kSeriesBarTextGap - textWidth,
                          top + kSeriesProgressCenterOffset, progressText);
  }

  renderer.fillRect(0, top + kSeriesBandHeight - kHeaderRuleThickness, screenWidth, kHeaderRuleThickness);
}

}  // namespace PiccoHeader
