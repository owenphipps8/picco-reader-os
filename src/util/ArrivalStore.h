#pragma once

#include <LibraryFingerprint.h>
#include <LibraryIndexFile.h>

#include <cstdint>

// Which books arrived after the Picco Library first looked at the card (lib/ArrivalLog), stored at
// /.crosspoint/arrivals.bin. The Downloaded tab lists them, newest first. Safe to call from the render and loop tasks.
namespace ArrivalStore {

// Brings the log in line with the open library index: new books become arrivals, deleted books are dropped. The first
// ever call only records what is already there. `card` is the card fingerprint taken for this index (null when it
// could not be taken); when it equals the one saved with the log, the index is not read at all.
void update(library::LibraryIndexFile& index, const library::CardFingerprint* card);

// Arrival number of a book by clixPathHash; 0 when it is not an arrival.
uint32_t seqOf(uint64_t pathHash);

}  // namespace ArrivalStore
