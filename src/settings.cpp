#include "settings.h"

#include <Preferences.h>
#include <esp_random.h>

namespace {

// Namespace and key names match the original TFT firmware, so a board that
// was already set up keeps its Wi-Fi settings after being reflashed.
constexpr char kNamespace[] = "christmas";
constexpr char kKeySsid[] = "ssid";
constexpr char kKeyPass[] = "pass";
constexpr char kKeyZone[] = "zone";
constexpr char kKeyRotation[] = "rot";
constexpr char kKeyScenery[] = "scenery";
constexpr char kKeySetupPass[] = "ap_pass";

constexpr size_t kSetupPasswordLength = 8;
// 32 symbols, none of which are easily confused when read off the display.
constexpr char kPasswordAlphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";

String readString(Preferences& prefs, const char* key, const String& fallback) {
  return prefs.isKey(key) ? prefs.getString(key, fallback) : fallback;
}

}  // namespace

Settings loadSettings() {
  Settings settings;
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) {
    Serial.println("[settings] cannot open NVS, using defaults");
    return settings;
  }
  settings.ssid = readString(prefs, kKeySsid, settings.ssid);
  settings.pass = readString(prefs, kKeyPass, settings.pass);
  settings.tz = readString(prefs, kKeyZone, settings.tz);
  settings.rotation = static_cast<uint8_t>(constrain(prefs.getInt(kKeyRotation, 0), 0, 3));
  // A board set up before scenes existed has no such key and keeps the default.
  const int32_t scenery = prefs.isKey(kKeyScenery) ? prefs.getInt(kKeyScenery, -1) : -1;
  if (scenery >= 0 && scenery < kSceneryChoices) {
    settings.scenery = static_cast<Scenery>(scenery);
  }
  prefs.end();
  return settings;
}

bool saveSettings(const Settings& settings) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) {
    return false;
  }
  bool ok = prefs.putString(kKeySsid, settings.ssid) > 0;
  // An empty password is valid (open network); putString reports 0 bytes for it.
  ok = (prefs.putString(kKeyPass, settings.pass) > 0 || settings.pass.isEmpty()) && ok;
  ok = prefs.putString(kKeyZone, settings.tz) > 0 && ok;
  ok = prefs.putInt(kKeyRotation, settings.rotation) > 0 && ok;
  ok = prefs.putInt(kKeyScenery, static_cast<int32_t>(settings.scenery)) > 0 && ok;
  prefs.end();
  return ok;
}

String setupPassword() {
  Preferences prefs;
  const bool opened = prefs.begin(kNamespace, false);
  String password = opened ? readString(prefs, kKeySetupPass, "") : String();
  if (password.length() != kSetupPasswordLength) {
    password = "";
    for (size_t i = 0; i < kSetupPasswordLength; ++i) {
      // The alphabet has exactly 32 entries, so the modulo introduces no bias.
      password += kPasswordAlphabet[esp_random() % (sizeof(kPasswordAlphabet) - 1)];
    }
    if (!opened || prefs.putString(kKeySetupPass, password) == 0) {
      Serial.println("[settings] could not store the setup password; it will change next time");
    }
  }
  if (opened) {
    prefs.end();
  }
  return password;
}
