#include "PiccoReaderChrome.h"

#include <Arduino.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <ReaderChromeCore.h>

#include <cstdio>

#include "CrossPointSettings.h"
#include "PiccoText.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace PiccoReaderChrome {

namespace {
constexpr int kFont = PICCO_UI_15_FONT_ID;  // mockup 15 px

void drawRibbon(const GfxRenderer& renderer) {
  const int right = renderer.getScreenWidth() - readerchrome::kRibbonRight;
  const int left = right - readerchrome::kRibbonWidth;
  const int mid = (left + right) / 2;
  const int xs[5] = {left, right, right, mid, left};
  const int ys[5] = {0, 0, readerchrome::kRibbonHeight - 1, readerchrome::kRibbonHeight * 72 / 100, readerchrome::kRibbonHeight - 1};
  renderer.fillPolygon(xs, ys, 5, true);
}
}  // namespace

bool active() { return SETTINGS.uiTheme == CrossPointSettings::PICCO; }
bool headerOn() { return active() && SETTINGS.statusBarSpec().showsTitle(); }
bool footerOn() { return active() && SETTINGS.statusBarSpec().showsProgressBar(); }

bool laneVisible() {
  if (!active()) return false;
  const auto sb = SETTINGS.statusBarSpec();
  return sb.showTimeLeft || sb.showChapterPageCount || sb.showBookProgressPercent || sb.showBattery || sb.showsClock();
}

int topMargin(const int existing) {
  return active() ? readerchrome::topMargin(existing, headerOn()) : existing;
}

int bottomMargin(const int existing) {
  return active() ? readerchrome::bottomMargin(existing, footerOn(), laneVisible()) : existing;
}

void drawHeader(const GfxRenderer& renderer, const std::string& leftText, const std::string& rightText,
                const bool bookmarked) {
  using namespace readerchrome;
  const int width = renderer.getScreenWidth();
  if (headerOn()) {
    const int pad = bookmarked ? kRibbonPad : 0;
    const int available = width - 2 * kSideMargin - pad;
    const HeaderWidths w = headerWidths(available, renderer.getTextWidth(kFont, leftText.c_str()),
                                        renderer.getTextWidth(kFont, rightText.c_str()), kTextGap);
    if (w.left > 0) {
      const std::string left = renderer.truncatedText(kFont, leftText.c_str(), w.left);
      PiccoText::drawLineAt(renderer, kFont, kSideMargin, kHeaderCapCenterY, left.c_str());
    }
    if (w.right > 0) {
      const std::string right = renderer.truncatedText(kFont, rightText.c_str(), w.right);
      const int x = width - kSideMargin - pad - renderer.getTextWidth(kFont, right.c_str());
      PiccoText::drawLineAt(renderer, kFont, x, kHeaderCapCenterY, right.c_str());
    }
    renderer.drawLine(kSideMargin, kHeaderRuleY, width - kSideMargin - 1, kHeaderRuleY);
  }
  if (bookmarked) drawRibbon(renderer);
}

namespace {
int paceSeconds = readerchrome::kDefaultSecondsPerPage;
int lastChapter = -1;
int lastPage = -1;
unsigned long lastTurnMs = 0;

// Learns the pace from forward turns of one page within the same chapter, then returns the current pace.
int notePage(const Footer& footer) {
  const unsigned long now = millis();
  if (footer.chapter == lastChapter && footer.page == lastPage + 1) {
    paceSeconds = readerchrome::updatePace(paceSeconds, static_cast<int>((now - lastTurnMs) / 1000UL));
  }
  if (footer.chapter != lastChapter || footer.page != lastPage) {
    lastChapter = footer.chapter;
    lastPage = footer.page;
    lastTurnMs = now;
  }
  return paceSeconds;
}
}  // namespace

