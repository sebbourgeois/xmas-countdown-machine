#include "scenery.h"

#include <math.h>
#include <stdlib.h>

#include <algorithm>
#include <initializer_list>

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kTau = 2.0f * kPi;

struct Point {
  int x;
  int y;
};

// Everything a scene needs to draw itself.
struct Painter {
  Adafruit_GFX& gfx;
  const Palette& colors;
  const Stage& stage;
  int unit;
  int line;      // weight of outlines
  int tick;      // goes up by one every day: whatever moves in a scene moves with it
  int progress;  // how far through its season the scene is, 0-99
  int level;     // mean height of the ground line
  float swell;   // how much the ground rolls, in units

  int left() const { return stage.picture.left; }
  int top() const { return stage.picture.top; }
  int right() const { return stage.picture.right; }
  int bottom() const { return stage.picture.bottom; }
  int width() const { return right() - left(); }
  int height() const { return bottom() - top(); }
  int units(float count) const { return static_cast<int>(lroundf(count * unit)); }
  int fine() const { return std::max(line - 1, 1); }  // weight of details
  // False on black/white panels, where the accent is the same black as the ink.
  bool twoInks() const { return colors.accent != colors.ink; }
};

int rounded(float value) {
  return static_cast<int>(lroundf(value));
}

// ---- Repeatable randomness ---------------------------------------------------
// A page-buffered panel calls the draw function several times for one picture,
// and tomorrow's frame must continue today's. So nothing is drawn from a
// stateful generator: every varying property is a hash of what it belongs to.

enum class Trait : uint32_t {
  // One per property that varies; the order only matters in that changing it
  // reshuffles every scene.
  FlakeShown, FlakeSize, FlakeRow, FlakeColumn, FlakeSpeed,
  DriftColumn, DriftDepth,
  LeafColumn, LeafRow, LeafSpeed, LeafTurn, LeafSize,
  TwigSpread, TwigLean, BudAngle, BudReach, BudOrder, FallenAt, FallenDepth,
  RainColumn, RainRow,
  GrassColumn, GrassHeight, TuftColumn, TuftDepth,
  TulipColumn, TulipHeight, TulipOrder, TulipLean,
  SandColumn, SandDepth, GullColumn, GullRow,
};

uint32_t scramble(uint32_t value) {
  value ^= value >> 16;
  value *= 0x7FEB352DU;
  value ^= value >> 15;
  value *= 0x846CA68BU;
  value ^= value >> 16;
  return value;
}

// A value from 0 up to (not including) 1 for item `index`.
float chance(Trait trait, int index) {
  const uint32_t hash =
      scramble(scramble(static_cast<uint32_t>(trait) + 1) ^ static_cast<uint32_t>(index));
  return static_cast<float>(hash >> 8) / 16777216.0f;
}

// ---- Geometry helpers -------------------------------------------------------

bool overlaps(const Box& a, const Box& b) {
  return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

bool isEmpty(const Box& box) {
  return box.right <= box.left || box.bottom <= box.top;
}

// True if `box`, with `margin` around it, touches none of the text.
bool clearOfText(const Painter& p, const Box& box, int margin) {
  const Box grown{box.left - margin, box.top - margin, box.right + margin, box.bottom + margin};
  for (size_t i = 0; i < p.stage.textCount; ++i) {
    if (overlaps(grown, p.stage.text[i])) {
      return false;
    }
  }
  return true;
}

// The largest size from `wanted` down to `least` for which `fits` holds;
// `least` if none does. Things that stand taller than the ground strip use it
// to stay out of the text on any panel size.
template <typename Fits>
int largestThatFits(const Painter& p, int wanted, int least, Fits fits) {
  const int step = std::max(p.unit / 4, 1);
  for (int size = wanted; size > least; size -= step) {
    if (fits(size)) {
      return size;
    }
  }
  return least;
}

// The biggest box, `shape` times as high as wide, that fits in a top corner of
// the picture without touching the text. Empty if not even `least` wide fits.
Box cornerBox(const Painter& p, bool rightCorner, int wanted, int least, float shape) {
  const int margin = p.unit * 2 / 5;
  for (int width = wanted; width >= least; width -= std::max(p.unit / 4, 1)) {
    const int x = rightCorner ? p.right() - margin - width : p.left() + margin;
    const Box box{x, p.top() + margin, x + width, p.top() + margin + rounded(width * shape)};
    if (clearOfText(p, box, margin)) {
      return box;
    }
  }
  return Box{0, 0, 0, 0};
}

// ---- Brushes ----------------------------------------------------------------

void dab(Adafruit_GFX& gfx, int x, int y, int weight, uint16_t color) {
  if (weight <= 1) {
    gfx.drawPixel(x, y, color);
  } else if (weight == 2) {
    gfx.fillRect(x, y, 2, 2, color);
  } else {
    gfx.fillCircle(x, y, (weight - 1) / 2, color);
  }
}

// A curve from `from` to `to`, bent towards `via`. `weightAt` gives the weight
// of the brush along the way, from 0 at the start to 1 at the end.
template <typename WeightAt>
void curve(const Painter& p, Point from, Point via, Point to, WeightAt weightAt, uint16_t color) {
  const int steps = std::max(
      abs(via.x - from.x) + abs(via.y - from.y) + abs(to.x - via.x) + abs(to.y - via.y), 1);
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const float a = (1 - t) * (1 - t);
    const float b = 2 * (1 - t) * t;
    const float c = t * t;
    dab(p.gfx, rounded(a * from.x + b * via.x + c * to.x),
        rounded(a * from.y + b * via.y + c * to.y), weightAt(t), color);
  }
}

// A curve of one weight all along.
void arc(const Painter& p, Point from, Point via, Point to, int weight, uint16_t color) {
  curve(p, from, via, to, [=](float) { return weight; }, color);
}

// A straight line whose weight goes evenly from `startWeight` to `endWeight`.
void stroke(const Painter& p, Point from, Point to, int startWeight, int endWeight,
            uint16_t color) {
  const Point middle{(from.x + to.x) / 2, (from.y + to.y) / 2};
  curve(
      p, from, middle, to,
      [=](float t) { return rounded(startWeight + (endWeight - startWeight) * t); }, color);
}

// A leaf shape along a curve: pointed at both ends, fullest near the start.
void blade(const Painter& p, Point from, Point via, Point to, int weight, uint16_t color) {
  curve(
      p, from, via, to,
      [=](float t) { return std::max(rounded(weight * sinf(kPi * sqrtf(t))), 1); }, color);
}

