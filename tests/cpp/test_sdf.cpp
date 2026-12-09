#include <cmath>

#include "canvas.h"
#include "sdf.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Sdf, CoverageSmoothstepAndColorBlending) {
  EXPECT_NEAR(sdf_clamp01(-0.5f), 0.0f, 1e-5f);
  EXPECT_NEAR(sdf_clamp01(1.5f), 1.0f, 1e-5f);
  EXPECT_NEAR(sdf_smoothstep(0.0f, 1.0f, 0.0f), 0.0f, 1e-5f);
  EXPECT_NEAR(sdf_smoothstep(0.0f, 1.0f, 0.5f), 0.5f, 1e-5f);
  EXPECT_NEAR(sdf_smoothstep(0.0f, 1.0f, 1.0f), 1.0f, 1e-5f);

  EXPECT_NEAR(sdf_aa_coverage(-1.0f, 0.5f), 1.0f, 1e-5f);
  EXPECT_NEAR(sdf_aa_coverage(0.0f, 0.5f), 0.5f, 1e-5f);
  EXPECT_NEAR(sdf_aa_coverage(1.0f, 0.5f), 0.0f, 1e-5f);
  EXPECT_NEAR(sdf_aa_coverage(-0.1f, 0.0f), 1.0f, 1e-5f);
  EXPECT_NEAR(sdf_aa_coverage(0.1f, 0.0f), 0.0f, 1e-5f);

  const RgbF mixed = mix_rgb({1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.25f);
  EXPECT_NEAR(mixed.r, 0.75f, 1e-5f);
  EXPECT_NEAR(mixed.g, 0.25f, 1e-5f);
  EXPECT_NEAR(mixed.b, 0.0f, 1e-5f);

  float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
  blend_over(r, g, b, a, {1.0f, 0.0f, 0.0f}, 0.5f);
  blend_over(r, g, b, a, {0.0f, 0.0f, 1.0f}, 0.5f);
  EXPECT_NEAR(r, 0.25f, 1e-5f);
  EXPECT_NEAR(b, 0.5f, 1e-5f);
  EXPECT_NEAR(a, 0.75f, 1e-5f);
}

