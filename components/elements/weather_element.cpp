#include "weather_element.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "display.h"
#include "esphome/core/hal.h"
#include "sdf.h"

namespace esphome::elements {

namespace {

inline constexpr float kSvgSize = 17.0f;
inline constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// Day palette
inline constexpr RgbF kDaySun{253.0f / 255.0f, 217.0f / 255.0f, 60.0f / 255.0f};
inline constexpr RgbF kMoonColor{252.0f / 255.0f, 244.0f / 255.0f,
                                 151.0f / 255.0f};
inline constexpr RgbF kDayCloudBack{212.0f / 255.0f, 212.0f / 255.0f,
                                    212.0f / 255.0f};
inline constexpr RgbF kDayCloudFront{249.0f / 255.0f, 249.0f / 255.0f,
                                     249.0f / 255.0f};
inline constexpr RgbF kDayRain{48.0f / 255.0f, 179.0f / 255.0f,
                               255.0f / 255.0f};
inline constexpr RgbF kHailCore{220.0f / 255.0f, 243.0f / 255.0f,
                                255.0f / 255.0f};
inline constexpr RgbF kDayFogMist{222.0f / 255.0f, 226.0f / 255.0f,
                                  232.0f / 255.0f};
inline constexpr RgbF kDayExceptional{255.0f / 255.0f, 152.0f / 255.0f, 0.0f};

// Nocturnal palette (subtly cooled moonlit tones)
inline constexpr RgbF kNightCloudBack{124.0f / 255.0f, 143.0f / 255.0f,
                                      168.0f / 255.0f};
inline constexpr RgbF kNightCloudFront{180.0f / 255.0f, 196.0f / 255.0f,
                                       216.0f / 255.0f};
inline constexpr RgbF kNightWind{150.0f / 255.0f, 169.0f / 255.0f,
                                 196.0f / 255.0f};
inline constexpr RgbF kNightFogMist{141.0f / 255.0f, 160.0f / 255.0f,
                                    186.0f / 255.0f};
inline constexpr RgbF kNightRain{40.0f / 255.0f, 155.0f / 255.0f,
                                 230.0f / 255.0f};
inline constexpr RgbF kNightSnowCore{236.0f / 255.0f, 243.0f / 255.0f,
                                     252.0f / 255.0f};
inline constexpr RgbF kNightStar{220.0f / 255.0f, 230.0f / 255.0f,
                                 247.0f / 255.0f};
inline constexpr RgbF kNightExceptional{224.0f / 255.0f, 120.0f / 255.0f, 0.0f};

struct Palette {
  RgbF sun;
  RgbF moon;
  RgbF cloud_back;
  RgbF cloud_front;
  RgbF rain;
  RgbF hail_core;
  RgbF snow_core;
  RgbF snow_stroke;
  RgbF wind;
  RgbF mist;
  RgbF star;
  RgbF exceptional;
};

Palette resolve_palette(bool night) {
  if (!night) {
    return {
        .sun = kDaySun,
        .moon = kMoonColor,
        .cloud_back = kDayCloudBack,
        .cloud_front = kDayCloudFront,
        .rain = kDayRain,
        .hail_core = kHailCore,
        .snow_core = kDayCloudFront,
        .snow_stroke = kDayCloudBack,
        .wind = kDayCloudBack,
        .mist = kDayFogMist,
        .star = kMoonColor,
        .exceptional = kDayExceptional,
    };
  }
  return {
      .sun = kDaySun,
      .moon = kMoonColor,
      .cloud_back = kNightCloudBack,
      .cloud_front = kNightCloudFront,
      .rain = kNightRain,
      .hail_core = kHailCore,
      .snow_core = kNightSnowCore,
      .snow_stroke = kNightCloudBack,
      .wind = kNightWind,
      .mist = kNightFogMist,
      .star = kNightStar,
      .exceptional = kNightExceptional,
  };
}

inline float sd_teardrop(float px, float py, float cx, float cy, float scale) {
  // Slanted ~38 deg down-left teardrop.
  float bx = cx - 0.28f * scale;
  float by = cy + 0.30f * scale;
  float tx = cx + 0.38f * scale;
  float ty = cy - 0.42f * scale;
  return sd_uneven_capsule(px, py, bx, by, tx, ty, 0.50f * scale,
                           0.10f * scale);
}

inline float sd_cloud_back(float px, float py, float ox, float oy) {
  float x = px - ox;
  float y = py - oy;
  float d = sd_circle(x, y, 4.912f, 8.354f, 3.483f);
  d = std::min(d, sd_circle(x, y, 7.351f, 5.360f, 3.490f));
  d = std::min(d, sd_circle(x, y, 11.881f, 8.299f, 3.524f));
  d = std::min(d, sd_box(x, y, 8.3965f, 10.061f, 3.4845f, 1.761f));
  return d;
}

inline float sd_cloud_front(float px, float py, float ox, float oy) {
  float x = px - ox;
  float y = py - oy;
  float d = sd_circle(x, y, 4.834f, 9.750f, 2.154f);
  d = std::min(d, sd_circle(x, y, 6.340f, 7.900f, 2.160f));
  d = std::min(d, sd_circle(x, y, 9.140f, 9.716f, 2.178f));
  d = std::min(d, sd_box(x, y, 6.987f, 10.805f, 2.153f, 1.089f));
  return d;
}

inline float lightning_flash_level(float t) {
  if (t <= 0.0f) return 1.0f;
  float cycle = std::fmod(t, 4.4f);
  auto pulse = [](float x, float center, float width) {
    float z = (x - center) / width;
    return std::exp(-z * z);
  };
  float flash = 0.36f;
  flash = std::max(flash, 0.36f + 0.64f * pulse(cycle, 0.70f, 0.08f));
  flash = std::max(flash, 0.36f + 0.54f * pulse(cycle, 0.96f, 0.07f));
  flash = std::max(flash, 0.36f + 0.48f * pulse(cycle, 2.75f, 0.075f));
  return sdf_clamp01(flash);
}

constexpr Vec2 kLightningVerts[] = {
    {9.925f, 10.936f},  {8.277f, 13.276f},  {9.394f, 13.336f},
    {8.177f, 15.358f},  {11.222f, 12.741f}, {9.886f, 12.741f},
    {10.979f, 11.295f}, {10.700f, 10.798f}, {10.192f, 10.798f},
};

struct RainSpec {
  float base_x;
  float base_y;
  float phase;
  float scale;
};

constexpr RainSpec kRainyDrops[4] = {
    {5.02f, 14.32f, 0.10f, 0.96f},
    {7.70f, 13.66f, 0.62f, 0.90f},
    {8.22f, 15.53f, 0.35f, 0.86f},
    {10.99f, 13.75f, 0.82f, 0.96f},
};

constexpr RainSpec kPouringDrops[6] = {
    {5.02f, 14.32f, 0.05f, 0.96f},  {5.78f, 15.95f, 0.52f, 0.94f},
    {7.70f, 13.66f, 0.30f, 0.90f},  {8.22f, 15.53f, 0.78f, 0.86f},
    {10.45f, 15.80f, 0.44f, 0.90f}, {10.99f, 13.75f, 0.88f, 0.96f},
};

constexpr RainSpec kHailPellets[4] = {
    {4.85f, 13.55f, 0.12f, 0.62f},
    {7.45f, 14.85f, 0.48f, 0.56f},
    {9.20f, 13.35f, 0.76f, 0.60f},
    {11.40f, 14.70f, 0.30f, 0.58f},
};

struct SnowSpec {
  float base_x;
  float base_y;
  float radius;
  float phase;
};

constexpr SnowSpec kSnowFlakes[3] = {
    {4.665f, 13.698f, 0.66f, 0.15f},
    {7.965f, 15.348f, 0.47f, 0.62f},
    {10.604f, 14.359f, 0.66f, 0.40f},
};

inline bool ascii_ieq(char a, char b) {
  if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
  if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
  if (a == '_') a = '-';
  if (b == '_') b = '-';
  return a == b;
}

inline bool match_condition_str(std::string_view input,
                                std::string_view target) {
  if (input.size() != target.size()) return false;
  for (size_t i = 0; i < input.size(); ++i) {
    if (!ascii_ieq(input[i], target[i])) return false;
  }
  return true;
}

inline std::string_view trim_ascii(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' ||
                        s.front() == '\r' || s.front() == '\n')) {
    s.remove_prefix(1);
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' ||
                        s.back() == '\r' || s.back() == '\n')) {
    s.remove_suffix(1);
  }
  return s;
}

}  // namespace