// The upper half of an ellipse standing on the row `base`.
void fillDome(Adafruit_GFX& gfx, int x, int base, int radiusX, int radiusY, uint16_t color) {
  for (int rise = 0; rise <= radiusY; ++rise) {
    const float across = radiusY > 0 ? static_cast<float>(rise) / radiusY : 1.0f;
    const int half = rounded(radiusX * sqrtf(1.0f - across * across));
    gfx.drawFastHLine(x - half, base - rise, 2 * half + 1, color);
  }
}

// A five-pointed star; `turn` 0 points it straight up.
void fillStar(Adafruit_GFX& gfx, int x, int y, int radius, float turn, uint16_t color) {
  Point corners[10];
  for (int i = 0; i < 10; ++i) {
    const float reach = i % 2 ? radius * 0.42f : static_cast<float>(radius);
    const float angle = turn - kPi / 2 + i * kPi / 5;
    corners[i] = Point{x + rounded(cosf(angle) * reach), y + rounded(sinf(angle) * reach)};
  }
  for (int i = 0; i < 10; ++i) {
    const Point& next = corners[(i + 1) % 10];
    gfx.fillTriangle(x, y, corners[i].x, corners[i].y, next.x, next.y, color);
  }
}

// A small diamond: a leaf, on a branch, in the air or on the ground.
void drawLeaf(const Painter& p, Point at, int length, float angle, uint16_t color) {
  const float halfLength = length / 2.0f;
  const float halfWidth = std::max(length / 4.0f, 1.5f);
  const Point tip{at.x + rounded(cosf(angle) * halfLength),
                  at.y + rounded(sinf(angle) * halfLength)};
  const Point tail{2 * at.x - tip.x, 2 * at.y - tip.y};
  const Point side{at.x + rounded(-sinf(angle) * halfWidth),
                   at.y + rounded(cosf(angle) * halfWidth)};
  const Point other{2 * at.x - side.x, 2 * at.y - side.y};
  p.gfx.fillTriangle(tip.x, tip.y, side.x, side.y, other.x, other.y, color);
  p.gfx.fillTriangle(tail.x, tail.y, side.x, side.y, other.x, other.y, color);
}

// ---- Ground -----------------------------------------------------------------

// Row of the ground line at column `x`: higher towards both edges, with a
// ripple, so that what stands in the corners frames the middle.
int groundAt(const Painter& p, int x) {
  const float along = static_cast<float>(x - p.left()) / p.width();
  const float roll =
      0.65f * cosf(kTau * (along - 0.04f)) + 0.35f * sinf(kTau * (2.6f * along + 0.2f));
  return p.level - rounded(p.swell * p.unit * roll);
}

// Paints the ground over whatever is behind it, with its outline on top.
void drawGround(const Painter& p) {
  for (int x = p.left(); x < p.right(); ++x) {
    const int y = groundAt(p, x);
    p.gfx.drawFastVLine(x, y, p.bottom() - y, p.colors.paper);
    p.gfx.drawFastVLine(x, y, p.line, p.colors.ink);
  }
}

// Short arcs on the snow, to give the white some depth.
void drawDrifts(const Painter& p) {
  const int count = p.width() / (4 * p.unit);
  for (int i = 0; i < count; ++i) {
    const int x =
        p.left() + rounded((i + 0.8f * chance(Trait::DriftColumn, i)) * p.width() / count);
    const int from = groundAt(p, x) + p.units(0.7f);
    const int y =
        from + rounded(chance(Trait::DriftDepth, i) * (p.bottom() - p.units(0.4f) - from));
    arc(p, Point{x, y}, Point{x + p.units(0.6f), y - p.units(0.3f)},
        Point{x + p.units(1.3f), y + p.units(0.05f)}, p.fine(), p.colors.ink);
  }
}

// Tufts on the ground line and a few marks below it.
void drawGrass(const Painter& p, float density) {
  const int count = rounded(density * p.width() / (1.2f * p.unit));
  for (int i = 0; i < count; ++i) {
    const int x = p.left() + rounded((i + chance(Trait::GrassColumn, i)) * p.width() / count);
    const int y = groundAt(p, x);
    const int reach = p.units(0.3f + 0.3f * chance(Trait::GrassHeight, i));
    stroke(p, Point{x, y}, Point{x - reach / 2, y - reach * 3 / 4}, p.fine(), 1, p.colors.ink);
    stroke(p, Point{x, y}, Point{x, y - reach}, p.fine(), 1, p.colors.ink);
    stroke(p, Point{x, y}, Point{x + reach / 2, y - reach * 2 / 3}, p.fine(), 1, p.colors.ink);
  }
  for (int i = 0; i < count / 2; ++i) {
    const int x = p.left() + rounded(chance(Trait::TuftColumn, i) * p.width());
    const int from = groundAt(p, x) + p.units(0.5f);
    const int y = from + rounded(chance(Trait::TuftDepth, i) * (p.bottom() - p.units(0.3f) - from));
    const int reach = p.units(0.22f);
    stroke(p, Point{x, y}, Point{x - reach / 2, y - reach}, p.fine(), 1, p.colors.ink);
    stroke(p, Point{x, y}, Point{x + reach / 2, y - reach}, p.fine(), 1, p.colors.ink);
  }
}

// ---- Sky --------------------------------------------------------------------

void drawFlake(const Painter& p, int x, int y, int radius) {
  if (radius == 0) {
    p.gfx.fillCircle(x, y, std::max(p.unit / 10, 1), p.colors.ink);
    return;
  }
  const int weight = radius >= 8 ? 2 : 1;
  const bool barbed = radius >= p.units(0.45f);
  for (int arm = 0; arm < 6; ++arm) {
    const float angle = kPi / 2 + arm * kPi / 3;
    const float along = cosf(angle);
    const float up = sinf(angle);
    stroke(p, Point{x, y}, Point{x + rounded(along * radius), y + rounded(up * radius)}, weight,
           weight, p.colors.ink);
    if (barbed) {
      const Point knot{x + rounded(along * radius * 0.55f), y + rounded(up * radius * 0.55f)};
      for (const float side : {-1.0f, 1.0f}) {
        const float barb = angle + side * kPi / 3;
        p.gfx.drawLine(knot.x, knot.y, knot.x + rounded(cosf(barb) * radius * 0.38f),
                       knot.y + rounded(sinf(barb) * radius * 0.38f), p.colors.ink);
      }
    }
  }
}

