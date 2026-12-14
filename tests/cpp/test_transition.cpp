#include "element.h"
#include "esphome/core/hal.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "transition.h"

namespace esphome::elements::test {

namespace {

class SolidElement : public Element {
 public:
  SolidElement(ElementComponent* component, Element* parent, Color color)
      : Element(component, parent), color_(color) {}

  const char* get_type_name() const override { return "solid"; }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext&) override {
    canvas.fill_rect(bounds, color_);
  }

 private:
  Color color_;
};

}  // namespace

TEST(TransitionTests, ReverseTransitionPairsAndSymmetricTypes) {
  EXPECT_EQ(reverse_transition(TransitionType::NONE), TransitionType::NONE);
  EXPECT_EQ(reverse_transition(TransitionType::FADE), TransitionType::FADE);
  EXPECT_EQ(reverse_transition(TransitionType::FADE_BLACK),
            TransitionType::FADE_BLACK);
  EXPECT_EQ(reverse_transition(TransitionType::SLIDE_LEFT),
            TransitionType::SLIDE_RIGHT);
  EXPECT_EQ(reverse_transition(TransitionType::SLIDE_RIGHT),
            TransitionType::SLIDE_LEFT);
  EXPECT_EQ(reverse_transition(TransitionType::SLIDE_UP),
            TransitionType::SLIDE_DOWN);
  EXPECT_EQ(reverse_transition(TransitionType::COVER_LEFT),
            TransitionType::COVER_RIGHT);
  EXPECT_EQ(reverse_transition(TransitionType::REVEAL_UP),
            TransitionType::REVEAL_DOWN);
  EXPECT_EQ(reverse_transition(TransitionType::WIPE_UP_LEFT),
            TransitionType::WIPE_DOWN_RIGHT);
  EXPECT_EQ(reverse_transition(TransitionType::WIPE_UP_RIGHT),
            TransitionType::WIPE_DOWN_LEFT);
  EXPECT_EQ(reverse_transition(TransitionType::SPLIT_HORIZONTAL_OUT),
            TransitionType::SPLIT_HORIZONTAL_IN);
  EXPECT_EQ(reverse_transition(TransitionType::IRIS_OUT),
            TransitionType::IRIS_IN);
  EXPECT_EQ(reverse_transition(TransitionType::IRIS_IN),
            TransitionType::IRIS_OUT);
  EXPECT_EQ(reverse_transition(TransitionType::DIAMOND_OUT),
            TransitionType::DIAMOND_IN);
  EXPECT_EQ(reverse_transition(TransitionType::BOX_OUT),
            TransitionType::BOX_IN);
  EXPECT_EQ(reverse_transition(TransitionType::CLOCK_CW),
            TransitionType::CLOCK_CCW);
  EXPECT_EQ(reverse_transition(TransitionType::ZOOM_IN),
            TransitionType::ZOOM_OUT);
}

TEST(TransitionTests, EnableAndDisableEndpointsZeroBufferModes) {
  esphome::test::g_mock_millis = 1000;
  ElementComponent comp;
  SolidElement panel(&comp, nullptr, Color(0, 200, 100));
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};

  for (TransitionType mode :
       {TransitionType::SLIDE_LEFT, TransitionType::WIPE_RIGHT,
        TransitionType::SPLIT_HORIZONTAL_OUT}) {
    TransitionRunner runner(mode, 200, TransitionEasing::LINEAR, true);
    runner.start(-1, false, mode);
    ASSERT_TRUE(runner.is_active());

    // Enable: nullptr -> panel (midpoint shows both incoming panel and black).
    TestCanvas tc_en(16, 16);
    FrameContext mid{.frame_time = 1100, .dt = 0.05f, .read_only = false};
    runner.draw(nullptr, &panel, tc_en.canvas, bounds, mid);
    int lit = 0;
    int dark = 0;
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 16; ++x) {
        if (tc_en.get_pixel(x, y).g > 0) {
          ++lit;
        } else {
          ++dark;
        }
      }
    }
    EXPECT_GT(lit, 0);
    EXPECT_GT(dark, 0);

    // Disable: panel -> nullptr (midpoint retains outgoing panel & black).
    TestCanvas tc_dis(16, 16);
    runner.draw(&panel, nullptr, tc_dis.canvas, bounds, mid);
    int dis_lit = 0;
    int dis_dark = 0;
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 16; ++x) {
        if (tc_dis.get_pixel(x, y).g > 0) {
          ++dis_lit;
        } else {
          ++dis_dark;
        }
      }
    }
    EXPECT_GT(dis_lit, 0);
    EXPECT_GT(dis_dark, 0);
  }
}