ParsedWeatherCondition parse_weather_condition_detail(std::string_view state) {
  state = trim_ascii(state);
  if (state.empty()) return {};

  struct Entry {
    std::string_view name;
    WeatherCondition condition;
    bool force_night;
  };
  static constexpr Entry kEntries[] = {
      {"clear-night", WeatherCondition::CLEAR_NIGHT, true},
      {"cloudy", WeatherCondition::CLOUDY, false},
      {"exceptional", WeatherCondition::EXCEPTIONAL, false},
      {"fog", WeatherCondition::FOG, false},
      {"hail", WeatherCondition::HAIL, false},
      {"lightning", WeatherCondition::LIGHTNING, false},
      {"lightning-rainy", WeatherCondition::LIGHTNING_RAINY, false},
      {"partlycloudy", WeatherCondition::PARTLYCLOUDY, false},
      {"partly-cloudy", WeatherCondition::PARTLYCLOUDY, false},
      {"partlycloudy-night", WeatherCondition::PARTLYCLOUDY, true},
      {"partly-cloudy-night", WeatherCondition::PARTLYCLOUDY, true},
      {"pouring", WeatherCondition::POURING, false},
      {"rainy", WeatherCondition::RAINY, false},
      {"snowy", WeatherCondition::SNOWY, false},
      {"snowy-rainy", WeatherCondition::SNOWY_RAINY, false},
      {"sunny", WeatherCondition::SUNNY, false},
      {"clear", WeatherCondition::SUNNY, false},
      {"windy", WeatherCondition::WINDY, false},
      {"windy-variant", WeatherCondition::WINDY_VARIANT, false},
  };
  for (const auto& entry : kEntries) {
    if (match_condition_str(state, entry.name)) {
      return {.condition = entry.condition, .force_night = entry.force_night};
    }
  }
  return {};
}

