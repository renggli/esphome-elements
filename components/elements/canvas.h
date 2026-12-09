#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

#include "color.h"
#include "esphome/core/helpers.h"
#include "font.h"
#include "geometry.h"
#include "sdf.h"

namespace esphome::display {
class Display;
}  // namespace esphome::display

namespace esphome::font {
class Font;
}  // namespace esphome::font

namespace esphome::image {
class Image;
}  // namespace esphome::image

namespace esphome::elements {

/// Capacity-retaining buffer backed by ESPHome's `RAMAllocator<T>` so large
/// frame-sized buffers prefer PSRAM when available and fail cleanly on OOM.
template <typename T>
class RAMBuffer {
  static_assert(std::is_trivially_copyable_v<T>);

 public:
  RAMBuffer() = default;
  ~RAMBuffer() { reset(); }

  RAMBuffer(const RAMBuffer&) = delete;
  RAMBuffer& operator=(const RAMBuffer&) = delete;

  RAMBuffer(RAMBuffer&& other) noexcept
      : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
  }

  RAMBuffer& operator=(RAMBuffer&& other) noexcept {
    if (this != &other) {
      reset();
      data_ = other.data_;
      size_ = other.size_;
      capacity_ = other.capacity_;
      other.data_ = nullptr;
      other.size_ = 0;
      other.capacity_ = 0;
    }
    return *this;
  }

  /// Ensures storage for at least `count` elements, reusing existing capacity
  /// when sufficient and returning false on allocation failure.
  bool resize(size_t count) {
    if (count == 0) {
      size_ = 0;
      return true;
    }
    if (count <= capacity_ && data_ != nullptr) {
      size_ = count;
      return true;
    }
    reset();
    data_ = allocator_.allocate(count);
    if (data_ == nullptr) return false;
    size_ = count;
    capacity_ = count;
    return true;
  }

  bool assign(size_t count, const T& value) {
    if (!resize(count)) return false;
    fill(value);
    return true;
  }

  void reset() {
    if (data_ != nullptr) {
      allocator_.deallocate(data_, capacity_);
      data_ = nullptr;
      size_ = 0;
      capacity_ = 0;
    }
  }

  void swap(RAMBuffer& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
    std::swap(capacity_, other.capacity_);
  }

  void zero() {
    if (data_ != nullptr && size_ > 0) {
      std::memset(data_, 0, size_ * sizeof(T));
    }
  }

  void fill(const T& value) {
    if (data_ != nullptr && size_ > 0) {
      std::fill_n(data_, size_, value);
    }
  }

  T* data() { return data_; }
  const T* data() const { return data_; }
  size_t size() const { return size_; }
  size_t capacity() const { return capacity_; }
  bool empty() const { return size_ == 0; }
  T& operator[](size_t i) { return data_[i]; }
  const T& operator[](size_t i) const { return data_[i]; }

 protected:
  RAMAllocator<T> allocator_;
  T* data_ = nullptr;
  size_t size_ = 0;
  size_t capacity_ = 0;
};

/// Owning pixel buffer backed by PSRAM-aware `RAMBuffer<uint8_t>`.
/// Small screens (<= 64x64) use `RGB888` in SRAM; large screens (320x480) use
/// `RGB565` in PSRAM; offscreen layers and caches use `RGBA8888_PREMUL`.
class Surface {
 public:
  enum class Format : uint8_t { RGB888, RGBA8888_PREMUL, RGB565 };

  static constexpr size_t bytes_per_pixel(Format format) {
    switch (format) {
      case Format::RGB888:
        return 3;
      case Format::RGBA8888_PREMUL:
        return 4;
      case Format::RGB565:
        return 2;
    }
    return 3;
  }

  bool resize(int width, int height, Format format);
  void reset();
  void clear(Rgba8 color = {0, 0, 0, 0});

  int width() const { return width_; }
  int height() const { return height_; }
  Format format() const { return format_; }
  bool valid() const {
    return width_ > 0 && height_ > 0 && buffer_.data() != nullptr;
  }
  size_t stride_bytes() const {
    return static_cast<size_t>(width_) * bytes_per_pixel(format_);
  }

  uint8_t* row_ptr(int y) {
    return buffer_.data() + static_cast<size_t>(y) * stride_bytes();
  }
  const uint8_t* row_ptr(int y) const {
    return buffer_.data() + static_cast<size_t>(y) * stride_bytes();
  }

