#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "weather_element.h"

namespace esphome::elements::test {

namespace {

constexpr std::array<const char*, 15> kAllHaConditions = {
    "clear-night", "cloudy",    "exceptional",     "fog",
    "hail",        "lightning", "lightning-rainy", "partlycloudy",
    "pouring",     "rainy",     "snowy",           "snowy-rainy",
    "sunny",       "windy",     "windy-variant",
};

std::vector<Color> render_snapshot(WeatherCondition cond, bool night,
                                   float speed, uint32_t time_ms, int w = 32,
                                   int h = 32) {
  esphome::test::g_mock_millis = 0;
  WeatherElement elem(nullptr, nullptr);
  elem.set_condition(cond);
  elem.set_night(night);
  elem.set_speed(speed);
  elem.update_visibility(true);

  TestCanvas canvas(w, h);
  elem.draw(canvas,
            Rect<float>{0, 0, static_cast<float>(w), static_cast<float>(h)},
            make_ctx(time_ms));
  std::vector<Color> out;
  out.reserve(static_cast<size_t>(w * h));
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      out.push_back(canvas.get_pixel(x, y));
    }
  }
  return out;
}

int count_non_black(const std::vector<Color>& pixels) {
  int n = 0;
  for (const auto& c : pixels) {
    if (c.r != 0 || c.g != 0 || c.b != 0) ++n;
  }
  return n;
}

bool frames_differ(const std::vector<Color>& a, const std::vector<Color>& b) {
  if (a.size() != b.size()) return true;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i] != b[i]) return true;
  }
  return false;
}

bool has_close_color(const std::vector<Color>& pixels, uint8_t tr, uint8_t tg,
                     uint8_t tb, int tol = 6) {
  for (const auto& c : pixels) {
    if (std::abs(static_cast<int>(c.r) - tr) <= tol &&
        std::abs(static_cast<int>(c.g) - tg) <= tol &&
        std::abs(static_cast<int>(c.b) - tb) <= tol) {
      return true;
    }
  }
  return false;
}

}  // namespace

TEST(WeatherElement, ParsingAndActiveness) {
  WeatherElement elem(nullptr, nullptr);
  EXPECT_FALSE(elem.is_active());
  EXPECT_EQ(elem.get_condition(), WeatherCondition::NONE);

  for (const char* name : kAllHaConditions) {
    elem.set_condition(std::string(name));
    EXPECT_TRUE(elem.is_active());
  }

  // Case-insensitive, underscore, whitespace, and alias normalization
  EXPECT_EQ(parse_weather_condition("  CLEAR_NIGHT "),
            WeatherCondition::CLEAR_NIGHT);
  EXPECT_EQ(parse_weather_condition("Partly-Cloudy"),
            WeatherCondition::PARTLYCLOUDY);
  EXPECT_EQ(parse_weather_condition("clear"), WeatherCondition::SUNNY);
  EXPECT_EQ(parse_weather_condition("LIGHTNING_RAINY"),
            WeatherCondition::LIGHTNING_RAINY);
  EXPECT_EQ(parse_weather_condition("unknown-state"), WeatherCondition::NONE);
  EXPECT_EQ(parse_weather_condition(""), WeatherCondition::NONE);

  const auto pc_night = parse_weather_condition_detail("partlycloudy-night");
  EXPECT_EQ(pc_night.condition, WeatherCondition::PARTLYCLOUDY);
  EXPECT_TRUE(pc_night.force_night);

  elem.set_condition(std::string("unavailable"));
  EXPECT_FALSE(elem.is_active());

  elem.set_condition(WeatherCondition::SUNNY);
  EXPECT_TRUE(elem.is_active());
  elem.clear_condition();
  EXPECT_FALSE(elem.is_active());
}

