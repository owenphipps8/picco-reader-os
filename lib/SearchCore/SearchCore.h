#pragma once

#include <string>
#include <string_view>
#include <vector>

// Library search matching, over text that is already folded (library::fold: lowercase, accents removed, punctuation
// turned into single spaces). A query is split into words; a book matches when every word appears somewhere in its
// title or author, in any order, so "oz baum" finds "The Wonderful Wizard of Oz" by L. Frank Baum and a half typed
// word such as "wiz" matches as the user types. Pure code with no device dependencies (host tested: test/search_core).
namespace search {

// Words of a folded string, split on spaces. Empty for an empty or all-space string.
std::vector<std::string> splitTokens(std::string_view folded);

// "<title> <author>" as one searchable string (both already folded).
std::string haystack(std::string_view foldedTitle, std::string_view foldedAuthor);

// True when there is at least one word and every word occurs in the haystack.
bool matches(const std::vector<std::string>& tokens, std::string_view haystackText);

// True when every book matching `newer` is guaranteed to also match `older`, so the previous result list can be
// narrowed instead of rescanning the whole library. It holds when each old word is contained in some new word
// (typing more letters, or adding words). Backspacing or replacing a word does not satisfy it and needs a full scan.
bool narrows(const std::vector<std::string>& older, const std::vector<std::string>& newer);

}  // namespace search
