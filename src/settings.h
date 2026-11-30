// User settings, stored in the ESP32's NVS flash partition.
#pragma once

#include <Arduino.h>

#include "countdown.h"

struct Settings {
  String ssid;
  String pass;
  String tz = "UTC0";    // POSIX TZ rule, e.g. CET-1CEST,M3.5.0,M10.5.0/3
  uint8_t rotation = 0;  // quarter turns, 0-3
  Scenery scenery = Scenery::SeasonsNorth;  // what is drawn around the number

  bool configured() const { return !ssid.isEmpty(); }
};

Settings loadSettings();
bool saveSettings(const Settings& settings);

// Password of the setup hotspot: random per device, created on first use and
// then kept. Call it with the radio on so the hardware RNG has real entropy.
String setupPassword();
