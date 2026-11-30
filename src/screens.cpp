#include "screens.h"

#include <Fonts/FreeMonoBold12pt7b.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <stdio.h>

#include <algorithm>

#include "fonts/CountdownDigits.h"
#include "fonts/CountdownDigitsSmall.h"
#include "fonts/CountdownText.h"
#include "fonts/CountdownTitle.h"
#include "scenery.h"

namespace {

// A font at an integer magnification. A null font is the built-in 6x8 one.
struct Face {
  const GFXfont* font;
  uint8_t scale;
};

// Ink box of a text drawn with the cursor at (0, 0).
struct Extent {
  int16_t x;
  int16_t y;
  uint16_t w;
  uint16_t h;
};

// Vertical band of the canvas that content is centred in.
struct Band {
  int16_t top;
  int16_t bottom;
  int16_t height() const { return bottom - top; }
};

// A line of text placed on the canvas, centred horizontally.
struct Placed {
  const char* text;
  Face face;
  int16_t top;  // of its ink
  uint16_t color;
};

// The lines of the countdown screen. They are placed before anything is
// drawn, so that a scene can be painted around them.
struct Lines {
  static constexpr size_t kMost = 3;
  Placed line[kMost];
  size_t count = 0;
  void add(const Placed& placed) { line[count++] = placed; }
};

struct NoticeLine {
  const char* text;
  bool strong;  // large monospace, for things the reader has to type
};

struct NoticeFaces {
  Face title;
  Face body;
  Face strong;
};

constexpr int16_t kClassicFontHeight = 8;

// Largest first: each list is searched for the first face that fits.
const Face kNumberFaces[] = {
    {&CountdownDigits, 4},      {&CountdownDigits, 3}, {&CountdownDigits, 2},
    {&CountdownDigitsSmall, 2}, {&CountdownDigits, 1}, {&CountdownDigitsSmall, 1},
    {&FreeSansBold18pt7b, 2},   {&FreeSansBold18pt7b, 1},
};

const Face kCaptionFaces[] = {
    {&CountdownTitle, 1},     {&CountdownText, 1}, {&FreeSansBold18pt7b, 1},
    {&FreeSansBold12pt7b, 1}, {&FreeSans9pt7b, 1}, {nullptr, 1},
};

const Face kGreetingFaces[] = {
    {&CountdownTitle, 2},     {&CountdownTitle, 1},     {&CountdownText, 1},
    {&FreeSansBold18pt7b, 1}, {&FreeSansBold12pt7b, 1}, {nullptr, 1},
};

const Face kFootnoteFaces[] = {{&FreeSans12pt7b, 1}, {&FreeSans9pt7b, 1}, {nullptr, 1}};

const NoticeFaces kNoticeFaces[] = {
    {{&FreeSansBold18pt7b, 1}, {&FreeSans12pt7b, 1}, {&FreeMonoBold18pt7b, 1}},
    {{&FreeSansBold12pt7b, 1}, {&FreeSans9pt7b, 1}, {&FreeMonoBold12pt7b, 1}},
    {{nullptr, 2}, {nullptr, 1}, {nullptr, 2}},
};

Extent measure(Adafruit_GFX& gfx, const char* text, const Face& face) {
  Extent extent{};
  gfx.setFont(face.font);
  gfx.setTextSize(face.scale);
  gfx.getTextBounds(text, 0, 0, &extent.x, &extent.y, &extent.w, &extent.h);
  return extent;
}

int16_t lineHeight(const Face& face) {
  return (face.font ? face.font->yAdvance : kClassicFontHeight) * face.scale;
}

// First face whose rendering of `text` fits the box; the last is the fallback.
template <size_t N>
Face fit(Adafruit_GFX& gfx, const char* text, const Face (&faces)[N], int16_t maxWidth,
         int16_t maxHeight) {
  for (const Face& face : faces) {
    const Extent extent = measure(gfx, text, face);
    if (extent.w <= maxWidth && extent.h <= maxHeight) {
      return face;
    }
  }
  return faces[N - 1];
}

// Draws `text` centred horizontally with the top of its ink at `top`.
void drawCentred(Adafruit_GFX& gfx, const char* text, const Face& face, int16_t top,
                 uint16_t color) {
  const Extent extent = measure(gfx, text, face);
  gfx.setTextColor(color);
  gfx.setCursor((gfx.width() - extent.w) / 2 - extent.x, top - extent.y);
  gfx.print(text);
}

// Layout unit: 20 px on an 800x480 panel, 12 px on a 400x300 one.
int16_t layoutUnit(Adafruit_GFX& gfx) {
  return std::max<int16_t>(std::min(gfx.width(), gfx.height()) / 24, 4);
}

void begin(Adafruit_GFX& gfx, const Palette& colors) {
  gfx.setTextWrap(false);
  gfx.fillScreen(colors.paper);
}

// The box a placed line inks.
Box inkBox(Adafruit_GFX& gfx, const Placed& placed) {
  const Extent extent = measure(gfx, placed.text, placed.face);
  const int left = (gfx.width() - extent.w) / 2;
  return Box{left, placed.top, left + extent.w, placed.top + extent.h};
}

// The frame is a heavy accent border with a hairline inside it.
int16_t frameWeight(int16_t unit) {
  return std::max<int16_t>(unit / 4, 2);
}

// How far the hairline of the frame sits from the canvas edge.
int16_t frameInset(int16_t unit) {
  return unit + 2 * frameWeight(unit);
}

// Draws the frame, first clearing the margin it stands in: a scene is allowed
// to run over the edge of the picture.
void drawFrame(Adafruit_GFX& gfx, const Palette& colors) {
  const int16_t unit = layoutUnit(gfx);
  const int16_t inset = frameInset(unit);
  gfx.fillRect(0, 0, gfx.width(), inset, colors.paper);
  gfx.fillRect(0, gfx.height() - inset, gfx.width(), inset, colors.paper);
  gfx.fillRect(0, inset, inset, gfx.height() - 2 * inset, colors.paper);
  gfx.fillRect(gfx.width() - inset, inset, inset, gfx.height() - 2 * inset, colors.paper);
  for (int16_t i = 0; i < frameWeight(unit); ++i) {
    const int16_t edge = unit + i;
    gfx.drawRect(edge, edge, gfx.width() - 2 * edge, gfx.height() - 2 * edge, colors.accent);
  }
  gfx.drawRect(inset, inset, gfx.width() - 2 * inset, gfx.height() - 2 * inset, colors.ink);
}

// Two lines of the same face, centred as a block in `band`.
void placeGreeting(Adafruit_GFX& gfx, const Palette& colors, int16_t textWidth, const Band& band,
                   Lines& lines) {
  const char* first = "Merry";
  const char* second = "Christmas!";
  const int16_t gap = layoutUnit(gfx);
  const Face face = fit(gfx, second, kGreetingFaces, textWidth, (band.height() - gap) / 2);
  const int16_t firstHeight = measure(gfx, first, face).h;
  const int16_t secondHeight = measure(gfx, second, face).h;
  const int16_t top = band.top + (band.height() - (firstHeight + gap + secondHeight)) / 2;
  lines.add({first, face, top, colors.accent});
  lines.add({second, face, static_cast<int16_t>(top + firstHeight + gap), colors.accent});
}

// The big number over its caption, centred as a block in `band`. The caption
// may be `captionLimit` high; the number gets whatever height is left.
void placeDaysLeft(Adafruit_GFX& gfx, const Palette& colors, const char* number,
                   const char* caption, int16_t textWidth, const Band& band, int16_t captionLimit,
                   Lines& lines) {
  const int16_t unit = layoutUnit(gfx);
  const Face captionFace = fit(gfx, caption, kCaptionFaces, textWidth, captionLimit);
  const int16_t captionHeight = measure(gfx, caption, captionFace).h;
  const Face numberFace =
      fit(gfx, number, kNumberFaces, textWidth, band.height() - captionHeight - unit);
  const int16_t numberHeight = measure(gfx, number, numberFace).h;
  const int16_t spare = band.height() - numberHeight - captionHeight;
  const int16_t gap = std::max<int16_t>(std::min<int16_t>(2 * unit, spare), 0);

  const int16_t top = band.top + (spare - gap) / 2;
  lines.add({number, numberFace, top, colors.accent});
  lines.add({caption, captionFace, static_cast<int16_t>(top + numberHeight + gap), colors.ink});
}

// A strong line that is too wide (a long network name) drops to the body face
// rather than forcing the whole notice into a smaller font set.
const Face& faceFor(Adafruit_GFX& gfx, const NoticeFaces& faces, const NoticeLine& line,
                    int16_t maxWidth) {
  const bool strongFits = line.strong && measure(gfx, line.text, faces.strong).w <= maxWidth;
  return strongFits ? faces.strong : faces.body;
}

int16_t noticeHeight(Adafruit_GFX& gfx, const NoticeFaces& faces, const NoticeLine* lines,
                     size_t lineCount, int16_t maxWidth) {
  int16_t height = 2 * lineHeight(faces.title);  // title row plus the rule below it
  for (size_t i = 0; i < lineCount; ++i) {
    height += lineHeight(faceFor(gfx, faces, lines[i], maxWidth));
  }
  return height;
}

bool noticeFits(Adafruit_GFX& gfx, const NoticeFaces& faces, const char* title,
                const NoticeLine* lines, size_t lineCount, int16_t maxWidth, int16_t maxHeight) {
  if (measure(gfx, title, faces.title).w > maxWidth) {
    return false;
  }
  for (size_t i = 0; i < lineCount; ++i) {
    const Face& face = faceFor(gfx, faces, lines[i], maxWidth);
    if (measure(gfx, lines[i].text, face).w > maxWidth) {
      return false;
    }
  }
  return noticeHeight(gfx, faces, lines, lineCount, maxWidth) <= maxHeight;
}

// Draws one line of running text centred in a row that starts at `top`.
void drawRow(Adafruit_GFX& gfx, const char* text, const Face& face, int16_t top, uint16_t color) {
  const Extent extent = measure(gfx, text, face);
  // Custom fonts are positioned by their baseline, the built-in one by its top.
  const int16_t cursorY = face.font ? top + lineHeight(face) * 3 / 4 : top;
  gfx.setTextColor(color);
  gfx.setCursor((gfx.width() - extent.w) / 2 - extent.x, cursorY);
  gfx.print(text);
}

// A titled block of centred text lines, in the largest font set that fits.
template <size_t N>
void drawNotice(Adafruit_GFX& gfx, const Palette& colors, const char* title,
                const NoticeLine (&lines)[N]) {
  const int16_t unit = layoutUnit(gfx);
  const int16_t maxWidth = gfx.width() - 2 * unit;
  const int16_t maxHeight = gfx.height() - 2 * unit;
  begin(gfx, colors);

  const size_t lastSet = sizeof(kNoticeFaces) / sizeof(kNoticeFaces[0]) - 1;
  size_t set = 0;
  while (set < lastSet && !noticeFits(gfx, kNoticeFaces[set], title, lines, N, maxWidth, maxHeight)) {
    ++set;
  }
  const NoticeFaces& faces = kNoticeFaces[set];
  const int16_t titleHeight = lineHeight(faces.title);
  const int16_t height = noticeHeight(gfx, faces, lines, N, maxWidth);
  int16_t y = std::max<int16_t>((gfx.height() - height) / 2, 0);

  drawRow(gfx, title, faces.title, y, colors.accent);
  y += titleHeight;
  const int16_t ruleWidth = gfx.width() / 4;
  gfx.fillRect((gfx.width() - ruleWidth) / 2, y + titleHeight / 3, ruleWidth,
               std::max<int16_t>(unit / 6, 2), colors.accent);
  y += titleHeight;

  for (const NoticeLine& line : lines) {
    const Face& face = faceFor(gfx, faces, line, maxWidth);
    drawRow(gfx, line.text, face, y, colors.ink);
    y += lineHeight(face);
  }
}

}  // namespace

