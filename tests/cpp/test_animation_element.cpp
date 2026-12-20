#include <vector>

#include "animation_3d.h"
#include "animation_element.h"
#include "animation_fractal.h"
#include "animation_sdf.h"
#include "animation_shader.h"
#include "animation_simulation.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

const Color kPalette[] = {
    {0, 0, 0},
    {255, 64, 0},
    {255, 255, 255},
};
const ColorScheme kScheme(kPalette, 3);

const Vec3 kCubeVerts[8] = {
    {-0.577350f, -0.577350f, -0.577350f}, {0.577350f, -0.577350f, -0.577350f},
    {0.577350f, 0.577350f, -0.577350f},   {-0.577350f, 0.577350f, -0.577350f},
    {-0.577350f, -0.577350f, 0.577350f},  {0.577350f, -0.577350f, 0.577350f},
    {0.577350f, 0.577350f, 0.577350f},    {-0.577350f, 0.577350f, 0.577350f},
};
const Edge kCubeEdges[12] = {
    {0, 1}, {1, 2}, {2, 3}, {0, 3}, {4, 5}, {5, 6},
    {6, 7}, {4, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7},
};
const Face kCubeFaces[12] = {
    {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {0, 4, 7}, {0, 7, 3},
    {2, 1, 0}, {2, 0, 3}, {3, 7, 6}, {3, 6, 2}, {6, 7, 4}, {6, 4, 5},
};
const Vec3 kCubeNormals[12] = {
    {0.0f, -1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},  {-1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},  {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, 1.0f},
};
const FaceEdges kCubeFaceEdges[12] = {
    {0, 9, NO_EDGE},  {NO_EDGE, 4, 8},  {1, 10, NO_EDGE}, {NO_EDGE, 5, 9},
    {8, 7, NO_EDGE},  {NO_EDGE, 11, 3}, {1, 0, NO_EDGE},  {NO_EDGE, 3, 2},
    {11, 6, NO_EDGE}, {NO_EDGE, 10, 2}, {6, 7, NO_EDGE},  {NO_EDGE, 4, 5},
};

const Vec3 kOctVerts[6] = {
    {1.0f, 0.0f, 0.0f},  {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
    {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, -1.0f},
};
const Edge kOctEdges[12] = {
    {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 2}, {1, 3},
    {1, 4}, {1, 5}, {2, 4}, {2, 5}, {3, 4}, {3, 5},
};
const Face kOctFaces[8] = {
    {2, 4, 0}, {1, 2, 5}, {0, 4, 3}, {3, 4, 1},
    {1, 5, 3}, {2, 1, 4}, {0, 5, 2}, {3, 5, 0},
};
const Vec3 kOctNormals[8] = {
    {0.577350f, 0.577350f, 0.577350f},    {-0.577350f, 0.577350f, -0.577350f},
    {0.577350f, -0.577350f, 0.577350f},   {-0.577350f, -0.577350f, 0.577350f},
    {-0.577350f, -0.577350f, -0.577350f}, {-0.577350f, 0.577350f, 0.577350f},
    {0.577350f, 0.577350f, -0.577350f},   {0.577350f, -0.577350f, -0.577350f},
};

template <typename T>
void verify_animation_bounds(elements_test::TestContext& _ctx, T& anim,
                             bool check_pixels) {
  anim.set_color_scheme(&kScheme);
  anim.set_speed(1.5f);

  TestCanvas canvas(32, 32);
  esphome::test::g_mock_millis = 100;
  anim.update_visibility(true);
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 32, 32},
                              make_ctx(100, 0.05f));
  esphome::test::g_mock_millis = 500;
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 32, 32},
                              make_ctx(500, 0.05f));
  esphome::test::g_mock_millis = 2500;
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 32, 32},
                              make_ctx(2500, 0.05f));
  if (check_pixels) {
    int count = canvas.pixel_count_in(Rect<int>{0, 0, 32, 32});
    if (count == 0) {
      elements_test::record_failure(
          _ctx, __FILE__, __LINE__,
          std::string("No pixels drawn for ") + anim.get_type_name());
    }
  }

  canvas.clear();
  Rect<float> inset{6, 5, 18, 16};
  esphome::test::g_mock_millis = 900;
  anim.AnimationElement::draw(canvas, inset, make_ctx(900, 0.05f));
  EXPECT_FALSE(canvas.has_pixels_outside(inset));

  anim.update_visibility(false);
}

}  // namespace

TEST(AnimationElement, TimingAndDefaultColorScheme) {
  float captured_time = -1.0f;
  CustomAnimationElement anim(nullptr, nullptr);
  anim.set_speed(2.0f);
  anim.set_draw(
      [&](CustomAnimationElement&, Canvas& c, const Rect<float>& b, float t) {
        captured_time = t;
        c.set_pixel(static_cast<int>(b.x), static_cast<int>(b.y), Color::WHITE);
      });

  esphome::test::g_mock_millis = 1000;
  anim.update_visibility(true);
  esphome::test::g_mock_millis = 2500;
  TestCanvas canvas(16, 16);
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 16, 16},
                              make_ctx(2500, 0.05f));
  EXPECT_NEAR(captured_time, 3.0f, 0.01f);
  EXPECT_EQ(canvas.get_pixel(0, 0), Color::WHITE);

  // Default custom draw (Lissajous) and when condition predicate
  CustomAnimationElement lissajous(nullptr, nullptr);
  EXPECT_TRUE(lissajous.is_active());
  lissajous.set_condition([](Element&) { return false; });
  EXPECT_FALSE(lissajous.is_active());
  verify_animation_bounds(_ctx, lissajous, true);

  // Default color_scheme renders a smooth multi-step black-to-white gradient.
  struct InspectableWave : public WaveAnimationElement {
    using WaveAnimationElement::WaveAnimationElement;
    Color sample(float p) const { return get_color_(p); }
  };
  InspectableWave wave(nullptr, nullptr);
  EXPECT_EQ(wave.sample(0.0f), Color(0, 0, 0));
  EXPECT_EQ(wave.sample(1.0f), Color(255, 255, 255));
  const Color mid = wave.sample(0.5f);
  EXPECT_EQ(mid.r, mid.g);
  EXPECT_EQ(mid.g, mid.b);
  EXPECT_GT(mid.r, 100);
  EXPECT_LT(mid.r, 160);

  TestCanvas wave_canvas(32, 32);
  wave.draw(wave_canvas, Rect<float>{0, 0, 32, 32}, 1.0f, make_ctx(1000));
  bool seen[256] = {};
  int mid_shades = 0;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      const Color c = wave_canvas.get_pixel(x, y);
      EXPECT_EQ(c.r, c.g);
      EXPECT_EQ(c.g, c.b);
      if (c.r > 0 && c.r < 255 && !seen[c.r]) {
        seen[c.r] = true;
        ++mid_shades;
      }
    }
  }
  EXPECT_GT(mid_shades, 8);
}

TEST(AnimationElement, AllProceduralAnimationsRenderInsideBounds) {
  {
    MetaballsAnimationElement a(nullptr, nullptr);
    a.set_count(3);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    PlasmaAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    RipplesAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    SpiralAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    VoronoiAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    InterferenceAnimationElement a(nullptr, nullptr);
    a.set_count(3);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    FractalAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    MatrixAnimationElement a(nullptr, nullptr);
    a.set_density(0.8f);
    a.set_length(6.0f);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    FireAnimationElement a(nullptr, nullptr);
    a.set_strength(0.95f);
    a.set_cooling(0.02f);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    TunnelAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    WaveAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    StarsAnimationElement a(nullptr, nullptr);
    a.set_density(0.3f);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    LorenzAnimationElement a(nullptr, nullptr);
    a.set_length(80);
    a.set_sigma(10.0f);
    a.set_rho(28.0f);
    a.set_beta(8.0f / 3.0f);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    CausticsAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    ClockworkAnimationElement a(nullptr, nullptr);
    a.set_count(3);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    FrizzleAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    SpectralAnimationElement a(nullptr, nullptr);
    a.set_length(8.0f);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    SplatterAnimationElement a(nullptr, nullptr);
    a.set_count(3);
    verify_animation_bounds(_ctx, a, true);
  }
  {
    BlackholeAnimationElement a(nullptr, nullptr);
    verify_animation_bounds(_ctx, a, true);
  }
}

