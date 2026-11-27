#pragma once

#include <Epub/Page.h>
#include <I18n.h>

#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "activities/ActivityResult.h"
#include "components/themes/picco/PiccoDictPopupView.h"
#include "util/Dictionary.h"
#include "vocabulary/VocabularyStore.h"

// Dictionary popup card over the reader page (design/screenshots/25_ov_dict.png), opened by a long-press on a word.
// Looks the word up, shows the headword and the first lines of the definition, and offers Highlight, Note and Close.
// Highlight and Note finish with a ClippingResult for the word (Note carries the note text); Close cancels.
class PiccoDictPopupActivity final : public Activity {
 public:
  PiccoDictPopupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Page> page,
                         int marginLeft, int marginTop, ClippingResult target, VocabularyContext vocabulary,
                         std::string bookPath);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;

 private:
  enum class State : uint8_t { Busy, Found, Message };

  void performLookup();
  void openFullDefinition();
  void askNote();
  void finishWithWord(std::string note);
  void close();
  int top() const;

  std::unique_ptr<Page> page;
  const int marginLeft;
  const int marginTop;
  int fontId = 0;
  ClippingResult target;
  VocabularyContext vocabulary;
  const std::string bookPath;

  Dictionary dict;
  State state = State::Busy;
  bool lookupPending = false;
  bool shown = false;
  bool isHtml = false;
  std::string headword;
  std::string definition;  // plain text, whole definition
  std::string message;
  std::vector<std::string> lines;  // wrapped for the card
  std::string fullDefinition;      // as returned by the dictionary, for the full viewer
};
