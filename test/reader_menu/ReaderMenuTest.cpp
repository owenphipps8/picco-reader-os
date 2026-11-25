// Host test for lib/ReaderMenu. No arguments: self checks.
#include <ReaderMenuCore.h>

#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
      ++failures;                                                  \
    }                                                              \
  } while (0)

using namespace readermenu;

int main() {
  CHECK(kRowsPerPage == 10);
  // Page counts.
  CHECK(pageCount(0) == 1 && pageCount(-4) == 1 && pageCount(1) == 1 && pageCount(10) == 1 && pageCount(11) == 2);
  CHECK(pageCount(20) == 2 && pageCount(21) == 3 && pageCount(547) == 55);
  // Page of an index.
  CHECK(pageOf(0) == 0 && pageOf(9) == 0 && pageOf(10) == 1 && pageOf(-1) == 0 && pageOf(546) == 54);
  // Clamping.
  CHECK(clampPage(-3, 25) == 0 && clampPage(0, 25) == 0 && clampPage(2, 25) == 2 && clampPage(3, 25) == 2 && clampPage(5, 0) == 0);
  // Rows on a page.
  CHECK(rowsOnPage(0, 25) == 10 && rowsOnPage(2, 25) == 5 && rowsOnPage(3, 25) == 0 && rowsOnPage(0, 0) == 0);
  CHECK(firstOnPage(2) == 20);
  // Selection keeps its row position across pages and never runs past the end.
  CHECK(selectionAfterPageChange(3, 1, 25) == 13);
  CHECK(selectionAfterPageChange(18, 2, 25) == 24 && selectionAfterPageChange(19, 2, 25) == 24);
  CHECK(selectionAfterPageChange(14, 0, 25) == 4 && selectionAfterPageChange(5, 9, 25) == 24);
  CHECK(selectionAfterPageChange(5, 1, 0) == 0 && selectionAfterPageChange(-1, 1, 25) == 10);
  // Percent.
  CHECK(percentOfFraction(0.0f) == 0 && percentOfFraction(0.126f) == 13 && percentOfFraction(0.124f) == 12);
  CHECK(percentOfFraction(1.0f) == 100 && percentOfFraction(1.4f) == 100 && percentOfFraction(-0.2f) == 0);
  // Undo recording.
  CHECK(!shouldRecordJump(false, 1, 2, 0, 0));
  CHECK(shouldRecordJump(true, 1, 2, 0, 0) && shouldRecordJump(true, 2, 2, 3, 4) && !shouldRecordJump(true, 2, 2, 3, 3));
  UndoPosition undo;
  CHECK(!undo.valid && !undo.hasOffset);
  // Selection after a removal.
  CHECK(selectionAfterRemoval(2, 5) == 2 && selectionAfterRemoval(4, 4) == 3 && selectionAfterRemoval(4, 1) == 0);
  CHECK(selectionAfterRemoval(0, 0) == 0 && selectionAfterRemoval(-3, 5) == 0 && selectionAfterRemoval(9, 0) == 0);
  // Tabs and their actions.
  CHECK(clampTab(-1) == 0 && clampTab(0) == 0 && clampTab(2) == 2 && clampTab(7) == 2);
  CHECK(actionCount(0) == 0 && actionCount(1) == 3 && actionCount(2) == 2);
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
