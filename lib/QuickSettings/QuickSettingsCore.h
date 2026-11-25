#pragma once

#include <cstdint>

// Pure integer core of the Picco Quick Settings panel (design/screenshots/22_ov_quick.png). No device calls here, so
// the host test can exercise every rule.
namespace quicksettings {

constexpr int kTileCount = 4;  // Wi-Fi, Bluetooth, DND, Sync
enum Tile { kWifi = 0, kBluetooth = 1, kDnd = 2, kSync = 3 };

// REFRESH_FREQUENCY values stored by CrossPoint (pages between full refreshes): 1, 5, 10, 15, 30, never.
constexpr int kRefresh5 = 1;
constexpr int kRefresh15 = 3;
constexpr int kModeFast = 0;
constexpr int kModeQuality = 1;

// Do Not Disturb pauses Wi-Fi, Bluetooth and Sync: those tiles are disabled and read as off.
constexpr bool tileDisabled(const int tile, const bool dnd) { return dnd && tile != kDnd; }

// Wi-Fi is usable only when allowed and DND is off. The saved "allowed" value is never changed by DND.
constexpr bool wifiUsable(const bool allowed, const bool dnd) { return allowed && !dnd; }

// A tile is drawn filled when its feature is active. Sync has no on state.
constexpr bool tileFilled(const int tile, const bool wifiAllowedSetting, const bool bluetoothOn, const bool dnd) {
  switch (tile) {
    case kWifi:
      return wifiUsable(wifiAllowedSetting, dnd);
    case kBluetooth:
      return bluetoothOn && !dnd;
    case kDnd:
      return dnd;
    default:
      return false;
  }
}

// E-Ink Mode: Quality refreshes the whole panel often (every 5 pages or sooner); Fast leaves it to the longer interval.
constexpr int modeFor(const int refreshFrequency) { return refreshFrequency <= kRefresh5 ? kModeQuality : kModeFast; }
constexpr int refreshFor(const int mode) { return mode == kModeQuality ? kRefresh5 : kRefresh15; }

// Slider: a value 0..100 maps linearly onto the knob travel [trackLeft, trackRight] (knob centre).
constexpr int knobX(const int value, const int trackLeft, const int trackRight) {
  const int v = value < 0 ? 0 : (value > 100 ? 100 : value);
  return trackLeft + ((trackRight - trackLeft) * v + 50) / 100;
}

constexpr int valueAt(const int x, const int trackLeft, const int trackRight) {
  if (trackRight <= trackLeft) return 0;
  if (x <= trackLeft) return 0;
  if (x >= trackRight) return 100;
  return ((x - trackLeft) * 100 + (trackRight - trackLeft) / 2) / (trackRight - trackLeft);
}

// The warmth caption names a step 0..10 of the 0..100 value ("Warm 3" at 30%), as the prototype does: round(value / 10).
constexpr int warmStep(const int value) {
  const int v = value < 0 ? 0 : (value > 100 ? 100 : value);
  return (v + 5) / 10;
}

// Sync chooser entries, in order. KOReader is listed only when credentials exist.
enum SyncChoice { kSyncClock = 0, kSyncKoreader = 1 };
constexpr int syncChoiceCount(const bool koreaderConfigured) { return koreaderConfigured ? 2 : 1; }

}  // namespace quicksettings
