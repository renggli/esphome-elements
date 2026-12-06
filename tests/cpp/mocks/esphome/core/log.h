#pragma once

namespace esphome::test {
template <typename... Args>
inline void discard_log(const char* /*tag*/, Args&&... /*args*/) {}
}  // namespace esphome::test

#define ESP_LOGE(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
#define ESP_LOGW(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
#define ESP_LOGI(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
#define ESP_LOGD(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
#define ESP_LOGV(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
#define ESP_LOGCONFIG(tag, ...) esphome::test::discard_log(tag, ##__VA_ARGS__)