TEST(FractalAnimationElement, AllFormulasAndColoringsRenderCleanly) {
  static constexpr Color kSparsePalette[] = {
      {0, 0, 0},
      {0, 0, 0},
      {128, 0, 255},
      {255, 220, 0},
  };
  const ColorScheme sparse_scheme(kSparsePalette, 4);

  const FractalFormula formulas[] = {
      FractalFormula::JULIA,      FractalFormula::MANDELBROT,
      FractalFormula::SIERPINSKI, FractalFormula::TREE,
      FractalFormula::NEWTON,     FractalFormula::KOCH,
  };
  const FractalColoring colorings[] = {
      FractalColoring::SMOOTH,
      FractalColoring::ORBIT_TRAP,
  };

  const Rect<float> full_bounds{0.0f, 0.0f, 32.0f, 32.0f};
  for (FractalFormula formula : formulas) {
    for (FractalColoring coloring : colorings) {
      FractalAnimationElement anim(nullptr, nullptr);
      anim.set_color_scheme(&sparse_scheme);
      anim.set_formula(formula);
      anim.set_coloring(coloring);
      esphome::test::g_mock_millis = 1000u;
      anim.update_visibility(true);

      TestCanvas c1(32, 32);
      anim.draw(c1, full_bounds, 1.5f, make_ctx(2500u, 0.05f, false));
      int dark = 0;
      int bright = 0;
      for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
          const Color p = c1.get_pixel(x, y);
          const int peak = std::max({p.r, p.g, p.b});
          if (peak <= 16) ++dark;
          if (peak >= 128) ++bright;
        }
      }
      EXPECT_GT(dark, 0);
      EXPECT_GT(bright, 0);

      // Read-only rendering must match and leave frame time untouched.
      TestCanvas c_ro(32, 32);
      anim.AnimationElement::draw(c_ro, full_bounds,
                                  make_ctx(2500u, 0.05f, true));
      TestCanvas c_rw(32, 32);
      anim.AnimationElement::draw(c_rw, full_bounds,
                                  make_ctx(2500u, 0.05f, false));
      for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
          EXPECT_EQ(c_ro.get_pixel(x, y), c_rw.get_pixel(x, y));
        }
      }

      // Clipped sub-viewport (exercises Julia non-symmetry fallback as well).
      TestCanvas c_clip(32, 32);
      const Rect<int> clip_rect{4, 5, 16, 12};
      {
        auto clip = c_clip.canvas.push_clip(clip_rect);
        (void)clip;
        anim.draw(c_clip.canvas, full_bounds, 1.5f, make_ctx(2500u));
      }
      EXPECT_FALSE(c_clip.has_pixels_outside(clip_rect));

      // Degenerate bounds draw nothing.
      TestCanvas c_empty(16, 16);
      anim.draw(c_empty, Rect<float>{0.0f, 0.0f, 0.0f, 16.0f}, 1.5f,
                make_ctx());
      EXPECT_EQ(c_empty.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
    }
  }
}

TEST(FractalAnimationElement, NewtonUsesThreeRootColorBands) {
  static constexpr Color kRgbRoots[] = {
      {255, 0, 0},
      {0, 255, 0},
      {0, 0, 255},
  };
  const ColorScheme rgb_scheme(kRgbRoots, 3);
  const Rect<float> full_bounds{0.0f, 0.0f, 32.0f, 32.0f};

  for (FractalColoring coloring :
       {FractalColoring::SMOOTH, FractalColoring::ORBIT_TRAP}) {
    FractalAnimationElement anim(nullptr, nullptr);
    anim.set_color_scheme(&rgb_scheme);
    anim.set_formula(FractalFormula::NEWTON);
    anim.set_coloring(coloring);
    esphome::test::g_mock_millis = 1000u;
    anim.update_visibility(true);

    TestCanvas canvas(32, 32);
    anim.draw(canvas, full_bounds, 1.5f, make_ctx(2500u));
    int red = 0;
    int green = 0;
    int blue = 0;
    int dark = 0;
    for (int y = 0; y < 32; ++y) {
      for (int x = 0; x < 32; ++x) {
        const Color p = canvas.get_pixel(x, y);
        if (p.r > 100 && p.r > p.g * 2 && p.r > p.b * 2) ++red;
        if (p.g > 100 && p.g > p.r * 2 && p.g > p.b * 2) ++green;
        if (p.b > 100 && p.b > p.r * 2 && p.b > p.g * 2) ++blue;
        if (std::max({p.r, p.g, p.b}) <= 16) ++dark;
      }
    }
    EXPECT_GT(red, 0);
    EXPECT_GT(green, 0);
    EXPECT_GT(blue, 0);
    EXPECT_GT(dark, 0);
  }
}

TEST(FractalAnimationElement, SierpinskiAndKochHaveNoWrapJumps) {
  static constexpr Color kPalette[] = {
      {0, 0, 0},
      {200, 50, 0},
      {255, 220, 60},
  };
  const ColorScheme scheme(kPalette, 3);
  const Rect<float> full_bounds{0.0f, 0.0f, 32.0f, 32.0f};
  constexpr uint32_t kStartMs = 1000u;
  const float seed_offset = animation_noise(1, 0, kStartMs);

  auto frame_mad = [](const TestCanvas& a, const TestCanvas& b) -> float {
    float sum = 0.0f;
    for (int y = 0; y < 32; ++y) {
      for (int x = 0; x < 32; ++x) {
        const Color ca = a.get_pixel(x, y);
        const Color cb = b.get_pixel(x, y);
        sum += std::fabs(static_cast<float>(ca.r) - static_cast<float>(cb.r));
        sum += std::fabs(static_cast<float>(ca.g) - static_cast<float>(cb.g));
        sum += std::fabs(static_cast<float>(ca.b) - static_cast<float>(cb.b));
      }
    }
    return sum / (32.0f * 32.0f * 3.0f);
  };

  for (FractalColoring coloring :
       {FractalColoring::SMOOTH, FractalColoring::ORBIT_TRAP}) {
    // Sierpinski: exact 2.4s zoom+sway period and smooth across u: 1 -> 0 wrap.
    {
      FractalAnimationElement anim(nullptr, nullptr);
      anim.set_color_scheme(&scheme);
      anim.set_formula(FractalFormula::SIERPINSKI);
      anim.set_coloring(coloring);
      esphome::test::g_mock_millis = kStartMs;
      anim.update_visibility(true);

      TestCanvas c0(32, 32), c1(32, 32);
      anim.draw(c0, full_bounds, 0.5f, make_ctx(kStartMs + 500u));
      anim.draw(c1, full_bounds, 0.5f + 2.4f, make_ctx(kStartMs + 2900u));
      EXPECT_LE(frame_mad(c0, c1), 1.0f);

      const float t_wrap = (1.0f - seed_offset) * 2.4f;
      TestCanvas c_before(32, 32), c_after(32, 32);
      anim.draw(c_before, full_bounds, t_wrap - 0.01f, make_ctx(kStartMs));
      anim.draw(c_after, full_bounds, t_wrap + 0.01f, make_ctx(kStartMs));
      EXPECT_LT(frame_mad(c_before, c_after), 6.0f);

      TestCanvas buffers[2] = {TestCanvas(32, 32), TestCanvas(32, 32)};
      anim.draw(buffers[0], full_bounds, 0.0f, make_ctx(kStartMs));
      float sum_mad = 0.0f;
      float max_mad = 0.0f;
      for (int i = 1; i <= 48; ++i) {
        const float t = static_cast<float>(i) * 0.1f;
        TestCanvas& prev = buffers[(i - 1) & 1];
        TestCanvas& curr = buffers[i & 1];
        curr.clear();
        anim.draw(curr, full_bounds, t, make_ctx(kStartMs));
        const float mad = frame_mad(prev, curr);
        sum_mad += mad;
        max_mad = std::max(max_mad, mad);
      }
      const float avg_mad = sum_mad / 48.0f;
      EXPECT_GT(avg_mad, 0.0f);
      EXPECT_LT(max_mad, avg_mad * 2.0f);
    }

    // Koch: exact 6.0s 3-fold symmetry+breath period and smooth across rot 2*pi
    // wrap.
    {
      FractalAnimationElement anim(nullptr, nullptr);
      anim.set_color_scheme(&scheme);
      anim.set_formula(FractalFormula::KOCH);
      anim.set_coloring(coloring);
      esphome::test::g_mock_millis = kStartMs;
      anim.update_visibility(true);

      TestCanvas c0(32, 32), c1(32, 32);
      anim.draw(c0, full_bounds, 0.5f, make_ctx(kStartMs + 500u));
      anim.draw(c1, full_bounds, 0.5f + 6.0f, make_ctx(kStartMs + 6500u));
      EXPECT_LE(frame_mad(c0, c1), 1.0f);

      const float t_wrap = (1.0f - seed_offset) * 18.0f;
      TestCanvas c_before(32, 32), c_after(32, 32);
      anim.draw(c_before, full_bounds, t_wrap - 0.01f, make_ctx(kStartMs));
      anim.draw(c_after, full_bounds, t_wrap + 0.01f, make_ctx(kStartMs));
      EXPECT_LT(frame_mad(c_before, c_after), 4.0f);
    }
  }
}

TEST(ClockworkAnimationElement,
     SeedVariesAcrossActivationsAndStaysDeterministic) {
  static constexpr Color kGearPalette[] = {
      {0, 0, 0},
      {255, 64, 0},
      {0, 229, 255},
      {224, 64, 251},
  };
  const ColorScheme gear_scheme(kGearPalette, 4);
  const Rect<float> bounds{0.0f, 0.0f, 32.0f, 32.0f};

  auto render_at = [&](uint32_t seed_ms, bool read_only) {
    ClockworkAnimationElement anim(nullptr, nullptr);
    anim.set_color_scheme(&gear_scheme);
    anim.set_count(3);
    esphome::test::g_mock_millis = seed_ms;
    anim.update_visibility(true);
    TestCanvas c(32, 32);
    anim.draw(c, bounds, 1.0f, make_ctx(seed_ms + 1000u, 0.05f, read_only));
    return c;
  };

  TestCanvas a1 = render_at(1000u, false);
  TestCanvas a2 = render_at(1000u, false);
  TestCanvas a_ro = render_at(1000u, true);
  TestCanvas b = render_at(12345u, false);

  int diff_same = 0;
  int diff_ro = 0;
  int diff_seed = 0;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      const Color p1 = a1.get_pixel(x, y);
      const Color p2 = a2.get_pixel(x, y);
      const Color pr = a_ro.get_pixel(x, y);
      const Color pb = b.get_pixel(x, y);
      if (p1 != p2) ++diff_same;
      if (p1 != pr) ++diff_ro;
      if (p1 != pb) ++diff_seed;
    }
  }
  EXPECT_EQ(diff_same, 0);
  EXPECT_EQ(diff_ro, 0);
  EXPECT_GT(diff_seed, 50);

  // Verify clipping guard.
  ClockworkAnimationElement clipped(nullptr, nullptr);
  clipped.set_color_scheme(&gear_scheme);
  clipped.set_count(3);
  esphome::test::g_mock_millis = 1000u;
  clipped.update_visibility(true);
  TestCanvas c_clip(32, 32);
  const Rect<int> clip_rect{4, 4, 16, 16};
  {
    auto clip = c_clip.canvas.push_clip(clip_rect);
    (void)clip;
    clipped.draw(c_clip.canvas, bounds, 1.0f, make_ctx(2000u));
  }
  EXPECT_FALSE(c_clip.has_pixels_outside(clip_rect));
}

