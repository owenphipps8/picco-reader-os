#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "fontIds.h"
#include "images/Logo120.h"
#include "images/PiccoBootImage.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  // Picco: the built-in PiccoOS boot image (480x800, 1 bit, bit 0 = ink). It is in flash, so it needs no SD card.
  if (SETTINGS.uiTheme == CrossPointSettings::PICCO && pageWidth == kPiccoBootWidth && pageHeight == kPiccoBootHeight) {
    constexpr int rowBytes = kPiccoBootWidth / 8;
    for (int y = 0; y < kPiccoBootHeight; ++y) {
      const uint8_t* row = kPiccoBootImage + y * rowBytes;
      for (int x = 0; x < kPiccoBootWidth; ++x) {
        if (!(row[x >> 3] & (0x80 >> (x & 7)))) renderer.drawPixel(x, y, true);
      }
    }
    renderer.displayBuffer();
    return;
  }
  renderer.drawImage(Logo120, (pageWidth - 120) / 2, (pageHeight - 120) / 2, 120, 120);
  renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 70, tr(STR_CROSSPOINT), true, EpdFontFamily::BOLD);
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 95, tr(STR_BOOTING));
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - 30, CROSSPOINT_VERSION);
  renderer.displayBuffer();
}
