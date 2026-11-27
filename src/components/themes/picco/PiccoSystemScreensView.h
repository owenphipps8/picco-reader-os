#pragma once

#include <GfxRenderer.h>

#include <string>

// Picco sleep pill, low battery screen and USB Drive screen (design/screenshots/28_sleep.png, 29_lowbat.png,
// 30_usb.png). Constants are measured from the mockups and checked by test/test_picco_system_screens.py.
namespace PiccoSystemScreensView {

// Sleeping pill, top right over the cover.
constexpr int kPillLeft = 220;
constexpr int kPillTop = 42;
constexpr int kPillWidth = 220;
constexpr int kPillHeight = 46;
constexpr int kPillTextCenterX = 330;
constexpr int kPillTextCenterY = 65;

// Low battery.
constexpr int kBatteryLeft = 155;
constexpr int kBatteryTop = 256;
constexpr int kBatteryWidth = 155;
constexpr int kBatteryHeight = 96;
constexpr int kBatteryBorder = 8;
constexpr int kBatteryRadius = 12;
constexpr int kTerminalLeft = 310;
constexpr int kTerminalTop = 288;
constexpr int kTerminalWidth = 11;
constexpr int kTerminalHeight = 32;
constexpr int kBarLeft = 175;
constexpr int kBarTop = 276;
constexpr int kBarWidth = 14;
constexpr int kBarHeight = 56;
constexpr int kMarkLeft = 236;
constexpr int kMarkTop = 282;
constexpr int kMarkWidth = 8;
constexpr int kMarkHeight = 32;
constexpr int kDotTop = 319;
constexpr int kDotHeight = 9;
constexpr int kLowTitleCenterY = 401;
constexpr int kLowLine1CenterY = 444;
constexpr int kLowLine2CenterY = 476;
constexpr int kFooterRuleY = 717;
constexpr int kFooterRuleLeft = 30;
constexpr int kFooterRuleRight = 449;
constexpr int kFooterCenterY = 746;

// USB Drive.
constexpr int kPlugLeft = 202;
constexpr int kPlugTop = 230;
constexpr int kPlugWidth = 76;
constexpr int kPlugHeight = 90;
constexpr int kPlugBorder = 8;
constexpr int kUsbTitleCenterY = 418;
constexpr int kUsbLine1CenterY = 463;
constexpr int kUsbLine2CenterY = 491;
constexpr int kButtonLeft = 30;
constexpr int kButtonTop = 710;
constexpr int kButtonWidth = 420;
constexpr int kButtonHeight = 60;
constexpr int kButtonBorder = 2;
constexpr int kButtonRadius = 10;
constexpr int kButtonTextCenterY = 740;

constexpr int kScreenWidth = 480;

// The pill is white on black. Safe to call in any render mode (it draws with plain fills and text).
void drawSleepPill(const GfxRenderer& renderer, const char* text);

struct LowBatteryText {
  std::string title;  // "Battery Low (5%)"
  std::string line1;
  std::string line2;
  std::string footer;
};
// Draws everything below the status strip; the caller draws the strip.
void drawLowBattery(const GfxRenderer& renderer, const LowBatteryText& text);

struct UsbText {
  std::string title;
  std::string line1;
  std::string line2;  // may be empty
  std::string button;
  bool showButton = false;
};
void drawUsb(const GfxRenderer& renderer, const UsbText& text);
bool usbButtonHit(int x, int y);

}  // namespace PiccoSystemScreensView