TEST(Sdf, BasicShapesAndBooleanPrimitives) {
  EXPECT_NEAR(sd_circle(3.0f, 4.0f, 0.0f, 0.0f, 5.0f), 0.0f, 1e-5f);
  EXPECT_LT(sd_circle(1.0f, 1.0f, 0.0f, 0.0f, 5.0f), 0.0f);
  EXPECT_GT(sd_circle(6.0f, 0.0f, 0.0f, 0.0f, 5.0f), 0.0f);

  EXPECT_NEAR(sd_box(2.0f, 0.0f, 0.0f, 0.0f, 2.0f, 3.0f), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_box(0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 3.0f), -2.0f, 1e-5f);
  EXPECT_NEAR(sd_rounded_box(0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 2.0f, 0.5f), -2.0f,
              1e-5f);

  EXPECT_NEAR(sd_segment(1.5f, 2.0f, 0.0f, 0.0f, 3.0f, 0.0f), 2.0f, 1e-5f);
  EXPECT_NEAR(sd_segment(5.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f), 2.0f, 1e-5f);

  EXPECT_LT(sd_uneven_capsule(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 1.0f, 0.2f),
            0.0f);
  EXPECT_GT(sd_uneven_capsule(2.0f, 3.0f, 0.0f, 0.0f, 0.0f, 3.0f, 1.0f, 0.2f),
            0.0f);

  // Triangle interior, edge, and exterior above apex (no corner artifacts).
  const Vec2 a{5.0f, 1.0f};
  const Vec2 b{9.0f, 8.0f};
  const Vec2 c{1.0f, 8.0f};
  EXPECT_LT(sd_triangle(5.0f, 5.0f, a, b, c), 0.0f);
  EXPECT_NEAR(sd_triangle(5.0f, 8.0f, a, b, c), 0.0f, 1e-5f);
  EXPECT_GT(sd_triangle(5.0f, 0.0f, a, b, c), 0.5f);
  EXPECT_GT(sd_triangle(9.5f, 8.5f, a, b, c), 0.5f);

  const Vec2 square[] = {
      {0.0f, 0.0f}, {4.0f, 0.0f}, {4.0f, 4.0f}, {0.0f, 4.0f}};
  EXPECT_NEAR(sd_polygon(2.0f, 2.0f, square, 4), -2.0f, 1e-5f);
  EXPECT_NEAR(sd_polygon(5.0f, 2.0f, square, 4), 1.0f, 1e-5f);

  // Crescent: left side solid, cutout side open.
  EXPECT_LT(sd_crescent(2.0f, 5.0f, 5.0f, 5.0f, 4.0f, 2.0f, 0.0f, 3.5f, 0.0f),
            0.0f);
  EXPECT_GT(sd_crescent(6.0f, 5.0f, 5.0f, 5.0f, 4.0f, 2.0f, 0.0f, 3.5f, 0.0f),
            0.0f);

  EXPECT_NEAR(sd_diamond(0.0f, 0.0f, 0.0f, 0.0f, 2.0f), -1.41421f, 1e-4f);
  EXPECT_LT(sd_sine_wave(5.0f, 5.0f, 1.0f, 9.0f, 5.0f, 0.0f, 0.0f, 0.5f), 0.0f);
  EXPECT_LT(sd_arc(3.0f, 0.0f, 0.0f, 0.0f, 3.0f, -1.0f, 1.0f, 0.4f), 0.0f);
  EXPECT_GT(sd_arc(-3.0f, 0.0f, 0.0f, 0.0f, 3.0f, -1.0f, 1.0f, 0.4f), 0.0f);

  // Uniform bar matches sd_box; tapered bar narrows cleanly toward end.
  EXPECT_NEAR(sd_tapered_bar(0.5f, 0.1f, 0.0f, 1.0f, 0.2f, 0.2f), -0.1f, 1e-5f);
  EXPECT_LT(sd_tapered_bar(0.2f, 0.15f, 0.0f, 1.0f, 0.2f, 0.05f), 0.0f);
  EXPECT_GT(sd_tapered_bar(0.9f, 0.15f, 0.0f, 1.0f, 0.2f, 0.05f), 0.0f);
  EXPECT_NEAR(sd_tapered_bar(0.2f, 0.15f, 1.0f, 0.0f, 0.05f, 0.2f),
              sd_tapered_bar(0.2f, 0.15f, 0.0f, 1.0f, 0.2f, 0.05f), 1e-5f);
}

TEST(Sdf, SmoothOperatorsAndPolygons) {
  // Smooth min/max: equal inputs blend by k/4; far-apart inputs match min/max.
  EXPECT_NEAR(sdf_smin(2.0f, 2.0f, 1.0f), 1.75f, 1e-5f);
  EXPECT_NEAR(sdf_smin(1.0f, 5.0f, 1.0f), 1.0f, 1e-5f);
  EXPECT_NEAR(sdf_smin(2.0f, 2.0f, 0.0f), 2.0f, 1e-5f);
  EXPECT_NEAR(sdf_smax(2.0f, 2.0f, 1.0f), 2.25f, 1e-5f);
  EXPECT_NEAR(sdf_smax(1.0f, 5.0f, 1.0f), 5.0f, 1e-5f);

  // Regular square (sides=4) with apothem 3 matches [-3, 3]^2 box.
  EXPECT_NEAR(sd_regular_polygon(0.0f, 0.0f, 3.0f, 4), -3.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(3.0f, 0.0f, 3.0f, 4), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(3.0f, 3.0f, 3.0f, 4), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(4.0f, 4.0f, 3.0f, 4), std::sqrt(2.0f), 1e-4f);

  // Equilateral triangle (sides=3): flat bottom at y=2, top vertex at (0, -4).
  EXPECT_NEAR(sd_regular_polygon(0.0f, 2.0f, 2.0f, 3), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(0.0f, -4.0f, 2.0f, 3), 0.0f, 1e-4f);
  EXPECT_LT(sd_regular_polygon(0.0f, 0.0f, 2.0f, 3), 0.0f);

  // Regular hexagon (sides=6): symmetric on bottom edge and inside at center.
  EXPECT_NEAR(sd_regular_polygon(0.0f, 2.0f, 2.0f, 6), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(0.0f, 0.0f, 2.0f, 6), -2.0f, 1e-5f);

  // 5-point star: center inside, top tip (0, -4) on boundary, valley indented.
  EXPECT_LT(sd_star_polygon(0.0f, 0.0f, 4.0f, 5, 0.45f), 0.0f);
  EXPECT_NEAR(sd_star_polygon(0.0f, -4.0f, 4.0f, 5, 0.45f), 0.0f, 1e-5f);
  EXPECT_GT(sd_star_polygon(0.0f, 4.0f, 4.0f, 5, 0.45f), 0.0f);
}

