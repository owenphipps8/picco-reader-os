#include "PiccoSystemScreensView.h"

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoSystemScreensView {

namespace {
constexpr int kFontTitle = PICCO_UI_26_FONT_ID;
constexpr int kFontBody = PICCO_UI_20_FONT_ID;
constexpr int kFontSmall = PICCO_UI_15_FONT_ID;
constexpr int kCenterX = kScreenWidth / 2;
}  // namespace

void drawSleepPill(const GfxRenderer& r, const char* text) {
  r.fillRoundedRect(kPillLeft, kPillTop, kPillWidth, kPillHeight, kPillHeight / 2, Color::Black);
  PiccoText::drawCenteredAt(r, kFontSmall, kPillTextCenterX, kPillTextCenterY, text, false);
}

void drawLowBattery(const GfxRenderer& r, const LowBatteryText& t) {
  r.drawRoundedRect(kBatteryLeft, kBatteryTop, kBatteryWidth, kBatteryHeight, kBatteryBorder, kBatteryRadius, true);
  r.fillRoundedRect(kTerminalLeft, kTerminalTop, kTerminalWidth, kTerminalHeight, 3, Color::Black);
  r.fillRect(kBarLeft, kBarTop, kBarWidth, kBarHeight, true);
  r.fillRect(kMarkLeft, kMarkTop, kMarkWidth, kMarkHeight, true);
  r.fillRect(kMarkLeft, kDotTop, kMarkWidth, kDotHeight, true);
  PiccoText::drawCenteredAt(r, kFontTitle, kCenterX, kLowTitleCenterY, t.title.c_str(), true, EpdFontFamily::BOLD);
  PiccoText::drawCenteredAt(r, kFontBody, kCenterX, kLowLine1CenterY, t.line1.c_str(), true);
  PiccoText::drawCenteredAt(r, kFontBody, kCenterX, kLowLine2CenterY, t.line2.c_str(), true);
  r.fillRect(kFooterRuleLeft, kFooterRuleY, kFooterRuleRight - kFooterRuleLeft + 1, 1, true);
  PiccoText::drawCenteredAt(r, kFontSmall, kCenterX, kFooterCenterY, t.footer.c_str(), true);
}

void drawUsb(const GfxRenderer& r, const UsbText& t) {
  // Plug head, its socket shelf and two contacts, then the cable with its elbow.
  r.drawRoundedRect(kPlugLeft, kPlugTop, kPlugWidth, kPlugHeight, kPlugBorder, 14, true);
  r.fillRect(kPlugLeft + kPlugBorder, 262, kPlugWidth - 2 * kPlugBorder, 8, true);
  r.fillRect(224, 242, 10, 14, true);
  r.fillRect(246, 242, 10, 14, true);
  r.fillRect(237, kPlugTop + kPlugHeight, 8, 30, true);
  r.fillRoundedRect(237, 340, 18, 18, 9, Color::Black);
  r.fillRect(245, 349, 37, 9, true);
  PiccoText::drawCenteredAt(r, kFontTitle, kCenterX, kUsbTitleCenterY, t.title.c_str(), true, EpdFontFamily::BOLD);
  PiccoText::drawCenteredAt(r, kFontBody, kCenterX, kUsbLine1CenterY, t.line1.c_str(), true);
  if (!t.line2.empty()) PiccoText::drawCenteredAt(r, kFontBody, kCenterX, kUsbLine2CenterY, t.line2.c_str(), true);
  if (t.showButton) {
    r.drawRoundedRect(kButtonLeft, kButtonTop, kButtonWidth, kButtonHeight, kButtonBorder, kButtonRadius, true);
    PiccoText::drawCenteredAt(r, kFontBody, kCenterX, kButtonTextCenterY, t.button.c_str(), true);
  }
}

bool usbButtonHit(const int x, const int y) {
  return x >= kButtonLeft && x < kButtonLeft + kButtonWidth && y >= kButtonTop - 8 &&
         y < kButtonTop + kButtonHeight + 8;
}

}  // namespace PiccoSystemScreensView