  /// Single pixel readout (primarily for unit tests and dissolve transitions).
  Color get_pixel(int x, int y) const;

  /// Single final flush pass from this Surface to an ESPHome Display driver.
  void flush_to(display::Display& display) const;
  /// Direct RGB565 readout for web_server live preview (memcpy when RGB565).
  void copy_rgb565_to(uint16_t* dst) const;

 private:
  int width_ = 0;
  int height_ = 0;
  Format format_ = Format::RGB888;
  RAMBuffer<uint8_t> buffer_;
};

/// Reusable fixed-capacity pool of scratch `RGBA8888_PREMUL` Surfaces for
/// `ScopedLayer`, ensuring zero heap allocations during steady-state frames.
class SurfacePool {
 public:
  static constexpr size_t kMaxSlots = 4;

  Surface* acquire(int width, int height);
  void release(Surface* surface);
  /// Releases all idle cached buffers back to the allocator.
  void shrink();

 private:
  struct Slot {
    Surface surface;
    bool in_use = false;
  };
  std::array<Slot, kMaxSlots> slots_{};
};

/// Bounds-unchecked scanline writer returned by `Canvas::row_unchecked(y)`.
/// Use inside hot shader/simulation/3D loops already bounded via
/// `visible_rect`.
class RowView {
 public:
  RowView(uint8_t* row, Surface::Format format, const LinearLut* lut)
      : row_(row), format_(format), lut_(lut) {}

  /// Overwrites pixel `x` directly (zero bounds/clip checks).
  void set(int x, Color color);
  /// Composites `color` with linear-light `alpha` in `[0, 1]` over pixel `x`.
  void blend(int x, Color color, float alpha);
  /// Composites straight-alpha `ColorF` over pixel `x`.
  void blend(int x, ColorF color);
  /// Fast integer-alpha blend (`0..255`) for inner rasterizer loops.
  void blend_u8(int x, Color color, uint8_t alpha);

 private:
  uint8_t* row_;
  Surface::Format format_;
  const LinearLut* lut_;
};

/// Unified 2D rendering context replacing `display::Display` inside elements.
///
/// Coordinate model:
/// - Integer methods (`set_pixel`, `blend_pixel`, `fill_span`, `blit`) operate
///   on the exact 1:1 pixel grid.
/// - Float methods (`fill_*`, `stroke_*`, `draw_surface`) operate in continuous
///   pixel space where pixel `(x, y)` has center `(x + 0.5f, y + 0.5f)`.
/// - All methods honor the active `ScopedTransform` origin and `ScopedClip`.
class Canvas {
 public:
  explicit Canvas(Surface& target, SurfacePool* pool = nullptr,
                  const LinearLut* lut = &LinearLut::srgb_2_2());

  /// RAII clip rectangle guard.
  class ScopedClip {
   public:
    ScopedClip(const ScopedClip&) = delete;
    ScopedClip& operator=(const ScopedClip&) = delete;
    ScopedClip(ScopedClip&& other) noexcept;
    ScopedClip& operator=(ScopedClip&& other) noexcept = delete;
    ~ScopedClip();

    bool is_empty() const { return empty_; }

   private:
    friend class Canvas;
    ScopedClip(Canvas* canvas, Rect<int> prev_clip, bool empty)
        : canvas_(canvas), prev_clip_(prev_clip), empty_(empty) {}
    Canvas* canvas_;
    Rect<int> prev_clip_;
    bool empty_;
  };

  /// RAII floating-point translation guard.
  class ScopedTransform {
   public:
    ScopedTransform(const ScopedTransform&) = delete;
    ScopedTransform& operator=(const ScopedTransform&) = delete;
    ScopedTransform(ScopedTransform&& other) noexcept;
    ScopedTransform& operator=(ScopedTransform&& other) noexcept = delete;
    ~ScopedTransform();

   private:
    friend class Canvas;
    ScopedTransform(Canvas* canvas, Vec2 prev_origin)
        : canvas_(canvas), prev_origin_(prev_origin) {}
    Canvas* canvas_;
    Vec2 prev_origin_;
  };

