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

TEST(GraphElementTests, AreaFillBoundsAndLargeSeriesScratchOomSafety) {
  ElementComponent comp;
  GraphElement graph(&comp, nullptr);
  graph.set_style(GraphStyle::AREA);
  graph.set_line_width(0.0f);
  graph.set_show_current_dot(false);
  graph.set_fill_alpha(1.0f);
  graph.set_min(0.0f);
  graph.set_max(100.0f);
  graph.set_color(Color(0, 200, 255));

  // Partial history (4 of 11 slots): x_start = 0.5 + 15 * 7 / 10 = 11.0.
  // Pixel x=10 (px=10.5 < x_start) at y=0 (py=0.5, well above curve at y=15.5)
  // must stay unlit rather than painting a vertical artifact stripe at x_start.
  graph.set_max_samples(11);
  for (int i = 0; i < 4; ++i) graph.push_sample(0.0f);
  TestCanvas tc_left(16, 16);
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};
  FrameContext ro_ctx{.frame_time = 100, .dt = 0.0f, .read_only = true};
  graph.draw(tc_left.canvas, bounds, ro_ctx);
  EXPECT_EQ(tc_left.get_pixel(10, 0), Color::BLACK);
  EXPECT_EQ(tc_left.get_pixel(0, 12), Color::BLACK);

  // Narrow span near right edge (< 1px wide) must not bleed past x_end.
  GraphElement graph_right(&comp, nullptr);
  graph_right.set_style(GraphStyle::AREA);
  graph_right.set_line_width(0.0f);
  graph_right.set_show_current_dot(false);
  graph_right.set_fill_alpha(1.0f);
  graph_right.set_min(0.0f);
  graph_right.set_max(100.0f);
  graph_right.set_color(Color(0, 200, 255));
  graph_right.set_max_samples(30);
  graph_right.push_sample(100.0f);
  graph_right.push_sample(100.0f);
  TestCanvas tc_right(20, 16);
  graph_right.draw(tc_right.canvas, bounds, ro_ctx);
  EXPECT_EQ(tc_right.get_pixel(16, 8), Color::BLACK);

  // Large series (> 64 samples) must use RAMBuffer scratch and abort cleanly on
  // OOM rather than bypassing RAMAllocator with std::vector.
  GraphElement graph_large(&comp, nullptr);
  graph_large.set_style(GraphStyle::AREA);
  graph_large.set_line_width(0.0f);
  graph_large.set_show_current_dot(false);
  graph_large.set_fill_alpha(1.0f);
  graph_large.set_min(0.0f);
  graph_large.set_max(100.0f);
  graph_large.set_color(Color(0, 200, 255));
  graph_large.set_max_samples(80);
  for (int i = 0; i < 70; ++i) graph_large.push_sample(50.0f);

  FrameContext rw_ctx{.frame_time = 200, .dt = 0.0f, .read_only = false};
  TestCanvas tc_oom(16, 16);
  esphome::test::g_mock_ram_alloc_fail_after = 0;
  graph_large.draw(tc_oom.canvas, bounds, rw_ctx);
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  EXPECT_EQ(tc_oom.get_pixel(8, 12), Color::BLACK);

  TestCanvas tc_ok(16, 16);
  graph_large.draw(tc_ok.canvas, bounds, rw_ctx);
  EXPECT_GT(tc_ok.get_pixel(8, 12).b, 100);

  graph_large.on_hide();
}

TEST(GraphElementTests, DestroyedBeforeComponentTickDoesNotUseAfterFree) {
  ElementComponent comp;
  comp.set_enabled(true);
  MockDisplay disp(16, 16);
  comp.set_display(&disp);
  {
    auto graph = std::make_unique<GraphElement>(&comp, nullptr);
    comp.set_root(graph.get());
    graph->set_value(42.0f);
    graph->set_sample_interval(10);
    comp.setup();
    comp.set_root(nullptr);
    // graph destroyed here while background updater remains registered on comp.
  }
  comp.loop();
  comp.loop();
  EXPECT_TRUE(true);
}

