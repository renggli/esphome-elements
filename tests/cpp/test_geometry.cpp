#include <cmath>
#include <limits>

#include "esphome/core/helpers.h"
#include "geometry.h"
#include "ram_buffer.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Geometry, PointEquality) {
  Point<int> a{.x = 3, .y = 4};
  Point<int> b{.x = 3, .y = 4};
  Point<int> c{.x = 3, .y = 5};
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a == c);
}

TEST(Geometry, AnchorGetFloatWithOriginOffsetsAndFractions) {
  Rect<int> bounds{10, 20, 100, 50};

  Anchor center;
  const Point<float> c = center.get_float(bounds);
  EXPECT_NEAR(c.x, 60.0f, 1e-5f);
  EXPECT_NEAR(c.y, 45.0f, 1e-5f);

  Anchor top_left{.offset = {.x = 2, .y = -3},
                  .fraction = {.x = 0.0f, .y = 0.0f}};
  const Point<float> tl = top_left.get_float(bounds);
  EXPECT_NEAR(tl.x, 12.0f, 1e-5f);
  EXPECT_NEAR(tl.y, 17.0f, 1e-5f);

  Anchor bottom_right{.offset = {.x = -1, .y = 4},
                      .fraction = {.x = 1.0f, .y = 1.0f}};
  const Point<float> br = bottom_right.get_float(bounds);
  EXPECT_NEAR(br.x, 109.0f, 1e-5f);
  EXPECT_NEAR(br.y, 74.0f, 1e-5f);
}

TEST(Geometry, InsetsDefaults) {
  Insets insets;
  EXPECT_EQ(insets.top, 0);
  EXPECT_EQ(insets.right, 0);
  EXPECT_EQ(insets.bottom, 0);
  EXPECT_EQ(insets.left, 0);
}

TEST(Geometry, RectOperations) {
  Rect<int> a{.x = 2, .y = 3, .w = 10, .h = 8};
  Rect<int> b{.x = 6, .y = 5, .w = 10, .h = 10};
  EXPECT_EQ(a.x2(), 12);
  EXPECT_EQ(a.y2(), 11);
  EXPECT_FALSE(a.empty());
  EXPECT_TRUE(a.contains(2, 3));
  EXPECT_TRUE(a.contains(11, 10));
  EXPECT_FALSE(a.contains(12, 10));
  EXPECT_EQ(a.intersect(b), (Rect<int>{.x = 6, .y = 5, .w = 6, .h = 6}));

  Rect<int> disjoint{.x = 20, .y = 20, .w = 4, .h = 4};
  EXPECT_TRUE(a.intersect(disjoint).empty());

  Rect<float> f{.x = 1.2f, .y = 2.8f, .w = 3.5f, .h = 2.4f};
  EXPECT_NEAR(f.center().x, 2.95f, 1e-5f);
  EXPECT_NEAR(f.center().y, 4.0f, 1e-5f);

  Anchor anchor{.offset = {.x = 1, .y = -1},
                .fraction = {.x = 0.5f, .y = 0.5f}};
  const Point<float> pf = anchor.get_float(f);
  EXPECT_NEAR(pf.x, 3.95f, 1e-5f);
  EXPECT_NEAR(pf.y, 3.0f, 1e-5f);
  const Point<float> pa = anchor.get_float(a);
  EXPECT_NEAR(pa.x, 8.0f, 1e-5f);
  EXPECT_NEAR(pa.y, 6.0f, 1e-5f);
}

TEST(Geometry, AlignFlags) {
  EXPECT_EQ(static_cast<uint8_t>(Align::CENTER),
            static_cast<uint8_t>(Align::CENTER_VERTICAL) |
                static_cast<uint8_t>(Align::CENTER_HORIZONTAL));
  EXPECT_EQ(
      static_cast<uint8_t>(Align::BOTTOM_RIGHT),
      static_cast<uint8_t>(Align::BOTTOM) | static_cast<uint8_t>(Align::RIGHT));
}

TEST(TestFramework, ExpectNearRejectsNonFiniteAndMocksValidateOverflowAndOom) {
  auto check_near = [](double a, double b, double eps) {
    elements_test::TestContext inner;
    {
      elements_test::TestContext& _ctx = inner;
      EXPECT_NEAR(a, b, eps);
    }
    return inner.failures;
  };
  EXPECT_EQ(check_near(1.0, 1.0, 0.01), 0);
  EXPECT_EQ(check_near(NAN, 0.0, 1.0), 1);
  EXPECT_EQ(check_near(0.0, NAN, 1.0), 1);
  EXPECT_EQ(check_near(NAN, NAN, 1.0), 1);
  EXPECT_EQ(check_near(INFINITY, INFINITY, 1.0), 1);
  EXPECT_EQ(check_near(0.0, 0.0, NAN), 1);

  EXPECT_FALSE(parse_number<uint8_t>("256").has_value());
  EXPECT_FALSE(parse_number<int8_t>("200").has_value());
  EXPECT_FALSE(parse_number<int8_t>("-200").has_value());
  EXPECT_FALSE(parse_number<uint32_t>("99999999999999999999").has_value());
  EXPECT_EQ(parse_number<uint8_t>("255").value_or(0), 255);

  RAMAllocator<uint8_t> alloc;
  uint8_t* raw = alloc.allocate(4);
  ASSERT_TRUE(raw != nullptr);
  EXPECT_EQ(raw[0], uint8_t(0xCD));
  alloc.deallocate(raw, 4);

  esphome::test::g_mock_ram_alloc_fail_after = 1;
  RAMBuffer<uint32_t> buf;
  EXPECT_TRUE(buf.resize(4));
  EXPECT_FALSE(buf.resize(8));
  esphome::test::g_mock_ram_alloc_fail_after = -1;
}

}  // namespace esphome::elements::test