WeatherCondition parse_weather_condition(std::string_view state) {
  return parse_weather_condition_detail(state).condition;
}

bool WeatherElement::is_active() {
  return condition_ != WeatherCondition::NONE;
}

void WeatherElement::on_show() {
  start_time_ = millis();
  Element::on_show();
}

void WeatherElement::draw(display::Display& display,
                          const display::Rect& bounds,
                          const FrameContext& ctx) {
  if (condition_ == WeatherCondition::NONE || bounds.w <= 0 || bounds.h <= 0) {
    return;
  }
  ScopedDisplayClip clip(display, bounds);
  if (clip.is_empty()) return;

  const int side = std::min(bounds.w, bounds.h);
  const float size = static_cast<float>(side);
  const float origin_x = static_cast<float>(bounds.x) +
                         (static_cast<float>(bounds.w) - size) * 0.5f;
  const float origin_y = static_cast<float>(bounds.y) +
                         (static_cast<float>(bounds.h) - size) * 0.5f;
  const float scale_to_svg = kSvgSize / size;
  const float aa = scale_to_svg;

  const bool night = night_ || condition_forces_night_ ||
                     condition_ == WeatherCondition::CLEAR_NIGHT;
  const WeatherCondition effective_cond =
      (condition_ == WeatherCondition::SUNNY && night)
          ? WeatherCondition::CLEAR_NIGHT
          : condition_;
  const Palette pal = resolve_palette(night);

  const float elapsed_s =
      static_cast<float>(elapsed_ms(ctx.frame_time, start_time_)) / 1000.0f;
  const float t = elapsed_s * speed_;

  // Precompute frame-level animation parameters.
  float cloud_back_dx = 0.0f;
  float cloud_back_dy = 0.0f;
  float cloud_front_dx = 0.0f;
  float cloud_front_dy = 0.0f;
  if (t > 0.0f) {
    switch (effective_cond) {
      case WeatherCondition::FOG:
        cloud_back_dx = 0.35f * std::sin(t * 0.7f);
        cloud_front_dx = -0.45f * std::sin(t * 0.7f + 0.6f);
        break;
      case WeatherCondition::POURING:
        cloud_back_dx = 0.35f * std::sin(t * 1.1f);
        cloud_back_dy = 0.22f * std::sin(t * 2.2f);
        cloud_front_dx = 0.45f * std::sin(t * 1.1f + 0.9f);
        cloud_front_dy = 0.25f * std::sin(t * 2.2f + 0.5f);
        break;
      case WeatherCondition::RAINY:
      case WeatherCondition::HAIL:
      case WeatherCondition::LIGHTNING_RAINY:
        cloud_back_dx = 0.30f * std::sin(t * 0.9f);
        cloud_back_dy = 0.18f * std::sin(t * 1.8f);
        cloud_front_dx = 0.40f * std::sin(t * 0.9f + 0.8f);
        cloud_front_dy = 0.20f * std::sin(t * 1.8f + 0.4f);
        break;
      case WeatherCondition::WINDY_VARIANT:
        cloud_back_dx = 0.38f + 0.45f * std::sin(t * 1.6f);
        cloud_front_dx = 0.50f + 0.55f * std::sin(t * 1.6f + 0.7f);
        break;
      default:
        cloud_back_dx = 0.42f * std::sin(t * 0.85f);
        cloud_front_dx = 0.56f * std::sin(t * 0.85f + 1.1f);
        break;
    }
  }
  if (effective_cond == WeatherCondition::FOG) {
    cloud_back_dy -= 1.15f;
    cloud_front_dy -= 1.15f;
  }

  const float flash = (effective_cond == WeatherCondition::LIGHTNING ||
                       effective_cond == WeatherCondition::LIGHTNING_RAINY)
                          ? lightning_flash_level(t)
                          : 0.0f;
  const float cloud_flash_glow =
      t > 0.0f ? std::max(0.0f, (flash - 0.55f) / 0.45f) * 0.35f : 0.0f;

  // Tight pixel scan box matching the centered square clipped to bounds.
  const int px_min =
      std::max<int>(bounds.x, static_cast<int>(std::floor(origin_x)) - 1);
  const int px_max = std::min<int>(
      bounds.x2(), static_cast<int>(std::ceil(origin_x + size)) + 1);
  const int py_min =
      std::max<int>(bounds.y, static_cast<int>(std::floor(origin_y)) - 1);
  const int py_max = std::min<int>(
      bounds.y2(), static_cast<int>(std::ceil(origin_y + size)) + 1);

  for (int py = py_min; py < py_max; ++py) {
    const float sy = (static_cast<float>(py) + 0.5f - origin_y) * scale_to_svg;
    for (int px = px_min; px < px_max; ++px) {
      const float sx =
          (static_cast<float>(px) + 0.5f - origin_x) * scale_to_svg;

      float cr = 0.0f;
      float cg = 0.0f;
      float cb = 0.0f;
      float ca = 0.0f;

      switch (effective_cond) {
        case WeatherCondition::SUNNY: {
          const float pulse = t > 0.0f ? 0.16f * std::sin(t * 1.4f) : 0.0f;
          const float r = 5.995f + pulse;
          const float d = sd_circle(sx, sy, 8.398f, 8.403f, r);
          if (t > 0.0f && d > 0.0f && d < 1.5f) {
            const float halo =
                (1.0f - d / 1.5f) * (0.18f + 0.08f * std::sin(t * 1.4f));
            blend_over(cr, cg, cb, ca, pal.sun, halo);
          }
          blend_over(cr, cg, cb, ca, pal.sun, sdf_aa_coverage(d, aa));
          break;
        }

        case WeatherCondition::CLEAR_NIGHT: {
          const float tilt = t > 0.0f ? 0.065f * std::sin(t * 1.05f) : 0.0f;
          const float bob = t > 0.0f ? 0.18f * std::sin(t * 0.9f) : 0.0f;
          const float d = sd_crescent(sx, sy, 8.263f, 8.551f + bob, 5.954f,
                                      2.408f, -2.409f, 5.954f, tilt);
          if (t > 0.0f && d > 0.0f && d < 1.3f) {
            const float halo =
                (1.0f - d / 1.3f) * (0.14f + 0.05f * std::sin(t * 1.1f));
            blend_over(cr, cg, cb, ca, pal.moon, halo);
          }
          blend_over(cr, cg, cb, ca, pal.moon, sdf_aa_coverage(d, aa));
          // Subtle twinkling stars inside the upper-right crescent opening.
          constexpr float kStars[3][3] = {
              {11.7f, 4.1f, 0.0f},
              {13.9f, 6.3f, 2.1f},
              {10.5f, 6.7f, 4.2f},
          };
          for (int i = 0; i < 3; ++i) {
            const float tw =
                t > 0.0f ? 0.45f + 0.45f * std::sin(t * 2.1f + kStars[i][2])
                         : 0.55f;
            const float sr = 0.46f + 0.10f * tw;
            const float ds = sd_diamond(sx, sy, kStars[i][0], kStars[i][1], sr);
            blend_over(cr, cg, cb, ca, pal.star, sdf_aa_coverage(ds, aa) * tw);
          }
          break;
        }

        case WeatherCondition::PARTLYCLOUDY: {
          const float cel_bob = t > 0.0f ? 0.18f * std::sin(t * 1.2f) : 0.0f;
          if (night) {
            const float dm = sd_crescent(sx, sy, 11.75f, 4.45f + cel_bob, 3.55f,
                                         -1.65f, 1.15f, 3.05f, 0.0f);
            blend_over(cr, cg, cb, ca, pal.moon, sdf_aa_coverage(dm, aa));
            const float tw =
                t > 0.0f ? 0.45f + 0.45f * std::sin(t * 2.0f + 1.0f) : 0.65f;
            const float ds = sd_diamond(sx, sy, 3.0f, 2.9f, 0.48f);
            blend_over(cr, cg, cb, ca, pal.star, sdf_aa_coverage(ds, aa) * tw);
          } else {
            const float r =
                3.484f + (t > 0.0f ? 0.12f * std::sin(t * 1.4f) : 0.0f);
            const float d_sun = sd_circle(sx, sy, 11.497f, 4.211f + cel_bob, r);
            blend_over(cr, cg, cb, ca, pal.sun, sdf_aa_coverage(d_sun, aa));
          }
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));
          break;
        }

        case WeatherCondition::CLOUDY: {
          if (night) {
            constexpr float kCloudStars[2][3] = {
                {12.9f, 2.6f, 0.4f},
                {3.5f, 2.9f, 2.7f},
            };
            for (int i = 0; i < 2; ++i) {
              const float tw =
                  t > 0.0f
                      ? 0.40f + 0.45f * std::sin(t * 1.9f + kCloudStars[i][2])
                      : 0.60f;
              const float ds = sd_diamond(sx, sy, kCloudStars[i][0],
                                          kCloudStars[i][1], 0.46f);
              blend_over(cr, cg, cb, ca, pal.star,
                         sdf_aa_coverage(ds, aa) * tw);
            }
          }
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));
          break;
        }

        case WeatherCondition::FOG: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));

          // Three distinct rounded horizontal mist bars beneath the cloud.
          struct MistBar {
            float cx;
            float cy;
            float hx;
            float dir;
            float phase;
          };
          constexpr MistBar kMist[3] = {
              {8.3f, 11.9f, 4.9f, 1.0f, 0.0f},
              {7.6f, 13.7f, 4.1f, -1.0f, 1.9f},
              {9.0f, 15.5f, 4.7f, 1.0f, 3.6f},
          };
          for (int i = 0; i < 3; ++i) {
            const float dx = t > 0.0f ? kMist[i].dir * 0.65f *
                                            std::sin(t * 0.9f + kMist[i].phase)
                                      : 0.0f;
            const float alpha_mod =
                t > 0.0f ? 0.72f + 0.22f * std::sin(t * 1.1f + kMist[i].phase)
                         : 0.85f;
            const float dm =
                sd_rounded_box(sx, sy, kMist[i].cx + dx, kMist[i].cy,
                               kMist[i].hx, 0.46f, 0.44f);
            const RgbF col = (i == 1) ? pal.cloud_front : pal.mist;
            blend_over(cr, cg, cb, ca, col,
                       sdf_aa_coverage(dm, aa) * alpha_mod);
          }
          break;
        }

        case WeatherCondition::RAINY:
        case WeatherCondition::POURING:
        case WeatherCondition::LIGHTNING_RAINY: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          const RgbF front_col =
              (cloud_flash_glow > 0.0f)
                  ? mix_rgb(pal.cloud_front, pal.sun, cloud_flash_glow)
                  : pal.cloud_front;
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, front_col, sdf_aa_coverage(df, aa));

          const bool pouring = (effective_cond == WeatherCondition::POURING);
          const RainSpec* drops = pouring ? kPouringDrops : kRainyDrops;
          const int drop_count = pouring ? 6 : 4;
          const float fall_speed = pouring ? 1.05f : 0.72f;
          for (int i = 0; i < drop_count; ++i) {
            float dx = drops[i].base_x;
            float dy = drops[i].base_y;
            float fade = 1.0f;
            if (t > 0.0f) {
              const float prog =
                  std::fmod(drops[i].phase + t * fall_speed, 1.0f);
              // Glide down-left along the drop angle across a 4.4 SVG span.
              const float travel = (prog - 0.5f) * 4.2f;
              dx = drops[i].base_x - 0.58f * travel;
              dy = 14.0f + 0.82f * travel;
              fade = sdf_smoothstep(0.0f, 0.22f, prog) *
                     sdf_smoothstep(1.0f, 0.72f, prog);
            }
            const float dd = sd_teardrop(sx, sy, dx, dy, drops[i].scale);
            blend_over(cr, cg, cb, ca, pal.rain,
                       sdf_aa_coverage(dd, aa) * fade);
          }

          if (effective_cond == WeatherCondition::LIGHTNING_RAINY) {
            const float dl = sd_polygon(sx, sy, kLightningVerts, 9);
            if (flash > 0.75f && dl > 0.0f && dl < 0.9f) {
              const float glow = (1.0f - dl / 0.9f) * (flash - 0.75f) * 1.4f;
              blend_over(cr, cg, cb, ca, pal.sun, glow);
            }
            blend_over(cr, cg, cb, ca, pal.sun,
                       sdf_aa_coverage(dl, aa) * flash);
          }
          break;
        }

        case WeatherCondition::HAIL: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));

          // Crisp rounded icy hailstones with bright core and blue rim.
          for (int i = 0; i < 4; ++i) {
            float dx = kHailPellets[i].base_x;
            float dy = kHailPellets[i].base_y;
            float fade = 1.0f;
            if (t > 0.0f) {
              const float prog =
                  std::fmod(kHailPellets[i].phase + t * 0.95f, 1.0f);
              const float travel = (prog - 0.5f) * 4.3f;
              dx = kHailPellets[i].base_x - 0.22f * travel;
              dy = 14.0f + travel;
              fade = sdf_smoothstep(0.0f, 0.18f, prog) *
                     sdf_smoothstep(1.0f, 0.78f, prog);
            }
            const float outer_r = kHailPellets[i].scale * 1.25f;
            const float dh = sd_circle(sx, sy, dx, dy, outer_r);
            const float dc =
                sd_circle(sx, sy, dx - 0.12f, dy - 0.12f, outer_r * 0.52f);
            blend_over(cr, cg, cb, ca, pal.rain,
                       sdf_aa_coverage(dh, aa) * fade);
            blend_over(cr, cg, cb, ca, pal.hail_core,
                       sdf_aa_coverage(dc, aa) * fade);
          }
          break;
        }

        case WeatherCondition::SNOWY: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));

          for (int i = 0; i < 3; ++i) {
            float fx = kSnowFlakes[i].base_x;
            float fy = kSnowFlakes[i].base_y;
            float fade = 1.0f;
            if (t > 0.0f) {
              const float prog =
                  std::fmod(kSnowFlakes[i].phase + t * 0.36f, 1.0f);
              fx = kSnowFlakes[i].base_x +
                   0.55f *
                       std::sin(prog * kTwoPi + static_cast<float>(i) * 1.7f);
              fy = 12.1f + prog * 4.3f;
              fade = sdf_smoothstep(0.0f, 0.22f, prog) *
                     sdf_smoothstep(1.0f, 0.72f, prog);
            }
            const float r = kSnowFlakes[i].radius;
            const float d_outer = sd_circle(sx, sy, fx, fy, r + 0.42f);
            const float d_inner = sd_circle(sx, sy, fx, fy, r);
            blend_over(cr, cg, cb, ca, pal.snow_stroke,
                       sdf_aa_coverage(d_outer, aa) * fade);
            blend_over(cr, cg, cb, ca, pal.snow_core,
                       sdf_aa_coverage(d_inner, aa) * fade);
          }
          break;
        }

        case WeatherCondition::SNOWY_RAINY: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));

          // Mixed precipitation: 2 blue raindrops + 2 outlined snowflakes.
          constexpr RainSpec kMixedDrops[2] = {
              {4.95f, 14.30f, 0.12f, 0.94f},
              {9.85f, 13.85f, 0.65f, 0.92f},
          };
          for (int i = 0; i < 2; ++i) {
            float dx = kMixedDrops[i].base_x;
            float dy = kMixedDrops[i].base_y;
            float fade = 1.0f;
            if (t > 0.0f) {
              const float prog =
                  std::fmod(kMixedDrops[i].phase + t * 0.72f, 1.0f);
              const float travel = (prog - 0.5f) * 4.0f;
              dx = kMixedDrops[i].base_x - 0.55f * travel;
              dy = 14.0f + 0.80f * travel;
              fade = sdf_smoothstep(0.0f, 0.20f, prog) *
                     sdf_smoothstep(1.0f, 0.74f, prog);
            }
            const float dd = sd_teardrop(sx, sy, dx, dy, kMixedDrops[i].scale);
            blend_over(cr, cg, cb, ca, pal.rain,
                       sdf_aa_coverage(dd, aa) * fade);
          }

          constexpr SnowSpec kMixedFlakes[2] = {
              {7.65f, 15.10f, 0.60f, 0.35f},
              {11.75f, 14.40f, 0.62f, 0.82f},
          };
          for (int i = 0; i < 2; ++i) {
            float fx = kMixedFlakes[i].base_x;
            float fy = kMixedFlakes[i].base_y;
            float fade = 1.0f;
            if (t > 0.0f) {
              const float prog =
                  std::fmod(kMixedFlakes[i].phase + t * 0.38f, 1.0f);
              fx = kMixedFlakes[i].base_x +
                   0.48f *
                       std::sin(prog * kTwoPi + static_cast<float>(i) * 2.1f);
              fy = 12.2f + prog * 4.1f;
              fade = sdf_smoothstep(0.0f, 0.22f, prog) *
                     sdf_smoothstep(1.0f, 0.72f, prog);
            }
            const float r = kMixedFlakes[i].radius;
            const float d_outer = sd_circle(sx, sy, fx, fy, r + 0.40f);
            const float d_inner = sd_circle(sx, sy, fx, fy, r);
            blend_over(cr, cg, cb, ca, pal.snow_stroke,
                       sdf_aa_coverage(d_outer, aa) * fade);
            blend_over(cr, cg, cb, ca, pal.snow_core,
                       sdf_aa_coverage(d_inner, aa) * fade);
          }
          break;
        }

        case WeatherCondition::LIGHTNING: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          const RgbF front_col =
              (cloud_flash_glow > 0.0f)
                  ? mix_rgb(pal.cloud_front, pal.sun, cloud_flash_glow)
                  : pal.cloud_front;
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, front_col, sdf_aa_coverage(df, aa));

          const float dl = sd_polygon(sx, sy, kLightningVerts, 9);
          if (flash > 0.75f && dl > 0.0f && dl < 0.9f) {
            const float glow = (1.0f - dl / 0.9f) * (flash - 0.75f) * 1.4f;
            blend_over(cr, cg, cb, ca, pal.sun, glow);
          }
          blend_over(cr, cg, cb, ca, pal.sun, sdf_aa_coverage(dl, aa) * flash);
          break;
        }

        case WeatherCondition::WINDY: {
          if (night) {
            const float tw =
                t > 0.0f ? 0.45f + 0.45f * std::sin(t * 2.0f) : 0.65f;
            const float ds = sd_diamond(sx, sy, 3.2f, 2.7f, 0.48f);
            blend_over(cr, cg, cb, ca, pal.star, sdf_aa_coverage(ds, aa) * tw);
          }
          // Standalone 3 flowing wind ribbons with curled tips (no clouds).
          struct RibbonSpec {
            float x0;
            float x1;
            float y;
            float amp;
            float phase_off;
            float curl_y;
            float curl_a0;
            float curl_a1;
            bool highlight;
          };
          constexpr RibbonSpec kRibbons[3] = {
              {2.3f, 11.9f, 5.2f, 0.35f, 0.0f, -1.30f, -2.10f, 1.5708f, false},
              {2.9f, 14.3f, 8.8f, -0.35f, 1.3f, 0.0f, 0.0f, 0.0f, true},
              {2.1f, 11.4f, 12.6f, 0.35f, 2.6f, 1.30f, -1.5708f, 2.10f, false},
          };
          for (int i = 0; i < 3; ++i) {
            const float phase = t > 0.0f ? -t * 3.2f + kRibbons[i].phase_off
                                         : kRibbons[i].phase_off;
            float d = sd_sine_wave(sx, sy, kRibbons[i].x0, kRibbons[i].x1,
                                   kRibbons[i].y, kRibbons[i].amp, phase, 0.48f,
                                   i == 1);
            if (i != 1) {
              const float tip_y =
                  kRibbons[i].y + kRibbons[i].amp * std::sin(kTwoPi + phase);
              d = std::min(
                  d, sd_arc(sx, sy, kRibbons[i].x1, tip_y + kRibbons[i].curl_y,
                            1.30f, kRibbons[i].curl_a0, kRibbons[i].curl_a1,
                            0.48f));
            }
            float gust = 1.0f;
            if (t > 0.0f) {
              const float wave_x =
                  std::fmod(t * 9.0f + static_cast<float>(i) * 4.0f, 17.0f);
              const float dist_g = std::abs(sx - wave_x);
              gust = 0.72f + 0.28f * std::exp(-(dist_g * dist_g) / 9.0f);
            }
            const RgbF col = kRibbons[i].highlight ? pal.cloud_front : pal.wind;
            blend_over(cr, cg, cb, ca, col, sdf_aa_coverage(d, aa) * gust);
          }
          break;
        }

        case WeatherCondition::WINDY_VARIANT: {
          const float db = sd_cloud_back(sx, sy, cloud_back_dx, cloud_back_dy);
          const float df =
              sd_cloud_front(sx, sy, cloud_front_dx, cloud_front_dy);
          blend_over(cr, cg, cb, ca, pal.cloud_back, sdf_aa_coverage(db, aa));
          blend_over(cr, cg, cb, ca, pal.cloud_front, sdf_aa_coverage(df, aa));

          for (int i = 0; i < 2; ++i) {
            const float x0 = i == 0 ? 4.4f : 7.8f;
            const float x1 = i == 0 ? 10.6f : 14.0f;
            const float ym = i == 0 ? 13.7f : 15.2f;
            const float phase = t > 0.0f
                                    ? -t * 3.4f + static_cast<float>(i) * 1.6f
                                    : static_cast<float>(i) * 1.6f;
            const float d =
                sd_sine_wave(sx, sy, x0, x1, ym, 0.34f, phase, 0.44f);
            float gust = 1.0f;
            if (t > 0.0f) {
              const float wave_x =
                  4.0f +
                  std::fmod(t * 8.0f + static_cast<float>(i) * 4.5f, 11.0f);
              const float dist_g = std::abs(sx - wave_x);
              gust = 0.72f + 0.28f * std::exp(-(dist_g * dist_g) / 6.0f);
            }
            blend_over(cr, cg, cb, ca, pal.wind, sdf_aa_coverage(d, aa) * gust);
          }
          break;
        }

        case WeatherCondition::EXCEPTIONAL: {
          const float pulse =
              t > 0.0f ? 0.5f + 0.5f * std::sin(t * 2.6f) : 0.0f;
          const float dt =
              sd_triangle(sx, sy, {8.5f, 3.0f}, {14.2f, 13.4f}, {2.8f, 13.4f}) -
              0.92f;
          if (t > 0.0f && dt > 0.0f && dt < 1.3f) {
            const float halo = (1.0f - dt / 1.3f) * (0.14f + 0.14f * pulse);
            blend_over(cr, cg, cb, ca, pal.sun, halo);
          }
          const RgbF tri_col = mix_rgb(pal.exceptional, pal.sun, 0.25f * pulse);
          blend_over(cr, cg, cb, ca, tri_col, sdf_aa_coverage(dt, aa));

          // Bold exclamation mark inside warning triangle.
          const float d_stem =
              sd_segment(sx, sy, 8.5f, 6.2f, 8.5f, 9.6f) - 0.72f;
          const float d_dot = sd_circle(sx, sy, 8.5f, 11.7f, 0.76f);
          const float d_bang = std::min(d_stem, d_dot);
          blend_over(cr, cg, cb, ca, kDayCloudFront,
                     sdf_aa_coverage(d_bang, aa));
          break;
        }

        case WeatherCondition::NONE:
          break;
      }

      if (ca > 0.004f) {
        const uint8_t r8 = static_cast<uint8_t>(
            std::clamp(std::lround(cr * 255.0f), 0L, 255L));
        const uint8_t g8 = static_cast<uint8_t>(
            std::clamp(std::lround(cg * 255.0f), 0L, 255L));
        const uint8_t b8 = static_cast<uint8_t>(
            std::clamp(std::lround(cb * 255.0f), 0L, 255L));
        display.draw_pixel_at(px, py, Color(r8, g8, b8, 0));
      }
    }
  }
}

}  // namespace esphome::elements
