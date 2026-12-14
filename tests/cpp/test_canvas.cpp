#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

#include "canvas.h"
#include "esphome/components/image/image.h"
#include "font.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

Color read_surface_rgb(const Surface& s, int x, int y) {
  const uint8_t* row = s.row_ptr(y);
  switch (s.format()) {
    case Surface::Format::RGB888: {
      const uint8_t* p = row + static_cast<size_t>(x) * 3u;
      return Color(p[0], p[1], p[2], 0);
    }
    case Surface::Format::RGBA8888_PREMUL: {
      const uint8_t* p = row + static_cast<size_t>(x) * 4u;
      return Color(p[0], p[1], p[2], p[3]);
    }
    case Surface::Format::RGB565: {
      const uint8_t* p = row + static_cast<size_t>(x) * 2u;
      const uint16_t v =
          static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
      return rgb565_to_color(v);
    }
  }
  return Color::BLACK;
}

}  // namespace

TEST(Canvas, SurfaceFormatsFlushAndRgb565Readout) {
  for (auto fmt : {Surface::Format::RGB888, Surface::Format::RGBA8888_PREMUL,
                   Surface::Format::RGB565}) {
    Surface s;
    EXPECT_TRUE(s.resize(8, 6, fmt));
    EXPECT_TRUE(s.valid());
    EXPECT_EQ(s.width(), 8);
    EXPECT_EQ(s.height(), 6);
    s.clear({16, 32, 64, 255});

    Canvas c(s);
    c.set_pixel(3, 2, Color(248, 0, 0));
    c.set_pixel(7, 5, Color(0, 252, 0));

    MockDisplay disp(8, 6);
    s.flush_to(disp);
    const Color expected_r =
        fmt == Surface::Format::RGB565 ? Color(255, 0, 0) : Color(248, 0, 0);
    const Color expected_g =
        fmt == Surface::Format::RGB565 ? Color(0, 255, 0) : Color(0, 252, 0);
    EXPECT_EQ(disp.get_pixel(3, 2), expected_r);
    EXPECT_EQ(disp.get_pixel(7, 5), expected_g);

    std::vector<uint16_t> rgb565(48, 0);
    s.copy_rgb565_to(rgb565.data());
    EXPECT_EQ(rgb565[2 * 8 + 3], color_to_rgb565(Color(248, 0, 0)));
    EXPECT_EQ(rgb565[5 * 8 + 7], color_to_rgb565(Color(0, 252, 0)));
  }
}

TEST(Canvas, SurfacePoolLifecycleAndZeroChurn) {
  SurfacePool pool;
  Surface* a = pool.acquire(10, 10);
  EXPECT_TRUE(a != nullptr);
  EXPECT_EQ(a->format(), Surface::Format::RGBA8888_PREMUL);
  const uint8_t* ptr_a = a->row_ptr(0);

  Surface* b = pool.acquire(6, 6);
  EXPECT_TRUE(b != nullptr);
  EXPECT_NE(a, b);

  pool.release(a);
  Surface* reused = pool.acquire(8, 8);
  EXPECT_EQ(reused, a);
  EXPECT_EQ(reused->row_ptr(0), ptr_a);

  pool.release(reused);
  pool.release(b);
  pool.shrink();
  EXPECT_FALSE(reused->valid());
  EXPECT_FALSE(b->valid());
}