TEST(SolidAnimationElement, WireHiddenSolidAndDegenerateBounds) {
  const SolidMode modes[] = {SolidMode::WIRE, SolidMode::HIDDEN,
                             SolidMode::SOLID};
  for (SolidMode mode : modes) {
    SolidAnimationElement solid(nullptr, nullptr);
    solid.set_color_scheme(&kScheme);
    solid.set_points(kCubeVerts, 8);
    solid.set_edges(kCubeEdges, 12);
    solid.set_faces(kCubeFaces, kCubeNormals, 12);
    solid.set_face_edges(kCubeFaceEdges, 12);
    solid.set_mode(mode);

    TestCanvas canvas(32, 32);
    Rect<float> inset{4, 3, 20, 22};
    solid.draw(canvas, inset, 1.0f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(inset), 0);
    EXPECT_FALSE(canvas.has_pixels_outside(inset));

    // Empty and 0-size bounds safely no-op
    canvas.clear();
    solid.draw(canvas, Rect<float>{0, 0, 0, 10}, 1.0f, make_ctx());
    EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 32, 32}), 0);
  }
}

TEST(SolidAnimationElement, InterleavedDepthBufferIsolation) {
  SolidAnimationElement cube(nullptr, nullptr);
  cube.set_color_scheme(&kScheme);
  cube.set_points(kCubeVerts, 8);
  cube.set_edges(kCubeEdges, 12);
  cube.set_faces(kCubeFaces, kCubeNormals, 12);
  cube.set_mode(SolidMode::SOLID);

  SolidAnimationElement oct(nullptr, nullptr);
  oct.set_color_scheme(&kScheme);
  oct.set_points(kOctVerts, 6);
  oct.set_edges(kOctEdges, 12);
  oct.set_faces(kOctFaces, kOctNormals, 8);
  oct.set_mode(SolidMode::SOLID);

  TestCanvas alone(32, 32);
  TestCanvas interleaved(32, 32);
  Rect<float> full{0, 0, 32, 32};

  cube.draw(alone, full, 0.7f, make_ctx());
  oct.draw(interleaved, full, 1.9f, make_ctx());
  interleaved.clear();
  cube.draw(interleaved, full, 0.7f, make_ctx());

  int mismatches = 0;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      if (alone.get_pixel(x, y) != interleaved.get_pixel(x, y)) {
        mismatches++;
      }
    }
  }
  EXPECT_EQ(mismatches, 0);
}

TEST(AnimationElement, InterferenceCountAndSpectralLengthAffectOutput) {
  Rect<float> bounds{0, 0, 16, 16};

  InterferenceAnimationElement i1(nullptr, nullptr);
  i1.set_color_scheme(&kScheme);
  i1.set_count(1);
  TestCanvas d1(16, 16);
  i1.draw(d1, bounds, 0.5f, make_ctx());

  InterferenceAnimationElement i4(nullptr, nullptr);
  i4.set_color_scheme(&kScheme);
  i4.set_count(4);
  TestCanvas d4(16, 16);
  i4.draw(d4, bounds, 0.5f, make_ctx());

  int diff_interference = 0;
  for (int y = 0; y < 16; y++) {
    for (int x = 0; x < 16; x++) {
      if (d1.get_pixel(x, y) != d4.get_pixel(x, y)) diff_interference++;
    }
  }
  EXPECT_GT(diff_interference, 0);

  SpectralAnimationElement s_short(nullptr, nullptr);
  s_short.set_color_scheme(&kScheme);
  s_short.set_length(2.0f);
  TestCanvas ds(16, 16);
  s_short.draw(ds, bounds, 0.5f, make_ctx());

  SpectralAnimationElement s_long(nullptr, nullptr);
  s_long.set_color_scheme(&kScheme);
  s_long.set_length(24.0f);
  TestCanvas dl(16, 16);
  s_long.draw(dl, bounds, 0.5f, make_ctx());

  int diff_spectral = 0;
  for (int y = 0; y < 16; y++) {
    for (int x = 0; x < 16; x++) {
      if (ds.get_pixel(x, y) != dl.get_pixel(x, y)) diff_spectral++;
    }
  }
  EXPECT_GT(diff_spectral, 0);
}

TEST(AnimationElement, DtSteppingAndReadOnlyIsolation) {
  const Rect<float> bounds{0, 0, 16, 16};

  // Fire does not advance on dt==0 or read_only snapshots after seeding.
  FireAnimationElement fire(nullptr, nullptr);
  fire.set_color_scheme(&kScheme);
  esphome::test::g_mock_millis = 100;
  fire.update_visibility(true);
  TestCanvas d_fire1(16, 16);
  fire.AnimationElement::draw(d_fire1, bounds, make_ctx(100, 0.05f, false));
  EXPECT_GT(d_fire1.pixel_count_in(bounds), 0);

  TestCanvas d_fire_ro(16, 16);
  fire.AnimationElement::draw(d_fire_ro, bounds, make_ctx(5000, 0.5f, true));
  TestCanvas d_fire_zero(16, 16);
  fire.AnimationElement::draw(d_fire_zero, bounds, make_ctx(200, 0.0f, false));
  int fire_diff = 0;
  for (int y = 0; y < 16; y++) {
    for (int x = 0; x < 16; x++) {
      if (d_fire1.get_pixel(x, y) != d_fire_ro.get_pixel(x, y) ||
          d_fire1.get_pixel(x, y) != d_fire_zero.get_pixel(x, y)) {
        fire_diff++;
      }
    }
  }
  EXPECT_EQ(fire_diff, 0);

  // Lorenz pushes points only when !read_only and dt >= kLorenzStep.
  LorenzAnimationElement lorenz(nullptr, nullptr);
  lorenz.set_color_scheme(&kScheme);
  esphome::test::g_mock_millis = 100;
  lorenz.update_visibility(true);
  TestCanvas d_lor0(16, 16);
  // dt=0 leaves < 2 points (0px drawn)
  lorenz.AnimationElement::draw(d_lor0, bounds, make_ctx(100, 0.0f, false));
  EXPECT_EQ(d_lor0.pixel_count_in(bounds), 0);
  // read_only also leaves simulation untouched
  lorenz.AnimationElement::draw(d_lor0, bounds, make_ctx(500, 0.5f, true));
  EXPECT_EQ(d_lor0.pixel_count_in(bounds), 0);
  // dt=0.05f advances 2 steps -> draws line
  lorenz.AnimationElement::draw(d_lor0, bounds, make_ctx(150, 0.05f, false));
  EXPECT_GT(d_lor0.pixel_count_in(bounds), 0);
}

TEST(AnimationElement, HoistedAnimationsLargeCountsAndWideBounds) {
  {
    TestCanvas canvas(80, 16);
    Rect<float> wide{0, 0, 80, 16};

    MetaballsAnimationElement metaballs(nullptr, nullptr);
    metaballs.set_color_scheme(&kScheme);
    metaballs.set_count(20);
    metaballs.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    RipplesAnimationElement ripples(nullptr, nullptr);
    ripples.set_color_scheme(&kScheme);
    ripples.set_count(20);
    ripples.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    VoronoiAnimationElement voronoi(nullptr, nullptr);
    voronoi.set_color_scheme(&kScheme);
    voronoi.set_count(20);
    voronoi.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    PlasmaAnimationElement plasma(nullptr, nullptr);
    plasma.set_color_scheme(&kScheme);
    plasma.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    WaveAnimationElement wave(nullptr, nullptr);
    wave.set_color_scheme(&kScheme);
    wave.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    SpectralAnimationElement spectral(nullptr, nullptr);
    spectral.set_color_scheme(&kScheme);
    spectral.set_length(12.0f);
    spectral.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);

    canvas.clear();
    StarsAnimationElement stars(nullptr, nullptr);
    stars.set_color_scheme(&kScheme);
    stars.set_density(0.4f);
    stars.draw(canvas, wide, 0.4f, make_ctx());
    EXPECT_GT(canvas.pixel_count_in(wide), 0);
  }
}