void drawCountdown(Adafruit_GFX& gfx, const Palette& colors, int days, bool stale,
                   const Backdrop& backdrop) {
  const int16_t unit = layoutUnit(gfx);
  const int16_t textWidth = gfx.width() - 8 * unit;
  const int16_t inset = frameInset(unit);
  const int16_t padding = inset + unit;
  Band band{padding, static_cast<int16_t>(gfx.height() - padding)};
  // Sized from the whole panel, so that a scene does not shrink the small print.
  const int16_t captionLimit = band.height() / 5;
  const int16_t noteLimit = band.height() / 6;

  // The picture is what the hairline of the frame encloses.
  const Box picture{inset + 1, inset + 1, gfx.width() - inset - 1, gfx.height() - inset - 1};
  const bool scenic = backdrop.scene != Scene::None;
  if (scenic) {
    // The ground of the scene takes the bottom of the picture.
    band.bottom = picture.bottom - kSceneGroundUnits * unit - unit / 2;
  }

  // The text is placed first and drawn last: the scene is painted around it.
  Lines lines;
  if (stale) {
    // The note takes the bottom of the band; everything else moves up.
    const char* note = "Clock not synced: check Wi-Fi (BOOT button opens setup)";
    const Face face = fit(gfx, note, kFootnoteFaces, textWidth, noteLimit);
    const int16_t noteHeight = measure(gfx, note, face).h;
    lines.add({note, face, static_cast<int16_t>(band.bottom - noteHeight), colors.ink});
    band.bottom -= noteHeight + unit;
  }
  char number[12];
  if (days == 0) {
    placeGreeting(gfx, colors, textWidth, band, lines);
  } else {
    snprintf(number, sizeof(number), "%d", days);
    const char* caption = days == 1 ? "day until Christmas" : "days until Christmas";
    placeDaysLeft(gfx, colors, number, caption, textWidth, band, captionLimit, lines);
  }

  begin(gfx, colors);
  if (scenic) {
    Box text[Lines::kMost];
    for (size_t i = 0; i < lines.count; ++i) {
      text[i] = inkBox(gfx, lines.line[i]);
    }
    drawScene(gfx, colors, Stage{picture, text, lines.count, unit}, backdrop, days);
  }
  drawFrame(gfx, colors);
  for (size_t i = 0; i < lines.count; ++i) {
    const Placed& placed = lines.line[i];
    drawCentred(gfx, placed.text, placed.face, placed.top, placed.color);
  }
}

