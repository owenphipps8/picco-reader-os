// Host test for lib/ReaderChrome. No arguments: self checks. "--header": reads "avail left right gap" lines from stdin and
// prints the resulting widths, for comparison with an independent Python model.
#include <ReaderChromeCore.h>

#include <cstdio>
#include <cstring>

static int failures = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
      ++failures;                                                  \
    }                                                              \
  } while (0)

using namespace readerchrome;

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--header") == 0) {
    int a, l, r, g;
    while (std::scanf("%d %d %d %d", &a, &l, &r, &g) == 4) {
      const HeaderWidths w = headerWidths(a, l, r, g);
      std::printf("%d %d\n", w.left, w.right);
    }
    return 0;
  }
  // Margins.
  CHECK(topMargin(5, true) == 54 && topMargin(5, false) == 14);
  CHECK(topMargin(60, true) == 60 && topMargin(60, false) == 60);  // never shrinks the reader's own margin
  CHECK(bottomMargin(5, true, false) == 48 && bottomMargin(5, true, true) == 48);
  CHECK(bottomMargin(5, false, true) == 36 && bottomMargin(5, false, false) == 14);
  CHECK(bottomMargin(70, true, false) == 70);
  // Header widths: short texts keep their size.
  HeaderWidths w = headerWidths(444, 83, 154, 10);
  CHECK(w.left == 83 && w.right == 154);
  // A long right text is capped to leave the left text its room; a long left text is truncated.
  w = headerWidths(444, 83, 500, 10);
  CHECK(w.left + w.right <= 434 && w.left == 83 && w.right == 351);
  w = headerWidths(444, 500, 154, 10);
  CHECK(w.left + w.right <= 434 && w.right == 154 && w.left == 280);
  w = headerWidths(444, 500, 500, 10);
  CHECK(w.left == 217 && w.right == 217);
  // Degenerate rooms never go negative.
  w = headerWidths(5, 50, 50, 10);
  CHECK(w.left == 0 && w.right == 0);
  w = headerWidths(0, 0, 0, 10);
  CHECK(w.left == 0 && w.right == 0);
  // Bar fill.
  CHECK(barFill(100, 0) == 0 && barFill(100, 100) == 100 && barFill(100, 13) == 13);
  CHECK(barFill(100, -5) == 0 && barFill(100, 250) == 100 && barFill(-4, 50) == 0);
  CHECK(barFill(442, 13) == 57);
  // Percent rounding from tenths.
  CHECK(roundedPercent(0) == 0 && roundedPercent(4) == 0 && roundedPercent(5) == 1 && roundedPercent(1000) == 100);
  CHECK(roundedPercent(1004) == 100 && roundedPercent(-3) == 0 && roundedPercent(132) == 13);
  // Pace: default, smoothing, and rejection of implausible page times.
  CHECK(kDefaultSecondsPerPage == 45);
  CHECK(updatePace(45, 3) == 45 && updatePace(45, 181) == 45 && updatePace(45, 0) == 45 && updatePace(45, -9) == 45);
  CHECK(updatePace(40, 80) == 50 && updatePace(60, 60) == 60 && updatePace(45, 5) == 35);
  CHECK(updatePace(45, 180) == 79);
  // Minutes left round up and never go negative.
  CHECK(minutesLeft(0, 45) == 0 && minutesLeft(-3, 45) == 0 && minutesLeft(5, 0) == 0);
  CHECK(minutesLeft(1, 45) == 1 && minutesLeft(4, 45) == 3 && minutesLeft(8, 45) == 6 && minutesLeft(80, 45) == 60);
  // Header selection by title mode (0 book, 1 chapter, 2 hide, 3 both).
  CHECK(headerSelection(0).book && !headerSelection(0).chapter);
  CHECK(!headerSelection(1).book && headerSelection(1).chapter);
  CHECK(!headerSelection(2).book && !headerSelection(2).chapter);
  CHECK(headerSelection(3).book && headerSelection(3).chapter);
  // Left footer text: time left wins, then the page count, then nothing.
  CHECK(leftTextKind(true, true) == 1 && leftTextKind(true, false) == 1);
  CHECK(leftTextKind(false, true) == 2 && leftTextKind(false, false) == 0);
  // Bar thickness keeps 7 px as the normal size.
  CHECK(barHeightFor(0) == 5 && barHeightFor(1) == 7 && barHeightFor(2) == 9 && barHeightFor(-1) == 5 && barHeightFor(7) == 9);
  // Chapter progress.
  CHECK(chapterTenths(0, 10) == 0 && chapterTenths(5, 10) == 500 && chapterTenths(10, 10) == 1000);
  CHECK(chapterTenths(11, 10) == 1000 && chapterTenths(3, 0) == 0 && chapterTenths(-2, 10) == 0);
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