TEST(AnimationElement, FaceEdgesAdjacencyAndHideBufferRelease) {
  const Rect<float> bounds{0, 0, 24, 24};
  for (SolidMode mode : {SolidMode::SOLID, SolidMode::HIDDEN}) {
    SolidAnimationElement indexed_solid(nullptr, nullptr);
    indexed_solid.set_color_scheme(&kScheme);
    indexed_solid.set_points(kCubeVerts, 8);
    indexed_solid.set_edges(kCubeEdges, 12);
    indexed_solid.set_faces(kCubeFaces, kCubeNormals, 12);
    indexed_solid.set_face_edges(kCubeFaceEdges, 12);
    indexed_solid.set_mode(mode);

    TestCanvas d_indexed(24, 24);
    indexed_solid.draw(d_indexed, bounds, 0.35f, make_ctx());
    EXPECT_GT(d_indexed.pixel_count_in(bounds), 0);

    // Releasing scratch buffers on hide still renders identically after
    // re-show.
    indexed_solid.update_visibility(true);
    indexed_solid.update_visibility(false);
    indexed_solid.update_visibility(true);
    TestCanvas d_reshow(24, 24);
    indexed_solid.draw(d_reshow, bounds, 0.35f, make_ctx());
    int reshow_diff = 0;
    for (int y = 0; y < 24; y++) {
      for (int x = 0; x < 24; x++) {
        if (d_indexed.get_pixel(x, y) != d_reshow.get_pixel(x, y))
          reshow_diff++;
      }
    }
    EXPECT_EQ(reshow_diff, 0);
  }

  // Missing face_edges_ draws faces cleanly without crashing.
  SolidAnimationElement no_face_edges(nullptr, nullptr);
  no_face_edges.set_color_scheme(&kScheme);
  no_face_edges.set_points(kCubeVerts, 8);
  no_face_edges.set_edges(kCubeEdges, 12);
  no_face_edges.set_faces(kCubeFaces, kCubeNormals, 12);
  no_face_edges.set_mode(SolidMode::SOLID);
  TestCanvas d_no_fe(24, 24);
  no_face_edges.draw(d_no_fe, bounds, 0.35f, make_ctx());
  EXPECT_GT(d_no_fe.pixel_count_in(bounds), 0);

  // Stateful animations release buffers on hide and reinitialize cleanly on
  // show.
  const Rect<float> sim_bounds{0, 0, 16, 16};
  FireAnimationElement fire(nullptr, nullptr);
  fire.set_color_scheme(&kScheme);
  esphome::test::g_mock_millis = 100;
  fire.update_visibility(true);
  TestCanvas d_fire(16, 16);
  fire.AnimationElement::draw(d_fire, sim_bounds, make_ctx(100, 0.05f, false));
  EXPECT_GT(d_fire.pixel_count_in(sim_bounds), 0);
  fire.update_visibility(false);
  fire.update_visibility(true);
  d_fire.clear();
  fire.AnimationElement::draw(d_fire, sim_bounds, make_ctx(150, 0.05f, false));
  EXPECT_GT(d_fire.pixel_count_in(sim_bounds), 0);

  LorenzAnimationElement lorenz(nullptr, nullptr);
  lorenz.set_color_scheme(&kScheme);
  lorenz.update_visibility(true);
  TestCanvas d_lorenz(16, 16);
  lorenz.AnimationElement::draw(d_lorenz, sim_bounds,
                                make_ctx(150, 0.05f, false));
  EXPECT_GT(d_lorenz.pixel_count_in(sim_bounds), 0);
  lorenz.update_visibility(false);
  lorenz.update_visibility(true);
  d_lorenz.clear();
  lorenz.AnimationElement::draw(d_lorenz, sim_bounds,
                                make_ctx(200, 0.05f, false));
  EXPECT_GT(d_lorenz.pixel_count_in(sim_bounds), 0);

  SplatterAnimationElement splatter(nullptr, nullptr);
  splatter.set_color_scheme(&kScheme);
  splatter.update_visibility(true);
  TestCanvas d_splatter(16, 16);
  splatter.AnimationElement::draw(d_splatter, sim_bounds,
                                  make_ctx(200, 0.05f, false));
  splatter.update_visibility(false);
  splatter.update_visibility(true);
  splatter.AnimationElement::draw(d_splatter, sim_bounds,
                                  make_ctx(250, 0.05f, false));
}

TEST(AnimationElement, MillisRolloverAndBehindStartTime) {
  float seen_time = -1.0f;
  CustomAnimationElement anim(nullptr, nullptr);
  anim.set_draw([&](CustomAnimationElement&, Canvas&, const Rect<float>&,
                    float t) { seen_time = t; });

  esphome::test::g_mock_millis = 0xFFFFFFCEu;  // UINT32_MAX - 49
  anim.update_visibility(true);

  TestCanvas canvas(8, 8);
  // Stale timestamp slightly behind start_time_ clamps to 0.
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 8, 8},
                              make_ctx(0xFFFFFFC0u));
  EXPECT_NEAR(seen_time, 0.0f, 0.001f);

  // Across wraparound: (50 - (UINT32_MAX - 49)) == 100ms -> 0.1s
  anim.AnimationElement::draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx(50u));
  EXPECT_NEAR(seen_time, 0.1f, 0.002f);
}

TEST(AnimationElement, EmptyBoundsNullMeshAndOptimizedShaders) {
  TestCanvas canvas(24, 24);
  MetaballsAnimationElement metaballs(nullptr, nullptr);
  PlasmaAnimationElement plasma(nullptr, nullptr);
  RipplesAnimationElement ripples(nullptr, nullptr);
  SpiralAnimationElement spiral(nullptr, nullptr);
  VoronoiAnimationElement voronoi(nullptr, nullptr);
  InterferenceAnimationElement interference(nullptr, nullptr);
  FractalAnimationElement fractal(nullptr, nullptr);
  MatrixAnimationElement matrix(nullptr, nullptr);
  FireAnimationElement fire(nullptr, nullptr);
  TunnelAnimationElement tunnel(nullptr, nullptr);
  WaveAnimationElement wave(nullptr, nullptr);
  StarsAnimationElement stars(nullptr, nullptr);
  LorenzAnimationElement lorenz(nullptr, nullptr);
  CausticsAnimationElement caustics(nullptr, nullptr);
  ClockworkAnimationElement clockwork(nullptr, nullptr);
  FrizzleAnimationElement frizzle(nullptr, nullptr);
  SpectralAnimationElement spectral(nullptr, nullptr);
  SplatterAnimationElement splatter(nullptr, nullptr);
  BlackholeAnimationElement blackhole(nullptr, nullptr);
  SolidAnimationElement solid(nullptr, nullptr);
  solid.set_points(kCubeVerts, 8);
  solid.set_edges(kCubeEdges, 12);
  solid.set_faces(kCubeFaces, kCubeNormals, 12);

  AnimationElement* all[] = {
      &metaballs,    &plasma,   &ripples,  &spiral,    &voronoi,
      &interference, &fractal,  &matrix,   &fire,      &tunnel,
      &wave,         &stars,    &lorenz,   &caustics,  &clockwork,
      &frizzle,      &spectral, &splatter, &blackhole, &solid,
  };
  for (AnimationElement* anim : all) {
    anim->set_color_scheme(&kScheme);
    anim->update_visibility(true);
    anim->AnimationElement::draw(canvas, Rect<float>{0, 0, 0, 0},
                                 make_ctx(200, 0.05f, false));
    anim->AnimationElement::draw(canvas, Rect<float>{0, 0, 0, 16},
                                 make_ctx(250, 0.05f, false));
    anim->AnimationElement::draw(canvas, Rect<float>{0, 0, -4, 16},
                                 make_ctx(300, 0.05f, false));
  }
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 24, 24}), 0);

  // SolidAnimationElement safely handles null normals / null edges.
  SolidAnimationElement partial_solid(nullptr, nullptr);
  partial_solid.set_color_scheme(&kScheme);
  partial_solid.set_points(kCubeVerts, 8);
  partial_solid.set_mode(SolidMode::WIRE);
  partial_solid.draw(canvas, Rect<float>{0, 0, 16, 16}, 0.3f, make_ctx());
  partial_solid.set_faces(kCubeFaces, nullptr, 12);
  partial_solid.set_mode(SolidMode::SOLID);
  partial_solid.draw(canvas, Rect<float>{0, 0, 16, 16}, 0.3f, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  partial_solid.set_faces(kCubeFaces, kCubeNormals, 12);
  partial_solid.draw(canvas, Rect<float>{0, 0, 16, 16}, 0.3f, make_ctx());
  EXPECT_GT(canvas.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  // Hoisted Interference, Caustics, and Clockwork render across wide bounds.
  TestCanvas wide_canvas(80, 16);
  Rect<float> wide{0, 0, 80, 16};
  interference.set_count(6);
  interference.draw(wide_canvas, wide, 0.4f, make_ctx());
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  caustics.draw(wide_canvas, wide, 0.4f, make_ctx());
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  clockwork.draw(wide_canvas, wide, 0.4f, make_ctx());
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);
}

