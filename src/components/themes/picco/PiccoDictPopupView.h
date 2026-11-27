#pragma once

#include <GfxRenderer.h>

#include <string>
#include <vector>

// Picco dictionary popup card (design/screenshots/25_ov_dict.png): title, rule, bold headword, up to four definition
// lines and a Highlight / Note / Close button row. The layout follows the mockup but is enlarged for reading: a 450 px
// card, 26 px headword, 20 px definition text. Offsets are relative to the card top; each extra definition line moves
// the button row down by one pitch.
// Checked by test/test_picco_dict_popup.py.
namespace PiccoDictPopupView {

constexpr int kCardLeft = 15;
constexpr int kCardWidth = 450;
constexpr int kBorder = 2;
constexpr int kRadius = 12;
constexpr int kTextLeft = 36;
constexpr int kRuleLeft = 35;
constexpr int kRuleRight = 444;
constexpr int kTitleCenterY = 29;      // 401 - 372
constexpr int kTitleRuleY = 46;        // 418 - 372
constexpr int kHeadwordCenterY = 75;   // 26 px headword
constexpr int kDefinitionCenterY = 110;  // first line of 20 px text
constexpr int kLinePitch = 30;
constexpr int kSeparatorY = 138;       // 28 below the last definition line, for one line
constexpr int kButtonCenterY = 164;    // for one definition line

struct View {
  int top = 0;
  int definitionLines = 1;  // 1..3, sets the card height
  std::string title;
  std::string headword;                    // or the status message when there is no definition
  std::vector<std::string> definition;     // already wrapped, at most three lines
  std::string highlightLabel, noteLabel, closeLabel;
};

void draw(const GfxRenderer& renderer, const View& view);

enum class Hit { None, Outside, Definition, Highlight, Note, Close };
Hit hitTest(int x, int y, int top, int definitionLines);

// Width available to definition text.
int definitionWidth();

}  // namespace PiccoDictPopupView