TEST(GraphElementTests, ExtremeSpanAndSubPixelBarsDrawCleanly) {
  GraphElement g(nullptr, nullptr);
  g.set_style(GraphStyle::BARS);
  g.set_min(-3e38f);
  g.set_max(3e38f);
  g.set_color(Color(255, 255, 0));
  g.set_max_samples(4);
  g.push_sample(3e38f);

  TestCanvas c_sub(8, 8);
  g.draw(c_sub.canvas, Rect<float>{0.0f, 2.0f, 8.0f, 0.5f}, make_ctx(0));
  EXPECT_GT(c_sub.pixel_count_in(Rect<int>{0, 2, 8, 1}), 0);
  EXPECT_EQ(c_sub.pixel_count_in(Rect<int>{0, 0, 8, 2}), 0);

  TestCanvas c_full(8, 8);
  g.draw(c_full.canvas, Rect<float>{0.0f, 0.0f, 8.0f, 8.0f}, make_ctx(0));
  EXPECT_EQ(c_full.get_pixel(6, 1), Color(255, 255, 0));
}

TEST(GraphElementTests, AutoScaleGridColorLargeLineAndAreaEdgeCases) {
  // 1. Auto-scale (unset min/max) handles flat series & expanding dynamic
  // range plus grid_color midline.
  GraphElement auto_g(nullptr, nullptr);
  auto_g.set_background_color({0, 0, 0, 0});
  auto_g.set_grid_color({40, 40, 40, 0});
  auto_g.set_color(Color(0, 255, 0));
  auto_g.set_max_samples(4);
  auto_g.push_sample(50.0f);
  auto_g.push_sample(50.0f);

  TestCanvas c_flat(12, 12);
  auto_g.draw(c_flat.canvas, Rect<float>{0, 0, 12, 12}, make_ctx(0));
  EXPECT_EQ(c_flat.get_pixel(0, 6), Color(40, 40, 40));

  auto_g.push_sample(100.0f);
  TestCanvas c_scaled(12, 12);
  auto_g.draw(c_scaled.canvas, Rect<float>{0, 0, 12, 12}, make_ctx(1));
  EXPECT_GT(c_scaled.pixel_count_in(Rect<int>{0, 0, 12, 12}), 0);

  // 2. Empty & single-sample AREA graph do not crash or draw stale fill.
  GraphElement area_edge(nullptr, nullptr);
  area_edge.set_style(GraphStyle::AREA);
  area_edge.set_color(Color(0, 180, 255));
  area_edge.set_max_samples(4);
  TestCanvas c_empty(8, 8);
  area_edge.draw(c_empty.canvas, Rect<float>{0, 0, 8, 8}, make_ctx(0));
  EXPECT_EQ(c_empty.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);

  area_edge.push_sample(0.5f);
  TestCanvas c_single(8, 8);
  area_edge.draw(c_single.canvas, Rect<float>{0, 0, 8, 8}, make_ctx(1));
  EXPECT_GT(c_single.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);

  // 3. Large LINE graph (> 64 samples) draws cleanly across bounds.
  GraphElement line_large(nullptr, nullptr);
  line_large.set_style(GraphStyle::LINE);
  line_large.set_min(0.0f);
  line_large.set_max(100.0f);
  line_large.set_color(Color(255, 80, 0));
  line_large.set_max_samples(80);
  for (int i = 0; i < 80; ++i) {
    line_large.push_sample(static_cast<float>(i));
  }
  TestCanvas c_line(16, 16);
  line_large.draw(c_line.canvas, Rect<float>{0, 0, 16, 16}, make_ctx(0));
  EXPECT_GT(c_line.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
  line_large.on_hide();
}

}  // namespace esphome::elements::test