TEST(SolidAnimationElement, HiddenEdgeSortingSolidSilhouetteAndBackHemisphere) {
  static constexpr Color kRamp[] = {
      {0, 0, 0}, {64, 0, 0}, {128, 0, 0}, {200, 0, 0}, {255, 0, 0},
  };
  const ColorScheme red_ramp(kRamp, 5);

  // 1. HIDDEN mode: farther front edge with higher index must not overwrite
  // nearer front edge where they cross at screen center (16, 16).
  static constexpr Vec3 kCrossVerts[6] = {
      {-0.6f, 0.0f, 0.9f},   // 0: near horizontal edge end A
      {0.6f, 0.0f, 0.9f},    // 1: near horizontal edge end B
      {-0.5f, -0.5f, 0.9f},  // 2: near face third vert
      {0.0f, -0.6f, 0.72f},  // 3: farther vertical edge end A
      {0.0f, 0.6f, 0.72f},   // 4: farther vertical edge end B
      {0.5f, 0.5f, 0.72f},   // 5: farther face third vert
  };
  static constexpr Edge kCrossEdges[2] = {
      {0, 1},  // index 0: z=0.90 -> depth=0.95 -> kRamp[4] = (255, 0, 0)
      {3, 4},  // index 1: z=0.72 -> depth=0.86 -> kRamp[3] = (200, 0, 0)
  };
  static constexpr Face kCrossFaces[2] = {
      {0, 1, 2},
      {3, 4, 5},
  };
  static constexpr Vec3 kCrossNormals[2] = {
      {0.0f, 0.0f, 1.0f},
      {0.0f, 0.0f, 1.0f},
  };
  static constexpr FaceEdges kCrossFaceEdges[2] = {
      {0, NO_EDGE, NO_EDGE},
      {1, NO_EDGE, NO_EDGE},
  };
  SolidAnimationElement hidden_cross(nullptr, nullptr);
  hidden_cross.set_color_scheme(&red_ramp);
  hidden_cross.set_points(kCrossVerts, 6);
  hidden_cross.set_edges(kCrossEdges, 2);
  hidden_cross.set_faces(kCrossFaces, kCrossNormals, 2);
  hidden_cross.set_face_edges(kCrossFaceEdges, 2);
  hidden_cross.set_mode(SolidMode::HIDDEN);

  TestCanvas cross_canvas(31, 31);
  hidden_cross.draw(cross_canvas, Rect<float>{0, 0, 31, 31}, 0.0f, make_ctx());
  EXPECT_GT(cross_canvas.get_pixel(15, 15).r, 200);

  TestCanvas canvas(32, 32);

  // 2. SOLID mode: silhouette grazing face edge uses darkened intensity rather
  // than constant get_color_(1.0f).
  static constexpr Vec3 kGrazingVerts[3] = {
      {-0.7f, -0.3f, 0.2f},
      {0.7f, -0.3f, 0.2f},
      {0.0f, 0.6f, 0.2f},
  };
  static constexpr Edge kGrazingEdges[3] = {{0, 1}, {1, 2}, {2, 0}};
  static constexpr Face kGrazingFaces[1] = {{0, 1, 2}};
  static constexpr Vec3 kGrazingNormals[1] = {{0.707f, 0.707f, 0.01f}};
  static constexpr FaceEdges kGrazingFaceEdges[1] = {{0, 1, 2}};

  SolidAnimationElement grazing_solid(nullptr, nullptr);
  grazing_solid.set_color_scheme(&red_ramp);
  grazing_solid.set_points(kGrazingVerts, 3);
  grazing_solid.set_edges(kGrazingEdges, 3);
  grazing_solid.set_faces(kGrazingFaces, kGrazingNormals, 1);
  grazing_solid.set_face_edges(kGrazingFaceEdges, 1);
  grazing_solid.set_mode(SolidMode::SOLID);

  canvas.clear();
  grazing_solid.draw(canvas, Rect<float>{0, 0, 32, 32}, 0.0f, make_ctx());
  EXPECT_GT(canvas.pixel_count_in(Rect<int>{0, 0, 32, 32}), 0);
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      Color px = canvas.get_pixel(x, y);
      if (px != Color::BLACK) {
        EXPECT_LT(px.r, 255);
      }
    }
  }

  // 3. Steep back-hemisphere triangle (rz = -1.0 with large dz_dy -> max
  // poly_offset) must not clamp to 0 and get dropped against the cleared depth
  // buffer.
  static constexpr Vec3 kBackVerts[3] = {
      {-0.6f, -0.6f, -1.0f},
      {0.6f, -0.6f, -1.0f},
      {0.0f, 0.6f, 0.9f},
  };
  static constexpr Face kBackFaces[1] = {{0, 1, 2}};
  static constexpr Vec3 kBackNormals[1] = {{0.0f, 0.0f, 1.0f}};

  SolidAnimationElement back_tri(nullptr, nullptr);
  back_tri.set_color_scheme(&red_ramp);
  back_tri.set_points(kBackVerts, 3);
  back_tri.set_edges(nullptr, 0);
  back_tri.set_faces(kBackFaces, kBackNormals, 1);
  back_tri.set_mode(SolidMode::SOLID);

  canvas.clear();
  back_tri.draw(canvas, Rect<float>{0, 0, 32, 32}, 0.0f, make_ctx());
  // Row y = 20 is near the z = -1.0 bottom edge where z_write - poly_offset <
  // 0.
  EXPECT_NE(canvas.get_pixel(16, 21), Color::BLACK);
}

TEST(AnimationElement, SplatterCapAccumulatorsAndUnsignedNoise) {
  // 1. Unsigned animation_noise handles large y without signed overflow UB.
  float n = animation_noise(0, 300000, 123u);
  EXPECT_GE(n, 0.0f);
  EXPECT_LT(n, 1.0f);

  // 2. SplatterAnimationElement handles a massive time jump smoothly.
  SplatterAnimationElement splatter(nullptr, nullptr);
  splatter.set_color_scheme(&kScheme);
  splatter.set_count(4);
  splatter.update_visibility(true);
  TestCanvas canvas(16, 16);
  Rect<float> bounds{0, 0, 16, 16};
  splatter.draw(canvas, bounds, 50000.0f, make_ctx(50000));
  EXPECT_GT(canvas.pixel_count_in(bounds), 0);

  // 3. FireAnimationElement caps sim_accum_ backlog and cools cleanly with
  // small cooling rates.
  FireAnimationElement fire_backlog(nullptr, nullptr);
  fire_backlog.set_color_scheme(&kScheme);
  fire_backlog.set_speed(10.0f);
  esphome::test::g_mock_millis = 100;
  fire_backlog.update_visibility(true);
  fire_backlog.draw(canvas, bounds, 0.1f, make_ctx(110, 0.25f, false));
  // One residual step (capped at kFireStep) may drain, then zero backlog left.
  fire_backlog.draw(canvas, bounds, 0.1f, make_ctx(110, 0.0f, false));
  TestCanvas fire_a(16, 16), fire_b(16, 16);
  fire_backlog.draw(fire_a, bounds, 0.1f, make_ctx(110, 0.0f, false));
  fire_backlog.draw(fire_b, bounds, 0.1f, make_ctx(110, 0.0f, false));
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      EXPECT_EQ(fire_a.get_pixel(x, y), fire_b.get_pixel(x, y));
    }
  }

  // Tiny positive cooling reduces heat compared to zero cooling.
  std::vector<Color> fine_palette(256);
  for (int i = 0; i < 256; ++i) {
    fine_palette[i] = Color(static_cast<uint8_t>(i), static_cast<uint8_t>(i),
                            static_cast<uint8_t>(i));
  }
  const ColorScheme fine_scheme(fine_palette.data(), fine_palette.size());

  FireAnimationElement fire_zero(nullptr, nullptr);
  fire_zero.set_color_scheme(&fine_scheme);
  fire_zero.set_strength(1.0f);
  fire_zero.set_cooling(0.0f);
  FireAnimationElement fire_tiny_cool(nullptr, nullptr);
  fire_tiny_cool.set_color_scheme(&fine_scheme);
  fire_tiny_cool.set_strength(1.0f);
  fire_tiny_cool.set_cooling(0.001f);
  esphome::test::g_mock_millis = 500;
  fire_zero.update_visibility(true);
  fire_tiny_cool.update_visibility(true);
  TestCanvas dz(8, 8), dc(8, 8);
  Rect<float> small{0, 0, 8, 8};
  for (int i = 0; i < 16; ++i) {
    dz.clear();
    dc.clear();
    fire_zero.draw(dz, small, static_cast<float>(i) * 0.2f,
                   make_ctx(500 + i * 50, 0.05f, false));
    fire_tiny_cool.draw(dc, small, static_cast<float>(i) * 0.2f,
                        make_ctx(500 + i * 50, 0.05f, false));
  }
  int sum_zero = 0, sum_cool = 0;
  for (int x = 0; x < 8; ++x) {
    sum_zero += dz.get_pixel(x, 0).r;
    sum_cool += dc.get_pixel(x, 0).r;
  }
  EXPECT_LT(sum_cool, sum_zero);

  // 4. LorenzAnimationElement caps sim_accum_ backlog.
  LorenzAnimationElement lorenz(nullptr, nullptr);
  lorenz.set_color_scheme(&kScheme);
  lorenz.set_speed(20.0f);
  esphome::test::g_mock_millis = 200;
  lorenz.update_visibility(true);
  lorenz.draw(canvas, bounds, 0.1f, make_ctx(210, 0.25f, false));
  lorenz.draw(canvas, bounds, 0.1f, make_ctx(210, 0.0f, false));
  TestCanvas lor_a(16, 16), lor_b(16, 16);
  lorenz.draw(lor_a, bounds, 0.1f, make_ctx(210, 0.0f, false));
  lorenz.draw(lor_b, bounds, 0.1f, make_ctx(210, 0.0f, false));
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      EXPECT_EQ(lor_a.get_pixel(x, y), lor_b.get_pixel(x, y));
    }
  }
}

