// Hardware and behaviour configuration. Nothing here is secret: Wi-Fi
// credentials are entered through the setup hotspot and live in NVS only.
#pragma once

#include <stdint.h>

// ---- E-paper panel ---------------------------------------------------------
// Any black/white or black/white/red SPI panel supported by GxEPD2 works; the
// layout adapts to the resolution. Set the driver class and matching template:
//
//   Waveshare 7.5" (B)    800x480 black/white/red  GxEPD2_750c_Z08        GxEPD2_3C
//   Waveshare 7.5" V2     800x480 black/white      GxEPD2_750_T7          GxEPD2_BW
//   Waveshare 4.2" (B) V2 400x300 black/white/red  GxEPD2_420c_Z21        GxEPD2_3C
//   Waveshare 4.2" V2     400x300 black/white      GxEPD2_420_GDEY042T81  GxEPD2_BW
//
// Full list: https://github.com/ZinggJM/GxEPD2#supported-spi-e-paper-panels-from-good-display
#define EPD_PANEL GxEPD2_750c_Z08
#define EPD_TEMPLATE GxEPD2_3C

// ---- Wiring (ESP32 GPIO numbers) -------------------------------------------
// SCK/MOSI/CS/DC/RST are the pins the original TFT build used.
constexpr int8_t PIN_EPD_SCK = 18;   // panel CLK
constexpr int8_t PIN_EPD_MOSI = 23;  // panel DIN
constexpr int8_t PIN_EPD_CS = 27;
constexpr int8_t PIN_EPD_DC = 26;
constexpr int8_t PIN_EPD_RST = 25;
constexpr int8_t PIN_EPD_BUSY = 33;

// Wakes the board into setup mode. Active low, must be an RTC-capable GPIO.
// GPIO0 is the BOOT button on ESP32 dev boards.
constexpr int8_t PIN_SETUP_BUTTON = 0;

// ---- Behaviour -------------------------------------------------------------
constexpr char SETUP_HOTSPOT_NAME[] = "Christmas-Setup";
constexpr uint32_t SETUP_TIMEOUT_MS = 10UL * 60UL * 1000UL;  // idle time before the hotspot closes

constexpr char NTP_SERVER_PRIMARY[] = "pool.ntp.org";
constexpr char NTP_SERVER_FALLBACK[] = "time.nist.gov";
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t NTP_TIMEOUT_MS = 15000;

// The daily wake-up is aimed this long after local midnight.
constexpr uint32_t WAKE_AFTER_MIDNIGHT_S = 60;

// Retry cadence while the clock has never been set (no Wi-Fi since power-on).
constexpr uint32_t RETRY_MIN_S = 5UL * 60UL;
constexpr uint32_t RETRY_MAX_S = 6UL * 60UL * 60UL;

// A "not synced" note appears once the last successful time sync is this old.
constexpr uint32_t STALE_AFTER_S = 48UL * 60UL * 60UL;
