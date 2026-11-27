#pragma once

#include <cstdint>
#include <string>

// Per-book notes attached to highlighted words, kept beside (not inside) the clippings store so that store's synced
// binary format is untouched. File: /.crosspoint/notes/<flat book name>.notes, one record per line, see DictPopupCore.h.
namespace WordNotes {

std::string pathFor(const std::string& bookPath);

// Adds or replaces the note on the word at [start, end). An empty text removes it. Returns false on a storage failure
// or when the per-book note limit is reached.
bool save(const std::string& bookPath, uint32_t start, uint32_t end, const std::string& text);

// Returns the note text for the word, or an empty string.
std::string find(const std::string& bookPath, uint32_t start, uint32_t end);

}  // namespace WordNotes