TEST(AnimationElement, ShadersHandleWideBoundsAndHighCountViaRAMBuffer) {
  TestCanvas wide_canvas(96, 12);
  Rect<float> wide{0, 0, 96, 12};

  MetaballsAnimationElement metaballs(nullptr, nullptr);
  metaballs.set_color_scheme(&kScheme);
  metaballs.set_count(20);
  metaballs.update_visibility(true);
  metaballs.draw(wide_canvas, wide, 0.5f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  PlasmaAnimationElement plasma(nullptr, nullptr);
  plasma.set_color_scheme(&kScheme);
  plasma.draw(wide_canvas, wide, 0.5f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  RipplesAnimationElement ripples(nullptr, nullptr);
  ripples.set_color_scheme(&kScheme);
  ripples.set_count(20);
  ripples.update_visibility(true);
  ripples.draw(wide_canvas, wide, 0.5f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  VoronoiAnimationElement voronoi(nullptr, nullptr);
  voronoi.set_color_scheme(&kScheme);
  voronoi.set_count(20);
  voronoi.update_visibility(true);
  voronoi.draw(wide_canvas, wide, 0.5f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  InterferenceAnimationElement interference(nullptr, nullptr);
  interference.set_color_scheme(&kScheme);
  interference.set_count(5);
  interference.draw(wide_canvas, wide, 0.4f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  WaveAnimationElement wave(nullptr, nullptr);
  wave.set_color_scheme(&kScheme);
  wave.draw(wide_canvas, wide, 0.5f, make_ctx(100));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);
}

TEST(AnimationElement, SdfAnimationsBoundsAndAnimateOverTime) {
  auto check_sdf = [&](auto& anim) {
    verify_animation_bounds(_ctx, anim, true);

    TestCanvas disp_a(24, 24);
    TestCanvas disp_b(24, 24);
    Rect<float> r{0, 0, 24, 24};
    anim.set_color_scheme(&kScheme);
    anim.update_visibility(true);
    anim.draw(disp_a, r, 0.25f, make_ctx(250));
    anim.draw(disp_b, r, 2.50f, make_ctx(2500));

    int diff = 0;
    for (int y = 0; y < 24; ++y) {
      for (int x = 0; x < 24; ++x) {
        if (disp_a.get_pixel(x, y) != disp_b.get_pixel(x, y)) ++diff;
      }
    }
    EXPECT_GT(diff, 0);
  };

  {
    ShadowsAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    check_sdf(a);
  }
  {
    LavaLampAnimationElement a(nullptr, nullptr);
    a.set_count(5);
    check_sdf(a);
  }
  {
    KaleidoscopeAnimationElement a(nullptr, nullptr);
    a.set_count(6);
    check_sdf(a);
  }
  {
    MorphAnimationElement a(nullptr, nullptr);
    check_sdf(a);
  }
  {
    TruchetAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    check_sdf(a);
  }
  {
    TopoAnimationElement a(nullptr, nullptr);
    a.set_count(5);
    check_sdf(a);
  }

  // Exercise RAMBuffer fallback (> 64 columns) under ASan/UBSan.
  TestCanvas wide_canvas(96, 12);
  Rect<float> wide{0, 0, 96, 12};
  LavaLampAnimationElement lava_wide(nullptr, nullptr);
  lava_wide.set_color_scheme(&kScheme);
  lava_wide.update_visibility(true);
  lava_wide.draw(wide_canvas, wide, 0.8f, make_ctx(800));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);

  wide_canvas.clear();
  TopoAnimationElement topo_wide(nullptr, nullptr);
  topo_wide.set_color_scheme(&kScheme);
  topo_wide.update_visibility(true);
  topo_wide.draw(wide_canvas, wide, 0.8f, make_ctx(800));
  EXPECT_GT(wide_canvas.pixel_count_in(wide), 0);
}

TEST(SolidAnimationElement, SolidWireframeCentersSymmetricallyOnOddBounds) {
  static constexpr Vec3 kLineVerts[2] = {{-1.0f, 0.0f, 0.0f},
                                         {1.0f, 0.0f, 0.0f}};
  static constexpr Edge kLineEdges[1] = {{0, 1}};
  SolidAnimationElement wire(nullptr, nullptr);
  wire.set_color_scheme(&kScheme);
  wire.set_points(kLineVerts, 2);
  wire.set_edges(kLineEdges, 1);
  wire.set_mode(SolidMode::WIRE);

  TestCanvas c(15, 15);
  wire.draw(c, Rect<float>{0.0f, 0.0f, 15.0f, 15.0f}, 0.0f, make_ctx());
  EXPECT_EQ(c.get_pixel(7, 6), c.get_pixel(7, 8));
  EXPECT_GT(c.get_pixel(7, 7).r, c.get_pixel(7, 6).r);
}

TEST(AnimationElement, BlackholeClippedMatchesUnclippedAndLargeTimeIsStable) {
  const Rect<float> full{0.0f, 0.0f, 32.0f, 32.0f};
  const Rect<float> clip_r{10.0f, 10.0f, 8.0f, 8.0f};
  constexpr float kLargeTime = 1000000.0f;

  BlackholeAnimationElement bh(nullptr, nullptr);
  bh.set_color_scheme(&kScheme);
  TestCanvas unclipped(32, 32), clipped(32, 32);
  bh.draw(unclipped, full, kLargeTime, make_ctx());
  {
    auto clip = clipped->push_clip(clip_r);
    bh.draw(clipped, full, kLargeTime, make_ctx());
  }
  EXPECT_FALSE(clipped.has_pixels_outside(clip_r));
  EXPECT_GT(clipped.pixel_count_in(clip_r), 0);
  for (int y = 10; y < 18; ++y) {
    for (int x = 10; x < 18; ++x) {
      EXPECT_EQ(clipped.get_pixel(x, y), unclipped.get_pixel(x, y));
    }
  }

  auto check_large_time = [&](AnimationElement& anim) {
    anim.set_color_scheme(&kScheme);
    TestCanvas c(16, 16);
    anim.draw(c, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, kLargeTime, make_ctx());
    EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
  };
  {
    CausticsAnimationElement a(nullptr, nullptr);
    check_large_time(a);
  }
  {
    KaleidoscopeAnimationElement a(nullptr, nullptr);
    a.set_count(6);
    check_large_time(a);
  }
  {
    MorphAnimationElement a(nullptr, nullptr);
    check_large_time(a);
  }
  {
    ClockworkAnimationElement a(nullptr, nullptr);
    a.set_count(3);
    check_large_time(a);
  }
}

TEST(SolidAnimationElement, HiddenSdfEdgeOccludedByNearerTriangle) {
  static constexpr Color kRamp[] = {
      {0, 0, 0},
      {60, 120, 240},
      {255, 255, 255},
  };
  const ColorScheme scheme(kRamp, 3);

  // Vertex layout:
  // - Front-facing occluder triangle (0, 1, 2) covers the center band around
  //   x in [12..19], y in [8..23] at high depth (z = 0.90), with NO edges.
  // - Farther face (3, 4, 5) has edge (3, 4) spanning left-to-right across the
  //   occluder at lower depth (z = 0.10), so its center (x=15..16, y=15) must
  //   be strictly occluded (zero white edge contribution) while its unoccluded
  //   ends render cleanly.
  static constexpr Vec3 kVerts[6] = {
      {-0.28f, -0.60f, 0.90f}, {0.28f, -0.60f, 0.90f}, {0.0f, 0.60f, 0.90f},
      {-0.90f, 0.0f, 0.10f},   {0.90f, 0.0f, 0.10f},   {0.0f, -0.45f, 0.10f},
  };
  static constexpr Edge kEdges[1] = {{3, 4}};
  static constexpr Face kFaces[2] = {{0, 1, 2}, {3, 4, 5}};
  static constexpr Vec3 kNormals[2] = {
      {0.0f, 0.0f, 1.0f},
      {0.0f, 0.0f, 1.0f},
  };
  static constexpr FaceEdges kFaceEdges[2] = {
      {NO_EDGE, NO_EDGE, NO_EDGE},
      {0, NO_EDGE, NO_EDGE},
  };

  SolidAnimationElement solid(nullptr, nullptr);
  solid.set_color_scheme(&scheme);
  solid.set_points(kVerts, 6);
  solid.set_edges(kEdges, 1);
  solid.set_faces(kFaces, kNormals, 2);
  solid.set_face_edges(kFaceEdges, 2);
  solid.set_mode(SolidMode::HIDDEN);

  TestCanvas c(31, 31);
  solid.draw(c, Rect<float>{0.0f, 0.0f, 31.0f, 31.0f}, 0.0f, make_ctx());

  // Unoccluded left and right segments of edge (3, 4) render along row y = 15.
  EXPECT_GT(c.get_pixel(5, 15).b, 150u);
  EXPECT_GT(c.get_pixel(25, 15).b, 150u);
  // Center region inside the front occluder triangle remains completely clear
  // (HIDDEN leaves faces unfilled and must suppress the farther SDF edge).
  EXPECT_EQ(c.get_pixel(15, 15), Color::BLACK);
  EXPECT_EQ(c.get_pixel(15, 14), Color::BLACK);
  EXPECT_EQ(c.get_pixel(15, 16), Color::BLACK);
}

TEST(AnimationElement, ViewportRejectsNonFiniteAndHugeBounds) {
  TestCanvas c(16, 16);
  EXPECT_TRUE(animation_viewport(c, Rect<float>{0, 0, 0, 16}).empty());
  EXPECT_TRUE(animation_viewport(c, Rect<float>{0, 0, NAN, 16}).empty());
  EXPECT_TRUE(animation_viewport(c, Rect<float>{NAN, 0, 16, 16}).empty());
  EXPECT_TRUE(animation_viewport(c, Rect<float>{0, 0, INFINITY, 16}).empty());
  EXPECT_TRUE(animation_viewport(c, Rect<float>{0, 0, 1e20f, 16}).empty());
  EXPECT_TRUE(animation_viewport(c, Rect<float>{1e20f, 0, 16, 16}).empty());

  size_t count = 0;
  EXPECT_FALSE(checked_buffer_count<uint32_t>(-1, 4, count));
  EXPECT_FALSE(checked_buffer_count<uint32_t>(
      std::numeric_limits<int>::max(), std::numeric_limits<int>::max(), count));
  EXPECT_TRUE(checked_buffer_count<uint32_t>(32, 32, count));
  EXPECT_EQ(count, size_t(1024));
}

TEST(SolidAnimationElement, PartialOomDoesNotCrashOnNextFrame) {
  static constexpr Color kRamp[] = {{0, 0, 0}, {255, 255, 255}};
  const ColorScheme scheme(kRamp, 2);
  static constexpr Vec3 kVerts[4] = {
      {0.0f, 0.5f, 0.0f},
      {-0.5f, -0.5f, 0.0f},
      {0.5f, -0.5f, 0.0f},
      {0.0f, 0.0f, 0.5f},
  };
  static constexpr Edge kEdges[3] = {{0, 1}, {1, 2}, {2, 0}};

  SolidAnimationElement solid(nullptr, nullptr);
  solid.set_color_scheme(&scheme);
  solid.set_points(kVerts, 4);
  solid.set_edges(kEdges, 3);
  solid.set_mode(SolidMode::WIRE);

  TestCanvas c(16, 16);
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};
  esphome::test::g_mock_ram_alloc_fail_after = 1;
  solid.draw(c, bounds, 0.1f, make_ctx());
  esphome::test::g_mock_ram_alloc_fail_after = -1;

  solid.draw(c, bounds, 0.2f, make_ctx());
  EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(AnimationElement, ElapsedTimeSurvivesHalfRangeAndWrapRollover) {
  esphome::test::g_mock_millis = 0;
  CustomAnimationElement anim(nullptr, nullptr);
  float recorded_time = -1.0f;
  anim.set_draw([&](CustomAnimationElement&, Canvas&, const Rect<float>&,
                    float t) { recorded_time = t; });
  anim.update_visibility(true);

  TestCanvas c(8, 8);
  const Rect<float> bounds{0.0f, 0.0f, 8.0f, 8.0f};
  Element& base = anim;
  base.draw(c, bounds, make_ctx(0x40000000u));
  const float t1 = recorded_time;
  base.draw(c, bounds, make_ctx(0x80000000u));
  const float t2 = recorded_time;
  base.draw(c, bounds, make_ctx(0xC0000000u));
  const float t3 = recorded_time;
  base.draw(c, bounds, make_ctx(0x00000100u));
  const float t4 = recorded_time;

  EXPECT_GT(t2, t1);
  EXPECT_GT(t3, t2);
  EXPECT_GT(t4, t3);

  // read_only must not corrupt accumulator state.
  FrameContext ro = make_ctx(0x10000100u);
  ro.read_only = true;
  base.draw(c, bounds, ro);
  EXPECT_GT(recorded_time, t4);

  base.draw(c, bounds, make_ctx(0x00000500u));
  EXPECT_LT(recorded_time, t4 + 2.0f);
  EXPECT_GT(recorded_time, t4);
}

TEST(AnimationElement, NegativeHugeSpeedNonFiniteTimeAndBadDtAreSafe) {
  // 1. Negative speed clamps to 0.
  esphome::test::g_mock_millis = 0;
  CustomAnimationElement custom(nullptr, nullptr);
  custom.set_speed(-2.0f);
  float seen_time = -1.0f;
  custom.set_draw([&](CustomAnimationElement&, Canvas&, const Rect<float>&,
                      float t) { seen_time = t; });
  custom.update_visibility(true);
  TestCanvas c(16, 16);
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};
  Element& custom_base = custom;
  custom_base.draw(c, bounds, make_ctx(2000));
  EXPECT_NEAR(seen_time, 0.0f, 1e-5f);

  // 2. Huge speed overflows elapsed*speed -> must sanitize before subclass draw
  // and direct NaN/Inf time calls must not trigger UBSan.
  TruchetAnimationElement truchet(nullptr, nullptr);
  truchet.set_speed(1e38f);
  truchet.update_visibility(true);
  Element& truchet_base = truchet;
  truchet_base.draw(c, bounds, make_ctx(10000));
  truchet.draw(c, bounds, NAN, make_ctx());
  truchet.draw(c, bounds, INFINITY, make_ctx());

  SpectralAnimationElement spectral(nullptr, nullptr);
  spectral.draw(c, bounds, INFINITY, make_ctx());

  MorphAnimationElement morph(nullptr, nullptr);
  morph.draw(c, bounds, NAN, make_ctx());

  static constexpr Color kRamp[] = {{0, 0, 0}, {255, 255, 255}};
  const ColorScheme scheme(kRamp, 2);
  static constexpr Vec3 kVerts[4] = {
      {0.0f, 0.5f, 0.0f},
      {-0.5f, -0.5f, 0.0f},
      {0.5f, -0.5f, 0.0f},
      {0.0f, 0.0f, 0.5f},
  };
  static constexpr Edge kEdges[3] = {{0, 1}, {1, 2}, {2, 0}};
  static constexpr Face kFaces[1] = {{0, 1, 2}};
  static constexpr Vec3 kNormals[1] = {{0.0f, 0.0f, 1.0f}};
  SolidAnimationElement solid(nullptr, nullptr);
  solid.set_color_scheme(&scheme);
  solid.set_points(kVerts, 4);
  solid.set_edges(kEdges, 3);
  solid.set_faces(kFaces, kNormals, 1);
  solid.set_mode(SolidMode::HIDDEN);
  solid.draw(c, bounds, INFINITY, make_ctx());

  // 3. FireAnimationElement ignores NaN/negative dt instead of stalling.
  for (float bad_dt : {-1.0f, NAN}) {
    FireAnimationElement fire(nullptr, nullptr);
    fire.update_visibility(true);
    TestCanvas fc(8, 8);
    const Rect<float> fbounds{0.0f, 0.0f, 8.0f, 8.0f};
    fire.draw(fc, fbounds, 0.0f, make_ctx(100, bad_dt, false));
    fire.draw(fc, fbounds, 0.1f, make_ctx(150, 0.05f, false));
    fire.draw(fc, fbounds, 0.15f, make_ctx(200, 0.05f, false));
    EXPECT_GT(fc.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);
  }
}

TEST(LorenzAnimationElement, ExtremeRhoDoesNotDivergeAndHandlesOom) {
  static constexpr Color kRamp[] = {{40, 80, 120}, {255, 255, 255}};
  const ColorScheme scheme(kRamp, 2);
  LorenzAnimationElement lorenz(nullptr, nullptr);
  lorenz.set_color_scheme(&scheme);
  lorenz.set_sigma(50.0f);
  lorenz.set_rho(100.0f);
  lorenz.set_beta(20.0f);
  lorenz.update_visibility(true);

  const Rect<float> bounds{0.0f, 0.0f, 32.0f, 32.0f};
  TestCanvas c(32, 32);
  for (int i = 0; i < 20; ++i) {
    c.fill(Color::BLACK);
    lorenz.draw(c, bounds, static_cast<float>(i) * 0.05f,
                make_ctx(static_cast<uint32_t>(i) * 50u, 0.05f, false));
  }
  EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 32, 32}), 0);

  // OOM on trail buffer allocation degrades cleanly without crashing.
  LorenzAnimationElement oom_lorenz(nullptr, nullptr);
  oom_lorenz.set_color_scheme(&scheme);
  oom_lorenz.update_visibility(true);
  TestCanvas oom_c(16, 16);
  esphome::test::g_mock_ram_alloc_fail_after = 0;
  oom_lorenz.draw(oom_c, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 0.1f,
                  make_ctx(100, 0.05f, false));
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  EXPECT_EQ(oom_c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  for (int i = 0; i < 4; ++i) {
    oom_lorenz.draw(
        oom_c, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f},
        0.2f + static_cast<float>(i) * 0.05f,
        make_ctx(150u + static_cast<uint32_t>(i) * 50u, 0.05f, false));
  }
  EXPECT_GT(oom_c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(AnimationElement, LargeTimePreservesPrecisionAndTruchetStaysFinite) {
  static constexpr Color kRamp[] = {{0, 0, 0}, {255, 255, 255}};
  const ColorScheme scheme(kRamp, 2);

  Color smooth_ramp[64]{};
  for (int i = 0; i < 64; ++i) {
    const uint8_t v = static_cast<uint8_t>((i * 255) / 63);
    smooth_ramp[i] = Color(v, v, v);
  }
  const ColorScheme smooth_scheme(smooth_ramp, 64);

  // 1. Truchet at huge time must not overflow float->int casts
  // (fty/ftx/step_f).
  TruchetAnimationElement truchet(nullptr, nullptr);
  truchet.set_color_scheme(&scheme);
  TestCanvas tc(16, 16);
  truchet.draw(tc, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 1e12f, make_ctx());
  EXPECT_GT(tc.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  // 2. Plasma at 2^22 s (~48.5 days) preserves spatial precision & animates.
  PlasmaAnimationElement plasma(nullptr, nullptr);
  plasma.set_color_scheme(&smooth_scheme);
  TestCanvas p0(32, 16), p1(32, 16);
  const Rect<float> pbounds{0.0f, 0.0f, 32.0f, 16.0f};
  plasma.draw(p0, pbounds, 4194304.25f, make_ctx());
  plasma.draw(p1, pbounds, 4194304.375f, make_ctx());

  int diffs = 0;
  int row_transitions = 0;
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 32; ++x) {
      if (p0.get_pixel(x, y) != p1.get_pixel(x, y)) ++diffs;
      if (y == 8 && x > 0 && p0.get_pixel(x, y) != p0.get_pixel(x - 1, y)) {
        ++row_transitions;
      }
    }
  }
  EXPECT_GT(diffs, 64);
  EXPECT_GE(row_transitions, 16);

  // 3. Exact integer-cycle uptime matches t = 0 cleanly in Metaballs.
  MetaballsAnimationElement meta(nullptr, nullptr);
  meta.set_color_scheme(&scheme);
  TestCanvas m0(16, 16), m_late(16, 16);
  meta.draw(m0, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 0.0f, make_ctx());
  meta.draw(m_late, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 4194304.0f,
            make_ctx());
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      EXPECT_EQ(m0.get_pixel(x, y), m_late.get_pixel(x, y));
    }
  }
}

