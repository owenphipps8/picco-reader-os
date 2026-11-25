#pragma once

#include <algorithm>

// Layout rules of the Picco reading page chrome (design/screenshots/21_reader.png): a header band above the text and a
// footer below it. Pure integer code with no device dependencies, so it is unit tested on the host
// (test/reader_chrome). The numbers are measured from the mockup and checked by test/test_picco_reader.py.
namespace readerchrome {

constexpr int kSideMargin = 18;      // header and footer inset on both sides
constexpr int kHeaderHeight = 40;    // rule included: the rule is row 39
constexpr int kHeaderRuleY = 39;
constexpr int kTextTopWithHeader = 54;  // header plus 14 px before the first line of text
constexpr int kTextTopPlain = 14;       // header off: the same 14 px spacer the mockup keeps
constexpr int kFooterReserve = 48;      // page text, 5 px gap, 7 px bar and padding, counted from the bottom edge
constexpr int kLaneReserve = 36;        // footer text only (battery or clock enabled, progress footer off)
constexpr int kPlainBottom = 14;        // nothing in the footer
constexpr int kHeaderCapCenterY = 19;   // ink center of capitals in the header text
constexpr int kFooterCapCenterFromBottom = 34;  // footer text, with the bar
constexpr int kLaneCapCenterFromBottom = 20;    // footer text without the bar
constexpr int kBarTopFromBottom = 19;           // top row of the bar
constexpr int kBarHeight = 7;
constexpr int kBarRadius = 3;
constexpr int kTextGap = 10;       // between header texts, and between footer items
constexpr int kRibbonRight = 22;   // ribbon right edge, from the screen's right edge
constexpr int kRibbonWidth = 18;
constexpr int kRibbonHeight = 30;
constexpr int kRibbonPad = 26;     // header text keeps clear of the ribbon: ribbon width plus 8

// Top margin of the page text: never less than what the reader already uses, never less than the chrome band.
inline int topMargin(const int existing, const bool headerOn) {
  return std::max(existing, headerOn ? kTextTopWithHeader : kTextTopPlain);
}

// Bottom margin of the page text, counted from the bottom edge.
inline int bottomMargin(const int existing, const bool footerOn, const bool laneOn) {
  return std::max(existing, footerOn ? kFooterReserve : laneOn ? kLaneReserve : kPlainBottom);
}

// Widths for the two header texts inside `available`: the right text keeps up to half the room, the left text takes
// what remains, and together they never exceed `available - gap`.
struct HeaderWidths {
  int left = 0;
  int right = 0;
};

inline HeaderWidths headerWidths(const int available, const int leftNatural, const int rightNatural, const int gap) {
  const int room = std::max(0, available - gap);
  HeaderWidths w;
  if (leftNatural + rightNatural <= room) {
    w.left = leftNatural;
    w.right = rightNatural;
    return w;
  }
  w.right = std::min(rightNatural, std::max(room / 2, room - leftNatural));
  w.left = std::min(leftNatural, room - w.right);
  return w;
}

// Filled part of a progress bar, in pixels, for a percentage clamped to 0..100.
inline int barFill(const int innerWidth, const int percent) {
  const int p = std::min(100, std::max(0, percent));
  return std::max(0, innerWidth) * p / 100;
}

// Percentage for display: rounds half up, clamped. Takes tenths so no float is needed on the device.
inline int roundedPercent(const int tenths) { return std::min(100, std::max(0, (tenths + 5) / 10)); }

// Reading pace for the "time left in chapter" estimate. The pace is seconds per page, learned from the reader's own
// forward page turns (one page at a time, within a plausible reading time) and smoothed; until then a default is used.
constexpr int kDefaultSecondsPerPage = 45;
constexpr int kMinPageSeconds = 5;
constexpr int kMaxPageSeconds = 180;

inline int updatePace(const int paceSeconds, const int elapsedSeconds) {
  if (elapsedSeconds < kMinPageSeconds || elapsedSeconds > kMaxPageSeconds) return paceSeconds;
  return (paceSeconds * 3 + elapsedSeconds + 2) / 4;
}

// Whole minutes left for `pagesLeft` pages at `paceSeconds` per page, rounded up. Zero when nothing is left.
inline int minutesLeft(const int pagesLeft, const int paceSeconds) {
  if (pagesLeft <= 0 || paceSeconds <= 0) return 0;
  return (pagesLeft * paceSeconds + 59) / 60;
}

// Which header texts a title mode shows. Modes match STATUS_BAR_TITLE: 0 book, 1 chapter, 2 hide, 3 both.
struct HeaderSelection {
  bool book = false;
  bool chapter = false;
};

inline HeaderSelection headerSelection(const int titleMode) {
  HeaderSelection h;
  h.book = titleMode == 0 || titleMode == 3;
  h.chapter = titleMode == 1 || titleMode == 3;
  return h;
}

// Left footer text: 0 none, 1 time left in chapter, 2 "Page n of N". Time left wins when both are enabled.
inline int leftTextKind(const bool timeLeft, const bool pageCount) { return timeLeft ? 1 : pageCount ? 2 : 0; }

// Progress bar height for the thickness setting (0 thin, 1 normal, 2 thick). Normal is the mockup's 7 px; the bar's
// bottom edge stays put so the text above it never moves.
inline int barHeightFor(const int thickness) { return thickness <= 0 ? 5 : thickness == 1 ? 7 : 9; }

// Chapter progress in tenths of a percent, for the chapter progress bar.
inline int chapterTenths(const int page, const int pageCount) {
  if (pageCount <= 0) return 0;
  return std::min(1000, std::max(0, page * 1000 / pageCount));
}

}  // namespace readerchrome
