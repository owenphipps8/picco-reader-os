#include "PiccoQuickSettingsActivity.h"

#include <BlePageTurner.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalFrontlight.h>
#include <I18n.h>
#include <KOReaderCredentialStore.h>
#include <QuickSettingsCore.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/settings/ClockSyncActivity.h"
#include "components/themes/picco/PiccoTheme.h"
#include "components/UITheme.h"
#include "util/SlideSwitch.h"

namespace qs = quicksettings;
namespace view = PiccoQuickSettingsView;

namespace {
constexpr uint8_t kMinBrightness = 1;
}

PiccoQuickSettingsActivity::PiccoQuickSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("PiccoQuickSettings", renderer, mappedInput) {}

void PiccoQuickSettingsActivity::onEnter() {
  Activity::onEnter();
  if (Frontlight.present()) {
    brightness = std::max<uint8_t>(kMinBrightness, Frontlight.brightness());
    warmth = Frontlight.warmth();
    lightOn = Frontlight.isOn();
  } else {
    brightness = SETTINGS.frontlightBrightness;
    warmth = SETTINGS.frontlightWarmth;
  }
  requestUpdate(true);
}

void PiccoQuickSettingsActivity::onExit() {
  persistLight();
  Activity::onExit();
}

// brightness and warmth always match SETTINGS at entry, so only a real change is written. lightOn can differ from the
// saved preference (a wake with restore off), so it is saved only after the user touched it here.
void PiccoQuickSettingsActivity::persistLight() {
  if (!Frontlight.present()) return;
  const bool changed = SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
                       (lightTouched && SETTINGS.frontlightOn != (lightOn ? 1 : 0));
  if (!changed) return;
  SETTINGS.frontlightBrightness = brightness;
  SETTINGS.frontlightWarmth = warmth;
  if (lightTouched) SETTINGS.frontlightOn = lightOn ? 1 : 0;
  SETTINGS.saveToFile();
}

void PiccoQuickSettingsActivity::close() { finish(); }

bool PiccoQuickSettingsActivity::handleHomeGesture() {
  if (popup.isActive()) return true;
  close();
  return true;
}

view::View PiccoQuickSettingsActivity::buildView() const {
  view::View v;
  const bool dnd = SETTINGS.dnd != 0;
  v.dndOn = dnd;
  v.tilesDisabled = dnd;
  v.wifiOn = qs::tileFilled(qs::kWifi, SETTINGS.wifiAllowed != 0, SETTINGS.ble.enabled != 0, dnd);
  v.bluetoothAvailable = bleturner::status().compiledIn;
  v.bluetoothOn = v.bluetoothAvailable && qs::tileFilled(qs::kBluetooth, true, SETTINGS.ble.enabled != 0, dnd);
  v.lightPresent = Frontlight.present();
  v.lightOn = lightOn;
  v.hasWarmth = Frontlight.hasColorTemperature();
  v.brightness = brightness;
  v.warmth = warmth;
  v.mode = qs::modeFor(SETTINGS.refreshFrequency);
  char buf[48];
  v.brightnessCaption = lightOn || !Frontlight.present() ? tr(STR_BRIGHTNESS) : tr(STR_PICCO_QS_BRIGHTNESS_OFF);
  std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(brightness));
  v.brightnessPercent = buf;
  std::snprintf(buf, sizeof(buf), tr(STR_PICCO_QS_WARMTH), qs::warmStep(warmth));
  v.warmthCaption = buf;
  std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(warmth));
  v.warmthPercent = buf;
  v.wifiLabel = tr(STR_PICCO_QS_WIFI);
  v.bluetoothLabel = tr(STR_PICCO_QS_BLUETOOTH);
  v.dndLabel = tr(STR_PICCO_QS_DND);
  v.syncLabel = tr(STR_PICCO_QS_SYNC);
  v.modeLabel = tr(STR_PICCO_QS_EINK_MODE);
  v.fastLabel = tr(STR_PICCO_QS_FAST);
  v.qualityLabel = tr(STR_PICCO_QS_QUALITY);
  v.refreshLabel = tr(STR_PICCO_QS_REFRESH);
  return v;
}

void PiccoQuickSettingsActivity::toggleWifi() {
  SETTINGS.wifiAllowed = SETTINGS.wifiAllowed ? 0 : 1;
  if (!SETTINGS.wifiAllowed && WiFi.getMode() != WIFI_MODE_NULL) WiFi.mode(WIFI_OFF);
  SETTINGS.saveToFile();
  requestUpdate();
}

void PiccoQuickSettingsActivity::toggleBluetooth() {
  if (!bleturner::status().compiledIn) return;
  SETTINGS.ble.enabled = SETTINGS.ble.enabled ? 0 : 1;
  // tick() reconnects on an eligible screen once it is back on.
  if (!SETTINGS.ble.enabled) bleturner::switchOff();
  SETTINGS.saveToFile();
  requestUpdate();
}