TEST(SolidAnimationElement, SwappingFacesClearsStaleFaceEdgesSafely) {
  std::vector<FaceEdges> small_face_edges = {{0, 1, 2}};
  SolidAnimationElement solid(nullptr, nullptr);
  solid.set_color_scheme(&kScheme);
  solid.set_points(kCubeVerts, 8);
  solid.set_edges(kCubeEdges, 12);
  solid.set_faces(kCubeFaces, kCubeNormals, 1);
  solid.set_face_edges(small_face_edges.data(), small_face_edges.size());
  solid.set_mode(SolidMode::SOLID);

  // Swap to a 12-face mesh without re-calling set_face_edges: must clear
  // stale face_edges_ instead of reading OOB past small_face_edges[0].
  solid.set_faces(kCubeFaces, kCubeNormals, 12);

  TestCanvas c(16, 16);
  solid.draw(c, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 0.25f, make_ctx());
  EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  // Explicit 2-arg call with mismatched table size must also fall back safely.
  solid.set_face_edges(small_face_edges.data(), 1);
  TestCanvas c2(16, 16);
  solid.draw(c2, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, 0.25f, make_ctx());
  EXPECT_GT(c2.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(BlackholeAnimationElement, DiskCrossingIsFiniteAtExactNegativeEpsilon) {
  EXPECT_NEAR(blackhole_disk_crossing_t(1e-9f, 0.0f), 1.0f, 1e-6f);
  EXPECT_NEAR(blackhole_disk_crossing_t(-1e-9f, 0.0f), 1.0f, 1e-6f);
  EXPECT_NEAR(blackhole_disk_crossing_t(0.4f, -0.6f), 0.4f, 1e-6f);
  EXPECT_NEAR(blackhole_disk_crossing_t(0.0f, 0.0f), 0.0f, 1e-6f);

  BlackholeAnimationElement bh(nullptr, nullptr);
  bh.set_color_scheme(&kScheme);
  TestCanvas c(32, 32);
  for (float t : {0.0f, 0.7f, 1.9f, 3.1f}) {
    c.fill(Color::BLACK);
    bh.draw(c, Rect<float>{0.0f, 0.0f, 32.0f, 32.0f}, t, make_ctx());
    EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 32, 32}), 0);
  }
}