void drawFooter(const GfxRenderer& renderer, const Footer& footer) {
  using namespace readerchrome;
  const auto sb = SETTINGS.statusBarSpec();
  const bool bar = footerOn();
  const bool lane = laneVisible();
  const int pace = notePage(footer);  // keep learning the pace even when the text is hidden
  if (!bar && !lane) return;
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int centerY = height - (bar ? kFooterCapCenterFromBottom : kLaneCapCenterFromBottom);
  const int percent = roundedPercent(footer.percentTenths);

  // Left text: time left in the chapter, else the chapter page count, else nothing.
  const int kind = leftTextKind(sb.showTimeLeft, sb.showChapterPageCount);
  if (kind != 0) {
    char leftText[48];
    if (kind == 2) {
      std::snprintf(leftText, sizeof(leftText), tr(STR_PICCO_PAGE_OF), footer.page, footer.pageCount);
    } else {
      const int minutes = minutesLeft(footer.pageCount - footer.page, pace);
      if (minutes <= 0) {
        std::snprintf(leftText, sizeof(leftText), "%s", tr(STR_PICCO_UNDER_MIN_LEFT));
      } else if (minutes >= 60) {
        std::snprintf(leftText, sizeof(leftText), tr(STR_PICCO_HR_MIN_LEFT), minutes / 60, minutes % 60);
      } else {
        std::snprintf(leftText, sizeof(leftText), tr(STR_PICCO_MIN_LEFT), minutes);
      }
    }
    std::string text = leftText;
    if (footer.pageCountEstimated) text += "~";
    PiccoText::drawLineAt(renderer, kFont, kSideMargin, centerY, text.c_str());
  }

  // Right cluster, from the edge inward: percentage, clock, battery.
  int x = width - kSideMargin;
  if (sb.showBookProgressPercent) {
    char percentText[8];
    std::snprintf(percentText, sizeof(percentText), "%d%%", percent);
    x -= renderer.getTextWidth(kFont, percentText);
    PiccoText::drawLineAt(renderer, kFont, x, centerY, percentText);
  }
  if (sb.showsClock() && halClock.isAvailable()) {
    char timeText[9];
    if (halClock.formatTime(timeText, sizeof(timeText), sb.clock12h)) {
      const int w = renderer.getTextWidth(kFont, timeText);
      x -= (x < width - kSideMargin ? kTextGap : 0) + w;
      PiccoText::drawLineAt(renderer, kFont, x, centerY, timeText);
    }
  }
  if (sb.showBattery) {
    const auto& metrics = UITheme::getInstance().getMetrics();
    int batteryWidth = metrics.batteryWidth;
    if (sb.showBatteryPercent) {
      const uint16_t charge = powerManager.getBatteryPercentage();
      char chargeText[8];
      std::snprintf(chargeText, sizeof(chargeText), "%u%%", static_cast<unsigned>(charge));
      batteryWidth += 4 + renderer.getTextWidth(kFont, chargeText);
    }
    x -= (x < width - kSideMargin ? kTextGap : 0) + batteryWidth;
    GUI.drawBatteryLeft(renderer, Rect{x, centerY - metrics.batteryHeight / 2, metrics.batteryWidth, metrics.batteryHeight},
                        sb.showBatteryPercent);
  }

  if (bar) {
    // The bar's bottom edge stays where the mockup puts it; thickness grows it upward.
    const int barH = barHeightFor(sb.progressBarHeightPx / 2 - 1);  // thickness 0..2 from the status bar spec
    const int barX = kSideMargin;
    const int barY = height - (kBarTopFromBottom - kBarHeight) - barH;
    const int barW = width - 2 * kSideMargin;
    renderer.drawRoundedRect(barX, barY, barW, barH, 1, kBarRadius, true);
    const int tenths = sb.progressBarMode == CrossPointSettings::CHAPTER_PROGRESS
                           ? chapterTenths(footer.page, footer.pageCount)
                           : footer.percentTenths;
    const int fill = barFill(barW - 2, roundedPercent(tenths));
    if (fill > 0) renderer.fillRect(barX + 1, barY + 1, fill, barH - 2, true);
  }
}

}  // namespace PiccoReaderChrome
