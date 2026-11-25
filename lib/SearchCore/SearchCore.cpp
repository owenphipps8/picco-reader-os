#include "SearchCore.h"

namespace search {

std::vector<std::string> splitTokens(const std::string_view folded) {
  std::vector<std::string> tokens;
  size_t i = 0;
  while (i < folded.size()) {
    while (i < folded.size() && folded[i] == ' ') ++i;
    const size_t start = i;
    while (i < folded.size() && folded[i] != ' ') ++i;
    if (i > start) tokens.emplace_back(folded.substr(start, i - start));
  }
  return tokens;
}

std::string haystack(const std::string_view foldedTitle, const std::string_view foldedAuthor) {
  std::string text;
  text.reserve(foldedTitle.size() + foldedAuthor.size() + 1);
  text.append(foldedTitle);
  text.push_back(' ');
  text.append(foldedAuthor);
  return text;
}

bool matches(const std::vector<std::string>& tokens, const std::string_view haystackText) {
  if (tokens.empty()) return false;
  for (const std::string& token : tokens) {
    if (haystackText.find(token) == std::string_view::npos) return false;
  }
  return true;
}

bool narrows(const std::vector<std::string>& older, const std::vector<std::string>& newer) {
  if (older.empty() || newer.empty()) return false;
  for (const std::string& oldWord : older) {
    bool contained = false;
    for (const std::string& newWord : newer) {
      if (newWord.find(oldWord) != std::string::npos) {
        contained = true;
        break;
      }
    }
    if (!contained) return false;
  }
  return true;
}

}  // namespace search