TEST(TransitionTests, EnableAndDisableEndpointsSingleAndDualBufferModes) {
  esphome::test::g_mock_millis = 2000;
  ElementComponent comp;
  SolidElement panel(&comp, nullptr, Color(200, 100, 50));
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};

  // Single-buffered FADE_BLACK at 25% (outgoing still visible, dimming) and
  // 75% (incoming panel brightening from black).
  {
    TransitionRunner runner(TransitionType::FADE_BLACK, 400,
                            TransitionEasing::LINEAR, true);
    runner.start(-1, false, TransitionType::FADE_BLACK);
    TestCanvas tc_out(16, 16);
    runner.draw(
        &panel, nullptr, tc_out.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_GT(tc_out.get_pixel(8, 8).r, 0);
    EXPECT_LT(tc_out.get_pixel(8, 8).r, 200);

    TestCanvas tc_in(16, 16);
    runner.draw(
        nullptr, &panel, tc_in.canvas, bounds,
        FrameContext{.frame_time = 2300, .dt = 0.05f, .read_only = false});
    EXPECT_GT(tc_in.get_pixel(8, 8).r, 0);
    EXPECT_LT(tc_in.get_pixel(8, 8).r, 200);

    // PIXELATE & FLIP_HORIZONTAL safely draw black half without dereferencing
    // nullptr.
    runner.start(-1, false, TransitionType::PIXELATE);
    TestCanvas tc_pix(16, 16);
    runner.draw(
        &panel, nullptr, tc_pix.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_GT(tc_pix.get_pixel(8, 8).r, 0);
  }

  // Dual-buffered FADE and IRIS_OUT / IRIS_IN with nullptr endpoints.
  {
    TransitionRunner runner(TransitionType::FADE, 200, TransitionEasing::LINEAR,
                            true);
    runner.start(-1, false, TransitionType::FADE);
    TestCanvas tc_fade(16, 16);
    runner.draw(
        nullptr, &panel, tc_fade.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_GT(tc_fade.get_pixel(8, 8).r, 0);
    EXPECT_LT(tc_fade.get_pixel(8, 8).r, 200);

    // IRIS_OUT enabling: center is lit while corners remain dark at midpoint.
    runner.start(-1, false, TransitionType::IRIS_OUT);
    TestCanvas tc_iris_out(16, 16);
    runner.draw(
        nullptr, &panel, tc_iris_out.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_EQ(tc_iris_out.get_pixel(8, 8).r, 200);
    EXPECT_EQ(tc_iris_out.get_pixel(0, 0).r, 0);

    // IRIS_IN disabling: center remains lit while corners have gone dark.
    runner.start(-1, false, TransitionType::IRIS_IN);
    TestCanvas tc_iris_in(16, 16);
    runner.draw(
        &panel, nullptr, tc_iris_in.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_EQ(tc_iris_in.get_pixel(8, 8).r, 200);
    EXPECT_EQ(tc_iris_in.get_pixel(0, 0).r, 0);

    // DISSOLVE enabling mixes lit and black pixels across Bayer cells.
    runner.start(-1, false, TransitionType::DISSOLVE);
    TestCanvas tc_dis(16, 16);
    runner.draw(
        nullptr, &panel, tc_dis.canvas, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    int lit = 0;
    int dark = 0;
    for (int y = 0; y < 4; ++y) {
      for (int x = 0; x < 4; ++x) {
        if (tc_dis.get_pixel(x, y).r > 0) {
          ++lit;
        } else {
          ++dark;
        }
      }
    }
    EXPECT_GT(lit, 0);
    EXPECT_GT(dark, 0);
  }

  // RGB565 destination surface also exercises IRIS_OUT composite_mask row
  // reads.
  {
    TransitionRunner runner(TransitionType::IRIS_OUT, 200,
                            TransitionEasing::LINEAR, false);
    runner.start(-1, false, TransitionType::IRIS_OUT);
    Surface rgb565_surface;
    ASSERT_TRUE(rgb565_surface.resize(16, 16, Surface::Format::RGB565));
    rgb565_surface.clear({0, 0, 0, 255});
    SurfacePool pool;
    Canvas c(rgb565_surface, &pool);
    runner.draw(
        nullptr, &panel, c, bounds,
        FrameContext{.frame_time = 2100, .dt = 0.05f, .read_only = false});
    EXPECT_GT(rgb565_surface.get_pixel(8, 8).r, 180);
    EXPECT_EQ(rgb565_surface.get_pixel(0, 0).r, 0);
  }
}

}  // namespace esphome::elements::test
