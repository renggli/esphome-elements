#pragma once

#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <numbers>

#include "element.h"

namespace esphome::elements {

inline constexpr float PI_F = std::numbers::pi_v<float>;
inline constexpr float TWO_PI_F = 2.0f * PI_F;

struct Vec3 {
  float x, y, z;
};

inline uint32_t animation_hash(uint32_t v) {
  v ^= v >> 16;
  v *= 0x85ebca6b;
  v ^= v >> 13;
  v *= 0xc2b2ae35;
  v ^= v >> 16;
  return v;
}

inline float animation_noise(int x, int y, uint32_t seed) {
  uint32_t val = animation_hash(seed + static_cast<uint32_t>(y) * 10000u +
                                static_cast<uint32_t>(x));
  return (val % 1000) / 1000.0f;
}

inline float animation_fract(float v) { return v - std::floor(v); }

/// Wraps a periodic value modulo `period`, returning 0 if non-finite or
/// invalid.
inline float wrap_phase(float v, float period = TWO_PI_F) {
  if (!std::isfinite(v) || !std::isfinite(period) || !(period > 0.0f)) {
    return 0.0f;
  }
  return std::fmod(v, period);
}

/// Wraps `time * freq` cycles into `[0, 2*pi)` (or `(-2*pi, 2*pi)`), preserving
/// float precision over long uptimes.
inline float wrap_cycles_rad(float time, float freq) {
  if (!std::isfinite(time) || !std::isfinite(freq)) return 0.0f;
  const float cycles = time * freq;
  if (!std::isfinite(cycles)) return 0.0f;
  return std::fmod(cycles, 1.0f) * TWO_PI_F;
}

/// Pre-clipped viewport helper mapping continuous local `bounds` into valid
/// surface loop coordinates `[vis.x, vis.x2()) x [vis.y, vis.y2())`.
struct AnimationViewport {
  int ox = 0;
  int oy = 0;
  int width = 0;
  int height = 0;
  Rect<int> vis{};

  bool empty() const { return width <= 0 || height <= 0 || vis.empty(); }
  int x0() const { return vis.x - ox; }
  int x1() const { return vis.x2() - ox; }
  int y0() const { return vis.y - oy; }
  int y1() const { return vis.y2() - oy; }
};

template <typename T>
inline bool checked_buffer_count(int width, int height, size_t& out_count) {
  if (width <= 0 || height <= 0 || width > 32768 || height > 32768) {
    return false;
  }
  const size_t sw = static_cast<size_t>(width);
  const size_t sh = static_cast<size_t>(height);
  if (sw > std::numeric_limits<size_t>::max() / sh) return false;
  const size_t count = sw * sh;
  if (count > std::numeric_limits<size_t>::max() / sizeof(T)) return false;
  out_count = count;
  return true;
}

/// Fixed-capacity stack scratch buffer with fallback to a persistent member
/// `RAMBuffer<T>` (or an ephemeral local `RAMBuffer<T>` when `read_only` is
/// true) whenever `count > N`.
template <typename T, size_t N>
class SmallScratch {
 public:
  T* prepare(size_t count, RAMBuffer<T>* member_buf, bool read_only) {
    if (count <= N) return stack_;
    RAMBuffer<T>& buf =
        (!read_only && member_buf != nullptr) ? *member_buf : ro_buf_;
    if (buf.size() < count && !buf.resize(count)) {
      return nullptr;
    }
    return buf.data();
  }

 private:
  T stack_[N];
  RAMBuffer<T> ro_buf_;
};

inline AnimationViewport animation_viewport(const Canvas& canvas,
                                            const Rect<float>& bounds) {
  AnimationViewport vp{};
  if (bounds.empty() || canvas.is_empty()) return vp;
  if (bounds.w > 16384.0f || bounds.h > 16384.0f ||
      !std::isfinite(canvas.origin().x) || !std::isfinite(canvas.origin().y)) {
    return vp;
  }
  const float fx = bounds.x + canvas.origin().x;
  const float fy = bounds.y + canvas.origin().y;
  if (!std::isfinite(fx) || !std::isfinite(fy) || std::fabs(fx) > 8388608.0f ||
      std::fabs(fy) > 8388608.0f) {
    return vp;
  }
  vp.width = static_cast<int>(std::lround(bounds.w));
  vp.height = static_cast<int>(std::lround(bounds.h));
  if (vp.width <= 0 || vp.height <= 0) return vp;
  vp.ox = static_cast<int>(std::lround(fx));
  vp.oy = static_cast<int>(std::lround(fy));
  vp.vis = canvas.visible_rect(bounds).intersect(
      Rect<int>{vp.ox, vp.oy, vp.width, vp.height});
  return vp;
}

class AnimationElement : public Element {
 public:
  using Element::Element;

  void set_color_scheme(const ColorScheme* color_scheme) {
    set_locked_(color_scheme_, color_scheme);
  }
  void set_speed(float speed) {
    set_locked_(speed_, min_finite(speed, 0.0f, 1.0f));
  }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  virtual void draw(Canvas& canvas, const Rect<float>& bounds, float time,
                    const FrameContext& ctx) = 0;

  void on_show() override;

 protected:
  const ColorScheme* color_scheme_{nullptr};
  uint32_t start_time_{0};
  uint32_t last_frame_time_{0};
  uint64_t elapsed_ms_accum_{0};
  float speed_{1.0f};

  Color get_color_(float p) const {
    return (color_scheme_ != nullptr ? color_scheme_ : &default_color_scheme_())
        ->get_color(p);
  }
  virtual float get_time_scale_() const { return 1.0f; }

 private:
  static const ColorScheme& default_color_scheme_();
};

class CustomAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "custom"; }

  using DrawFunction = std::function<void(CustomAnimationElement&, Canvas&,
                                          const Rect<float>&, float)>;

  void set_draw(DrawFunction draw) { set_locked_(draw_, std::move(draw)); }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  DrawFunction draw_{test_draw_};

  static void test_draw_(CustomAnimationElement& element, Canvas& canvas,
                         const Rect<float>& bounds, float time);
};

}  // namespace esphome::elements
