#pragma once

#include <cstdint>
#include <ctime>
#include <string>

namespace esphome {

struct ESPTime {
  uint8_t second = 0;
  uint8_t minute = 0;
  uint8_t hour = 0;
  uint8_t day_of_month = 1;
  uint8_t day_of_week = 1;
  uint8_t month = 1;
  uint16_t year = 2026;
  bool valid = true;
  time_t timestamp = 0;

  bool is_valid() const { return valid; }

  std::string strftime(const std::string& format) const {
    if (!valid) return {};
    std::tm tm_val{};
    tm_val.tm_sec = second;
    tm_val.tm_min = minute;
    tm_val.tm_hour = hour;
    tm_val.tm_mday = day_of_month;
    tm_val.tm_wday = day_of_week > 0 ? day_of_week - 1 : 0;
    tm_val.tm_mon = month - 1;
    tm_val.tm_year = year - 1900;
    char buf[128];
    size_t n = std::strftime(buf, sizeof(buf), format.c_str(), &tm_val);
    return std::string(buf, n);
  }
};

namespace time {

class RealTimeClock {
 public:
  void set_time(ESPTime t) { now_ = t; }
  ESPTime now() const { return now_; }

 private:
  ESPTime now_;
};

}  // namespace time
}  // namespace esphome