// Snowflakes over the whole picture; the ground is painted over them later.
// Each flake keeps its column and falls a little every day. `density` 0-1 is
// the share of the flakes that is shown.
void drawSnowfall(const Painter& p, float density) {
  const float cell = 2.4f * p.unit;
  const int count = rounded(p.width() * p.height() / (cell * cell));
  for (int i = 0; i < count; ++i) {
    if (chance(Trait::FlakeShown, i) >= density) {
      continue;
    }
    const float size = chance(Trait::FlakeSize, i);
    const int radius = size < 0.5f ? 0 : size < 0.85f ? p.units(0.3f) : p.units(0.5f);
    const float fall = (0.45f + 0.9f * chance(Trait::FlakeSpeed, i)) * p.unit;
    const int drop = rounded(chance(Trait::FlakeRow, i) * p.height() + p.tick * fall);
    const int y = p.top() + drop % p.height();
    const float sway = sinf(p.tick * 0.8f + i) * 0.4f * p.unit;
    const int x =
        p.left() + rounded((i + chance(Trait::FlakeColumn, i)) * p.width() / count + sway);
    const int reach = std::max(radius, p.unit / 10) + 1;
    const Box box{x - reach, y - reach, x + reach + 1, y + reach + 1};
    if (box.left <= p.left() || box.right >= p.right() || !clearOfText(p, box, p.unit / 3)) {
      continue;
    }
    drawFlake(p, x, y, radius);
  }
}

// Leaves blowing across the sky, a step further every day.
void drawLeafFall(const Painter& p) {
  const float cell = 4.0f * p.unit;
  const int count = rounded(p.width() * p.height() / (cell * cell));
  for (int i = 0; i < count; ++i) {
    const float speed = 0.7f + 0.6f * chance(Trait::LeafSpeed, i);
    const int across = rounded(chance(Trait::LeafColumn, i) * p.width() + p.tick * 1.4f * p.unit);
    const int down = rounded(chance(Trait::LeafRow, i) * p.height() + p.tick * speed * p.unit);
    const Point at{p.left() + across % p.width(), p.top() + down % p.height()};
    const int length = p.units(0.5f + 0.25f * chance(Trait::LeafSize, i));
    const Box box{at.x - length, at.y - length, at.x + length, at.y + length};
    if (box.left <= p.left() || box.right >= p.right() || !clearOfText(p, box, p.unit / 3)) {
      continue;
    }
    drawLeaf(p, at, length, chance(Trait::LeafTurn, i) * kPi + p.tick * 0.9f, p.colors.accent);
  }
}

// A cloud filling `box`: bumps over a flat base.
void drawCloud(const Painter& p, const Box& box) {
  const int width = box.right - box.left;
  const int centre = (box.left + box.right) / 2;
  const int base = box.bottom - p.line;
  struct Bump {
    float x;
    float up;
    float radius;
  };
  // The two ends sit on the base line, so cutting below it leaves them round.
  static const Bump bumps[] = {
      {-0.30f, 0.0f, 0.16f}, {-0.08f, 0.14f, 0.24f}, {0.15f, 0.09f, 0.19f}, {0.32f, 0.0f, 0.14f}};
  for (const int grow : {p.line, 0}) {
    for (const Bump& bump : bumps) {
      p.gfx.fillCircle(centre + rounded(bump.x * width), base - rounded(bump.up * width),
                       rounded(bump.radius * width) + grow, grow ? p.colors.ink : p.colors.paper);
    }
  }
  const int from = centre - rounded(0.46f * width) - p.line;
  const int span = rounded(0.92f * width) + 2 * p.line + 1;
  p.gfx.fillRect(from, base + p.line, span, width / 3, p.colors.paper);
  p.gfx.fillRect(from, base, span, p.line, p.colors.ink);
}

// Rain below a cloud, down to where the ground will be painted over it.
void drawRain(const Painter& p, const Box& cloud) {
  const int from = cloud.bottom + p.unit / 4;
  const int fall = p.bottom() - from;
  const int width = (cloud.right - cloud.left) * 4 / 5;
  const int count = width * fall / (p.unit * p.unit);
  for (int i = 0; i < count; ++i) {
    const int x = cloud.left + width / 8 + rounded(chance(Trait::RainColumn, i) * width);
    const int drop = rounded(chance(Trait::RainRow, i) * fall + p.tick * 1.7f * p.unit);
    const Point at{x, from + drop % fall};
    const Point end{at.x - p.units(0.16f), at.y + p.units(0.5f)};
    if (clearOfText(p, Box{end.x, at.y, at.x + 1, end.y + 1}, p.unit / 3)) {
      stroke(p, at, end, p.fine(), p.fine(), p.colors.ink);
    }
  }
}

// A sun filling `box`. Its rays turn half a step every day.
void drawSun(const Painter& p, const Box& box) {
  const int x = (box.left + box.right) / 2;
  const int y = (box.top + box.bottom) / 2;
  const int reach = (box.right - box.left) / 2;
  const int disc = rounded(reach * 0.55f);
  constexpr int kRays = 12;
  const float turn = (p.tick % 2) * kPi / kRays;
  for (int i = 0; i < kRays; ++i) {
    const float angle = turn + i * kTau / kRays;
    const float length = i % 2 ? reach * 0.84f : static_cast<float>(reach);
    const float foot = disc * 1.22f;
    p.gfx.fillTriangle(x + rounded(cosf(angle) * length), y + rounded(sinf(angle) * length),
                       x + rounded(cosf(angle - 0.12f) * foot),
                       y + rounded(sinf(angle - 0.12f) * foot),
                       x + rounded(cosf(angle + 0.12f) * foot),
                       y + rounded(sinf(angle + 0.12f) * foot), p.colors.accent);
  }
  p.gfx.fillCircle(x, y, disc, p.colors.accent);
  if (!p.twoInks()) {
    // A solid black disc reads as a hole, not a sun: leave it open.
    p.gfx.fillCircle(x, y, disc - p.line, p.colors.paper);
  }
}

void drawGull(const Painter& p, Point at, int span) {
  arc(p, Point{at.x - span, at.y - span / 5}, Point{at.x - span / 2, at.y - span * 3 / 5}, at,
      p.fine(), p.colors.ink);
  arc(p, at, Point{at.x + span / 2, at.y - span * 3 / 5}, Point{at.x + span, at.y - span / 5},
      p.fine(), p.colors.ink);
}

// ---- Things that stand on the ground ----------------------------------------

struct Fir {
  int x;
  int foot;
  int height;
};

// A fir is a triangle, so it is tested slice by slice: its top may rise next
// to text that its base would not clear.
bool firIsClear(const Painter& p, const Fir& fir) {
  constexpr int kSlices = 6;
  for (int i = 0; i < kSlices; ++i) {
    const int sliceTop = fir.foot - fir.height + fir.height * i / kSlices;
    const int half = fir.height * (i + 1) / (3 * kSlices);
    const Box slice{fir.x - half, sliceTop, fir.x + half + 1, sliceTop + fir.height / kSlices + 1};
    if (!clearOfText(p, slice, p.unit / 4)) {
      return false;
    }
  }
  return true;
}

