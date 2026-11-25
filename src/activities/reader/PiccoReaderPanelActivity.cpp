#include "PiccoReaderPanelActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "CrossPointSettings.h"
#include "EpubReaderMenuActivity.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "ReaderFontSizes.h"
#include "SdCardFontSystem.h"
#include "activities/RenderLock.h"
#include "activities/settings/TextSettingsActivity.h"

namespace {
using Action = EpubReaderMenuActivity::MenuAction;
namespace panel = readerpanel;
constexpr StrId kRefreshIds[] = {StrId::STR_PAGES_1, StrId::STR_PAGES_5,  StrId::STR_PAGES_10,
                                 StrId::STR_PAGES_15, StrId::STR_PAGES_30, StrId::STR_NEVER};
static_assert(std::size(kRefreshIds) == panel::kRefreshModes, "refresh labels");
}  // namespace

PiccoReaderPanelActivity::PiccoReaderPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                   const SdCardFontRegistry* registry)
    : Activity("PiccoReaderPanel", renderer, mappedInput), registry(registry) {}

void PiccoReaderPanelActivity::onEnter() {
  Activity::onEnter();
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  rebuildFonts();
  rebuildSizes();
  requestUpdate(true);
}

void PiccoReaderPanelActivity::rebuildFonts() {
  fonts.clear();
  fonts.push_back({I18N.get(StrId::STR_NOTO_SANS), true, static_cast<uint8_t>(CrossPointSettings::NOTOSANS)});
  if (registry) {
    const auto& families = registry->getFamilies();
    for (int i = 0; i < static_cast<int>(families.size()); ++i) {
      fonts.push_back({families[i].name, false, static_cast<uint8_t>(CrossPointSettings::BUILTIN_FONT_COUNT + i)});
    }
  }
}

void PiccoReaderPanelActivity::rebuildSizes() { sizes = readerFontPointSizes(registry, SETTINGS.sdFontFamilyName); }

int PiccoReaderPanelActivity::currentFontIndex() const {
  if (SETTINGS.sdFontFamilyName[0] != '\0') {
    for (int i = 0; i < static_cast<int>(fonts.size()); ++i) {
      if (!fonts[i].isBuiltin && fonts[i].name == SETTINGS.sdFontFamilyName) return i;
    }
  }
  return 0;
}

panel::Snapshot PiccoReaderPanelActivity::snapshot() const {
  panel::Snapshot s;
  s.fontFamily = SETTINGS.fontFamily;
  std::strncpy(s.sdFontName, SETTINGS.sdFontFamilyName, sizeof(s.sdFontName) - 1);
  s.pointSize = SETTINGS.fontPointSize;
  s.lineSpacing = SETTINGS.lineSpacing;
  s.paragraphAlignment = SETTINGS.paragraphAlignment;
  s.screenMargin = SETTINGS.screenMargin;
  s.extraParagraphSpacing = SETTINGS.extraParagraphSpacing;
  s.screenInverted = SETTINGS.screenInverted;
  s.statusBarTitle = SETTINGS.statusBarTitle;
  s.statusBarProgressBar = SETTINGS.statusBarProgressBar;
  s.refreshFrequency = SETTINGS.refreshFrequency;
  return s;
}

void PiccoReaderPanelActivity::restore(const panel::Snapshot& s) {
  SETTINGS.fontFamily = s.fontFamily;
  std::strncpy(SETTINGS.sdFontFamilyName, s.sdFontName, sizeof(SETTINGS.sdFontFamilyName) - 1);
  SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
  SETTINGS.fontPointSize = s.pointSize;
  SETTINGS.lineSpacing = s.lineSpacing;
  SETTINGS.paragraphAlignment = s.paragraphAlignment;
  SETTINGS.screenMargin = s.screenMargin;
  SETTINGS.extraParagraphSpacing = s.extraParagraphSpacing;
  SETTINGS.screenInverted = s.screenInverted;
  SETTINGS.statusBarTitle = s.statusBarTitle;
  SETTINGS.statusBarProgressBar = s.statusBarProgressBar;
  SETTINGS.refreshFrequency = s.refreshFrequency;
}

void PiccoReaderPanelActivity::beforeChange() { undo.push(snapshot()); }

// Font changes free and replace the SD font the render task may be reading, so the reload holds the render lock.
void PiccoReaderPanelActivity::commit() {
  {
    RenderLock lock;
    sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
  }
  SETTINGS.saveToFile();
  rebuildSizes();
  requestUpdate();
}