TEST(AnimationElement, FireAndSplatterResizeShrinkBlackAndBlackholeCoarse) {
  // 1. Fire & Splatter must invalidate stale buffers on equal-area resize
  // (32x16 -> 16x32).
  FireAnimationElement fire(nullptr, nullptr);
  fire.set_color_scheme(&kScheme);
  fire.update_visibility(true);
  TestCanvas c32x16(32, 16);
  fire.draw(c32x16, Rect<float>{0, 0, 32, 16}, 0.2f,
            make_ctx(200, 0.2f, false));
  TestCanvas c16x32(16, 32);
  fire.draw(c16x32, Rect<float>{0, 0, 16, 32}, 0.2f, make_ctx(200, 0.0f, true));
  EXPECT_EQ(c16x32.pixel_count_in(Rect<int>{0, 0, 16, 32}), 0);
  fire.draw(c16x32, Rect<float>{0, 0, 16, 32}, 0.3f,
            make_ctx(300, 0.1f, false));
  EXPECT_GT(c16x32.pixel_count_in(Rect<int>{0, 0, 16, 32}), 0);

  // 2. Splatter: equal-area resize, dynamic count shrink, and black splats
  // over non-black backdrop.
  static constexpr Color kWhiteArr[] = {Color::WHITE, Color::WHITE};
  static constexpr Color kBlackArr[] = {Color::BLACK, Color::BLACK};
  static constexpr Color kBlueArr[] = {Color(0, 0, 255), Color(0, 0, 255)};
  const ColorScheme white_scheme(kWhiteArr, 2);
  const ColorScheme black_scheme(kBlackArr, 2);
  const ColorScheme blue_scheme(kBlueArr, 2);

  SplatterAnimationElement sp(nullptr, nullptr);
  sp.set_color_scheme(&white_scheme);
  sp.set_count(8);
  sp.update_visibility(true);
  TestCanvas sp32x16(32, 16);
  sp.draw(sp32x16, Rect<float>{0, 0, 32, 16}, 2.45f, make_ctx(2450));
  TestCanvas sp16x32(16, 32);
  sp.draw(sp16x32, Rect<float>{0, 0, 16, 32}, 2.45f,
          make_ctx(2450, 0.0f, true));
  EXPECT_EQ(sp16x32.pixel_count_in(Rect<int>{0, 0, 16, 32}), 0);

  // Dynamic set_count(8 -> 2) shrink must not stall active splat drawing.
  sp.draw(sp32x16, Rect<float>{0, 0, 32, 16}, 2.5f, make_ctx(2500));
  sp.set_count(2);
  sp.set_color_scheme(&blue_scheme);
  sp32x16.fill(Color::BLACK);
  sp.draw(sp32x16, Rect<float>{0, 0, 32, 16}, 2.6f, make_ctx(2600));
  int blue_px = 0;
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 32; ++x) {
      if (sp32x16.get_pixel(x, y).b > 200 && sp32x16.get_pixel(x, y).r < 20) {
        ++blue_px;
      }
    }
  }
  EXPECT_GT(blue_px, 0);

  // Pure black splats baked into canvas_ must be preserved over a non-black
  // backdrop (tau = 2.2 - 3*0.625 = 0.325 >= 0.25 -> baked only, no active
  // splat).
  SplatterAnimationElement sp_black(nullptr, nullptr);
  sp_black.set_color_scheme(&black_scheme);
  sp_black.set_count(4);
  sp_black.update_visibility(true);
  TestCanvas sp_bg(24, 24);
  sp_black.draw(sp_bg, Rect<float>{0, 0, 24, 24}, 2.2f, make_ctx(2200));
  sp_bg.fill(Color(0, 0, 255));
  sp_black.draw(sp_bg, Rect<float>{0, 0, 24, 24}, 2.2f,
                make_ctx(2200, 0.0f, true));
  int black_px = 0;
  for (int y = 0; y < 24; ++y) {
    for (int x = 0; x < 24; ++x) {
      if (sp_bg.get_pixel(x, y) == Color::BLACK) ++black_px;
    }
  }
  EXPECT_GT(black_px, 0);

  // 3. Blackhole coarse blocks (64x64 => step=2) must clip cleanly and match
  // unclipped pixels without AA seams.
  const Rect<float> r64{0.0f, 0.0f, 64.0f, 64.0f};
  const Rect<float> clip_r{11.0f, 11.0f, 11.0f, 11.0f};
  BlackholeAnimationElement bh(nullptr, nullptr);
  bh.set_color_scheme(&kScheme);
  TestCanvas bh_full(64, 64), bh_clip(64, 64);
  bh.draw(bh_full, r64, 1.0f, make_ctx(1000));
  {
    auto clip = bh_clip->push_clip(clip_r);
    bh.draw(bh_clip, r64, 1.0f, make_ctx(1000));
  }
  EXPECT_FALSE(bh_clip.has_pixels_outside(clip_r));
  for (int y = 11; y < 22; ++y) {
    for (int x = 11; x < 22; ++x) {
      EXPECT_EQ(bh_clip.get_pixel(x, y), bh_full.get_pixel(x, y));
    }
  }

  // 4. Clipped wide Scratch animations (x0 > 0) match unclipped pixels and
  // handle OOM cleanly via SmallScratch.
  const Rect<float> wide_r{0.0f, 0.0f, 80.0f, 12.0f};
  const Rect<float> clip_wide{13.0f, 2.0f, 65.0f, 8.0f};
  auto check_clipped_wide = [&](auto& anim) {
    anim.set_color_scheme(&kScheme);
    anim.update_visibility(true);
    TestCanvas full_c(80, 12), clip_c(80, 12), ro_c(80, 12), oom_c(80, 12);
    anim.draw(full_c, wide_r, 0.7f, make_ctx(700));
    {
      auto clip = clip_c->push_clip(clip_wide);
      anim.draw(clip_c, wide_r, 0.7f, make_ctx(700));
    }
    EXPECT_FALSE(clip_c.has_pixels_outside(clip_wide));
    EXPECT_GT(clip_c.pixel_count_in(clip_wide), 0);
    for (int y = 2; y < 10; ++y) {
      for (int x = 13; x < 78; ++x) {
        EXPECT_EQ(clip_c.get_pixel(x, y), full_c.get_pixel(x, y));
      }
    }
    {
      auto clip = ro_c->push_clip(clip_wide);
      anim.draw(ro_c, wide_r, 0.7f, make_ctx(700, 0.0f, true));
    }
    for (int y = 2; y < 10; ++y) {
      for (int x = 13; x < 78; ++x) {
        EXPECT_EQ(ro_c.get_pixel(x, y), full_c.get_pixel(x, y));
      }
    }
    anim.on_hide();
    esphome::test::g_mock_ram_alloc_fail_after = 0;
    anim.draw(oom_c, wide_r, 0.7f, make_ctx(700));
    esphome::test::g_mock_ram_alloc_fail_after = -1;
    EXPECT_EQ(oom_c.pixel_count_in(Rect<int>{0, 0, 80, 12}), 0);
  };
  {
    PlasmaAnimationElement a(nullptr, nullptr);
    check_clipped_wide(a);
  }
  {
    WaveAnimationElement a(nullptr, nullptr);
    check_clipped_wide(a);
  }
  {
    InterferenceAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    check_clipped_wide(a);
  }
  {
    LavaLampAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    check_clipped_wide(a);
  }
  {
    TopoAnimationElement a(nullptr, nullptr);
    a.set_count(4);
    check_clipped_wide(a);
  }
}

TEST(AnimationElement, SolidSetEdgesClampsAtNoEdgeSentinel) {
  struct InspectableSolid : public SolidAnimationElement {
    using SolidAnimationElement::SolidAnimationElement;
    size_t edge_count() const { return num_edges_; }
  };
  static constexpr Edge kOneEdge = {0, 1};
  InspectableSolid solid(nullptr, nullptr);
  solid.set_edges(&kOneEdge, size_t(NO_EDGE) + 100u);
  EXPECT_EQ(solid.edge_count(), size_t(NO_EDGE));
  solid.set_edges(nullptr, 10u);
  EXPECT_EQ(solid.edge_count(), size_t(0));
}

}  // namespace esphome::elements::test