// A fir tree. `ornaments` of its 24 places carry a bauble.
void drawFir(const Painter& p, const Fir& fir, int ornaments, bool star) {
  struct Tier {
    float from;  // top and bottom, as a share of the foliage
    float to;
    float half;  // half width, as a share of the tree height
    int rows;    // rows of baubles
    int first;   // baubles in the top row; every row below has one more
  };
  // The bauble rows add up to 24 places: 1 + 2, then 2 + 3 + 4, then 3 + 4 + 5.
  static const Tier tiers[] = {
      {0.0f, 0.42f, 0.17f, 2, 1}, {0.22f, 0.72f, 0.25f, 3, 2}, {0.48f, 1.0f, 0.33f, 3, 3}};
  const int trunk = fir.height / 8;
  const int foliage = fir.height - trunk;
  const int top = fir.foot - fir.height;
  p.gfx.fillRect(fir.x - fir.height / 20, fir.foot - trunk - 1, fir.height / 10 + 1, trunk + 1,
                 p.colors.ink);
  for (const Tier& tier : tiers) {
    const int half = rounded(tier.half * fir.height);
    const int base = top + rounded(tier.to * foliage);
    p.gfx.fillTriangle(fir.x, top + rounded(tier.from * foliage), fir.x - half, base, fir.x + half,
                       base, p.colors.ink);
  }

  const int radius = std::max(fir.height / 40, 2);
  int place = 0;
  for (const Tier& tier : tiers) {
    const int tierTop = top + rounded(tier.from * foliage);
    const int tierHeight = rounded((tier.to - tier.from) * foliage);
    for (int row = 0; row < tier.rows; ++row) {
      const int perRow = tier.first + row;
      // The last row hangs just above the hem of the tier, the others above it.
      const float down = 1.0f - 0.09f - 0.24f * (tier.rows - 1 - row);
      const float room = tier.half * fir.height * down * 0.72f;
      for (int i = 0; i < perRow; ++i, ++place) {
        // Multiplying by 7 visits the 24 places in a scattered order.
        if ((place + 19) * 7 % 24 >= ornaments) {
          continue;
        }
        const int x = fir.x + rounded(room * (2.0f * (i + 0.5f) / perRow - 1.0f));
        const int y = tierTop + rounded(tierHeight * down) + (i % 2 ? radius / 2 : -radius / 2);
        p.gfx.fillCircle(x, y, radius + 1, p.colors.paper);
        if (p.twoInks()) {
          p.gfx.fillCircle(x, y, radius, p.colors.accent);
        }
      }
    }
  }

  if (star) {
    const int size = std::max(fir.height / 10, 4);
    fillStar(p.gfx, fir.x, top, size + p.line, 0, p.colors.paper);
    fillStar(p.gfx, fir.x, top, size, 0, p.colors.accent);
  }
}

// Plants a fir at column `x`, as tall as `wanted` if the text leaves the room.
Fir plantFir(const Painter& p, int x, int wanted, int ornaments = 0, bool star = false) {
  Fir fir{x, groundAt(p, x) + p.line, wanted};
  fir.height = largestThatFits(p, wanted, std::min(wanted, p.units(3.0f)), [&](int height) {
    return firIsClear(p, Fir{fir.x, fir.foot, height});
  });
  drawFir(p, fir, ornaments, star);
  return fir;
}

void drawGift(const Painter& p, int x, int foot, int width, int height) {
  const int ribbon = std::max(width / 6, 2);
  const int left = x - width / 2;
  p.gfx.fillRect(left - 1, foot - height - 1, width + 2, height + 2, p.colors.paper);
  p.gfx.fillRect(left, foot - height, width, height, p.colors.accent);
  p.gfx.fillRect(x - ribbon / 2, foot - height, ribbon, height, p.colors.paper);
  p.gfx.fillRect(left, foot - height / 2 - ribbon / 2, width, ribbon, p.colors.paper);
  const int bow = std::max(width / 4, 3);
  p.gfx.fillTriangle(x, foot - height, x - bow, foot - height - bow, x - bow, foot - height,
                     p.colors.ink);
  p.gfx.fillTriangle(x, foot - height, x + bow, foot - height - bow, x + bow, foot - height,
                     p.colors.ink);
}

// A cabin with a snow-covered roof and a smoking chimney.
void drawCabin(const Painter& p, int x, int foot, int width) {
  const int wall = width / 2;
  const int roof = width * 2 / 5;
  const int eaves = width / 9;
  const int left = x - width / 2;
  const int wallTop = foot - wall;

  const int chimney = std::max(width / 8, 3);
  const int chimneyLeft = x + width / 5;
  const int chimneyTop = wallTop - roof;
  p.gfx.fillRect(chimneyLeft, chimneyTop, chimney, roof, p.colors.ink);
  // Three puffs, drifting to the other side every other day.
  const int wind = p.tick % 2 ? 1 : -1;
  for (int puff = 0; puff < 3; ++puff) {
    const int radius = p.units(0.2f + 0.09f * puff);
    const Point at{chimneyLeft + chimney / 2 + wind * puff * puff * p.units(0.16f),
                   chimneyTop - p.units(0.45f + 0.62f * puff)};
    if (clearOfText(p, Box{at.x - radius, at.y - radius, at.x + radius, at.y + radius},
                    p.unit / 4)) {
      p.gfx.fillCircle(at.x, at.y, radius, p.colors.ink);
      p.gfx.fillCircle(at.x, at.y, radius - p.fine(), p.colors.paper);
    }
  }

  p.gfx.fillTriangle(x, wallTop - roof, left - eaves, wallTop, left + width + eaves, wallTop,
                     p.colors.ink);
  p.gfx.fillTriangle(x, wallTop - roof + 2 * p.line, left - eaves + 3 * p.line, wallTop - p.line,
                     left + width + eaves - 3 * p.line, wallTop - p.line, p.colors.paper);
  p.gfx.fillRect(left, wallTop, width, wall + p.line, p.colors.ink);

  const int doorWidth = width / 5;
  const int doorHeight = wall * 3 / 5;
  const int doorLeft = x - width / 4 - doorWidth / 2;
  p.gfx.fillRect(doorLeft - 1, foot - doorHeight - 1, doorWidth + 2, doorHeight + 1,
                 p.colors.paper);
  if (p.twoInks()) {
    p.gfx.fillRect(doorLeft, foot - doorHeight, doorWidth, doorHeight, p.colors.accent);
  }
  const int pane = wall * 2 / 5;
  const int paneLeft = x + width / 6;
  const int paneTop = wallTop + wall / 4;
  p.gfx.fillRect(paneLeft, paneTop, pane, pane, p.colors.paper);
  p.gfx.drawFastVLine(paneLeft + pane / 2, paneTop, pane, p.colors.ink);
  p.gfx.drawFastHLine(paneLeft, paneTop + pane / 2, pane, p.colors.ink);
}

