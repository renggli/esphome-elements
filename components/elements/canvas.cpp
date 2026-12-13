#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

#include "esphome/components/display/display.h"
#include "esphome/components/image/image.h"
#include "esphome/core/log.h"

namespace esphome::elements {

namespace {

static const char* const CANVAS_TAG = "elements.canvas";

inline uint8_t mul_u8(uint8_t a, uint8_t b) {
  return static_cast<uint8_t>(
      (static_cast<uint16_t>(a) * static_cast<uint16_t>(b) + 127u) / 255u);
}

inline uint8_t unpremul_channel(uint8_t premul, uint8_t a) {
  if (a == 255) return premul;
  if (a == 0) return 0;
  const uint16_t val =
      (static_cast<uint16_t>(premul) * 255u + static_cast<uint16_t>(a / 2)) / a;
  return static_cast<uint8_t>(std::min<uint16_t>(255u, val));
}

inline Color read_pixel_rgb(const uint8_t* row, Surface::Format fmt, int x) {
  switch (fmt) {
    case Surface::Format::RGB888: {
      const uint8_t* p = row + static_cast<size_t>(x) * 3u;
      return Color(p[0], p[1], p[2], 0);
    }
    case Surface::Format::RGBA8888_PREMUL: {
      const uint8_t* p = row + static_cast<size_t>(x) * 4u;
      return Color(p[0], p[1], p[2], 0);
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

inline Rgba8 read_pixel_rgba_premul(const uint8_t* row, Surface::Format fmt,
                                    int x) {
  switch (fmt) {
    case Surface::Format::RGB888: {
      const uint8_t* p = row + static_cast<size_t>(x) * 3u;
      return {p[0], p[1], p[2], 255};
    }
    case Surface::Format::RGBA8888_PREMUL: {
      const uint8_t* p = row + static_cast<size_t>(x) * 4u;
      return {p[0], p[1], p[2], p[3]};
    }
    case Surface::Format::RGB565: {
      const uint8_t* p = row + static_cast<size_t>(x) * 2u;
      const Color c = rgb565_to_color(static_cast<uint16_t>(p[0]) |
                                      (static_cast<uint16_t>(p[1]) << 8));
      return {c.r, c.g, c.b, 255};
    }
  }
  return {0, 0, 0, 0};
}

inline void write_pixel_opaque(uint8_t* row, Surface::Format fmt, int x,
                               Color c) {
  switch (fmt) {
    case Surface::Format::RGB888: {
      uint8_t* p = row + static_cast<size_t>(x) * 3u;
      p[0] = c.r;
      p[1] = c.g;
      p[2] = c.b;
      return;
    }
    case Surface::Format::RGBA8888_PREMUL: {
      uint8_t* p = row + static_cast<size_t>(x) * 4u;
      p[0] = c.r;
      p[1] = c.g;
      p[2] = c.b;
      p[3] = 255;
      return;
    }
    case Surface::Format::RGB565: {
      uint8_t* p = row + static_cast<size_t>(x) * 2u;
      const uint16_t v = color_to_rgb565(c);
      p[0] = static_cast<uint8_t>(v & 0xFFu);
      p[1] = static_cast<uint8_t>(v >> 8);
      return;
    }
  }
}

inline void blend_pixel_ptr(uint8_t* row, Surface::Format fmt, int x, Color c,
                            uint8_t cov, BlendMode mode, const LinearLut& lut) {
  if (cov == 0) return;
  if (cov == 255 && mode == BlendMode::NORMAL) {
    write_pixel_opaque(row, fmt, x, c);
    return;
  }

  switch (fmt) {
    case Surface::Format::RGB888: {
      uint8_t* p = row + static_cast<size_t>(x) * 3u;
      if (mode == BlendMode::NORMAL) {
        p[0] = lut.blend_u8(p[0], c.r, cov);
        p[1] = lut.blend_u8(p[1], c.g, cov);
        p[2] = lut.blend_u8(p[2], c.b, cov);
      } else {
        p[0] = blend_channel(p[0], c.r, mode, cov);
        p[1] = blend_channel(p[1], c.g, mode, cov);
        p[2] = blend_channel(p[2], c.b, mode, cov);
      }
      return;
    }
    case Surface::Format::RGBA8888_PREMUL: {
      // RGBA8888_PREMUL layers store premultiplied sRGB (whereas opaque
      // RGB888/RGB565 targets composite in linear light via LinearLut).
      uint8_t* p = row + static_cast<size_t>(x) * 4u;
      const uint8_t da = p[3];
      if (da == 0) {
        p[0] = mul_u8(c.r, cov);
        p[1] = mul_u8(c.g, cov);
        p[2] = mul_u8(c.b, cov);
        p[3] = cov;
        return;
      }
      const uint8_t inv_cov = static_cast<uint8_t>(255u - cov);
      if (mode == BlendMode::NORMAL) {
        p[0] = static_cast<uint8_t>(
            std::min<uint16_t>(255u, mul_u8(c.r, cov) + mul_u8(p[0], inv_cov)));
        p[1] = static_cast<uint8_t>(
            std::min<uint16_t>(255u, mul_u8(c.g, cov) + mul_u8(p[1], inv_cov)));
        p[2] = static_cast<uint8_t>(
            std::min<uint16_t>(255u, mul_u8(c.b, cov) + mul_u8(p[2], inv_cov)));
      } else {
        // Exact Porter-Duff + separable blend over premultiplied destination:
        // out = alpha_s * (1 - alpha_d) * Cs
        //     + alpha_s * alpha_d * B(Cd, Cs)
        //     + (1 - alpha_s) * D_premul
        const uint8_t bl_r =
            blend_channel(unpremul_channel(p[0], da), c.r, mode, 255);
        const uint8_t bl_g =
            blend_channel(unpremul_channel(p[1], da), c.g, mode, 255);
        const uint8_t bl_b =
            blend_channel(unpremul_channel(p[2], da), c.b, mode, 255);
        const uint8_t w_sc = mul_u8(cov, static_cast<uint8_t>(255u - da));
        const uint8_t w_bl = mul_u8(cov, da);
        p[0] = static_cast<uint8_t>(std::min<uint16_t>(
            255u,
            mul_u8(c.r, w_sc) + mul_u8(bl_r, w_bl) + mul_u8(p[0], inv_cov)));
        p[1] = static_cast<uint8_t>(std::min<uint16_t>(
            255u,
            mul_u8(c.g, w_sc) + mul_u8(bl_g, w_bl) + mul_u8(p[1], inv_cov)));
        p[2] = static_cast<uint8_t>(std::min<uint16_t>(
            255u,
            mul_u8(c.b, w_sc) + mul_u8(bl_b, w_bl) + mul_u8(p[2], inv_cov)));
      }
      p[3] = static_cast<uint8_t>(std::min<uint16_t>(
          255u, static_cast<uint16_t>(cov) + mul_u8(da, inv_cov)));
      return;
    }
    case Surface::Format::RGB565: {
      uint8_t* p = row + static_cast<size_t>(x) * 2u;
      const Color dst = rgb565_to_color(static_cast<uint16_t>(p[0]) |
                                        (static_cast<uint16_t>(p[1]) << 8));
      Color out{};
      if (mode == BlendMode::NORMAL) {
        out =
            Color(lut.blend_u8(dst.r, c.r, cov), lut.blend_u8(dst.g, c.g, cov),
                  lut.blend_u8(dst.b, c.b, cov), 0);
      } else {
        out = blend_color(dst, c, mode, cov);
      }
      const uint16_t v = color_to_rgb565(out);
      p[0] = static_cast<uint8_t>(v & 0xFFu);
      p[1] = static_cast<uint8_t>(v >> 8);
      return;
    }
  }
}

void fill_span_raw(uint8_t* dst, Surface::Format fmt, size_t count, Rgba8 c) {
  if (dst == nullptr || count == 0) return;
  switch (fmt) {
    case Surface::Format::RGB888: {
      if (c.r == c.g && c.g == c.b) {
        std::memset(dst, c.r, count * 3u);
      } else {
        for (size_t i = 0; i < count; ++i, dst += 3) {
          dst[0] = c.r;
          dst[1] = c.g;
          dst[2] = c.b;
        }
      }
      return;
    }
    case Surface::Format::RGBA8888_PREMUL: {
      if (c.r == c.g && c.g == c.b && c.b == c.a) {
        std::memset(dst, c.r, count * 4u);
      } else {
        for (size_t i = 0; i < count; ++i, dst += 4) {
          dst[0] = c.r;
          dst[1] = c.g;
          dst[2] = c.b;
          dst[3] = c.a;
        }
      }
      return;
    }
    case Surface::Format::RGB565: {
      const uint16_t v = color_to_rgb565(Color(c.r, c.g, c.b, 0));
      const uint8_t lo = static_cast<uint8_t>(v & 0xFFu);
      const uint8_t hi = static_cast<uint8_t>(v >> 8);
      if (lo == hi) {
        std::memset(dst, lo, count * 2u);
      } else {
        for (size_t i = 0; i < count; ++i, dst += 2) {
          dst[0] = lo;
          dst[1] = hi;
        }
      }
      return;
    }
  }
}

template <typename RasterAaFn>
void rasterize_span_with_solid_interior(uint8_t* row, Surface::Format fmt,
                                        size_t bpp, int vis_x0, int vis_x1,
                                        int in_x0, int in_x1,
                                        const PreparedPaint& pp,
                                        RasterAaFn&& raster_aa) {
  if (in_x1 > in_x0) {
    raster_aa(vis_x0, in_x0);
    fill_span_raw(
        row + static_cast<size_t>(in_x0) * bpp, fmt,
        static_cast<size_t>(in_x1 - in_x0),
        Rgba8{pp.solid_color.r, pp.solid_color.g, pp.solid_color.b, 255});
    raster_aa(in_x1, vis_x1);
  } else {
    raster_aa(vis_x0, vis_x1);
  }
}

inline bool is_near_int(float v, int& out) {
  if (!std::isfinite(v) || std::abs(v) > 8388608.0f) return false;
  const float r = std::round(v);
  if (std::abs(v - r) <= 1e-4f) {
    out = static_cast<int>(r);
    return true;
  }
  return false;
}

inline bool origin_in_range(Vec2 origin) {
  return std::isfinite(origin.x) && std::isfinite(origin.y) &&
         std::abs(origin.x) <= 8388608.0f && std::abs(origin.y) <= 8388608.0f;
}

inline void composite_sampled_premul(uint8_t* dst_row, Surface::Format dfmt,
                                     int px_i, uint32_t acc_r, uint32_t acc_g,
                                     uint32_t acc_b, uint32_t acc_a,
                                     uint8_t alpha_u8, uint8_t mask_u8,
                                     BlendMode mode, const LinearLut& lut) {
  if (acc_a == 0) return;
  const uint8_t sa = static_cast<uint8_t>(std::min<uint32_t>(255u, acc_a));
  const uint8_t eff_a = mul_u8(mul_u8(sa, alpha_u8), mask_u8);
  if (eff_a == 0) return;
  const Color sc(unpremul_channel(
                     static_cast<uint8_t>(std::min<uint32_t>(255u, acc_r)), sa),
                 unpremul_channel(
                     static_cast<uint8_t>(std::min<uint32_t>(255u, acc_g)), sa),
                 unpremul_channel(
                     static_cast<uint8_t>(std::min<uint32_t>(255u, acc_b)), sa),
                 0);
  blend_pixel_ptr(dst_row, dfmt, px_i, sc, eff_a, mode, lut);
}

template <typename ReadPremulFn>
void draw_sampled_rgba(Surface& target, const Rect<int>& vis,
                       const Rect<float>& dst, Vec2 origin, int sw, int sh,
                       ReadPremulFn&& read_premul, FilterMode filter,
                       uint8_t alpha_u8, BlendMode mode, float corner_radius,
                       const LinearLut& lut) {
  const float sx0 = dst.x + origin.x;
  const float sy0 = dst.y + origin.y;
  const float r =
      corner_radius > 0.0f
          ? std::clamp(corner_radius, 0.0f, 0.5f * std::min(dst.w, dst.h))
          : 0.0f;
  const float cx = sx0 + 0.5f * dst.w;
  const float cy = sy0 + 0.5f * dst.h;
  const float hx = 0.5f * dst.w;
  const float hy = 0.5f * dst.h;

  const Surface::Format dfmt = target.format();
  const float scale_x = static_cast<float>(sw) / dst.w;
  const float scale_y = static_cast<float>(sh) / dst.h;
  if (!std::isfinite(scale_x) || !std::isfinite(scale_y) || !(scale_x > 0.0f) ||
      !(scale_y > 0.0f)) {
    return;
  }

  for (int py_i = vis.y; py_i < vis.y2(); ++py_i) {
    const float py = static_cast<float>(py_i) + 0.5f;
    const float local_y = py - sy0;
    const float v_src = local_y * scale_y;
    const float dy_edge = std::abs(py - cy) - hy;
    const float dy_out = std::max(dy_edge, 0.0f);
    const float dy_out_sq = dy_out * dy_out;
    uint8_t* dst_row = target.row_ptr(py_i);

    for (int px_i = vis.x; px_i < vis.x2(); ++px_i) {
      const float px = static_cast<float>(px_i) + 0.5f;
      const float local_x = px - sx0;

      float mask_cov = 1.0f;
      if (r > 0.0f) {
        mask_cov =
            sdf_aa_coverage(sd_rounded_box(px, py, cx, cy, hx, hy, r), 1.0f);
      } else {
        const float dx_edge = std::abs(px - cx) - hx;
        const float dx_out = std::max(dx_edge, 0.0f);
        const float sd = std::min(std::max(dx_edge, dy_edge), 0.0f) +
                         std::sqrt(dx_out * dx_out + dy_out_sq);
        mask_cov = sdf_aa_coverage(sd, 1.0f);
      }
      if (mask_cov <= 0.0f) continue;

      const float u_src = local_x * scale_x;
      if (!std::isfinite(u_src) || !std::isfinite(v_src)) continue;
      uint32_t acc_r = 0, acc_g = 0, acc_b = 0, acc_a = 0;

      if (filter == FilterMode::NEAREST) {
        const int sx = clamp_floor_int(u_src, 0, sw - 1);
        const int sy = clamp_floor_int(v_src, 0, sh - 1);
        const Rgba8 p = read_premul(sx, sy);
        acc_r = p.r;
        acc_g = p.g;
        acc_b = p.b;
        acc_a = p.a;
      } else if (filter == FilterMode::BILINEAR) {
        const float fu =
            clamp_finite(u_src - 0.5f, 0.0f, static_cast<float>(sw - 1), 0.0f);
        const float fv =
            clamp_finite(v_src - 0.5f, 0.0f, static_cast<float>(sh - 1), 0.0f);
        const int x0 = clamp_floor_int(fu, 0, sw - 1);
        const int y0 = clamp_floor_int(fv, 0, sh - 1);
        const int x1 = std::min(x0 + 1, sw - 1);
        const int y1 = std::min(y0 + 1, sh - 1);
        const float tx = fu - static_cast<float>(x0);
        const float ty = fv - static_cast<float>(y0);
        const float w00 = (1.0f - tx) * (1.0f - ty);
        const float w10 = tx * (1.0f - ty);
        const float w01 = (1.0f - tx) * ty;
        const float w11 = tx * ty;
        const Rgba8 p00 = read_premul(x0, y0);
        const Rgba8 p10 = read_premul(x1, y0);
        const Rgba8 p01 = read_premul(x0, y1);
        const Rgba8 p11 = read_premul(x1, y1);
        acc_r = static_cast<uint32_t>(
            std::lround(p00.r * w00 + p10.r * w10 + p01.r * w01 + p11.r * w11));
        acc_g = static_cast<uint32_t>(
            std::lround(p00.g * w00 + p10.g * w10 + p01.g * w01 + p11.g * w11));
        acc_b = static_cast<uint32_t>(
            std::lround(p00.b * w00 + p10.b * w10 + p01.b * w01 + p11.b * w11));
        acc_a = static_cast<uint32_t>(
            std::lround(p00.a * w00 + p10.a * w10 + p01.a * w01 + p11.a * w11));
      } else {
        // Exact 2D fractional area-weighted BOX filter over [u0, u1) x [v0,
        // v1).
        const float u0 = clamp_finite((local_x - 0.5f) * scale_x, 0.0f,
                                      static_cast<float>(sw), 0.0f);
        const float u1 = clamp_finite((local_x + 0.5f) * scale_x, 0.0f,
                                      static_cast<float>(sw), 0.0f);
        const float v0 = clamp_finite((local_y - 0.5f) * scale_y, 0.0f,
                                      static_cast<float>(sh), 0.0f);
        const float v1 = clamp_finite((local_y + 0.5f) * scale_y, 0.0f,
                                      static_cast<float>(sh), 0.0f);
        if (u1 <= u0 || v1 <= v0) continue;
        const int x0 = clamp_floor_int(u0, 0, sw - 1);
        const int x1 = clamp_ceil_int(u1, x0 + 1, sw);
        const int y0 = clamp_floor_int(v0, 0, sh - 1);
        const int y1 = clamp_ceil_int(v1, y0 + 1, sh);
        float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;
        float sum_w = 0.0f;
        for (int sy = y0; sy < y1; ++sy) {
          const float wy = std::min(v1, static_cast<float>(sy + 1)) -
                           std::max(v0, static_cast<float>(sy));
          for (int sx = x0; sx < x1; ++sx) {
            const float wx = std::min(u1, static_cast<float>(sx + 1)) -
                             std::max(u0, static_cast<float>(sx));
            const float w = wx * wy;
            const Rgba8 p = read_premul(sx, sy);
            sum_r += w * static_cast<float>(p.r);
            sum_g += w * static_cast<float>(p.g);
            sum_b += w * static_cast<float>(p.b);
            sum_a += w * static_cast<float>(p.a);
            sum_w += w;
          }
        }
        if (sum_w > 0.0f) {
          const float inv_w = 1.0f / sum_w;
          acc_r = static_cast<uint32_t>(std::lround(sum_r * inv_w));
          acc_g = static_cast<uint32_t>(std::lround(sum_g * inv_w));
          acc_b = static_cast<uint32_t>(std::lround(sum_b * inv_w));
          acc_a = static_cast<uint32_t>(std::lround(sum_a * inv_w));
        }
      }

      const uint8_t mask_u8 = float_to_u8(mask_cov);
      composite_sampled_premul(dst_row, dfmt, px_i, acc_r, acc_g, acc_b, acc_a,
                               alpha_u8, mask_u8, mode, lut);
    }
  }
}

template <typename DrawFn>
void format_text(const char* fmt, va_list args, DrawFn&& fn) {
  char stack_buf[128];
  va_list args_copy;
  va_copy(args_copy, args);
  const int n = std::vsnprintf(stack_buf, sizeof(stack_buf), fmt, args);
  if (n <= 0) {
    va_end(args_copy);
    return;
  }
  if (static_cast<size_t>(n) < sizeof(stack_buf)) {
    va_end(args_copy);
    fn(std::string_view(stack_buf, static_cast<size_t>(n)));
    return;
  }
  std::string heap_buf(static_cast<size_t>(n) + 1u, '\0');
  std::vsnprintf(heap_buf.data(), heap_buf.size(), fmt, args_copy);
  va_end(args_copy);
  fn(std::string_view(heap_buf.data(), static_cast<size_t>(n)));
}

}  // namespace

// ---------------------------------------------------------------------------
// Surface
// ---------------------------------------------------------------------------

bool Surface::resize(int width, int height, Format format) {
  if (width <= 0 || height <= 0 || width > 32768 || height > 32768) {
    reset();
    return false;
  }
  const size_t sw = static_cast<size_t>(width);
  const size_t sh = static_cast<size_t>(height);
  const size_t bpp = bytes_per_pixel(format);
  if (sw > std::numeric_limits<size_t>::max() / bpp ||
      sh > std::numeric_limits<size_t>::max() / (sw * bpp)) {
    reset();
    return false;
  }
  const size_t bytes = sw * sh * bpp;
  if (!buffer_.resize(bytes)) {
    ESP_LOGE(CANVAS_TAG, "Failed to allocate %zu-byte Surface (%dx%d)", bytes,
             width, height);
    width_ = 0;
    height_ = 0;
    return false;
  }
  width_ = width;
  height_ = height;
  format_ = format;
  return true;
}

void Surface::reset() {
  buffer_.reset();
  width_ = 0;
  height_ = 0;
}

void Surface::clear(Rgba8 color) {
  if (!valid()) return;
  const size_t count =
      static_cast<size_t>(width_) * static_cast<size_t>(height_);
  fill_span_raw(buffer_.data(), format_, count, color);
}

Color Surface::get_pixel(int x, int y) const {
  if (!valid() || x < 0 || x >= width_ || y < 0 || y >= height_) {
    return Color::BLACK;
  }
  return read_pixel_rgb(row_ptr(y), format_, x);
}

void Surface::flush_to(display::Display& display) const {
  if (!valid()) return;
  const int w = std::min(width_, display.get_width());
  const int h = std::min(height_, display.get_height());
  switch (format_) {
    case Format::RGB888:
      for (int y = 0; y < h; ++y) {
        const uint8_t* p = row_ptr(y);
        for (int x = 0; x < w; ++x, p += 3) {
          display.draw_pixel_at(x, y, Color(p[0], p[1], p[2], 0));
        }
      }
      return;
    case Format::RGBA8888_PREMUL:
      for (int y = 0; y < h; ++y) {
        const uint8_t* p = row_ptr(y);
        for (int x = 0; x < w; ++x, p += 4) {
          display.draw_pixel_at(x, y, Color(p[0], p[1], p[2], 0));
        }
      }
      return;
    case Format::RGB565:
      for (int y = 0; y < h; ++y) {
        const uint8_t* p = row_ptr(y);
        for (int x = 0; x < w; ++x, p += 2) {
          const uint16_t v =
              static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
          display.draw_pixel_at(x, y, rgb565_to_color(v));
        }
      }
      return;
  }
}

void Surface::copy_rgb565_to(uint16_t* dst) const {
  if (dst == nullptr || !valid()) return;
  const size_t pixels =
      static_cast<size_t>(width_) * static_cast<size_t>(height_);
  switch (format_) {
    case Format::RGB565:
      std::memcpy(dst, buffer_.data(), pixels * sizeof(uint16_t));
      return;
    case Format::RGB888: {
      const uint8_t* p = buffer_.data();
      for (size_t i = 0; i < pixels; ++i, p += 3) {
        dst[i] = color_to_rgb565(Color(p[0], p[1], p[2], 0));
      }
      return;
    }
    case Format::RGBA8888_PREMUL: {
      const uint8_t* p = buffer_.data();
      for (size_t i = 0; i < pixels; ++i, p += 4) {
        dst[i] = color_to_rgb565(Color(p[0], p[1], p[2], 0));
      }
      return;
    }
  }
}

// ---------------------------------------------------------------------------
// SurfacePool
// ---------------------------------------------------------------------------

Surface* SurfacePool::acquire(int width, int height) {
  if (width <= 0 || height <= 0) return nullptr;
  for (Slot& slot : slots_) {
    if (!slot.in_use) {
      if (!slot.surface.resize(width, height,
                               Surface::Format::RGBA8888_PREMUL)) {
        return nullptr;
      }
      slot.in_use = true;
      return &slot.surface;
    }
  }
  return nullptr;
}

void SurfacePool::release(Surface* surface) {
  if (surface == nullptr) return;
  for (Slot& slot : slots_) {
    if (&slot.surface == surface) {
      slot.in_use = false;
      return;
    }
  }
}

void SurfacePool::shrink() {
  for (Slot& slot : slots_) {
    if (!slot.in_use) {
      slot.surface.reset();
    }
  }
}

// ---------------------------------------------------------------------------
// RowView
// ---------------------------------------------------------------------------

void RowView::set(int x, Color color) {
  write_pixel_opaque(row_, format_, x, color);
}

void RowView::blend(int x, Color color, float alpha) {
  blend_u8(x, color, float_to_u8(alpha));
}

void RowView::blend(int x, ColorF color) {
  blend_u8(x, color.to_color(), float_to_u8(color.a));
}

void RowView::blend_u8(int x, Color color, uint8_t alpha) {
  blend_pixel_ptr(row_, format_, x, color, alpha, BlendMode::NORMAL, *lut_);
}

// ---------------------------------------------------------------------------
// Canvas Scoped Guards
// ---------------------------------------------------------------------------

Canvas::ScopedClip::ScopedClip(ScopedClip&& other) noexcept
    : canvas_(other.canvas_),
      prev_clip_(other.prev_clip_),
      empty_(other.empty_) {
  other.canvas_ = nullptr;
}

Canvas::ScopedClip::~ScopedClip() {
  if (canvas_ != nullptr) {
    canvas_->clip_ = prev_clip_;
  }
}

Canvas::ScopedTransform::ScopedTransform(ScopedTransform&& other) noexcept
    : canvas_(other.canvas_), prev_origin_(other.prev_origin_) {
  other.canvas_ = nullptr;
}

Canvas::ScopedTransform::~ScopedTransform() {
  if (canvas_ != nullptr) {
    canvas_->origin_ = prev_origin_;
  }
}

Canvas::ScopedLayer::ScopedLayer(ScopedLayer&& other) noexcept
    : canvas_(other.canvas_),
      prev_target_(other.prev_target_),
      prev_clip_(other.prev_clip_),
      prev_origin_(other.prev_origin_),
      layer_surface_(other.layer_surface_),
      owned_surface_(std::move(other.owned_surface_)),
      dst_rect_(other.dst_rect_),
      alpha_(other.alpha_),
      mode_(other.mode_),
      active_(other.active_),
      empty_(other.empty_) {
  other.canvas_ = nullptr;
  other.layer_surface_ = nullptr;
  other.active_ = false;
}

Canvas::ScopedLayer::~ScopedLayer() {
  if (canvas_ == nullptr || !active_) return;
  if (layer_surface_ != nullptr) {
    canvas_->target_ = prev_target_;
    canvas_->clip_ = prev_clip_;
    canvas_->origin_ = {0.0f, 0.0f};
    canvas_->blit(*layer_surface_, dst_rect_.x, dst_rect_.y, alpha_, mode_);
    canvas_->origin_ = prev_origin_;
    if (!owned_surface_ && canvas_->pool_ != nullptr) {
      canvas_->pool_->release(layer_surface_);
    }
  } else {
    canvas_->clip_ = prev_clip_;
  }
}

// ---------------------------------------------------------------------------
// Canvas Core & Culling
// ---------------------------------------------------------------------------

Canvas::Canvas(Surface& target, SurfacePool* pool, const LinearLut* lut)
    : target_(&target),
      pool_(pool),
      lut_(lut != nullptr ? lut : &LinearLut::srgb_2_2()) {
  if (target_->valid()) {
    clip_ = {0, 0, target_->width(), target_->height()};
  }
}

bool Canvas::is_visible(const Rect<float>& local_bounds) const {
  return !visible_rect(local_bounds).empty();
}

bool Canvas::is_visible(const Rect<int>& local_bounds) const {
  if (clip_.empty() || local_bounds.empty()) return false;
  const Rect<float> f{
      static_cast<float>(local_bounds.x),
      static_cast<float>(local_bounds.y),
      static_cast<float>(local_bounds.w),
      static_cast<float>(local_bounds.h),
  };
  return !visible_rect(f).empty();
}

Rect<int> Canvas::visible_rect(const Rect<float>& local_bounds) const {
  if (clip_.empty() || local_bounds.empty() || !std::isfinite(origin_.x) ||
      !std::isfinite(origin_.y)) {
    return {};
  }
  const float wx0 =
      std::max(local_bounds.x + origin_.x, static_cast<float>(clip_.x));
  const float wy0 =
      std::max(local_bounds.y + origin_.y, static_cast<float>(clip_.y));
  const float wx1 = std::min(local_bounds.x + local_bounds.w + origin_.x,
                             static_cast<float>(clip_.x2()));
  const float wy1 = std::min(local_bounds.y + local_bounds.h + origin_.y,
                             static_cast<float>(clip_.y2()));
  if (!std::isfinite(wx0) || !std::isfinite(wy0) || !std::isfinite(wx1) ||
      !std::isfinite(wy1) || wx1 <= wx0 || wy1 <= wy0) {
    return {};
  }
  const int ix0 = clamp_floor_int(wx0, clip_.x, clip_.x2());
  const int iy0 = clamp_floor_int(wy0, clip_.y, clip_.y2());
  const int ix1 = clamp_ceil_int(wx1, clip_.x, clip_.x2());
  const int iy1 = clamp_ceil_int(wy1, clip_.y, clip_.y2());
  if (ix1 <= ix0 || iy1 <= iy0) return {};
  return {.x = ix0, .y = iy0, .w = ix1 - ix0, .h = iy1 - iy0};
}

Canvas::ScopedClip Canvas::push_clip(const Rect<int>& local_rect) {
  return push_clip(Rect<float>{
      static_cast<float>(local_rect.x),
      static_cast<float>(local_rect.y),
      static_cast<float>(local_rect.w),
      static_cast<float>(local_rect.h),
  });
}

Canvas::ScopedClip Canvas::push_clip(const Rect<float>& local_rect) {
  const Rect<int> prev = clip_;
  clip_ = visible_rect(local_rect);
  return ScopedClip(this, prev, clip_.empty());
}

Canvas::ScopedTransform Canvas::push_translate(Vec2 delta) {
  const Vec2 prev = origin_;
  origin_.x += delta.x;
  origin_.y += delta.y;
  return ScopedTransform(this, prev);
}

Canvas::ScopedTransform Canvas::push_translate(float dx, float dy) {
  return push_translate(Vec2{dx, dy});
}

Canvas::ScopedLayer Canvas::push_layer(const Rect<float>& local_bounds,
                                       float alpha, BlendMode mode,
                                       bool force_isolate) {
  const Rect<int> prev_clip = clip_;
  const Rect<int> vis = visible_rect(local_bounds);

  // Invisible or completely culled -> push empty clip, zero allocation.
  if (!(alpha > 0.0f) || vis.empty()) {
    clip_ = {};
    return ScopedLayer(this, target_, prev_clip, origin_, nullptr, nullptr, {},
                       alpha, mode, true, true);
  }

  // Opaque NORMAL layer -> no isolation needed unless forced, clip in place
  // (zero alloc).
  if (!force_isolate && alpha >= 1.0f && mode == BlendMode::NORMAL) {
    clip_ = vis;
    return ScopedLayer(this, target_, prev_clip, origin_, nullptr, nullptr, vis,
                       alpha, mode, true, false);
  }

  Surface* layer = pool_ != nullptr ? pool_->acquire(vis.w, vis.h) : nullptr;
  std::unique_ptr<Surface> owned;
  if (layer == nullptr) {
    owned = std::unique_ptr<Surface>(new (std::nothrow) Surface());
    if (owned &&
        owned->resize(vis.w, vis.h, Surface::Format::RGBA8888_PREMUL)) {
      layer = owned.get();
    } else {
      owned.reset();
    }
  }

  // OOM fallback: clip in place rather than dropping content.
  if (layer == nullptr) {
    clip_ = vis;
    return ScopedLayer(this, target_, prev_clip, origin_, nullptr, nullptr, vis,
                       alpha, mode, true, false);
  }

  layer->clear({0, 0, 0, 0});
  const Vec2 prev_origin = origin_;
  Surface* prev_target = target_;
  target_ = layer;
  clip_ = {0, 0, vis.w, vis.h};
  origin_ = {prev_origin.x - static_cast<float>(vis.x),
             prev_origin.y - static_cast<float>(vis.y)};
  return ScopedLayer(this, prev_target, prev_clip, prev_origin, layer,
                     std::move(owned), vis, std::clamp(alpha, 0.0f, 1.0f), mode,
                     true, false);
}

// ---------------------------------------------------------------------------
// Pixel-Grid Operations
// ---------------------------------------------------------------------------

void Canvas::blend_surface_pixel_(int sx, int sy, Color c, uint8_t cov,
                                  BlendMode mode) {
  blend_pixel_ptr(target_->row_ptr(sy), target_->format(), sx, c, cov, mode,
                  *lut_);
}

void Canvas::fill_span_surface_(int sy, int sx0, int sx1, Color c) {
  if (sx1 <= sx0) return;
  const Surface::Format fmt = target_->format();
  uint8_t* dst = target_->row_ptr(sy) +
                 static_cast<size_t>(sx0) * Surface::bytes_per_pixel(fmt);
  fill_span_raw(dst, fmt, static_cast<size_t>(sx1 - sx0),
                Rgba8{c.r, c.g, c.b, 255});
}

void Canvas::rasterize_prepared_row_(uint8_t* row, Surface::Format fmt, int sy,
                                     int sx, const PreparedPaint& pp,
                                     float cov) {
  const uint8_t a = float_to_u8(cov * pp.alpha);
  if (a == 0) return;
  const Color c = pp.is_solid
                      ? pp.solid_color
                      : pp.sample_surface(static_cast<float>(sx) + 0.5f,
                                          static_cast<float>(sy) + 0.5f);
  blend_pixel_ptr(row, fmt, sx, c, a, pp.blend_mode, *lut_);
}

void Canvas::clear(Color color) {
  if (is_empty() || !target_->valid()) return;
  if (clip_.x == 0 && clip_.y == 0 && clip_.w == target_->width() &&
      clip_.h == target_->height()) {
    target_->clear({color.r, color.g, color.b, 255});
    return;
  }
  const int x0 = clip_.x;
  const int x1 = clip_.x2();
  for (int sy = clip_.y; sy < clip_.y2(); ++sy) {
    fill_span_surface_(sy, x0, x1, color);
  }
}

void Canvas::apply_edge_fade(const Rect<float>& bounds, float left_px,
                             float right_px, float top_px, float bottom_px) {
  if (is_empty() || !target_->valid() || !std::isfinite(bounds.x) ||
      !std::isfinite(bounds.y) || !std::isfinite(bounds.w) ||
      !std::isfinite(bounds.h) || bounds.empty()) {
    return;
  }
  const float fl = (std::isfinite(left_px) && left_px > 0.0f) ? left_px : 0.0f;
  const float fr =
      (std::isfinite(right_px) && right_px > 0.0f) ? right_px : 0.0f;
  const float ft = (std::isfinite(top_px) && top_px > 0.0f) ? top_px : 0.0f;
  const float fb =
      (std::isfinite(bottom_px) && bottom_px > 0.0f) ? bottom_px : 0.0f;
  if (fl == 0.0f && fr == 0.0f && ft == 0.0f && fb == 0.0f) return;

  const Rect<int> vis = visible_rect(bounds);
  if (vis.empty()) return;

  const float bx0 = bounds.x + origin_.x;
  const float bx1 = bx0 + bounds.w;
  const float by0 = bounds.y + origin_.y;
  const float by1 = by0 + bounds.h;
  const Surface::Format fmt = target_->format();
  const LinearLut& lut = *lut_;

  for (int sy = vis.y; sy < vis.y2(); ++sy) {
    const float py = static_cast<float>(sy) + 0.5f;
    float fy = 1.0f;
    if (ft > 0.0f) fy = std::min(fy, std::clamp((py - by0) / ft, 0.0f, 1.0f));
    if (fb > 0.0f) fy = std::min(fy, std::clamp((by1 - py) / fb, 0.0f, 1.0f));
    if (fy >= 1.0f && fl == 0.0f && fr == 0.0f) continue;

    uint8_t* row = target_->row_ptr(sy);
    for (int sx = vis.x; sx < vis.x2(); ++sx) {
      float fx = 1.0f;
      if (fl > 0.0f || fr > 0.0f) {
        const float px = static_cast<float>(sx) + 0.5f;
        if (fl > 0.0f) {
          fx = std::min(fx, std::clamp((px - bx0) / fl, 0.0f, 1.0f));
        }
        if (fr > 0.0f) {
          fx = std::min(fx, std::clamp((bx1 - px) / fr, 0.0f, 1.0f));
        }
      }
      const float f = fx * fy;
      if (f >= 1.0f) continue;
      if (fmt == Surface::Format::RGB888) {
        uint8_t* p = row + static_cast<size_t>(sx) * 3u;
        p[0] = lut.scale_u8(p[0], f);
        p[1] = lut.scale_u8(p[1], f);
        p[2] = lut.scale_u8(p[2], f);
      } else if (fmt == Surface::Format::RGBA8888_PREMUL) {
        uint8_t* p = row + static_cast<size_t>(sx) * 4u;
        if (p[3] == 0) continue;
        const uint8_t fu8 = float_to_u8(f);
        p[0] = mul_u8(p[0], fu8);
        p[1] = mul_u8(p[1], fu8);
        p[2] = mul_u8(p[2], fu8);
        p[3] = mul_u8(p[3], fu8);
      } else {
        const Color c = read_pixel_rgb(row, fmt, sx);
        write_pixel_opaque(row, fmt, sx,
                           Color(lut.scale_u8(c.r, f), lut.scale_u8(c.g, f),
                                 lut.scale_u8(c.b, f), 0));
      }
    }
  }
}

void Canvas::set_pixel(int x, int y, Color color) {
  if (is_empty() || !origin_in_range(origin_)) return;
  const int sx = x + static_cast<int>(std::lround(origin_.x));
  const int sy = y + static_cast<int>(std::lround(origin_.y));
  if (!clip_.contains(sx, sy)) return;
  write_pixel_opaque(target_->row_ptr(sy), target_->format(), sx, color);
}

void Canvas::blend_pixel(int x, int y, Color color, float alpha) {
  if (is_empty() || alpha <= 0.0f || !origin_in_range(origin_)) return;
  const int sx = x + static_cast<int>(std::lround(origin_.x));
  const int sy = y + static_cast<int>(std::lround(origin_.y));
  if (!clip_.contains(sx, sy)) return;
  blend_surface_pixel_(sx, sy, color, float_to_u8(alpha), BlendMode::NORMAL);
}

void Canvas::blend_pixel(int x, int y, ColorF color) {
  blend_pixel(x, y, color.to_color(), color.a);
}

void Canvas::fill_span(int y, int x0, int x1, Color color) {
  if (is_empty() || x1 <= x0 || !origin_in_range(origin_)) return;
  const int ox = static_cast<int>(std::lround(origin_.x));
  const int oy = static_cast<int>(std::lround(origin_.y));
  const int sy = y + oy;
  if (sy < clip_.y || sy >= clip_.y2()) return;
  const int sx0 = std::max(clip_.x, x0 + ox);
  const int sx1 = std::min(clip_.x2(), x1 + ox);
  fill_span_surface_(sy, sx0, sx1, color);
}

void Canvas::blend_surface_paint(int sx, int sy, const PreparedPaint& pp,
                                 float cov) {
  if (pp.is_invisible || cov <= 0.0f || !clip_.contains(sx, sy)) return;
  rasterize_prepared_row_(target_->row_ptr(sy), target_->format(), sy, sx, pp,
                          cov);
}
void Canvas::blit(const Surface& src, int x, int y, float alpha,
                  BlendMode mode) {
  if (is_empty() || !src.valid() || alpha <= 0.0f ||
      !origin_in_range(origin_)) {
    return;
  }
  const uint8_t alpha_u8 = float_to_u8(alpha);
  if (alpha_u8 == 0) return;

  const int dx = x + static_cast<int>(std::lround(origin_.x));
  const int dy = y + static_cast<int>(std::lround(origin_.y));
  blit_surface_(src, dx, dy, alpha_u8, mode);
}

void Canvas::blit_surface_(const Surface& src, int dx, int dy, uint8_t alpha_u8,
                           BlendMode mode) {
  const Rect<int> dst_rect =
      Rect<int>{dx, dy, src.width(), src.height()}.intersect(clip_);
  if (dst_rect.empty()) return;

  const int src_x0 = dst_rect.x - dx;
  const int src_y0 = dst_rect.y - dy;
  const Surface::Format src_fmt = src.format();
  const Surface::Format dst_fmt = target_->format();
  const bool direct_copy = src_fmt == dst_fmt && alpha_u8 == 255 &&
                           mode == BlendMode::NORMAL &&
                           src_fmt != Surface::Format::RGBA8888_PREMUL;
  const size_t copy_bytes =
      static_cast<size_t>(dst_rect.w) * Surface::bytes_per_pixel(dst_fmt);

  const bool self_blit = (&src == target_);
  if (direct_copy && self_blit && dst_rect.x == src_x0 &&
      dst_rect.y == src_y0) {
    return;
  }
  const bool rev_rows = self_blit && dst_rect.y > src_y0;
  const bool rev_cols =
      self_blit && dst_rect.y == src_y0 && dst_rect.x > src_x0;

  for (int step_y = 0; step_y < dst_rect.h; ++step_y) {
    const int row_i = rev_rows ? (dst_rect.h - 1 - step_y) : step_y;
    const uint8_t* src_row = src.row_ptr(src_y0 + row_i);
    uint8_t* dst_row = target_->row_ptr(dst_rect.y + row_i);
    if (direct_copy) {
      std::memmove(dst_row + static_cast<size_t>(dst_rect.x) *
                                 Surface::bytes_per_pixel(dst_fmt),
                   src_row + static_cast<size_t>(src_x0) *
                                 Surface::bytes_per_pixel(src_fmt),
                   copy_bytes);
      continue;
    }

    if (src_fmt == Surface::Format::RGBA8888_PREMUL) {
      for (int step_x = 0; step_x < dst_rect.w; ++step_x) {
        const int col_i = rev_cols ? (dst_rect.w - 1 - step_x) : step_x;
        const uint8_t* sp = src_row + static_cast<size_t>(src_x0 + col_i) * 4u;
        const uint8_t sa = sp[3];
        if (sa == 0) continue;
        const uint8_t eff_a = (sa == 255) ? alpha_u8 : mul_u8(sa, alpha_u8);
        const Color sc(unpremul_channel(sp[0], sa), unpremul_channel(sp[1], sa),
                       unpremul_channel(sp[2], sa), 0);
        blend_pixel_ptr(dst_row, dst_fmt, dst_rect.x + col_i, sc, eff_a, mode,
                        *lut_);
      }
    } else {
      for (int step_x = 0; step_x < dst_rect.w; ++step_x) {
        const int col_i = rev_cols ? (dst_rect.w - 1 - step_x) : step_x;
        const Color sc = read_pixel_rgb(src_row, src_fmt, src_x0 + col_i);
        blend_pixel_ptr(dst_row, dst_fmt, dst_rect.x + col_i, sc, alpha_u8,
                        mode, *lut_);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Continuous SDF Vector Primitives
// ---------------------------------------------------------------------------

void Canvas::fill_rect(const Rect<float>& rect, const Paint& paint) {
  if (is_empty() || paint.is_invisible() || rect.empty()) return;
  const PreparedPaint pp = PreparedPaint::prepare(paint, origin_.x, origin_.y);
  if (pp.is_invisible) return;

  const float sx0 = rect.x + origin_.x;
  const float sy0 = rect.y + origin_.y;
  int ix0, iy0, ix1, iy1;
  if (pp.is_solid && pp.is_opaque_normal && is_near_int(sx0, ix0) &&
      is_near_int(sy0, iy0) && is_near_int(sx0 + rect.w, ix1) &&
      is_near_int(sy0 + rect.h, iy1)) {
    const Rect<int> vis =
        Rect<int>{ix0, iy0, ix1 - ix0, iy1 - iy0}.intersect(clip_);
    if (vis.empty()) return;
    for (int sy = vis.y; sy < vis.y2(); ++sy) {
      fill_span_surface_(sy, vis.x, vis.x2(), pp.solid_color);
    }
    return;
  }

  const float cx = sx0 + 0.5f * rect.w;
  const float cy = sy0 + 0.5f * rect.h;
  const float hx = 0.5f * rect.w;
  const float hy = 0.5f * rect.h;
  const Rect<int> clipped = visible_rect(
      {rect.x - 0.5f, rect.y - 0.5f, rect.w + 1.0f, rect.h + 1.0f});
  if (clipped.empty()) return;

  const Surface::Format fmt = target_->format();
  const size_t bpp = Surface::bytes_per_pixel(fmt);
  const int in_x0 = clamp_ceil_int(sx0 + 1e-4f, clipped.x, clipped.x2());
  const int in_x1 =
      std::min(clipped.x2(), clamp_floor_int(sx0 + rect.w - 1.0f - 1e-4f,
                                             clipped.x - 1, clipped.x2()) +
                                 1);

  for (int sy = clipped.y; sy < clipped.y2(); ++sy) {
    const float py = static_cast<float>(sy) + 0.5f;
    uint8_t* row = target_->row_ptr(sy);
    auto raster_aa = [&](int x_start, int x_end) {
      for (int sx = x_start; sx < x_end; ++sx) {
        const float cov = sdf_aa_coverage(
            sd_box(static_cast<float>(sx) + 0.5f, py, cx, cy, hx, hy), 1.0f);
        if (cov > 0.0f) rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
      }
    };
    const bool interior_y = pp.is_solid && pp.is_opaque_normal &&
                            py >= sy0 + 0.5f + 1e-4f &&
                            py <= sy0 + rect.h - 0.5f - 1e-4f && in_x1 > in_x0;
    if (interior_y) {
      raster_aa(clipped.x, in_x0);
      fill_span_raw(
          row + static_cast<size_t>(in_x0) * bpp, fmt,
          static_cast<size_t>(in_x1 - in_x0),
          Rgba8{pp.solid_color.r, pp.solid_color.g, pp.solid_color.b, 255});
      raster_aa(in_x1, clipped.x2());
    } else {
      raster_aa(clipped.x, clipped.x2());
    }
  }
}

void Canvas::fill_rounded_rect(const Rect<float>& rect, float radius,
                               const Paint& paint) {
  if (is_empty() || paint.is_invisible() || rect.empty()) return;
  const float safe_r = min_finite(radius, 0.0f, 0.0f);
  const float r = std::clamp(safe_r, 0.0f, 0.5f * std::min(rect.w, rect.h));
  if (r <= 0.0f) {
    fill_rect(rect, paint);
    return;
  }
  const PreparedPaint pp = PreparedPaint::prepare(paint, origin_.x, origin_.y);
  if (pp.is_invisible) return;

  const Rect<int> vis = visible_rect(
      {rect.x - 0.5f, rect.y - 0.5f, rect.w + 1.0f, rect.h + 1.0f});
  if (vis.empty()) return;

  const Surface::Format fmt = target_->format();
  const size_t bpp = Surface::bytes_per_pixel(fmt);
  const float sx0 = rect.x + origin_.x;
  const float sy0 = rect.y + origin_.y;
  const float cx = sx0 + 0.5f * rect.w;
  const float cy = sy0 + 0.5f * rect.h;
  const float hx = 0.5f * rect.w;
  const float hy = 0.5f * rect.h;
  const float r_in = r - 0.5f - 1e-4f;
  const bool fast_span = pp.is_solid && pp.is_opaque_normal && hx > 0.5f;

  for (int sy = vis.y; sy < vis.y2(); ++sy) {
    const float py = static_cast<float>(sy) + 0.5f;
    const float ady = std::abs(py - cy);
    uint8_t* row = target_->row_ptr(sy);

    int in_x0 = vis.x2();
    int in_x1 = vis.x2();
    if (fast_span && ady <= hy - 0.5f - 1e-4f) {
      float dx_in = hx - 0.5f - 1e-4f;
      if (ady > hy - r) {
        if (r_in > 0.0f) {
          const float cdy = ady - (hy - r);
          const float rad2 = r_in * r_in - cdy * cdy;
          dx_in = rad2 > 0.0f ? (hx - r) + std::sqrt(rad2) : -1.0f;
        } else {
          dx_in = hx - r - 1e-4f;
        }
      }
      if (dx_in > 0.0f) {
        in_x0 = clamp_ceil_int(cx - dx_in - 0.5f, vis.x, vis.x2());
        in_x1 = std::min(
            vis.x2(),
            clamp_floor_int(cx + dx_in - 0.5f, vis.x - 1, vis.x2()) + 1);
      }
    }

    rasterize_span_with_solid_interior(
        row, fmt, bpp, vis.x, vis.x2(), in_x0, in_x1, pp,
        [&](int x_start, int x_end) {
          for (int sx = x_start; sx < x_end; ++sx) {
            const float cov =
                sdf_aa_coverage(sd_rounded_box(static_cast<float>(sx) + 0.5f,
                                               py, cx, cy, hx, hy, r),
                                1.0f);
            if (cov > 0.0f) rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
          }
        });
  }
}

void Canvas::stroke_rounded_rect(const Rect<float>& rect, float radius,
                                 const Stroke& stroke, const Paint& paint) {
  if (rect.empty() || !(stroke.width > 0.0f) || !std::isfinite(stroke.width) ||
      paint.is_invisible()) {
    return;
  }
  const float safe_r = min_finite(radius, 0.0f, 0.0f);
  const float r = std::clamp(safe_r, 0.0f, 0.5f * std::min(rect.w, rect.h));
  const float cx = rect.x + 0.5f * rect.w;
  const float cy = rect.y + 0.5f * rect.h;
  const float hx = 0.5f * rect.w;
  const float hy = 0.5f * rect.h;
  stroke_sdf(
      rect,
      [cx, cy, hx, hy, r](float px, float py) {
        return sd_rounded_box(px, py, cx, cy, hx, hy, r);
      },
      stroke, paint);
}

void Canvas::fill_circle(Vec2 center, float radius, const Paint& paint) {
  if (is_empty() || !(radius > 0.0f) || !std::isfinite(radius) ||
      !std::isfinite(center.x) || !std::isfinite(center.y) ||
      paint.is_invisible()) {
    return;
  }
  const PreparedPaint pp = PreparedPaint::prepare(paint, origin_.x, origin_.y);
  if (pp.is_invisible) return;

  const Rect<int> vis =
      visible_rect({center.x - radius - 0.5f, center.y - radius - 0.5f,
                    2.0f * radius + 1.0f, 2.0f * radius + 1.0f});
  if (vis.empty()) return;

  const Surface::Format fmt = target_->format();
  const size_t bpp = Surface::bytes_per_pixel(fmt);
  const float scx = center.x + origin_.x;
  const float scy = center.y + origin_.y;
  const float r_in = radius - 0.5f - 1e-4f;
  const float r_in_sq = r_in * r_in;
  const bool fast_span = pp.is_solid && pp.is_opaque_normal && r_in > 0.0f;

  for (int sy = vis.y; sy < vis.y2(); ++sy) {
    const float py = static_cast<float>(sy) + 0.5f;
    const float dy = py - scy;
    const float dy_sq = dy * dy;
    uint8_t* row = target_->row_ptr(sy);

    int in_x0 = vis.x2();
    int in_x1 = vis.x2();
    if (fast_span && dy_sq < r_in_sq) {
      const float dx_in = std::sqrt(r_in_sq - dy_sq);
      in_x0 = clamp_ceil_int(scx - dx_in - 0.5f, vis.x, vis.x2());
      in_x1 = std::min(
          vis.x2(),
          clamp_floor_int(scx + dx_in - 0.5f, vis.x - 1, vis.x2()) + 1);
    }

    rasterize_span_with_solid_interior(
        row, fmt, bpp, vis.x, vis.x2(), in_x0, in_x1, pp,
        [&](int x_start, int x_end) {
          for (int sx = x_start; sx < x_end; ++sx) {
            const float dx = static_cast<float>(sx) + 0.5f - scx;
            const float cov =
                sdf_aa_coverage(std::sqrt(dx * dx + dy_sq) - radius, 1.0f);
            if (cov > 0.0f) rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
          }
        });
  }
}

void Canvas::stroke_circle(Vec2 center, float radius, const Stroke& stroke,
                           const Paint& paint) {
  if (!(radius > 0.0f) || !std::isfinite(radius) || !std::isfinite(center.x) ||
      !std::isfinite(center.y) || !(stroke.width > 0.0f) ||
      !std::isfinite(stroke.width) || paint.is_invisible()) {
    return;
  }
  const Rect<float> aabb{center.x - radius, center.y - radius, 2.0f * radius,
                         2.0f * radius};
  stroke_sdf(
      aabb,
      [center, radius](float px, float py) {
        return sd_circle(px, py, center.x, center.y, radius);
      },
      stroke, paint);
}

void Canvas::stroke_line(Vec2 a, Vec2 b, const Stroke& stroke,
                         const Paint& paint) {
  if (is_empty() || paint.is_invisible() || !std::isfinite(a.x) ||
      !std::isfinite(a.y) || !std::isfinite(b.x) || !std::isfinite(b.y) ||
      !(stroke.width > 0.0f) || !std::isfinite(stroke.width)) {
    return;
  }
  const PreparedPaint pp = PreparedPaint::prepare(paint, origin_.x, origin_.y);
  if (pp.is_invisible) return;

  const float hw = 0.5f * stroke.width;
  const float safe_aa =
      std::isfinite(stroke.aa) ? std::max(0.0f, stroke.aa) : 0.0f;
  const float pad = 0.5f * safe_aa;
  const float support_r = hw + pad + 1e-4f;
  const Rect<float> padded{
      .x = std::min(a.x, b.x) - hw - pad,
      .y = std::min(a.y, b.y) - hw - pad,
      .w = std::abs(b.x - a.x) + stroke.width + safe_aa,
      .h = std::abs(b.y - a.y) + stroke.width + safe_aa,
  };
  const Rect<int> vis = visible_rect(padded);
  if (vis.empty()) return;

  const float ax = a.x + origin_.x;
  const float ay = a.y + origin_.y;
  const float bx = b.x + origin_.x;
  const float by = b.y + origin_.y;
  const float dx = bx - ax;
  const float dy = by - ay;
  const float len_sq = dx * dx + dy * dy;
  const float len = std::sqrt(len_sq);
  const Surface::Format fmt = target_->format();

  if (len < 1e-5f) {
    if (stroke.cap != LineCap::ROUND) return;
    for (int sy = vis.y; sy < vis.y2(); ++sy) {
      const float py = static_cast<float>(sy) + 0.5f;
      uint8_t* row = target_->row_ptr(sy);
      for (int sx = vis.x; sx < vis.x2(); ++sx) {
        const float px = static_cast<float>(sx) + 0.5f;
        const float cov =
            sdf_aa_coverage(sd_circle(px, py, ax, ay, hw), safe_aa);
        if (cov > 0.0f) rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
      }
    }
    return;
  }

  const bool use_band = std::abs(dy) > 1e-4f;
  const float dx_per_dy = use_band ? (dx / dy) : 0.0f;
  const float x_margin = use_band ? (support_r * len / std::abs(dy)) : 0.0f;
  const float inv_len_sq = 1.0f / len_sq;
  const float inv_len = 1.0f / len;
  const float tx = dx * inv_len;
  const float ty = dy * inv_len;
  const float cx = 0.5f * (ax + bx);
  const float cy = 0.5f * (ay + by);
  const float half_len = 0.5f * len;

  for (int sy = vis.y; sy < vis.y2(); ++sy) {
    const float py = static_cast<float>(sy) + 0.5f;
    int sx0 = vis.x;
    int sx1 = vis.x2();
    if (use_band) {
      const float x_mid = ax + (py - ay) * dx_per_dy;
      sx0 = clamp_floor_int(x_mid - x_margin, vis.x, vis.x2());
      sx1 = clamp_ceil_int(x_mid + x_margin, vis.x, vis.x2());
    }
    if (sx0 >= sx1) continue;
    uint8_t* row = target_->row_ptr(sy);
    for (int sx = sx0; sx < sx1; ++sx) {
      const float px = static_cast<float>(sx) + 0.5f;
      float d;
      if (stroke.cap == LineCap::ROUND) {
        const float pax = px - ax;
        const float pay = py - ay;
        const float h =
            std::clamp((pax * dx + pay * dy) * inv_len_sq, 0.0f, 1.0f);
        const float rx = pax - dx * h;
        const float ry = pay - dy * h;
        d = std::sqrt(rx * rx + ry * ry) - hw;
      } else {
        const float lx = px - cx;
        const float ly = py - cy;
        const float along = lx * tx + ly * ty;
        const float perp = -lx * ty + ly * tx;
        d = sd_box(along, perp, 0.0f, 0.0f, half_len, hw);
      }
      const float cov = sdf_aa_coverage(d, safe_aa);
      if (cov > 0.0f) rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
    }
  }
}

void Canvas::stroke_polyline(const Vec2* pts, size_t count,
                             const Stroke& stroke, const Paint& paint,
                             bool closed) {
  if (pts == nullptr || count < 2 || !(stroke.width > 0.0f) ||
      !std::isfinite(stroke.width) || paint.is_invisible()) {
    return;
  }
  const float hw = 0.5f * stroke.width;
  float min_x = pts[0].x;
  float max_x = pts[0].x;
  float min_y = pts[0].y;
  float max_y = pts[0].y;
  if (!std::isfinite(min_x) || !std::isfinite(min_y)) return;
  for (size_t i = 1; i < count; ++i) {
    if (!std::isfinite(pts[i].x) || !std::isfinite(pts[i].y)) return;
    min_x = std::min(min_x, pts[i].x);
    max_x = std::max(max_x, pts[i].x);
    min_y = std::min(min_y, pts[i].y);
    max_y = std::max(max_y, pts[i].y);
  }
  const Rect<float> aabb{min_x - hw, min_y - hw, (max_x - min_x) + stroke.width,
                         (max_y - min_y) + stroke.width};
  const float safe_aa =
      std::isfinite(stroke.aa) ? std::max(0.0f, stroke.aa) : 0.0f;
  const float max_dist = hw + 0.5f * safe_aa + 1e-3f;
  const float max_dist_sq = max_dist * max_dist;
  const size_t seg_count = closed ? count : (count - 1);
  fill_sdf(
      aabb,
      [pts, count, seg_count, hw, max_dist, max_dist_sq](float px, float py) {
        float min_d2 = max_dist_sq;
        for (size_t i = 0; i < seg_count; ++i) {
          const Vec2& p0 = pts[i];
          const Vec2& p1 = pts[(i + 1) % count];
          const float s_min_x = std::min(p0.x, p1.x);
          const float s_max_x = std::max(p0.x, p1.x);
          const float s_min_y = std::min(p0.y, p1.y);
          const float s_max_y = std::max(p0.y, p1.y);
          const float dx_box = px < s_min_x
                                   ? (s_min_x - px)
                                   : (px > s_max_x ? (px - s_max_x) : 0.0f);
          const float dy_box = py < s_min_y
                                   ? (s_min_y - py)
                                   : (py > s_max_y ? (py - s_max_y) : 0.0f);
          if (dx_box * dx_box + dy_box * dy_box >= min_d2) continue;
          min_d2 =
              std::min(min_d2, sd_segment_sq(px, py, p0.x, p0.y, p1.x, p1.y));
        }
        if (min_d2 >= max_dist_sq) return max_dist - hw;
        return std::sqrt(min_d2) - hw;
      },
      paint, safe_aa);
}

void Canvas::stroke_arc(Vec2 center, float radius, float a0, float a1,
                        const Stroke& stroke, const Paint& paint) {
  if (!(radius > 0.0f) || !std::isfinite(radius) || !std::isfinite(center.x) ||
      !std::isfinite(center.y) || !std::isfinite(a0) || !std::isfinite(a1) ||
      !(a1 >= a0) || !(stroke.width > 0.0f) || !std::isfinite(stroke.width) ||
      paint.is_invisible()) {
    return;
  }
  const float hw = 0.5f * stroke.width;
  const PreparedArc arc = prepare_arc(center.x, center.y, radius, a0, a1, hw);
  const Rect<float> aabb{arc.min_x, arc.min_y, arc.max_x - arc.min_x,
                         arc.max_y - arc.min_y};

  if (stroke.cap == LineCap::ROUND || arc.is_full) {
    fill_sdf(
        aabb,
        [arc](float px, float py) { return sd_prepared_arc(px, py, arc); },
        paint, stroke.aa);
    return;
  }
  if (!arc.has_sector) return;

  // Butt-capped arc evaluated in folded rotated space `(rx, ry)`.
  const float inner_r = std::max(0.0f, radius - hw);
  const float outer_r = radius + hw;
  const float c0x = inner_r * arc.ch;
  const float c0y = inner_r * arc.sh;
  const float c1x = outer_r * arc.ch;
  const float c1y = outer_r * arc.sh;

  fill_sdf(
      aabb,
      [arc, center, radius, hw, c0x, c0y, c1x, c1y](float px, float py) {
        const float dx = px - center.x;
        const float dy = py - center.y;
        const float rx = dx * arc.cm + dy * arc.sm;
        const float ry = std::abs(-dx * arc.sm + dy * arc.cm);
        const float d_radial =
            std::abs(std::sqrt(dx * dx + dy * dy) - radius) - hw;
        if (arc.has_sector && ry * arc.ch <= rx * arc.sh) {
          if (d_radial >= 0.0f) return d_radial;
          const float d_cap = sd_segment(rx, ry, c0x, c0y, c1x, c1y);
          return std::max(d_radial, -d_cap);
        }
        return sd_segment(rx, ry, c0x, c0y, c1x, c1y);
      },
      paint, stroke.aa);
}

void Canvas::fill_capsule(Vec2 a, Vec2 b, float ra, float rb,
                          const Paint& paint) {
  if (paint.is_invisible() || !std::isfinite(a.x) || !std::isfinite(a.y) ||
      !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(ra) ||
      !std::isfinite(rb) || (!(ra > 0.0f) && !(rb > 0.0f))) {
    return;
  }
  ra = std::max(0.0f, ra);
  rb = std::max(0.0f, rb);
  const PreparedUnevenCapsule cap =
      prepare_uneven_capsule(a.x, a.y, b.x, b.y, ra, rb);
  const Rect<float> aabb{cap.min_x, cap.min_y, cap.max_x - cap.min_x,
                         cap.max_y - cap.min_y};
  fill_sdf(
      aabb,
      [cap](float px, float py) {
        return sd_prepared_uneven_capsule(px, py, cap);
      },
      paint, 1.0f);
}

void Canvas::fill_triangle(Vec2 a, Vec2 b, Vec2 c, const Paint& paint) {
  if (paint.is_invisible() || !std::isfinite(a.x) || !std::isfinite(a.y) ||
      !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(c.x) ||
      !std::isfinite(c.y)) {
    return;
  }
  const PreparedTriangle tri = prepare_triangle(a, b, c);
  const Rect<float> aabb{tri.min_x, tri.min_y, tri.max_x - tri.min_x,
                         tri.max_y - tri.min_y};
  fill_sdf(
      aabb,
      [tri](float px, float py) { return sd_prepared_triangle(px, py, tri); },
      paint, 1.0f);
}

void Canvas::fill_polygon(const Vec2* verts, size_t count, const Paint& paint) {
  if (verts == nullptr || count < 3 || paint.is_invisible()) return;
  for (size_t i = 0; i < count; ++i) {
    if (!std::isfinite(verts[i].x) || !std::isfinite(verts[i].y)) return;
  }
  if (count <= static_cast<size_t>(PreparedPolygon::kMaxVerts)) {
    const PreparedPolygon poly =
        prepare_polygon(verts, static_cast<int>(count));
    const Rect<float> aabb{poly.min_x, poly.min_y, poly.max_x - poly.min_x,
                           poly.max_y - poly.min_y};
    fill_sdf(
        aabb,
        [poly](float px, float py) {
          return sd_prepared_polygon(px, py, poly);
        },
        paint, 1.0f);
    return;
  }

  float min_x = verts[0].x;
  float max_x = verts[0].x;
  float min_y = verts[0].y;
  float max_y = verts[0].y;
  for (size_t i = 1; i < count; ++i) {
    min_x = std::min(min_x, verts[i].x);
    max_x = std::max(max_x, verts[i].x);
    min_y = std::min(min_y, verts[i].y);
    max_y = std::max(max_y, verts[i].y);
  }
  const Rect<float> aabb{min_x, min_y, max_x - min_x, max_y - min_y};
  const int n = static_cast<int>(count);
  fill_sdf(
      aabb,
      [verts, n](float px, float py) { return sd_polygon(px, py, verts, n); },
      paint, 1.0f);
}

// ---------------------------------------------------------------------------
// Continuous Surface Operations
// ---------------------------------------------------------------------------

void Canvas::draw_surface(const Surface& src, const Rect<float>& dst,
                          FilterMode filter, float alpha, BlendMode mode,
                          float corner_radius) {
  if (is_empty() || !src.valid() || dst.empty() || !(alpha > 0.0f) ||
      !std::isfinite(alpha)) {
    return;
  }
  const uint8_t alpha_u8 = float_to_u8(alpha);
  if (alpha_u8 == 0) return;

  // Fast-path: 1:1 integer-aligned blit without corner masking.
  int dx, dy, iw, ih;
  if (corner_radius <= 0.0f && is_near_int(dst.x + origin_.x, dx) &&
      is_near_int(dst.y + origin_.y, dy) && is_near_int(dst.w, iw) &&
      is_near_int(dst.h, ih) && iw == src.width() && ih == src.height()) {
    blit_surface_(src, dx, dy, alpha_u8, mode);
    return;
  }

  const Rect<int> vis =
      visible_rect({dst.x - 0.5f, dst.y - 0.5f, dst.w + 1.0f, dst.h + 1.0f});
  if (vis.empty()) return;

  const Surface::Format sfmt = src.format();
  draw_sampled_rgba(
      *target_, vis, dst, origin_, src.width(), src.height(),
      [&src, sfmt](int sx, int sy) {
        return read_pixel_rgba_premul(src.row_ptr(sy), sfmt, sx);
      },
      filter, alpha_u8, mode, corner_radius, *lut_);
}

void Canvas::draw_surface_transformed(const Surface& src,
                                      const Rect<float>& dst_bounds, Vec2 pivot,
                                      Vec2 offset, float scale_x, float scale_y,
                                      float angle_rad, FilterMode filter,
                                      float alpha, BlendMode mode) {
  if (is_empty() || !src.valid() || dst_bounds.empty() || !(alpha > 0.0f) ||
      !std::isfinite(alpha) || !std::isfinite(dst_bounds.x) ||
      !std::isfinite(dst_bounds.y) || !std::isfinite(dst_bounds.w) ||
      !std::isfinite(dst_bounds.h) || !std::isfinite(pivot.x) ||
      !std::isfinite(pivot.y) || !std::isfinite(offset.x) ||
      !std::isfinite(offset.y) || !std::isfinite(scale_x) ||
      !std::isfinite(scale_y) || !std::isfinite(angle_rad) ||
      std::abs(scale_x) < 1e-4f || std::abs(scale_y) < 1e-4f) {
    return;
  }
  const uint8_t alpha_u8 = float_to_u8(alpha);
  if (alpha_u8 == 0) return;

  const int sw = src.width();
  const int sh = src.height();
  if (std::abs(scale_x - 1.0f) < 1e-4f && std::abs(scale_y - 1.0f) < 1e-4f &&
      std::abs(angle_rad) < 1e-4f) {
    draw_surface(src,
                 Rect<float>{dst_bounds.x + offset.x, dst_bounds.y + offset.y,
                             static_cast<float>(sw), static_cast<float>(sh)},
                 filter, alpha, mode, 0.0f);
    return;
  }

  const float cos_a = std::cos(angle_rad);
  const float sin_a = std::sin(angle_rad);
  const float inv_sx = 1.0f / scale_x;
  const float inv_sy = 1.0f / scale_y;
  const float dst_px = pivot.x + offset.x;
  const float dst_py = pivot.y + offset.y;

  auto map_pt = [&](float x, float y) -> Vec2 {
    const float sx = (x - pivot.x) * scale_x;
    const float sy = (y - pivot.y) * scale_y;
    return Vec2{
        .x = dst_bounds.x + dst_px + sx * cos_a - sy * sin_a,
        .y = dst_bounds.y + dst_py + sx * sin_a + sy * cos_a,
    };
  };
  const Vec2 c0 = map_pt(0.0f, 0.0f);
  const Vec2 c1 = map_pt(static_cast<float>(sw), 0.0f);
  const Vec2 c2 = map_pt(0.0f, static_cast<float>(sh));
  const Vec2 c3 = map_pt(static_cast<float>(sw), static_cast<float>(sh));
  const float min_x = std::min({c0.x, c1.x, c2.x, c3.x}) - 1.0f;
  const float min_y = std::min({c0.y, c1.y, c2.y, c3.y}) - 1.0f;
  const float max_x = std::max({c0.x, c1.x, c2.x, c3.x}) + 1.0f;
  const float max_y = std::max({c0.y, c1.y, c2.y, c3.y}) + 1.0f;
  const Rect<int> vis =
      visible_rect({min_x, min_y, max_x - min_x, max_y - min_y});
  if (vis.empty()) return;

  const Surface::Format sfmt = src.format();
  const Surface::Format dfmt = target_->format();
  const LinearLut& lut = *lut_;
  const float origin_dx = dst_bounds.x + origin_.x;
  const float origin_dy = dst_bounds.y + origin_.y;

  auto sample_src = [&](int x, int y) -> Rgba8 {
    if (x < 0 || x >= sw || y < 0 || y >= sh) return {0, 0, 0, 0};
    return read_pixel_rgba_premul(src.row_ptr(y), sfmt, x);
  };

  for (int py_i = vis.y; py_i < vis.y2(); ++py_i) {
    uint8_t* dst_row = target_->row_ptr(py_i);
    const float local_y = static_cast<float>(py_i) + 0.5f - origin_dy;
    const float uy = local_y - dst_py;

    for (int px_i = vis.x; px_i < vis.x2(); ++px_i) {
      const float local_x = static_cast<float>(px_i) + 0.5f - origin_dx;
      const float ux = local_x - dst_px;
      const float rx = ux * cos_a + uy * sin_a;
      const float ry = -ux * sin_a + uy * cos_a;
      const float u_src = pivot.x + rx * inv_sx;
      const float v_src = pivot.y + ry * inv_sy;

      uint32_t acc_r = 0, acc_g = 0, acc_b = 0, acc_a = 0;
      if (filter == FilterMode::NEAREST) {
        if (u_src < 0.0f || u_src >= static_cast<float>(sw) || v_src < 0.0f ||
            v_src >= static_cast<float>(sh)) {
          continue;
        }
        const Rgba8 p = sample_src(static_cast<int>(std::floor(u_src)),
                                   static_cast<int>(std::floor(v_src)));
        acc_r = p.r;
        acc_g = p.g;
        acc_b = p.b;
        acc_a = p.a;
      } else {
        const float fu = u_src - 0.5f;
        const float fv = v_src - 0.5f;
        if (fu <= -1.0f || fu >= static_cast<float>(sw) || fv <= -1.0f ||
            fv >= static_cast<float>(sh)) {
          continue;
        }
        const int x0 = static_cast<int>(std::floor(fu));
        const int y0 = static_cast<int>(std::floor(fv));
        const float tx = fu - static_cast<float>(x0);
        const float ty = fv - static_cast<float>(y0);
        const float w00 = (1.0f - tx) * (1.0f - ty);
        const float w10 = tx * (1.0f - ty);
        const float w01 = (1.0f - tx) * ty;
        const float w11 = tx * ty;
        const Rgba8 p00 = sample_src(x0, y0);
        const Rgba8 p10 = sample_src(x0 + 1, y0);
        const Rgba8 p01 = sample_src(x0, y0 + 1);
        const Rgba8 p11 = sample_src(x0 + 1, y0 + 1);
        acc_r = static_cast<uint32_t>(
            std::lround(p00.r * w00 + p10.r * w10 + p01.r * w01 + p11.r * w11));
        acc_g = static_cast<uint32_t>(
            std::lround(p00.g * w00 + p10.g * w10 + p01.g * w01 + p11.g * w11));
        acc_b = static_cast<uint32_t>(
            std::lround(p00.b * w00 + p10.b * w10 + p01.b * w01 + p11.b * w11));
        acc_a = static_cast<uint32_t>(
            std::lround(p00.a * w00 + p10.a * w10 + p01.a * w01 + p11.a * w11));
      }

      composite_sampled_premul(dst_row, dfmt, px_i, acc_r, acc_g, acc_b, acc_a,
                               alpha_u8, 255u, mode, lut);
    }
  }
}

void Canvas::draw_image(const image::Image& img, const Rect<float>& dst,
                        FilterMode filter, float alpha, BlendMode mode,
                        float corner_radius) {
  const int sw = img.get_width();
  const int sh = img.get_height();
  if (is_empty() || sw <= 0 || sh <= 0 || dst.empty() || !(alpha > 0.0f) ||
      !std::isfinite(alpha)) {
    return;
  }
  const uint8_t alpha_u8 = float_to_u8(alpha);
  if (alpha_u8 == 0) return;
  const bool has_trans = img.has_transparency();

  // Fast-path: 1:1 integer-aligned unmasked image transfer.
  int dx, dy, iw, ih;
  if (corner_radius <= 0.0f && is_near_int(dst.x + origin_.x, dx) &&
      is_near_int(dst.y + origin_.y, dy) && is_near_int(dst.w, iw) &&
      is_near_int(dst.h, ih) && iw == sw && ih == sh) {
    const Rect<int> vis = Rect<int>{dx, dy, sw, sh}.intersect(clip_);
    if (vis.empty()) return;
    const Surface::Format dfmt = target_->format();
    for (int py = vis.y; py < vis.y2(); ++py) {
      const int sy = py - dy;
      uint8_t* dst_row = target_->row_ptr(py);
      for (int px = vis.x; px < vis.x2(); ++px) {
        const Color c = img.get_pixel(px - dx, sy);
        const uint8_t sa = has_trans ? c.w : 255;
        if (sa == 0) continue;
        const uint8_t eff_a = (sa == 255) ? alpha_u8 : mul_u8(sa, alpha_u8);
        blend_pixel_ptr(dst_row, dfmt, px, Color(c.r, c.g, c.b, 0), eff_a, mode,
                        *lut_);
      }
    }
    return;
  }

  const Rect<int> vis =
      visible_rect({dst.x - 0.5f, dst.y - 0.5f, dst.w + 1.0f, dst.h + 1.0f});
  if (vis.empty()) return;

  draw_sampled_rgba(
      *target_, vis, dst, origin_, sw, sh,
      [&img, has_trans](int sx, int sy) -> Rgba8 {
        const Color c = img.get_pixel(sx, sy);
        const uint8_t a = has_trans ? c.w : 255;
        if (a == 0) return {0, 0, 0, 0};
        if (a == 255) return {c.r, c.g, c.b, 255};
        return {mul_u8(c.r, a), mul_u8(c.g, a), mul_u8(c.b, a), a};
      },
      filter, alpha_u8, mode, corner_radius, *lut_);
}

// ---------------------------------------------------------------------------
// Typography
// ---------------------------------------------------------------------------

TextMetrics Canvas::measure_text(std::string_view text, const TextFont& font,
                                 const TextStyle& style) const {
  return font.measure(text, style);
}

TextMetrics Canvas::measure_text(std::string_view text, font::Font* font,
                                 const TextStyle& style) const {
  BitmapFont bf(font);
  return bf.measure(text, style);
}

Vec2 Canvas::resolve_text_origin(Vec2 pos, const TextMetrics& m, Align align) {
  const Align ax = align & Align::HORIZONTAL_MASK;
  const Align ay = align & Align::VERTICAL_MASK;

  float tx = pos.x;
  float ty = pos.y;
  if (ax == Align::CENTER_HORIZONTAL) {
    tx -= 0.5f * m.width;
  } else if (ax == Align::RIGHT) {
    tx -= m.width;
  }
  if (ay == Align::CENTER_VERTICAL) {
    ty -= 0.5f * m.height;
  } else if (ay == Align::BASELINE) {
    ty -= m.ascent;
  } else if (ay == Align::BOTTOM) {
    ty -= m.height;
  }
  return Vec2{tx, ty};
}

void Canvas::draw_text(Vec2 pos, std::string_view text, const TextFont& font,
                       Align align, const TextStyle& style) {
  if (is_empty() || text.empty()) return;
  draw_text(pos, text, font, font.measure(text, style), align, style);
}

void Canvas::draw_text(Vec2 pos, std::string_view text, const TextFont& font,
                       const TextMetrics& m, Align align,
                       const TextStyle& style) {
  if (is_empty() || text.empty()) return;
  const Vec2 origin = resolve_text_origin(pos, m, align);
  const float tx = origin.x;
  const float ty = origin.y;

  const float weight_pad = min_finite(style.weight, 0.0f, 0.0f);
  const float outline_pad = min_finite(style.outline_width, 0.0f, 0.0f);
  const float glow_pad = style.glow_alpha > 0.0f
                             ? min_finite(style.glow_radius, 0.0f, 0.0f)
                             : 0.0f;
  const float pad = weight_pad + std::max(outline_pad, glow_pad) + 1.0f;
  if (!is_visible(Rect<float>{tx - pad, ty - pad, m.width + 2.0f * pad,
                              m.height + 2.0f * pad})) {
    return;
  }

  if (style.background.has_value()) {
    fill_rect(Rect<float>{tx, ty, m.width, m.height}, *style.background);
  }
  const bool need_fill_bounds =
      style.fill.scheme != nullptr && style.fill.gradient_bounds.empty();
  const bool need_outline_bounds = style.outline_paint.scheme != nullptr &&
                                   style.outline_paint.gradient_bounds.empty();
  if (!style.fill.is_invisible() || style.outline_width > 0.0f ||
      (style.glow_alpha > 0.0f && style.glow_radius > 0.0f)) {
    if (need_fill_bounds || need_outline_bounds) {
      TextStyle resolved = style;
      const Rect<float> text_bounds{tx, ty, m.width, m.height};
      if (need_fill_bounds) resolved.fill.gradient_bounds = text_bounds;
      if (need_outline_bounds) {
        resolved.outline_paint.gradient_bounds = text_bounds;
      }
      font.draw_measured(*this, tx, ty, text, resolved, m);
    } else {
      font.draw_measured(*this, tx, ty, text, style, m);
    }
  }
}

void Canvas::draw_text(Vec2 pos, std::string_view text, font::Font* font,
                       Align align, const TextStyle& style) {
  if (font == nullptr) return;
  BitmapFont bf(font);
  draw_text(pos, text, bf, align, style);
}

void Canvas::printf(Vec2 pos, const TextFont& font, Align align,
                    const TextStyle& style, const char* fmt, ...) {
  if (fmt == nullptr || is_empty()) return;
  va_list args;
  va_start(args, fmt);
  format_text(fmt, args, [&](std::string_view text) {
    draw_text(pos, text, font, align, style);
  });
  va_end(args);
}

void Canvas::printf(Vec2 pos, font::Font* font, Align align,
                    const TextStyle& style, const char* fmt, ...) {
  if (font == nullptr || fmt == nullptr || is_empty()) return;
  va_list args;
  va_start(args, fmt);
  format_text(fmt, args, [&](std::string_view text) {
    BitmapFont bf(font);
    draw_text(pos, text, bf, align, style);
  });
  va_end(args);
}

}  // namespace esphome::elements
