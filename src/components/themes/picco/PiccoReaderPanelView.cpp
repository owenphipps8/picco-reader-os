#include "PiccoReaderPanelView.h"

#include <I18n.h>

#include <algorithm>

#include "PiccoText.h"
#include "fontIds.h"

namespace PiccoReaderPanelView {

namespace {

constexpr int kFontTab = PICCO_UI_17_FONT_ID;
constexpr int kFontLabel = PICCO_UI_17_FONT_ID;  // bold
constexpr int kFontChip = PICCO_UI_15_FONT_ID;
constexpr int kFontValue = PICCO_UI_20_FONT_ID;
constexpr int kFontSeg = PICCO_UI_17_FONT_ID;
constexpr int kFontNote = PICCO_UI_15_FONT_ID;

const char* tabLabel(const int tab) {
  switch (tab) {
    case 0:
      return tr(STR_PICCO_PANEL_FONT);
    case 1:
      return tr(STR_PICCO_PANEL_LAYOUT);
    default:
      return tr(STR_PICCO_PANEL_THEME);
  }
}

void drawChevron(const GfxRenderer& renderer, const int cx, const int cy) {
  renderer.drawLine(cx + 4, cy - 8, cx - 4, cy, 3, true);
  renderer.drawLine(cx - 4, cy, cx + 4, cy + 8, 3, true);
}

void drawHome(const GfxRenderer& renderer, const int cx, const int cy) {
  renderer.drawLine(cx - 12, cy - 1, cx, cy - 11, 2, true);
  renderer.drawLine(cx, cy - 11, cx + 12, cy - 1, 2, true);
  renderer.drawLine(cx - 8, cy - 3, cx - 8, cy + 10, 2, true);
  renderer.drawLine(cx + 8, cy - 3, cx + 8, cy + 10, 2, true);
  renderer.drawLine(cx - 8, cy + 10, cx + 8, cy + 10, 2, true);
  renderer.drawLine(cx - 3, cy + 10, cx - 3, cy + 3, 2, true);
  renderer.drawLine(cx + 3, cy + 10, cx + 3, cy + 3, 2, true);
  renderer.drawLine(cx - 3, cy + 3, cx + 3, cy + 3, 2, true);
}

void drawUndo(const GfxRenderer& renderer, const int cx, const int cy, const bool enabled) {
  const int t = enabled ? 2 : 1;
  renderer.drawLine(cx - 9, cy - 4, cx + 6, cy - 4, t, true);
  renderer.drawLine(cx + 6, cy - 4, cx + 10, cy + 2, t, true);
  renderer.drawLine(cx + 10, cy + 2, cx + 6, cy + 9, t, true);
  renderer.drawLine(cx + 6, cy + 9, cx - 4, cy + 9, t, true);
  renderer.drawLine(cx - 9, cy - 4, cx - 3, cy - 10, t, true);
  renderer.drawLine(cx - 9, cy - 4, cx - 3, cy + 2, t, true);
}

void drawPill(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const bool filled,
              const char* text, const int fontId) {
  renderer.drawRoundedRect(x, y, w, h, 2, h / 2, true);
  if (filled) renderer.fillRoundedRect(x, y, w, h, h / 2, Color::Black);
  PiccoText::drawCenteredAt(renderer, fontId, x + w / 2, y + h / 2, text, !filled);
}

void drawSegmented(const GfxRenderer& renderer, const Segmented& row, const int centerY) {
  PiccoText::drawLineAt(renderer, kFontLabel, kLabelLeft, centerY, row.label.c_str(), true, EpdFontFamily::BOLD);
  const auto rects = segmentRects(renderer, row, centerY);
  if (rects.empty()) return;
  const int left = rects.front().x;
  const int width = rects.back().x + rects.back().width - left;
  renderer.drawRoundedRect(left, rects.front().y, width, kSegHeight, kSegBorder, kSegHeight / 2, true);
  for (int i = 0; i < static_cast<int>(rects.size()); ++i) {
    const Rect& r = rects[i];
    const bool on = i == row.selected;
    if (on) renderer.fillRoundedRect(r.x, r.y, r.width, r.height, r.height / 2, Color::Black);
    PiccoText::drawCenteredAt(renderer, kFontSeg, r.x + r.width / 2, centerY, row.options[i].c_str(), !on,
                              on ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }
}

void drawToggle(const GfxRenderer& renderer, const std::string& label, const bool on, const int centerY) {
  PiccoText::drawLineAt(renderer, kFontLabel, kLabelLeft, centerY, label.c_str(), true, EpdFontFamily::BOLD);
  const Rect r = toggleRect(centerY);
  const int knob = r.height - 2 * (kToggleBorder + 2);
  if (on) {
    renderer.fillRoundedRect(r.x, r.y, r.width, r.height, r.height / 2, Color::Black);
    renderer.fillRoundedRect(r.x + r.width - kToggleBorder - 2 - knob, r.y + kToggleBorder + 2, knob, knob, knob / 2,
                             Color::White);
  } else {
    renderer.drawRoundedRect(r.x, r.y, r.width, r.height, kToggleBorder, r.height / 2, true);
    renderer.fillRoundedRect(r.x + kToggleBorder + 2, r.y + kToggleBorder + 2, knob, knob, knob / 2, Color::Black);
  }
}

void drawThemeTab(const GfxRenderer& renderer, const View& view) {
  drawSegmented(renderer, view.pageMode, segmentedCenterY(1, 0));
  drawToggle(renderer, view.headerLabel, view.headerOn, segmentedCenterY(1, 1));
  drawToggle(renderer, view.barLabel, view.barOn, segmentedCenterY(1, 2));
  const int cy = segmentedCenterY(1, 3);
  PiccoText::drawLineAt(renderer, kFontLabel, kLabelLeft, cy, view.refreshLabel.c_str(), true, EpdFontFamily::BOLD);
  const Rect chip = refreshChipRect(renderer, view.refreshText);
  drawPill(renderer, chip.x, chip.y, chip.width, chip.height, false, view.refreshText.c_str(), kFontChip);
}

void drawFontTab(const GfxRenderer& renderer, const View& view) {
  PiccoText::drawLineAt(renderer, kFontLabel, kLabelLeft, kTypefaceLabelCenterY, tr(STR_PICCO_PANEL_TYPEFACE), true,
                        EpdFontFamily::BOLD);
  const auto rects = chipRects(renderer, view.chips);
  for (int i = 0; i < static_cast<int>(rects.size()); ++i) {
    drawPill(renderer, rects[i].x, rects[i].y, rects[i].width, kChipHeight, i == view.selectedChip,
             view.chips[i].c_str(), kFontChip);
  }

  PiccoText::drawLineAt(renderer, kFontLabel, kLabelLeft, kStepCenterY, tr(STR_PICCO_PANEL_SIZE), true,
                        EpdFontFamily::BOLD);
  const auto drawStep = [&](const int left, const int width, const char* text, const bool enabled) {
    renderer.drawRoundedRect(left, kStepTop, width, kStepHeight, enabled ? 2 : 1, 8, true);
    PiccoText::drawCenteredAt(renderer, kFontValue, left + width / 2, kStepCenterY, text, true,
                              enabled ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  };
  drawStep(kMinusLeft, kMinusWidth, "A-", view.canShrink);
  drawStep(kPlusLeft, kPlusWidth, "A+", view.canGrow);
  PiccoText::drawCenteredAt(renderer, kFontValue, kValueCenterX, kStepCenterY, view.sizeText.c_str());

  drawSegmented(renderer, view.lineSpacing, kFontSegCenterY);
  PiccoText::drawCenteredAt(renderer, kFontNote, kScreenWidth / 2, kNoteCenterY1, tr(STR_PICCO_PANEL_NOTE_1));
  PiccoText::drawCenteredAt(renderer, kFontNote, kScreenWidth / 2, kNoteCenterY2, tr(STR_PICCO_PANEL_NOTE_2));
}

}  // namespace

std::vector<ChipRect> chipRects(const GfxRenderer& renderer, const std::vector<std::string>& chips) {
  // Flex wrap, items packed left to right in rows at most kChipsMaxWidth wide, each row right-aligned.
  std::vector<int> widths;
  widths.reserve(chips.size());
  for (const auto& chip : chips) widths.push_back(renderer.getTextWidth(kFontChip, chip.c_str()) + 2 * kChipPadX);
  std::vector<ChipRect> out(chips.size());
  size_t i = 0;
  int row = 0;
  while (i < chips.size()) {
    size_t j = i;
    int used = 0;
    while (j < chips.size()) {
      const int next = used + (j > i ? kChipGap : 0) + widths[j];
      if (j > i && next > kChipsMaxWidth) break;
      used = next;
      ++j;
    }
    int x = kContentRight - used + 1;
    for (size_t k = i; k < j; ++k) {
      out[k] = ChipRect{x, kChipTop + row * kChipRowPitch, widths[k]};
      x += widths[k] + kChipGap;
    }
    i = j;
    ++row;
  }
  return out;
}

std::vector<Rect> segmentRects(const GfxRenderer& renderer, const Segmented& row, const int centerY) {
  std::vector<int> widths;
  int total = 0;
  for (const auto& option : row.options) {
    const int w = renderer.getTextWidth(kFontSeg, option.c_str(), EpdFontFamily::BOLD) + 2 * kSegPadX;
    widths.push_back(w);
    total += w;
  }
  std::vector<Rect> out;
  int x = kContentRight - total + 1;
  const int top = centerY - kSegHeight / 2;
  for (const int w : widths) {
    out.push_back(Rect{x, top, w, kSegHeight});
    x += w;
  }
  return out;
}

Rect toggleRect(const int centerY) {
  return Rect{kContentRight - kToggleWidth + 1, centerY - kToggleHeight / 2, kToggleWidth, kToggleHeight};
}

Rect refreshChipRect(const GfxRenderer& renderer, const std::string& text) {
  const int width = renderer.getTextWidth(kFontChip, text.c_str()) + 2 * kRefreshChipPadX;
  const int cy = kLayoutRowCenterY + 3 * kLayoutRowPitch;
  return Rect{kContentRight - width + 1, cy - kRefreshChipHeight / 2, width, kRefreshChipHeight};
}

int segmentedCenterY(const int activeTab, const int rowIndex) {
  return activeTab == 0 ? kFontSegCenterY : kLayoutRowCenterY + rowIndex * kLayoutRowPitch;
}

void draw(const GfxRenderer& renderer, const View& view) {
  // Sheet: white body with a 2 px rounded outline and the drag handle.
  renderer.fillRoundedRect(kSheetLeft, kSheetTop, kSheetRight - kSheetLeft + 1, kSheetBottom - kSheetTop + 1,
                           kSheetRadius, Color::White);
  renderer.drawRoundedRect(kSheetLeft, kSheetTop, kSheetRight - kSheetLeft + 1, kSheetBottom - kSheetTop + 1,
                           kSheetBorder, kSheetRadius, true);
  renderer.fillRoundedRect(kHandleLeft, kHandleTop, kHandleWidth, kHandleHeight, kHandleHeight / 2, Color::DarkGray);

  for (int i = 0; i < kTabCount; ++i) {
    drawPill(renderer, kTabLeft[i], kTabTop, kTabWidth[i], kTabHeight, i == view.activeTab, tabLabel(i), kFontTab);
  }
  renderer.fillRect(kRuleLeft, kRuleY, kRuleRight - kRuleLeft + 1, 1, true);

  if (view.activeTab == 0) {
    drawFontTab(renderer, view);
  } else if (view.activeTab == 2) {
    drawThemeTab(renderer, view);
  } else {
    for (int i = 0; i < static_cast<int>(view.layoutRows.size()); ++i) {
      drawSegmented(renderer, view.layoutRows[i], segmentedCenterY(1, i));
    }
  }

  renderer.fillRect(0, kBarRuleY, kScreenWidth, 1, true);
  drawChevron(renderer, kBackCenterX, kBarIconCenterY);
  drawHome(renderer, kHomeCenterX, kBarIconCenterY);
  drawUndo(renderer, kUndoCenterX, kBarIconCenterY, view.undoEnabled);
}

HitResult hitTest(const GfxRenderer& renderer, const View& view, const int x, const int y) {
  const auto in = [x, y](const int rx, const int ry, const int rw, const int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
  };
  HitResult result;
  if (y >= kBarRuleY) {
    result.hit = x < 160 ? Hit::Back : x < 320 ? Hit::Home : Hit::Undo;
    return result;
  }
  if (y < kSheetTop) {
    result.hit = Hit::Outside;
    return result;
  }
  for (int i = 0; i < kTabCount; ++i) {
    if (in(kTabLeft[i], kTabTop, kTabWidth[i], kTabHeight)) {
      result.hit = Hit::Tab;
      result.index = i;
      return result;
    }
  }
  if (view.activeTab == 2) {
    const auto segs = segmentRects(renderer, view.pageMode, segmentedCenterY(1, 0));
    for (int i = 0; i < static_cast<int>(segs.size()); ++i) {
      if (in(segs[i].x, segs[i].y, segs[i].width, segs[i].height)) {
        result.hit = Hit::Segment;
        result.index = 0;
        result.option = i;
        return result;
      }
    }
    for (int row = 1; row <= 2; ++row) {
      // The whole row toggles, not just the switch: a 28 px switch is a small target.
      if (in(kLabelLeft - 10, segmentedCenterY(1, row) - kLayoutRowPitch / 2 + 4, kContentRight - kLabelLeft + 20,
             kLayoutRowPitch - 8)) {
        result.hit = Hit::Toggle;
        result.index = row - 1;
        return result;
      }
    }
    const Rect chip = refreshChipRect(renderer, view.refreshText);
    if (in(chip.x, chip.y, chip.width, chip.height)) result.hit = Hit::Refresh;
    return result;
  }
  if (view.activeTab == 0) {
    const auto chips = chipRects(renderer, view.chips);
    for (int i = 0; i < static_cast<int>(chips.size()); ++i) {
      if (in(chips[i].x, chips[i].y, chips[i].width, kChipHeight)) {
        result.hit = Hit::Chip;
        result.index = i;
        return result;
      }
    }
    if (in(kMinusLeft, kStepTop, kMinusWidth, kStepHeight)) {
      result.hit = Hit::Shrink;
      return result;
    }
    if (in(kPlusLeft, kStepTop, kPlusWidth, kStepHeight)) {
      result.hit = Hit::Grow;
      return result;
    }
    const auto segs = segmentRects(renderer, view.lineSpacing, kFontSegCenterY);
    for (int i = 0; i < static_cast<int>(segs.size()); ++i) {
      if (in(segs[i].x, segs[i].y, segs[i].width, segs[i].height)) {
        result.hit = Hit::Segment;
        result.index = 0;
        result.option = i;
        return result;
      }
    }
    return result;
  }
  for (int row = 0; row < static_cast<int>(view.layoutRows.size()); ++row) {
    const auto segs = segmentRects(renderer, view.layoutRows[row], segmentedCenterY(1, row));
    for (int i = 0; i < static_cast<int>(segs.size()); ++i) {
      if (in(segs[i].x, segs[i].y, segs[i].width, segs[i].height)) {
        result.hit = Hit::Segment;
        result.index = row;
        result.option = i;
        return result;
      }
    }
  }
  return result;
}

}  // namespace PiccoReaderPanelView