TEST(Canvas, CullingClippingAndTransforms) {
  Surface s;
  EXPECT_TRUE(s.resize(16, 16, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);

  EXPECT_FALSE(c.is_empty());
  EXPECT_TRUE(c.is_visible(Rect<float>{15.5f, 15.5f, 2.0f, 2.0f}));
  EXPECT_FALSE(c.is_visible(Rect<float>{16.0f, 0.0f, 4.0f, 4.0f}));
  EXPECT_FALSE(c.is_visible(Rect<int>{-4, -4, 4, 4}));

  {
    auto tr = c.push_translate(4.0f, 5.0f);
    EXPECT_EQ(c.visible_rect(Rect<float>{-2.0f, -1.0f, 5.0f, 4.0f}),
              (Rect<int>{2, 4, 5, 4}));
    {
      auto cl = c.push_clip(Rect<int>{0, 0, 4, 4});
      EXPECT_FALSE(cl.is_empty());
      EXPECT_EQ(c.clip_rect(), (Rect<int>{4, 5, 4, 4}));
      c.clear(Color(10, 20, 30));
    }
    EXPECT_EQ(c.clip_rect(), (Rect<int>{0, 0, 16, 16}));
    {
      auto empty_cl = c.push_clip(Rect<int>{20, 20, 4, 4});
      EXPECT_TRUE(empty_cl.is_empty());
      EXPECT_TRUE(c.is_empty());
      c.set_pixel(0, 0, Color::WHITE);
    }
  }
  EXPECT_EQ(c.origin().x, 0.0f);
  EXPECT_EQ(c.origin().y, 0.0f);
  EXPECT_EQ(read_surface_rgb(s, 3, 5), Color::BLACK);
  EXPECT_EQ(read_surface_rgb(s, 4, 5), Color(10, 20, 30));
  EXPECT_EQ(read_surface_rgb(s, 7, 8), Color(10, 20, 30));
  EXPECT_EQ(read_surface_rgb(s, 8, 8), Color::BLACK);
}

TEST(Canvas, ScopedLayerElisionAndPooledCompositing) {
  Surface s;
  EXPECT_TRUE(s.resize(12, 12, Surface::Format::RGB888));
  s.clear({20, 40, 60, 255});
  SurfacePool pool;
  Canvas c(s, &pool);

  // alpha <= 0 culls entire subtree
  {
    auto layer = c.push_layer(Rect<float>{0, 0, 12, 12}, 0.0f);
    EXPECT_TRUE(layer.is_empty());
    EXPECT_TRUE(c.is_empty());
    c.clear(Color::WHITE);
  }
  EXPECT_EQ(read_surface_rgb(s, 2, 2), Color(20, 40, 60));

  // alpha == 1 && NORMAL clips in place (no pool acquisition)
  {
    auto layer = c.push_layer(Rect<float>{2, 2, 4, 4}, 1.0f, BlendMode::NORMAL);
    EXPECT_FALSE(layer.is_empty());
    c.set_pixel(2, 2, Color(200, 100, 50));
    c.set_pixel(0, 0, Color::WHITE);  // clipped out
  }
  EXPECT_EQ(read_surface_rgb(s, 2, 2), Color(200, 100, 50));
  EXPECT_EQ(read_surface_rgb(s, 0, 0), Color(20, 40, 60));

  // Additive layer composites cleanly over destination
  s.clear({100, 100, 100, 255});
  {
    auto layer = c.push_layer(Rect<float>{3, 3, 4, 4}, 1.0f, BlendMode::ADD);
    c.set_pixel(4, 4, Color(50, 80, 120));
  }
  EXPECT_EQ(read_surface_rgb(s, 4, 4), Color(150, 180, 220));
  EXPECT_EQ(read_surface_rgb(s, 3, 3), Color(100, 100, 100));  // untouched

  // Semi-transparent layer blends anti-aliased edge without black halo
  s.clear({0, 0, 0, 255});
  {
    auto layer =
        c.push_layer(Rect<float>{0, 0, 12, 12}, 0.5f, BlendMode::NORMAL);
    c.fill_rect(Rect<float>{2.0f, 2.0f, 4.0f, 4.0f}, Color(255, 255, 255));
  }
  const Color mid = read_surface_rgb(s, 3, 3);
  EXPECT_GT(mid.r, 175);
  EXPECT_LT(mid.r, 195);

  // Non-NORMAL blend modes (ADD / MULTIPLY) inside a semi-transparent
  // RGBA8888_PREMUL layer follow exact Porter-Duff separable compositing.
  Surface premul;
  EXPECT_TRUE(premul.resize(8, 8, Surface::Format::RGBA8888_PREMUL));
  premul.clear({0, 0, 0, 0});
  {
    Canvas pc(premul);
    pc.fill_rect(Rect<float>{1.0f, 1.0f, 3.0f, 3.0f},
                 Paint::solid(Color(100, 160, 200), 153.0f / 255.0f));
    pc.fill_rect(
        Rect<float>{1.0f, 1.0f, 3.0f, 3.0f},
        Paint::solid(Color(80, 100, 150), 128.0f / 255.0f, BlendMode::ADD));

    pc.fill_rect(Rect<float>{4.0f, 4.0f, 2.0f, 2.0f},
                 Paint::solid(Color(200, 100, 100), 153.0f / 255.0f));
    pc.fill_rect(
        Rect<float>{4.0f, 4.0f, 2.0f, 2.0f},
        Paint::solid(Color(128, 255, 0), 128.0f / 255.0f, BlendMode::MULTIPLY));
  }
  const Color add_px = read_surface_rgb(premul, 2, 2);
  EXPECT_EQ(add_px.r, 100);
  EXPECT_EQ(add_px.g, 145);
  EXPECT_EQ(add_px.b, 167);
  EXPECT_EQ(add_px.w, 204);

  const Color mul_px = read_surface_rgb(premul, 4, 4);
  EXPECT_EQ(mul_px.r, 116);
  EXPECT_EQ(mul_px.g, 111);
  EXPECT_EQ(mul_px.b, 30);
  EXPECT_EQ(mul_px.w, 204);

  s.clear({20, 40, 60, 255});
  {
    auto layer =
        c.push_layer(Rect<float>{0, 0, 12, 12}, 0.8f, BlendMode::NORMAL);
    c.fill_rect(Rect<float>{2.0f, 2.0f, 4.0f, 4.0f},
                Paint::solid(Color(100, 160, 200), 153.0f / 255.0f));
    c.fill_rect(
        Rect<float>{2.0f, 2.0f, 4.0f, 4.0f},
        Paint::solid(Color(80, 100, 150), 128.0f / 255.0f, BlendMode::ADD));
  }
  const Color layer_px = read_surface_rgb(s, 3, 3);
  EXPECT_GT(layer_px.r, 80);
  EXPECT_GT(layer_px.g, 120);
  EXPECT_GT(layer_px.b, 140);
}

TEST(Canvas, PixelGridBlitAndRowView) {
  Surface dst;
  EXPECT_TRUE(dst.resize(10, 10, Surface::Format::RGB888));
  dst.clear({10, 20, 30, 255});

  Surface src;
  EXPECT_TRUE(src.resize(4, 4, Surface::Format::RGBA8888_PREMUL));
  src.clear({0, 0, 0, 0});
  {
    Canvas sc(src);
    sc.set_pixel(1, 1, Color(200, 100, 50));
    sc.blend_pixel(2, 1, Color(255, 255, 255), 0.5f);
  }

  Canvas dc(dst);
  dc.blit(src, 3, 4);
  EXPECT_EQ(read_surface_rgb(dst, 3, 4), Color(10, 20, 30));  // transparent src
  EXPECT_EQ(read_surface_rgb(dst, 4, 5), Color(200, 100, 50));
  EXPECT_GT(read_surface_rgb(dst, 5, 5).r, 170);

  // RowView unchecked write + fill_span
  dc.fill_span(0, 2, 6, Color(1, 2, 3));
  EXPECT_EQ(read_surface_rgb(dst, 2, 0), Color(1, 2, 3));
  EXPECT_EQ(read_surface_rgb(dst, 5, 0), Color(1, 2, 3));
  EXPECT_EQ(read_surface_rgb(dst, 6, 0), Color(10, 20, 30));

  RowView rv = dc.row_unchecked(9);
  rv.set(0, Color(77, 88, 99));
  rv.blend(1, Color(255, 255, 255), 1.0f);
  EXPECT_EQ(read_surface_rgb(dst, 0, 9), Color(77, 88, 99));
  EXPECT_EQ(read_surface_rgb(dst, 1, 9), Color(255, 255, 255));
}

TEST(Canvas, RoundedRectAndCircleFastPathMatchesFillSdf) {
  Surface fast_s, sdf_s;
  EXPECT_TRUE(fast_s.resize(24, 24, Surface::Format::RGB888));
  EXPECT_TRUE(sdf_s.resize(24, 24, Surface::Format::RGB888));
  fast_s.clear({0, 0, 0, 255});
  sdf_s.clear({0, 0, 0, 255});

  const Rect<float> rbox{2.25f, 3.5f, 18.0f, 15.0f};
  const float rad = 4.0f;
  const Color c1(220, 140, 40);

  Canvas c_fast(fast_s);
  Canvas c_sdf(sdf_s);
  c_fast.fill_rounded_rect(rbox, rad, c1);
  c_sdf.fill_sdf(
      rbox,
      [rbox, rad](float px, float py) {
        return sd_rounded_box(px, py, rbox.center().x, rbox.center().y,
                              0.5f * rbox.w, 0.5f * rbox.h, rad);
      },
      c1);

  for (int y = 0; y < 24; ++y) {
    for (int x = 0; x < 24; ++x) {
      EXPECT_EQ(read_surface_rgb(fast_s, x, y), read_surface_rgb(sdf_s, x, y));
    }
  }

  // Same equivalence check for fill_circle
  fast_s.clear({0, 0, 0, 255});
  sdf_s.clear({0, 0, 0, 255});
  const Vec2 ctr{12.3f, 11.7f};
  const float cr = 7.25f;
  const Color c2(40, 190, 240);

  c_fast.fill_circle(ctr, cr, c2);
  c_sdf.fill_sdf(
      Rect<float>{ctr.x - cr, ctr.y - cr, 2.0f * cr, 2.0f * cr},
      [ctr, cr](float px, float py) {
        return sd_circle(px, py, ctr.x, ctr.y, cr);
      },
      c2);

  for (int y = 0; y < 24; ++y) {
    for (int x = 0; x < 24; ++x) {
      EXPECT_EQ(read_surface_rgb(fast_s, x, y), read_surface_rgb(sdf_s, x, y));
    }
  }

  // Same equivalence check for fractional fill_rect
  fast_s.clear({0, 0, 0, 255});
  sdf_s.clear({0, 0, 0, 255});
  const Rect<float> fbox{3.5f, 4.25f, 11.0f, 9.5f};
  c_fast.fill_rect(fbox, c1);
  c_sdf.fill_sdf(
      fbox,
      [fbox](float px, float py) {
        return sd_box(px, py, fbox.center().x, fbox.center().y, 0.5f * fbox.w,
                      0.5f * fbox.h);
      },
      c1);
  for (int y = 0; y < 24; ++y) {
    for (int x = 0; x < 24; ++x) {
      EXPECT_EQ(read_surface_rgb(fast_s, x, y), read_surface_rgb(sdf_s, x, y));
    }
  }
}

TEST(Canvas, VectorPrimitivesLineArcCapsuleTrianglePolygon) {
  Surface s;
  EXPECT_TRUE(s.resize(32, 32, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);

  // Butt vs Round line caps
  c.stroke_line(Vec2{4.0f, 4.0f}, Vec2{12.0f, 4.0f},
                Stroke(2.0f, LineCap::BUTT), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 3, 4), Color::BLACK);
  EXPECT_EQ(read_surface_rgb(s, 8, 4), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 12, 4), Color::BLACK);

  c.stroke_line(Vec2{4.0f, 10.0f}, Vec2{12.0f, 10.0f},
                Stroke(2.0f, LineCap::ROUND), Color(255, 0, 0));
  EXPECT_GT(read_surface_rgb(s, 3, 10).r, 100);  // round cap extends left

  // Polyline & Triangle & Polygon & Capsule & Arc
  const Vec2 poly[] = {{2.0f, 20.0f}, {8.0f, 16.0f}, {14.0f, 20.0f}};
  c.stroke_polyline(poly, 3, 1.5f, Color(0, 255, 0));
  EXPECT_GT(read_surface_rgb(s, 8, 16).g, 150);

  c.fill_triangle(Vec2{20.0f, 2.0f}, Vec2{30.0f, 2.0f}, Vec2{25.0f, 10.0f},
                  Color(0, 128, 255));
  EXPECT_EQ(read_surface_rgb(s, 25, 5), Color(0, 128, 255));

  const Vec2 diamond[] = {
      {25.0f, 14.0f}, {30.0f, 19.0f}, {25.0f, 24.0f}, {20.0f, 19.0f}};
  c.fill_polygon(diamond, 4, Color(255, 200, 0));
  EXPECT_EQ(read_surface_rgb(s, 25, 19), Color(255, 200, 0));

  c.fill_capsule(Vec2{6.0f, 26.0f}, Vec2{16.0f, 26.0f}, 2.0f, 1.0f,
                 Color(200, 80, 220));
  EXPECT_EQ(read_surface_rgb(s, 6, 26), Color(200, 80, 220));

  c.stroke_arc(Vec2{24.0f, 27.0f}, 4.0f, 0.0f, std::numbers::pi_v<float>,
               Stroke(1.5f, LineCap::BUTT), Color(255, 255, 255));
  EXPECT_GT(read_surface_rgb(s, 24, 30).r, 150);

  // Thick butt-capped arc (stroke.width > 2 * radius) clamps inner cap at 0
  // and never pokes into the opposite half-plane.
  Surface arc_s;
  EXPECT_TRUE(arc_s.resize(20, 20, Surface::Format::RGB888));
  arc_s.clear({0, 0, 0, 255});
  Canvas arc_c(arc_s);
  arc_c.stroke_arc(Vec2{10.0f, 10.0f}, 2.0f, 0.0f, std::numbers::pi_v<float>,
                   Stroke(8.0f, LineCap::BUTT), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(arc_s, 10, 10), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(arc_s, 10, 4), Color::BLACK);
  EXPECT_EQ(read_surface_rgb(arc_s, 10, 14), Color::WHITE);
  EXPECT_GT(read_surface_rgb(arc_s, 10, 15).r, 200);

  // Stroke rounded rect & stroke circle
  c.stroke_rounded_rect(Rect<float>{1.0f, 1.0f, 10.0f, 8.0f}, 2.0f, 1.5f,
                        Color(100, 200, 100));
  c.stroke_circle(Vec2{16.0f, 16.0f}, 5.0f, 1.5f, Color(200, 100, 100));
  EXPECT_GT(read_surface_rgb(s, 16, 11).r, 100);
}