  /// RAII offscreen layer guard (`RGBA8888_PREMUL`), composited on exit.
  class ScopedLayer {
   public:
    ScopedLayer(const ScopedLayer&) = delete;
    ScopedLayer& operator=(const ScopedLayer&) = delete;
    ScopedLayer(ScopedLayer&& other) noexcept;
    ScopedLayer& operator=(ScopedLayer&& other) noexcept = delete;
    ~ScopedLayer();

    bool is_empty() const { return empty_; }

   private:
    friend class Canvas;
    ScopedLayer(Canvas* canvas, Surface* prev_target, Rect<int> prev_clip,
                Vec2 prev_origin, Surface* layer_surface,
                std::unique_ptr<Surface> owned_surface, Rect<int> dst_rect,
                float alpha, BlendMode mode, bool active, bool empty)
        : canvas_(canvas),
          prev_target_(prev_target),
          prev_clip_(prev_clip),
          prev_origin_(prev_origin),
          layer_surface_(layer_surface),
          owned_surface_(std::move(owned_surface)),
          dst_rect_(dst_rect),
          alpha_(alpha),
          mode_(mode),
          active_(active),
          empty_(empty) {}

    Canvas* canvas_;
    Surface* prev_target_;
    Rect<int> prev_clip_;
    Vec2 prev_origin_;
    Surface* layer_surface_;
    std::unique_ptr<Surface> owned_surface_;
    Rect<int> dst_rect_;
    float alpha_;
    BlendMode mode_;
    bool active_;
    bool empty_;
  };

  // =========================================================================
  // 1. Viewport, Culling & Invisible Elimination (O(1))
  // =========================================================================

  int width() const { return target_->width(); }
  int height() const { return target_->height(); }
  /// Active pixel clip rectangle in surface coordinates.
  Rect<int> clip_rect() const { return clip_; }
  /// Current accumulated floating-point translation offset.
  Vec2 origin() const { return origin_; }
  SurfacePool* pool() const { return pool_; }
  const LinearLut* lut() const { return lut_; }

  /// True when the active clip rect is empty (skip entire subtree).
  bool is_empty() const { return clip_.empty(); }

  /// True if `local_bounds` (after current translation) overlaps `clip_rect()`.
  bool is_visible(const Rect<float>& local_bounds) const;
  bool is_visible(const Rect<int>& local_bounds) const;

  /// Returns the exact clipped integer pixel loop bounds in surface space for
  /// `local_bounds` (empty if completely culled).
  Rect<int> visible_rect(const Rect<float>& local_bounds) const;

  // =========================================================================
  // 2. RAII Scoped State (Stack-Allocated Clip/Transform, Pooled Layers)
  // =========================================================================

  [[nodiscard]] ScopedClip push_clip(const Rect<int>& local_rect);
  [[nodiscard]] ScopedClip push_clip(const Rect<float>& local_rect);

  [[nodiscard]] ScopedTransform push_translate(Vec2 delta);
  [[nodiscard]] ScopedTransform push_translate(float dx, float dy);

  /// Isolates subsequent draws into an RGBA8888 layer clipped to `local_bounds`
  /// and composites back with `(alpha, mode)` on scope exit.
  /// - `alpha <= 0.0f`: pushes an empty clip (culls entire child subtree).
  /// - `alpha >= 1.0f && mode == NORMAL`: elides buffer allocation (clip only).
  [[nodiscard]] ScopedLayer push_layer(const Rect<float>& local_bounds,
                                       float alpha = 1.0f,
                                       BlendMode mode = BlendMode::NORMAL);

  // =========================================================================
  // 3. Pixel-Grid Operations (Integer Coordinates, 1:1, Zero Resampling)
  // =========================================================================

  void clear(Color color = Color::BLACK);
  void set_pixel(int x, int y, Color color);
  void blend_pixel(int x, int y, Color color, float alpha);
  void blend_pixel(int x, int y, ColorF color);
  void fill_span(int y, int x0, int x1, Color color);

  /// Exact 1:1 integer pixel-grid transfer of `src` at local `(x, y)` with
  /// optional `alpha` in `[0, 1]` and `BlendMode` (zero resampling overhead).
  void blit(const Surface& src, int x, int y, float alpha = 1.0f,
            BlendMode mode = BlendMode::NORMAL);

