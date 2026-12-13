#include <cmath>
#include <string>

#include "binding.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Binding, CurveAndFloatBinding) {
  static constexpr CurvePoint kCurve[] = {
      {0.0f, 0.1f},
      {50.0f, 0.3f},
      {200.0f, 0.5f},
  };
  EXPECT_NEAR(eval_curve(kCurve, 3, -10.0f), 0.1f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 25.0f), 0.2f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 125.0f), 0.4f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 500.0f), 0.5f, 1e-4f);
  EXPECT_TRUE(std::isnan(eval_curve(kCurve, 3, NAN)));

  float sensor_val = 0.0f;
  FloatBinding fb;
  fb.set_fn([&]() { return sensor_val; });
  fb.set_curve(kCurve, 3);
  EXPECT_NEAR(fb.eval_raw(), 0.1f, 1e-4f);
  sensor_val = 50.0f;
  EXPECT_NEAR(fb.eval(0.05f, false), 0.3f, 1e-4f);

  EXPECT_EQ(format_sensor_value("%.1f°", 21.36f), "21.4°");
  EXPECT_EQ(format_sensor_value("%.1f°", NAN), "");
}

TEST(Binding, ColorMapsAndColorBinding) {
  static constexpr ColorMapStop kStops[] = {
      {5.0f, Color(0, 0, 255)},
      {20.0f, Color(0, 255, 0)},
      {35.0f, Color(255, 0, 0)},
  };
  const ColorMap stepped(kStops, 3);
  EXPECT_EQ(stepped.eval(2.0f), Color(0, 0, 255));
  EXPECT_EQ(stepped.eval(5.0f), Color(0, 0, 255));
  EXPECT_EQ(stepped.eval(15.0f), Color(0, 255, 0));
  EXPECT_EQ(stepped.eval(40.0f), Color(255, 0, 0));

  static constexpr Color kRamp[] = {Color(0, 255, 0), Color(255, 0, 0)};
  const ColorScheme scheme(kRamp, 2);
  const ColorMap interp(&scheme, 400.0f, 1600.0f);
  EXPECT_EQ(interp.eval(400.0f), Color(0, 255, 0));
  EXPECT_EQ(interp.eval(1600.0f), Color(255, 0, 0));

  static constexpr ColorMapCase kCases[] = {
      {"AIR", Color(0, 200, 255)},
      {"CO2", Color(255, 128, 0)},
  };
  const ColorMap cases(kCases, 2, Color(255, 0, 0));
  EXPECT_EQ(cases.eval("AIR"), Color(0, 200, 255));
  EXPECT_EQ(cases.eval("CO2"), Color(255, 128, 0));
  EXPECT_EQ(cases.eval("OTHER"), Color(255, 0, 0));

  ColorBinding cb;
  cb.set_map(&stepped);
  EXPECT_EQ(cb.resolve_color(12.0f), Color(0, 255, 0));

  cb.set_float_source([]() { return 30.0f; });
  EXPECT_EQ(cb.resolve_color(12.0f), Color(255, 0, 0));

  cb.set_map(&cases);
  EXPECT_EQ(cb.resolve_color(NAN, "AIR"), Color(0, 200, 255));

  TextBinding tb;
  tb.set_static(std::string(128, 'X'));
  EXPECT_EQ(tb.static_text().size(), 128u);
  tb.set_fn([]() { return std::string("dyn"); });
  EXPECT_TRUE(tb.static_text().empty());
  EXPECT_LT(tb.static_text().capacity(), 128u);
  EXPECT_EQ(tb.eval(), "dyn");
}

}  // namespace esphome::elements::test
