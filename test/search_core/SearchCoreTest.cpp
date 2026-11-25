// Host test for lib/SearchCore (matching and the on-screen keyboard model), using the real library::fold.
// No arguments: self checks. "--layout alpha|num": prints "action<TAB>char<TAB>x<TAB>y<TAB>w<TAB>h" per key.
// "--search <query>": reads "title<TAB>author" lines on stdin, prints the 0 based line numbers that match.
#include <KeyboardModel.h>
#include <LibraryText.h>
#include <SearchCore.h>

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);        \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static bool hit(const std::string& query, const std::string& title, const std::string& author) {
  return search::matches(search::splitTokens(library::fold(query)),
                         search::haystack(library::fold(title), library::fold(author)));
}

static void testMatching() {
  const std::string t = "The Wonderful Wizard of Oz";
  const std::string a = "L. Frank Baum";
  CHECK(hit("oz", t, a));
  CHECK(hit("OZ", t, a));
  CHECK(hit("wiz", t, a));           // half typed word
  CHECK(hit("baum oz", t, a));       // any order, across title and author
  CHECK(hit("frank wonderful", t, a));
  CHECK(!hit("oz tolkien", t, a));
  CHECK(!hit("", t, a));
  CHECK(!hit("   ", t, a));
  CHECK(hit("  oz   baum ", t, a));  // extra spaces
  CHECK(hit("frank baum", t, a));
  // Accents and punctuation fold away on both sides.
  CHECK(hit("soren", "Soren Kierkegaard", "x"));
  CHECK(hit("cafe", "Caf\xC3\xA9 Society", "Anne Author"));
  CHECK(hit("cafe", "Cafe\xCC\x81 Society", "Anne Author"));  // decomposed accent
  CHECK(hit("o'brien", "The Complete O'Brien", "Flann"));
  CHECK(hit("hyphen word", "Hyphen-Word Tales", "Anon"));
  CHECK(!hit("zzz", t, a));
}

static void testTokens() {
  CHECK(search::splitTokens("").empty());
  CHECK(search::splitTokens("   ").empty());
  CHECK(search::splitTokens("a bc  d").size() == 3);
  CHECK(search::splitTokens(" oz ")[0] == "oz");
}

static void testNarrowing() {
  using search::narrows;
  using search::splitTokens;
  CHECK(narrows(splitTokens("oz"), splitTokens("ozm")));        // more letters
  CHECK(narrows(splitTokens("oz"), splitTokens("oz baum")));    // another word
  CHECK(narrows(splitTokens("oz baum"), splitTokens("oz bau")) == false);  // fewer letters: not a subset guarantee
  CHECK(!narrows(splitTokens("ozm"), splitTokens("oz")));       // backspace
  CHECK(!narrows(splitTokens("oz"), splitTokens("wiz")));       // replaced
  CHECK(!narrows({}, splitTokens("oz")));
  CHECK(!narrows(splitTokens("oz"), {}));
  // The guarantee itself, over a small corpus: whenever narrows() says yes, matches(new) implies matches(old).
  const char* corpus[] = {"wizard of oz baum", "ozma of oz baum", "dracula stoker", "moby dick melville", "oz", ""};
  const char* queries[] = {"oz", "ozm", "oz b", "oz baum", "wiz", "wizard", "o", "ma", "dick", "dracula st"};
  for (const char* a : queries) {
    for (const char* b : queries) {
      const auto ta = search::splitTokens(a);
      const auto tb = search::splitTokens(b);
      if (!search::narrows(ta, tb)) continue;
      for (const char* h : corpus) {
        if (search::matches(tb, h)) CHECK(search::matches(ta, h));
      }
    }
  }
}

