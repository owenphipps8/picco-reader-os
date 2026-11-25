#pragma once

#include <cstdint>
#include <cstring>

// Pure integer core of the Picco Font / Layout / Theme panel. The panel offers three-way choices where CrossPoint
// stores finer values, so each choice maps to one stored value and back by nearest match.
namespace readerpanel {

constexpr int kTabCount = 3;
constexpr int kMaxChips = 3;  // typeface chips before the More chip
constexpr int kUndoDepth = 16;

// CrossPoint's LINE_COMPRESSION enum, as a percent of the font size.
constexpr int kLineSpacingPercent[] = {100, 110, 120, 130, 145, 160, 175};
constexpr int kLineSpacingSlots = 7;
// Panel choices 1.2 / 1.4 / 1.6 map to the 120, 145 and 160 slots.
constexpr int kLineChoiceSlot[] = {2, 4, 5};
constexpr int kLineChoices = 3;

constexpr int kMarginPx[] = {5, 20, 40};  // Narrow, Medium, Wide
constexpr int kMarginChoices = 3;

constexpr int kParagraphChoices = 2;  // None, Small (CrossPoint has one extra-spacing toggle)
constexpr int kAlignChoices = 2;      // Justify, Left

// Theme tab. Header and progress bar are on/off here; CrossPoint stores richer modes (Customise Status Bar keeps them).
constexpr int kTitleBook = 0;      // STATUS_BAR_TITLE: BOOK_TITLE
constexpr int kTitleHide = 2;      // STATUS_BAR_TITLE: HIDE_TITLE
constexpr int kBarBook = 0;        // STATUS_BAR_PROGRESS_BAR: BOOK_PROGRESS
constexpr int kBarHide = 2;        // STATUS_BAR_PROGRESS_BAR: HIDE_PROGRESS
constexpr int kRefreshModes = 6;   // REFRESH_FREQUENCY: 1, 5, 10, 15, 30 pages, never

inline int absInt(int v) { return v < 0 ? -v : v; }

// Slot of the stored line spacing -> panel choice 0..2, the nearest by percent.
inline int lineChoiceFor(int slot) {
  if (slot < 0) slot = 0;
  if (slot >= kLineSpacingSlots) slot = kLineSpacingSlots - 1;
  const int percent = kLineSpacingPercent[slot];
  int best = 0;
  for (int i = 1; i < kLineChoices; ++i) {
    if (absInt(kLineSpacingPercent[kLineChoiceSlot[i]] - percent) < absInt(kLineSpacingPercent[kLineChoiceSlot[best]] - percent)) best = i;
  }
  return best;
}
inline int lineSlotFor(int choice) {
  if (choice < 0) choice = 0;
  if (choice >= kLineChoices) choice = kLineChoices - 1;
  return kLineChoiceSlot[choice];
}

inline int marginChoiceFor(int px) {
  int best = 0;
  for (int i = 1; i < kMarginChoices; ++i) {
    if (absInt(kMarginPx[i] - px) < absInt(kMarginPx[best] - px)) best = i;
  }
  return best;
}
inline int marginPxFor(int choice) {
  if (choice < 0) choice = 0;
  if (choice >= kMarginChoices) choice = kMarginChoices - 1;
  return kMarginPx[choice];
}

inline int paragraphChoiceFor(int extraSpacing) { return extraSpacing ? 1 : 0; }
inline int paragraphValueFor(int choice) { return choice == 1 ? 1 : 0; }

// Stored alignment 0 = justify, 1 = left; the others (center, right, book style) select neither segment.
inline int alignChoiceFor(int stored) { return stored == 0 || stored == 1 ? stored : -1; }

inline bool headerShown(int title) { return title != kTitleHide; }
// Turning the header on from hidden picks the book title; turning it off hides it.
inline int titleAfterToggle(int title) { return headerShown(title) ? kTitleHide : kTitleBook; }
inline bool barShown(int bar) { return bar != kBarHide; }
inline int barAfterToggle(int bar) { return barShown(bar) ? kBarHide : kBarBook; }
// Page mode: 0 light, 1 dark invert (the stored night mode flag).
inline int pageModeChoiceFor(int inverted) { return inverted ? 1 : 0; }
inline int invertedFor(int choice) { return choice == 1 ? 1 : 0; }
// The refresh chip steps to the next mode and wraps.
inline int nextRefreshMode(int mode) {
  if (mode < 0 || mode >= kRefreshModes - 1) return 0;
  return mode + 1;
}

// Swipe-up that opens the panel: it starts in the bottom 14% of the screen and in the left or right third.
inline bool isPanelSwipe(int startX, int startY, int width, int height) {
  if (width <= 0 || height <= 0) return false;
  if (startY < 0 || startY >= height || startX < 0 || startX >= width) return false;
  const bool bottom = startY * 100 >= height * 86;
  const bool side = startX * 3 < width || startX * 3 >= width * 2;
  return bottom && side;
}

// Step an index through a list of `count` entries, stopping at both ends.
inline int stepIndex(int count, int index, int direction) {
  if (count <= 0) return 0;
  int next = index + direction;
  if (next < 0) next = 0;
  if (next > count - 1) next = count - 1;
  return next;
}

// Index of the entry nearest to `value` in an ascending list.
inline int nearestIndex(const uint8_t* values, int count, int value) {
  int best = 0;
  for (int i = 1; i < count; ++i) {
    if (absInt(values[i] - value) < absInt(values[best] - value)) best = i;
  }
  return best;
}

// Typeface chips: the first kMaxChips families show as chips, anything else is shown through the More chip.
struct ChipLayout {
  int chipCount = 0;          // chips for families 0..chipCount-1
  bool moreSelected = false;  // the current family is not among the chips
};
inline ChipLayout chipLayout(int familyCount, int currentFamily) {
  ChipLayout out;
  out.chipCount = familyCount < kMaxChips ? familyCount : kMaxChips;
  out.moreSelected = currentFamily >= out.chipCount;
  return out;
}

// Everything Undo restores. Font name empty means a built-in family.
struct Snapshot {
  uint8_t fontFamily = 0;
  char sdFontName[32] = {0};
  uint8_t pointSize = 0;
  uint8_t lineSpacing = 0;
  uint8_t paragraphAlignment = 0;
  uint8_t screenMargin = 0;
  uint8_t extraParagraphSpacing = 0;
  uint8_t screenInverted = 0;
  uint8_t statusBarTitle = 0;
  uint8_t statusBarProgressBar = 0;
  uint8_t refreshFrequency = 0;

