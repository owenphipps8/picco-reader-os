#pragma once

#include <GfxRenderer.h>

#include <string>

// Picco reading page chrome (design/screenshots/21_reader.png): a header with the book title, the chapter and a
// bookmark ribbon, and a footer with time left in the chapter, the book percentage, a clock and a progress bar. Drawn by
// the EPUB reader when the Picco theme is active; the other themes keep their own status bar. Everything follows the
// Customise Status Bar settings: Title (Book, Chapter, Both, Hide), Time Left, Chapter Page Count, Book Progress
// Percentage, Progress Bar and its thickness, Battery and Clock. Layout rules are in lib/ReaderChrome (host tested);
// geometry is measured from the mockup and checked by test/test_picco_reader.py.
namespace PiccoReaderChrome {

bool active();        // the Picco theme is in use
bool headerOn();      // active and the Title setting is not Hide
bool footerOn();      // active and a progress bar is enabled (Book or Chapter)
bool laneVisible();   // the footer text line is drawn: any footer text, battery or clock is enabled

// Margins for the page text. They return `existing` unchanged when the Picco theme is not active.
int topMargin(int existing);
int bottomMargin(int existing);

struct Footer {
  int chapter = 0;  // spine index, so the reading pace is only learned within one chapter
  int page = 1;
  int pageCount = 1;
  bool pageCountEstimated = false;
  int percentTenths = 0;  // whole-book progress in tenths of a percent
};

void drawHeader(const GfxRenderer& renderer, const std::string& leftText, const std::string& rightText, bool bookmarked);
void drawFooter(const GfxRenderer& renderer, const Footer& footer);

}  // namespace PiccoReaderChrome
