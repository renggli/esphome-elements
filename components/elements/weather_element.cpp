#include "weather_element.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "esphome/core/hal.h"

namespace esphome::elements {

namespace {

// Weather icon geometry, 17x17 viewBox paths, and base colors are adapted from
// Lovelace Weather Icons by Sergio Cinos (MIT License):
// https://github.com/scinos/lovelace-weather-icons

inline constexpr float kSvgSize = 17.0f;
inline constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

// Day palette
inline constexpr ColorF kDaySun{253.0f / 255.0f, 217.0f / 255.0f,
                                60.0f / 255.0f};
inline constexpr ColorF kMoonColor{252.0f / 255.0f, 244.0f / 255.0f,
                                   151.0f / 255.0f};
inline constexpr ColorF kDayCloudBack{212.0f / 255.0f, 212.0f / 255.0f,
                                      212.0f / 255.0f};
inline constexpr ColorF kDayCloudFront{249.0f / 255.0f, 249.0f / 255.0f,
                                       249.0f / 255.0f};
inline constexpr ColorF kDayRain{48.0f / 255.0f, 179.0f / 255.0f,
                                 255.0f / 255.0f};
inline constexpr ColorF kHailCore{220.0f / 255.0f, 243.0f / 255.0f,
                                  255.0f / 255.0f};
inline constexpr ColorF kDayFogMist{222.0f / 255.0f, 226.0f / 255.0f,
                                    232.0f / 255.0f};
inline constexpr ColorF kDayExceptional{255.0f / 255.0f, 152.0f / 255.0f, 0.0f};

// Nocturnal palette (subtly cooled moonlit tones)
inline constexpr ColorF kNightCloudBack{124.0f / 255.0f, 143.0f / 255.0f,
                                        168.0f / 255.0f};
inline constexpr ColorF kNightCloudFront{180.0f / 255.0f, 196.0f / 255.0f,
                                         216.0f / 255.0f};
inline constexpr ColorF kNightWind{150.0f / 255.0f, 169.0f / 255.0f,
                                   196.0f / 255.0f};
inline constexpr ColorF kNightFogMist{141.0f / 255.0f, 160.0f / 255.0f,
                                      186.0f / 255.0f};
inline constexpr ColorF kNightRain{40.0f / 255.0f, 155.0f / 255.0f,
                                   230.0f / 255.0f};
inline constexpr ColorF kNightSnowCore{236.0f / 255.0f, 243.0f / 255.0f,
                                       252.0f / 255.0f};
inline constexpr ColorF kNightStar{220.0f / 255.0f, 230.0f / 255.0f,
                                   247.0f / 255.0f};
inline constexpr ColorF kNightExceptional{224.0f / 255.0f, 120.0f / 255.0f,
                                          0.0f};

struct Palette {
  ColorF sun;
  ColorF moon;
  ColorF cloud_back;
  ColorF cloud_front;
  ColorF rain;
  ColorF hail_core;
  ColorF snow_core;
  ColorF snow_stroke;
  ColorF wind;
  ColorF mist;
  ColorF star;
  ColorF exceptional;
};

/// CSG signed distance (`max(outer, -inner)`) to a circle of radius `r` at
/// `(cx, cy)` using precomputed `(cos_t, sin_t)` rotation and a circular
/// cutout of radius `cut_r` at local offset `(cut_dx, cut_dy)`.
inline float sd_crescent_trig(float px, float py, float cx, float cy, float r,
                              float cut_dx, float cut_dy, float cut_r,
                              float cos_t, float sin_t) {
  const float lx = px - cx;
  const float ly = py - cy;
  float rx = lx;
  float ry = ly;
  if (sin_t != 0.0f || cos_t != 1.0f) {
    rx = lx * cos_t + ly * sin_t;
    ry = -lx * sin_t + ly * cos_t;
  }
  const float outer = sd_circle(rx, ry, 0.0f, 0.0f, r);
  const float inner = sd_circle(rx, ry, cut_dx, cut_dy, cut_r);
  return std::max(outer, -inner);
}

/// Signed distance to a 45-degree rotated square (diamond) centered at
/// `(cx, cy)` with vertex half-diagonal `r`.
inline float sd_diamond(float px, float py, float cx, float cy, float r) {
  constexpr float kInvSqrt2 = 0.70710678f;
  const float dx = std::abs(px - cx);
  const float dy = std::abs(py - cy);
  return (dx + dy - r) * kInvSqrt2;
}

/// Precomputed stroked single-cycle polyline sine wave for fast repeated
/// queries.
struct PreparedSineWave {
  static constexpr int kSamples = 14;
  float x0 = 0.0f;
  float inv_span = 1.0f;
  float half_width = 0.0f;
  bool taper_end = true;
  float px[kSamples + 1]{};
  float py[kSamples + 1]{};
  float dx[kSamples]{};
  float dy[kSamples]{};
  float inv_len_sq[kSamples]{};
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
};

/// Precomputes polyline vertices, segment inverse lengths, and AABB for a
/// stroked sine wave across `[x0, x1]`.
inline PreparedSineWave prepare_sine_wave(float x0, float x1, float y_mid,
                                          float amp, float phase,
                                          float half_width,
                                          bool taper_end = true) {
  constexpr float kCosStep = 0.90096887f;  // cos(2*pi/14)
  constexpr float kSinStep = 0.43388374f;  // sin(2*pi/14)
  PreparedSineWave wave{};
  const float span = std::max(0.001f, x1 - x0);
  const float dx_step = span / static_cast<float>(PreparedSineWave::kSamples);
  wave.x0 = x0;
  wave.inv_span = 1.0f / span;
  wave.half_width = half_width;
  wave.taper_end = taper_end;

  float s = std::sin(phase);
  float c = std::cos(phase);
  wave.px[0] = x0;
  wave.py[0] = y_mid + amp * s;
  float min_y = wave.py[0];
  float max_y = wave.py[0];
  for (int i = 1; i <= PreparedSineWave::kSamples; ++i) {
    const float s_next = s * kCosStep + c * kSinStep;
    const float c_next = c * kCosStep - s * kSinStep;
    s = s_next;
    c = c_next;
    const float nx = x0 + dx_step * static_cast<float>(i);
    const float ny = y_mid + amp * s;
    wave.px[i] = nx;
    wave.py[i] = ny;
    min_y = std::min(min_y, ny);
    max_y = std::max(max_y, ny);
    const int seg = i - 1;
    const float bx = nx - wave.px[seg];
    const float by = ny - wave.py[seg];
    wave.dx[seg] = bx;
    wave.dy[seg] = by;
    const float denom = bx * bx + by * by;
    wave.inv_len_sq[seg] = denom > 1e-6f ? (1.0f / denom) : 0.0f;
  }
  wave.min_x = x0 - half_width;
  wave.max_x = x0 + span + half_width;
  wave.min_y = min_y - half_width;
  wave.max_y = max_y + half_width;
  return wave;
}

/// Evaluates signed distance from `(px, py)` to a `PreparedSineWave`.
inline float sd_prepared_sine_wave(float px, float py,
                                   const PreparedSineWave& wave) {
  float best_sq = 1e18f;
  for (int i = 0; i < PreparedSineWave::kSamples; ++i) {
    const float pax = px - wave.px[i];
    const float pay = py - wave.py[i];
    const float bax = wave.dx[i];
    const float bay = wave.dy[i];
    const float h =
        std::clamp((pax * bax + pay * bay) * wave.inv_len_sq[i], 0.0f, 1.0f);
    const float rx = pax - bax * h;
    const float ry = pay - bay * h;
    best_sq = std::min(best_sq, rx * rx + ry * ry);
  }
  const float u_px = sdf_clamp01((px - wave.x0) * wave.inv_span);
  const float end_taper =
      wave.taper_end ? sdf_smoothstep(1.0f, 0.82f, u_px) : 1.0f;
  const float taper = sdf_smoothstep(0.0f, 0.18f, u_px) * end_taper;
  const float w = wave.half_width * (0.35f + 0.65f * taper);
  return std::sqrt(best_sq) - w;
}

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

inline bool in_aabb(float x, float y, float min_x, float max_x, float min_y,
                    float max_y, float pad) {
  return x >= min_x - pad && x <= max_x + pad && y >= min_y - pad &&
         y <= max_y + pad;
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

inline void prepare_rain_capsule(const RainSpec& spec, float t,
                                 float fall_speed, float travel_span,
                                 float x_slope, float y_slope,
                                 PreparedUnevenCapsule& out_cap,
                                 float& out_fade) {
  float dx = spec.base_x;
  float dy = spec.base_y;
  float fade = 1.0f;
  if (t > 0.0f) {
    const float prog = std::fmod(spec.phase + t * fall_speed, 1.0f);
    const float travel = (prog - 0.5f) * travel_span;
    dx = spec.base_x - x_slope * travel;
    dy = 14.0f + y_slope * travel;
    fade =
        sdf_smoothstep(0.0f, 0.22f, prog) * sdf_smoothstep(1.0f, 0.72f, prog);
  }
  const float bx = dx - 0.28f * spec.scale;
  const float by = dy + 0.30f * spec.scale;
  const float tx = dx + 0.38f * spec.scale;
  const float ty = dy - 0.42f * spec.scale;
  out_cap = prepare_uneven_capsule(bx, by, tx, ty, 0.50f * spec.scale,
                                   0.10f * spec.scale);
  out_fade = fade;
}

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

int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2 ? 1 : 0;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy =
      (153 * (static_cast<int64_t>(m) + (m > 2 ? -3 : 9)) + 2) / 5 +
      static_cast<int64_t>(d) - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

bool parse_digits(std::string_view s, size_t pos, size_t len, int& out) {
  if (pos + len > s.size()) return false;
  int val = 0;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char ch = static_cast<unsigned char>(s[pos + i]);
    if (ch < '0' || ch > '9') return false;
    val = val * 10 + (ch - '0');
  }
  out = val;
  return true;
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

int64_t parse_iso8601_utc(std::string_view iso) {
  // Minimum: "YYYY-MM-DDTHH:MM:SS" (19 chars)
  if (iso.size() < 19) return 0;
  if ((iso[4] != '-') || (iso[7] != '-') ||
      (iso[10] != 'T' && iso[10] != 't' && iso[10] != ' ') ||
      (iso[13] != ':') || (iso[16] != ':')) {
    return 0;
  }

  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  if (!parse_digits(iso, 0, 4, year) || !parse_digits(iso, 5, 2, month) ||
      !parse_digits(iso, 8, 2, day) || !parse_digits(iso, 11, 2, hour) ||
      !parse_digits(iso, 14, 2, minute) || !parse_digits(iso, 17, 2, second)) {
    return 0;
  }
  if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 ||
      minute > 59 || second > 60) {
    return 0;
  }

  size_t pos = 19;
  if (pos < iso.size() && (iso[pos] == '.' || iso[pos] == ',')) {
    ++pos;
    while (pos < iso.size() &&
           std::isdigit(static_cast<unsigned char>(iso[pos]))) {
      ++pos;
    }
  }

  int64_t tz_offset_sec = 0;
  if (pos < iso.size()) {
    if (iso[pos] == 'Z' || iso[pos] == 'z') {
      tz_offset_sec = 0;
    } else if (iso[pos] == '+' || iso[pos] == '-') {
      const int64_t sign = (iso[pos] == '-') ? -1 : 1;
      ++pos;
      int tz_h = 0, tz_m = 0;
      if (!parse_digits(iso, pos, 2, tz_h)) return 0;
      pos += 2;
      if (pos < iso.size() && iso[pos] == ':') ++pos;
      if (pos + 2 <= iso.size()) {
        if (!parse_digits(iso, pos, 2, tz_m)) return 0;
      }
      if (tz_h > 23 || tz_m > 59) return 0;
      tz_offset_sec = sign * (static_cast<int64_t>(tz_h) * 3600 +
                              static_cast<int64_t>(tz_m) * 60);
    }
  }

  const int64_t days = days_from_civil(year, static_cast<unsigned>(month),
                                       static_cast<unsigned>(day));
  const int64_t local_epoch = days * 86400 + static_cast<int64_t>(hour) * 3600 +
                              static_cast<int64_t>(minute) * 60 +
                              static_cast<int64_t>(second);
  return local_epoch - tz_offset_sec;
}

bool is_weather_night_at(int64_t now_epoch, int64_t next_rising,
                         int64_t next_setting, int32_t offset_sec,
                         bool fallback_is_night) {
  if (now_epoch > 0 && next_rising > 0 && next_setting > 0) {
    const int64_t target = now_epoch + static_cast<int64_t>(offset_sec);
    if (next_setting < next_rising) {
      // Currently daytime: night runs from next_setting until next_rising.
      return target >= next_setting && target < next_rising;
    }
    // Currently nighttime: night before next_rising, or after next_setting.
    return target < next_rising || target >= next_setting;
  }
  return fallback_is_night;
}

bool WeatherElement::is_active_self() {
  if (condition_binding_.is_dynamic()) {
    return parse_weather_condition(condition_binding_.eval()) !=
           WeatherCondition::NONE;
  }
  return condition_ != WeatherCondition::NONE;
}

void WeatherElement::on_show() {
  start_time_ = millis();
  last_frame_time_ = start_time_;
  elapsed_ms_accum_ = 0;
  state_cached_ = false;
  Element::on_show();
}

void WeatherElement::refresh_dynamic_state_(uint32_t frame_time) {
  if (condition_binding_.is_dynamic()) {
    const ParsedWeatherCondition parsed =
        parse_weather_condition_detail(condition_binding_.eval());
    condition_ = parsed.condition;
    condition_forces_night_ = parsed.force_night;
  }
  if (night_fn_) {
    night_ = night_fn_();
  }
  state_cache_frame_ = frame_time;
  state_cached_ = true;
}

void WeatherElement::update_state(const FrameContext& ctx) {
  if (ctx.read_only) return;
  Element::update_state(ctx);
  if (condition_binding_.is_dynamic() || night_fn_) {
    refresh_dynamic_state_(ctx.frame_time);
  }
}

void WeatherElement::draw(Canvas& canvas, const Rect<float>& bounds,
                          const FrameContext& ctx) {
  WeatherCondition active_cond = condition_;
  bool forces_night = condition_forces_night_;
  bool active_night = night_;
  const bool has_dynamic = condition_binding_.is_dynamic() || night_fn_;
  if (has_dynamic) {
    if (!state_cached_ || state_cache_frame_ != ctx.frame_time) {
      if (!ctx.read_only) {
        refresh_dynamic_state_(ctx.frame_time);
        active_cond = condition_;
        forces_night = condition_forces_night_;
        active_night = night_;
      } else {
        if (condition_binding_.is_dynamic()) {
          const ParsedWeatherCondition parsed =
              parse_weather_condition_detail(condition_binding_.eval());
          active_cond = parsed.condition;
          forces_night = parsed.force_night;
        }
        if (night_fn_) {
          active_night = night_fn_();
        }
      }
    }
  }

  if (active_cond == WeatherCondition::NONE || bounds.empty() ||
      !canvas.is_visible(bounds)) {
    return;
  }
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  const float size = std::min(bounds.w, bounds.h);
  if (size <= 0.0f) return;
  const float origin_x = bounds.x + (bounds.w - size) * 0.5f;
  const float origin_y = bounds.y + (bounds.h - size) * 0.5f;
  const float scale_to_svg = kSvgSize / size;
  const float aa = scale_to_svg;

  const bool night = active_night || forces_night ||
                     active_cond == WeatherCondition::CLEAR_NIGHT;
  const WeatherCondition effective_cond =
      (active_cond == WeatherCondition::SUNNY && night)
          ? WeatherCondition::CLEAR_NIGHT
          : active_cond;
  const Palette pal = resolve_palette(night);

  const uint32_t step = elapsed_ms(ctx.frame_time, last_frame_time_);
  const uint64_t total_ms = elapsed_ms_accum_ + step;
  if (!ctx.read_only && step > 0) {
    elapsed_ms_accum_ = total_ms;
    last_frame_time_ = ctx.frame_time;
  }
  const float elapsed_s = static_cast<float>(total_ms) / 1000.0f;
  const float t = elapsed_s * speed_;

  // Precompute frame-level animation parameters.
  float cloud_back_dx = 0.0f;
  float cloud_back_dy = 0.0f;
  float cloud_front_dx = 0.0f;
  float cloud_front_dy = 0.0f;
  if (t > 0.0f) {
    switch (effective_cond) {
      case WeatherCondition::FOG:
        cloud_back_dx = 0.35f * std::sin(t * 0.9f);
        cloud_front_dx = -0.45f * std::sin(t * 0.9f + 0.6f);
        break;
      case WeatherCondition::POURING:
        cloud_back_dx = 0.35f * std::sin(t * 1.1f);
        cloud_back_dy = 0.22f * std::sin(t * 2.2f);
        cloud_front_dx = 0.45f * std::sin(t * 1.1f + 0.9f);
        cloud_front_dy = 0.25f * std::sin(t * 2.2f + 0.5f);
        break;
      case WeatherCondition::RAINY:
      case WeatherCondition::HAIL:
        cloud_back_dx = 0.30f * std::sin(t * 0.9f);
        cloud_back_dy = 0.18f * std::sin(t * 1.8f);
        cloud_front_dx = 0.40f * std::sin(t * 0.9f + 0.8f);
        cloud_front_dy = 0.20f * std::sin(t * 1.8f + 0.4f);
        break;
      case WeatherCondition::LIGHTNING:
      case WeatherCondition::LIGHTNING_RAINY: {
        constexpr float kLightningOmega = kTwoPi / 4.4f;
        cloud_back_dx = 0.30f * std::sin(t * kLightningOmega);
        cloud_front_dx = 0.40f * std::sin(t * kLightningOmega + 0.8f);
        if (effective_cond == WeatherCondition::LIGHTNING_RAINY) {
          cloud_back_dy = 0.18f * std::sin(t * 2.0f * kLightningOmega);
          cloud_front_dy = 0.20f * std::sin(t * 2.0f * kLightningOmega + 0.4f);
        }
        break;
      }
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
  } else if (effective_cond == WeatherCondition::CLOUDY) {
    cloud_back_dy += 1.65f;
    cloud_front_dy += 1.65f;
  } else if (effective_cond == WeatherCondition::PARTLYCLOUDY) {
    cloud_back_dy += 2.7f;
    cloud_front_dy += 2.7f;
  }

  const float flash = (effective_cond == WeatherCondition::LIGHTNING ||
                       effective_cond == WeatherCondition::LIGHTNING_RAINY)
                          ? lightning_flash_level(t)
                          : 0.0f;
  const float cloud_flash_glow =
      t > 0.0f ? std::max(0.0f, (flash - 0.55f) / 0.45f) * 0.35f : 0.0f;

  // Tight pixel scan box matching the centered square clipped to canvas.
  const Rect<int> vis = canvas.visible_rect(
      Rect<float>{origin_x - 0.5f, origin_y - 0.5f, size + 1.0f, size + 1.0f});
  if (vis.empty()) return;
  const float world_origin_x = origin_x + canvas.origin().x;
  const float world_origin_y = origin_y + canvas.origin().y;

  const bool mirror_clouds = (effective_cond == WeatherCondition::PARTLYCLOUDY);
  const float cloud_back_min_x =
      cloud_back_dx + (mirror_clouds ? (kSvgSize - 15.405f) : 1.429f) - aa;
  const float cloud_back_max_x =
      cloud_back_dx + (mirror_clouds ? (kSvgSize - 1.429f) : 15.405f) + aa;
  const float cloud_back_min_y = cloud_back_dy + 1.870f - aa;
  const float cloud_back_max_y = cloud_back_dy + 11.837f + aa;
  const float cloud_front_min_x =
      cloud_front_dx + (mirror_clouds ? (kSvgSize - 11.318f) : 2.680f) - aa;
  const float cloud_front_max_x =
      cloud_front_dx + (mirror_clouds ? (kSvgSize - 2.680f) : 11.318f) + aa;
  const float cloud_front_min_y = cloud_front_dy + 5.740f - aa;
  const float cloud_front_max_y = cloud_front_dy + 11.904f + aa;

  // Per-frame precomputed geometry and animation state hoisted out of pixel
  // loop.
  const float sunny_pulse = t > 0.0f ? 0.16f * std::sin(t * 1.4f) : 0.0f;
  const float sunny_r = 5.995f + sunny_pulse;
  const float sunny_halo_amp =
      t > 0.0f ? (0.18f + 0.08f * std::sin(t * 1.4f)) : 0.0f;

  const float night_tilt = t > 0.0f ? 0.065f * std::sin(t * 1.05f) : 0.0f;
  const float night_cos_tilt = night_tilt == 0.0f ? 1.0f : std::cos(night_tilt);
  const float night_sin_tilt = night_tilt == 0.0f ? 0.0f : std::sin(night_tilt);
  const float night_bob = t > 0.0f ? 0.18f * std::sin(t * 1.05f) : 0.0f;
  const float night_halo_amp =
      t > 0.0f ? (0.14f + 0.05f * std::sin(t * 1.05f)) : 0.0f;

  // Stars placed well outside the lunar disk (center (8.263, 8.551 ± 0.18),
  // radius 5.954) so stars never shine through the dark side of the moon.
  constexpr float kClearStars[3][3] = {
      {14.3f, 2.6f, 0.0f},
      {2.5f, 2.8f, 2.1f},
      {14.8f, 13.6f, 4.2f},
  };
  float clear_star_tw[3]{};
  float clear_star_r[3]{};
  if (effective_cond == WeatherCondition::CLEAR_NIGHT) {
    for (int i = 0; i < 3; ++i) {
      clear_star_tw[i] =
          t > 0.0f ? 0.45f + 0.45f * std::sin(t * 2.1f + kClearStars[i][2])
                   : 0.55f;
      clear_star_r[i] = 0.46f + 0.10f * clear_star_tw[i];
    }
  }

  const float partly_cel_bob = t > 0.0f ? 0.18f * std::sin(t * 0.85f) : 0.0f;
  const float partly_star_tw =
      t > 0.0f ? 0.45f + 0.45f * std::sin(t * 1.70f + 1.0f) : 0.65f;
  const float partly_sun_r =
      4.0f + (t > 0.0f ? 0.12f * std::sin(t * 1.70f) : 0.0f);

  constexpr float kCloudStars[2][3] = {
      {13.0f, 2.7f, 0.4f},
      {3.4f, 3.0f, 2.7f},
  };
  float cloudy_star_tw[2]{};
  if (effective_cond == WeatherCondition::CLOUDY && night) {
    for (int i = 0; i < 2; ++i) {
      cloudy_star_tw[i] =
          t > 0.0f ? 0.40f + 0.45f * std::sin(t * 1.70f + kCloudStars[i][2])
                   : 0.60f;
    }
  }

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
  float mist_cx[3]{};
  float mist_alpha[3]{};
  if (effective_cond == WeatherCondition::FOG) {
    for (int i = 0; i < 3; ++i) {
      const float dx =
          t > 0.0f ? kMist[i].dir * 0.65f * std::sin(t * 0.9f + kMist[i].phase)
                   : 0.0f;
      mist_cx[i] = kMist[i].cx + dx;
      mist_alpha[i] = t > 0.0f
                          ? 0.72f + 0.22f * std::sin(t * 0.9f + kMist[i].phase)
                          : 0.85f;
    }
  }

  PreparedUnevenCapsule rain_caps[6]{};
  float rain_fade[6]{};
  int rain_count = 0;
  const ColorF rain_front_col =
      (cloud_flash_glow > 0.0f)
          ? mix_color(pal.cloud_front, pal.sun, cloud_flash_glow)
          : pal.cloud_front;
  if (effective_cond == WeatherCondition::RAINY ||
      effective_cond == WeatherCondition::POURING ||
      effective_cond == WeatherCondition::LIGHTNING_RAINY) {
    const bool pouring = (effective_cond == WeatherCondition::POURING);
    const RainSpec* drops = pouring ? kPouringDrops : kRainyDrops;
    rain_count = pouring ? 6 : 4;
    const float fall_speed =
        pouring ? 1.05f
                : (effective_cond == WeatherCondition::LIGHTNING_RAINY
                       ? (3.0f / 4.4f)
                       : 0.72f);
    for (int i = 0; i < rain_count; ++i) {
      prepare_rain_capsule(drops[i], t, fall_speed, 4.2f, 0.58f, 0.82f,
                           rain_caps[i], rain_fade[i]);
    }
  }

  PreparedPolygon lightning_poly{};
  if (effective_cond == WeatherCondition::LIGHTNING ||
      effective_cond == WeatherCondition::LIGHTNING_RAINY) {
    lightning_poly = prepare_polygon(kLightningVerts, 9);
  }
  const float lightning_pad = flash > 0.75f ? std::max(0.9f, aa) : aa;

  float hail_dx[4]{};
  float hail_dy[4]{};
  float hail_outer_r[4]{};
  float hail_fade[4]{};
  if (effective_cond == WeatherCondition::HAIL) {
    for (int i = 0; i < 4; ++i) {
      hail_dx[i] = kHailPellets[i].base_x;
      hail_dy[i] = kHailPellets[i].base_y;
      hail_fade[i] = 1.0f;
      if (t > 0.0f) {
        const float prog = std::fmod(kHailPellets[i].phase + t * 0.95f, 1.0f);
        const float travel = (prog - 0.5f) * 4.3f;
        hail_dx[i] = kHailPellets[i].base_x - 0.22f * travel;
        hail_dy[i] = 14.0f + travel;
        hail_fade[i] = sdf_smoothstep(0.0f, 0.18f, prog) *
                       sdf_smoothstep(1.0f, 0.78f, prog);
      }
      hail_outer_r[i] = kHailPellets[i].scale * 1.25f;
    }
  }

  float snow_fx[3]{};
  float snow_fy[3]{};
  float snow_fade[3]{};
  if (effective_cond == WeatherCondition::SNOWY) {
    for (int i = 0; i < 3; ++i) {
      snow_fx[i] = kSnowFlakes[i].base_x;
      snow_fy[i] = kSnowFlakes[i].base_y;
      snow_fade[i] = 1.0f;
      if (t > 0.0f) {
        constexpr float kSnowFall = 3.0f * (0.85f / kTwoPi);
        const float prog =
            std::fmod(kSnowFlakes[i].phase + t * kSnowFall, 1.0f);
        snow_fx[i] =
            kSnowFlakes[i].base_x +
            0.55f * std::sin(prog * kTwoPi + static_cast<float>(i) * 1.7f);
        snow_fy[i] = 12.1f + prog * 4.3f;
        snow_fade[i] = sdf_smoothstep(0.0f, 0.22f, prog) *
                       sdf_smoothstep(1.0f, 0.72f, prog);
      }
    }
  }

  constexpr RainSpec kMixedDrops[2] = {
      {4.95f, 14.30f, 0.12f, 0.94f},
      {9.85f, 13.85f, 0.65f, 0.92f},
  };
  constexpr SnowSpec kMixedFlakes[2] = {
      {7.65f, 15.10f, 0.60f, 0.35f},
      {11.75f, 14.40f, 0.62f, 0.82f},
  };
  PreparedUnevenCapsule mixed_caps[2]{};
  float mixed_drop_fade[2]{};
  float mixed_fx[2]{};
  float mixed_fy[2]{};
  float mixed_flake_fade[2]{};
  if (effective_cond == WeatherCondition::SNOWY_RAINY) {
    for (int i = 0; i < 2; ++i) {
      constexpr float kMixedDropFall = 5.0f * (0.85f / kTwoPi);
      constexpr float kMixedSnowFall = 3.0f * (0.85f / kTwoPi);
      prepare_rain_capsule(kMixedDrops[i], t, kMixedDropFall, 4.0f, 0.55f,
                           0.80f, mixed_caps[i], mixed_drop_fade[i]);
      if (t > 0.0f) {
        const float prog_d =
            std::fmod(kMixedDrops[i].phase + t * kMixedDropFall, 1.0f);
        mixed_drop_fade[i] = sdf_smoothstep(0.0f, 0.20f, prog_d) *
                             sdf_smoothstep(1.0f, 0.74f, prog_d);
      }
      mixed_fx[i] = kMixedFlakes[i].base_x;
      mixed_fy[i] = kMixedFlakes[i].base_y;
      mixed_flake_fade[i] = 1.0f;
      if (t > 0.0f) {
        const float prog_f =
            std::fmod(kMixedFlakes[i].phase + t * kMixedSnowFall, 1.0f);
        mixed_fx[i] =
            kMixedFlakes[i].base_x +
            0.48f * std::sin(prog_f * kTwoPi + static_cast<float>(i) * 2.1f);
        mixed_fy[i] = 12.2f + prog_f * 4.1f;
        mixed_flake_fade[i] = sdf_smoothstep(0.0f, 0.22f, prog_f) *
                              sdf_smoothstep(1.0f, 0.72f, prog_f);
      }
    }
  }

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
  PreparedSineWave windy_waves[3]{};
  PreparedArc windy_curls[3]{};
  float windy_wave_x[3]{};
  float windy_star_tw = 0.65f;
  if (effective_cond == WeatherCondition::WINDY) {
    if (night && t > 0.0f) {
      windy_star_tw = 0.45f + 0.45f * std::sin(t * 3.2f);
    }
    for (int i = 0; i < 3; ++i) {
      const float phase =
          t > 0.0f ? -t * 3.2f + kRibbons[i].phase_off : kRibbons[i].phase_off;
      windy_waves[i] =
          prepare_sine_wave(kRibbons[i].x0, kRibbons[i].x1, kRibbons[i].y,
                            kRibbons[i].amp, phase, 0.48f, i == 1);
      if (i != 1) {
        const float tip_y =
            kRibbons[i].y + kRibbons[i].amp * std::sin(kTwoPi + phase);
        windy_curls[i] =
            prepare_arc(kRibbons[i].x1, tip_y + kRibbons[i].curl_y, 1.30f,
                        kRibbons[i].curl_a0, kRibbons[i].curl_a1, 0.48f);
      }
      if (t > 0.0f) {
        constexpr float kWindParticleSpeed = 17.0f * (3.2f / kTwoPi);
        windy_wave_x[i] = std::fmod(
            t * kWindParticleSpeed + static_cast<float>(i) * 4.0f, 17.0f);
      }
    }
  }

  PreparedSineWave windy_var_waves[2]{};
  float windy_var_wave_x[2]{};
  if (effective_cond == WeatherCondition::WINDY_VARIANT) {
    for (int i = 0; i < 2; ++i) {
      const float x0 = i == 0 ? 4.4f : 7.8f;
      const float x1 = i == 0 ? 10.6f : 14.0f;
      const float ym = i == 0 ? 13.7f : 15.2f;
      const float phase = t > 0.0f ? -t * 3.4f + static_cast<float>(i) * 1.6f
                                   : static_cast<float>(i) * 1.6f;
      windy_var_waves[i] =
          prepare_sine_wave(x0, x1, ym, 0.34f, phase, 0.44f, true);
      if (t > 0.0f) {
        windy_var_wave_x[i] =
            4.0f + std::fmod(t * 8.0f + static_cast<float>(i) * 4.5f, 11.0f);
      }
    }
  }

  float exc_pulse = 0.0f;
  ColorF exc_tri_col = pal.exceptional;
  PreparedTriangle exc_tri{};
  if (effective_cond == WeatherCondition::EXCEPTIONAL) {
    exc_pulse = t > 0.0f ? 0.5f + 0.5f * std::sin(t * 2.6f) : 0.0f;
    exc_tri_col = mix_color(pal.exceptional, pal.sun, 0.25f * exc_pulse);
    exc_tri = prepare_triangle({8.5f, 3.0f}, {14.2f, 13.4f}, {2.8f, 13.4f});
  }
  const float exc_pad = (t > 0.0f ? 1.3f : 0.0f) + 0.92f + aa;

  for (int py = vis.y; py < vis.y2(); ++py) {
    const float sy =
        (static_cast<float>(py) + 0.5f - world_origin_y) * scale_to_svg;
    const bool in_cloud_back_y =
        sy >= cloud_back_min_y && sy <= cloud_back_max_y;
    const bool in_cloud_front_y =
        sy >= cloud_front_min_y && sy <= cloud_front_max_y;
    RowView row = canvas.row_unchecked(py);

    for (int px = vis.x; px < vis.x2(); ++px) {
      const float sx =
          (static_cast<float>(px) + 0.5f - world_origin_x) * scale_to_svg;

      ColorF acc{0.0f, 0.0f, 0.0f, 0.0f};

      auto draw_clouds = [&](float cloud_sx, float back_dx, float front_dx,
                             ColorF front_col) {
        if (in_cloud_back_y && sx >= cloud_back_min_x &&
            sx <= cloud_back_max_x) {
          const float db = sd_cloud_back(cloud_sx, sy, back_dx, cloud_back_dy);
          blend_over(acc, pal.cloud_back, sdf_aa_coverage(db, aa));
        }
        if (in_cloud_front_y && sx >= cloud_front_min_x &&
            sx <= cloud_front_max_x) {
          const float df =
              sd_cloud_front(cloud_sx, sy, front_dx, cloud_front_dy);
          blend_over(acc, front_col, sdf_aa_coverage(df, aa));
        }
      };

      auto draw_lightning = [&]() {
        if (in_aabb(sx, sy, lightning_poly.min_x, lightning_poly.max_x,
                    lightning_poly.min_y, lightning_poly.max_y,
                    lightning_pad)) {
          const float dl = sd_prepared_polygon(sx, sy, lightning_poly);
          if (flash > 0.75f && dl > 0.0f && dl < 0.9f) {
            const float glow = (1.0f - dl / 0.9f) * (flash - 0.75f) * 1.4f;
            blend_over(acc, pal.sun, glow);
          }
          blend_over(acc, pal.sun, sdf_aa_coverage(dl, aa) * flash);
        }
      };

      switch (effective_cond) {
        case WeatherCondition::SUNNY: {
          const float reach = sunny_r + (t > 0.0f ? 1.5f : aa);
          if (std::abs(sx - 8.398f) <= reach &&
              std::abs(sy - 8.403f) <= reach) {
            const float d = sd_circle(sx, sy, 8.398f, 8.403f, sunny_r);
            if (t > 0.0f && d > 0.0f && d < 1.5f) {
              const float halo = (1.0f - d / 1.5f) * sunny_halo_amp;
              blend_over(acc, pal.sun, halo);
            }
            blend_over(acc, pal.sun, sdf_aa_coverage(d, aa));
          }
          break;
        }

        case WeatherCondition::CLEAR_NIGHT: {
          const float moon_cy = 8.551f + night_bob;
          const float moon_reach = 5.954f + (t > 0.0f ? 1.3f : aa);
          if (std::abs(sx - 8.263f) <= moon_reach &&
              std::abs(sy - moon_cy) <= moon_reach) {
            const float d = sd_crescent_trig(sx, sy, 8.263f, moon_cy, 5.954f,
                                             2.408f, -2.409f, 5.954f,
                                             night_cos_tilt, night_sin_tilt);
            if (t > 0.0f && d > 0.0f && d < 1.3f) {
              const float halo = (1.0f - d / 1.3f) * night_halo_amp;
              blend_over(acc, pal.moon, halo);
            }
            blend_over(acc, pal.moon, sdf_aa_coverage(d, aa));
          }
          // Subtle twinkling stars in the open sky outside the full lunar
          // disk.
          for (int i = 0; i < 3; ++i) {
            const float sr = clear_star_r[i];
            const float pad = sr + aa * 1.5f;
            if (std::abs(sx - kClearStars[i][0]) <= pad &&
                std::abs(sy - kClearStars[i][1]) <= pad) {
              const float moon_disk_d =
                  sd_circle(sx, sy, 8.263f, moon_cy, 5.954f);
              const float sky_vis = 1.0f - sdf_aa_coverage(moon_disk_d, aa);
              if (sky_vis > 0.0f) {
                const float ds = sd_diamond(sx, sy, kClearStars[i][0],
                                            kClearStars[i][1], sr);
                blend_over(
                    acc, pal.star,
                    sdf_aa_coverage(ds, aa) * clear_star_tw[i] * sky_vis);
              }
            }
          }
          break;
        }

        case WeatherCondition::PARTLYCLOUDY: {
          if (night) {
            const float moon_cy = 5.5f + partly_cel_bob;
            if (std::abs(sx - 5.5f) <= 4.2f + aa &&
                std::abs(sy - moon_cy) <= 4.2f + aa) {
              const float dm =
                  sd_crescent_trig(sx, sy, 5.5f, moon_cy, 4.2f, 1.70f, -1.70f,
                                   4.05f, 1.0f, 0.0f);
              blend_over(acc, pal.moon, sdf_aa_coverage(dm, aa));
            }
            const float star_pad = 0.48f + aa * 1.5f;
            if (std::abs(sx - 14.2f) <= star_pad &&
                std::abs(sy - 2.8f) <= star_pad) {
              const float moon_disk_d = sd_circle(sx, sy, 5.5f, moon_cy, 4.2f);
              const float sky_vis = 1.0f - sdf_aa_coverage(moon_disk_d, aa);
              if (sky_vis > 0.0f) {
                const float ds = sd_diamond(sx, sy, 14.2f, 2.8f, 0.48f);
                blend_over(acc, pal.star,
                           sdf_aa_coverage(ds, aa) * partly_star_tw * sky_vis);
              }
            }
          } else {
            const float sun_cy = 5.4f + partly_cel_bob;
            const float sun_reach = partly_sun_r + aa;
            if (std::abs(sx - 5.5f) <= sun_reach &&
                std::abs(sy - sun_cy) <= sun_reach) {
              const float d_sun = sd_circle(sx, sy, 5.5f, sun_cy, partly_sun_r);
              blend_over(acc, pal.sun, sdf_aa_coverage(d_sun, aa));
            }
          }
          draw_clouds(kSvgSize - sx, -cloud_back_dx, -cloud_front_dx,
                      pal.cloud_front);
          break;
        }

        case WeatherCondition::CLOUDY: {
          if (night) {
            const float star_pad = 0.46f + aa * 1.5f;
            for (int i = 0; i < 2; ++i) {
              if (std::abs(sx - kCloudStars[i][0]) <= star_pad &&
                  std::abs(sy - kCloudStars[i][1]) <= star_pad) {
                const float ds = sd_diamond(sx, sy, kCloudStars[i][0],
                                            kCloudStars[i][1], 0.46f);
                blend_over(acc, pal.star,
                           sdf_aa_coverage(ds, aa) * cloudy_star_tw[i]);
              }
            }
          }
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);
          break;
        }

        case WeatherCondition::FOG: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);

          // Three distinct rounded horizontal mist bars beneath the cloud.
          for (int i = 0; i < 3; ++i) {
            if (std::abs(sy - kMist[i].cy) <= 0.46f + aa &&
                std::abs(sx - mist_cx[i]) <= kMist[i].hx + aa) {
              const float dm = sd_rounded_box(sx, sy, mist_cx[i], kMist[i].cy,
                                              kMist[i].hx, 0.46f, 0.44f);
              const ColorF col = (i == 1) ? pal.cloud_front : pal.mist;
              blend_over(acc, col, sdf_aa_coverage(dm, aa) * mist_alpha[i]);
            }
          }
          break;
        }

        case WeatherCondition::RAINY:
        case WeatherCondition::POURING:
        case WeatherCondition::LIGHTNING_RAINY: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, rain_front_col);

          for (int i = 0; i < rain_count; ++i) {
            if (rain_fade[i] <= 0.0f) continue;
            const PreparedUnevenCapsule& cap = rain_caps[i];
            if (in_aabb(sx, sy, cap.min_x, cap.max_x, cap.min_y, cap.max_y,
                        aa)) {
              const float dd = sd_prepared_uneven_capsule(sx, sy, cap);
              blend_over(acc, pal.rain, sdf_aa_coverage(dd, aa) * rain_fade[i]);
            }
          }

          if (effective_cond == WeatherCondition::LIGHTNING_RAINY) {
            draw_lightning();
          }
          break;
        }

