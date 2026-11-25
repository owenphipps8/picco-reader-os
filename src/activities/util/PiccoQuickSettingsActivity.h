#pragma once

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/themes/picco/PiccoQuickSettingsView.h"

// Quick Settings pull-down of the Picco theme (design/screenshots/22_ov_quick.png). Opened by a tap on the status
// strip of the top-level screens. Wi-Fi, Bluetooth, DND, Sync, frontlight, E-Ink mode and a full refresh.
class PiccoQuickSettingsActivity final : public Activity {
 public:
  PiccoQuickSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;

 private:
  PiccoQuickSettingsView::View buildView() const;
  void tapTile(int tile);
  void toggleWifi();
  void toggleBluetooth();
  void toggleDnd();
  void openSyncChooser();
  void setMode(int mode);
  void dragSlider(int row, int x);
  void persistLight();
  void close();

  uint8_t brightness = 60;
  uint8_t warmth = 50;
  bool lightOn = false;
  bool lightChanged = false;
  bool lightTouched = false;
  int dragRow = 0;  // 0 none, 1 brightness, 2 warmth
  bool shown = false;  // the opening tap is ignored until the first frame is up
  OptionPopup popup;
};
