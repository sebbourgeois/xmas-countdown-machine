// The physical e-paper panel (GxEPD2). Panel type and pins are in config.h.
#pragma once

#include <functional>

#include "screens.h"

using DrawFn = std::function<void(Adafruit_GFX&, const Palette&)>;

// Does a full refresh showing whatever `draw` paints, then puts the panel's
// controller into deep sleep. The image stays visible without power.
void displayShow(uint8_t rotation, const DrawFn& draw);
