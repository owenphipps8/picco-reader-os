#pragma once

#include <ReaderPanelCore.h>
#include <SdCardFontRegistry.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/picco/PiccoReaderPanelView.h"
#include "util/ButtonNavigator.h"

// Font / Layout / Theme sheet of the Picco theme (design/screenshots/23_ov_panel.png). Edits the reader text settings
// in place and saves each change; the reader re-paginates when the sheet closes. Returns a MenuResult: action -1 on
// Back, otherwise an EpubReaderMenuActivity::MenuAction (Home).
class PiccoReaderPanelActivity final : public Activity {
 public:
  PiccoReaderPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const SdCardFontRegistry* registry);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;

 private:
  struct FontEntry {
    std::string name;
    bool isBuiltin;
    uint8_t settingIndex;
  };

  void rebuildFonts();
  void rebuildSizes();
  int currentFontIndex() const;
  readerpanel::Snapshot snapshot() const;
  void restore(const readerpanel::Snapshot& s);
  // Records the state before a change so Undo can return to it.
  void beforeChange();
  void commit();  // save + reload the font
  void applyFont(int index);
  void stepSize(int direction);
  void chooseSegment(int row, int option);
  void toggleRow(int row);
  void stepRefresh();
  void openMoreFonts();
  void finishWithAction(int action);
  void cancel();
  PiccoReaderPanelView::View buildView() const;

  const SdCardFontRegistry* registry;
  std::vector<FontEntry> fonts;
  std::vector<uint8_t> sizes;
  readerpanel::UndoStack undo;
  int tab = 0;
  bool lockNextConfirmRelease = false;
  ButtonNavigator buttonNavigator;
};
