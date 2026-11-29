#pragma once

// Pure core of the Picco Home "Library Activity" covers row: the three books read before the Currently Reading
// card, each as a cover with a progress bar and percentage under it. Column placement, progress bar fill, touch
// hit testing and rocker stepping that skips covers which are not there. No device calls, so the host test covers it.
namespace homerecents {

constexpr int kCount = 3;  // covers shown, always the books after the card's book
constexpr int kInsetX = 18;
constexpr int kRowWidth = 444;
constexpr int kCoverWidth = 128;
constexpr int kCoverHeight = 180;
constexpr int kCoversTop = 392;
constexpr int kBarGap = 12;  // clear space between the cover and its bar
constexpr int kBarHeight = 10;
constexpr int kBarBorder = 2;
constexpr int kPercentCenterY = 618;
constexpr int kPercentHalfHeight = 12;  // touch area runs this far below the percentage center
constexpr int kSyncCenterY = 664;       // KOReader line when covers are showing

constexpr int kColumnGap = (kRowWidth - kCount * kCoverWidth) / (kCount - 1);
constexpr int kColumnStep = kCoverWidth + kColumnGap;
constexpr int kBarTop = kCoversTop + kCoverHeight + kBarGap;
constexpr int kTouchBottom = kPercentCenterY + kPercentHalfHeight;

// Covers to draw for the number of books loaded: the card takes the first, the rest fill the row.
constexpr int coverCount(const int loadedBooks) {
  const int rest = loadedBooks - 1;
  return rest < 0 ? 0 : (rest > kCount ? kCount : rest);
}

constexpr int coverX(const int slot) { return kInsetX + slot * kColumnStep; }

// Width of the filled part of a bar whose inside is innerWidth wide. Unknown (negative) and zero show an empty bar.
constexpr int barFill(const int percent, const int innerWidth) {
  if (percent <= 0) return 0;
  if (percent >= 100) return innerWidth;
  return innerWidth * percent / 100;
}

// Slot under a point (cover, bar or percentage), or -1.
constexpr int slotAt(const int x, const int y, const int count) {
  if (y < kCoversTop || y >= kTouchBottom || x < kInsetX) return -1;
  const int slot = (x - kInsetX) / kColumnStep;
  if (slot >= count || slot >= kCount) return -1;
  if ((x - kInsetX) % kColumnStep >= kCoverWidth) return -1;
  return slot;
}

// Next selectable Home item in direction step (+1 or -1), wrapping, skipping cover items that have no cover.
// Items firstCover .. firstCover + kCount - 1 are the cover items.
constexpr int stepItem(const int current, const int step, const int itemCount, const int firstCover,
                       const int shownCovers) {
  int item = current;
  for (int guard = 0; guard < itemCount; ++guard) {
    item = (item + step + itemCount) % itemCount;
    const bool isCover = item >= firstCover && item < firstCover + kCount;
    if (!isCover || item - firstCover < shownCovers) return item;
  }
  return current;
}

}  // namespace homerecents
