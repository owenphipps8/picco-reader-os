#pragma once

#include <GfxRenderer.h>

#include <string>

// Picco Quick Settings pull-down (design/screenshots/22_ov_quick.png): four round tiles (Wi-Fi, Bluetooth, DND, Sync),
// brightness and warmth sliders, the E-Ink Mode segmented control, the Screen Refresh tile and a close chevron.
// Constants are measured from the mockup and checked by test/test_picco_quick_settings.py.
namespace PiccoQuickSettingsView {

constexpr int kScreenWidth = 480;

constexpr int kPanelLeft = 10;
constexpr int kPanelRight = 469;  // last ink column
constexpr int kPanelTop = 38;
constexpr int kPanelBottom = 416;  // last ink row
constexpr int kPanelBorder = 2;
constexpr int kPanelRadius = 16;
constexpr int kBarRuleY = 375;  // rule above the close bar
constexpr int kChevronCenterX = 240;
constexpr int kChevronCenterY = 395;

// Tiles.
constexpr int kTileLeft0 = 45;
constexpr int kTilePitch = 106;
constexpr int kTileTop = 55;
constexpr int kTileSize = 71;
constexpr int kTileBorder = 2;
constexpr int kTileLabelCenterY = 142;

// Sliders. Knob travel is the range of the knob centre; the track is drawn a little wider than the travel.
constexpr int kTrackLeft = 66;
constexpr int kTrackRight = 410;
constexpr int kTravelLeft = 78;
constexpr int kTravelRight = 398;
constexpr int kTrackHeight = 5;
constexpr int kKnobSize = 24;
constexpr int kKnobBorder = 2;
constexpr int kBrightnessCenterY = 181;
constexpr int kWarmthCenterY = 239;
constexpr int kBrightnessCaptionY = 205;
constexpr int kWarmthCaptionY = 263;
constexpr int kCaptionRight = 410;  // right edge of the percent
constexpr int kIconLeftCenterX = 41;
constexpr int kIconRightCenterX = 437;
constexpr int kSliderHitHalfHeight = 24;

// E-Ink Mode and Screen Refresh.
constexpr int kSegLeft = 34;
constexpr int kSegTop = 305;
constexpr int kSegWidth = 138;
constexpr int kSegHeight = 35;
constexpr int kSegSplit = 94;  // x where Fast ends and Quality starts
constexpr int kSegLabelCenterX = 103;
constexpr int kBottomLabelCenterY = 354;
constexpr int kRefreshLeft = 366;
constexpr int kRefreshTop = 288;
constexpr int kRefreshSize = 52;
constexpr int kRefreshLabelCenterX = 392;

struct View {
  bool wifiOn = false;
  bool bluetoothOn = false;
  bool bluetoothAvailable = true;  // false hides nothing: the tile is drawn disabled
  bool dndOn = false;
  bool tilesDisabled = false;  // Wi-Fi, Bluetooth and Sync under DND
  int brightness = 0;          // 0..100
  int warmth = 0;              // 0..100
  bool lightPresent = true;
  bool lightOn = true;
  bool hasWarmth = true;
  int mode = 0;  // 0 Fast, 1 Quality
  std::string brightnessCaption;
  std::string brightnessPercent;
  std::string warmthCaption;
  std::string warmthPercent;
  std::string wifiLabel, bluetoothLabel, dndLabel, syncLabel;
  std::string modeLabel, fastLabel, qualityLabel, refreshLabel;
};

void draw(const GfxRenderer& renderer, const View& view);

enum class Hit { None, Outside, Tile, Brightness, Warmth, Mode, Refresh, Close };
struct HitResult {
  Hit hit = Hit::None;
  int index = -1;   // tile (quicksettings::Tile) or mode (0 Fast, 1 Quality)
  int sliderX = 0;  // x of the touch for the slider hits
};

HitResult hitTest(int x, int y);
// Slider rows that count as sliders (touch begins or continues a drag).
bool inBrightnessRow(int y);
bool inWarmthRow(int y);

}  // namespace PiccoQuickSettingsView