TEST(Sdf, FastPathConsistencyAndArcEdgeCases) {
  // sd_segment_sq matches squared sd_segment.
  const float d_seg = sd_segment(1.5f, 2.0f, -1.0f, 0.0f, 3.0f, 4.0f);
  EXPECT_NEAR(sd_segment_sq(1.5f, 2.0f, -1.0f, 0.0f, 3.0f, 4.0f), d_seg * d_seg,
              1e-5f);

  // Triangle (sides=3): verify vertices, edge midpoints, and exterior corners.
  constexpr float kSqrt3 = 1.73205081f;
  EXPECT_NEAR(sd_regular_polygon(0.0f, -6.0f, 2.0f, 3), 2.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(2.0f * kSqrt3, 2.0f, 2.0f, 3), 0.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(-2.0f * kSqrt3, 2.0f, 2.0f, 3), 0.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(1.0f * kSqrt3, -1.0f, 2.0f, 3), 0.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(0.0f, 0.0f, 2.0f, 3), -2.0f, 1e-5f);

  // General pentagon (sides=5) & fast hexagon (sides=6).
  EXPECT_NEAR(sd_regular_polygon(0.0f, 2.0f, 2.0f, 5), 0.0f, 1e-5f);
  EXPECT_NEAR(sd_regular_polygon(0.0f, 0.0f, 2.0f, 5), -2.0f, 1e-5f);
  constexpr float kInvSqrt3 = 0.57735027f;
  EXPECT_NEAR(sd_regular_polygon(4.0f * kInvSqrt3, 0.0f, 2.0f, 6), 0.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(2.0f * kInvSqrt3, 2.0f, 2.0f, 6), 0.0f, 1e-4f);
  EXPECT_NEAR(sd_regular_polygon(8.0f * kInvSqrt3, 0.0f, 2.0f, 6),
              4.0f * kInvSqrt3, 1e-4f);

  // 5-point star: verify all 5 outer tips at radius 4 and inner valley.
  constexpr float kTwoPi = 2.0f * 3.14159265f;
  for (int i = 0; i < 5; ++i) {
    const float a = static_cast<float>(i) * (kTwoPi / 5.0f);
    EXPECT_NEAR(sd_star_polygon(4.0f * std::sin(a), -4.0f * std::cos(a), 4.0f,
                                5, 0.45f),
                0.0f, 1e-4f);
    const float av = a + kTwoPi / 10.0f;
    EXPECT_NEAR(sd_star_polygon(1.8f * std::sin(av), -1.8f * std::cos(av), 4.0f,
                                5, 0.45f),
                0.0f, 1e-4f);
  }
  // 6-point star (general trig path): tip and valley on boundary.
  EXPECT_NEAR(sd_star_polygon(0.0f, -4.0f, 4.0f, 6, 0.5f), 0.0f, 1e-5f);
  EXPECT_LT(sd_star_polygon(0.0f, 0.0f, 4.0f, 6, 0.5f), 0.0f);

  // sd_arc edge cases: degenerate a0 == a1, obtuse arc, and full circle.
  EXPECT_NEAR(sd_arc(3.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.5f), -0.5f,
              1e-5f);
  EXPECT_NEAR(sd_arc(-3.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.5f), 5.5f,
              1e-5f);
  const float arc_obtuse_exp =
      2.0f * 3.0f * std::sin(0.5f * (1.5f * 3.14159265f - 4.5f)) - 0.4f;
  EXPECT_NEAR(sd_arc(0.0f, -3.0f, 0.0f, 0.0f, 3.0f, 0.0f, 4.5f, 0.4f),
              arc_obtuse_exp, 1e-4f);
  EXPECT_NEAR(sd_arc(-2.5f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, kTwoPi, 0.5f), 0.0f,
              1e-5f);
}