void drawSetup(Adafruit_GFX& gfx, const Palette& colors, const char* hotspot, const char* password,
               const char* address, unsigned idleMinutes) {
  char browse[64];
  char closes[64];
  snprintf(browse, sizeof(browse), "(or browse to http://%s).", address);
  snprintf(closes, sizeof(closes), "The hotspot closes after %u idle minutes.", idleMinutes);
  const NoticeLine lines[] = {
      {"Join this Wi-Fi with your phone:", false},
      {hotspot, true},
      {"using the password", false},
      {password, true},
      {"then fill in the page that opens", false},
      {browse, false},
      {"", false},
      {closes, false},
      {"Press the BOOT button to reopen it.", false},
  };
  drawNotice(gfx, colors, "Christmas countdown setup", lines);
}

void drawNoWifi(Adafruit_GFX& gfx, const Palette& colors, const char* ssid) {
  const NoticeLine lines[] = {
      {"Could not join the network", false},
      {ssid, true},
      {"", false},
      {"Retrying automatically.", false},
      {"Press the BOOT button to change", false},
      {"the Wi-Fi settings.", false},
  };
  drawNotice(gfx, colors, "No Wi-Fi", lines);
}

void drawNoTime(Adafruit_GFX& gfx, const Palette& colors) {
  const NoticeLine lines[] = {
      {"Wi-Fi works, but the internet time", false},
      {"servers did not answer.", false},
      {"", false},
      {"Retrying automatically.", false},
  };
  drawNotice(gfx, colors, "No internet time", lines);
}
