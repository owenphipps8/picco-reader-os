#include "PiccoBookActions.h"

#include <FileSize.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "PiccoBookInfoActivity.h"
#include "PiccoLibraryActivity.h"
#include "RecentBooksStore.h"
#include "activities/util/ConfirmationActivity.h"
#include "util/BookCacheUtils.h"
#include "util/BookProgress.h"
#include "util/FinishedStore.h"

PiccoBookActions::PiccoBookActions(Activity& owner, GfxRenderer& renderer, MappedInputManager& mappedInput,
                                   ChangedCallback onChanged)
    : owner_(owner), renderer_(renderer), mappedInput_(mappedInput), onChanged_(std::move(onChanged)) {}

bool PiccoBookActions::inRecents() const {
  for (const RecentBook& recent : RECENT_BOOKS.getBooks()) {
    if (recent.path == book_.path) return true;
  }
  return false;
}

void PiccoBookActions::open(const PiccoBookDetails& book) {
  book_ = book;
  view_ = PiccoBookMenu::View{};
  view_.title = book.title;
  view_.author = book.author.empty() ? std::string(tr(STR_PICCO_INFO_UNKNOWN)) : book.author;
  view_.sizeText = picco::formatFileSize(book.fileSize);
  view_.finished = FinishedStore::isFinished(book.path);
  view_.showRecents = inRecents();
  // The thumbnail must be drawn at the height it was generated at, so the card asks for its own 104 px one.
  view_.thumbPath = PiccoLibraryActivity::thumbFor(book.path, true, PiccoBookMenu::kCoverHeight);
  selected_ = PiccoBookMenu::ItemInfo;
  view_.selected = selected_;
  open_ = true;
  haptic_feedback::touchAction();
  owner_.requestUpdate();
}

void PiccoBookActions::close() {
  open_ = false;
  owner_.requestUpdate();
}

void PiccoBookActions::draw() const {
  if (open_) PiccoBookMenu::draw(renderer_, view_);
}

void PiccoBookActions::showInfo() {
  auto info = makeUniqueNoThrow<PiccoBookInfoActivity>(renderer_, mappedInput_, book_);
  if (!info) {
    LOG_ERR("LIB", "OOM: book info");
    return;
  }
  open_ = false;
  owner_.startActivityForResult(std::move(info), [](const ActivityResult&) {});
}

void PiccoBookActions::confirmRemoveFromRecents() {
  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer_, mappedInput_, tr(STR_REMOVE_FROM_RECENTS), book_.title);
  if (!confirmation) {
    LOG_ERR("LIB", "OOM: recents confirmation");
    return;
  }
  open_ = false;
  const std::string path = book_.path;
  owner_.startActivityForResult(std::move(confirmation), [path](const ActivityResult& result) {
    if (!result.isCancelled) RECENT_BOOKS.removeByPath(path);  // saves on removal
  });
}

void PiccoBookActions::confirmDelete() {
  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer_, mappedInput_, tr(STR_DELETE_ITEM_CONFIRM), book_.title);
  if (!confirmation) {
    LOG_ERR("LIB", "OOM: delete confirmation");
    return;
  }
  open_ = false;
  const std::string path = book_.path;
  owner_.startActivityForResult(std::move(confirmation), [this, path](const ActivityResult& result) {
    if (result.isCancelled) return;
    LOG_DBG("LIB", "deleting %s", path.c_str());
    if (!removeBookFile(path)) {
      LOG_ERR("LIB", "cannot delete %s", path.c_str());
      return;
    }
    RECENT_BOOKS.removeByPath(path);
    FinishedStore::setFinished(path, false);
    if (onChanged_) onChanged_(Change::Deleted, path);
  });
}

void PiccoBookActions::activate(const int index) {
  haptic_feedback::touchAction();
  switch (PiccoBookMenu::itemAtIndex(index, view_.showRecents)) {
    case PiccoBookMenu::ItemInfo:
      showInfo();
      return;
    case PiccoBookMenu::ItemMark: {
      const bool nowFinished = !view_.finished;
      if (!FinishedStore::setFinished(book_.path, nowFinished)) LOG_ERR("LIB", "cannot save finished marker");
      close();
      if (onChanged_) onChanged_(Change::ProgressMarked, book_.path);
      return;
    }
    case PiccoBookMenu::ItemRecents:
      confirmRemoveFromRecents();
      return;
    case PiccoBookMenu::ItemDelete:
      confirmDelete();
      return;
    default:
      close();
      return;
  }
}

void PiccoBookActions::handleInput() {
  const int count = PiccoBookMenu::itemCount(view_.showRecents);
  navigator_.onNext([this, count] {
    selected_ = (selected_ + 1) % count;
    view_.selected = selected_;
    owner_.requestUpdate();
  });
  navigator_.onPrevious([this, count] {
    selected_ = (selected_ + count - 1) % count;
    view_.selected = selected_;
    owner_.requestUpdate();
  });
  if (mappedInput_.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput_.wasScreenTapped(x, y)) {
    const int row = PiccoBookMenu::hitRow(x, y, view_.showRecents);
    if (row == PiccoBookMenu::kOutsideCard) {
      close();
    } else if (row >= 0) {
      activate(row);
    }
    return;
  }
  if (mappedInput_.wasReleased(MappedInputManager::Button::Confirm)) activate(selected_);
}
