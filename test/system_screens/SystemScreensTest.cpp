#include <SystemScreensCore.h>

#include <cstdio>

using namespace systemscreens;
static int fails = 0;
#define CHECK(c)                                       \
  do {                                                 \
    if (!(c)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #c); \
      ++fails;                                         \
    }                                                  \
  } while (0)

int main() {
  // Threshold: 5% is low, 6% is not; USB power is never low.
  CHECK(isLow(5, false) && isLow(0, false) && !isLow(6, false));
  CHECK(!isLow(3, true));
  // A streak builds only on consecutive low readings and resets on any good one.
  int s = 0;
  s = nextLowStreak(s, 4, false);
  s = nextLowStreak(s, 4, false);
  CHECK(!shouldShutDown(s));
  s = nextLowStreak(s, 9, false);
  CHECK(s == 0);
  for (int i = 0; i < kLowStreakNeeded - 1; ++i) s = nextLowStreak(s, 5, false);
  CHECK(!shouldShutDown(s));
  s = nextLowStreak(s, 5, false);
  CHECK(shouldShutDown(s));
  // Plugging in the charger cancels a pending shutdown.
  CHECK(nextLowStreak(2, 5, true) == 0);
  // The whole sweep: only readings 0..5 off USB ever shut down.
  for (int p = 0; p <= 100; ++p) {
    int streak = 0;
    for (int i = 0; i < kLowStreakNeeded; ++i) streak = nextLowStreak(streak, p, false);
    CHECK(shouldShutDown(streak) == (p <= 5));
  }
  CHECK(usbButtonVisible(kUsbWaiting) && usbButtonVisible(kUsbConnected));
  CHECK(!usbButtonVisible(kUsbPreparing) && !usbButtonVisible(kUsbError));
  CHECK(shownPercent(-4) == 0 && shownPercent(5) == 5 && shownPercent(140) == 100);
  if (fails == 0) std::printf("system screens core: ok\n");
  return fails ? 1 : 0;
}