void drawSnowman(const Painter& p, int x, int foot, int height) {
  const int body = rounded(height * 0.23f);
  const int chest = rounded(height * 0.17f);
  const int head = rounded(height * 0.115f);
  const int bodyY = foot - rounded(body * 0.85f);
  const int chestY = bodyY - body - rounded(chest * 0.7f);
  const int headY = chestY - chest - rounded(head * 0.75f);

  // Twig arms go in first so that the chest covers their inner ends.
  for (const int side : {-1, 1}) {
    const Point elbow{x + side * (chest + p.units(0.55f)), chestY - p.units(0.5f)};
    stroke(p, Point{x, chestY}, elbow, p.line, p.fine(), p.colors.ink);
    stroke(p, elbow, Point{elbow.x + side * p.units(0.22f), elbow.y - p.units(0.3f)}, p.fine(), 1,
           p.colors.ink);
    stroke(p, elbow, Point{elbow.x + side * p.units(0.32f), elbow.y + p.units(0.04f)}, p.fine(), 1,
           p.colors.ink);
  }
  const Point balls[] = {{x, bodyY}, {x, chestY}, {x, headY}};
  const int radii[] = {body, chest, head};
  for (int i = 0; i < 3; ++i) {
    p.gfx.fillCircle(balls[i].x, balls[i].y, radii[i] + p.line, p.colors.ink);
    p.gfx.fillCircle(balls[i].x, balls[i].y, radii[i], p.colors.paper);
  }

  const int dot = std::max(head / 6, 1);
  p.gfx.fillCircle(x - head * 2 / 5, headY - head / 4, dot, p.colors.ink);
  p.gfx.fillCircle(x + head * 2 / 5, headY - head / 4, dot, p.colors.ink);
  p.gfx.fillTriangle(x, headY, x, headY + head / 3, x + head + head / 3, headY + head / 5,
                     p.colors.accent);
  p.gfx.fillCircle(x, chestY - chest / 3, dot, p.colors.ink);
  p.gfx.fillCircle(x, chestY + chest / 3, dot, p.colors.ink);

  const int scarf = std::max(head * 2 / 5, 3);
  const int neck = headY + head - scarf / 3;
  p.gfx.fillRect(x - head, neck, 2 * head + 1, scarf, p.colors.accent);
  p.gfx.fillRect(x + head / 3, neck, scarf, scarf * 3, p.colors.accent);

  const int brim = headY - head + head / 4;
  p.gfx.fillRect(x - head - head / 5, brim, 2 * head + 2 * (head / 5) + 1, std::max(head / 4, 2),
                 p.colors.ink);
  p.gfx.fillRect(x - head * 2 / 3, brim - head, head * 4 / 3 + 1, head, p.colors.ink);
}

// Where the twigs of a tree end, and the box the whole tree takes.
struct Twigs {
  static constexpr int kMost = 32;
  Point at[kMost];
  int count;
  Box reach;
};

// One branch and, `forks` times over, the two it splits into. Nodes are
// numbered like a heap so that a tree has the same shape whenever it is drawn.
void growBranch(const Painter& p, bool paint, Point from, float heading, float length, float weight,
                int forks, int node, Twigs& twigs) {
  const Point to{from.x + rounded(cosf(heading) * length),
                 from.y + rounded(sinf(heading) * length)};
  if (paint) {
    stroke(p, from, to, std::max(rounded(weight), 1), std::max(rounded(weight * 0.7f), 1),
           p.colors.ink);
  }
  twigs.reach.left = std::min(twigs.reach.left, to.x);
  twigs.reach.right = std::max(twigs.reach.right, to.x + 1);
  twigs.reach.top = std::min(twigs.reach.top, to.y);
  if (forks == 0) {
    if (twigs.count < Twigs::kMost) {
      twigs.at[twigs.count++] = to;
    }
    return;
  }
  const float spread = 0.27f + 0.26f * chance(Trait::TwigSpread, node);
  const float lean = (chance(Trait::TwigLean, node) - 0.5f) * 0.3f;
  growBranch(p, paint, to, heading - spread + lean, length * 0.74f, weight * 0.7f, forks - 1,
             2 * node, twigs);
  growBranch(p, paint, to, heading + spread + lean, length * 0.74f, weight * 0.7f, forks - 1,
             2 * node + 1, twigs);
}

// A leafless tree rooted at (`x`, `foot`). With `paint` false it is only
// measured.
Twigs growTree(const Painter& p, bool paint, int x, int foot, int height) {
  Twigs twigs;
  twigs.count = 0;
  twigs.reach = Box{x, foot, x + 1, foot};
  growBranch(p, paint, Point{x, foot}, -kPi / 2, 0.34f * height, std::max(height / 9.0f, 2.0f), 5,
             1, twigs);
  return twigs;
}

// Plants the scene's tree near the left edge of the picture, as tall as the
// text allows up to `wanted`. `margin` is the room its leaves need. The frame
// may crop the crown on the left, as the edge of a photograph would.
Twigs plantTree(const Painter& p, int wanted, int margin) {
  const int x = p.left() + p.units(1.6f);
  const int foot = groundAt(p, x) + p.line;
  const int height = largestThatFits(p, wanted, p.units(3.2f), [&](int size) {
    Box reach = growTree(p, false, x, foot, size).reach;
    reach.left = std::max(reach.left, p.left());
    return clearOfText(p, reach, margin + p.unit / 4);
  });
  return growTree(p, true, x, foot, height);
}

// Three places around every twig end, for leaves or blossom.
constexpr int kBudsPerTwig = 3;

Point budAt(const Painter& p, const Twigs& twigs, int bud) {
  const Point& twig = twigs.at[bud / kBudsPerTwig];
  const float angle = chance(Trait::BudAngle, bud) * kTau;
  const float reach = chance(Trait::BudReach, bud) * 0.6f * p.unit;
  return Point{twig.x + rounded(cosf(angle) * reach), twig.y + rounded(sinf(angle) * reach)};
}