TEST(Canvas, DrawSurfaceFiltersAndCornerMask) {
  Surface src;
  EXPECT_TRUE(src.resize(4, 4, Surface::Format::RGB888));
  src.clear({0, 0, 0, 255});
  {
    Canvas sc(src);
    sc.fill_rect(Rect<float>{0, 0, 2, 2}, Color(200, 0, 0));
    sc.fill_rect(Rect<float>{2, 0, 2, 2}, Color(0, 200, 0));
    sc.fill_rect(Rect<float>{0, 2, 2, 2}, Color(0, 0, 200));
    sc.fill_rect(Rect<float>{2, 2, 2, 2}, Color(200, 200, 0));
  }

  Surface dst;
  EXPECT_TRUE(dst.resize(12, 12, Surface::Format::RGB888));
  dst.clear({0, 0, 0, 255});
  Canvas dc(dst);

  // 1:1 integer-aligned blit fast-path
  dc.draw_surface(src, Rect<float>{1.0f, 1.0f, 4.0f, 4.0f});
  EXPECT_EQ(read_surface_rgb(dst, 1, 1), Color(200, 0, 0));
  EXPECT_EQ(read_surface_rgb(dst, 3, 3), Color(200, 200, 0));

  // Box-filtered downscale (4x4 -> 2x2) averages quadrants
  dst.clear({0, 0, 0, 255});
  dc.draw_surface(src, Rect<float>{0.0f, 0.0f, 2.0f, 2.0f}, FilterMode::BOX);
  EXPECT_EQ(read_surface_rgb(dst, 0, 0), Color(200, 0, 0));
  EXPECT_EQ(read_surface_rgb(dst, 1, 1), Color(200, 200, 0));

  // Bilinear upscale with corner_radius clips outer corner
  dst.clear({0, 0, 0, 255});
  dc.draw_surface(src, Rect<float>{0.0f, 0.0f, 8.0f, 8.0f},
                  FilterMode::BILINEAR, 1.0f, BlendMode::NORMAL, 3.5f);
  EXPECT_EQ(read_surface_rgb(dst, 0, 0), Color::BLACK);
  EXPECT_GT(read_surface_rgb(dst, 2, 2).r, 150);
}