static void testKeyboard() {
  using namespace pkb;
  for (const bool numeric : {false, true}) {
    const auto layout = buildLayout(numeric);
    for (const Key& k : layout) {
      CHECK(k.x >= 0 && k.x + k.w <= kScreenWidth);
      CHECK(k.y >= kPanelTop && k.y + k.h <= kScreenHeight);
      // The key's own centre hits itself.
      const Key* found = keyAt(layout, k.x + k.w / 2, k.y + k.h / 2);
      CHECK(found != nullptr && found->x == k.x && found->y == k.y);
    }
    // No two keys overlap.
    for (size_t i = 0; i < layout.size(); ++i) {
      for (size_t j = i + 1; j < layout.size(); ++j) {
        const Key& a = layout[i];
        const Key& b = layout[j];
        const bool overlap = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
        CHECK(!overlap);
      }
    }
    // Gaps belong to a neighbour: sweep a row and every x resolves to a key.
    for (int x = layout.front().x; x < layout.front().x + 10 * kKeyWidth + 9 * kKeyGap; ++x) {
      CHECK(keyAt(layout, x, kRowTop0 + 20) != nullptr);
    }
    CHECK(keyAt(layout, 240, kPanelTop - 5) == nullptr);
  }
  CHECK(buildLayout(false).size() == 10 + 9 + 7 + 2 + 3);
  CHECK(buildLayout(true).size() == 10 + 10 + 9 + 1 + 3);

  // Typing: letters, shift is one shot, delete, space, symbols layer, go.
  const auto alpha = buildLayout(false);
  const auto find = [&](const std::vector<Key>& l, Action a, char c = 0) {
    for (const Key& k : l) if (k.action == a && (a != Action::Char || k.ch == c)) return k;
    return Key{};
  };
  State st;
  std::string text;
  apply(find(alpha, Action::Char, 'o'), st, text);
  apply(find(alpha, Action::Char, 'z'), st, text);
  CHECK(text == "oz");
  CHECK(apply(find(alpha, Action::Shift), st, text).stateChanged && st.shift);
  apply(find(alpha, Action::Char, 'b'), st, text);
  CHECK(text == "ozB" && !st.shift);
  apply(find(alpha, Action::Char, 'a'), st, text);
  CHECK(text == "ozBa");
  apply(find(alpha, Action::Space), st, text);
  CHECK(text == "ozBa ");
  apply(find(alpha, Action::Delete), st, text);
  apply(find(alpha, Action::Delete), st, text);
  CHECK(text == "ozB");
  std::string empty;
  CHECK(!apply(find(alpha, Action::Delete), st, empty).textChanged);
  CHECK(apply(find(alpha, Action::Symbols), st, text).stateChanged && st.numeric);
  const auto num = buildLayout(true);
  apply(find(num, Action::Char, '7'), st, text);
  CHECK(text == "ozB7");
  CHECK(!apply(find(num, Action::Shift), st, text).stateChanged);  // no shift key in the symbols layer anyway
  CHECK(apply(find(num, Action::Go), st, text).go);
  // Length cap.
  std::string full(kMaxTextBytes, 'x');
  CHECK(!apply(find(alpha, Action::Char, 'q'), st, full).textChanged);
  CHECK(!apply(find(alpha, Action::Space), st, full).textChanged);
  CHECK(apply(find(alpha, Action::Delete), st, full).textChanged);
}

int main(int argc, char** argv) {
  if (argc > 2 && std::strcmp(argv[1], "--layout") == 0) {
    const auto layout = pkb::buildLayout(std::strcmp(argv[2], "num") == 0);
    const char* names[] = {"char", "shift", "delete", "space", "symbols", "go"};
    for (const auto& k : layout) {
      std::printf("%s\t%c\t%d\t%d\t%d\t%d\n", names[static_cast<int>(k.action)], k.ch == 0 ? '-' : k.ch, k.x, k.y, k.w,
                  k.h);
    }
    return 0;
  }
  if (argc > 2 && std::strcmp(argv[1], "--search") == 0) {
    const auto tokens = search::splitTokens(library::fold(argv[2]));
    std::string line;
    int n = 0;
    while (std::getline(std::cin, line)) {
      const size_t tab = line.find('\t');
      const std::string title = line.substr(0, tab);
      const std::string author = tab == std::string::npos ? "" : line.substr(tab + 1);
      if (search::matches(tokens, search::haystack(library::fold(title), library::fold(author)))) std::printf("%d\n", n);
      ++n;
    }
    return 0;
  }
  testMatching();
  testTokens();
  testNarrowing();
  testKeyboard();
  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