void drawTulip(const Painter& p, int x, int foot, int height, int lean, bool open) {
  const Point head{x + lean, foot - height};
  arc(p, Point{x, foot}, Point{x, foot - height / 2}, head, p.fine(), p.colors.ink);
  const int leaf = std::max(height / 7, 2);
  blade(p, Point{x, foot}, Point{x - height / 4, foot - height / 3},
        Point{x - height / 3, foot - height * 3 / 5}, leaf, p.colors.ink);
  blade(p, Point{x, foot}, Point{x + height / 5, foot - height / 4},
        Point{x + height / 3, foot - height / 2}, leaf, p.colors.ink);

  const int cup = std::max(height / 6, 3);
  if (!open) {
    fillDome(p.gfx, head.x, head.y, cup / 2, cup, p.colors.accent);
    return;
  }
  p.gfx.fillCircle(head.x, head.y, cup, p.colors.accent);
  p.gfx.fillRect(head.x - cup, head.y - cup, 2 * cup + 1, cup, p.colors.accent);
  for (const int petal : {-1, 0, 1}) {
    const int centre = head.x + petal * cup * 2 / 3;
    p.gfx.fillTriangle(centre - cup / 3 - 1, head.y - cup, centre + cup / 3 + 1, head.y - cup,
                       centre, head.y - 2 * cup - (petal == 0 ? cup / 4 : 0), p.colors.accent);
  }
}

// A toadstool with a cap `size` wide.
void drawMushroom(const Painter& p, int x, int foot, int size) {
  const int radius = size / 2;
  const int rise = radius * 4 / 5;
  const int stem = std::max(size / 4, 3);
  const int capBase = foot - size / 2;
  p.gfx.fillRect(x - stem / 2 - p.line, capBase, stem + 2 * p.line, foot - capBase, p.colors.ink);
  p.gfx.fillRect(x - stem / 2, capBase, stem, foot - capBase + p.line, p.colors.paper);
  fillDome(p.gfx, x, capBase, radius + p.line, rise + p.line, p.colors.ink);
  fillDome(p.gfx, x, capBase - p.line, radius, rise, p.colors.accent);
  struct Spot {
    float x;
    float up;
    float radius;
  };
  static const Spot spots[] = {{-0.5f, 0.3f, 0.16f}, {0.05f, 0.6f, 0.2f}, {0.52f, 0.28f, 0.14f}};
  for (const Spot& spot : spots) {
    p.gfx.fillCircle(x + rounded(spot.x * radius), capBase - p.line - rounded(spot.up * rise),
                     std::max(rounded(spot.radius * radius), 1), p.colors.paper);
  }
}

constexpr float kPalmFrond = 0.38f;  // length of a frond, as a share of the palm's height
constexpr float kPalmLean = 0.12f;   // how far the crown stands to the right of the foot

// The box a palm of this height takes.
Box palmReach(Point foot, int height) {
  const int frond = rounded(kPalmFrond * height);
  const int crownX = foot.x + rounded(kPalmLean * height);
  return Box{crownX - frond, foot.y - height, crownX + frond + 1, foot.y};
}

void drawPalm(const Painter& p, Point foot, int height) {
  const int frond = rounded(kPalmFrond * height);
  const Point crown{foot.x + rounded(kPalmLean * height), foot.y - rounded(0.82f * height)};
  const int girth = std::max(height / 10, 3);
  curve(
      p, foot, Point{foot.x - rounded(0.02f * height), foot.y - rounded(0.5f * height)}, crown,
      [=](float t) { return rounded(girth * (1.0f - 0.45f * t)); }, p.colors.ink);

  struct Frond {
    float x;  // where it ends, in frond lengths from the crown
    float y;
  };
  static const Frond fronds[] = {{-1.0f, 0.5f},  {-1.0f, 0.0f},  {-0.7f, -0.42f}, {-0.2f, -0.6f},
                                 {0.3f, -0.58f}, {0.8f, -0.36f}, {1.0f, 0.05f},   {0.95f, 0.55f}};
  for (const Frond& each : fronds) {
    const Point end{crown.x + rounded(each.x * frond), crown.y + rounded(each.y * frond)};
    const Point arch{crown.x + rounded(each.x * frond * 0.55f),
                     crown.y + rounded((each.y * 0.5f - 0.42f) * frond)};
    blade(p, crown, arch, end, std::max(height / 11, 3), p.colors.ink);
  }
  const int nut = std::max(height / 24, 2);
  for (const int side : {-1, 1}) {
    const Point at{crown.x + side * nut * 3 / 2, crown.y + nut * 2};
    p.gfx.fillCircle(at.x, at.y, nut + 1, p.colors.paper);
    p.gfx.fillCircle(at.x, at.y, nut, p.colors.accent);
  }
}

constexpr float kParasolTilt = -0.24f;  // radians off upright: it leans to the left
constexpr float kParasolSpan = 0.62f;   // half width of the canopy, as a share of the height

// The box a parasol of this height takes.
Box parasolReach(Point foot, int height) {
  const int centre = foot.x + rounded(sinf(kParasolTilt) * height * 0.7f);
  const int half = rounded(kParasolSpan * height);
  return Box{centre - half, foot.y - height, centre + half + 1, foot.y};
}

// A striped beach umbrella, about `height` from the sand to its tip.
void drawParasol(const Painter& p, Point foot, int height) {
  constexpr int kGores = 5;
  constexpr int kFacets = 4;
  const float upX = sinf(kParasolTilt);  // along the pole
  const float upY = -cosf(kParasolTilt);
  const float radiusX = kParasolSpan * height;
  const float radiusY = 0.3f * height;
  const float pole = height - radiusY;
  const Point hub{foot.x + rounded(upX * pole), foot.y + rounded(upY * pole)};
  const int weight = std::max(p.line, 2);
  stroke(p, foot, hub, weight, weight, p.colors.ink);

  // The canopy is half an ellipse across the pole, built as a fan of flat facets.
  const auto rim = [&](int facet) {
    const float angle = kPi * facet / (kGores * kFacets);
    const float across = -cosf(angle) * radiusX;
    const float along = sinf(angle) * radiusY;
    return Point{hub.x + rounded(-upY * across + upX * along),
                 hub.y + rounded(upX * across + upY * along)};
  };
  for (int facet = 0; facet < kGores * kFacets; ++facet) {
    const Point from = rim(facet);
    const Point to = rim(facet + 1);
    p.gfx.fillTriangle(hub.x, hub.y, from.x, from.y, to.x, to.y,
                       facet / kFacets % 2 ? p.colors.paper : p.colors.accent);
  }
  for (int facet = 0; facet < kGores * kFacets; ++facet) {
    stroke(p, rim(facet), rim(facet + 1), p.line, p.line, p.colors.ink);
  }
  stroke(p, rim(0), rim(kGores * kFacets), p.line, p.line, p.colors.ink);
  p.gfx.fillCircle(hub.x + rounded(upX * radiusY), hub.y + rounded(upY * radiusY), p.line,
                   p.colors.ink);
}

