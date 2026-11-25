// Host test for lib/ReaderPanel. No arguments: self checks.
#include <ReaderPanelCore.h>

#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
      ++failures;                                                  \
    }                                                              \
  } while (0)

using namespace readerpanel;

int main() {
  // Line spacing: every stored slot lands on a choice, and a choice round-trips.
  CHECK(lineSlotFor(0) == 2 && lineSlotFor(1) == 4 && lineSlotFor(2) == 5);
  for (int c = 0; c < 3; ++c) CHECK(lineChoiceFor(lineSlotFor(c)) == c);
  CHECK(lineChoiceFor(0) == 0 && lineChoiceFor(1) == 0 && lineChoiceFor(3) == 0);  // 100, 110, 130 -> 1.2
  CHECK(lineChoiceFor(4) == 1 && lineChoiceFor(5) == 2 && lineChoiceFor(6) == 2);  // 145, 160, 175
  CHECK(lineChoiceFor(-1) == 0 && lineChoiceFor(99) == 2 && lineSlotFor(-5) == 2 && lineSlotFor(9) == 5);
  // Margins.
  CHECK(marginPxFor(0) == 5 && marginPxFor(1) == 20 && marginPxFor(2) == 40);
  for (int c = 0; c < 3; ++c) CHECK(marginChoiceFor(marginPxFor(c)) == c);
  CHECK(marginChoiceFor(5) == 0 && marginChoiceFor(10) == 0 && marginChoiceFor(15) == 1 && marginChoiceFor(30) == 1 && marginChoiceFor(35) == 2);
  // Paragraph gap and alignment.
  CHECK(paragraphChoiceFor(0) == 0 && paragraphChoiceFor(1) == 1 && paragraphValueFor(0) == 0 && paragraphValueFor(1) == 1);
  CHECK(alignChoiceFor(0) == 0 && alignChoiceFor(1) == 1 && alignChoiceFor(2) == -1 && alignChoiceFor(4) == -1);
  // Stepping stops at the ends.
  CHECK(stepIndex(5, 2, 1) == 3 && stepIndex(5, 2, -1) == 1 && stepIndex(5, 4, 1) == 4 && stepIndex(5, 0, -1) == 0 && stepIndex(0, 0, 1) == 0);
  const uint8_t sizes[] = {12, 14, 16, 18, 20};
  CHECK(nearestIndex(sizes, 5, 18) == 3 && nearestIndex(sizes, 5, 17) == 2);  // a tie keeps the smaller size
  CHECK(nearestIndex(sizes, 5, 1) == 0 && nearestIndex(sizes, 5, 99) == 4);
  // Chips.
  CHECK(chipLayout(0, 0).chipCount == 0 && chipLayout(1, 0).chipCount == 1 && chipLayout(1, 0).moreSelected == false);
  CHECK(chipLayout(3, 2).chipCount == 3 && !chipLayout(3, 2).moreSelected);
  CHECK(chipLayout(7, 2).chipCount == 3 && !chipLayout(7, 2).moreSelected);
  CHECK(chipLayout(7, 3).chipCount == 3 && chipLayout(7, 3).moreSelected);
  // Theme tab.
  CHECK(headerShown(0) && headerShown(1) && !headerShown(2) && headerShown(3));
  CHECK(titleAfterToggle(2) == 0 && titleAfterToggle(0) == 2 && titleAfterToggle(1) == 2 && titleAfterToggle(3) == 2);
  CHECK(barShown(0) && barShown(1) && !barShown(2));
  CHECK(barAfterToggle(2) == 0 && barAfterToggle(0) == 2 && barAfterToggle(1) == 2);
  CHECK(pageModeChoiceFor(0) == 0 && pageModeChoiceFor(1) == 1 && invertedFor(0) == 0 && invertedFor(1) == 1);
  CHECK(nextRefreshMode(0) == 1 && nextRefreshMode(4) == 5 && nextRefreshMode(5) == 0 && nextRefreshMode(-1) == 0 && nextRefreshMode(9) == 0);
  // Swipe-up zone on 480 x 800: bottom 14% starts at y 688; left third x < 160, right third x >= 320.
  CHECK(isPanelSwipe(50, 790, 480, 800) && isPanelSwipe(450, 700, 480, 800) && isPanelSwipe(159, 688, 480, 800));
  CHECK(!isPanelSwipe(240, 790, 480, 800) && !isPanelSwipe(160, 790, 480, 800) && isPanelSwipe(320, 790, 480, 800));
  CHECK(!isPanelSwipe(50, 687, 480, 800) && !isPanelSwipe(50, 400, 480, 800) && !isPanelSwipe(50, 800, 480, 800));
  CHECK(!isPanelSwipe(-1, 790, 480, 800) && !isPanelSwipe(480, 790, 480, 800) && !isPanelSwipe(50, 790, 0, 800));
  CHECK(isPanelSwipe(700, 460, 800, 480) && !isPanelSwipe(400, 470, 800, 480));  // landscape
  // Undo stack.
  UndoStack u;
  CHECK(u.empty());
  Snapshot a;
  a.pointSize = 14;
  Snapshot b = a;
  b.pointSize = 16;
  Snapshot out;
  CHECK(!u.pop(out));
  u.push(a);
  u.push(a);  // identical to the newest entry
  CHECK(u.size() == 1);
  u.push(b);
  CHECK(u.size() == 2 && u.pop(out) && out == b && u.pop(out) && out == a && u.empty());
  Snapshot named = a;
  std::strcpy(named.sdFontName, "Literata");
  CHECK(named != a && named == named);
  Snapshot themed = a;
  themed.screenInverted = 1;
  CHECK(themed != a);
  themed = a;
  themed.statusBarTitle = 2;
  CHECK(themed != a);
  themed = a;
  themed.statusBarProgressBar = 2;
  CHECK(themed != a);
  themed = a;
  themed.refreshFrequency = 4;
  CHECK(themed != a);
  // Overflow drops the oldest.
  for (int i = 0; i < kUndoDepth + 4; ++i) {
    Snapshot s;
    s.pointSize = static_cast<uint8_t>(i);
    u.push(s);
  }
  CHECK(u.size() == kUndoDepth);
  CHECK(u.pop(out) && out.pointSize == kUndoDepth + 3);
  int last = out.pointSize;
  int popped = 1;
  while (u.pop(out)) {
    CHECK(out.pointSize == last - 1);
    last = out.pointSize;
    ++popped;
  }
  CHECK(popped == kUndoDepth && last == 4);
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
