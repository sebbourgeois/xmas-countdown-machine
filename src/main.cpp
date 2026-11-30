// Christmas countdown for an ESP32 driving an e-paper panel.
//
// The board spends its life in deep sleep. Once a day, just after local
// midnight, it wakes, joins Wi-Fi to read the time, redraws the panel if the
// day changed (the new number, and the next frame of the seasonal scene) and
// goes back to sleep. Pressing the BOOT button wakes it into a setup hotspot
// instead. There is no loop: every wake-up is a fresh boot that ends in deep
// sleep or a restart.
#include <Arduino.h>
#include <WiFi.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <time.h>

#include "config.h"
#include "countdown.h"
#include "display.h"
#include "portal.h"
#include "settings.h"

namespace {

// Identifies what the panel currently shows, so an identical frame is not
// redrawn (a three-colour refresh is ~20 s of flashing). Values >= 0 are
// countdown frames, see countdownFrame().
constexpr int32_t kFrameUnknown = -1;
constexpr int32_t kFrameSetup = -2;
constexpr int32_t kFrameNoWifi = -3;
constexpr int32_t kFrameNoTime = -4;

// RTC memory survives deep sleep, but not a power cut.
RTC_DATA_ATTR int32_t shownFrame = kFrameUnknown;
RTC_DATA_ATTR int64_t lastSyncEpoch = 0;  // 0: clock not set since power-on
RTC_DATA_ATTR uint32_t failedAttempts = 0;

Settings settings;

enum class Sync { Ok, NoWifi, NoTime };

void forgetState() {
  shownFrame = kFrameUnknown;
  lastSyncEpoch = 0;
  failedAttempts = 0;
}

// Deep sleep until the timer expires or the setup button is pressed.
// `seconds` 0 waits for the button only.
[[noreturn]] void sleepFor(uint64_t seconds) {
  const gpio_num_t button = static_cast<gpio_num_t>(PIN_SETUP_BUTTON);
  rtc_gpio_pullup_en(button);
  rtc_gpio_pulldown_dis(button);
  esp_sleep_enable_ext0_wakeup(button, 0);
  if (seconds > 0) {
    esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
  }
  Serial.printf("[sleep] %llu s (0 = until the button is pressed)\n",
                static_cast<unsigned long long>(seconds));
  Serial.flush();
  esp_deep_sleep_start();
}

void show(int32_t frame, const DrawFn& draw) {
  if (frame == shownFrame) {
    Serial.println("[display] already showing this frame");
    return;
  }
  displayShow(settings.rotation, draw);
  shownFrame = frame;
}

// Joins Wi-Fi, sets the clock from NTP and turns the radio off again.
Sync syncClock() {
  WiFi.persistent(false);  // credentials live in our own NVS namespace
  WiFi.mode(WIFI_STA);
  WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
  const uint32_t wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < WIFI_TIMEOUT_MS) {
    delay(100);
  }

  Sync result = Sync::NoWifi;
  if (WiFi.status() == WL_CONNECTED) {
    result = Sync::NoTime;
    configTzTime(settings.tz.c_str(), NTP_SERVER_PRIMARY, NTP_SERVER_FALLBACK);
    const uint32_t ntpStart = millis();
    while (result != Sync::Ok && millis() - ntpStart < NTP_TIMEOUT_MS) {
      if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        result = Sync::Ok;
      } else {
        delay(100);
      }
    }
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  return result;
}

// Seconds from `now` to the next wake-up, shortly after the coming local
// midnight. mktime() resolves month ends and daylight-saving changes.
uint64_t secondsUntilNextWake(time_t now) {
  struct tm next;
  localtime_r(&now, &next);
  next.tm_mday += 1;
  next.tm_hour = 0;
  next.tm_min = 0;
  next.tm_sec = WAKE_AFTER_MIDNIGHT_S;
  next.tm_isdst = -1;
  const time_t wake = mktime(&next);
  constexpr uint64_t kFallbackSeconds = 3600;
  return wake > now ? static_cast<uint64_t>(wake - now) : kFallbackSeconds;
}