// Do Not Disturb never changes the saved Wi-Fi or Bluetooth choice; it only holds both down while it is on.
void PiccoQuickSettingsActivity::toggleDnd() {
  SETTINGS.dnd = SETTINGS.dnd ? 0 : 1;
  if (SETTINGS.dnd) {
    if (WiFi.getMode() != WIFI_MODE_NULL) WiFi.mode(WIFI_OFF);
    if (bleturner::status().compiledIn) bleturner::switchOff();
  }
  SETTINGS.saveToFile();
  requestUpdate();
}

void PiccoQuickSettingsActivity::openSyncChooser() {
  static char sleepLabel[40];
  const bool koreader = KOREADER_STORE.hasCredentials();
  std::snprintf(sleepLabel, sizeof(sleepLabel), "%s",
                KOREADER_STORE.getSyncOnSleep() ? tr(STR_PICCO_QS_SYNC_SLEEP_ON) : tr(STR_PICCO_QS_SYNC_SLEEP_OFF));
  static const char* options[2];
  options[qs::kSyncClock] = tr(STR_CLOCK_SYNC_NOW);
  options[qs::kSyncKoreader] = sleepLabel;
  popup.show(tr(STR_PICCO_QS_SYNC), options, qs::syncChoiceCount(koreader), 0, [this](const int choice) {
    if (choice == qs::kSyncClock) {
      startActivityForResult(std::make_unique<ClockSyncActivity>(renderer, mappedInput),
                             [this](const ActivityResult&) { requestUpdate(); });
    } else if (choice == qs::kSyncKoreader) {
      KOREADER_STORE.setSyncOnSleep(!KOREADER_STORE.getSyncOnSleep());
      KOREADER_STORE.saveToFile();
      requestUpdate();
    }
  });
  requestUpdate();
}

void PiccoQuickSettingsActivity::tapTile(const int tile) {
  const bool dnd = SETTINGS.dnd != 0;
  if (qs::tileDisabled(tile, dnd)) return;
  haptic_feedback::touchAction();
  switch (tile) {
    case qs::kWifi:
      toggleWifi();
      break;
    case qs::kBluetooth:
      toggleBluetooth();
      break;
    case qs::kDnd:
      toggleDnd();
      break;
    default:
      openSyncChooser();
      break;
  }
}

void PiccoQuickSettingsActivity::setMode(const int mode) {
  if (qs::modeFor(SETTINGS.refreshFrequency) == mode) return;
  haptic_feedback::touchAction();
  SETTINGS.refreshFrequency = static_cast<uint8_t>(qs::refreshFor(mode));
  SETTINGS.saveToFile();
  requestUpdate();
}

void PiccoQuickSettingsActivity::dragSlider(const int row, const int x) {
  if (!Frontlight.present()) return;
  const int value = qs::valueAt(x, view::kTravelLeft, view::kTravelRight);
  if (row == 1) {
    const uint8_t next = static_cast<uint8_t>(std::max<int>(kMinBrightness, value));
    if (next == brightness && lightOn) return;
    brightness = next;
    Frontlight.setBrightness(brightness);
    if (!lightOn && !slideSwitchOwnsLight()) {
      lightOn = true;
      lightTouched = true;
      Frontlight.setOn(true);
    }
  } else {
    if (!Frontlight.hasColorTemperature() || value == warmth) return;
    warmth = static_cast<uint8_t>(value);
    Frontlight.setWarmth(warmth);
  }
  requestUpdate();
}

void PiccoQuickSettingsActivity::loop() {
  if (popup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  if (dragRow != 0) {
    int x = 0;
    int y = 0;
    if (mappedInput.isScreenTouchHeld(x, y)) {
      dragSlider(dragRow, x);
      return;
    }
    if (mappedInput.wasScreenTouchReleased() || !mappedInput.isScreenTouchHeld(x, y)) {
      dragRow = 0;
      persistLight();
      requestUpdate();
    }
    return;
  }
  if (!shown) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up) {
    close();
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTouchPressed(x, y)) {
    const auto hit = view::hitTest(x, y);
    if (hit.hit == view::Hit::Brightness || hit.hit == view::Hit::Warmth) {
      dragRow = hit.hit == view::Hit::Brightness ? 1 : 2;
      dragSlider(dragRow, x);
      return;
    }
  }
  if (!mappedInput.wasScreenTapped(x, y)) return;
  const auto hit = view::hitTest(x, y);
  switch (hit.hit) {
    case view::Hit::Outside:
    case view::Hit::Close:
      close();
      return;
    case view::Hit::Tile:
      tapTile(hit.index);
      return;
    case view::Hit::Mode:
      setMode(hit.index);
      return;
    case view::Hit::Refresh:
      haptic_feedback::touchAction();
      // Close first: the repaint of the screen underneath carries the full-refresh waveform.
      renderer.promoteNextRefresh(HalDisplay::FULL_REFRESH);
      close();
      return;
    default:
      return;
  }
}

void PiccoQuickSettingsActivity::render(RenderLock&&) {
  if (popup.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, 0, view::kScreenWidth, PiccoDesign::kStatusBarHeight}, nullptr);
  view::draw(renderer, buildView());
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  shown = true;
}
