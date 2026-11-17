// Renders the firmware's screens into image files on a PC, using the same
// src/screens.cpp the device runs. Built and driven by render.py.
//
// Usage: preview <output-dir> <width> <height> <tag>
#include <stdio.h>
#include <stdlib.h>

#include <string>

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

  struct Case {
    const char* name;
    int days;
    bool stale;
  };
  // 300 is the widest number of the year in the digit font.
  const Case cases[] = {
      {"days-38", 38, false}, {"days-300", 300, false}, {"days-7", 7, false},
      {"days-1", 1, false},   {"christmas", 0, false},  {"stale", 124, true},
  };
  for (const Case& item : cases) {
    drawCountdown(canvas, threeColour, item.days, item.stale);
    save(item.name);
  }
  drawCountdown(canvas, blackWhite, 38, false);
  save("days-38-bw");

  drawSetup(canvas, threeColour, "Christmas-Setup", "abcd2345", "192.168.4.1", 10);
  save("setup");
  // The longest network name Wi-Fi allows.
  drawNoWifi(canvas, threeColour, "A-Network-Name-Of-32-Characters!");
  save("no-wifi");
  drawNoTime(canvas, threeColour);
  save("no-time");

  return ok ? 0 : 1;
}
