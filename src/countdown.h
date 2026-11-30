// Date maths for the countdown. Pure functions with no Arduino dependencies,
// so they are unit-tested on the host (see test/test_countdown).
#pragma once

#include <stdint.h>

// Days since 1970-01-01 for a Gregorian calendar date
// (Howard Hinnant's days_from_civil algorithm).
constexpr int32_t daysFromCivil(int32_t year, uint32_t month, uint32_t day) {
  year -= month <= 2;
  const int32_t era = (year >= 0 ? year : year - 399) / 400;
  const uint32_t yearOfEra = static_cast<uint32_t>(year - era * 400);
  const uint32_t dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  const uint32_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return era * 146097 + static_cast<int32_t>(dayOfEra) - 719468;
}

// Whole calendar days from the given local date to the next 25 December:
// 0 on Christmas Day itself, and from 26 December it counts to next year's.
// Working on calendar dates keeps daylight-saving changes out of the result.
constexpr int32_t daysUntilChristmas(int32_t year, uint32_t month, uint32_t day) {
  const int32_t targetYear = (month == 12 && day > 25) ? year + 1 : year;
  return daysFromCivil(targetYear, 12, 25) - daysFromCivil(year, month, day);
}

// The picture drawn around the countdown.
enum class Scene : uint8_t { None, Festive, Winter, Spring, Summer, Autumn };

// Which scenes the user wants. The values are stored in the settings: do not
// renumber them.
enum class Scenery : uint8_t { SeasonsNorth = 0, SeasonsSouth = 1, AlwaysSnow = 2, Off = 3 };
constexpr uint8_t kSceneryChoices = 4;

struct Backdrop {
  Scene scene;
  uint8_t progress;  // how far through its season the scene is, 0-99
};

// The scene for a local date. November and December are the festive snow
// scene in both hemispheres; the other months follow the local season, and
// `progress` lets a scene change as its season goes by.
constexpr Backdrop backdropFor(Scenery scenery, int32_t year, uint32_t month, uint32_t day) {
  if (scenery == Scenery::Off) {
    return {Scene::None, 0};
  }
  if (scenery == Scenery::AlwaysSnow) {
    return {Scene::Festive, 0};
  }
  struct Season {
    uint32_t firstMonth;
    uint32_t lastMonth;
    Scene north;
    Scene south;
  };
  constexpr Season seasons[] = {
      {1, 2, Scene::Winter, Scene::Summer},  {3, 5, Scene::Spring, Scene::Autumn},
      {6, 8, Scene::Summer, Scene::Winter},  {9, 10, Scene::Autumn, Scene::Spring},
      {11, 12, Scene::Festive, Scene::Festive},
  };
  for (const Season& season : seasons) {
    if (month >= season.firstMonth && month <= season.lastMonth) {
      const int32_t start = daysFromCivil(year, season.firstMonth, 1);
      const int32_t end = season.lastMonth == 12 ? daysFromCivil(year + 1, 1, 1)
                                                 : daysFromCivil(year, season.lastMonth + 1, 1);
      const int32_t elapsed = daysFromCivil(year, month, day) - start;
      return {scenery == Scenery::SeasonsSouth ? season.south : season.north,
              static_cast<uint8_t>(elapsed * 100 / (end - start))};
    }
  }
  return {Scene::None, 0};  // not a month
}

// Seconds to wait before attempt number `failures + 1`: minSeconds after the
// first failure, doubling each time, capped at maxSeconds.
constexpr uint32_t retryDelaySeconds(uint32_t failures, uint32_t minSeconds, uint32_t maxSeconds) {
  uint32_t delay = minSeconds;
  for (uint32_t i = 1; i < failures && delay < maxSeconds; ++i) {
    delay *= 2;
  }
  return delay < maxSeconds ? delay : maxSeconds;
}