  /// Unchecked direct row writer for surface row `surface_y` (caller must bound
  /// `surface_y` and `x` using `visible_rect(...)`).
  RowView row_unchecked(int surface_y) {
    return RowView(target_->row_ptr(surface_y), target_->format(), lut_);
  }

  /// Clips `(sx, sy)` to `clip_rect()` and composites `pp` with coverage
  /// `cov` in `[0, 1]` using the surface's linear-light/Porter-Duff pipeline.
  void blend_surface_paint(int sx, int sy, const PreparedPaint& pp, float cov);

  // =========================================================================
  // 4. Continuous SDF Vector Primitives (Float Coords, Analytic AA, Culled)
  // =========================================================================

  void fill_rect(const Rect<float>& rect, const Paint& paint);
  void fill_rounded_rect(const Rect<float>& rect, float radius,
                         const Paint& paint);
  void stroke_rounded_rect(const Rect<float>& rect, float radius,
                           const Stroke& stroke, const Paint& paint);

  void fill_circle(Vec2 center, float radius, const Paint& paint);
  void stroke_circle(Vec2 center, float radius, const Stroke& stroke,
                     const Paint& paint);

  void stroke_line(Vec2 a, Vec2 b, const Stroke& stroke, const Paint& paint);
  void stroke_polyline(const Vec2* pts, size_t count, const Stroke& stroke,
                       const Paint& paint, bool closed = false);

  void stroke_arc(Vec2 center, float radius, float a0, float a1,
                  const Stroke& stroke, const Paint& paint);

  void fill_capsule(Vec2 a, Vec2 b, float ra, float rb, const Paint& paint);
  void fill_triangle(Vec2 a, Vec2 b, Vec2 c, const Paint& paint);
  void fill_polygon(const Vec2* verts, size_t count, const Paint& paint);

  /// Generic SDF rasterizer: evaluates `dist_fn(float px, float py)` (signed
  /// distance in local canvas pixels, `<= 0` inside) over `visible_rect(aabb)`.
  template <typename DistFn>
  void fill_sdf(const Rect<float>& aabb, DistFn&& dist_fn, const Paint& paint,
                float aa = 1.0f);

  template <typename DistFn>
  void stroke_sdf(const Rect<float>& aabb, DistFn&& dist_fn,
                  const Stroke& stroke, const Paint& paint);

  // =========================================================================
  // 5. Continuous Surface Operations (Float Coords)
  // =========================================================================

  /// Draws `src` mapped into continuous rectangle `dst` with filtering,
  /// `alpha` in `[0, 1]`, `BlendMode`, and optional SDF `corner_radius` mask.
  /// Automatically delegates to `blit()` when 1:1 integer-aligned & unmasked.
  void draw_surface(const Surface& src, const Rect<float>& dst,
                    FilterMode filter = FilterMode::BILINEAR,
                    float alpha = 1.0f, BlendMode mode = BlendMode::NORMAL,
                    float corner_radius = 0.0f);

  /// Draws an ESPHome `image::Image` into continuous rectangle `dst` with
  /// filtering (`NEAREST`, `BILINEAR`, or `BOX`), `alpha` in `[0, 1]`,
  /// `BlendMode`, and optional SDF `corner_radius` mask.
  void draw_image(const image::Image& img, const Rect<float>& dst,
                  FilterMode filter = FilterMode::BOX, float alpha = 1.0f,
                  BlendMode mode = BlendMode::NORMAL,
                  float corner_radius = 0.0f);

  // =========================================================================
  // 6. Typography (Unified TextFont & ESPHome font::Font)
  // =========================================================================

  TextMetrics measure_text(std::string_view text, const TextFont& font,
                           const TextStyle& style = {}) const;
  TextMetrics measure_text(std::string_view text, font::Font* font,
                           const TextStyle& style = {}) const;

  /// Resolves the top-left origin `(tx, ty)` from anchor `pos`, `metrics`, and
  /// `align`.
  static Vec2 resolve_text_origin(Vec2 pos, const TextMetrics& metrics,
                                  Align align);

  void draw_text(Vec2 pos, std::string_view text, const TextFont& font,
                 Align align = Align::TOP_LEFT, const TextStyle& style = {});
  void draw_text(Vec2 pos, std::string_view text, const TextFont& font,
                 const TextMetrics& metrics, Align align = Align::TOP_LEFT,
                 const TextStyle& style = {});
  void draw_text(Vec2 pos, std::string_view text, font::Font* font,
                 Align align = Align::TOP_LEFT, const TextStyle& style = {});

