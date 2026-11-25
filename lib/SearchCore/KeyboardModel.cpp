#include "KeyboardModel.h"

namespace pkb {

namespace {

void addRow(std::vector<Key>& keys, const int row, const char* chars, const int keyWidth, const bool shiftLeft,
            const bool deleteRight) {
  size_t count = 0;
  while (chars[count] != '\0') ++count;
  int total = static_cast<int>(count) * keyWidth + (static_cast<int>(count) - 1) * kKeyGap;
  if (shiftLeft) total += kWideWidth + kKeyGap;
  if (deleteRight) total += kWideWidth + kKeyGap;
  int x = (kScreenWidth - total) / 2;
  const int y = kRowTop0 + row * kRowPitch;
  if (shiftLeft) {
    keys.push_back(Key{Action::Shift, 0, x, y, kWideWidth, kKeyHeight});
    x += kWideWidth + kKeyGap;
  }
  for (size_t i = 0; i < count; ++i) {
    keys.push_back(Key{Action::Char, chars[i], x, y, keyWidth, kKeyHeight});
    x += keyWidth + kKeyGap;
  }
  if (deleteRight) keys.push_back(Key{Action::Delete, 0, x, y, kWideWidth, kKeyHeight});
}

}  // namespace

std::vector<Key> buildLayout(const bool numeric) {
  std::vector<Key> keys;
  keys.reserve(34);
  if (numeric) {
    addRow(keys, 0, "1234567890", kKeyWidth, false, false);
    addRow(keys, 1, "-/:;()$&@.", kKeyWidth, false, false);
    addRow(keys, 2, ",?!'#%*+=", kNumericRowThreeKeyWidth, false, true);
  } else {
    addRow(keys, 0, "qwertyuiop", kKeyWidth, false, false);
    addRow(keys, 1, "asdfghjkl", kKeyWidth, false, false);
    addRow(keys, 2, "zxcvbnm", kKeyWidth, true, true);
  }
  const int total = kWideWidth + kKeyGap + kSpaceWidth + kKeyGap + kGoWidth;
  int x = (kScreenWidth - total) / 2;
  const int y = kRowTop0 + 3 * kRowPitch;
  keys.push_back(Key{Action::Symbols, 0, x, y, kWideWidth, kKeyHeight});
  x += kWideWidth + kKeyGap;
  keys.push_back(Key{Action::Space, ' ', x, y, kSpaceWidth, kKeyHeight});
  x += kSpaceWidth + kKeyGap;
  keys.push_back(Key{Action::Go, 0, x, y, kGoWidth, kKeyHeight});
  return keys;
}

const Key* keyAt(const std::vector<Key>& layout, const int x, const int y) {
  constexpr int half = kKeyGap / 2;
  for (const Key& key : layout) {
    if (x >= key.x - half && x < key.x + key.w + half && y >= key.y - half && y < key.y + key.h + half) return &key;
  }
  return nullptr;
}

char shownChar(const Key& key, const State& state) {
  if (key.ch >= 'a' && key.ch <= 'z' && state.shift && !state.numeric) return static_cast<char>(key.ch - 'a' + 'A');
  return key.ch;
}

Result apply(const Key& key, State& state, std::string& text) {
  Result result;
  switch (key.action) {
    case Action::Shift:
      if (!state.numeric) {
        state.shift = !state.shift;
        result.stateChanged = true;
      }
      break;
    case Action::Symbols:
      state.numeric = !state.numeric;
      state.shift = false;
      result.stateChanged = true;
      break;
    case Action::Delete:
      if (!text.empty()) {
        text.pop_back();
        result.textChanged = true;
      }
      break;
    case Action::Space:
      if (text.size() < kMaxTextBytes) {
        text.push_back(' ');
        result.textChanged = true;
      }
      break;
    case Action::Go:
      result.go = true;
      break;
    case Action::Char:
      if (text.size() < kMaxTextBytes) {
        text.push_back(shownChar(key, state));
        result.textChanged = true;
        if (state.shift) {
          state.shift = false;
          result.stateChanged = true;
        }
      }
      break;
  }
  return result;
}

}  // namespace pkb