void PiccoReaderPanelActivity::applyFont(const int index) {
  if (index < 0 || index >= static_cast<int>(fonts.size())) return;
  const auto& font = fonts[index];
  if (index == currentFontIndex()) return;
  if (!font.isBuiltin && !(registry && registry->findFamily(font.name))) return;
  beforeChange();
  if (font.isBuiltin) {
    SETTINGS.fontFamily = font.settingIndex;
    SETTINGS.sdFontFamilyName[0] = '\0';
  } else {
    std::strncpy(SETTINGS.sdFontFamilyName, font.name.c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
    SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
  }
  commit();
}

void PiccoReaderPanelActivity::stepSize(const int direction) {
  if (sizes.empty()) return;
  const int current = panel::nearestIndex(sizes.data(), static_cast<int>(sizes.size()), SETTINGS.fontPointSize);
  const int next = panel::stepIndex(static_cast<int>(sizes.size()), current, direction);
  if (next == current) return;
  beforeChange();
  SETTINGS.fontPointSize = sizes[next];
  commit();
}

void PiccoReaderPanelActivity::chooseSegment(const int row, const int option) {
  const auto before = snapshot();
  if (tab == 0) {
    if (row != 0) return;
    SETTINGS.lineSpacing = static_cast<uint8_t>(panel::lineSlotFor(option));
  } else if (tab == 2) {
    if (row != 0) return;
    SETTINGS.screenInverted = static_cast<uint8_t>(panel::invertedFor(option));
  } else {
    switch (row) {
      case 0:
        SETTINGS.screenMargin = static_cast<uint8_t>(panel::marginPxFor(option));
        break;
      case 1:
        SETTINGS.extraParagraphSpacing = static_cast<uint8_t>(panel::paragraphValueFor(option));
        break;
      case 2:
        SETTINGS.paragraphAlignment = static_cast<uint8_t>(option);  // 0 justify, 1 left
        break;
      default:
        return;
    }
  }
  const auto after = snapshot();
  if (after == before) return;
  undo.push(before);
  commit();
}

// Header and progress bar toggle between hidden and the book mode; the richer modes stay in Customise Status Bar.
void PiccoReaderPanelActivity::toggleRow(const int row) {
  const auto before = snapshot();
  if (row == 0) {
    SETTINGS.statusBarTitle = static_cast<uint8_t>(panel::titleAfterToggle(SETTINGS.statusBarTitle));
  } else if (row == 1) {
    SETTINGS.statusBarProgressBar = static_cast<uint8_t>(panel::barAfterToggle(SETTINGS.statusBarProgressBar));
  } else {
    return;
  }
  undo.push(before);
  commit();
}

void PiccoReaderPanelActivity::stepRefresh() {
  const auto before = snapshot();
  SETTINGS.refreshFrequency = static_cast<uint8_t>(panel::nextRefreshMode(SETTINGS.refreshFrequency));
  undo.push(before);
  commit();
}

void PiccoReaderPanelActivity::openMoreFonts() {
  startActivityForResult(
      std::make_unique<TextSettingsActivity>(renderer, mappedInput, registry, TextSettingsActivity::Tab::Family),
      [this](const ActivityResult&) {
        rebuildSizes();
        requestUpdate();
      });
}

void PiccoReaderPanelActivity::finishWithAction(const int action) {
  setResult(MenuResult{action, SETTINGS.orientation, 0, -1});
  finish();
}

void PiccoReaderPanelActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  result.data = MenuResult{-1, SETTINGS.orientation, 0, -1};
  setResult(std::move(result));
  finish();
}

bool PiccoReaderPanelActivity::handleHomeGesture() {
  cancel();
  return true;
}

