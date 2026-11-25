#pragma once

#include <string>

// Books marked as read from the Picco Library menu (lib/FinishedSet), stored at /.crosspoint/finished.bin. A marked
// book reports 100% progress and counts as started everywhere the Library reads progress (util/BookProgress). The
// reader's own progress files are never touched. Safe to call from the render and loop tasks.
namespace FinishedStore {

bool isFinished(const std::string& bookPath);
// Marks or unmarks a book and saves. Returns false when the file could not be written.
bool setFinished(const std::string& bookPath, bool finished);

}  // namespace FinishedStore
