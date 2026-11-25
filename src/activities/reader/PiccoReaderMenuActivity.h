#pragma once

#include <Epub.h>
#include <ReaderMenuCore.h>

#include <memory>
#include <string>
#include <vector>

#include "BookmarkEntry.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/themes/picco/PiccoReaderMenuView.h"
#include "util/ButtonNavigator.h"

// Reader menu of the Picco theme (design/screenshots/24_ov_rmenu.png). Replaces the list menu when the Picco theme is
// active and the list menu style is selected. Chapters, Bookmarks and Highlights are tabs of one list; long-press on a
// bookmark or highlight offers Open, Rename (bookmarks) and Delete. Returns a MenuResult: action -1 on Back, otherwise
// an EpubReaderMenuActivity::MenuAction, with `arg` carrying the TOC, bookmark or highlight index of a jump.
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
  int highlightTotal() const;
  // Entries in the active tab's list.
  int listCount() const;
  int currentPage() const { return readermenu::pageOf(selected); }
  int rowCountOnPage() const { return readermenu::rowsOnPage(currentPage(), listCount()); }
  void setTab(int newTab);
  void showActions(int listIndex);
  void showDeleteConfirmation(int listIndex);
  void startRename(int listIndex);
  void removeEntry(int listIndex);
  void buildChapterRows(int first, int count);
  void buildBookmarkRows(int first, int count);
  void buildHighlightRows(int first, int count);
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

  int tab = 0;  // 0 Chapters, 1 Bookmarks, 2 Highlights
  int savedSelection[3] = {0, 0, 0};
  std::vector<BookmarkEntry> bookmarks;
  OptionPopup popup;
  int selected = 0;  // index of the selected entry in the active tab's list
  bool buttonUsed = false;
  bool lockNextConfirmRelease = false;
  ButtonNavigator buttonNavigator;

  std::vector<PiccoReaderMenuView::Row> rows;
  int rowsPage = -1;  // page the rows were built for
  int rowsTab = -1;   // tab the rows were built for
};
