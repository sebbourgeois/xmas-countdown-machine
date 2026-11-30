// What the panel shows. These functions only use the Adafruit_GFX drawing API
// and adapt to the canvas size, so the same code runs on any panel and in the
// host-side preview (tools/preview).
#pragma once

#include <Adafruit_GFX.h>

#include "countdown.h"

struct Palette {
  uint16_t paper;
  uint16_t ink;
  uint16_t accent;  // red on three-colour panels, same as ink otherwise
};

// The countdown itself. `days` 0 shows the Christmas Day greeting. `stale`
// adds a note that the clock has not been synchronised for a while. `backdrop`
// is the scene drawn around it (see scenery.h); with Scene::None the number
// takes the whole panel.
void drawCountdown(Adafruit_GFX& gfx, const Palette& colors, int days, bool stale,
                   const Backdrop& backdrop);

// Instructions for joining the setup hotspot.
void drawSetup(Adafruit_GFX& gfx, const Palette& colors, const char* hotspot, const char* password,
               const char* address, unsigned idleMinutes);

// Shown when the clock has never been set and the Wi-Fi network cannot be joined.
void drawNoWifi(Adafruit_GFX& gfx, const Palette& colors, const char* ssid);

// Shown when the clock has never been set and Wi-Fi works but NTP does not answer.
void drawNoTime(Adafruit_GFX& gfx, const Palette& colors);
