#include <cmath>

#include "canvas.h"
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

  const ColorF mixed = mix_color({1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.25f);
  EXPECT_NEAR(mixed.r, 0.75f, 1e-5f);
  EXPECT_NEAR(mixed.g, 0.25f, 1e-5f);
  EXPECT_NEAR(mixed.b, 0.0f, 1e-5f);

  ColorF acc{0.0f, 0.0f, 0.0f, 0.0f};
  blend_over(acc, {1.0f, 0.0f, 0.0f}, 0.5f);
  blend_over(acc, {0.0f, 0.0f, 1.0f}, 0.5f);
  EXPECT_NEAR(acc.r, 0.25f, 1e-5f);
  EXPECT_NEAR(acc.b, 0.5f, 1e-5f);
  EXPECT_NEAR(acc.a, 0.75f, 1e-5f);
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

  const PreparedUnevenCapsule cap =
      prepare_uneven_capsule(0.0f, 0.0f, 0.0f, 3.0f, 1.0f, 0.2f);
  EXPECT_LT(sd_prepared_uneven_capsule(0.0f, 0.0f, cap), 0.0f);
  EXPECT_GT(sd_prepared_uneven_capsule(2.0f, 3.0f, cap), 0.0f);

  // Triangle interior, edge, and exterior above apex (no corner artifacts).
  const Vec2 a{5.0f, 1.0f};
  const Vec2 b{9.0f, 8.0f};
  const Vec2 c{1.0f, 8.0f};
  const PreparedTriangle tri = prepare_triangle(a, b, c);
  EXPECT_LT(sd_prepared_triangle(5.0f, 5.0f, tri), 0.0f);
  EXPECT_NEAR(sd_prepared_triangle(5.0f, 8.0f, tri), 0.0f, 1e-5f);
  EXPECT_GT(sd_prepared_triangle(5.0f, 0.0f, tri), 0.5f);
  EXPECT_GT(sd_prepared_triangle(9.5f, 8.5f, tri), 0.5f);

  const Vec2 square[] = {
      {0.0f, 0.0f}, {4.0f, 0.0f}, {4.0f, 4.0f}, {0.0f, 4.0f}};
  EXPECT_NEAR(sd_polygon(2.0f, 2.0f, square, 4), -2.0f, 1e-5f);
  EXPECT_NEAR(sd_polygon(5.0f, 2.0f, square, 4), 1.0f, 1e-5f);

  const PreparedArc arc = prepare_arc(0.0f, 0.0f, 3.0f, -1.0f, 1.0f, 0.4f);
  EXPECT_LT(sd_prepared_arc(3.0f, 0.0f, arc), 0.0f);
  EXPECT_GT(sd_prepared_arc(-3.0f, 0.0f, arc), 0.0f);
}

TEST(Sdf, SmoothOperatorsAndPolygons) {
  // Smooth min: equal inputs blend by k/4; far-apart inputs match min.
  EXPECT_NEAR(sdf_smin(2.0f, 2.0f, 1.0f), 1.75f, 1e-5f);
  EXPECT_NEAR(sdf_smin(1.0f, 5.0f, 1.0f), 1.0f, 1e-5f);
  EXPECT_NEAR(sdf_smin(2.0f, 2.0f, 0.0f), 2.0f, 1e-5f);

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

  // prepared arc edge cases: degenerate a0 == a1, obtuse arc, and full circle.
  const PreparedArc arc_deg = prepare_arc(0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.5f);
  EXPECT_NEAR(sd_prepared_arc(3.0f, 0.0f, arc_deg), -0.5f, 1e-5f);
  EXPECT_NEAR(sd_prepared_arc(-3.0f, 0.0f, arc_deg), 5.5f, 1e-5f);
  const float arc_obtuse_exp =
      2.0f * 3.0f * std::sin(0.5f * (1.5f * 3.14159265f - 4.5f)) - 0.4f;
  const PreparedArc arc_obtuse =
      prepare_arc(0.0f, 0.0f, 3.0f, 0.0f, 4.5f, 0.4f);
  EXPECT_NEAR(sd_prepared_arc(0.0f, -3.0f, arc_obtuse), arc_obtuse_exp, 1e-4f);
  const PreparedArc arc_full =
      prepare_arc(0.0f, 0.0f, 3.0f, 0.0f, kTwoPi, 0.5f);
  EXPECT_NEAR(sd_prepared_arc(-2.5f, 0.0f, arc_full), 0.0f, 1e-5f);
}

