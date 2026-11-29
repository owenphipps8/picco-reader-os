#pragma once

#include <GfxRenderer.h>

#include <cstdint>

#include <HomeRecentsCore.h>

#include "RecentBooksStore.h"
#include "components/themes/BaseTheme.h"

// Picco Home screen (design/screenshots/02_home.png, design/prototype.html R.home): a Currently Reading card, a
// row of the three previous books (cover, progress bar, percent), and a five-icon dock. The covers row is a
// requested change to the mockup's text lines; its numbers live in lib/HomeRecents/HomeRecentsCore.h. Layout constants come from the mockup, measured pixel for pixel,
// and tests/test_picco_home.py checks them against the image and the prototype CSS.
namespace PiccoHome {

// Flat selection order (prefixed: SETTINGS is a project macro), shared by drawing, touch and the rocker: the card button first, then the dock left to right.
enum Item : int {
  ITEM_PRIMARY = 0,
  ITEM_RECENT_0,
  ITEM_RECENT_1,
  ITEM_RECENT_2,
  ITEM_LIBRARY,
  ITEM_FOLDER,
  ITEM_SYNC,
  ITEM_APPS,
  ITEM_SETTINGS,
  ITEM_COUNT
};
constexpr int kDockCount = 5;

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kInsetX = 18;

// Currently Reading card.
constexpr int kCardY = 66;
constexpr int kCardWidth = 444;
constexpr int kCardHeight = 218;
constexpr int kCardBorder = 2;
constexpr int kCardRadius = 10;
constexpr int kCoverX = 37;
constexpr int kCoverY = 85;
constexpr int kCoverWidth = 128;
constexpr int kCoverHeight = 180;  // also the cover thumb generation height
constexpr int kTextX = 183;
constexpr int kTextRight = 442;
constexpr int kHeadingCenterY1 = 104;
constexpr int kHeadingCenterY2 = 135;
constexpr int kSubCenterY = 169;
constexpr int kTitleCenterY = 196;
constexpr int kButtonY = 219;
constexpr int kButtonHeight = 46;
constexpr int kButtonRadius = 10;
constexpr int kButtonBorder = 2;
constexpr int kButtonPadX = 16;

// Library Activity.
constexpr int kRuleY = 324;
constexpr int kRuleThickness = 2;
constexpr int kActivityHeadingCenterY = 367;
constexpr int kActivityLineCenterY = 408;
constexpr int kActivityLinePitch = 34;

// Dock.
constexpr int kDockRuleY = 700;
constexpr int kDockColumnWidth = kScreenWidth / kDockCount;
constexpr int kDockIconSize = 48;
constexpr int kDockIconY = 712;
constexpr int kDockLabelCenterY = 776;
constexpr int kDockRingInset = 6;

struct Content {
  const RecentBook* book = nullptr;  // most recent book, or nullptr when there is none
  int progress = -1;                 // saved percentage, -1 when unknown
  bool koreaderSyncOn = false;       // KOReader credentials are configured
  // Covers row: the books read before the card's book, newest first, with their saved percentage (-1 unknown).
  const RecentBook* recents[homerecents::kCount] = {};
  int recentProgress[homerecents::kCount] = {-1, -1, -1};
  int recentCount = 0;
};

// Draws everything below the status strip. selected is an Item; negative selects nothing.
void draw(const GfxRenderer& renderer, const Content& content, int selected);

// Hit rectangles, derived from the same constants and label widths the drawing uses.
Rect coverRect();
Rect primaryButtonRect(const GfxRenderer& renderer, bool hasBook);

}  // namespace PiccoHome
