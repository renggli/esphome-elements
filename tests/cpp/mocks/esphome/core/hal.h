#pragma once

#include <cstdint>

namespace esphome {
namespace test {
extern uint32_t g_mock_millis;
}  // namespace test

inline uint32_t millis() { return test::g_mock_millis; }

}  // namespace esphome
