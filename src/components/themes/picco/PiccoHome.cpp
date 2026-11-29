#include "PiccoHome.h"

#include <Bitmap.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "components/UITheme.h"
#include "components/icons/piccoDockIcons.h"
#include "fontIds.h"

namespace PiccoHome {

namespace {

constexpr int kFontHeading = PICCO_UI_26_FONT_ID;  // Currently Reading (mockup 28 px)
constexpr int kFontLabel = PICCO_UI_20_FONT_ID;    // button, activity heading and lines (mockup 19 to 21 px)
constexpr int kFontSub = PICCO_UI_17_FONT_ID;      // progress line, dock labels (mockup 16 to 16.5 px)
constexpr int kFontCaption = PICCO_UI_15_FONT_ID;  // book title (mockup 15 px)

// Top of a text line that puts the ink of capital letters on centerY. Same ink centering PiccoTheme uses.
int capCenteredTop(const GfxRenderer& renderer, const int fontId, const int centerY) {
  const auto it = renderer.getFontMap().find(fontId);
  if (it != renderer.getFontMap().end()) {
    if (const auto glyph = it->second.getGlyph('H', EpdFontFamily::REGULAR)) {
      const int inkTop = renderer.getFontAscenderSize(fontId) - static_cast<int>(glyph->top);
      const int inkHeight = static_cast<int>(glyph->height);
      return centerY - inkTop - inkHeight / 2;
    }
  }
  return centerY - renderer.getLineHeight(fontId) / 2;
}

void drawLineAt(const GfxRenderer& renderer, const int fontId, const int x, const int centerY, const char* text,
                const bool black = true, const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  renderer.drawText(fontId, x, capCenteredTop(renderer, fontId, centerY), text, black, style);
}

void drawCentered(const GfxRenderer& renderer, const int fontId, const int centerX, const int centerY,
                  const char* text) {
  const int width = renderer.getTextWidth(fontId, text);
  drawLineAt(renderer, fontId, centerX - width / 2, centerY, text);
}

// 1-bpp freeink::Icon: rows top to bottom, MSB first, a clear bit is ink.
void drawDockIcon(const GfxRenderer& renderer, const freeink::Icon& icon, const int x, const int y) {
  const int stride = (icon.w + 7) / 8;
  for (int row = 0; row < icon.h; ++row) {
    for (int col = 0; col < icon.w; ++col) {
      if ((icon.bits[row * stride + (col >> 3)] & (0x80 >> (col & 7))) == 0) {
        renderer.drawPixel(x + col, y + row, true);
      }
    }
  }
}

void drawDottedRule(const GfxRenderer& renderer, const int x, const int y, const int width) {
  for (int dx = 0; dx + kRuleThickness <= width; dx += 2 * kRuleThickness) {
    renderer.fillRect(x + dx, y, kRuleThickness, kRuleThickness, true);
  }
}

const char* primaryLabel(const bool hasBook) { return hasBook ? tr(STR_PICCO_CONTINUE) : tr(STR_PICCO_OPEN_LIBRARY); }

void drawCoverAt(const GfxRenderer& renderer, const RecentBook* book, const int x, const int y) {
  renderer.drawRect(x, y, kCoverWidth, kCoverHeight, 2, true);
  const Rect slot{x + 2, y + 2, kCoverWidth - 4, kCoverHeight - 4};
  bool drawn = false;
  if (book != nullptr && !book->coverBmpPath.empty()) {
    const std::string path = UITheme::getCoverThumbPath(book->coverBmpPath, kCoverHeight);
    HalFile file;
    if (Storage.openFileForRead("HOME", path, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok) {
        drawn = BaseTheme::drawCoverThumbFill(renderer, bitmap, slot);
      }
      file.close();
    }
  }
  if (!drawn) BaseTheme::drawCoverPlaceholder(renderer, slot);
}

void drawCover(const GfxRenderer& renderer, const RecentBook* book) {
  drawCoverAt(renderer, book, kCoverX, kCoverY);
}

void drawCard(const GfxRenderer& renderer, const Content& content, const bool primarySelected) {
  renderer.drawRoundedRect(kInsetX, kCardY, kCardWidth, kCardHeight, kCardBorder, kCardRadius, true);
  drawCover(renderer, content.book);

  // "Currently Reading" on two lines, split at the first space.
  const std::string heading = tr(STR_PICCO_CURRENTLY_READING);
  const size_t split = heading.find(' ');
  const std::string line1 = split == std::string::npos ? heading : heading.substr(0, split);
  const std::string line2 = split == std::string::npos ? "" : heading.substr(split + 1);
  const int maxWidth = kTextRight - kTextX;
  drawLineAt(renderer, kFontHeading, kTextX, kHeadingCenterY1, line1.c_str(), true, EpdFontFamily::BOLD);
  if (!line2.empty()) {
    drawLineAt(renderer, kFontHeading, kTextX, kHeadingCenterY2, line2.c_str(), true, EpdFontFamily::BOLD);
  }

  char sub[40];
  if (content.book == nullptr) {
    snprintf(sub, sizeof(sub), "%s", tr(STR_PICCO_NO_BOOK_YET));
  } else if (content.progress >= 0) {
    snprintf(sub, sizeof(sub), tr(STR_PICCO_PERCENT_READ), content.progress);
  } else {
    sub[0] = '\0';
  }
  if (sub[0] != '\0') drawLineAt(renderer, kFontSub, kTextX, kSubCenterY, sub);

  if (content.book != nullptr && !content.book->title.empty()) {
    const std::string title = renderer.truncatedText(kFontCaption, content.book->title.c_str(), maxWidth);
    drawLineAt(renderer, kFontCaption, kTextX, kTitleCenterY, title.c_str());
  }

  const Rect button = primaryButtonRect(renderer, content.book != nullptr);
  if (primarySelected) {
    renderer.fillRoundedRect(button.x, button.y, button.width, button.height, kButtonRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(button.x, button.y, button.width, button.height, kButtonBorder, kButtonRadius, true);
  }
  const char* label = primaryLabel(content.book != nullptr);
  const int labelWidth = renderer.getTextWidth(kFontLabel, label);
  drawLineAt(renderer, kFontLabel, button.x + (button.width - labelWidth) / 2, button.y + button.height / 2, label,
             !primarySelected);
}

// One previous book: cover, a progress bar under it (empty when the progress is unknown) and the percent below.
void drawRecent(const GfxRenderer& renderer, const Content& content, const int slot, const bool selected) {
  const int x = homerecents::coverX(slot);
  const RecentBook* book = content.recents[slot];
  if (book == nullptr) return;
  if (selected) {
    renderer.drawRoundedRect(x - 5, homerecents::kCoversTop - 5, homerecents::kCoverWidth + 10,
                             homerecents::kTouchBottom - homerecents::kCoversTop + 10, 2, 10, true);
  }
  drawCoverAt(renderer, book, x, homerecents::kCoversTop);
  renderer.drawRect(x, homerecents::kBarTop, homerecents::kCoverWidth, homerecents::kBarHeight,
                    homerecents::kBarBorder, true);
  const int inner = homerecents::kCoverWidth - 2 * homerecents::kBarBorder;
  const int fill = homerecents::barFill(content.recentProgress[slot], inner);
  if (fill > 0) {
    renderer.fillRect(x + homerecents::kBarBorder, homerecents::kBarTop + homerecents::kBarBorder, fill,
                      homerecents::kBarHeight - 2 * homerecents::kBarBorder, true);
  }
  if (content.recentProgress[slot] >= 0) {
    char percent[8];
    snprintf(percent, sizeof(percent), "%d%%", std::min(content.recentProgress[slot], 100));
    drawCentered(renderer, kFontSub, x + homerecents::kCoverWidth / 2, homerecents::kPercentCenterY, percent);
  }
}

void drawActivity(const GfxRenderer& renderer, const Content& content, const int selected) {
  drawDottedRule(renderer, kInsetX, kRuleY, kCardWidth);
  drawLineAt(renderer, kFontLabel, kInsetX, kActivityHeadingCenterY, tr(STR_PICCO_LIBRARY_ACTIVITY), true,
             EpdFontFamily::BOLD);

  const int covers = std::min(content.recentCount, homerecents::kCount);
  for (int slot = 0; slot < covers; ++slot) drawRecent(renderer, content, slot, selected == ITEM_RECENT_0 + slot);

  // Text lines only where there is a real data source: whether KOReader sync is set up, else a quiet placeholder.
  // With covers showing, the sync line sits below them; without covers it takes the first line position.
  const auto drawRow = [&](const char* text, const int centerY) {
    const std::string fitted = renderer.truncatedText(kFontLabel, text, kCardWidth);
    drawLineAt(renderer, kFontLabel, kInsetX, centerY, fitted.c_str());
  };
  if (content.koreaderSyncOn) {
    drawRow(tr(STR_PICCO_KOREADER_SYNC_ON), covers > 0 ? homerecents::kSyncCenterY : kActivityLineCenterY);
  } else if (covers == 0) {
    drawRow(tr(STR_PICCO_NO_ACTIVITY), kActivityLineCenterY);
  }
}

void drawDock(const GfxRenderer& renderer, const int selected) {
  renderer.fillRect(0, kDockRuleY, kScreenWidth, 1, true);
  const freeink::Icon* const icons[kDockCount] = {&icon_dock_library_48, &icon_dock_folder_48, &icon_dock_sync_48,
                                                  &icon_dock_apps_48, &icon_dock_settings_48};
  const char* const labels[kDockCount] = {tr(STR_LIBRARY), tr(STR_PICCO_FOLDER), tr(STR_PICCO_SYNC),
                                          tr(STR_PICCO_APPS), tr(STR_SETTINGS_TITLE)};
  for (int i = 0; i < kDockCount; ++i) {
    const int cellX = i * kDockColumnWidth;
    const int centerX = cellX + kDockColumnWidth / 2;
    if (selected == ITEM_LIBRARY + i) {
      renderer.drawRoundedRect(cellX + kDockRingInset, kDockRuleY + kDockRingInset,
                               kDockColumnWidth - 2 * kDockRingInset, kScreenHeight - kDockRuleY - 2 * kDockRingInset,
                               2, 10, true);
    }
    drawDockIcon(renderer, *icons[i], centerX - kDockIconSize / 2, kDockIconY);
    drawCentered(renderer, kFontSub, centerX, kDockLabelCenterY, labels[i]);
  }
}

}  // namespace

Rect coverRect() { return Rect{kCoverX, kCoverY, kCoverWidth, kCoverHeight}; }

Rect primaryButtonRect(const GfxRenderer& renderer, const bool hasBook) {
  const int labelWidth = renderer.getTextWidth(kFontLabel, primaryLabel(hasBook));
  return Rect{kTextX, kButtonY, labelWidth + 2 * kButtonPadX, kButtonHeight};
}

void draw(const GfxRenderer& renderer, const Content& content, const int selected) {
  drawCard(renderer, content, selected == ITEM_PRIMARY);
  drawActivity(renderer, content, selected);
  drawDock(renderer, selected);
}

}  // namespace PiccoHome
