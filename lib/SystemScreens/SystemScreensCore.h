#pragma once

#include <cstdint>

// Pure integer rules for the Picco sleep, low battery and USB screens (design/screenshots/28_sleep.png, 29_lowbat.png,
// 30_usb.png). No device calls, so the host test can exercise every rule.
namespace systemscreens {

// Low battery: 5% or below, not on USB power, and the level must stay that low for kLowStreakNeeded readings in a row
// (a single bad ADC sample must not shut the reader down). Any reading above the threshold, or USB power, resets it.
constexpr int kLowBatteryPercent = 5;
constexpr int kLowStreakNeeded = 3;
constexpr unsigned long kLowCheckIntervalMs = 5000;

constexpr bool isLow(const int percent, const bool usbConnected) { return !usbConnected && percent <= kLowBatteryPercent; }

constexpr int nextLowStreak(const int streak, const int percent, const bool usbConnected) {
  return isLow(percent, usbConnected) ? streak + 1 : 0;
}

constexpr bool shouldShutDown(const int streak) { return streak >= kLowStreakNeeded; }

// USB Drive screen states, mapped from the storage layer by the activity.
enum UsbScreen { kUsbPreparing = 0, kUsbWaiting = 1, kUsbConnected = 2, kUsbError = 3 };

// The Disconnect & Return button (and Back or Confirm) is offered while waiting for the host and while connected.
constexpr bool usbButtonVisible(const int screen) { return screen == kUsbWaiting || screen == kUsbConnected; }

// The percent shown in the title is clamped to 0..100.
constexpr int shownPercent(const int percent) { return percent < 0 ? 0 : (percent > 100 ? 100 : percent); }

}  // namespace systemscreens
