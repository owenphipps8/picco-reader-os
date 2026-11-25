#pragma once

#include <GfxRenderer.h>
#include <KeyboardModel.h>

#include <string>
#include <vector>

// Picco Search screen below the header (design/screenshots/05_search.png, prototype.html R.search): the search field,
// a hint or up to five result rows, and the on-screen keyboard. Geometry is measured from the mockup and checked
// against it by test/test_picco_search.py. The search icon is also drawn by the Library header.
namespace PiccoSearchView {

constexpr int kScreenWidth = 480;

// Field: 2 px frame, 10 px corners, magnifier at the left, text, caret, and a clear button once text exists.
constexpr int kFieldX = 18;
constexpr int kFieldY = 104;
constexpr int kFieldWidth = 444;
constexpr int kFieldHeight = 52;
constexpr int kFieldFrame = 2;
constexpr int kFieldRadius = 10;
constexpr int kFieldIconSize = 24;
constexpr int kFieldIconCenterX = 44;
constexpr int kTextX = 65;
constexpr int kCaretWidth = 2;
constexpr int kCaretHeight = 24;
constexpr int kCaretY = 119;  // top row of the caret in the mockup (field centre 130, caret 24 rows)
constexpr int kClearCenterX = 437;
constexpr int kClearSize = 24;
constexpr int kClearTapSize = 44;

// Body under the field.
constexpr int kBodyTop = 156;
constexpr int kHintCenterY = 189;
constexpr int kNoMatchCenterY = 188;
constexpr int kRowHeight = 56;
constexpr int kMaxResults = 5;
constexpr int kRowLeft = 18;
constexpr int kRowWidth = 444;

struct Result {
  std::string title;
  std::string author;
  std::string status;  // "Unread", "42%" or "Read"
};

struct View {
  const std::string* query = nullptr;
  const std::vector<Result>* results = nullptr;
  bool searched = false;  // a non empty query was run; with no results the body says so
  pkb::State keyboard;
  const std::vector<pkb::Key>* layout = nullptr;
};

void draw(const GfxRenderer& renderer, const View& view);

// A magnifier of `size` px (24 in the field, 28 in the Library header) centered on a point.
void drawSearchIcon(const GfxRenderer& renderer, int centerX, int centerY, int size);

// Hit tests; -1 when the point is on nothing.
int resultAt(int x, int y, int resultCount);
bool clearAt(int x, int y);

}  // namespace PiccoSearchView
