#pragma once

#include <cmath>
#include <cstdint>
#include <deque>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace esphome {
namespace test {

inline uint32_t g_mock_millis = 0;
inline uint32_t g_mock_random_state = 1;
inline std::deque<uint32_t> g_mock_random_queue;
inline int g_mock_ram_alloc_fail_after = -1;

}  // namespace test

namespace web_server_base {
class WebServerBase;
inline WebServerBase* global_web_server_base = nullptr;
}  // namespace web_server_base
}  // namespace esphome

namespace elements_test {

struct TestContext {
  int failures = 0;
  std::vector<std::string> messages;
};

using TestFunc = void (*)(TestContext&);

struct TestCase {
  const char* suite;
  const char* name;
  TestFunc func;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int register_test(const char* suite, const char* name, TestFunc func) {
  registry().push_back({suite, name, func});
  return 0;
}

inline void reset_mocks() {
  esphome::test::g_mock_millis = 0;
  esphome::test::g_mock_random_state = 1;
  esphome::test::g_mock_random_queue.clear();
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  esphome::web_server_base::global_web_server_base = nullptr;
}

inline void record_failure(TestContext& ctx, const char* file, int line,
                           const std::string& msg) {
  ctx.failures++;
  std::ostringstream oss;
  oss << file << ":" << line << ": " << msg;
  ctx.messages.push_back(oss.str());
}

template <typename T>
void format_value(std::ostream& os, const T& v) {
  if constexpr (requires { os << v; }) {
    os << v;
  } else if constexpr (std::is_enum_v<T>) {
    os << static_cast<long long>(v);
  } else {
    os << "{unprintable}";
  }
}

}  // namespace elements_test

#define TEST(suite, name)                                                  \
  static void test_##suite##_##name(elements_test::TestContext& _ctx);     \
  static int reg_##suite##_##name =                                        \
      elements_test::register_test(#suite, #name, &test_##suite##_##name); \
  static void test_##suite##_##name(elements_test::TestContext& _ctx)

#define EXPECT_TRUE(cond)                                                    \
  do {                                                                       \
    if (!(cond)) {                                                           \
      elements_test::record_failure(_ctx, __FILE__, __LINE__,                \
                                    std::string("Expected true: ") + #cond); \
    }                                                                        \
  } while (0)

#define EXPECT_FALSE(cond)                                                    \
  do {                                                                        \
    if ((cond)) {                                                             \
      elements_test::record_failure(_ctx, __FILE__, __LINE__,                 \
                                    std::string("Expected false: ") + #cond); \
    }                                                                         \
  } while (0)

#define ASSERT_TRUE(cond)                                                    \
  do {                                                                       \
    if (!(cond)) {                                                           \
      elements_test::record_failure(_ctx, __FILE__, __LINE__,                \
                                    std::string("Assert failed: ") + #cond); \
      return;                                                                \
    }                                                                        \
  } while (0)

#define ELEMENTS_EXPECT_BINOP(a, b, op, label)                             \
  do {                                                                     \
    const auto& _a = (a);                                                  \
    const auto& _b = (b);                                                  \
    if (!(_a op _b)) {                                                     \
      std::ostringstream _oss;                                             \
      _oss << "Expected " << #a << " " << #label << " " << #b << " (got "; \
      elements_test::format_value(_oss, _a);                               \
      _oss << " vs ";                                                      \
      elements_test::format_value(_oss, _b);                               \
      _oss << ")";                                                         \
      elements_test::record_failure(_ctx, __FILE__, __LINE__, _oss.str()); \
    }                                                                      \
  } while (0)

#define EXPECT_EQ(a, b) ELEMENTS_EXPECT_BINOP(a, b, ==, ==)
#define EXPECT_NE(a, b) ELEMENTS_EXPECT_BINOP(a, b, !=, !=)
#define EXPECT_LT(a, b) ELEMENTS_EXPECT_BINOP(a, b, <, <)
#define EXPECT_LE(a, b) ELEMENTS_EXPECT_BINOP(a, b, <=, <=)
#define EXPECT_GT(a, b) ELEMENTS_EXPECT_BINOP(a, b, >, >)
#define EXPECT_GE(a, b) ELEMENTS_EXPECT_BINOP(a, b, >=, >=)

#define EXPECT_NEAR(a, b, eps)                                              \
  do {                                                                      \
    double _a = static_cast<double>(a);                                     \
    double _b = static_cast<double>(b);                                     \
    double _eps = static_cast<double>(eps);                                 \
    if (!std::isfinite(_a) || !std::isfinite(_b) || !std::isfinite(_eps) || \
        !(std::fabs(_a - _b) <= _eps)) {                                    \
      std::ostringstream _oss;                                              \
      _oss << "Expected |" << #a << " - " << #b << "| <= " << _eps << " ("  \
           << _a << " vs " << _b << ")";                                    \
      elements_test::record_failure(_ctx, __FILE__, __LINE__, _oss.str());  \
    }                                                                       \
  } while (0)
