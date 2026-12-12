#include <cmath>
#include <memory>

#include "graph_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(GraphElementTests, BackgroundSamplingRingBufferAndLifetimeSafety) {
  esphome::test::g_mock_millis = 1000;
  ElementComponent comp;
  float sensor_val = 10.0f;

  auto graph = std::make_unique<GraphElement>(&comp, nullptr);
  graph->set_sample_interval(100);
  graph->set_max_samples(4);
  graph->value_binding()->set_fn([&sensor_val]() { return sensor_val; });
  comp.set_root(graph.get());
  comp.setup();

  // Disabled component still executes background updaters for GraphElement.
  comp.set_enabled(false);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLED);

  for (int i = 0; i < 6; ++i) {
    sensor_val = static_cast<float>((i + 1) * 10);  // 10..60
    esphome::test::g_mock_millis = 1000 + static_cast<uint32_t>(i * 100);
    comp.loop();
  }

  // Ring buffer kept only the latest 4 samples in oldest -> newest order.
  ASSERT_TRUE(graph->sample_count() == 4);
  EXPECT_NEAR(graph->sample_at(0), 30.0f, 1e-4f);
  EXPECT_NEAR(graph->sample_at(1), 40.0f, 1e-4f);
  EXPECT_NEAR(graph->sample_at(2), 50.0f, 1e-4f);
  EXPECT_NEAR(graph->sample_at(3), 60.0f, 1e-4f);

  // NaN sample must not enter ring buffer.
  sensor_val = NAN;
  esphome::test::g_mock_millis = 1700;
  comp.loop();
  EXPECT_EQ(graph->sample_count(), 4u);

  // Destroying GraphElement while ElementComponent keeps looping must remain
  // completely safe (no dangling `this` invocation).
  comp.set_root(nullptr);
  graph.reset();
  esphome::test::g_mock_millis = 2000;
  comp.loop();
}

TEST(GraphElementTests, LineAreaBarsRenderingAndReadOnlySafety) {
  ElementComponent comp;
  GraphElement graph(&comp, nullptr);
  graph.set_max_samples(4);
  graph.set_min(0.0f);
  graph.set_max(100.0f);
  graph.set_color(Color(0, 220, 255));
  graph.push_sample(0.0f);
  graph.push_sample(50.0f);
  graph.push_sample(25.0f);
  graph.push_sample(100.0f);

  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};
  FrameContext ro_ctx{.frame_time = 9999, .dt = 0.0f, .read_only = true};

  // LINE style
  TestCanvas tc_line(16, 16);
  graph.draw(tc_line.canvas, bounds, ro_ctx);
  EXPECT_EQ(graph.sample_count(), 4u);
  int lit_line = 0;
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      if (tc_line.get_pixel(x, y).b > 50) ++lit_line;
    }
  }
  EXPECT_GT(lit_line, 4);

  // AREA style fills under the curve in addition to the top line.
  graph.set_style(GraphStyle::AREA);
  graph.set_fill_alpha(0.5f);
  TestCanvas tc_area(16, 16);
  graph.draw(tc_area.canvas, bounds, ro_ctx);
  int lit_area = 0;
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      if (tc_area.get_pixel(x, y).b > 20) ++lit_area;
    }
  }
  EXPECT_GT(lit_area, lit_line);

  // BARS style lights vertical bar columns proportional to sample height.
  graph.set_style(GraphStyle::BARS);
  TestCanvas tc_bars(16, 16);
  graph.draw(tc_bars.canvas, bounds, ro_ctx);
  // Oldest sample (0) is low at bottom row only; newest sample (100) reaches
  // top.
  EXPECT_EQ(tc_bars.get_pixel(0, 2), Color::BLACK);
  EXPECT_GT(tc_bars.get_pixel(14, 2).b, 150);
}

}  // namespace esphome::elements::test
