#pragma once

#include "PiccoBookActions.h"
#include "activities/Activity.h"

// Book Info screen, opened from the book actions card: title, author, series, format, file size, progress and location,
// all taken from data the Library already has (index record, series sidecar, saved progress). No mockup exists for it,
// so it uses the Picco header and the hairline row style of the Settings lists.
class PiccoBookInfoActivity final : public Activity {
 public:
  PiccoBookInfoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, PiccoBookDetails book);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  PiccoBookDetails book;
  std::string progressText;
  bool lockNextConfirmRelease = false;
};
