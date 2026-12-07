#pragma once

#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace esphome::elements {

namespace weather_detail {

inline int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2 ? 1 : 0;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy =
      (153 * (static_cast<int64_t>(m) + (m > 2 ? -3 : 9)) + 2) / 5 +
      static_cast<int64_t>(d) - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

inline bool parse_digits(std::string_view s, size_t pos, size_t len,
                         int& out) {
  if (pos + len > s.size()) return false;
  int val = 0;
  for (size_t i = 0; i < len; ++i) {
    unsigned char ch = static_cast<unsigned char>(s[pos + i]);
    if (ch < '0' || ch > '9') return false;
    val = val * 10 + (ch - '0');
  }
  out = val;
  return true;
}

}  // namespace weather_detail

/// Parses an ISO-8601 timestamp (e.g. "2026-12-07T16:38:45.123456+00:00" or
/// "...Z") into Unix epoch seconds (UTC). Returns 0 if invalid.
inline int64_t parse_iso8601_utc(std::string_view iso) {
  // Minimum: "YYYY-MM-DDTHH:MM:SS" (19 chars)
  if (iso.size() < 19) return 0;
  if ((iso[4] != '-') || (iso[7] != '-') ||
      (iso[10] != 'T' && iso[10] != 't' && iso[10] != ' ') ||
      (iso[13] != ':') || (iso[16] != ':')) {
    return 0;
  }

  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  if (!weather_detail::parse_digits(iso, 0, 4, year) ||
      !weather_detail::parse_digits(iso, 5, 2, month) ||
      !weather_detail::parse_digits(iso, 8, 2, day) ||
      !weather_detail::parse_digits(iso, 11, 2, hour) ||
      !weather_detail::parse_digits(iso, 14, 2, minute) ||
      !weather_detail::parse_digits(iso, 17, 2, second)) {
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
      if (!weather_detail::parse_digits(iso, pos, 2, tz_h)) return 0;
      pos += 2;
      if (pos < iso.size() && iso[pos] == ':') ++pos;
      if (pos + 2 <= iso.size()) {
        if (!weather_detail::parse_digits(iso, pos, 2, tz_m)) return 0;
      }
      if (tz_h > 23 || tz_m > 59) return 0;
      tz_offset_sec = sign * (static_cast<int64_t>(tz_h) * 3600 +
                              static_cast<int64_t>(tz_m) * 60);
    }
  }

  const int64_t days = weather_detail::days_from_civil(
      year, static_cast<unsigned>(month), static_cast<unsigned>(day));
  const int64_t local_epoch = days * 86400 + static_cast<int64_t>(hour) * 3600 +
                              static_cast<int64_t>(minute) * 60 +
                              static_cast<int64_t>(second);
  return local_epoch - tz_offset_sec;
}

/// Computes whether `now_epoch + hour_offset * 3600` falls during night based
/// on Home Assistant's `sun.sun` `next_rising` and `next_setting` epochs.
/// Falls back to `fallback_is_night` for hour 0 when timestamps are missing.
inline bool is_weather_night_at(int64_t now_epoch, int64_t next_rising,
                                int64_t next_setting, int hour_offset,
                                bool fallback_is_night) {
  if (now_epoch > 0 && next_rising > 0 && next_setting > 0) {
    const int64_t target =
        now_epoch + static_cast<int64_t>(hour_offset) * 3600;
    if (next_setting < next_rising) {
      // Currently daytime: night runs from next_setting until next_rising.
      return target >= next_setting && target < next_rising;
    }
    // Currently nighttime: night before next_rising, or after next_setting.
    return target < next_rising || target >= next_setting;
  }
  return hour_offset == 0 ? fallback_is_night : false;
}

}  // namespace esphome::elements
