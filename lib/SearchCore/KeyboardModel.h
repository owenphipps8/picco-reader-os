#pragma once

#include <cstddef>
#include <string>
#include <vector>

// The Picco on-screen keyboard (design/screenshots/05_search.png, prototype.html kb()): layout, hit testing and what
// each key does to the text. Geometry is measured from the mockup and checked against it by test/test_picco_search.py.
// Pure code with no device dependencies (host tested: test/search_core). Drawing is in PiccoSearchView.
namespace pkb {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kPanelTop = 557;  // 1 px rule, then the key area down to the screen bottom
constexpr int kKeyHeight = 52;
constexpr int kKeyWidth = 42;
constexpr int kNumericRowThreeKeyWidth = 40;  // nine symbols plus delete must fit the 480 px width
constexpr int kKeyGap = 4;
constexpr int kWideWidth = 64;   // shift, delete, ?123
constexpr int kSpaceWidth = 236;
constexpr int kGoWidth = 118;
constexpr int kRowTop0 = 568;
constexpr int kRowPitch = 56;
constexpr int kRows = 4;
constexpr size_t kMaxTextBytes = 64;

enum class Action { Char, Shift, Delete, Space, Symbols, Go };

struct Key {
  Action action = Action::Char;
  char ch = 0;  // the lowercase or symbol character for Action::Char
  int x = 0;
  int y = 0;
  int w = 0;
  int h = kKeyHeight;
};

struct State {
  bool shift = false;    // one shot: cleared after a letter
  bool numeric = false;  // ?123 layer
};

std::vector<Key> buildLayout(bool numeric);

// Key under a point. Each key also owns half of the gap around it, so a tap between two keys is never lost.
const Key* keyAt(const std::vector<Key>& layout, int x, int y);

struct Result {
  bool textChanged = false;
  bool stateChanged = false;
  bool go = false;
};

// Applies a key to the text. Characters are ASCII; letters are uppercased while shift is on.
Result apply(const Key& key, State& state, std::string& text);

// The character a Char key shows and types in the current state.
char shownChar(const Key& key, const State& state);

}  // namespace pkb
