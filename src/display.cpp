#include "display.h"

#include <GxEPD2_3C.h>
#include <GxEPD2_BW.h>
#include <SPI.h>

#include "config.h"

namespace {

// Larger panels are painted in several passes to keep the frame buffer small.
// Three-colour panels hold two bit planes per page, so they use twice this.
constexpr uint32_t kPageBufferBytes = 32768;
constexpr uint32_t kMaxPageHeight = kPageBufferBytes / (EPD_PANEL::WIDTH / 8);
constexpr uint16_t kPageHeight =
    EPD_PANEL::HEIGHT < kMaxPageHeight ? EPD_PANEL::HEIGHT : static_cast<uint16_t>(kMaxPageHeight);

// 2 ms reset pulse: needed by Waveshare boards, harmless for the others.
constexpr uint16_t kResetPulseMs = 2;
constexpr uint32_t kDiagnosticsBaud = 115200;  // GxEPD2 reports busy timeouts on Serial

EPD_TEMPLATE<EPD_PANEL, kPageHeight> panel(
    EPD_PANEL(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

}  // namespace

void displayShow(uint8_t rotation, const DrawFn& draw) {
  const Palette colors{GxEPD_WHITE, GxEPD_BLACK,
                       static_cast<uint16_t>(EPD_PANEL::hasColor ? GxEPD_RED : GxEPD_BLACK)};

  SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, -1);  // e-paper has no MISO line
  panel.init(kDiagnosticsBaud, true, kResetPulseMs, false);
  panel.setRotation(rotation);
  panel.setFullWindow();
  panel.firstPage();
  do {
    draw(panel, colors);
  } while (panel.nextPage());
  panel.hibernate();
}