PiccoReaderPanelView::View PiccoReaderPanelActivity::buildView() const {
  PiccoReaderPanelView::View view;
  view.activeTab = tab;
  view.undoEnabled = !undo.empty();

  // Font tab.
  const int fontIndex = currentFontIndex();
  const auto chips = panel::chipLayout(static_cast<int>(fonts.size()), fontIndex);
  for (int i = 0; i < chips.chipCount; ++i) view.chips.push_back(fonts[i].name);
  if (chips.moreSelected && fontIndex < static_cast<int>(fonts.size())) {
    view.chips.push_back(fonts[fontIndex].name);
    view.selectedChip = chips.chipCount;
  } else {
    view.chips.push_back(tr(STR_PICCO_PANEL_MORE));
    view.selectedChip = fontIndex;
  }
  char size[16];
  std::snprintf(size, sizeof(size), tr(STR_PICCO_PANEL_PT), static_cast<int>(SETTINGS.fontPointSize));
  view.sizeText = size;
  if (!sizes.empty()) {
    const int current = panel::nearestIndex(sizes.data(), static_cast<int>(sizes.size()), SETTINGS.fontPointSize);
    view.canShrink = current > 0;
    view.canGrow = current < static_cast<int>(sizes.size()) - 1;
  }
  view.lineSpacing.label = tr(STR_PICCO_PANEL_LINE_SPACING);
  view.lineSpacing.options = {"1.2", "1.4", "1.6"};
  view.lineSpacing.selected = panel::lineChoiceFor(SETTINGS.lineSpacing);

  // Layout tab.
  PiccoReaderPanelView::Segmented margins;
  margins.label = tr(STR_PICCO_PANEL_MARGINS);
  margins.options = {tr(STR_PICCO_PANEL_NARROW), tr(STR_PICCO_PANEL_MEDIUM), tr(STR_PICCO_PANEL_WIDE)};
  margins.selected = panel::marginChoiceFor(SETTINGS.screenMargin);
  PiccoReaderPanelView::Segmented gap;
  gap.label = tr(STR_PICCO_PANEL_PARA_GAP);
  gap.options = {tr(STR_PICCO_PANEL_NONE), tr(STR_PICCO_PANEL_SMALL)};
  gap.selected = panel::paragraphChoiceFor(SETTINGS.extraParagraphSpacing);
  PiccoReaderPanelView::Segmented align;
  align.label = tr(STR_PICCO_PANEL_ALIGNMENT);
  align.options = {tr(STR_PICCO_PANEL_JUSTIFY), tr(STR_PICCO_PANEL_LEFT)};
  align.selected = panel::alignChoiceFor(SETTINGS.paragraphAlignment);
  view.layoutRows = {margins, gap, align};

  // Theme tab.
  view.pageMode.label = tr(STR_PICCO_PANEL_PAGE_MODE);
  view.pageMode.options = {tr(STR_PICCO_PANEL_LIGHT), tr(STR_PICCO_PANEL_DARK_INVERT)};
  view.pageMode.selected = panel::pageModeChoiceFor(SETTINGS.screenInverted);
  view.headerLabel = tr(STR_PICCO_PANEL_SHOW_HEADER);
  view.barLabel = tr(STR_PICCO_PANEL_SHOW_BAR);
  view.headerOn = panel::headerShown(SETTINGS.statusBarTitle);
  view.barOn = panel::barShown(SETTINGS.statusBarProgressBar);
  view.refreshLabel = tr(STR_PICCO_PANEL_REFRESH);
  view.refreshText = I18N.get(kRefreshIds[std::min<int>(SETTINGS.refreshFrequency, panel::kRefreshModes - 1)]);
  return view;
}

void PiccoReaderPanelActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    cancel();
    return;
  }
  // Rocker: move between the tabs.
  buttonNavigator.onNext([this] {
    tab = (tab + 1) % panel::kTabCount;
    requestUpdate();
  });
  buttonNavigator.onPrevious([this] {
    tab = (tab + panel::kTabCount - 1) % panel::kTabCount;
    requestUpdate();
  });
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (lockNextConfirmRelease) lockNextConfirmRelease = false;
    return;
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left && tab < panel::kTabCount - 1) {
    ++tab;
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right && tab > 0) {
    --tab;
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    cancel();
    return;
  }

  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return;
  using Hit = PiccoReaderPanelView::Hit;
  const auto view = buildView();
  const auto hit = PiccoReaderPanelView::hitTest(renderer, view, x, y);
  switch (hit.hit) {
    case Hit::Outside:
      cancel();
      return;
    case Hit::Tab:
      if (hit.index != tab) {
        haptic_feedback::touchAction();
        tab = hit.index;
        requestUpdate();
      }
      return;
    case Hit::Chip: {
      haptic_feedback::touchAction();
      const auto chips = panel::chipLayout(static_cast<int>(fonts.size()), currentFontIndex());
      if (hit.index < chips.chipCount) {
        applyFont(hit.index);
      } else {
        openMoreFonts();
      }
      return;
    }
    case Hit::Shrink:
      haptic_feedback::touchAction();
      stepSize(-1);
      return;
    case Hit::Grow:
      haptic_feedback::touchAction();
      stepSize(+1);
      return;
    case Hit::Segment:
      haptic_feedback::touchAction();
      chooseSegment(hit.index, hit.option);
      return;
    case Hit::Toggle:
      haptic_feedback::touchAction();
      toggleRow(hit.index);
      return;
    case Hit::Refresh:
      haptic_feedback::touchAction();
      stepRefresh();
      return;
    case Hit::Back:
      cancel();
      return;
    case Hit::Home:
      haptic_feedback::touchAction();
      finishWithAction(static_cast<int>(Action::GO_HOME));
      return;
    case Hit::Undo: {
      panel::Snapshot previous;
      if (undo.pop(previous)) {
        haptic_feedback::touchAction();
        restore(previous);
        commit();
      }
      return;
    }
    case Hit::None:
      return;
  }
}

void PiccoReaderPanelActivity::render(RenderLock&&) {
  renderer.clearScreen();
  PiccoReaderPanelView::draw(renderer, buildView());
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
