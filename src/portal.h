// Setup hotspot: a WPA2 access point with a small web form for the Wi-Fi
// credentials, time zone, orientation and scenery. It only runs on request
// (BOOT button) or while the device has never been configured.
#pragma once

#include <Arduino.h>

#include "settings.h"

// Starts the hotspot and web server. The form edits `settings`, which must
// outlive portalServe(). Returns false if the hotspot could not be started.
bool portalBegin(Settings& settings, const String& password);

// Serves the form until new settings have been stored (returns true) or
// nobody has used it for SETUP_TIMEOUT_MS (returns false). Turns the radio
// off before returning.
bool portalServe();
