#include <QuickSettingsCore.h>

#include <cstdio>
#include <cstdlib>

using namespace quicksettings;
static int fails = 0;
#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      std::printf("FAIL line %d: %s\n", __LINE__, #c);    \
      ++fails;                                            \
    }                                                     \
  } while (0)

int main() {
  // DND disables every tile except itself.
  for (int t = 0; t < kTileCount; ++t) {
    CHECK(!tileDisabled(t, false));
    CHECK(tileDisabled(t, true) == (t != kDnd));
  }
  // Wi-Fi: saved value survives DND; the effective state does not.
  CHECK(wifiUsable(true, false));
  CHECK(!wifiUsable(true, true));
  CHECK(!wifiUsable(false, false));
  CHECK(tileFilled(kWifi, true, false, false));
  CHECK(!tileFilled(kWifi, true, false, true));
  CHECK(tileFilled(kBluetooth, false, true, false));
  CHECK(!tileFilled(kBluetooth, false, true, true));
  CHECK(tileFilled(kDnd, false, false, true));
  CHECK(!tileFilled(kSync, true, true, false));
  // Mode and refresh interval round trip; every stored value maps to a mode.
  for (int r = 0; r < 6; ++r) CHECK(modeFor(r) == (r <= 1 ? kModeQuality : kModeFast));
  CHECK(modeFor(refreshFor(kModeFast)) == kModeFast);
  CHECK(modeFor(refreshFor(kModeQuality)) == kModeQuality);
  // Slider mapping: ends, middle, and value -> x -> value is stable for every value.
  CHECK(knobX(0, 78, 398) == 78);
  CHECK(knobX(100, 78, 398) == 398);
  CHECK(knobX(70, 78, 398) == 302);
  CHECK(knobX(-5, 78, 398) == 78 && knobX(140, 78, 398) == 398);
  CHECK(valueAt(10, 78, 398) == 0 && valueAt(500, 78, 398) == 100);
  for (int v = 0; v <= 100; ++v) CHECK(valueAt(knobX(v, 78, 398), 78, 398) == v);
  for (int x = 78; x < 398; ++x) CHECK(valueAt(x + 1, 78, 398) >= valueAt(x, 78, 398));
  CHECK(valueAt(100, 50, 50) == 0);
  // Warm caption matches the mockup (30% reads "Warm 3").
  CHECK(warmStep(30) == 3 && warmStep(0) == 0 && warmStep(100) == 10 && warmStep(24) == 2 && warmStep(25) == 3);
  CHECK(syncChoiceCount(false) == 1 && syncChoiceCount(true) == 2);
  if (fails == 0) std::printf("quick settings core: ok\n");
  return fails ? 1 : 0;
}
