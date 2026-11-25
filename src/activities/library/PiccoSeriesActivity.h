#pragma once

#include <SeriesCore.h>

#include <cstdint>
#include <string>
#include <vector>

#include "PiccoBookActions.h"
#include "activities/Activity.h"
#include "components/themes/picco/PiccoSeriesView.h"
#include "util/ButtonNavigator.h"

// Expanded series screen (design/screenshots/04_series_Oz.png): the books of one series in series order, as a 3 x 2 grid.
// Pushed by PiccoLibraryActivity when a series stack is opened; Back returns to the Library with the stack selected.
// The books arrive already sorted (series::sortSeriesBooks) with their paths, so this screen never touches the index.
class PiccoSeriesActivity final : public Activity {
 public:
  PiccoSeriesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string seriesName,
                      std::vector<series::SeriesBook> books);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  int bookCount() const { return static_cast<int>(books.size()); }
  int pageCount() const;
  int currentPage() const { return selected / PiccoSeriesView::kPageSize; }
  int cellsOnPage() const;
  void moveSelection(int delta);
  void goToPage(int page);
  void openBookAt(int position);
  void loadProgress();
  // Book actions card: long-press or Confirm hold on a book.
  void openActionsAt(int position);
  void onBookChanged(PiccoBookActions::Change change, const std::string& path);

  std::string seriesName;
  std::vector<series::SeriesBook> books;
  std::vector<int16_t> progress;  // per book, -1 when it has none; filled once by loadProgress()
  bool progressLoaded = false;
  int finished = 0;
  std::vector<uint8_t> noCover;  // books whose cover could not be generated, so a repaint does not retry them
  int selected = 0;
  ButtonNavigator buttonNavigator;
  bool lockNextConfirmRelease = false;
  PiccoBookActions actions;
  // A book was deleted from here: the Library must rebuild its index, so leave on the next loop.
  std::string deletedPath;
};
