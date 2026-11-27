#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Pure core of the Picco dictionary popup (design/screenshots/25_ov_dict.png, enlarged for readability: wider card,
// larger text, up to four definition lines): card placement that never covers the
// selected word, button columns, and the per-book word notes file. No device calls, so the host test covers it.
namespace dictpopup {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kCardLeft = 15;
constexpr int kCardWidth = 450;
constexpr int kLowerBottom = 556;  // last ink row of the card when it sits low (as in the mockup)
constexpr int kUpperTop = 66;      // top of the card when the word is low on the page
constexpr int kCardGap = 8;        // clear space kept between the card and the word
constexpr int kMaxLines = 4;       // definition lines on the card
constexpr int kBaseHeight = 192;   // card height with one definition line
constexpr int kLinePitch = 30;     // definition line pitch (20 px text)
constexpr int kButtons = 3;        // Highlight, Note, Close

constexpr int cardHeight(const int definitionLines) {
  const int n = definitionLines < 1 ? 1 : (definitionLines > kMaxLines ? kMaxLines : definitionLines);
  return kBaseHeight + (n - 1) * kLinePitch;
}

struct Box {
  int x, y, w, h;
};

constexpr bool overlapsRows(const int top, const int height, const Box& word, const int gap) {
  return word.y - gap < top + height && word.y + word.h + gap > top;
}

// Card top for a word. The card sits low on the page like the mockup, grows upward, and moves to the top when the
// word is down there. When neither anchored spot is clear it goes directly below or above the word.
constexpr int cardTop(const Box& word, const int height) {
  const int lowerTop = kLowerBottom - height + 1;
  if (!overlapsRows(lowerTop, height, word, kCardGap)) return lowerTop;
  if (!overlapsRows(kUpperTop, height, word, kCardGap)) return kUpperTop;
  const int below = word.y + word.h + kCardGap;
  if (below + height <= kScreenHeight - 40) return below;
  const int above = word.y - kCardGap - height;
  return above < 0 ? 0 : above;
}

// Equal columns across the card for Highlight, Note and Close; x is a screen coordinate.
constexpr int buttonAt(const int x) {
  if (x < kCardLeft || x >= kCardLeft + kCardWidth) return -1;
  return (x - kCardLeft) * kButtons / kCardWidth;
}

// ---- Word notes: one line per note in a per-book file, "<start>\t<end>\t<text>\n". Tabs, newlines, carriage returns
// and backslashes inside the text are escaped, so a note can hold any text and the file stays one record per line.
constexpr size_t kNoteMax = 400;
constexpr size_t kNotesPerBook = 512;

struct Note {
  uint32_t start = 0;
  uint32_t end = 0;
  std::string text;
};

inline std::string escapeNote(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (const char ch : in) {
    switch (ch) {
      case '\\':
        out += "\\\\";
        break;
      case '\t':
        out += "\\t";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      default:
        out += ch;
    }
  }
  return out;
}

inline std::string unescapeNote(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] != '\\' || i + 1 >= in.size()) {
      out += in[i];
      continue;
    }
    const char next = in[++i];
    out += next == 't' ? '\t' : next == 'n' ? '\n' : next == 'r' ? '\r' : next;
  }
  return out;
}

// Keeps whole UTF-8 characters when cutting to the maximum length.
inline std::string clampNote(std::string text) {
  if (text.size() <= kNoteMax) return text;
  size_t cut = kNoteMax;
  while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
  text.resize(cut);
  return text;
}

inline std::string serializeNotes(const std::vector<Note>& notes) {
  std::string out;
  for (const Note& note : notes) {
    out += std::to_string(note.start) + '\t' + std::to_string(note.end) + '\t' + escapeNote(note.text) + '\n';
  }
  return out;
}

// Malformed lines are skipped; the rest still load.
inline std::vector<Note> parseNotes(const std::string& data) {
  std::vector<Note> notes;
  size_t pos = 0;
  while (pos < data.size() && notes.size() < kNotesPerBook) {
    size_t eol = data.find('\n', pos);
    if (eol == std::string::npos) eol = data.size();
    const std::string line = data.substr(pos, eol - pos);
    pos = eol + 1;
    const size_t t1 = line.find('\t');
    const size_t t2 = t1 == std::string::npos ? std::string::npos : line.find('\t', t1 + 1);
    if (t2 == std::string::npos || t1 == 0 || t2 == t1 + 1) continue;
    const std::string a = line.substr(0, t1);
    const std::string b = line.substr(t1 + 1, t2 - t1 - 1);
    if (a.find_first_not_of("0123456789") != std::string::npos || b.find_first_not_of("0123456789") != std::string::npos ||
        a.size() > 10 || b.size() > 10) {
      continue;
    }
    Note note;
    note.start = static_cast<uint32_t>(std::stoull(a));
    note.end = static_cast<uint32_t>(std::stoull(b));
    note.text = unescapeNote(line.substr(t2 + 1));
    notes.push_back(std::move(note));
  }
  return notes;
}

// Adds a note, or replaces the text of the note on the same word. An empty text removes it. Returns false only when
// the per-book limit stops a new note.
inline bool upsertNote(std::vector<Note>& notes, const uint32_t start, const uint32_t end, const std::string& text) {
  for (size_t i = 0; i < notes.size(); ++i) {
    if (notes[i].start == start && notes[i].end == end) {
      if (text.empty()) {
        notes.erase(notes.begin() + static_cast<std::ptrdiff_t>(i));
      } else {
        notes[i].text = clampNote(text);
      }
      return true;
    }
  }
  if (text.empty()) return true;
  if (notes.size() >= kNotesPerBook) return false;
  notes.push_back(Note{start, end, clampNote(text)});
  return true;
}

inline const Note* findNote(const std::vector<Note>& notes, const uint32_t start, const uint32_t end) {
  for (const Note& note : notes) {
    if (note.start == start && note.end == end) return &note;
  }
  return nullptr;
}

}  // namespace dictpopup