TEST(WeatherElement, AllConditionsRenderCleanlyWithinBounds) {
  for (const char* name : kAllHaConditions) {
    const WeatherCondition cond = parse_weather_condition(name);
    for (bool night : {false, true}) {
      // Standard 32x32
      auto frame32 = render_snapshot(cond, night, 0.0f, 0, 32, 32);
      EXPECT_GT(count_non_black(frame32), 15);

      // Small forecast tile 10x10
      auto frame10 = render_snapshot(cond, night, 0.0f, 0, 10, 10);
      EXPECT_GT(count_non_black(frame10), 4);

      // Clipped sub-bounds inside larger display: zero pixels leak outside
      esphome::test::g_mock_millis = 0;
      WeatherElement elem(nullptr, nullptr);
      elem.set_condition(cond);
      elem.set_night(night);
      elem.update_visibility(true);
      TestCanvas canvas(40, 40);
      const Rect<float> bounds{6, 4, 24, 18};
      elem.draw(canvas, bounds, make_ctx(500));
      EXPECT_FALSE(canvas.has_pixels_outside(bounds));
    }
  }

  // Zero-size and inactive bounds draw nothing
  WeatherElement inactive(nullptr, nullptr);
  TestCanvas canvas(16, 16);
  inactive.draw(canvas, Rect<float>{0, 0, 16, 16}, make_ctx(0));
  inactive.set_condition(WeatherCondition::SUNNY);
  inactive.draw(canvas, Rect<float>{0, 0, 0, 16}, make_ctx(0));
  inactive.draw(canvas, Rect<float>{0, 0, 16, 0}, make_ctx(0));
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(WeatherElement, PaletteColorsAndDistinctness) {
  // Expected day palette colors at static t=0
  const auto sunny = render_snapshot(WeatherCondition::SUNNY, false, 0.0f, 0);
  EXPECT_TRUE(has_close_color(sunny, 253, 217, 60));

  const auto clear_night =
      render_snapshot(WeatherCondition::CLEAR_NIGHT, false, 0.0f, 0);
  EXPECT_TRUE(has_close_color(clear_night, 252, 244, 151));

  const auto cloudy = render_snapshot(WeatherCondition::CLOUDY, false, 0.0f, 0);
  EXPECT_TRUE(has_close_color(cloudy, 212, 212, 212));
  EXPECT_TRUE(has_close_color(cloudy, 249, 249, 249));

  const auto rainy = render_snapshot(WeatherCondition::RAINY, false, 0.0f, 0);
  EXPECT_TRUE(has_close_color(rainy, 48, 179, 255));

  // Previously duplicated icons must be visually distinct even at static t=0
  const auto fog = render_snapshot(WeatherCondition::FOG, false, 0.0f, 0);
  const auto hail = render_snapshot(WeatherCondition::HAIL, false, 0.0f, 0);
  const auto snowy = render_snapshot(WeatherCondition::SNOWY, false, 0.0f, 0);
  const auto snowy_rainy =
      render_snapshot(WeatherCondition::SNOWY_RAINY, false, 0.0f, 0);
  const auto windy = render_snapshot(WeatherCondition::WINDY, false, 0.0f, 0);
  const auto windy_var =
      render_snapshot(WeatherCondition::WINDY_VARIANT, false, 0.0f, 0);

  EXPECT_TRUE(frames_differ(fog, cloudy));
  EXPECT_TRUE(frames_differ(hail, rainy));
  EXPECT_TRUE(frames_differ(snowy_rainy, snowy));
  EXPECT_TRUE(frames_differ(snowy_rainy, rainy));
  EXPECT_TRUE(frames_differ(windy, windy_var));
}

TEST(WeatherElement, DayNightAdaptation) {
  // sunny + night == clear-night
  const auto sunny_night =
      render_snapshot(WeatherCondition::SUNNY, true, 0.0f, 0);
  const auto clear_night =
      render_snapshot(WeatherCondition::CLEAR_NIGHT, false, 0.0f, 0);
  EXPECT_FALSE(frames_differ(sunny_night, clear_night));

  // clear-night ignores night=false and always renders night
  const auto clear_night_forced =
      render_snapshot(WeatherCondition::CLEAR_NIGHT, true, 0.0f, 0);
  EXPECT_FALSE(frames_differ(clear_night, clear_night_forced));

  // Every other condition adapts subtly between day and night
  for (const char* name : kAllHaConditions) {
    const WeatherCondition cond = parse_weather_condition(name);
    if (cond == WeatherCondition::CLEAR_NIGHT) continue;
    const auto day_frame = render_snapshot(cond, false, 0.0f, 0);
    const auto night_frame = render_snapshot(cond, true, 0.0f, 0);
    EXPECT_TRUE(frames_differ(day_frame, night_frame));
  }
}

TEST(WeatherElement, Animation) {
  for (const char* name : kAllHaConditions) {
    const WeatherCondition cond = parse_weather_condition(name);

    // speed == 0 is completely static across time
    const auto s0_a = render_snapshot(cond, false, 0.0f, 0);
    const auto s0_b = render_snapshot(cond, false, 0.0f, 2345);
    EXPECT_FALSE(frames_differ(s0_a, s0_b));

    // speed == 1 animates over time (lightning checked during flash window)
    const auto anim_0 = render_snapshot(cond, false, 1.0f, 0);
    const auto anim_1 = render_snapshot(cond, false, 1.0f, 1400);
    EXPECT_TRUE(frames_differ(anim_0, anim_1));
  }
}

TEST(WeatherElement, ClearNightStarsOutsideMoonDisk) {
  constexpr int kSize = 64;
  const auto pixels = render_snapshot(WeatherCondition::CLEAR_NIGHT, true, 0.0f,
                                      0, kSize, kSize);
  const float scale = 17.0f / static_cast<float>(kSize);

  int dark_moon_pixels = 0;
  int sky_star_pixels = 0;
  for (int py = 0; py < kSize; ++py) {
    const float sy = (static_cast<float>(py) + 0.5f) * scale;
    for (int px = 0; px < kSize; ++px) {
      const float sx = (static_cast<float>(px) + 0.5f) * scale;
      const float disk_d = sd_circle(sx, sy, 8.263f, 8.551f, 5.954f);
      const float crescent_d = std::max(
          disk_d, -sd_circle(sx, sy, 8.263f + 2.408f, 8.551f - 2.409f, 5.954f));
      const Color& c = pixels[static_cast<size_t>(py) * kSize + px];

      // Dark unlit side of the lunar sphere must remain strictly black.
      if (disk_d < -1.0f && crescent_d > 1.0f) {
        ++dark_moon_pixels;
        EXPECT_EQ(c.r, 0);
        EXPECT_EQ(c.g, 0);
        EXPECT_EQ(c.b, 0);
      }

      // Cool blue-white stars should appear only in open sky outside the disk.
      if (disk_d > 1.0f && c.b > c.r && c.b > 30) {
        ++sky_star_pixels;
      }
    }
  }
  EXPECT_GT(dark_moon_pixels, 20);
  EXPECT_GT(sky_star_pixels, 6);
}

TEST(WeatherElement, PartlyCloudyUpperLeftCelestials) {
  constexpr int kSize = 32;
  const auto day_px = render_snapshot(WeatherCondition::PARTLYCLOUDY, false,
                                      0.0f, 0, kSize, kSize);
  const auto night_px = render_snapshot(WeatherCondition::PARTLYCLOUDY, true,
                                        0.0f, 0, kSize, kSize);

  int day_sun_ul = 0;
  int night_moon_ul = 0;
  int night_star_ur = 0;
  for (int y = 0; y < kSize / 2; ++y) {
    for (int x = 0; x < kSize; ++x) {
      const Color& dc = day_px[static_cast<size_t>(y) * kSize + x];
      const Color& nc = night_px[static_cast<size_t>(y) * kSize + x];
      if (x < kSize / 2) {
        if (dc.r > 200 && dc.g > 180 && dc.b < 100) ++day_sun_ul;
        if (nc.r > 200 && nc.g > 200 && nc.b < 180) ++night_moon_ul;
      } else {
        if (nc.b > nc.r && nc.b > 100 && nc.r > 100) ++night_star_ur;
      }
    }
  }
  EXPECT_GT(day_sun_ul, 15);
  EXPECT_GT(night_moon_ul, 10);
  EXPECT_GT(night_star_ur, 0);
}

TEST(WeatherElement, DynamicConditionAndNightBindings) {
  std::string cond_str;
  bool night_flag = false;

  WeatherElement elem(nullptr, nullptr);
  elem.set_condition_fn([&]() -> std::string { return cond_str; });
  elem.set_night_fn([&]() -> bool { return night_flag; });

  // Empty/unknown condition makes element inactive.
  EXPECT_FALSE(elem.is_active());
  cond_str = "unavailable";
  EXPECT_FALSE(elem.is_active());

  // Valid condition activates element and updates on update_state/draw.
  cond_str = "rainy";
  EXPECT_TRUE(elem.is_active());
  elem.update_visibility(true);
  elem.update_state(make_ctx(0));
  EXPECT_EQ(elem.get_condition(), WeatherCondition::RAINY);
  EXPECT_FALSE(elem.is_night());

  // Switching to "clear-night" sets nocturnal state automatically.
  cond_str = "clear-night";
  elem.update_state(make_ctx(100));
  EXPECT_EQ(elem.get_condition(), WeatherCondition::CLEAR_NIGHT);
  EXPECT_TRUE(elem.is_night());

  // Read-only draw evaluates new dynamic values without mutating cached state.
  cond_str = "sunny";
  night_flag = false;
  TestCanvas canvas(32, 32);
  elem.draw(canvas, Rect<float>{0, 0, 32, 32}, make_ctx(200, 0.016f, true));
  EXPECT_EQ(elem.get_condition(), WeatherCondition::CLEAR_NIGHT);
  EXPECT_TRUE(elem.is_night());
  EXPECT_TRUE(has_close_color(
      [&]() {
        std::vector<Color> px;
        px.reserve(32 * 32);
        for (int y = 0; y < 32; ++y) {
          for (int x = 0; x < 32; ++x) px.push_back(canvas.get_pixel(x, y));
        }
        return px;
      }(),
      253, 217, 60));

  // Non-readonly draw updates cached condition & dynamic night flag.
  night_flag = true;
  TestCanvas canvas2(32, 32);
  elem.draw(canvas2, Rect<float>{0, 0, 32, 32}, make_ctx(300));
  EXPECT_EQ(elem.get_condition(), WeatherCondition::SUNNY);
  EXPECT_TRUE(elem.is_night());
}

TEST(WeatherElement, Iso8601UtcAndSunScheduleNightCalculation) {
  // 2026-12-12T15:30:00Z = 1797089400
  const int64_t t_z = parse_iso8601_utc("2026-12-12T15:30:00Z");
  EXPECT_EQ(t_z, 1797089400);
  // Same instant written with +02:00 and fractional seconds
  EXPECT_EQ(parse_iso8601_utc("2026-12-12T17:30:00.123456+02:00"), t_z);
  // Negative UTC offset (-05:00)
  EXPECT_EQ(parse_iso8601_utc("2026-12-12T10:30:00-05:00"), t_z);
  // Invalid timestamps return 0
  EXPECT_EQ(parse_iso8601_utc(""), 0);
  EXPECT_EQ(parse_iso8601_utc("not-a-timestamp"), 0);
  EXPECT_EQ(parse_iso8601_utc("2026-13-12T10:00:00Z"), 0);

  // Daytime: next_setting is before next_rising (sunset in 2h, sunrise in 14h).
  const int64_t now_day = 1797080400;
  const int64_t sunset = now_day + 2 * 3600;
  const int64_t sunrise = now_day + 14 * 3600;
  EXPECT_FALSE(is_weather_night_at(now_day, sunrise, sunset, 0, true));
  EXPECT_FALSE(is_weather_night_at(now_day, sunrise, sunset, 3600, false));
  EXPECT_TRUE(is_weather_night_at(now_day, sunrise, sunset, 2 * 3600, false));
  EXPECT_TRUE(is_weather_night_at(now_day, sunrise, sunset, 6 * 3600, false));

  // Nighttime: next_rising is before next_setting (sunrise in 2h, sunset in
  // 12h).
  const int64_t now_night = 1797058800;
  const int64_t next_rise = now_night + 2 * 3600;
  const int64_t next_set = now_night + 12 * 3600;
  EXPECT_TRUE(is_weather_night_at(now_night, next_rise, next_set, 0, false));
  EXPECT_FALSE(
      is_weather_night_at(now_night, next_rise, next_set, 2 * 3600, true));
  EXPECT_TRUE(
      is_weather_night_at(now_night, next_rise, next_set, 12 * 3600, false));

  // Missing timestamps return fallback cleanly.
  EXPECT_TRUE(is_weather_night_at(0, sunrise, sunset, 3600, true));
  EXPECT_FALSE(is_weather_night_at(now_day, 0, sunset, 0, false));
}

TEST(WeatherElement, WhenConditionOverloadNotHidden) {
  WeatherElement weather(nullptr, nullptr);
  weather.set_condition(WeatherCondition::SUNNY);
  EXPECT_TRUE(weather.is_active());

  bool allow = false;
  weather.set_condition([&](Element&) { return allow; });
  EXPECT_FALSE(weather.is_active());

  allow = true;
  EXPECT_TRUE(weather.is_active());
}

TEST(WeatherElement, AnimationAdvancesPastHalfRangeRollover) {
  esphome::test::g_mock_millis = 0;
  WeatherElement weather(nullptr, nullptr);
  weather.set_condition(WeatherCondition::RAINY);
  weather.update_visibility(true);

  const Rect<float> bounds{0.0f, 0.0f, 32.0f, 32.0f};
  TestCanvas c0(32, 32), c1(32, 32), c2(32, 32);
  weather.draw(c0, bounds, make_ctx(0x40000000u));
  weather.draw(c1, bounds, make_ctx(0x80000100u));
  weather.draw(c2, bounds, make_ctx(0x80000100u + 450u));

  int diffs = 0;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      if (c1.get_pixel(x, y) != c2.get_pixel(x, y)) ++diffs;
    }
  }
  EXPECT_GT(diffs, 0);
}

TEST(WeatherElement, CachesDynamicConditionPerFrame) {
  int eval_calls = 0;
  int night_calls = 0;
  WeatherElement weather(nullptr, nullptr);
  weather.set_condition_fn([&]() -> std::string {
    ++eval_calls;
    return "rainy";
  });
  weather.set_night_fn([&]() -> bool {
    ++night_calls;
    return false;
  });
  weather.update_visibility(true);

  TestCanvas c(16, 16);
  const Rect<float> bounds{0, 0, 16, 16};
  weather.update_state(make_ctx(500));
  weather.draw(c, bounds, make_ctx(500));
  weather.draw(c, bounds, make_ctx(500));
  EXPECT_EQ(eval_calls, 1);
  EXPECT_EQ(night_calls, 1);
}

}  // namespace esphome::elements::test