TEST(Canvas, LinearBlendEliminatesSubpixelBrightnessPump) {
  Surface s;
  EXPECT_TRUE(s.resize(16, 8, Surface::Format::RGB888));
  Canvas c(s);

  auto total_linear = [&]() {
    const LinearLut& lut = LinearLut::srgb_2_2();
    uint32_t sum = 0;
    for (int y = 0; y < 8; ++y) {
      for (int x = 0; x < 16; ++x) {
        sum += lut.to_linear[read_surface_rgb(s, x, y).r];
      }
    }
    return sum;
  };

  s.clear({0, 0, 0, 255});
  c.fill_rect(Rect<float>{4.0f, 2.0f, 2.0f, 4.0f}, Color::WHITE);
  const uint32_t aligned = total_linear();

  s.clear({0, 0, 0, 255});
  c.fill_rect(Rect<float>{4.5f, 2.0f, 2.0f, 4.0f}, Color::WHITE);
  const uint32_t half_shifted = total_linear();

  // Physical linear energy must stay within 2% across sub-pixel shifts.
  const float diff_pct =
      std::abs(static_cast<float>(half_shifted) - static_cast<float>(aligned)) /
      static_cast<float>(aligned);
  EXPECT_LT(diff_pct, 0.02f);
}

TEST(Canvas, Rgba8888PremulFlushAndReadoutPreservesAlpha) {
  Surface s;
  EXPECT_TRUE(s.resize(4, 4, Surface::Format::RGBA8888_PREMUL));
  s.clear({0, 0, 0, 0});
  Canvas c(s);
  c.blend_pixel(1, 1, Color::WHITE, 0.25f);

  EXPECT_LT(s.get_pixel(1, 1).r, 100u);

  MockDisplay disp(4, 4);
  s.flush_to(disp);
  EXPECT_LT(disp.get_pixel(1, 1).r, 100u);

  std::vector<uint16_t> buf(16, 0);
  s.copy_rgb565_to(buf.data());
  EXPECT_LT(rgb565_to_color(buf[1 * 4 + 1]).r, 100u);
}

TEST(Canvas, DrawSurfaceAndImageHonorFractionalTranslate) {
  Surface src;
  EXPECT_TRUE(src.resize(2, 1, Surface::Format::RGB888));
  src.clear({0, 0, 0, 255});
  {
    Canvas sc(src);
    sc.set_pixel(0, 0, Color(255, 0, 0));
    sc.set_pixel(1, 0, Color(0, 0, 255));
  }

  image::Image img(2, 1);
  img.set_has_transparency(false);
  img.set_pixel_raw(0, 0, Color(255, 0, 0, 255));
  img.set_pixel_raw(1, 0, Color(0, 0, 255, 255));

  Surface dst_s, dst_i;
  EXPECT_TRUE(dst_s.resize(6, 4, Surface::Format::RGB888));
  EXPECT_TRUE(dst_i.resize(6, 4, Surface::Format::RGB888));
  dst_s.clear({0, 0, 0, 255});
  dst_i.clear({0, 0, 0, 255});

  Canvas cs(dst_s), ci(dst_i);
  {
    auto tr_s = cs.push_translate(0.5f, 0.0f);
    cs.draw_surface(src, Rect<float>{1.0f, 1.0f, 2.0f, 1.0f},
                    FilterMode::BILINEAR);
  }
  {
    auto tr_i = ci.push_translate(0.5f, 0.0f);
    ci.draw_image(img, Rect<float>{1.0f, 1.0f, 2.0f, 1.0f},
                  FilterMode::BILINEAR);
  }

  const Color ps = read_surface_rgb(dst_s, 2, 1);
  const Color pi = read_surface_rgb(dst_i, 2, 1);
  EXPECT_GT(ps.r, 60u);
  EXPECT_GT(ps.b, 60u);
  EXPECT_GT(pi.r, 60u);
  EXPECT_GT(pi.b, 60u);
}

TEST(Canvas, StrokeArcButtCapInteriorAntiAliasingAndReflex) {
  constexpr float kPi = std::numbers::pi_v<float>;
  Surface acute;
  EXPECT_TRUE(acute.resize(24, 24, Surface::Format::RGB888));
  acute.clear({0, 0, 0, 255});
  Canvas ca(acute);
  ca.stroke_arc(Vec2{12.0f, 12.4f}, 8.0f, 0.0f, 0.5f * kPi,
                Stroke(4.0f, LineCap::BUTT, 1.0f), Color::WHITE);
  const Color edge_px = read_surface_rgb(acute, 20, 12);
  EXPECT_GT(edge_px.r, 100u);
  EXPECT_LT(edge_px.r, 230u);

  Surface reflex;
  EXPECT_TRUE(reflex.resize(24, 24, Surface::Format::RGB888));
  reflex.clear({0, 0, 0, 255});
  Canvas cr(reflex);
  cr.stroke_arc(Vec2{12.0f, 12.0f}, 8.0f, 0.0f, 1.95f * kPi,
                Stroke(4.0f, LineCap::BUTT, 1.0f), Color::WHITE);
  EXPECT_GT(read_surface_rgb(reflex, 4, 12).r, 240u);
}

TEST(Canvas, CanvasDrawTextCullsWithFullOutlineAndWeight) {
  TestCanvas c(24, 20);
  {
    auto clip = c->push_clip(Rect<float>{0.0f, 0.0f, 10.0f, 20.0f});
    c->draw_text({12.2f, 4.0f}, "I", StrokeFont::instance(), Align::TOP_LEFT,
                 {
                     .fill = Paint::solid(Color::WHITE),
                     .outline_paint = Paint::solid(Color(0, 255, 0)),
                     .outline_width = 3.0f,
                     .size = 10.0f,
                 });
  }
  EXPECT_GT(c.pixel_count_in(Rect<int>{8, 4, 2, 12}), 0);
}

