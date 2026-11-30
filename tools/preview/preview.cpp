// Renders the firmware's screens into image files on a PC, using the same
// src/screens.cpp and src/scenery.cpp the device runs. Built and driven by
// render.py.
//
// Usage: preview <output-dir> <width> <height> <tag>
#include <stdio.h>
#include <stdlib.h>

#include <string>

#include "countdown.h"
#include "screens.h"

namespace {

// Same RGB565 values GxEPD2 uses for its colour constants.
constexpr uint16_t kWhite = 0xFFFF;
constexpr uint16_t kBlack = 0x0000;
constexpr uint16_t kRed = 0xF800;

bool writePpm(const std::string& path, GFXcanvas16& canvas) {
  FILE* file = fopen(path.c_str(), "wb");
  if (!file) {
    fprintf(stderr, "cannot write %s\n", path.c_str());
    return false;
  }
  fprintf(file, "P6\n%d %d\n255\n", canvas.width(), canvas.height());
  for (int16_t y = 0; y < canvas.height(); ++y) {
    for (int16_t x = 0; x < canvas.width(); ++x) {
      const uint16_t pixel = canvas.getPixel(x, y);
      const unsigned char rgb[3] = {
          static_cast<unsigned char>(((pixel >> 11) & 0x1F) * 255 / 31),
          static_cast<unsigned char>(((pixel >> 5) & 0x3F) * 255 / 63),
          static_cast<unsigned char>((pixel & 0x1F) * 255 / 31),
      };
      fwrite(rgb, 1, sizeof(rgb), file);
    }
  }
  return fclose(file) == 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 5) {
    fprintf(stderr, "usage: %s <output-dir> <width> <height> <tag>\n", argv[0]);
    return 2;
  }
  const std::string outputDir = argv[1];
  const int width = atoi(argv[2]);
  const int height = atoi(argv[3]);
  const std::string tag = argv[4];
  if (width < 64 || height < 64 || width > 4096 || height > 4096) {
    fprintf(stderr, "width and height must be between 64 and 4096\n");
    return 2;
  }

  const Palette threeColour{kWhite, kBlack, kRed};
  const Palette blackWhite{kWhite, kBlack, kBlack};
  GFXcanvas16 canvas(width, height);
  bool ok = true;
  const auto save = [&](const char* name) {
    ok = writePpm(outputDir + "/" + tag + "-" + name + ".ppm", canvas) && ok;
  };

  // The countdown as the firmware draws it on a given date.
  const auto countdown = [&](const char* name, int year, int month, int day, Scenery scenery,
                             const Palette& colors = Palette{kWhite, kBlack, kRed},
                             bool stale = false) {
    drawCountdown(canvas, colors, daysUntilChristmas(year, month, day), stale,
                  backdropFor(scenery, year, month, day));
    save(name);
  };

  // Without a scene. 28 February is 300 days ahead, the widest number of the
  // year in the digit font.
  countdown("plain-nov-17", 2026, 11, 17, Scenery::Off);
  countdown("plain-feb-28", 2027, 2, 28, Scenery::Off);
  countdown("plain-dec-18", 2026, 12, 18, Scenery::Off);
  countdown("plain-dec-24", 2026, 12, 24, Scenery::Off);
  countdown("plain-christmas", 2026, 12, 25, Scenery::Off);
  countdown("plain-stale", 2026, 8, 23, Scenery::Off, threeColour, true);
  countdown("plain-nov-17-bw", 2026, 11, 17, Scenery::Off, blackWhite);

  // The festive scene: early, during advent (a bauble a day), on the day and after.
  countdown("festive-nov-01", 2026, 11, 1, Scenery::SeasonsNorth);
  countdown("festive-nov-17", 2026, 11, 17, Scenery::SeasonsNorth);
  countdown("festive-nov-18", 2026, 11, 18, Scenery::SeasonsNorth);  // the next day's frame
  countdown("festive-dec-12", 2026, 12, 12, Scenery::SeasonsNorth);
  countdown("festive-dec-24", 2026, 12, 24, Scenery::SeasonsNorth);
  countdown("festive-christmas", 2026, 12, 25, Scenery::SeasonsNorth);
  countdown("festive-dec-28", 2026, 12, 28, Scenery::SeasonsNorth);
  countdown("festive-nov-17-bw", 2026, 11, 17, Scenery::SeasonsNorth, blackWhite);
  countdown("festive-christmas-bw", 2026, 12, 25, Scenery::SeasonsNorth, blackWhite);

  // The seasons, at the start and towards the end of each.
  countdown("winter-jan-20", 2027, 1, 20, Scenery::SeasonsNorth);
  countdown("winter-feb-28", 2027, 2, 28, Scenery::SeasonsNorth);
  countdown("spring-mar-05", 2027, 3, 5, Scenery::SeasonsNorth);
  countdown("spring-may-20", 2027, 5, 20, Scenery::SeasonsNorth);
  countdown("summer-jul-18", 2027, 7, 18, Scenery::SeasonsNorth);
  countdown("summer-jul-19", 2027, 7, 19, Scenery::SeasonsNorth);
  countdown("summer-stale", 2027, 8, 23, Scenery::SeasonsNorth, threeColour, true);
  countdown("autumn-sep-03", 2027, 9, 3, Scenery::SeasonsNorth);
  countdown("autumn-oct-25", 2027, 10, 25, Scenery::SeasonsNorth);
  countdown("summer-jul-18-bw", 2027, 7, 18, Scenery::SeasonsNorth, blackWhite);
  countdown("autumn-oct-25-bw", 2027, 10, 25, Scenery::SeasonsNorth, blackWhite);
  countdown("south-jan-20", 2027, 1, 20, Scenery::SeasonsSouth);
  countdown("snow-jul-18", 2027, 7, 18, Scenery::AlwaysSnow);

  drawSetup(canvas, threeColour, "Christmas-Setup", "abcd2345", "192.168.4.1", 10);
  save("setup");
  // The longest network name Wi-Fi allows.
  drawNoWifi(canvas, threeColour, "A-Network-Name-Of-32-Characters!");
  save("no-wifi");
  drawNoTime(canvas, threeColour);
  save("no-time");

  return ok ? 0 : 1;
}
