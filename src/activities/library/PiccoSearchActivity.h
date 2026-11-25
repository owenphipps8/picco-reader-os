#pragma once

#include <KeyboardModel.h>
#include <LibraryIndexFile.h>

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/picco/PiccoSearchView.h"

// Library search (design/screenshots/05_search.png): a field with the Picco on-screen keyboard and up to five live
// results. A book matches when every typed word appears in its title or author, in any order (lib/SearchCore).
// Pushed by PiccoLibraryActivity from the header search icon; Back returns to the Library.
//
// The index is scanned on the first key; later keys that only add letters or words narrow the previous match list
// instead of rescanning, so typing stays quick on large libraries.
class PiccoSearchActivity final : public Activity {
 public:
  PiccoSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void typeKey(const pkb::Key& key);
  void runSearch();
  // Title and author of an index ordinal; false when the record cannot be read.
  bool readEntry(uint16_t ordinal, std::string& title, std::string& author);
  void openResult(int position);

  library::LibraryIndexFile index;
  std::string query;
  pkb::State keyboardState;
  std::vector<pkb::Key> layout;
  // Ordinals matching the last query, in title order; the source for narrowing.
  std::vector<uint16_t> matches;
  std::vector<std::string> lastTokens;
  bool matchesValid = false;
  bool searched = false;
  // The rows shown (at most PiccoSearchView::kMaxResults) and the path behind each.
  std::vector<PiccoSearchView::Result> shown;
  std::vector<std::string> shownPaths;
  bool lockNextConfirmRelease = false;
};
