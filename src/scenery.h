// The seasonal picture around the countdown: snow before Christmas, a beach in
// summer and so on. Like screens.cpp this only uses the Adafruit_GFX drawing
// API, so it also runs in the host-side preview (tools/preview).
//
// An e-paper panel cannot play an animation, so a scene moves one step per
// day instead: every daily refresh is the next frame.
#pragma once

#include <Adafruit_GFX.h>

#include "countdown.h"
#include "screens.h"

// A rectangle of the canvas. `right` and `bottom` are one past the last pixel.
struct Box {
  int left;
  int top;
  int right;
  int bottom;
};

// The ground of a scene, and whatever stands on it, takes a strip this many
// layout units high along the bottom of the picture. Text is kept above it.
constexpr int kSceneGroundUnits = 6;

struct Stage {
  Box picture;      // where to draw; whatever spills over is painted out by the caller
  const Box* text;  // what the scene has to leave readable
  size_t textCount;
  int unit;  // layout unit, the size everything is a multiple of
};

// Draws `backdrop.scene` on a blank canvas. `days` is the number of days left
// until Christmas: it sets the day's frame and decorates the festive scene.
void drawScene(Adafruit_GFX& gfx, const Palette& colors, const Stage& stage,
               const Backdrop& backdrop, int days);
