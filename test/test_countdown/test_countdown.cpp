#include <unity.h>

#include <initializer_list>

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

static Scene sceneOn(Scenery scenery, uint32_t month, uint32_t day) {
  return backdropFor(scenery, 2027, month, day).scene;
}

static void test_scene_follows_the_northern_seasons() {
  TEST_ASSERT_TRUE(Scene::Winter == sceneOn(Scenery::SeasonsNorth, 1, 1));
  TEST_ASSERT_TRUE(Scene::Winter == sceneOn(Scenery::SeasonsNorth, 2, 28));
  TEST_ASSERT_TRUE(Scene::Spring == sceneOn(Scenery::SeasonsNorth, 3, 1));
  TEST_ASSERT_TRUE(Scene::Spring == sceneOn(Scenery::SeasonsNorth, 5, 31));
  TEST_ASSERT_TRUE(Scene::Summer == sceneOn(Scenery::SeasonsNorth, 6, 1));
  TEST_ASSERT_TRUE(Scene::Summer == sceneOn(Scenery::SeasonsNorth, 8, 31));
  TEST_ASSERT_TRUE(Scene::Autumn == sceneOn(Scenery::SeasonsNorth, 9, 1));
  TEST_ASSERT_TRUE(Scene::Autumn == sceneOn(Scenery::SeasonsNorth, 10, 31));
}

static void test_scene_is_festive_from_november_to_the_end_of_december() {
  for (const Scenery scenery : {Scenery::SeasonsNorth, Scenery::SeasonsSouth}) {
    TEST_ASSERT_TRUE(Scene::Festive != sceneOn(scenery, 10, 31));
    TEST_ASSERT_TRUE(Scene::Festive == sceneOn(scenery, 11, 1));
    TEST_ASSERT_TRUE(Scene::Festive == sceneOn(scenery, 12, 25));
    TEST_ASSERT_TRUE(Scene::Festive == sceneOn(scenery, 12, 31));
    TEST_ASSERT_TRUE(Scene::Festive != sceneOn(scenery, 1, 1));
  }
}

static void test_southern_seasons_are_the_other_way_round() {
  TEST_ASSERT_TRUE(Scene::Summer == sceneOn(Scenery::SeasonsSouth, 1, 20));
  TEST_ASSERT_TRUE(Scene::Autumn == sceneOn(Scenery::SeasonsSouth, 4, 15));
  TEST_ASSERT_TRUE(Scene::Winter == sceneOn(Scenery::SeasonsSouth, 7, 18));
  TEST_ASSERT_TRUE(Scene::Spring == sceneOn(Scenery::SeasonsSouth, 10, 5));
}

static void test_fixed_sceneries_ignore_the_date() {
  for (uint32_t month = 1; month <= 12; ++month) {
    TEST_ASSERT_TRUE(Scene::Festive == sceneOn(Scenery::AlwaysSnow, month, 15));
    TEST_ASSERT_TRUE(Scene::None == sceneOn(Scenery::Off, month, 15));
  }
}

static void test_scene_progress_runs_through_the_season() {
  // Autumn is September and October: 61 days.
  TEST_ASSERT_EQUAL_UINT8(0, backdropFor(Scenery::SeasonsNorth, 2027, 9, 1).progress);
  TEST_ASSERT_EQUAL_UINT8(49, backdropFor(Scenery::SeasonsNorth, 2027, 10, 1).progress);
  TEST_ASSERT_EQUAL_UINT8(98, backdropFor(Scenery::SeasonsNorth, 2027, 10, 31).progress);
  // The festive season runs into the next year's 1 January.
  TEST_ASSERT_EQUAL_UINT8(0, backdropFor(Scenery::SeasonsNorth, 2027, 11, 1).progress);
  TEST_ASSERT_EQUAL_UINT8(98, backdropFor(Scenery::SeasonsNorth, 2027, 12, 31).progress);
  // Winter is a day longer in a leap year, and never reaches 100.
  TEST_ASSERT_EQUAL_UINT8(98, backdropFor(Scenery::SeasonsNorth, 2027, 2, 28).progress);
  TEST_ASSERT_EQUAL_UINT8(98, backdropFor(Scenery::SeasonsNorth, 2028, 2, 29).progress);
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
  RUN_TEST(test_scene_follows_the_northern_seasons);
  RUN_TEST(test_scene_is_festive_from_november_to_the_end_of_december);
  RUN_TEST(test_southern_seasons_are_the_other_way_round);
  RUN_TEST(test_fixed_sceneries_ignore_the_date);
  RUN_TEST(test_scene_progress_runs_through_the_season);
  RUN_TEST(test_retry_delay_doubles_up_to_the_cap);
  return UNITY_END();
}