TEST(Canvas, NanInputsAreRejectedWithoutUb) {
  const float qnan = std::numeric_limits<float>::quiet_NaN();
  EXPECT_TRUE((Rect<float>{0.0f, 0.0f, qnan, 4.0f}.empty()));
  EXPECT_TRUE((Rect<float>{qnan, 0.0f, 4.0f, 4.0f}.empty()));
  EXPECT_TRUE(Paint::solid(Color::WHITE, qnan).is_invisible());

  Surface s;
  EXPECT_TRUE(s.resize(8, 8, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);
  c.fill_rect(Rect<float>{0.0f, 0.0f, qnan, 4.0f}, Color::WHITE);
  c.fill_circle(Vec2{4.0f, 4.0f}, qnan, Color::WHITE);
  c.stroke_line(Vec2{qnan, 0.0f}, Vec2{4.0f, 4.0f}, 1.0f, Color::WHITE);
  c.stroke_arc(Vec2{4.0f, 4.0f}, 3.0f, 0.0f, qnan, 1.0f, Color::WHITE);
  c.fill_rect(Rect<float>{1.0f, 1.0f, 4.0f, 4.0f},
              Paint::solid(Color::WHITE, qnan));

  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      EXPECT_EQ(s.get_pixel(x, y), Color::BLACK);
    }
  }
}

TEST(Canvas, BoxFilterNonIntegerDownscaleIsAreaWeighted) {
  Surface src;
  EXPECT_TRUE(src.resize(3, 1, Surface::Format::RGB888));
  src.clear({0, 0, 0, 255});
  {
    Canvas sc(src);
    sc.set_pixel(0, 0, Color(255, 0, 0));
    sc.set_pixel(1, 0, Color(0, 255, 0));
    sc.set_pixel(2, 0, Color(0, 0, 255));
  }

  Surface dst;
  EXPECT_TRUE(dst.resize(2, 1, Surface::Format::RGB888));
  dst.clear({0, 0, 0, 255});
  Canvas dc(dst);
  dc.draw_surface(src, Rect<float>{0.0f, 0.0f, 2.0f, 1.0f}, FilterMode::BOX);

  const Color p0 = read_surface_rgb(dst, 0, 0);
  const Color p1 = read_surface_rgb(dst, 1, 0);
  EXPECT_GT(p0.r, 155u);
  EXPECT_LT(p0.g, 100u);
  EXPECT_GT(p1.b, 155u);
  EXPECT_LT(p1.g, 100u);
}

TEST(Canvas, PushClipIntAndFloatMatchUnderFractionalOrigin) {
  Surface s;
  EXPECT_TRUE(s.resize(16, 16, Surface::Format::RGB888));
  Canvas c(s);
  auto tr = c.push_translate(0.5f, 0.5f);

  Rect<int> int_clip{};
  {
    auto cl = c.push_clip(Rect<int>{1, 1, 4, 4});
    int_clip = c.clip_rect();
  }
  Rect<int> float_clip{};
  {
    auto cl = c.push_clip(Rect<float>{1.0f, 1.0f, 4.0f, 4.0f});
    float_clip = c.clip_rect();
  }
  EXPECT_EQ(int_clip, float_clip);
}

TEST(Canvas, StrokePolylineMatchesExactSegmentUnion) {
  static constexpr Vec2 kPts[] = {
      {1.0f, 1.0f}, {14.0f, 2.0f}, {2.0f, 10.0f}, {14.0f, 14.0f}, {1.0f, 14.0f},
  };
  Surface fast_s, ref_s;
  EXPECT_TRUE(fast_s.resize(16, 16, Surface::Format::RGB888));
  EXPECT_TRUE(ref_s.resize(16, 16, Surface::Format::RGB888));
  fast_s.clear({0, 0, 0, 255});
  ref_s.clear({0, 0, 0, 255});

  Canvas cf(fast_s), cr(ref_s);
  const Stroke stroke(1.5f, LineCap::ROUND, 1.0f);
  cf.stroke_polyline(kPts, 5, stroke, Color(200, 120, 40));

  const float hw = 0.5f * stroke.width;
  cr.fill_sdf(
      Rect<float>{0.0f, 0.0f, 16.0f, 16.0f},
      [hw](float px, float py) {
        float min_d2 = 1e18f;
        for (size_t i = 0; i < 4; ++i) {
          min_d2 =
              std::min(min_d2, sd_segment_sq(px, py, kPts[i].x, kPts[i].y,
                                             kPts[i + 1].x, kPts[i + 1].y));
        }
        return std::sqrt(min_d2) - hw;
      },
      Color(200, 120, 40), stroke.aa);

  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      EXPECT_EQ(read_surface_rgb(fast_s, x, y), read_surface_rgb(ref_s, x, y));
    }
  }
}

