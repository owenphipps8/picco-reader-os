#include "PiccoDictPopupView.h"

#include <DictPopupCore.h>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoDictPopupView {

namespace {
constexpr int kFontTitle = PICCO_UI_20_FONT_ID;
constexpr int kFontHeadword = PICCO_UI_26_FONT_ID;
constexpr int kFontBody = PICCO_UI_20_FONT_ID;
constexpr int kFontButton = PICCO_UI_20_FONT_ID;

int extra(const int lines) { return (dictpopup::cardHeight(lines) - dictpopup::kBaseHeight); }
}  // namespace

int definitionWidth() { return kRuleRight - kTextLeft + 1; }

void draw(const GfxRenderer& r, const View& v) {
  const int h = dictpopup::cardHeight(v.definitionLines);
  const int top = v.top;
  const int shift = extra(v.definitionLines);

  r.fillRoundedRect(kCardLeft, top, kCardWidth, h, kRadius, Color::White);
  r.drawRoundedRect(kCardLeft, top, kCardWidth, h, kBorder, kRadius, true);

  PiccoText::drawLineAt(r, kFontTitle, kTextLeft, top + kTitleCenterY, v.title.c_str(), true, EpdFontFamily::BOLD);
  r.drawLine(kRuleLeft, top + kTitleRuleY, kRuleRight, top + kTitleRuleY, 1, true);
  // A long headword or status message is cut with an ellipsis so it never runs past the card.
  const std::string headword = r.truncatedText(kFontHeadword, v.headword.c_str(), definitionWidth(), EpdFontFamily::BOLD);
  PiccoText::drawLineAt(r, kFontHeadword, kTextLeft, top + kHeadwordCenterY, headword.c_str(), true,
                        EpdFontFamily::BOLD);
  for (size_t i = 0; i < v.definition.size() && static_cast<int>(i) < dictpopup::kMaxLines; ++i) {
    PiccoText::drawLineAt(r, kFontBody, kTextLeft, top + kDefinitionCenterY + kLinePitch * static_cast<int>(i),
                          v.definition[i].c_str());
  }

  const int sepY = top + kSeparatorY + shift;
  r.drawLine(kCardLeft, sepY, kCardLeft + kCardWidth - 1, sepY, 1, true);
  const int bottom = top + h - 1;
  const int colW = kCardWidth / dictpopup::kButtons;
  for (int i = 1; i < dictpopup::kButtons; ++i) {
    const int x = kCardLeft + colW * i;
    r.drawLine(x, sepY, x, bottom, 1, true);
  }
  const std::string* labels[3] = {&v.highlightLabel, &v.noteLabel, &v.closeLabel};
  for (int i = 0; i < dictpopup::kButtons; ++i) {
    const int cx = kCardLeft + colW * i + colW / 2;
    PiccoText::drawCenteredAt(r, kFontButton, cx, top + kButtonCenterY + shift, labels[i]->c_str(), true,
                              EpdFontFamily::BOLD);
  }
}

Hit hitTest(const int x, const int y, const int top, const int definitionLines) {
  const int h = dictpopup::cardHeight(definitionLines);
  if (x < kCardLeft || x >= kCardLeft + kCardWidth || y < top || y >= top + h) return Hit::Outside;
  const int sepY = top + kSeparatorY + extra(definitionLines);
  if (y >= sepY) {
    switch (dictpopup::buttonAt(x)) {
      case 0:
        return Hit::Highlight;
      case 1:
        return Hit::Note;
      default:
        return Hit::Close;
    }
  }
  if (y > top + kTitleRuleY) return Hit::Definition;
  return Hit::None;
}

}  // namespace PiccoDictPopupView
