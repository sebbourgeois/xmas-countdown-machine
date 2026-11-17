#include <unity.h>

#include "../../src/countdown.h"

void setUp() {}
void tearDown() {}

static void test_days_from_civil_matches_unix_epoch() {
  TEST_ASSERT_EQUAL_INT32(0, daysFromCivil(1970, 1, 1));
  TEST_ASSERT_EQUAL_INT32(-1, daysFromCivil(1969, 12, 31));
  TEST_ASSERT_EQUAL_INT32(11017, daysFromCivil(2000, 3, 1));
  TEST_ASSERT_EQUAL_INT32(20809, daysFromCivil(2026, 12, 22));
}

static void test_counts_down_within_the_year() {
  TEST_ASSERT_EQUAL_INT32(358, daysUntilChristmas(2026, 1, 1));
  TEST_ASSERT_EQUAL_INT32(38, daysUntilChristmas(2026, 11, 17));
  TEST_ASSERT_EQUAL_INT32(24, daysUntilChristmas(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT32(1, daysUntilChristmas(2026, 12, 24));
}

static void test_is_zero_on_christmas_day() {
  TEST_ASSERT_EQUAL_INT32(0, daysUntilChristmas(2026, 12, 25));
}

static void test_rolls_over_to_next_year_after_christmas() {
  TEST_ASSERT_EQUAL_INT32(364, daysUntilChristmas(2026, 12, 26));
  TEST_ASSERT_EQUAL_INT32(359, daysUntilChristmas(2026, 12, 31));
  // 2028 is a leap year, so the wait from Boxing Day 2027 is a day longer.
  TEST_ASSERT_EQUAL_INT32(365, daysUntilChristmas(2027, 12, 26));
}

static void test_handles_leap_days() {
  TEST_ASSERT_EQUAL_INT32(300, daysUntilChristmas(2027, 2, 28));
  TEST_ASSERT_EQUAL_INT32(301, daysUntilChristmas(2028, 2, 28));
  TEST_ASSERT_EQUAL_INT32(300, daysUntilChristmas(2028, 2, 29));
  TEST_ASSERT_EQUAL_INT32(299, daysUntilChristmas(2028, 3, 1));
}

static void test_retry_delay_doubles_up_to_the_cap() {
  TEST_ASSERT_EQUAL_UINT32(300, retryDelaySeconds(0, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(300, retryDelaySeconds(1, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(600, retryDelaySeconds(2, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(1200, retryDelaySeconds(3, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(19200, retryDelaySeconds(7, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(21600, retryDelaySeconds(8, 300, 21600));
  TEST_ASSERT_EQUAL_UINT32(21600, retryDelaySeconds(1000, 300, 21600));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_days_from_civil_matches_unix_epoch);
  RUN_TEST(test_counts_down_within_the_year);
  RUN_TEST(test_is_zero_on_christmas_day);
  RUN_TEST(test_rolls_over_to_next_year_after_christmas);
  RUN_TEST(test_handles_leap_days);
  RUN_TEST(test_retry_delay_doubles_up_to_the_cap);
  return UNITY_END();
}