TEST(Canvas, StrokeLineRowSpanMatchesReferenceSdfAndNarrowDiagonal) {
  struct SegmentCase {
    Vec2 a;
    Vec2 b;
    Stroke stroke;
  };
  const SegmentCase cases[] = {
      {{1.5f, 3.5f}, {14.5f, 3.5f}, Stroke(1.0f, LineCap::ROUND, 1.0f)},
      {{8.5f, 1.5f}, {8.5f, 14.5f}, Stroke(1.2f, LineCap::BUTT, 1.0f)},
      {{1.5f, 1.5f}, {13.5f, 13.5f}, Stroke(0.60f, LineCap::ROUND, 0.60f)},
      {{1.2f, 4.3f}, {15.1f, 6.8f}, Stroke(1.4f, LineCap::BUTT, 1.0f)},
      {{6.4f, 1.1f}, {9.2f, 14.9f}, Stroke(1.8f, LineCap::ROUND, 0.8f)},
      {{-2.0f, 5.5f}, {18.0f, 11.5f}, Stroke(1.5f, LineCap::ROUND, 1.0f)},
      {{7.5f, 7.5f}, {7.5f, 7.5f}, Stroke(2.2f, LineCap::ROUND, 1.0f)},
      {{7.5f, 7.5f}, {7.5f, 7.5f}, Stroke(2.2f, LineCap::BUTT, 1.0f)},
  };

  for (const auto& sc : cases) {
    for (const Vec2 origin : {Vec2{0.0f, 0.0f}, Vec2{1.25f, -0.75f}}) {
      Surface fast_s, ref_s;
      EXPECT_TRUE(fast_s.resize(16, 16, Surface::Format::RGB888));
      EXPECT_TRUE(ref_s.resize(16, 16, Surface::Format::RGB888));
      fast_s.clear({0, 0, 0, 255});
      ref_s.clear({0, 0, 0, 255});

      Canvas cf(fast_s), cr(ref_s);
      auto clip_f = cf.push_clip(Rect<float>{1.0f, 1.0f, 14.0f, 14.0f});
      auto clip_r = cr.push_clip(Rect<float>{1.0f, 1.0f, 14.0f, 14.0f});
      auto xf_f = cf.push_translate(origin);
      auto xf_r = cr.push_translate(origin);

      const Color col(180, 220, 90);
      cf.stroke_line(sc.a, sc.b, sc.stroke, col);

      const float hw = 0.5f * sc.stroke.width;
      const Rect<float> aabb{
          std::min(sc.a.x, sc.b.x) - hw,
          std::min(sc.a.y, sc.b.y) - hw,
          std::abs(sc.b.x - sc.a.x) + sc.stroke.width,
          std::abs(sc.b.y - sc.a.y) + sc.stroke.width,
      };
      const float dx = sc.b.x - sc.a.x;
      const float dy = sc.b.y - sc.a.y;
      const float len = std::sqrt(dx * dx + dy * dy);
      if (sc.stroke.cap == LineCap::ROUND) {
        cr.fill_sdf(
            aabb,
            [&](float px, float py) {
              return sd_segment(px, py, sc.a.x, sc.a.y, sc.b.x, sc.b.y) - hw;
            },
            col, sc.stroke.aa);
      } else if (len >= 1e-5f) {
        const float tx = dx / len;
        const float ty = dy / len;
        const float cx = 0.5f * (sc.a.x + sc.b.x);
        const float cy = 0.5f * (sc.a.y + sc.b.y);
        const float half_len = 0.5f * len;
        cr.fill_sdf(
            aabb,
            [=](float px, float py) {
              const float lx = px - cx;
              const float ly = py - cy;
              return sd_box(lx * tx + ly * ty, -lx * ty + ly * tx, 0.0f, 0.0f,
                            half_len, hw);
            },
            col, sc.stroke.aa);
      }

      for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
          EXPECT_EQ(read_surface_rgb(fast_s, x, y),
                    read_surface_rgb(ref_s, x, y));
        }
      }
    }
  }

  // Narrow ~1px 45-degree diagonal lights pixels on (k, k) at full brightness
  // without bleeding into perpendicular neighbor pixels (k + 1, k).
  Surface diag_s;
  EXPECT_TRUE(diag_s.resize(16, 16, Surface::Format::RGB888));
  diag_s.clear({0, 0, 0, 255});
  Canvas cd(diag_s);
  cd.stroke_line(Vec2{2.5f, 2.5f}, Vec2{13.5f, 13.5f},
                 Stroke(0.60f, LineCap::ROUND, 0.60f), Color::WHITE);
  for (int k = 3; k <= 12; ++k) {
    EXPECT_EQ(read_surface_rgb(diag_s, k, k), Color::WHITE);
    EXPECT_EQ(read_surface_rgb(diag_s, k + 1, k), Color::BLACK);
    EXPECT_EQ(read_surface_rgb(diag_s, k - 1, k), Color::BLACK);
  }
}

TEST(Canvas, ResolveTextOriginCentersSubpixelWithoutFloorBias) {
  const TextMetrics m{
      .width = 19.5f,
      .height = 9.9f,
      .ascent = 8.1f,
      .descent = 2.1f,
      .x_offset = 0.0f,
  };

  const Vec2 center =
      Canvas::resolve_text_origin({16.0f, 5.0f}, m, Align::CENTER);
  EXPECT_NEAR(center.x, 6.25f, 1e-4f);
  EXPECT_NEAR(center.y, 0.05f, 1e-4f);
  EXPECT_NEAR(center.x + 0.5f * m.width, 16.0f, 1e-4f);
  EXPECT_NEAR(center.y + 0.5f * m.height, 5.0f, 1e-4f);

  const Vec2 tl =
      Canvas::resolve_text_origin({2.5f, 3.25f}, m, Align::TOP_LEFT);
  EXPECT_NEAR(tl.x, 2.5f, 1e-4f);
  EXPECT_NEAR(tl.y, 3.25f, 1e-4f);

  const Vec2 br =
      Canvas::resolve_text_origin({30.0f, 28.0f}, m, Align::BOTTOM_RIGHT);
  EXPECT_NEAR(br.x, 10.5f, 1e-4f);
  EXPECT_NEAR(br.y, 18.1f, 1e-4f);

  const Vec2 bl_ctr =
      Canvas::resolve_text_origin({16.0f, 12.0f}, m, Align::BASELINE_CENTER);
  EXPECT_NEAR(bl_ctr.x, 6.25f, 1e-4f);
  EXPECT_NEAR(bl_ctr.y, 3.9f, 1e-4f);
}

TEST(Canvas, ApplyEdgeFadeAttenuatesLinearlyAndIsolatesBackdrop) {
  for (auto fmt : {Surface::Format::RGB888, Surface::Format::RGB565}) {
    Surface s;
    EXPECT_TRUE(s.resize(10, 4, fmt));
    s.clear({255, 255, 255, 255});
    Canvas c(s);
    c.apply_edge_fade(Rect<float>{0.0f, 0.0f, 10.0f, 4.0f}, 4.0f, 4.0f);
    EXPECT_LT(read_surface_rgb(s, 0, 1).r, read_surface_rgb(s, 1, 1).r);
    EXPECT_LT(read_surface_rgb(s, 1, 1).r, read_surface_rgb(s, 4, 1).r);
    EXPECT_GE(read_surface_rgb(s, 4, 1).r, 248);
    EXPECT_EQ(read_surface_rgb(s, 9, 1).r, read_surface_rgb(s, 0, 1).r);
  }

  // Force-isolated opaque NORMAL layer attenuates layer alpha without darkening
  // the underlying backdrop.
  Surface bg;
  EXPECT_TRUE(bg.resize(10, 4, Surface::Format::RGB888));
  bg.clear({200, 0, 0, 255});
  Canvas cb(bg);
  {
    auto layer = cb.push_layer(Rect<float>{0.0f, 0.0f, 10.0f, 4.0f}, 1.0f,
                               BlendMode::NORMAL, /*force_isolate=*/true);
    cb.fill_rect(Rect<float>{0.0f, 0.0f, 10.0f, 4.0f}, Color::WHITE);
    cb.apply_edge_fade(Rect<float>{0.0f, 0.0f, 10.0f, 4.0f}, 4.0f, 0.0f);
  }
  const Color edge = read_surface_rgb(bg, 0, 1);
  EXPECT_GT(edge.r, 175);
  EXPECT_LT(edge.g, read_surface_rgb(bg, 4, 1).g);
}