  bool operator==(const Snapshot& o) const {
    return fontFamily == o.fontFamily && std::strncmp(sdFontName, o.sdFontName, sizeof(sdFontName)) == 0 &&
           pointSize == o.pointSize && lineSpacing == o.lineSpacing && paragraphAlignment == o.paragraphAlignment &&
           screenMargin == o.screenMargin && extraParagraphSpacing == o.extraParagraphSpacing &&
           screenInverted == o.screenInverted && statusBarTitle == o.statusBarTitle &&
           statusBarProgressBar == o.statusBarProgressBar && refreshFrequency == o.refreshFrequency;
  }
  bool operator!=(const Snapshot& o) const { return !(*this == o); }
};

// Bounded undo stack: the oldest entry is dropped when full.
class UndoStack {
 public:
  bool empty() const { return count == 0; }
  int size() const { return count; }
  // Records `before` unless it equals the newest entry.
  void push(const Snapshot& before) {
    if (count > 0 && items[count - 1] == before) return;
    if (count == kUndoDepth) {
      for (int i = 1; i < kUndoDepth; ++i) items[i - 1] = items[i];
      --count;
    }
    items[count++] = before;
  }
  bool pop(Snapshot& out) {
    if (count == 0) return false;
    out = items[--count];
    return true;
  }

 private:
  Snapshot items[kUndoDepth];
  int count = 0;
};

}  // namespace readerpanel
