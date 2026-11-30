<div align="center">

# Christmas countdown

*An e-paper wall display that tells you how many days are left until Christmas, in a scene that
follows the time of year.*

![Platform](https://img.shields.io/badge/platform-ESP32-3c7ebb)
![Framework](https://img.shields.io/badge/framework-Arduino-00979d)
![Build](https://img.shields.io/badge/build-PlatformIO-f5822a)
![Display](https://img.shields.io/badge/display-e--paper%20%2F%20GxEPD2-222222)

[Quick start](#quick-start) • [Features](#features) • [Scenes](#scenes) • [Parts and wiring](#parts-and-wiring) • [Build and flash](#build-and-flash) • [First-time setup](#first-time-setup) • [Configuration](#configuration) • [Troubleshooting](#troubleshooting) • [Development](#development)

![Countdown screen](docs/preview-countdown.png)

</div>

An ESP32 drives an e-paper panel, refreshes it once a day just after midnight and spends the rest
of its time in deep sleep. The panel keeps its image without power, so the display looks like a
printed card that quietly changes its number every night. Setup happens from your phone through a
temporary hotspot: no cloud account, app or open port is involved.

## Quick start

1. Wire the panel's driver board to the ESP32 as shown in [Parts and wiring](#parts-and-wiring).
2. Install [PlatformIO](https://platformio.org/install), plug the board in over USB and flash it:
   ```sh
   pio run -e esp32 -t upload
   ```
3. On your phone, join the `Christmas-Setup` Wi-Fi with the password shown on the panel, enter
   your Wi-Fi details and time zone, and save. See [First-time setup](#first-time-setup).

The board restarts, fetches the time and draws the countdown. From then on it looks after itself.

> [!NOTE]
> The firmware is configured for the Waveshare 7.5" (B) panel. For another panel, change two
> lines in [include/config.h](include/config.h) before flashing, see [Using another panel](#using-another-panel).

## Features

- **Set and forget.** The board sleeps almost all the time and wakes once a day to update the
  number. An identical frame is never redrawn.
- **Seasonal scenes.** Around the number it draws a [scene](#scenes) for the time of year: falling
  snow in November and December, the season's weather in the other months. The scene moves one
  frame per day.
- **Accurate dates.** It reads the time from NTP in your time zone, so month ends, leap years and
  daylight-saving changes are handled. On 25 December it shows "Merry Christmas!" and from the 26th
  it counts down to next year.
- **Private by design.** The board joins your Wi-Fi for a few seconds a day, only to read the time.
  Nothing listens on your network in normal operation.
- **Phone setup.** Press the BOOT button to open a setup hotspot and change Wi-Fi, time zone,
  orientation or scenery from a captive-portal page. The hotspot password is random per device and
  shown on the panel.
- **Any panel.** Works with any black/white or black/white/red SPI panel supported by
  [GxEPD2](https://github.com/ZinggJM/GxEPD2); the layout scales to the resolution, portrait or
  landscape.
- **Honest status.** If the clock cannot be set, the panel says why ("No Wi-Fi", "No internet time")
  and the board retries by itself.

## Scenes

| Months | Scene | What changes from one day to the next |
| --- | --- | --- |
| November, December | Snow falling on firs and a cabin | The flakes fall, and the snowfall thickens towards Christmas. In December the big fir gets one bauble a day, then its star and presents on the 25th |
| January, February | Winter: a bare tree and a snowman | Light snow falls |
| March to May | Spring: sun on one side, a shower on the other | The rain falls, the tree comes into blossom and the tulips open one after another |
| June to August | Summer: a beach under a warm sun | A boat sails across the bay, the waves roll and the gulls fly on |
| September, October | Autumn: wind and toadstools | Leaves blow past while the tree sheds its own |

| | |
| --- | --- |
| ![Winter](docs/preview-winter.png) | ![Spring](docs/preview-spring.png) |
| ![Summer](docs/preview-summer.png) | ![Autumn](docs/preview-autumn.png) |
| ![Advent](docs/preview-advent.png) | ![Christmas Day](docs/preview-christmas.png) |

An e-paper panel cannot play an animation: a refresh takes seconds (about 20 on a three-colour
panel) and flashes the whole panel. So a scene moves one frame per day instead, with each midnight
refresh.

The **Scenery** choice on the setup page selects the seasons of the northern or of the southern
hemisphere, snow all year, or no scene at all. Without a scene the number takes the whole panel.
On a black/white panel the red accents are drawn in black.

## Parts and wiring

| Part | Notes |
| --- | --- |
| ESP32 dev board | Classic ESP32 with a BOOT button on GPIO0, e.g. the DOIT ESP32 DevKit v1 |
| SPI e-paper panel with its driver board | Default: Waveshare 7.5" e-Paper (B), 800x480, black/white/red |
| USB power supply and cable | Any phone charger |

Any black/white or black/white/red panel supported by GxEPD2 works, see
[Using another panel](#using-another-panel). Three-colour panels take about 20 seconds to refresh,
which does not matter once a day.

> [!CAUTION]
> Wire it with USB unplugged. The panel runs on 3.3 V: never connect it to 5 V.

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

If the driver board has a `PWR` pin (recent Waveshare boards), connect it to 3V3 as well. Set the
board's switches as Waveshare documents for your panel, with the interface on 4-line SPI. The pins
can be changed in [include/config.h](include/config.h).

## Build and flash

Install [PlatformIO](https://platformio.org/install) (CLI or the VS Code extension), connect the
board over USB, then:

```sh
pio run -e esp32 -t upload   # build and flash
pio device monitor           # optional: watch the log at 115200 baud
```

Platform and library versions are pinned in [platformio.ini](platformio.ini), so the build is
reproducible: PlatformIO downloads the exact versions on the first run.

> [!TIP]
> The serial monitor is configured not to toggle DTR/RTS, because those lines are wired to GPIO0,
> which is also the setup button. If you use another serial tool, disable hardware flow control.

## First-time setup

A board without settings starts in setup mode and shows instructions on the panel:

![Setup screen](docs/preview-setup.png)

1. On your phone, join the `Christmas-Setup` Wi-Fi using the password shown on the panel. The
   password is random per device, generated on first use.
2. The settings page opens by itself; otherwise browse to `http://192.168.4.1`.
3. Enter your Wi-Fi name and password, pick a time zone, orientation and scenery, and save.

The board restarts, fetches the time and draws the countdown. The hotspot closes after 10 minutes
without activity; press BOOT to reopen it.

To change settings later, press **BOOT** once and repeat the steps above. The Wi-Fi password
field can be left blank to keep the saved one.

> [!IMPORTANT]
> Press BOOT on its own. Holding it while pressing EN/RESET puts the ESP32 into flashing mode
> instead of opening the hotspot.

The time zone list covers common regions. For anything else, type a
[POSIX TZ rule](https://www.gnu.org/software/libc/manual/html_node/TZ-Variable.html) in the custom
field, for example `MST7` for Arizona.

### What the panel tells you

| Screen | Meaning |
| --- | --- |
| Big number | Days until 25 December in your time zone |
| "Merry Christmas!" | It is 25 December |
| "Clock not synced" note under the number | No successful time sync for 48 hours; the count continues on the internal clock |
| "No Wi-Fi" | After power-on the network could not be joined. Retries by itself, from every 5 minutes up to every 6 hours |
| "No internet time" | Wi-Fi works but the time servers did not answer. Retries the same way |

## Configuration

Everything configurable at build time lives in [include/config.h](include/config.h). Nothing in
it is secret: Wi-Fi credentials are entered through the hotspot and stored in the ESP32's NVS flash.

### Using another panel

Edit the two lines at the top of `include/config.h`: the GxEPD2 driver class for your panel and the
matching template (`GxEPD2_BW` or `GxEPD2_3C`). Common choices are listed there:

| Panel | Resolution | Driver class | Template |
| --- | --- | --- | --- |
| Waveshare 7.5" (B) | 800x480, black/white/red | `GxEPD2_750c_Z08` | `GxEPD2_3C` |
| Waveshare 7.5" V2 | 800x480, black/white | `GxEPD2_750_T7` | `GxEPD2_BW` |
| Waveshare 4.2" (B) V2 | 400x300, black/white/red | `GxEPD2_420c_Z21` | `GxEPD2_3C` |
| Waveshare 4.2" V2 | 400x300, black/white | `GxEPD2_420_GDEY042T81` | `GxEPD2_BW` |

The full list is in the
[GxEPD2 README](https://github.com/ZinggJM/GxEPD2#supported-spi-e-paper-panels-from-good-display).
The layout scales to the panel resolution; nothing else needs to change.

### Timing and retries

The same file sets the wake-up offset after midnight (60 s), the Wi-Fi and NTP timeouts, the NTP
servers, the retry cadence when the clock has never been set (5 minutes, doubling up to 6 hours),
the idle timeout of the setup hotspot (10 minutes) and how old a time sync may be before the panel
notes it (48 hours).

### Power

On USB power the consumption is irrelevant. For battery use the firmware is already suitable (a
few seconds of Wi-Fi per day), but a DevKit v1 is not: its regulator and USB chip draw several
milliamps even while the ESP32 sleeps. Use a board designed for low sleep current.

## Troubleshooting

The serial log (`pio device monitor`, 115200 baud) shows the wake reason, the date it computed and
how long it will sleep.

| Symptom | What to check |
| --- | --- |
| `Busy Timeout!` in the log, panel stays blank | Wiring (especially BUSY, RST and CS) or the wrong driver class in `include/config.h` |
| Panel shows "No Wi-Fi" | Network name or password; the ESP32 only supports 2.4 GHz networks |
| Panel shows "No internet time" | Outbound NTP (UDP port 123) is blocked, or the network has no internet access |
| Hotspot does not appear | Wait a few seconds after pressing BOOT; the board may have been mid-update. Try again once the log shows `[sleep]` |
| Settings page does not open by itself | Browse to `http://192.168.4.1` while connected to `Christmas-Setup` |
| Number is off by one | Check the time zone; the count uses calendar days in the configured zone |
| Panel still shows yesterday after a power cut | Expected: the board redraws at the next wake-up, once it has the time again |

## Development

```sh
pio run -e esp32                 # compile the firmware
pio test -e native               # unit tests for the date maths (needs gcc/g++ on PATH)
python tools/preview/render.py   # render every screen to .pio/preview/*.png, no hardware needed
```

### How it works

There is no `loop()`. Every wake-up is a fresh boot: `setup()` decides between the setup hotspot
(button press, or nothing configured yet) and the daily update, then ends in deep sleep or a
restart. The daily update joins Wi-Fi, sets the clock from NTP, turns the radio off, computes the
day count and the scene for the date, redraws the panel if the frame changed and sleeps until just
after the next local midnight.

State that must survive deep sleep (what the panel shows, when the clock was last set, how many
attempts failed) lives in `RTC_DATA_ATTR` variables. If a sync fails after the clock was set once,
the board carries on with its internal clock and notes it on the panel after 48 hours.

### Project layout

| Path | Purpose |
| --- | --- |
| [src/main.cpp](src/main.cpp) | Wake-up flow: setup or daily update, then deep sleep |
| [src/countdown.h](src/countdown.h) | Date maths, which scene goes with which date, and retry back-off; pure functions, unit-tested on the host |
| [src/screens.cpp](src/screens.cpp) | The layout of every screen. Uses only the Adafruit GFX API, so it also compiles on a PC |
| [src/scenery.cpp](src/scenery.cpp) | The seasonal scenes drawn around the countdown. Adafruit GFX only, like `screens.cpp` |
| [src/display.cpp](src/display.cpp) | The GxEPD2 panel driver, paged to keep the frame buffer small |
| [src/portal.cpp](src/portal.cpp) | Setup hotspot: captive-portal DNS and the settings page |
| [src/settings.cpp](src/settings.cpp) | Settings in NVS and the per-device hotspot password |
| [src/fonts/](src/fonts/) | Generated bitmap fonts |
| [include/config.h](include/config.h) | Panel type, pins and timing |
| [test/test_countdown/](test/test_countdown/) | Unity tests for `countdown.h` |
| [tools/preview/](tools/preview/) | Renders the screens to PNG on a PC |
| [tools/make_font.py](tools/make_font.py) | Converts a TrueType font into an Adafruit GFX header |
| [docs/](docs/) | Wiring diagram and the preview images used in this README |
| [legacy/](legacy/) | The original TFT firmware, reference only |

### Previewing the screens

After changing anything in `src/screens.cpp` or `src/scenery.cpp`, render the previews and look
at the PNGs; it is the only way to check the layout without hardware. The countdown is rendered
for a list of dates in [tools/preview/preview.cpp](tools/preview/preview.cpp), in three colours
and in black/white; add a date there to see what the panel will show on it.

```sh
python tools/preview/render.py                 # 800x480 and 400x300
python tools/preview/render.py --size 480x800  # portrait 7.5"
```

The script needs Pillow, the project libraries (`pio pkg install` or any build once) and a C++17
compiler: `g++` or `clang++` on PATH, or `pip install ziglang`.

### Writing a scene

A scene is drawn once per page of the panel buffer, so it must paint the same picture every time
it is called. Scenes take their variation from hashes (`chance()` in `src/scenery.cpp`), never
from `rand()` or other state; what moves in a scene moves with the day count. Scenes keep out of
the text by testing against `Stage::text`, and nothing in a scene may assume a panel size.

### Fonts

The stock Adafruit GFX fonts stop at 24 pt, far too small for a wall display. The large typefaces
in [src/fonts/](src/fonts/) are generated from Abril Fatface, not hand-edited.

<details>
<summary>Regenerating the fonts</summary>

```sh
python tools/make_font.py AbrilFatface-Regular.ttf --size 169 --chars 0-9 --name CountdownDigits -o src/fonts/CountdownDigits.h
python tools/make_font.py AbrilFatface-Regular.ttf --size 126 --chars 0-9 --name CountdownDigitsSmall -o src/fonts/CountdownDigitsSmall.h
python tools/make_font.py AbrilFatface-Regular.ttf --size 108 --name CountdownTitle -o src/fonts/CountdownTitle.h
python tools/make_font.py AbrilFatface-Regular.ttf --size 54 --name CountdownText -o src/fonts/CountdownText.h
```

The script needs Pillow (`pip install pillow`).

</details>

Abril Fatface is by TypeTogether and used under the SIL Open Font License 1.1, see
[src/fonts/OFL.txt](src/fonts/OFL.txt). GxEPD2 is GPL-3.0, which applies to firmware binaries
built with it.

### Conventions

- `src/screens.cpp`, `src/scenery.cpp` and `src/countdown.h` must not include ESP32 or GxEPD2
  headers; the preview tool and the native tests compile them on a PC.
- The pin assignment appears in three places that must agree: `include/config.h`, the wiring
  table above and the hand-drawn diagram [docs/wiring.svg](docs/wiring.svg).
- Platform and library versions in [platformio.ini](platformio.ini) are pinned exactly.
- No credentials in the repository.

## Legacy TFT version

[legacy/schematik-tft/main.cpp](legacy/schematik-tft/main.cpp) is the original single-file
firmware for an ILI9341 TFT, kept for reference only. It is not built, and it has known problems:
a fixed default password for its always-on hotspot and admin page, and a custom time zone that
resets to UTC when settings are saved again.

> [!NOTE]
> The e-paper firmware reads the same NVS namespace and keys as the TFT version, so a board that
> was already set up keeps its Wi-Fi settings after being reflashed.