TEST(Sdf, PreparedPrimitivesAndByteConversion) {
  EXPECT_EQ(sdf_to_u8(-0.2f), 0);
  EXPECT_EQ(sdf_to_u8(0.0f), 0);
  EXPECT_EQ(sdf_to_u8(0.5f), 128);
  EXPECT_EQ(sdf_to_u8(1.0f), 255);
  EXPECT_EQ(sdf_to_u8(1.4f), 255);

  const PreparedUnevenCapsule cap =
      prepare_uneven_capsule(1.0f, 2.0f, 5.0f, 6.0f, 0.8f, 0.2f);
  const PreparedTriangle tri =
      prepare_triangle({2.0f, 1.0f}, {7.0f, 6.0f}, {1.0f, 7.0f});
  const Vec2 poly_verts[] = {
      {1.0f, 1.0f}, {6.0f, 2.0f}, {5.0f, 7.0f}, {2.0f, 6.0f}};
  const PreparedPolygon poly = prepare_polygon(poly_verts, 4);
  const PreparedArc arc = prepare_arc(4.0f, 4.0f, 2.5f, -0.8f, 1.7f, 0.35f);
  const PreparedSineWave wave =
      prepare_sine_wave(1.0f, 8.0f, 4.0f, 0.6f, 0.7f, 0.4f, true);

  for (float py = 0.0f; py <= 8.0f; py += 1.25f) {
    for (float px = 0.0f; px <= 8.0f; px += 1.25f) {
      EXPECT_NEAR(sd_prepared_uneven_capsule(px, py, cap),
                  sd_uneven_capsule(px, py, 1.0f, 2.0f, 5.0f, 6.0f, 0.8f, 0.2f),
                  1e-5f);
      EXPECT_NEAR(sd_prepared_triangle(px, py, tri),
                  sd_triangle(px, py, {2.0f, 1.0f}, {7.0f, 6.0f}, {1.0f, 7.0f}),
                  1e-5f);
      EXPECT_NEAR(sd_prepared_polygon(px, py, poly),
                  sd_polygon(px, py, poly_verts, 4), 1e-5f);
      EXPECT_NEAR(sd_prepared_arc(px, py, arc),
                  sd_arc(px, py, 4.0f, 4.0f, 2.5f, -0.8f, 1.7f, 0.35f), 1e-5f);
      EXPECT_NEAR(
          sd_prepared_sine_wave(px, py, wave),
          sd_sine_wave(px, py, 1.0f, 8.0f, 4.0f, 0.6f, 0.7f, 0.4f, true),
          1e-5f);
    }
  }
}

TEST(Sdf, DegenerateAndCollinearTrianglesAreFiniteAndNonFlooding) {
  const float d_coincident =
      sd_triangle(5.0f, 5.0f, {2.0f, 2.0f}, {2.0f, 2.0f}, {8.0f, 2.0f});
  EXPECT_TRUE(std::isfinite(d_coincident));
  EXPECT_GE(d_coincident, 0.0f);

  const float d_point =
      sd_triangle(2.0f, 2.0f, {2.0f, 2.0f}, {2.0f, 2.0f}, {2.0f, 2.0f});
  EXPECT_TRUE(std::isfinite(d_point));
  EXPECT_GE(d_point, 0.0f);

  const float d_collinear =
      sd_triangle(0.0f, 5.0f, {2.0f, 5.0f}, {6.0f, 5.0f}, {10.0f, 5.0f});
  EXPECT_TRUE(std::isfinite(d_collinear));
  EXPECT_GT(d_collinear, 1.5f);

  Surface s;
  EXPECT_TRUE(s.resize(16, 10, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);
  c.fill_triangle({2.0f, 5.0f}, {6.0f, 5.0f}, {10.0f, 5.0f}, Color::WHITE);
  EXPECT_EQ(s.get_pixel(0, 5), Color::BLACK);
}

}  // namespace esphome::elements::test
