# Christmas countdown

A wall display that shows how many days are left until Christmas. An ESP32 drives an
e-paper panel, updates it once a day just after midnight and sleeps the rest of the time.

![Countdown screen](docs/preview-countdown.png)

## How it works

- The board is in deep sleep almost all the time. The e-paper panel keeps its image without power.
- Shortly after local midnight it wakes, joins your Wi-Fi for a few seconds to read the time
  (NTP), redraws the panel if the number changed, and goes back to sleep.
- On 25 December it shows "Merry Christmas!". From the 26th it counts down to next year's.
- Pressing the **BOOT** button opens a setup hotspot for changing Wi-Fi, time zone or orientation.
- Nothing listens on your network in normal operation, and no cloud account is involved.

## Parts

| Part | Notes |
| --- | --- |
| ESP32 dev board | Classic ESP32 with a BOOT button on GPIO0, e.g. the DOIT ESP32 DevKit v1 |
| SPI e-paper panel with its driver board | Default: Waveshare 7.5" e-Paper (B), 800x480, black/white/red |
| USB power supply and cable | Any phone charger |

Any black/white or black/white/red panel supported by
[GxEPD2](https://github.com/ZinggJM/GxEPD2) works, see [Using another panel](#using-another-panel).
Three-colour panels take about 20 seconds to refresh, which does not matter once a day.

## Wiring

Wire it with USB unplugged. The panel runs on 3.3 V: never connect it to 5 V.

![Wiring between the e-paper driver board and the ESP32](docs/wiring.svg)

| Panel driver board | ESP32 |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| DIN | GPIO23 |
| CLK | GPIO18 |
| CS | GPIO27 |
| DC | GPIO26 |
| RST | GPIO25 |
| BUSY | GPIO33 |

If the driver board has a `PWR` pin (recent Waveshare boards), connect it to 3V3 as well.
Set the board's switches as Waveshare documents for your panel, with the interface on 4-line SPI.
The pins can be changed in [include/config.h](include/config.h).

## Build and flash

Install [PlatformIO](https://platformio.org/install) (CLI or the VS Code extension), connect the
board over USB, then:

```sh
pio run -t upload      # build and flash
pio device monitor     # optional: watch the log at 115200 baud
```

## First-time setup

A board without settings starts in setup mode and shows instructions on the panel:

![Setup screen](docs/preview-setup.png)

1. On your phone, join the `Christmas-Setup` Wi-Fi using the password shown on the panel.
   The password is random per device, generated on first use.
2. The settings page opens by itself; otherwise browse to `http://192.168.4.1`.
3. Enter your Wi-Fi name and password, pick a time zone and orientation, and save.

The board restarts, fetches the time and draws the countdown. The hotspot closes after
10 minutes without activity; press BOOT to reopen it.

To change settings later, press **BOOT** once (not while pressing EN/RESET, which would enter
flashing mode) and repeat the steps above. The Wi-Fi password field can be left blank to keep
the saved one.

## What the panel tells you

| Screen | Meaning |
| --- | --- |
| Big number | Days until 25 December in your time zone |
| "Clock not synced" note under the number | No successful time sync for 48 hours; the count continues on the internal clock |
| "No Wi-Fi" | After power-on the network could not be joined. Retries by itself, from every 5 minutes up to every 6 hours |
| "No internet time" | Wi-Fi works but the time servers did not answer. Retries the same way |

The serial log (`pio device monitor`) shows the wake reason, the date it computed and how long
it will sleep. A `Busy Timeout!` line there means the panel wiring or panel type is wrong.

## Using another panel

Edit the two lines at the top of [include/config.h](include/config.h): the GxEPD2 driver class
for your panel and the matching template (`GxEPD2_BW` or `GxEPD2_3C`). Common choices are listed
there. The layout scales to the panel resolution; nothing else needs to change.

## Power

On USB power the consumption is irrelevant. For battery use the firmware is already suitable
(a few seconds of Wi-Fi per day), but a DevKit v1 is not: its regulator and USB chip draw
several milliamps even while the ESP32 sleeps. Use a board designed for low sleep current.

## Development

```sh
pio test -e native               # unit tests for the date maths (needs gcc/g++ on PATH)
python tools/preview/render.py   # render every screen to .pio/preview/*.png, no hardware needed
```

- [src/main.cpp](src/main.cpp): wake-up flow (setup or daily update, then deep sleep).
- [src/countdown.h](src/countdown.h): date maths, pure and unit-tested.
- [src/screens.cpp](src/screens.cpp): everything that is drawn. It only uses the Adafruit GFX
  API, so the preview tool compiles the same file on a PC.
- [src/display.cpp](src/display.cpp): the GxEPD2 panel driver.
- [src/portal.cpp](src/portal.cpp), [src/settings.cpp](src/settings.cpp): setup hotspot and
  stored settings.

The large typefaces in [src/fonts/](src/fonts/) are generated, not hand-edited:

```sh
python tools/make_font.py AbrilFatface-Regular.ttf --size 169 --chars 0-9 --name CountdownDigits -o src/fonts/CountdownDigits.h
python tools/make_font.py AbrilFatface-Regular.ttf --size 108 --name CountdownTitle -o src/fonts/CountdownTitle.h
python tools/make_font.py AbrilFatface-Regular.ttf --size 54 --name CountdownText -o src/fonts/CountdownText.h
```

Both Python tools need Pillow; the preview also needs a C++ compiler (`g++`, `clang++`, or
`pip install ziglang`). Library and platform versions are pinned in
[platformio.ini](platformio.ini).

## Legacy TFT version

[legacy/schematik-tft/main.cpp](legacy/schematik-tft/main.cpp) is the original single-file
firmware for an ILI9341 TFT, kept for reference only. It is not built, and it has known
problems: a fixed default password for its always-on hotspot and admin page, and a custom time
zone that resets to UTC when settings are saved again.

## Licences

- The bitmap fonts in `src/fonts/` are derived from Abril Fatface by TypeTogether, used under
  the SIL Open Font License 1.1 ([src/fonts/OFL.txt](src/fonts/OFL.txt)).
- GxEPD2 is GPL-3.0, which applies to firmware binaries built with it.
