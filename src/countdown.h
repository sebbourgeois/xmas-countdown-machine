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

// Seconds to wait before attempt number `failures + 1`: minSeconds after the
// first failure, doubling each time, capped at maxSeconds.
constexpr uint32_t retryDelaySeconds(uint32_t failures, uint32_t minSeconds, uint32_t maxSeconds) {
  uint32_t delay = minSeconds;
  for (uint32_t i = 1; i < failures && delay < maxSeconds; ++i) {
    delay *= 2;
  }
  return delay < maxSeconds ? delay : maxSeconds;
}
