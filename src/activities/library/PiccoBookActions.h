#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "activities/Activity.h"
#include "components/themes/picco/PiccoBookMenu.h"
#include "util/ButtonNavigator.h"

// Everything the Library knows about one book that the menu and the info screen show.
struct PiccoBookDetails {
  std::string path;
  std::string title;
  std::string author;
  std::string series;   // empty when the book is in no series
  int seriesNumberTenths = -1;  // series number x 10, -1 when it has none
  uint64_t fileSize = 0;
};

// The book actions card (Book Info, Mark as Read, Remove from Recents, Delete from Device) shared by the Picco Library
// and the series screen. The owner activity embeds one, forwards input while it is open, and draws it last. Actions
// that change what the owner lists are reported through the `onChanged` callback.
class PiccoBookActions {
 public:
  enum class Change { ProgressMarked, Deleted };
  // The path is the book the change applies to.
  using ChangedCallback = std::function<void(Change, const std::string& path)>;

  PiccoBookActions(Activity& owner, GfxRenderer& renderer, MappedInputManager& mappedInput, ChangedCallback onChanged);

  bool isOpen() const { return open_; }
  // Opens the card for a book; builds its cover thumbnail first when it is missing.
  void open(const PiccoBookDetails& book);
  void close();
  // Call at the top of the owner's loop() while open; consumes all input.
  void handleInput();
  // Call from the owner's render() after its own drawing and before displayBuffer.
  void draw() const;

 private:
  void activate(int index);
  void showInfo();
  void confirmDelete();
  void confirmRemoveFromRecents();
  bool inRecents() const;

  Activity& owner_;
  GfxRenderer& renderer_;
  MappedInputManager& mappedInput_;
  ChangedCallback onChanged_;
  ButtonNavigator navigator_;
  bool open_ = false;
  int selected_ = 0;
  PiccoBookDetails book_;
  PiccoBookMenu::View view_;
};
