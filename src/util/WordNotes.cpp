#include "WordNotes.h"

#include <DictPopupCore.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <vector>


namespace {
constexpr char NOTES_DIR[] = "/.crosspoint/notes/";
constexpr size_t kNotesFileCap = 256 * 1024;

std::vector<dictpopup::Note> load(const std::string& path) {
  std::string data;
  if (!Storage.exists(path.c_str()) || !Storage.readFileToString("NOTES", path, kNotesFileCap, data)) return {};
  return dictpopup::parseNotes(data);
}
}  // namespace

namespace WordNotes {

std::string pathFor(const std::string& bookPath) {
  std::string name = bookPath.empty() ? bookPath : bookPath.substr(bookPath[0] == '/' ? 1 : 0);
  std::replace(name.begin(), name.end(), '/', '_');
  std::replace(name.begin(), name.end(), '\\', '_');
  const size_t lastDot = name.find_last_of('.');
  if (lastDot != std::string::npos) name.erase(lastDot);
  return std::string(NOTES_DIR) + name + ".notes";
}

bool save(const std::string& bookPath, const uint32_t start, const uint32_t end, const std::string& text) {
  const std::string path = pathFor(bookPath);
  std::vector<dictpopup::Note> notes = load(path);
  if (!dictpopup::upsertNote(notes, start, end, text)) return false;
  Storage.mkdir("/.crosspoint");
  Storage.mkdir(NOTES_DIR);
  const std::string tmp = path + ".tmp";
  Storage.remove(tmp.c_str());
  if (!Storage.writeFile(tmp.c_str(), String(dictpopup::serializeNotes(notes).c_str()))) {
    LOG_ERR("NOTES", "Could not write %s", tmp.c_str());
    return false;
  }
  Storage.remove(path.c_str());
  if (!Storage.rename(tmp.c_str(), path.c_str())) {
    LOG_ERR("NOTES", "Could not replace %s", path.c_str());
    return false;
  }
  return true;
}

std::string find(const std::string& bookPath, const uint32_t start, const uint32_t end) {
  const std::vector<dictpopup::Note> notes = load(pathFor(bookPath));
  const dictpopup::Note* note = dictpopup::findNote(notes, start, end);
  return note ? note->text : std::string();
}

}  // namespace WordNotes
