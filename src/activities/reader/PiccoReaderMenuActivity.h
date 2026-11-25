#pragma once

#include <Epub.h>
#include <ReaderMenuCore.h>

#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/picco/PiccoReaderMenuView.h"
#include "util/ButtonNavigator.h"

// Reader menu of the Picco theme (design/screenshots/24_ov_rmenu.png). Replaces the list menu when the Picco theme is
// active and the list menu style is selected. Returns a MenuResult: action -1 on Back, otherwise an
// EpubReaderMenuActivity::MenuAction, with `arg` carrying the TOC index for a chapter jump.
class PiccoReaderMenuActivity final : public Activity {
 public:
  PiccoReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::shared_ptr<Epub>& epub,
                          int currentTocIndex, int bookmarkCount, int highlightCount, bool pageBookmarked,
                          bool undoEnabled);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;

 private:
  int tocCount() const { return epub ? epub->getTocItemsCount() : 0; }
  int currentPage() const { return readermenu::pageOf(selected); }
  int rowCountOnPage() const { return readermenu::rowsOnPage(currentPage(), tocCount()); }
  void moveSelection(int delta);
  void goToPage(int page);
  void buildRows();
  void openRow(int row);
  void finishWithAction(int action, int arg = -1);
  void cancel();

  std::shared_ptr<Epub> epub;
  int currentTocIndex;
  int bookmarkCount;
  int highlightCount;
  bool pageBookmarked;
  bool undoEnabled;

  int selected = 0;  // TOC index of the selected row
  bool buttonUsed = false;
  bool lockNextConfirmRelease = false;
  ButtonNavigator buttonNavigator;

  std::vector<PiccoReaderMenuView::Row> rows;
  int rowsPage = -1;  // page the rows were built for
};
