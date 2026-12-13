#include <cmath>
#include <limits>

#include "smoothing.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ValueSmoother, NoneAndFirstSampleSnap) {
  ValueSmoother s;
  s.configure({SmoothingMode::SPRING, 0.4f, true});
  EXPECT_TRUE(s.enabled());

  // First sample snaps immediately.
  EXPECT_NEAR(s.update(10.0f, 0.02f, false), 10.0f, 1e-4f);
  EXPECT_TRUE(s.is_initialized());

  // read_only never mutates state.
  EXPECT_NEAR(s.update(50.0f, 0.05f, true), 10.0f, 1e-4f);
  EXPECT_NEAR(s.current(), 10.0f, 1e-4f);

  // Non-finite resets initialized state.
  EXPECT_TRUE(std::isnan(s.update(NAN, 0.02f, false)));
  EXPECT_FALSE(s.is_initialized());
  EXPECT_NEAR(s.update(25.0f, 0.02f, false), 25.0f, 1e-4f);
}

TEST(ValueSmoother, ExponentialLinearAndSpringConvergence) {
  // Exponential
  {
    ValueSmoother exp_s;
    exp_s.configure({SmoothingMode::EXPONENTIAL, 0.3f, true});
    EXPECT_NEAR(exp_s.update(0.0f, 0.02f, false), 0.0f, 1e-4f);
    float mid = exp_s.update(1.0f, 0.05f, false);
    EXPECT_GT(mid, 0.0f);
    EXPECT_LT(mid, 1.0f);
    for (int i = 0; i < 40; ++i) {
      mid = exp_s.update(1.0f, 0.05f, false);
    }
    EXPECT_NEAR(mid, 1.0f, 1e-3f);
  }

  // Linear with span
  {
    ValueSmoother lin_s;
    lin_s.configure({SmoothingMode::LINEAR, 1.0f, true});
    lin_s.set_range_span(100.0f);
    EXPECT_NEAR(lin_s.update(0.0f, 0.1f, false), 0.0f, 1e-4f);
    EXPECT_NEAR(lin_s.update(100.0f, 0.25f, false), 25.0f, 1e-2f);
    EXPECT_NEAR(lin_s.update(100.0f, 0.25f, false), 50.0f, 1e-2f);
    EXPECT_NEAR(lin_s.update(100.0f, 1.0f, false), 100.0f, 1e-2f);
  }

  // Spring (critically damped -> zero overshoot)
  {
    ValueSmoother spr_s;
    spr_s.configure({SmoothingMode::SPRING, 0.4f, false});
    spr_s.on_show(0.0f);  // Seeded from min when snap_on_show=false.
    EXPECT_TRUE(spr_s.is_initialized());
    float prev = 0.0f;
    for (int i = 0; i < 45; ++i) {
      float cur = spr_s.update(1.0f, 0.02f, false);
      EXPECT_GE(cur, prev - 1e-5f);
      EXPECT_LE(cur, 1.0001f);
      prev = cur;
    }
    EXPECT_NEAR(prev, 1.0f, 0.01f);
  }

  // Huge dt where fast_exp_neg(omega * dt) underflows to 0 must snap without
  // NaN.
  {
    ValueSmoother huge_spr;
    huge_spr.configure({SmoothingMode::SPRING, 0.4f, false});
    huge_spr.on_show(0.0f);
    const float out = huge_spr.update(100.0f, 1e38f, false);
    EXPECT_TRUE(std::isfinite(out));
    EXPECT_NEAR(out, 100.0f, 1e-4f);
  }
}

}  // namespace esphome::elements::test
