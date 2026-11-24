#pragma once

#include <LibraryIndexFile.h>
#include <SeriesCore.h>

#include <functional>
#include <vector>

// Device side of the Picco Library's series data (the pure rules are in lib/SeriesIndex/SeriesCore).
// The sidecar lives next to the library index at /.crosspoint/series.bin.
namespace SeriesStore {

// Read the saved sidecar. With `keepUnnamed` false only books that are in a series are kept in memory. Returns false
// when the file is missing or fails validation; `out` is then empty.
bool load(std::vector<series::Entry>& out, bool keepUnnamed);

// Bring the sidecar in line with `index`. Books whose path hash, size and modification time are unchanged keep their
// saved entry; the rest have their EPUB metadata read (the OPF only, never the book body). `progress` gets 0..100.
// On success `out` holds the named entries only. Returns false if the file could not be written.
bool refresh(library::LibraryIndexFile& index, std::vector<series::Entry>& out,
             const std::function<void(int)>& progress);

// The library in the given display order, one series::Book per row.
bool collectBooks(library::LibraryIndexFile& index, library::SortOrder order, std::vector<series::Book>& books);

}  // namespace SeriesStore
