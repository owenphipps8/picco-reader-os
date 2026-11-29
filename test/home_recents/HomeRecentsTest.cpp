#include <HomeRecentsCore.h>

#include <cstdio>

using namespace homerecents;
static int fails = 0;
#define CHECK(c)                                       \
  do {                                                 \
    if (!(c)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #c); \
      ++fails;                                         \
    }                                                  \
  } while (0)

int main() {
  // Three 128 px covers across the 444 px row leave two 30 px gaps and end exactly on the row's right edge.
  CHECK(kColumnGap == 30 && kColumnStep == 158);
  CHECK(coverX(0) == 18 && coverX(1) == 176 && coverX(2) == 334);
  CHECK(coverX(2) + kCoverWidth == kInsetX + kRowWidth);
  CHECK(kBarTop == 584 && kTouchBottom == 630);

  // The card takes the first loaded book; the covers are the next three, never more, never negative.
  CHECK(coverCount(0) == 0 && coverCount(1) == 0 && coverCount(2) == 1 && coverCount(3) == 2);
  CHECK(coverCount(4) == 3 && coverCount(9) == 3 && coverCount(-5) == 0);

  // Bar fill: unknown and zero are empty, 100 is full, and it never exceeds the inside, for every percentage.
  const int inner = kCoverWidth - 2 * kBarBorder;
  CHECK(barFill(-1, inner) == 0 && barFill(0, inner) == 0 && barFill(100, inner) == inner);
  CHECK(barFill(50, inner) == 62 && barFill(68, inner) == 84 && barFill(250, inner) == inner);
  int last = 0;
  for (int p = 0; p <= 100; ++p) {
    const int f = barFill(p, inner);
    CHECK(f >= last && f <= inner);
    last = f;
  }

  // Touch: every pixel of a cover column and its bar and percentage maps to that slot; gaps and the area outside do not.
  for (int count = 0; count <= kCount; ++count) {
    for (int slot = 0; slot < kCount; ++slot) {
      const int x0 = coverX(slot);
      const int want = slot < count ? slot : -1;
      CHECK(slotAt(x0, kCoversTop, count) == want);
      CHECK(slotAt(x0 + kCoverWidth - 1, kTouchBottom - 1, count) == want);
      CHECK(slotAt(x0 + kCoverWidth, kCoversTop + 10, count) == -1);   // gap right of the cover
      CHECK(slotAt(x0 + 40, kCoversTop - 1, count) == -1);              // above the cover
      CHECK(slotAt(x0 + 40, kTouchBottom, count) == -1);                // below the percentage
    }
  }
  CHECK(slotAt(kInsetX - 1, kCoversTop + 5, 3) == -1 && slotAt(kInsetX + kRowWidth, kCoversTop + 5, 3) == -1);

  // Rocker: with items 0 card, 1..3 covers, 4..8 dock, stepping skips absent covers both ways and wraps.
  const int items = 9, first = 1;
  CHECK(stepItem(0, 1, items, first, 3) == 1 && stepItem(3, 1, items, first, 3) == 4);
  CHECK(stepItem(0, 1, items, first, 1) == 1 && stepItem(1, 1, items, first, 1) == 4);
  CHECK(stepItem(0, 1, items, first, 0) == 4);
  CHECK(stepItem(4, -1, items, first, 2) == 2 && stepItem(4, -1, items, first, 0) == 0);
  CHECK(stepItem(8, 1, items, first, 0) == 0 && stepItem(0, -1, items, first, 0) == 8);
  // Whatever is shown, stepping forward visits every selectable item once and returns to the start.
  for (int shown = 0; shown <= kCount; ++shown) {
    int item = 0, visited = 1;
    for (int n = 0; n < items * 2 && !(n > 0 && item == 0); ++n) {
      item = stepItem(item, 1, items, first, shown);
      const bool cover = item >= first && item < first + kCount;
      CHECK(!cover || item - first < shown);
      if (item != 0) ++visited;
    }
    CHECK(visited == 6 + shown);  // the card, the shown covers and the five dock items
  }

  if (fails == 0) std::printf("ok\n");
  return fails == 0 ? 0 : 1;
}