TEST(Canvas, DrawSurfaceTransformedSupportsPivotScaleRotationAndSafety) {
  Surface src;
  EXPECT_TRUE(src.resize(6, 6, Surface::Format::RGBA8888_PREMUL));
  src.clear({0, 0, 0, 0});
  {
    Canvas sc(src);
    sc.fill_rect(Rect<float>{0.0f, 0.0f, 3.0f, 6.0f}, Color(255, 0, 0));
    sc.fill_rect(Rect<float>{3.0f, 0.0f, 3.0f, 6.0f}, Color(0, 255, 0));
  }

  const Rect<float> bounds{5.0f, 5.0f, 6.0f, 6.0f};
  const Vec2 pivot{3.0f, 3.0f};

  // 1. Identity + translation shifts cleanly without rotation/scaling.
  Surface dst_t;
  EXPECT_TRUE(dst_t.resize(16, 16, Surface::Format::RGB888));
  dst_t.clear({0, 0, 0, 255});
  Canvas ct(dst_t);
  ct.draw_surface_transformed(src, bounds, pivot, Vec2{2.0f, 0.0f}, 1.0f, 1.0f,
                              0.0f);
  EXPECT_EQ(read_surface_rgb(dst_t, 7, 7), Color(255, 0, 0));
  EXPECT_EQ(read_surface_rgb(dst_t, 11, 7), Color(0, 255, 0));

  // 2. 90 deg CW rotation moves left red half to top half (screen Y-down).
  Surface dst_r;
  EXPECT_TRUE(dst_r.resize(16, 16, Surface::Format::RGB888));
  dst_r.clear({0, 0, 0, 255});
  Canvas cr(dst_r);
  cr.draw_surface_transformed(src, bounds, pivot, Vec2{0.0f, 0.0f}, 1.0f, 1.0f,
                              std::numbers::pi_v<float> * 0.5f,
                              FilterMode::NEAREST);
  EXPECT_EQ(read_surface_rgb(dst_r, 8, 6), Color(255, 0, 0));
  EXPECT_EQ(read_surface_rgb(dst_r, 8, 9), Color(0, 255, 0));

  // 3. 2x scale around center expands outside 6x6 bounds.
  Surface dst_s;
  EXPECT_TRUE(dst_s.resize(16, 16, Surface::Format::RGB888));
  dst_s.clear({0, 0, 0, 255});
  Canvas cs(dst_s);
  cs.draw_surface_transformed(src, bounds, pivot, Vec2{0.0f, 0.0f}, 2.0f, 2.0f,
                              0.0f, FilterMode::BILINEAR);
  EXPECT_GT(read_surface_rgb(dst_s, 3, 7).r, 200);
  EXPECT_GT(read_surface_rgb(dst_s, 12, 7).g, 200);

  // 4. NaN / near-zero scale safely no-ops without crashing or poisoning.
  cs.draw_surface_transformed(src, bounds, pivot, Vec2{0.0f, 0.0f}, NAN, 1.0f,
                              0.0f);
  cs.draw_surface_transformed(src, bounds, pivot, Vec2{0.0f, 0.0f}, 0.0f, 1.0f,
                              0.0f);
  cs.draw_surface_transformed(src, bounds, pivot, Vec2{0.0f, 0.0f}, 1.0f, 1.0f,
                              INFINITY);
}

TEST(Canvas, RamBufferAndSurfaceRejectSizeOverflow) {
  RAMBuffer<uint32_t> buf;
  const size_t overflow_count =
      (std::numeric_limits<size_t>::max() / sizeof(uint32_t)) + 1u;
  EXPECT_FALSE(buf.resize(overflow_count));
  EXPECT_FALSE(buf.assign(overflow_count, 1u));

  Surface s;
  EXPECT_FALSE(s.resize(0x40000001, 4, Surface::Format::RGBA8888_PREMUL));
  EXPECT_FALSE(s.valid());
}

TEST(Canvas, ExtremeAndTinyFloatGeometryDoesNotOverflowOrReadOob) {
  Surface src;
  EXPECT_TRUE(src.resize(4, 4, Surface::Format::RGB888));
  src.clear({255, 0, 0, 255});

  Surface dst;
  EXPECT_TRUE(dst.resize(8, 8, Surface::Format::RGB888));
  dst.clear({0, 0, 0, 255});
  Canvas c(dst);

  // Tiny dst dims produce +Inf scale and 0.0f * +Inf = NaN u_src/v_src.
  for (FilterMode fm :
       {FilterMode::NEAREST, FilterMode::BILINEAR, FilterMode::BOX}) {
    c.draw_surface(src, Rect<float>{0.5f, 0.5f, 1e-38f, 1e-38f}, fm);
    c.draw_surface(src, Rect<float>{0.0f, 0.0f, 1e-38f, 1e-38f}, fm);
  }

  // Huge and non-finite bounds must not trigger float-to-int UB.
  EXPECT_TRUE(c.visible_rect(Rect<float>{1e20f, 0.0f, 10.0f, 10.0f}).empty());
  EXPECT_TRUE(c.visible_rect(Rect<float>{NAN, 0.0f, 10.0f, 10.0f}).empty());

  c.fill_rect(Rect<float>{-1e20f, 0.0f, 2e20f, 8.0f}, Color::WHITE);
  c.fill_rounded_rect(Rect<float>{-1e20f, 0.0f, 2e20f, 8.0f}, 2.0f,
                      Color::WHITE);
  c.fill_circle(Vec2{1e20f, 4.0f}, 1e20f, Color::WHITE);
  c.stroke_line(Vec2{-1e20f, 4.0f}, Vec2{1e20f, 4.0001f}, Stroke(2.0f),
                Color::WHITE);

  {
    auto tr = c.push_translate(1e20f, -1e20f);
    EXPECT_TRUE(c.visible_rect(Rect<float>{0.0f, 0.0f, 4.0f, 4.0f}).empty());
    c.set_pixel(0, 0, Color::WHITE);
    c.blend_pixel(0, 0, Color::WHITE, 0.5f);
    c.fill_span(0, 0, 4, Color::WHITE);
    c.blit(src, 0, 0);
  }
  {
    auto tr_nan = c.push_translate(NAN, INFINITY);
    EXPECT_TRUE(c.visible_rect(Rect<float>{0.0f, 0.0f, 4.0f, 4.0f}).empty());
    c.set_pixel(0, 0, Color::WHITE);
  }
}