// A two-coloured beach ball.
void drawBall(const Painter& p, int x, int y, int radius) {
  p.gfx.fillCircle(x, y, radius + p.fine(), p.colors.ink);
  p.gfx.fillCircle(x, y, radius, p.colors.paper);
  p.gfx.fillCircleHelper(x, y, radius, 1, 0, p.colors.accent);
  p.gfx.fillCircle(x, y, std::max(radius / 4, 1), p.colors.paper);
}

// A sailing boat `size` long, floating on the row `waterline`.
void drawBoat(const Painter& p, int x, int waterline, int size) {
  const int hull = std::max(size / 5, 3);
  const int deck = waterline - hull;
  p.gfx.fillTriangle(x - size / 2, deck, x + size / 2, deck, x - size / 3, waterline, p.colors.ink);
  p.gfx.fillTriangle(x + size / 2, deck, x - size / 3, waterline, x + size / 3, waterline,
                     p.colors.ink);
  const int mast = x - size / 12;
  const int mastTop = deck - size;
  const int boom = deck - std::max(size / 8, 2);
  p.gfx.fillRect(mast, mastTop, p.fine(), size, p.colors.ink);
  p.gfx.fillTriangle(mast + p.fine() + 1, mastTop + size / 12, mast + p.fine() + 1, boom,
                     x + size / 2, boom, p.colors.accent);
  p.gfx.fillTriangle(mast - 2, mastTop + size / 4, mast - 2, boom, x - size / 2, boom,
                     p.colors.ink);
}

// ---- Scenes -----------------------------------------------------------------

// From the 26th the count is to next year's Christmas, but until the end of
// December it is still Christmas time. (With snow all year, so is 1 January
// of a leap year: it is as far from Christmas as 31 December usually is.)
bool isAfterChristmas(int days) {
  return days >= 359;
}

// The share of the snowfall that shows: half of it two months ahead, rising to
// all of it from 1 December on.
float snowDensity(int days) {
  if (days <= 24 || isAfterChristmas(days)) {
    return 1.0f;
  }
  return days <= 60 ? 1.0f - (days - 24) / 72.0f : 0.5f;
}

// November and December: snow that thickens towards Christmas, and a fir that
// gets one bauble a day in December, then its star and presents on the 25th.
void drawFestive(Painter& p, int days) {
  p.level = p.bottom() - p.units(1.6f);
  p.swell = 0.7f;
  const bool christmas = days == 0 || isAfterChristmas(days);
  drawSnowfall(p, snowDensity(days));
  drawGround(p);
  drawDrifts(p);

  plantFir(p, p.left() + p.units(7.0f), p.units(4.0f));
  plantFir(p, p.right() - p.units(9.4f), p.units(3.4f));
  plantFir(p, p.right() - p.units(1.7f), p.units(5.0f));
  const int cabin = p.right() - p.units(5.4f);
  drawCabin(p, cabin, groundAt(p, cabin) + p.line, p.units(4.4f));

  const int ornaments = christmas ? 24 : std::max(25 - days, 0);
  const Fir fir = plantFir(p, p.left() + p.units(3.1f), p.units(8.6f), ornaments, christmas);
  if (christmas) {
    const int foot = fir.foot + p.units(0.25f);
    drawGift(p, fir.x - fir.height / 5, foot, p.units(0.9f), p.units(0.7f));
    drawGift(p, fir.x + fir.height / 4, foot + p.units(0.1f), p.units(0.75f), p.units(0.95f));
    drawGift(p, fir.x + fir.height / 16, foot + p.units(0.3f), p.units(0.7f), p.units(0.5f));
  }
}

// The cold months after Christmas: the same hills, a bare tree and a snowman.
void drawWinter(Painter& p) {
  p.level = p.bottom() - p.units(1.6f);
  p.swell = 0.7f;
  drawSnowfall(p, 0.4f);
  const Box cloud = cornerBox(p, true, p.units(5.6f), p.units(2.6f), 0.42f);
  if (!isEmpty(cloud)) {
    drawCloud(p, cloud);
  }
  drawGround(p);
  drawDrifts(p);

  plantFir(p, p.right() - p.units(1.7f), p.units(5.0f));
  plantFir(p, p.right() - p.units(9.0f), p.units(3.4f));
  plantFir(p, p.left() + p.units(8.0f), p.units(3.8f));
  const int snowman = p.right() - p.units(5.2f);
  drawSnowman(p, snowman, groundAt(p, snowman) + p.units(0.2f), p.units(4.5f));
  plantTree(p, p.units(8.0f), 0);
}

// Spring: showers on one side, sun on the other; the tree comes into blossom
// and the tulips open as the season goes by.
void drawSpring(Painter& p) {
  p.level = p.bottom() - p.units(1.4f);
  p.swell = 0.45f;
  const Box sun = cornerBox(p, false, p.units(5.6f), p.units(2.6f), 1.0f);
  if (!isEmpty(sun)) {
    drawSun(p, sun);
  }
  const Box cloud = cornerBox(p, true, p.units(5.8f), p.units(2.6f), 0.42f);
  if (!isEmpty(cloud)) {
    drawRain(p, cloud);
    drawCloud(p, cloud);
  }
  drawGround(p);
  drawGrass(p, 1.0f);

  const int from = p.left() + p.units(7.5f);
  const int span = p.right() - p.units(0.8f) - from;
  const int count = span / p.units(2.0f);
  for (int i = 0; i < count; ++i) {
    const int x = from + rounded((i + 0.15f + 0.7f * chance(Trait::TulipColumn, i)) * span / count);
    const bool open = chance(Trait::TulipOrder, i) * 100 < 30 + p.progress;
    drawTulip(p, x, groundAt(p, x) + p.line, p.units(1.7f + 1.3f * chance(Trait::TulipHeight, i)),
              rounded((chance(Trait::TulipLean, i) - 0.5f) * 0.5f * p.unit), open);
  }

  const int blossom = std::max(p.unit / 7, 2);
  const Twigs twigs = plantTree(p, p.units(8.0f), p.units(0.6f) + blossom);
  for (int bud = 0; bud < twigs.count * kBudsPerTwig; ++bud) {
    if (chance(Trait::BudOrder, bud) * 100 < 25 + p.progress * 3 / 4) {
      const Point at = budAt(p, twigs, bud);
      p.gfx.fillCircle(at.x, at.y, blossom, p.colors.accent);
    }
  }
}