TEST(Sdf, PreparedPolygonAndByteConversion) {
  EXPECT_EQ(float_to_u8(-0.2f), 0);
  EXPECT_EQ(float_to_u8(0.0f), 0);
  EXPECT_EQ(float_to_u8(0.5f), 128);
  EXPECT_EQ(float_to_u8(1.0f), 255);
  EXPECT_EQ(float_to_u8(1.4f), 255);

  const Vec2 poly_verts[] = {
      {1.0f, 1.0f}, {6.0f, 2.0f}, {5.0f, 7.0f}, {2.0f, 6.0f}};
  const PreparedPolygon poly = prepare_polygon(poly_verts, 4);

  for (float py = 0.0f; py <= 8.0f; py += 1.25f) {
    for (float px = 0.0f; px <= 8.0f; px += 1.25f) {
      EXPECT_NEAR(sd_prepared_polygon(px, py, poly),
                  sd_polygon(px, py, poly_verts, 4), 1e-5f);
    }
  }
}

TEST(Sdf, DegenerateAndCollinearTrianglesAreFiniteAndNonFlooding) {
  const PreparedTriangle tri_coinc =
      prepare_triangle({2.0f, 2.0f}, {2.0f, 2.0f}, {8.0f, 2.0f});
  const float d_coincident = sd_prepared_triangle(5.0f, 5.0f, tri_coinc);
  EXPECT_TRUE(std::isfinite(d_coincident));
  EXPECT_GE(d_coincident, 0.0f);

  const PreparedTriangle tri_pt =
      prepare_triangle({2.0f, 2.0f}, {2.0f, 2.0f}, {2.0f, 2.0f});
  const float d_point = sd_prepared_triangle(2.0f, 2.0f, tri_pt);
  EXPECT_TRUE(std::isfinite(d_point));
  EXPECT_GE(d_point, 0.0f);

  const PreparedTriangle tri_col =
      prepare_triangle({2.0f, 5.0f}, {6.0f, 5.0f}, {10.0f, 5.0f});
  const float d_collinear = sd_prepared_triangle(0.0f, 5.0f, tri_col);
  EXPECT_TRUE(std::isfinite(d_collinear));
  EXPECT_GT(d_collinear, 1.5f);

  Surface s;
  EXPECT_TRUE(s.resize(16, 10, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);
  c.fill_triangle({2.0f, 5.0f}, {6.0f, 5.0f}, {10.0f, 5.0f}, Color::WHITE);
  EXPECT_EQ(s.get_pixel(0, 5), Color::BLACK);
}

TEST(Sdf, EnclosingUnevenCapsulesCollapseToLargerCircle) {
  const PreparedUnevenCapsule c1 =
      prepare_uneven_capsule(0.0f, 0.0f, 2.0f, 0.0f, 10.0f, 4.0f);
  const PreparedUnevenCapsule c2 =
      prepare_uneven_capsule(0.0f, 0.0f, 2.0f, 0.0f, 4.0f, 10.0f);
  for (float py = -12.0f; py <= 12.0f; py += 3.0f) {
    for (float px = -12.0f; px <= 14.0f; px += 3.0f) {
      const float d1 = sd_prepared_uneven_capsule(px, py, c1);
      const float d2 = sd_prepared_uneven_capsule(px, py, c2);
      EXPECT_TRUE(std::isfinite(d1));
      EXPECT_TRUE(std::isfinite(d2));
      EXPECT_NEAR(d1, sd_circle(px, py, 0.0f, 0.0f, 10.0f), 1e-4f);
      EXPECT_NEAR(d2, sd_circle(px, py, 2.0f, 0.0f, 10.0f), 1e-4f);
    }
  }
}

TEST(Sdf, SmoothstepHandlesEqualEdgesAndNonFiniteInputs) {
  EXPECT_TRUE(std::isfinite(sdf_smoothstep(2.0f, 2.0f, 1.0f)));
  EXPECT_TRUE(std::isfinite(sdf_smoothstep(2.0f, 2.0f, 2.0f)));
  EXPECT_TRUE(std::isfinite(sdf_smoothstep(2.0f, 2.0f, 3.0f)));
  EXPECT_NEAR(sdf_smoothstep(2.0f, 2.0f, 1.0f), 0.0f, 1e-6f);
  EXPECT_NEAR(sdf_smoothstep(2.0f, 2.0f, 3.0f), 1.0f, 1e-6f);
  EXPECT_NEAR(sdf_smoothstep(0.0f, 1.0f, NAN), 0.0f, 1e-6f);

  EXPECT_GT(sd_polygon(0.0f, 0.0f, nullptr, 3), 1e6f);
  EXPECT_GT(sd_polygon(0.0f, 0.0f, nullptr, 32), 1e6f);
}

}  // namespace esphome::elements::test