        case WeatherCondition::HAIL: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);

          // Crisp rounded icy hailstones with bright core and blue rim.
          for (int i = 0; i < 4; ++i) {
            if (hail_fade[i] <= 0.0f) continue;
            const float outer_r = hail_outer_r[i];
            const float reach = outer_r + aa;
            if (std::abs(sx - hail_dx[i]) <= reach &&
                std::abs(sy - hail_dy[i]) <= reach) {
              const float dh =
                  sd_circle(sx, sy, hail_dx[i], hail_dy[i], outer_r);
              const float dc = sd_circle(sx, sy, hail_dx[i] - 0.12f,
                                         hail_dy[i] - 0.12f, outer_r * 0.52f);
              blend_over(acc, pal.rain, sdf_aa_coverage(dh, aa) * hail_fade[i]);
              blend_over(acc, pal.hail_core,
                         sdf_aa_coverage(dc, aa) * hail_fade[i]);
            }
          }
          break;
        }

        case WeatherCondition::SNOWY: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);

          for (int i = 0; i < 3; ++i) {
            if (snow_fade[i] <= 0.0f) continue;
            const float r = kSnowFlakes[i].radius;
            const float reach = r + 0.42f + aa;
            if (std::abs(sx - snow_fx[i]) <= reach &&
                std::abs(sy - snow_fy[i]) <= reach) {
              const float d_outer =
                  sd_circle(sx, sy, snow_fx[i], snow_fy[i], r + 0.42f);
              const float d_inner =
                  sd_circle(sx, sy, snow_fx[i], snow_fy[i], r);
              blend_over(acc, pal.snow_stroke,
                         sdf_aa_coverage(d_outer, aa) * snow_fade[i]);
              blend_over(acc, pal.snow_core,
                         sdf_aa_coverage(d_inner, aa) * snow_fade[i]);
            }
          }
          break;
        }

        case WeatherCondition::SNOWY_RAINY: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);

          // Mixed precipitation: 2 blue raindrops + 2 outlined snowflakes.
          for (int i = 0; i < 2; ++i) {
            if (mixed_drop_fade[i] > 0.0f &&
                in_aabb(sx, sy, mixed_caps[i].min_x, mixed_caps[i].max_x,
                        mixed_caps[i].min_y, mixed_caps[i].max_y, aa)) {
              const float dd =
                  sd_prepared_uneven_capsule(sx, sy, mixed_caps[i]);
              blend_over(acc, pal.rain,
                         sdf_aa_coverage(dd, aa) * mixed_drop_fade[i]);
            }
            if (mixed_flake_fade[i] > 0.0f) {
              const float r = kMixedFlakes[i].radius;
              const float reach = r + 0.40f + aa;
              if (std::abs(sx - mixed_fx[i]) <= reach &&
                  std::abs(sy - mixed_fy[i]) <= reach) {
                const float d_outer =
                    sd_circle(sx, sy, mixed_fx[i], mixed_fy[i], r + 0.40f);
                const float d_inner =
                    sd_circle(sx, sy, mixed_fx[i], mixed_fy[i], r);
                blend_over(acc, pal.snow_stroke,
                           sdf_aa_coverage(d_outer, aa) * mixed_flake_fade[i]);
                blend_over(acc, pal.snow_core,
                           sdf_aa_coverage(d_inner, aa) * mixed_flake_fade[i]);
              }
            }
          }
          break;
        }

        case WeatherCondition::LIGHTNING: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, rain_front_col);
          draw_lightning();
          break;
        }

        case WeatherCondition::WINDY: {
          if (night) {
            const float star_pad = 0.48f + aa * 1.5f;
            if (std::abs(sx - 3.2f) <= star_pad &&
                std::abs(sy - 2.7f) <= star_pad) {
              const float ds = sd_diamond(sx, sy, 3.2f, 2.7f, 0.48f);
              blend_over(acc, pal.star,
                         sdf_aa_coverage(ds, aa) * windy_star_tw);
            }
          }
          // Standalone 3 flowing wind ribbons with curled tips (no clouds).
          for (int i = 0; i < 3; ++i) {
            const PreparedSineWave& wave = windy_waves[i];
            const bool hit_wave = in_aabb(sx, sy, wave.min_x, wave.max_x,
                                          wave.min_y, wave.max_y, aa);
            const bool hit_curl =
                (i != 1) &&
                in_aabb(sx, sy, windy_curls[i].min_x, windy_curls[i].max_x,
                        windy_curls[i].min_y, windy_curls[i].max_y, aa);
            if (!hit_wave && !hit_curl) continue;

            float d = 1e6f;
            if (hit_wave) {
              d = sd_prepared_sine_wave(sx, sy, wave);
            }
            if (hit_curl) {
              d = std::min(d, sd_prepared_arc(sx, sy, windy_curls[i]));
            }
            const float cov = sdf_aa_coverage(d, aa);
            if (cov > 0.0f) {
              float gust = 1.0f;
              if (t > 0.0f) {
                const float dist_g = std::abs(sx - windy_wave_x[i]);
                gust = 0.72f + 0.28f * std::exp(-(dist_g * dist_g) / 9.0f);
              }
              const ColorF col =
                  kRibbons[i].highlight ? pal.cloud_front : pal.wind;
              blend_over(acc, col, cov * gust);
            }
          }
          break;
        }

        case WeatherCondition::WINDY_VARIANT: {
          draw_clouds(sx, cloud_back_dx, cloud_front_dx, pal.cloud_front);

          for (int i = 0; i < 2; ++i) {
            const PreparedSineWave& wave = windy_var_waves[i];
            if (!in_aabb(sx, sy, wave.min_x, wave.max_x, wave.min_y, wave.max_y,
                         aa)) {
              continue;
            }
            const float d = sd_prepared_sine_wave(sx, sy, wave);
            const float cov = sdf_aa_coverage(d, aa);
            if (cov > 0.0f) {
              float gust = 1.0f;
              if (t > 0.0f) {
                const float dist_g = std::abs(sx - windy_var_wave_x[i]);
                gust = 0.72f + 0.28f * std::exp(-(dist_g * dist_g) / 6.0f);
              }
              blend_over(acc, pal.wind, cov * gust);
            }
          }
          break;
        }

        case WeatherCondition::EXCEPTIONAL: {
          if (in_aabb(sx, sy, exc_tri.min_x, exc_tri.max_x, exc_tri.min_y,
                      exc_tri.max_y, exc_pad)) {
            const float dt = sd_prepared_triangle(sx, sy, exc_tri) - 0.92f;
            if (t > 0.0f && dt > 0.0f && dt < 1.3f) {
              const float halo =
                  (1.0f - dt / 1.3f) * (0.14f + 0.14f * exc_pulse);
              blend_over(acc, pal.sun, halo);
            }
            blend_over(acc, exc_tri_col, sdf_aa_coverage(dt, aa));

            // Bold exclamation mark inside warning triangle.
            if (std::abs(sx - 8.5f) <= 0.76f + aa && sy >= 6.2f - 0.72f - aa &&
                sy <= 11.7f + 0.76f + aa) {
              const float d_stem =
                  sd_segment(sx, sy, 8.5f, 6.2f, 8.5f, 9.6f) - 0.72f;
              const float d_dot = sd_circle(sx, sy, 8.5f, 11.7f, 0.76f);
              const float d_bang = std::min(d_stem, d_dot);
              blend_over(acc, kDayCloudFront, sdf_aa_coverage(d_bang, aa));
            }
          }
          break;
        }

        case WeatherCondition::NONE:
          break;
      }

      row.blend_premul(px, acc);
    }
  }
}

}  // namespace esphome::elements
