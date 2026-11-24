#pragma once

#include <string>

// Saved reading percentage, or -1 when unavailable. Never builds reading caches.
int loadBookProgress(const std::string& path);

// True when the book has saved progress beyond its start. Cheap: reads only progress.bin, never loads the book, so it
// is safe to run over a whole library. A missing file, an unreadable file or a book at its first page is "not started".
bool hasReadingStarted(const std::string& path);