// Summer: a beach. The boat crosses the bay a little further every day.
void drawSummer(Painter& p) {
  p.level = p.bottom() - p.units(1.7f);
  p.swell = 0.7f;
  const int horizon = p.bottom() - p.units(4.2f);

  const Box sun = cornerBox(p, true, p.units(5.6f), p.units(2.6f), 1.0f);
  if (!isEmpty(sun)) {
    drawSun(p, sun);
  }
  const Box flock = cornerBox(p, false, p.units(5.6f), p.units(2.6f), 0.6f);
  if (!isEmpty(flock)) {
    for (int gull = 0; gull < 3; ++gull) {
      const int span = p.units(0.7f + 0.2f * gull);
      const int room = std::max(flock.right - flock.left - 2 * span, 1);
      const int across = rounded(chance(Trait::GullColumn, gull) * room + p.tick * 0.9f * p.unit);
      const int down =
          rounded(chance(Trait::GullRow, gull + p.tick) * (flock.bottom - flock.top - span));
      drawGull(p, Point{flock.left + span + across % room, flock.top + span + down}, span);
    }
  }

  p.gfx.fillRect(p.left(), horizon, p.width(), p.line, p.colors.ink);
  // Wave crests in staggered rows, rolling sideways from day to day.
  const int pitch = p.units(2.0f);
  int row = 0;
  for (int y = horizon + p.units(0.7f); y < p.bottom(); y += p.units(0.6f), ++row) {
    const int shift = (row % 2) * pitch / 2 + (p.tick * p.units(0.35f)) % pitch;
    for (int x = p.left() - pitch + shift; x < p.right(); x += pitch) {
      arc(p, Point{x, y}, Point{x + p.units(0.45f), y - p.units(0.32f)},
          Point{x + p.units(0.9f), y}, p.fine(), p.colors.ink);
    }
  }
  const int water = p.width() - p.units(15.0f);
  if (water > 0) {
    const int boat = p.left() + p.units(7.5f) + (p.tick * p.units(0.7f)) % water;
    drawBoat(p, boat, horizon + p.units(0.3f), p.units(1.5f));
  }

  drawGround(p);
  // A dashed line of foam just off the sand, and grains on it.
  const int dash = p.units(0.5f);
  for (int x = p.left(); x < p.right(); ++x) {
    if (((x + p.tick * dash / 2) / dash) % 2 == 0) {
      p.gfx.drawFastVLine(x, groundAt(p, x) - p.units(0.35f), p.fine(), p.colors.ink);
    }
  }
  const int grains = p.width() * p.units(1.7f) / (p.unit * p.unit / 3);
  for (int i = 0; i < grains; ++i) {
    const int x = p.left() + rounded(chance(Trait::SandColumn, i) * p.width());
    const int from = groundAt(p, x) + p.line + 2;
    const int y = from + rounded(chance(Trait::SandDepth, i) * (p.bottom() - from));
    dab(p.gfx, x, y, p.fine(), p.colors.ink);
  }

  const int star = p.right() - p.units(8.2f);
  fillStar(p.gfx, star, groundAt(p, star) + p.units(0.9f), p.units(0.45f), 0.3f, p.colors.accent);
  const int parasol = p.right() - p.units(2.6f);
  const Point pole{parasol, groundAt(p, parasol) + p.units(0.5f)};
  const int parasolHeight = largestThatFits(p, p.units(5.2f), p.units(3.4f), [&](int size) {
    return clearOfText(p, parasolReach(pole, size), p.unit / 4);
  });
  drawParasol(p, pole, parasolHeight);
  drawBall(p, parasol - p.units(3.6f), pole.y + p.units(0.1f), p.units(0.5f));

  const int palm = p.left() + p.units(1.2f);
  const Point foot{palm, groundAt(p, palm) + p.units(0.3f)};
  const int palmHeight = largestThatFits(p, p.units(8.0f), p.units(3.4f), [&](int size) {
    // The frame may crop the fronds on the left.
    Box reach = palmReach(foot, size);
    reach.left = std::max(reach.left, p.left());
    return clearOfText(p, reach, p.unit / 4);
  });
  drawPalm(p, foot, palmHeight);
}

// Autumn: the tree sheds its leaves as the season goes by.
void drawAutumn(Painter& p) {
  p.level = p.bottom() - p.units(1.4f);
  p.swell = 0.45f;
  drawLeafFall(p);
  const Box cloud = cornerBox(p, true, p.units(5.6f), p.units(2.6f), 0.42f);
  if (!isEmpty(cloud)) {
    drawCloud(p, cloud);
  }
  drawGround(p);
  drawGrass(p, 0.6f);

  const int cluster = p.right() - p.units(4.4f);
  const struct {
    float x;
    float size;
  } mushrooms[] = {{-1.9f, 1.2f}, {1.8f, 1.5f}, {0.0f, 2.2f}};
  for (const auto& mushroom : mushrooms) {
    const int x = cluster + p.units(mushroom.x);
    drawMushroom(p, x, groundAt(p, x) + p.units(0.3f), p.units(mushroom.size));
  }

  const int leaf = p.units(0.55f);
  const Twigs twigs = plantTree(p, p.units(8.0f), p.units(0.6f) + leaf / 2);
  const int trunk = p.left() + p.units(1.6f);
  for (int bud = 0; bud < twigs.count * kBudsPerTwig; ++bud) {
    const float turn = chance(Trait::BudAngle, bud) * kPi;
    if (chance(Trait::BudOrder, bud) * 100 >= p.progress * 9 / 10) {
      drawLeaf(p, budAt(p, twigs, bud), leaf, turn, p.colors.accent);
    } else {
      // Shed: it lies on the ground, mostly downwind of the tree.
      const int x = trunk + rounded((chance(Trait::FallenAt, bud) * 13.0f - 2.0f) * p.unit);
      const int y = groundAt(p, x) + p.line + rounded(chance(Trait::FallenDepth, bud) * p.unit);
      drawLeaf(p, Point{x, y}, leaf, turn * 0.25f - 0.4f, p.colors.accent);
    }
  }
}

}  // namespace

void drawScene(Adafruit_GFX& gfx, const Palette& colors, const Stage& stage,
               const Backdrop& backdrop, int days) {
  // The count goes down by one a day, so the tick goes up by one.
  const int tick = 366 - std::min(std::max(days, 0), 366);
  const int line = std::max((stage.unit + 4) / 8, 1);
  // Every scene sets the level and swell of its own ground.
  Painter painter{gfx,  colors,            stage,                stage.unit, line,
                  tick, backdrop.progress, stage.picture.bottom, 0.0f};
  switch (backdrop.scene) {
    case Scene::None:
      break;
    case Scene::Festive:
      drawFestive(painter, days);
      break;
    case Scene::Winter:
      drawWinter(painter);
      break;
    case Scene::Spring:
      drawSpring(painter);
      break;
    case Scene::Summer:
      drawSummer(painter);
      break;
    case Scene::Autumn:
      drawAutumn(painter);
      break;
  }
}