  void printf(Vec2 pos, const TextFont& font, Align align,
              const TextStyle& style, const char* fmt, ...)
      __attribute__((format(printf, 6, 7)));
  void printf(Vec2 pos, font::Font* font, Align align, const TextStyle& style,
              const char* fmt, ...) __attribute__((format(printf, 6, 7)));

 private:
  void blit_surface_(const Surface& src, int dx, int dy, uint8_t alpha_u8,
                     BlendMode mode);
  void blend_surface_pixel_(int sx, int sy, Color c, uint8_t cov,
                            BlendMode mode);
  void fill_span_surface_(int sy, int sx0, int sx1, Color c);
  void rasterize_prepared_row_(uint8_t* row, Surface::Format fmt, int sy,
                               int sx, const PreparedPaint& pp, float cov);

  Surface* target_;
  SurfacePool* pool_;
  const LinearLut* lut_;
  Rect<int> clip_;
  Vec2 origin_{0.0f, 0.0f};
};

// ---------------------------------------------------------------------------
// Template SDF Rasterizers
// ---------------------------------------------------------------------------

template <typename DistFn>
void Canvas::fill_sdf(const Rect<float>& aabb, DistFn&& dist_fn,
                      const Paint& paint, float aa) {
  if (is_empty() || paint.is_invisible() || !std::isfinite(aabb.x) ||
      !std::isfinite(aabb.y) || !std::isfinite(aabb.w) ||
      !std::isfinite(aabb.h) || !(aabb.w >= 0.0f) || !(aabb.h >= 0.0f)) {
    return;
  }
  const float safe_aa = std::isfinite(aa) ? std::max(0.0f, aa) : 0.0f;
  const float pad = 0.5f * safe_aa;
  const Rect<float> padded = {
      .x = aabb.x - pad,
      .y = aabb.y - pad,
      .w = aabb.w + safe_aa,
      .h = aabb.h + safe_aa,
  };
  const Rect<int> vis = visible_rect(padded);
  if (vis.empty()) return;

  const PreparedPaint pp = PreparedPaint::prepare(paint, origin_.x, origin_.y);
  if (pp.is_invisible) return;

  const Surface::Format fmt = target_->format();
  const float py0 = static_cast<float>(vis.y) + 0.5f - origin_.y;
  const float px0 = static_cast<float>(vis.x) + 0.5f - origin_.x;
  for (int sy = vis.y; sy < vis.y2(); ++sy) {
    const float py = py0 + static_cast<float>(sy - vis.y);
    uint8_t* row = target_->row_ptr(sy);
    for (int sx = vis.x; sx < vis.x2(); ++sx) {
      const float px = px0 + static_cast<float>(sx - vis.x);
      const float cov = sdf_aa_coverage(dist_fn(px, py), safe_aa);
      if (cov > 0.0f) {
        rasterize_prepared_row_(row, fmt, sy, sx, pp, cov);
      }
    }
  }
}

template <typename DistFn>
void Canvas::stroke_sdf(const Rect<float>& aabb, DistFn&& dist_fn,
                        const Stroke& stroke, const Paint& paint) {
  if (!(stroke.width > 0.0f) || !std::isfinite(stroke.width) ||
      paint.is_invisible() || !std::isfinite(aabb.x) ||
      !std::isfinite(aabb.y) || !std::isfinite(aabb.w) ||
      !std::isfinite(aabb.h) || !(aabb.w >= 0.0f) || !(aabb.h >= 0.0f)) {
    return;
  }
  const float hw = 0.5f * stroke.width;
  const float safe_aa =
      std::isfinite(stroke.aa) ? std::max(0.0f, stroke.aa) : 0.0f;
  const Rect<float> expanded = {
      .x = aabb.x - hw,
      .y = aabb.y - hw,
      .w = aabb.w + stroke.width,
      .h = aabb.h + stroke.width,
  };
  fill_sdf(
      expanded,
      [&dist_fn, hw](float px, float py) {
        return std::abs(dist_fn(px, py)) - hw;
      },
      paint, safe_aa);
}

}  // namespace esphome::elements
