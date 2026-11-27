#include "PiccoDictPopupActivity.h"

#include <DictPopupCore.h>
#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <Logging.h>
#include <Memory.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "CrossPointSettings.h"
#include "DictionaryDefinitionActivity.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/HtmlToPlainText.h"
#include "util/WordNotes.h"

namespace view = PiccoDictPopupView;

namespace {
void indexBuildYield(void*) { vTaskDelay(1); }

// Collapses whitespace runs, drops the headword marker and trims, so the card shows running text.
std::string flatten(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  bool space = true;
  for (const char ch : in) {
    if (ch == DICTIONARY_PLAIN_HEADWORD_MARKER) continue;
    if (ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') {
      if (!space) out += ' ';
      space = true;
    } else {
      out += ch;
      space = false;
    }
  }
  if (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}
}  // namespace

PiccoDictPopupActivity::PiccoDictPopupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                               std::unique_ptr<Page> page, const int marginLeft, const int marginTop,
                                               ClippingResult target, VocabularyContext vocabulary, std::string bookPath)
    : Activity("PiccoDictPopup", renderer, mappedInput),
      page(std::move(page)),
      marginLeft(marginLeft),
      marginTop(marginTop),
      target(std::move(target)),
      vocabulary(std::move(vocabulary)),
      bookPath(std::move(bookPath)) {}

void PiccoDictPopupActivity::onEnter() {
  Activity::onEnter();
  fontId = SETTINGS.getReaderFontId();
  state = State::Busy;
  message = tr(STR_DICT_LOOKING_UP);
  headword = target.text;
  lookupPending = true;
  requestUpdate();
}

int PiccoDictPopupActivity::top() const {
  const int lineCount = state == State::Found ? static_cast<int>(lines.size()) : 1;
  return dictpopup::cardTop(dictpopup::Box{target.boxX, target.boxY, target.boxW, target.boxH},
                            dictpopup::cardHeight(lineCount));
}

void PiccoDictPopupActivity::performLookup() {
  requestUpdateAndWait();  // paint the card with "Looking Up..." before blocking on the SD card

  bool ok = dict.open(SETTINGS.dictionaryName);
  Dictionary::IndexResult indexResult = Dictionary::IndexResult::Ok;
  if (ok && dict.needsIndex()) {
    message = tr(STR_DICT_INDEXING);
    requestUpdateAndWait();
    ok = dict.buildIndex(&indexBuildYield, nullptr, &indexResult);
  }
  std::string def;
  std::string head;
  Dictionary::LookupResult result = Dictionary::LookupResult::NotFound;
  const bool found = ok && dict.lookup(target.text.c_str(), def, head, &result);

  if (found) {
    isHtml = dict.definitionsAreHtml();
    if (SETTINGS.vocabularyHistoryEnabled && !VocabularyStore::append(vocabulary, target.text, head, def, isHtml)) {
      LOG_ERR("VOCAB", "Could not save successful dictionary lookup");
    }
    fullDefinition = def;
    definition = flatten(isHtml ? htmlToPlainText(std::move(def), DICTIONARY_PLAIN_HEADWORD_MARKER) : def);
    headword = head.empty() ? target.text : head;
    lines = renderer.wrappedText(PICCO_UI_20_FONT_ID, definition.c_str(), view::definitionWidth(),
                                 dictpopup::kMaxLines);
    if (lines.empty()) lines.push_back("");
    state = State::Found;
  } else {
    state = State::Message;
    if (!ok) {
      message = !SETTINGS.dictionaryName[0] ? tr(STR_DICT_NO_DICT_SET)
                : indexResult == Dictionary::IndexResult::LowMemory ? tr(STR_DICT_LOW_MEMORY)
                : indexResult == Dictionary::IndexResult::ReadError ? tr(STR_DICT_READ_FAILED)
                                                                     : tr(STR_DICT_ERROR);
    } else if (result == Dictionary::LookupResult::Decompress) {
      message = tr(STR_DICT_DECOMPRESS_ERROR);
    } else if (result == Dictionary::LookupResult::LowMemory) {
      message = tr(STR_DICT_LOW_MEMORY);
    } else if (result == Dictionary::LookupResult::ReadError) {
      message = tr(STR_DICT_READ_FAILED);
    } else {
      message = tr(STR_DICT_NOT_FOUND);
    }
  }
  requestUpdate();
}

void PiccoDictPopupActivity::openFullDefinition() {
  if (state != State::Found) return;
  auto activity = makeUniqueNoThrow<DictionaryDefinitionActivity>(renderer, mappedInput, headword, fullDefinition,
                                                                  isHtml);
  if (!activity || !activity->enableLookup(dict, std::string(target.text))) {
    LOG_ERR("DICT", "OOM: definition activity");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) { requestUpdate(); });
}

void PiccoDictPopupActivity::finishWithWord(std::string note) {
  ClippingResult out = target;
  out.action = ClippingResult::Action::Clip;
  out.note = std::move(note);
  setResult(std::move(out));
  finish();
}

void PiccoDictPopupActivity::askNote() {
  const std::string existing = WordNotes::find(bookPath, target.startOffset, target.endOffset);
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_PICCO_DICT_NOTE_TITLE),
                                                           existing, dictpopup::kNoteMax, InputType::Text);
  if (!keyboard) {
    LOG_ERR("DICT", "OOM: note keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      requestUpdate();
      return;
    }
    finishWithWord(std::get<KeyboardResult>(result.data).text);
  });
}

void PiccoDictPopupActivity::close() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

bool PiccoDictPopupActivity::handleHomeGesture() {
  close();
  return true;
}

void PiccoDictPopupActivity::loop() {
  if (lookupPending) {
    lookupPending = false;
    performLookup();
    return;
  }
  if (!shown) return;  // the long-press that opened the card is not a tap on it
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return;
  const int lineCount = state == State::Found ? static_cast<int>(lines.size()) : 1;
  switch (view::hitTest(x, y, top(), lineCount)) {
    case view::Hit::Outside:
    case view::Hit::Close:
      close();
      return;
    case view::Hit::Highlight:
      haptic_feedback::touchAction();
      finishWithWord({});
      return;
    case view::Hit::Note:
      haptic_feedback::touchAction();
      askNote();
      return;
    case view::Hit::Definition:
      openFullDefinition();
      return;
    default:
      return;
  }
}

void PiccoDictPopupActivity::render(RenderLock&&) {
  renderer.clearScreen();
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  if (page) page->render(renderer, fontId, marginLeft, marginTop);
  scope.endScanAndPrewarm();
  if (page) page->render(renderer, fontId, marginLeft, marginTop);

  // The selected word, inverted.
  renderer.fillRect(target.boxX, target.boxY, target.boxW, target.boxH, true);
  renderer.drawText(fontId, target.boxX, target.boxY, target.text.c_str(), false);

  view::View v;
  v.top = top();
  v.title = tr(STR_DICTIONARY);
  if (state == State::Found) {
    v.headword = headword;
    v.definition = lines;
    v.definitionLines = static_cast<int>(lines.size());
  } else {
    v.headword = message;
    v.definitionLines = 1;
  }
  v.highlightLabel = tr(STR_PICCO_DICT_HIGHLIGHT);
  v.noteLabel = tr(STR_PICCO_DICT_NOTE);
  v.closeLabel = tr(STR_PICCO_DICT_CLOSE);
  view::draw(renderer, v);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  shown = true;
}