// The scene needs no part in this: it follows from the date, like `days`, and
// saving new settings forgets the shown frame.
int32_t countdownFrame(int32_t days, bool stale) {
  return days * 2 + (stale ? 1 : 0);
}

void showSyncError(Sync sync) {
  if (sync == Sync::NoWifi) {
    show(kFrameNoWifi, [](Adafruit_GFX& gfx, const Palette& colors) {
      drawNoWifi(gfx, colors, settings.ssid.c_str());
    });
  } else {
    show(kFrameNoTime, drawNoTime);
  }
}

// The daily job: sync the clock, redraw if needed, sleep until after midnight.
[[noreturn]] void runUpdate() {
  // The time zone is process state and is lost in deep sleep; the clock is not.
  setenv("TZ", settings.tz.c_str(), 1);
  tzset();

  const Sync sync = syncClock();
  const time_t now = time(nullptr);
  if (sync == Sync::Ok) {
    lastSyncEpoch = now;
    failedAttempts = 0;
  } else {
    ++failedAttempts;
    Serial.printf("[time] sync failed (%s), attempt %lu\n",
                  sync == Sync::NoWifi ? "no Wi-Fi" : "no NTP answer",
                  static_cast<unsigned long>(failedAttempts));
  }

  if (lastSyncEpoch == 0) {
    // Never synced since power-on: there is no date to show yet.
    showSyncError(sync);
    sleepFor(retryDelaySeconds(failedAttempts, RETRY_MIN_S, RETRY_MAX_S));
  }

  // Sync failed but the clock kept running through deep sleep: carry on with
  // it, and say so on the panel once it has been drifting for a while.
  struct tm local;
  localtime_r(&now, &local);
  const int32_t year = local.tm_year + 1900;
  const uint32_t month = local.tm_mon + 1;
  const uint32_t day = local.tm_mday;
  const int32_t days = daysUntilChristmas(year, month, day);
  const Backdrop backdrop = backdropFor(settings.scenery, year, month, day);
  const bool stale = now - lastSyncEpoch > static_cast<int64_t>(STALE_AFTER_S);
  Serial.printf("[time] %04d-%02d-%02d %02d:%02d, %ld days to go, scene %d%s\n",
                local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min,
                static_cast<long>(days), static_cast<int>(backdrop.scene),
                stale ? " (clock not synced recently)" : "");

  show(countdownFrame(days, stale), [=](Adafruit_GFX& gfx, const Palette& colors) {
    drawCountdown(gfx, colors, days, stale, backdrop);
  });
  // Measured from the same instant as the date above, so a wake-up that lands
  // seconds before midnight cannot skip a day.
  sleepFor(secondsUntilNextWake(now));
}

// Setup hotspot, opened by the BOOT button or when nothing is configured yet.
[[noreturn]] void runSetup() {
  WiFi.mode(WIFI_AP);  // radio on first: the hardware RNG needs it for real entropy
  const String password = setupPassword();
  if (!portalBegin(settings, password)) {
    Serial.println("[setup] could not start the hotspot");
    sleepFor(RETRY_MIN_S);
  }

  const String address = WiFi.softAPIP().toString();
  show(kFrameSetup, [&](Adafruit_GFX& gfx, const Palette& colors) {
    drawSetup(gfx, colors, SETUP_HOTSPOT_NAME, password.c_str(), address.c_str(),
              SETUP_TIMEOUT_MS / 60000UL);
  });

  const bool saved = portalServe();
  Serial.println(saved ? "[setup] settings saved" : "[setup] closed without changes");
  if (settings.configured()) {
    // Start over with the (possibly new) settings; this redraws the countdown.
    forgetState();
    ESP.restart();
  }
  // Never configured and nobody came: leave the instructions on the panel and
  // wait for the button rather than keeping a hotspot open forever.
  sleepFor(0);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  settings = loadSettings();
  const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  Serial.printf("[boot] wake cause %d, %s\n", static_cast<int>(cause),
                settings.configured() ? "configured" : "not configured");

  if (cause == ESP_SLEEP_WAKEUP_EXT0 || !settings.configured()) {
    runSetup();
  }
  runUpdate();
}

void loop() {}