TEST(Canvas, FillCapsuleHandlesEnclosingCirclesAndNegativeRadius) {
  Surface s;
  EXPECT_TRUE(s.resize(20, 16, Surface::Format::RGB888));
  Canvas c(s);

  // Enclosing capsule: circle (8, 8, r=6) encloses (10, 8, r=2).
  s.clear({0, 0, 0, 255});
  c.fill_capsule(Vec2{8.0f, 8.0f}, Vec2{10.0f, 8.0f}, 6.0f, 2.0f, Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 8, 8), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 10, 12), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 16, 8), Color::BLACK);

  // One negative radius clamps to 0 instead of producing NaN a2.
  s.clear({0, 0, 0, 255});
  c.fill_capsule(Vec2{6.0f, 8.0f}, Vec2{14.0f, 8.0f}, 8.0f, -5.0f,
                 Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 4, 8), Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s, 16, 8), Color::BLACK);

  // Non-finite layer alpha skips allocation and non-finite rounded radius draws
  // sharp rect.
  Surface s8;
  EXPECT_TRUE(s8.resize(8, 8, Surface::Format::RGB888));
  s8.clear({0, 0, 0, 255});
  SurfacePool pool;
  Canvas c8(s8, &pool);
  {
    auto nan_layer = c8.push_layer(Rect<float>{0.0f, 0.0f, 8.0f, 8.0f}, NAN,
                                   BlendMode::NORMAL);
    EXPECT_TRUE(nan_layer.is_empty());
    c8.fill_rect(Rect<float>{0.0f, 0.0f, 8.0f, 8.0f}, Color::WHITE);
  }
  EXPECT_EQ(read_surface_rgb(s8, 4, 4), Color::BLACK);

  c8.fill_rounded_rect(Rect<float>{1.0f, 1.0f, 4.0f, 4.0f}, NAN, Color::WHITE);
  EXPECT_EQ(read_surface_rgb(s8, 1, 1), Color::WHITE);
  s8.clear({0, 0, 0, 255});
  c8.stroke_rounded_rect(Rect<float>{1.0f, 1.0f, 5.0f, 5.0f}, NAN, 1.0f,
                         Color::WHITE);
  EXPECT_GT(read_surface_rgb(s8, 1, 1).r, 100u);
  c8.stroke_rounded_rect(Rect<float>{1.0f, 1.0f, 5.0f, 5.0f}, 1.0f, INFINITY,
                         Color(255, 0, 0));
}

TEST(Canvas, ZeroLengthButtArcDrawsNothingAndSelfBlitPreservesPixels) {
  Surface s;
  EXPECT_TRUE(s.resize(12, 12, Surface::Format::RGB888));
  s.clear({0, 0, 0, 255});
  Canvas c(s);

  // Zero-length BUTT arc must draw 0 pixels rather than a 50% radial cap line.
  Stroke st(2.0f, LineCap::BUTT);
  c.stroke_arc({6.0f, 6.0f}, 4.0f, 0.0f, 0.0f, st, Color::WHITE);
  for (int y = 0; y < 12; ++y) {
    for (int x = 0; x < 12; ++x) {
      EXPECT_EQ(read_surface_rgb(s, x, y), Color::BLACK);
    }
  }

  // Self-blit shifted down/right (+1, +1) must preserve pattern without memcpy
  // UB or clobbering source rows before reading them.
  Surface self;
  EXPECT_TRUE(self.resize(4, 4, Surface::Format::RGB888));
  self.clear({0, 0, 0, 255});
  Canvas sc(self);
  sc.set_pixel(0, 0, Color(255, 0, 0));
  sc.set_pixel(1, 0, Color(0, 255, 0));
  sc.set_pixel(0, 1, Color(0, 0, 255));
  sc.blit(self, 1, 1);
  EXPECT_EQ(read_surface_rgb(self, 1, 1), Color(255, 0, 0));
  EXPECT_EQ(read_surface_rgb(self, 2, 1), Color(0, 255, 0));
  EXPECT_EQ(read_surface_rgb(self, 1, 2), Color(0, 0, 255));
}

TEST(Canvas, SurfacePoolExhaustionShrinkAndOpaqueImageAlphaZero) {
  SurfacePool pool;
  Surface* acquired[SurfacePool::kMaxSlots] = {};
  for (size_t i = 0; i < SurfacePool::kMaxSlots; ++i) {
    acquired[i] = pool.acquire(8, 8);
    ASSERT_TRUE(acquired[i] != nullptr);
  }
  EXPECT_EQ(pool.acquire(8, 8), nullptr);

  // ScopedLayer still succeeds via owned fallback surface when pool is full.
  {
    Surface dst;
    ASSERT_TRUE(dst.resize(8, 8, Surface::Format::RGB888));
    dst.clear({0, 0, 0, 255});
    Canvas c(dst, &pool);
    {
      auto layer =
          c.push_layer(Rect<float>{0, 0, 8, 8}, 0.5f, BlendMode::NORMAL);
      EXPECT_FALSE(layer.is_empty());
      c.fill_rect(Rect<float>{0, 0, 8, 8}, Color::WHITE);
    }
    EXPECT_GT(read_surface_rgb(dst, 4, 4).r, 100u);
  }

  pool.release(acquired[0]);
  Surface* reacquired = pool.acquire(8, 8);
  EXPECT_EQ(reacquired, acquired[0]);
  pool.release(reacquired);
  for (size_t i = 1; i < SurfacePool::kMaxSlots; ++i) {
    pool.release(acquired[i]);
  }
  pool.shrink();

  // Opaque ESPHome images must ignore alpha=0 even for non-black pixels.
  image::Image opaque(2, 1);
  opaque.set_has_transparency(false);
  opaque.set_pixel_raw(0, 0, Color(200, 100, 50, 0));
  opaque.set_pixel_raw(1, 0, Color(10, 20, 30, 0));
  TestCanvas tc(4, 2);
  tc.fill(Color(255, 255, 255));
  tc->draw_image(opaque, Rect<float>{1, 0, 2, 1});
  EXPECT_EQ(tc.get_pixel(1, 0), Color(200, 100, 50));
  EXPECT_EQ(tc.get_pixel(2, 0), Color(10, 20, 30));
}

}  // namespace esphome::elements::test
