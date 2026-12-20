#include <cmath>
#include <numbers>

#include "fast_math.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(FastMath, SinAndCosAccuracyAcrossRanges) {
  constexpr float kPi = std::numbers::pi_v<float>;
  EXPECT_NEAR(fast_sin(0.0f), 0.0f, 1e-5f);
  EXPECT_NEAR(fast_cos(0.0f), 1.0f, 1e-5f);
  EXPECT_NEAR(fast_sin(0.5f * kPi), 1.0f, 1e-5f);
  EXPECT_NEAR(fast_cos(0.5f * kPi), 0.0f, 1e-5f);
  EXPECT_NEAR(fast_sin(kPi), 0.0f, 1e-5f);
  EXPECT_NEAR(fast_cos(kPi), -1.0f, 1e-5f);

  for (int i = -200; i <= 200; ++i) {
    const float x = static_cast<float>(i) * 0.137f;
    EXPECT_NEAR(fast_sin(x), std::sin(x), 1e-4f);
    EXPECT_NEAR(fast_cos(x), std::cos(x), 1e-4f);
  }
}

TEST(FastMath, Atan2QuadrantsAndZero) {
  EXPECT_NEAR(fast_atan2(0.0f, 0.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_atan2(0.0f, 1.0f), 0.0f, 1e-5f);
  EXPECT_NEAR(fast_atan2(1.0f, 0.0f), std::numbers::pi_v<float> * 0.5f, 1e-5f);
  EXPECT_NEAR(fast_atan2(0.0f, -1.0f), std::numbers::pi_v<float>, 1e-5f);
  EXPECT_NEAR(fast_atan2(-1.0f, 0.0f), -std::numbers::pi_v<float> * 0.5f,
              1e-5f);

  for (int iy = -10; iy <= 10; ++iy) {
    for (int ix = -10; ix <= 10; ++ix) {
      if (ix == 0 && iy == 0) continue;
      const float y = static_cast<float>(iy) * 0.37f;
      const float x = static_cast<float>(ix) * 0.41f;
      EXPECT_NEAR(fast_atan2(y, x), std::atan2(y, x), 0.005f);
    }
  }
}

TEST(FastMath, ExpNegAndRsqrtAccuracyAndGuards) {
  EXPECT_NEAR(fast_exp_neg(-2.0f), 1.0f, 1e-6f);
  EXPECT_NEAR(fast_exp_neg(0.0f), 1.0f, 1e-6f);
  EXPECT_NEAR(fast_exp_neg(12.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_exp_neg(100.0f), 0.0f, 1e-6f);

  for (int i = 1; i < 120; ++i) {
    const float x = static_cast<float>(i) * 0.1f;
    const float expected = std::exp(-x);
    const float actual = fast_exp_neg(x);
    EXPECT_NEAR(actual, expected, std::max(1e-4f, expected * 0.002f));
  }

  EXPECT_NEAR(fast_rsqrt(0.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_rsqrt(-5.0f), 0.0f, 1e-6f);
  for (float x : {0.01f, 0.25f, 1.0f, 2.5f, 16.0f, 128.0f, 1000.0f}) {
    const float expected = 1.0f / std::sqrt(x);
    const float actual = fast_rsqrt(x);
    EXPECT_NEAR(actual, expected, expected * 0.002f);
  }

  EXPECT_TRUE(std::isnan(fast_exp_neg(NAN)));
  EXPECT_NEAR(fast_exp_neg(INFINITY), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_exp_neg(-INFINITY), 1.0f, 1e-6f);
}

TEST(FastMath, Log2AccuracyAndGuards) {
  EXPECT_NEAR(fast_log2(0.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_log2(-1.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_log2(-100.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_log2(NAN), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_log2(INFINITY), 0.0f, 1e-6f);
  EXPECT_NEAR(fast_log2(-INFINITY), 0.0f, 1e-6f);

  for (int e = -10; e <= 10; ++e) {
    const float p = std::ldexp(1.0f, e);
    EXPECT_NEAR(fast_log2(p), static_cast<float>(e), 1e-6f);
  }

  // Subnormal fallback.
  const float sub = 1e-40f;
  EXPECT_NEAR(fast_log2(sub), std::log2(sub), 1e-3f);

  for (float x :
       {0.001f, 0.03f, 0.1f, 0.37f, 0.75f, 1.0f, 1.25f, 1.5f, 1.99f, 2.5f,
        3.14159f, 7.0f, 15.5f, 64.0f, 123.456f, 1000.0f, 1e6f}) {
    EXPECT_NEAR(fast_log2(x), std::log2(x), 1e-3f);
  }
}

}  // namespace esphome::elements::test
