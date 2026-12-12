#include "select_element.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <numbers>

#include "fast_math.h"

namespace esphome::elements {

static const char* const SELECT_ELEMENT_TAG = "elements.select";

// ---------------------------------------------------------------------------
// SelectElement
// ---------------------------------------------------------------------------

namespace {

class DefaultSelectTransition : public SelectTransition {
 public:
  DefaultSelectTransition(TransitionType type, uint32_t duration_ms,
                          TransitionEasing easing, bool reverse_on_prev)
      : type_(type),
        active_type_(type),
        duration_ms_(duration_ms),
        easing_(easing),
        reverse_on_prev_(reverse_on_prev) {}

  void start(
      int from_index, bool reversed,
      std::optional<TransitionType> type_override = std::nullopt) override {
    TransitionType mode = type_override.value_or(type_);
    if (mode == TransitionType::NONE) {
      cancel();
      return;
    }
    const int req = required_buffers_(mode);
    if (req < 1) from_buf_.reset();
    if (req < 2) to_buf_.reset();
    active_type_ = mode;
    from_index_ = from_index;
    reversed_ = reversed;
    start_time_ = millis();
  }

  void cancel() override {
    active_type_ = type_;
    from_index_ = -1;
    reversed_ = false;
    from_buf_.reset();
    to_buf_.reset();
  }

  void update(uint32_t now) override {
    if (from_index_ != -1 &&
        (duration_ms_ == 0 || elapsed_ms(now, start_time_) >= duration_ms_)) {
      cancel();
    }
  }

  int get_from_index() const override { return from_index_; }
  bool is_active() const override { return from_index_ != -1; }

  void draw(Element* from, Element* to, Canvas& canvas,
            const Rect<float>& bounds, const FrameContext& ctx) override {
    if (from == nullptr || to == nullptr || bounds.empty() ||
        !canvas.is_visible(bounds)) {
      if (to != nullptr) to->draw(canvas, bounds, ctx);
      return;
    }

    const float raw_t =
        duration_ms_ == 0
            ? 1.0f
            : std::clamp(
                  static_cast<float>(elapsed_ms(ctx.frame_time, start_time_)) /
                      static_cast<float>(duration_ms_),
                  0.0f, 1.0f);
    const float p = apply_easing_(raw_t);
    const float pc = std::clamp(p, 0.0f, 1.0f);
    const TransitionType mode = effective_type_();
    const int req = required_buffers_(mode);

    if (req == 2) {
      draw_dual_buffered_(from, to, canvas, bounds, ctx, mode, p, pc);
    } else if (req == 1) {
      draw_single_buffered_(from, to, canvas, bounds, ctx, mode, pc);
    } else {
      switch (mode) {
        case TransitionType::SLIDE_LEFT:
        case TransitionType::SLIDE_RIGHT:
        case TransitionType::SLIDE_UP:
        case TransitionType::SLIDE_DOWN:
          draw_slide_(from, to, canvas, bounds, ctx, mode, p);
          break;
        case TransitionType::COVER_LEFT:
        case TransitionType::COVER_RIGHT:
        case TransitionType::COVER_UP:
        case TransitionType::COVER_DOWN:
          draw_cover_(from, to, canvas, bounds, ctx, mode, pc);
          break;
        case TransitionType::REVEAL_LEFT:
        case TransitionType::REVEAL_RIGHT:
        case TransitionType::REVEAL_UP:
        case TransitionType::REVEAL_DOWN:
          draw_reveal_(from, to, canvas, bounds, ctx, mode, pc);
          break;
        case TransitionType::WIPE_LEFT:
        case TransitionType::WIPE_RIGHT:
        case TransitionType::WIPE_UP:
        case TransitionType::WIPE_DOWN:
          draw_wipe_(from, to, canvas, bounds, ctx, mode, pc);
          break;
        case TransitionType::SPLIT_HORIZONTAL_OUT:
        case TransitionType::SPLIT_HORIZONTAL_IN:
        case TransitionType::SPLIT_VERTICAL_OUT:
        case TransitionType::SPLIT_VERTICAL_IN:
          draw_split_(from, to, canvas, bounds, ctx, mode, pc);
          break;
        case TransitionType::BLINDS_HORIZONTAL:
        case TransitionType::BLINDS_VERTICAL:
          draw_blinds_(from, to, canvas, bounds, ctx, mode, pc);
          break;
        default:
          to->draw(canvas, bounds, ctx);
          break;
      }
    }
  }

 protected:
  static int required_buffers_(TransitionType mode) {
    switch (mode) {
      case TransitionType::FADE_BLACK:
      case TransitionType::FLIP_HORIZONTAL:
      case TransitionType::FLIP_VERTICAL:
      case TransitionType::PIXELATE:
        return 1;
      case TransitionType::FADE:
      case TransitionType::DISSOLVE:
      case TransitionType::WIPE_UP_LEFT:
      case TransitionType::WIPE_UP_RIGHT:
      case TransitionType::WIPE_DOWN_LEFT:
      case TransitionType::WIPE_DOWN_RIGHT:
      case TransitionType::IRIS_OUT:
      case TransitionType::IRIS_IN:
      case TransitionType::DIAMOND_OUT:
      case TransitionType::DIAMOND_IN:
      case TransitionType::BOX_OUT:
      case TransitionType::BOX_IN:
      case TransitionType::CLOCK_CW:
      case TransitionType::CLOCK_CCW:
      case TransitionType::CHECKERBOARD:
      case TransitionType::ZOOM_IN:
      case TransitionType::ZOOM_OUT:
        return 2;
      default:
        return 0;
    }
  }

  float apply_easing_(float t) const {
    switch (easing_) {
      case TransitionEasing::LINEAR:
        return t;
      case TransitionEasing::EASE_IN:
        return t * t;
      case TransitionEasing::EASE_OUT: {
        float inv = 1.0f - t;
        return 1.0f - inv * inv;
      }
      case TransitionEasing::EASE_IN_OUT:
        return t * t * (3.0f - 2.0f * t);
      case TransitionEasing::EASE_IN_OUT_CUBIC: {
        if (t < 0.5f) return 4.0f * t * t * t;
        const float u = -2.0f * t + 2.0f;
        return 1.0f - 0.5f * u * u * u;
      }
      case TransitionEasing::EASE_OUT_BACK: {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        const float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
      }
    }
    return t;
  }

  TransitionType effective_type_() const {
    if (!reverse_on_prev_ || !reversed_) return active_type_;
    switch (active_type_) {
      case TransitionType::SLIDE_LEFT:
        return TransitionType::SLIDE_RIGHT;
      case TransitionType::SLIDE_RIGHT:
        return TransitionType::SLIDE_LEFT;
      case TransitionType::SLIDE_UP:
        return TransitionType::SLIDE_DOWN;
      case TransitionType::SLIDE_DOWN:
        return TransitionType::SLIDE_UP;
      case TransitionType::COVER_LEFT:
        return TransitionType::COVER_RIGHT;
      case TransitionType::COVER_RIGHT:
        return TransitionType::COVER_LEFT;
      case TransitionType::COVER_UP:
        return TransitionType::COVER_DOWN;
      case TransitionType::COVER_DOWN:
        return TransitionType::COVER_UP;
      case TransitionType::REVEAL_LEFT:
        return TransitionType::REVEAL_RIGHT;
      case TransitionType::REVEAL_RIGHT:
        return TransitionType::REVEAL_LEFT;
      case TransitionType::REVEAL_UP:
        return TransitionType::REVEAL_DOWN;
      case TransitionType::REVEAL_DOWN:
        return TransitionType::REVEAL_UP;
      case TransitionType::WIPE_LEFT:
        return TransitionType::WIPE_RIGHT;
      case TransitionType::WIPE_RIGHT:
        return TransitionType::WIPE_LEFT;
      case TransitionType::WIPE_UP:
        return TransitionType::WIPE_DOWN;
      case TransitionType::WIPE_DOWN:
        return TransitionType::WIPE_UP;
      case TransitionType::WIPE_UP_LEFT:
        return TransitionType::WIPE_DOWN_RIGHT;
      case TransitionType::WIPE_DOWN_RIGHT:
        return TransitionType::WIPE_UP_LEFT;
      case TransitionType::WIPE_UP_RIGHT:
        return TransitionType::WIPE_DOWN_LEFT;
      case TransitionType::WIPE_DOWN_LEFT:
        return TransitionType::WIPE_UP_RIGHT;
      case TransitionType::SPLIT_HORIZONTAL_OUT:
        return TransitionType::SPLIT_HORIZONTAL_IN;
      case TransitionType::SPLIT_HORIZONTAL_IN:
        return TransitionType::SPLIT_HORIZONTAL_OUT;
      case TransitionType::SPLIT_VERTICAL_OUT:
        return TransitionType::SPLIT_VERTICAL_IN;
      case TransitionType::SPLIT_VERTICAL_IN:
        return TransitionType::SPLIT_VERTICAL_OUT;
      case TransitionType::IRIS_OUT:
        return TransitionType::IRIS_IN;
      case TransitionType::IRIS_IN:
        return TransitionType::IRIS_OUT;
      case TransitionType::DIAMOND_OUT:
        return TransitionType::DIAMOND_IN;
      case TransitionType::DIAMOND_IN:
        return TransitionType::DIAMOND_OUT;
      case TransitionType::BOX_OUT:
        return TransitionType::BOX_IN;
      case TransitionType::BOX_IN:
        return TransitionType::BOX_OUT;
      case TransitionType::CLOCK_CW:
        return TransitionType::CLOCK_CCW;
      case TransitionType::CLOCK_CCW:
        return TransitionType::CLOCK_CW;
      case TransitionType::ZOOM_IN:
        return TransitionType::ZOOM_OUT;
      case TransitionType::ZOOM_OUT:
        return TransitionType::ZOOM_IN;
      default:
        return active_type_;
    }
  }

  static void draw_clipped_(Element* el, Canvas& canvas,
                            const Rect<float>& clip_rect,
                            const Rect<float>& draw_bounds,
                            const FrameContext& ctx, Vec2 delta = {}) {
    if (clip_rect.empty()) return;
    auto clip = canvas.push_clip(clip_rect);
    if (clip.is_empty()) return;
    if (delta.x != 0.0f || delta.y != 0.0f) {
      auto tr = canvas.push_translate(delta);
      el->draw(canvas, draw_bounds, ctx);
    } else {
      el->draw(canvas, draw_bounds, ctx);
    }
  }

  static void draw_slide_(Element* from, Element* to, Canvas& canvas,
                          const Rect<float>& bounds, const FrameContext& ctx,
                          TransitionType mode, float p) {
    auto clip = canvas.push_clip(bounds);
    if (clip.is_empty()) return;
    Vec2 from_delta{};
    Vec2 to_delta{};

    switch (mode) {
      case TransitionType::SLIDE_LEFT:
        from_delta.x = -p * bounds.w;
        to_delta.x = (1.0f - p) * bounds.w;
        break;
      case TransitionType::SLIDE_RIGHT:
        from_delta.x = p * bounds.w;
        to_delta.x = -(1.0f - p) * bounds.w;
        break;
      case TransitionType::SLIDE_UP:
        from_delta.y = -p * bounds.h;
        to_delta.y = (1.0f - p) * bounds.h;
        break;
      case TransitionType::SLIDE_DOWN:
        from_delta.y = p * bounds.h;
        to_delta.y = -(1.0f - p) * bounds.h;
        break;
      default:
        break;
    }
    {
      auto tr = canvas.push_translate(from_delta);
      from->draw(canvas, bounds, ctx);
    }
    {
      auto tr = canvas.push_translate(to_delta);
      to->draw(canvas, bounds, ctx);
    }
  }

  static void split_cardinal_rects_(const Rect<float>& bounds, float pc,
                                    bool is_vertical, bool to_starts_low,
                                    Rect<float>& from_clip,
                                    Rect<float>& to_clip, float& span_size,
                                    float& split_pos) {
    span_size = is_vertical ? bounds.h : bounds.w;
    split_pos = std::round(pc * span_size);
    if (!is_vertical) {
      if (to_starts_low) {
        to_clip = {bounds.x, bounds.y, split_pos, bounds.h};
        from_clip = {bounds.x + split_pos, bounds.y, bounds.w - split_pos,
                     bounds.h};
      } else {
        from_clip = {bounds.x, bounds.y, bounds.w - split_pos, bounds.h};
        to_clip = {bounds.x + bounds.w - split_pos, bounds.y, split_pos,
                   bounds.h};
      }
    } else {
      if (to_starts_low) {
        to_clip = {bounds.x, bounds.y, bounds.w, split_pos};
        from_clip = {bounds.x, bounds.y + split_pos, bounds.w,
                     bounds.h - split_pos};
      } else {
        from_clip = {bounds.x, bounds.y, bounds.w, bounds.h - split_pos};
        to_clip = {bounds.x, bounds.y + bounds.h - split_pos, bounds.w,
                   split_pos};
      }
    }
  }

  static void draw_wipe_(Element* from, Element* to, Canvas& canvas,
                         const Rect<float>& bounds, const FrameContext& ctx,
                         TransitionType mode, float pc) {
    const bool is_vertical =
        mode == TransitionType::WIPE_UP || mode == TransitionType::WIPE_DOWN;
    const bool to_starts_low =
        mode == TransitionType::WIPE_RIGHT || mode == TransitionType::WIPE_DOWN;
    Rect<float> from_clip{};
    Rect<float> to_clip{};
    float span_size = 0.0f;
    float split_pos = 0.0f;
    split_cardinal_rects_(bounds, pc, is_vertical, to_starts_low, from_clip,
                          to_clip, span_size, split_pos);
    draw_clipped_(from, canvas, from_clip, bounds, ctx);
    draw_clipped_(to, canvas, to_clip, bounds, ctx);
  }

  static void draw_cover_(Element* from, Element* to, Canvas& canvas,
                          const Rect<float>& bounds, const FrameContext& ctx,
                          TransitionType mode, float pc) {
    const bool is_vertical =
        mode == TransitionType::COVER_UP || mode == TransitionType::COVER_DOWN;
    const bool to_starts_low = mode == TransitionType::COVER_RIGHT ||
                               mode == TransitionType::COVER_DOWN;
    Rect<float> from_clip{};
    Rect<float> to_clip{};
    float span_size = 0.0f;
    float split_pos = 0.0f;
    split_cardinal_rects_(bounds, pc, is_vertical, to_starts_low, from_clip,
                          to_clip, span_size, split_pos);
    const float offset =
        to_starts_low ? -(span_size - split_pos) : (span_size - split_pos);
    const Vec2 to_delta = is_vertical ? Vec2{0.0f, offset} : Vec2{offset, 0.0f};
    draw_clipped_(from, canvas, from_clip, bounds, ctx);
    draw_clipped_(to, canvas, to_clip, bounds, ctx, to_delta);
  }

  static void draw_reveal_(Element* from, Element* to, Canvas& canvas,
                           const Rect<float>& bounds, const FrameContext& ctx,
                           TransitionType mode, float pc) {
    const bool is_vertical = mode == TransitionType::REVEAL_UP ||
                             mode == TransitionType::REVEAL_DOWN;
    const bool to_starts_low = mode == TransitionType::REVEAL_RIGHT ||
                               mode == TransitionType::REVEAL_DOWN;
    Rect<float> from_clip{};
    Rect<float> to_clip{};
    float span_size = 0.0f;
    float split_pos = 0.0f;
    split_cardinal_rects_(bounds, pc, is_vertical, to_starts_low, from_clip,
                          to_clip, span_size, split_pos);
    const float offset = to_starts_low ? split_pos : -split_pos;
    const Vec2 from_delta =
        is_vertical ? Vec2{0.0f, offset} : Vec2{offset, 0.0f};
    draw_clipped_(to, canvas, to_clip, bounds, ctx);
    draw_clipped_(from, canvas, from_clip, bounds, ctx, from_delta);
  }

  static void draw_split_(Element* from, Element* to, Canvas& canvas,
                          const Rect<float>& bounds, const FrameContext& ctx,
                          TransitionType mode, float pc) {
    const bool is_vertical = mode == TransitionType::SPLIT_VERTICAL_OUT ||
                             mode == TransitionType::SPLIT_VERTICAL_IN;
    const bool is_out = mode == TransitionType::SPLIT_HORIZONTAL_OUT ||
                        mode == TransitionType::SPLIT_VERTICAL_OUT;

    if (!is_vertical) {
      const float mid_x = bounds.x + std::floor(bounds.w * 0.5f);
      const float left_w = mid_x - bounds.x;
      const float right_w = bounds.x2() - mid_x;
      const float dx_l = std::round(pc * left_w);
      const float dx_r = std::round(pc * right_w);
      if (is_out) {
        draw_clipped_(to, canvas,
                      {mid_x - dx_l, bounds.y, dx_l + dx_r, bounds.h}, bounds,
                      ctx);
        draw_clipped_(from, canvas,
                      {bounds.x, bounds.y, left_w - dx_l, bounds.h}, bounds,
                      ctx, {-dx_l, 0.0f});
        draw_clipped_(from, canvas,
                      {mid_x + dx_r, bounds.y, right_w - dx_r, bounds.h},
                      bounds, ctx, {dx_r, 0.0f});
      } else {
        draw_clipped_(
            from, canvas,
            {bounds.x + dx_l, bounds.y, bounds.w - dx_l - dx_r, bounds.h},
            bounds, ctx);
        draw_clipped_(to, canvas, {bounds.x, bounds.y, dx_l, bounds.h}, bounds,
                      ctx, {-(left_w - dx_l), 0.0f});
        draw_clipped_(to, canvas,
                      {bounds.x2() - dx_r, bounds.y, dx_r, bounds.h}, bounds,
                      ctx, {right_w - dx_r, 0.0f});
      }
      return;
    }

    const float mid_y = bounds.y + std::floor(bounds.h * 0.5f);
    const float top_h = mid_y - bounds.y;
    const float bot_h = bounds.y2() - mid_y;
    const float dy_t = std::round(pc * top_h);
    const float dy_b = std::round(pc * bot_h);
    if (is_out) {
      draw_clipped_(to, canvas, {bounds.x, mid_y - dy_t, bounds.w, dy_t + dy_b},
                    bounds, ctx);
      draw_clipped_(from, canvas, {bounds.x, bounds.y, bounds.w, top_h - dy_t},
                    bounds, ctx, {0.0f, -dy_t});
      draw_clipped_(from, canvas,
                    {bounds.x, mid_y + dy_b, bounds.w, bot_h - dy_b}, bounds,
                    ctx, {0.0f, dy_b});
    } else {
      draw_clipped_(
          from, canvas,
          {bounds.x, bounds.y + dy_t, bounds.w, bounds.h - dy_t - dy_b}, bounds,
          ctx);
      draw_clipped_(to, canvas, {bounds.x, bounds.y, bounds.w, dy_t}, bounds,
                    ctx, {0.0f, -(top_h - dy_t)});
      draw_clipped_(to, canvas, {bounds.x, bounds.y2() - dy_b, bounds.w, dy_b},
                    bounds, ctx, {0.0f, bot_h - dy_b});
    }
  }

  static void draw_blinds_(Element* from, Element* to, Canvas& canvas,
                           const Rect<float>& bounds, const FrameContext& ctx,
                           TransitionType mode, float pc) {
    const bool is_vertical = mode == TransitionType::BLINDS_VERTICAL;
    const float total = is_vertical ? bounds.w : bounds.h;
    const int bands =
        std::clamp(static_cast<int>(std::lround(total / 8.0f)), 2, 8);
    const float bands_f = static_cast<float>(bands);
    for (int i = 0; i < bands; ++i) {
      const float p0 = (is_vertical ? bounds.x : bounds.y) +
                       std::round(static_cast<float>(i) * total / bands_f);
      const float p1 = (is_vertical ? bounds.x : bounds.y) +
                       std::round(static_cast<float>(i + 1) * total / bands_f);
      const float band_size = p1 - p0;
      const float split = std::round(pc * band_size);
      if (is_vertical) {
        draw_clipped_(to, canvas, {p0, bounds.y, split, bounds.h}, bounds, ctx);
        draw_clipped_(from, canvas,
                      {p0 + split, bounds.y, band_size - split, bounds.h},
                      bounds, ctx);
      } else {
        draw_clipped_(to, canvas, {bounds.x, p0, bounds.w, split}, bounds, ctx);
        draw_clipped_(from, canvas,
                      {bounds.x, p0 + split, bounds.w, band_size - split},
                      bounds, ctx);
      }
    }
  }

  static Surface::Format surface_format_for_(int bw, int bh) {
    const size_t pixels = static_cast<size_t>(bw) * static_cast<size_t>(bh);
    return pixels <= 4096u ? Surface::Format::RGB888 : Surface::Format::RGB565;
  }

  void draw_single_buffered_(Element* from, Element* to, Canvas& canvas,
                             const Rect<float>& bounds, const FrameContext& ctx,
                             TransitionType mode, float pc) {
    const int bw = static_cast<int>(std::lround(bounds.w));
    const int bh = static_cast<int>(std::lround(bounds.h));
    if (bw <= 0 || bh <= 0) return;

    Surface local_buf;
    Surface* buf = ctx.read_only ? &local_buf : &from_buf_;
    if (!buf->resize(bw, bh, surface_format_for_(bw, bh))) {
      if (!ctx.read_only) cancel();
      to->draw(canvas, bounds, ctx);
      return;
    }

    Element* active = pc < 0.5f ? from : to;
    const Rect<float> local{0.0f, 0.0f, static_cast<float>(bw),
                            static_cast<float>(bh)};
    buf->clear({0, 0, 0, 255});
    {
      Canvas bc(*buf, canvas.pool(), canvas.lut());
      active->draw(bc, local, ctx);
    }

    auto clip = canvas.push_clip(bounds);
    if (clip.is_empty()) return;

    if (mode == TransitionType::FADE_BLACK) {
      const float alpha = pc < 0.5f ? (1.0f - pc * 2.0f) : ((pc - 0.5f) * 2.0f);
      canvas.fill_rect(bounds, Color::BLACK);
      if (alpha > 0.0f) {
        canvas.draw_surface(*buf, bounds, FilterMode::NEAREST, alpha);
      }
      return;
    }

    if (mode == TransitionType::FLIP_HORIZONTAL ||
        mode == TransitionType::FLIP_VERTICAL) {
      const float half_p = pc < 0.5f ? pc : (1.0f - pc);
      const float scale =
          std::max(0.0f, fast_cos(half_p * std::numbers::pi_v<float>));
      const float shade = 0.35f + 0.65f * scale;
      canvas.fill_rect(bounds, Color::BLACK);
      Rect<float> dst = bounds;
      if (mode == TransitionType::FLIP_HORIZONTAL) {
        const float w = bounds.w * scale;
        if (w < 0.5f) return;
        dst.x = bounds.x + 0.5f * (bounds.w - w);
        dst.w = w;
      } else {
        const float h = bounds.h * scale;
        if (h < 0.5f) return;
        dst.y = bounds.y + 0.5f * (bounds.h - h);
        dst.h = h;
      }
      canvas.draw_surface(*buf, dst, FilterMode::BILINEAR, shade);
      return;
    }

    // PIXELATE
    const float tri = pc < 0.5f ? (pc * 2.0f) : ((1.0f - pc) * 2.0f);
    const float max_block =
        std::clamp(std::min(bounds.w, bounds.h) * 0.25f, 2.0f, 32.0f);
    const int block = std::max(
        1, static_cast<int>(std::lround(1.0f + tri * (max_block - 1.0f))));
    if (block <= 1) {
      canvas.draw_surface(*buf, bounds, FilterMode::NEAREST, 1.0f);
      return;
    }
    const Rect<int> vis = canvas.visible_rect(bounds);
    if (vis.empty()) return;
    const int bx0 = static_cast<int>(std::lround(bounds.x + canvas.origin().x));
    const int by0 = static_cast<int>(std::lround(bounds.y + canvas.origin().y));
    const int half = block / 2;
    for (int sy = vis.y; sy < vis.y2(); ++sy) {
      const int ly = std::clamp(sy - by0, 0, bh - 1);
      const int sample_y = std::min((ly / block) * block + half, bh - 1);
      RowView row = canvas.row_unchecked(sy);
      for (int sx = vis.x; sx < vis.x2(); ++sx) {
        const int lx = std::clamp(sx - bx0, 0, bw - 1);
        const int sample_x = std::min((lx / block) * block + half, bw - 1);
        row.set(sx, buf->get_pixel(sample_x, sample_y));
      }
    }
  }

  template <typename MaskFn>
  static void composite_mask_(const Surface& from_buf, const Surface& to_buf,
                              Canvas& canvas, const Rect<float>& bounds,
                              MaskFn&& mask_fn) {
    auto clip = canvas.push_clip(bounds);
    const Rect<int> vis = canvas.visible_rect(bounds);
    if (vis.empty()) return;

    const int bw = from_buf.width();
    const int bh = from_buf.height();
    const LinearLut* lut =
        canvas.lut() != nullptr ? canvas.lut() : &LinearLut::srgb_2_2();
    const int bx0 = static_cast<int>(std::lround(bounds.x + canvas.origin().x));
    const int by0 = static_cast<int>(std::lround(bounds.y + canvas.origin().y));

    for (int sy = vis.y; sy < vis.y2(); ++sy) {
      const int ly = std::clamp(sy - by0, 0, bh - 1);
      RowView row = canvas.row_unchecked(sy);
      for (int sx = vis.x; sx < vis.x2(); ++sx) {
        const int lx = std::clamp(sx - bx0, 0, bw - 1);
        const float cov = mask_fn(lx, ly);
        if (!(cov > 0.0f)) {
          row.set(sx, from_buf.get_pixel(lx, ly));
        } else if (cov >= 1.0f) {
          row.set(sx, to_buf.get_pixel(lx, ly));
        } else {
          const Color fc = from_buf.get_pixel(lx, ly);
          const Color tc = to_buf.get_pixel(lx, ly);
          const uint8_t a = float_to_u8(cov);
          row.set(sx, Color(lut->blend_u8(fc.r, tc.r, a),
                            lut->blend_u8(fc.g, tc.g, a),
                            lut->blend_u8(fc.b, tc.b, a), 0));
        }
      }
    }
  }

  void draw_dual_buffered_(Element* from, Element* to, Canvas& canvas,
                           const Rect<float>& bounds, const FrameContext& ctx,
                           TransitionType mode, float p, float pc) {
    const int bw = static_cast<int>(std::lround(bounds.w));
    const int bh = static_cast<int>(std::lround(bounds.h));
    if (bw <= 0 || bh <= 0) return;

    Surface local_from;
    Surface local_to;
    Surface* from_buf = ctx.read_only ? &local_from : &from_buf_;
    Surface* to_buf = ctx.read_only ? &local_to : &to_buf_;
    const Surface::Format fmt = surface_format_for_(bw, bh);
    if (!from_buf->resize(bw, bh, fmt) || !to_buf->resize(bw, bh, fmt)) {
      if (!ctx.read_only) cancel();
      to->draw(canvas, bounds, ctx);
      return;
    }

    const Rect<float> local{0.0f, 0.0f, static_cast<float>(bw),
                            static_cast<float>(bh)};
    from_buf->clear({0, 0, 0, 255});
    {
      Canvas fc(*from_buf, canvas.pool(), canvas.lut());
      from->draw(fc, local, ctx);
    }
    to_buf->clear({0, 0, 0, 255});
    {
      Canvas tc(*to_buf, canvas.pool(), canvas.lut());
      to->draw(tc, local, ctx);
    }

    if (mode == TransitionType::FADE) {
      auto clip = canvas.push_clip(bounds);
      if (clip.is_empty()) return;
      canvas.draw_surface(*from_buf, bounds, FilterMode::NEAREST, 1.0f);
      canvas.draw_surface(*to_buf, bounds, FilterMode::NEAREST, pc);
      return;
    }

    if (mode == TransitionType::ZOOM_IN || mode == TransitionType::ZOOM_OUT) {
      auto clip = canvas.push_clip(bounds);
      if (clip.is_empty()) return;
      const bool zoom_in = mode == TransitionType::ZOOM_IN;
      const Surface* bg = zoom_in ? from_buf : to_buf;
      const Surface* fg = zoom_in ? to_buf : from_buf;
      const float scale = zoom_in ? std::max(0.05f, 0.25f + 0.75f * p)
                                  : std::max(0.05f, 1.0f - 0.75f * p);
      const float alpha = zoom_in ? std::clamp(p * 1.4f, 0.0f, 1.0f)
                                  : std::clamp((1.0f - p) * 1.4f, 0.0f, 1.0f);
      canvas.draw_surface(*bg, bounds, FilterMode::NEAREST, 1.0f);
      if (alpha > 0.0f) {
        const float w = bounds.w * scale;
        const float h = bounds.h * scale;
        const Rect<float> dst{bounds.x + 0.5f * (bounds.w - w),
                              bounds.y + 0.5f * (bounds.h - h), w, h};
        canvas.draw_surface(*fg, dst, FilterMode::BILINEAR, alpha);
      }
      return;
    }

    if (mode == TransitionType::DISSOLVE) {
      static constexpr uint8_t kBayer4x4[4][4] = {
          {0, 8, 2, 10},
          {12, 4, 14, 6},
          {3, 11, 1, 9},
          {15, 7, 13, 5},
      };
      const float threshold = pc * 16.0f;
      composite_mask_(*from_buf, *to_buf, canvas, bounds,
                      [threshold](int lx, int ly) -> float {
                        return static_cast<float>(kBayer4x4[ly & 3][lx & 3]) <
                                       threshold
                                   ? 1.0f
                                   : 0.0f;
                      });
      return;
    }

    const float fw = static_cast<float>(bw);
    const float fh = static_cast<float>(bh);
    const float cx = 0.5f * fw;
    const float cy = 0.5f * fh;

    switch (mode) {
      case TransitionType::WIPE_DOWN_RIGHT:
      case TransitionType::WIPE_DOWN_LEFT:
      case TransitionType::WIPE_UP_RIGHT:
      case TransitionType::WIPE_UP_LEFT: {
        const bool flip_x = mode == TransitionType::WIPE_DOWN_LEFT ||
                            mode == TransitionType::WIPE_UP_LEFT;
        const bool flip_y = mode == TransitionType::WIPE_UP_RIGHT ||
                            mode == TransitionType::WIPE_UP_LEFT;
        const float inv_w = 1.0f / fw;
        const float inv_h = 1.0f / fh;
        const float edge = 0.5f * (inv_w + inv_h);
        const float thr = pc * (1.0f + edge) - 0.5f * edge;
        composite_mask_(
            *from_buf, *to_buf, canvas, bounds,
            [flip_x, flip_y, inv_w, inv_h, edge, thr](int lx, int ly) {
              float nx = (static_cast<float>(lx) + 0.5f) * inv_w;
              float ny = (static_cast<float>(ly) + 0.5f) * inv_h;
              if (flip_x) nx = 1.0f - nx;
              if (flip_y) ny = 1.0f - ny;
              const float s = 0.5f * (nx + ny);
              return std::clamp((thr - s) / edge + 0.5f, 0.0f, 1.0f);
            });
        return;
      }
      case TransitionType::IRIS_OUT:
      case TransitionType::IRIS_IN: {
        const bool out = mode == TransitionType::IRIS_OUT;
        const float max_r = std::hypot(cx, cy);
        const float r = (out ? pc : (1.0f - pc)) * (max_r + 1.0f) - 0.5f;
        composite_mask_(*from_buf, *to_buf, canvas, bounds,
                        [out, cx, cy, r](int lx, int ly) {
                          const float d =
                              std::hypot(static_cast<float>(lx) + 0.5f - cx,
                                         static_cast<float>(ly) + 0.5f - cy);
                          const float sd = out ? (r - d) : (d - r);
                          return std::clamp(sd + 0.5f, 0.0f, 1.0f);
                        });
        return;
      }
      case TransitionType::DIAMOND_OUT:
      case TransitionType::DIAMOND_IN: {
        constexpr float kAa = 1.41421356f;
        const bool out = mode == TransitionType::DIAMOND_OUT;
        const float max_d = cx + cy;
        const float r = (out ? pc : (1.0f - pc)) * (max_d + kAa) - 0.5f * kAa;
        composite_mask_(*from_buf, *to_buf, canvas, bounds,
                        [out, cx, cy, r](int lx, int ly) {
                          const float d =
                              std::abs(static_cast<float>(lx) + 0.5f - cx) +
                              std::abs(static_cast<float>(ly) + 0.5f - cy);
                          const float sd = out ? (r - d) : (d - r);
                          return std::clamp(sd / kAa + 0.5f, 0.0f, 1.0f);
                        });
        return;
      }
      case TransitionType::BOX_OUT:
      case TransitionType::BOX_IN: {
        const bool out = mode == TransitionType::BOX_OUT;
        const float inv_cx = 1.0f / std::max(0.5f, cx);
        const float inv_cy = 1.0f / std::max(0.5f, cy);
        const float aa = 1.0f / std::max(1.0f, std::min(cx, cy));
        const float r = (out ? pc : (1.0f - pc)) * (1.0f + aa) - 0.5f * aa;
        composite_mask_(
            *from_buf, *to_buf, canvas, bounds,
            [out, cx, cy, inv_cx, inv_cy, aa, r](int lx, int ly) {
              const float dx =
                  std::abs(static_cast<float>(lx) + 0.5f - cx) * inv_cx;
              const float dy =
                  std::abs(static_cast<float>(ly) + 0.5f - cy) * inv_cy;
              const float d = std::max(dx, dy);
              const float sd = out ? (r - d) : (d - r);
              return std::clamp(sd / aa + 0.5f, 0.0f, 1.0f);
            });
        return;
      }
      case TransitionType::CLOCK_CW:
      case TransitionType::CLOCK_CCW: {
        constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
        const bool cw = mode == TransitionType::CLOCK_CW;
        const float sweep = pc * kTwoPi;
        composite_mask_(*from_buf, *to_buf, canvas, bounds,
                        [cw, pc, cx, cy, sweep](int lx, int ly) {
                          if (!(pc > 0.0f)) return 0.0f;
                          if (pc >= 1.0f) return 1.0f;
                          const float dx = static_cast<float>(lx) + 0.5f - cx;
                          const float dy = static_cast<float>(ly) + 0.5f - cy;
                          float a = fast_atan2(cw ? dx : -dx, -dy);
                          if (a < 0.0f) a += kTwoPi;
                          const float radial = std::hypot(dx, dy);
                          return std::clamp((sweep - a) * radial + 0.5f, 0.0f,
                                            1.0f);
                        });
        return;
      }
      case TransitionType::CHECKERBOARD: {
        const int cell = std::clamp(std::min(bw, bh) / 4, 2, 32);
        const float half = 0.5f * static_cast<float>(cell);
        const float even_p = std::clamp(pc / 0.65f, 0.0f, 1.0f);
        const float odd_p = std::clamp((pc - 0.35f) / 0.65f, 0.0f, 1.0f);
        const float even_r = even_p * (half + 1.0f) - 0.5f;
        const float odd_r = odd_p * (half + 1.0f) - 0.5f;
        composite_mask_(
            *from_buf, *to_buf, canvas, bounds,
            [cell, half, even_p, odd_p, even_r, odd_r](int lx, int ly) {
              const int gx = lx / cell;
              const int gy = ly / cell;
              const bool even = ((gx + gy) & 1) == 0;
              const float lp = even ? even_p : odd_p;
              if (!(lp > 0.0f)) return 0.0f;
              if (lp >= 1.0f) return 1.0f;
              const float fx = static_cast<float>(lx % cell) + 0.5f - half;
              const float fy = static_cast<float>(ly % cell) + 0.5f - half;
              const float d = std::max(std::abs(fx), std::abs(fy));
              const float r = even ? even_r : odd_r;
              return std::clamp(r - d + 0.5f, 0.0f, 1.0f);
            });
        return;
      }
      default:
        return;
    }
  }

  TransitionType type_;
  TransitionType active_type_;
  uint32_t duration_ms_;
  TransitionEasing easing_;
  bool reverse_on_prev_;
  int from_index_ = -1;
  uint32_t start_time_ = 0;
  bool reversed_ = false;
  Surface from_buf_;
  Surface to_buf_;
};

}  // namespace

void SelectElement::set_transition(TransitionType type, uint32_t duration_ms,
                                   TransitionEasing easing,
                                   bool reverse_on_prev) {
  auto guard = lock_component_();
  if (type == TransitionType::NONE) {
    transition_.reset();
    return;
  }
  transition_ = std::unique_ptr<SelectTransition>(
      new (std::nothrow)
          DefaultSelectTransition(type, duration_ms, easing, reverse_on_prev));
}

void SelectElement::add_element(Element* element) {
  elements_.push_back(element);
}

void SelectElement::dump_config(int level) {
  Element::dump_config(level);
  for (Element* element : elements_) {
    element->dump_config(level + 1);
  }
}

bool SelectElement::is_active_self() {
  for (Element* element : elements_) {
    if (element->is_active()) return true;
  }
  return false;
}

void SelectElement::update_state(const FrameContext& ctx) {
  if (transition_ != nullptr) {
    transition_->update(ctx.frame_time);
  }
  Element::update_state(ctx);
  const int active_index = index_;
  const uint32_t epoch = selection_epoch_;
  if (active_index >= 0 && active_index < static_cast<int>(elements_.size())) {
    elements_[active_index]->update_state(ctx);
  }
  if (selection_epoch_ != epoch) {
    update_new_active_child_(active_index, ctx);
  }
  int from_index = transition_ != nullptr ? transition_->get_from_index() : -1;
  if (from_index >= 0 && from_index < static_cast<int>(elements_.size()) &&
      from_index != index_ && from_index != active_index) {
    elements_[from_index]->update_state(ctx);
  }
}

void SelectElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  if (!this->visible_ && transition_ != nullptr) {
    transition_->cancel();
  }
  const uint32_t epoch = selection_epoch_;
  int from_index = transition_ != nullptr ? transition_->get_from_index() : -1;
  for (int i = 0; i < (int)elements_.size(); i++) {
    elements_[i]->update_visibility(this->visible_ &&
                                    (i == index_ || i == from_index));
    if (selection_epoch_ != epoch) {
      break;
    }
  }
}

void SelectElement::draw(Canvas& canvas, const Rect<float>& bounds,
                         const FrameContext& ctx) {
  if (index_ == -1 && !ctx.read_only) {
    update_state(ctx);
    update_visibility(this->visible_);
  }
  if (index_ < 0 || index_ >= static_cast<int>(elements_.size())) return;
  if (transition_ != nullptr) {
    if (!ctx.read_only) {
      const bool was_active = transition_->is_active();
      transition_->update(ctx.frame_time);
      if (was_active && !transition_->is_active()) {
        update_visibility(this->visible_);
      }
    }
    if (transition_->is_active()) {
      int from_index = transition_->get_from_index();
      if (from_index >= 0 && from_index < static_cast<int>(elements_.size())) {
        transition_->draw(elements_[from_index], elements_[index_], canvas,
                          bounds, ctx);
        return;
      }
    }
  }
  elements_[index_]->draw(canvas, bounds, ctx);
}

void SelectElement::on_child_complete(Element* child) {
  if (!this->visible_ || !auto_advance_) return;
  if (index_ >= 0 && index_ < static_cast<int>(elements_.size()) &&
      elements_[index_] == child) {
    next();
  }
}

int SelectElement::index_of(const Element* element) const {
  if (element == nullptr) return -1;
  for (size_t i = 0; i < elements_.size(); i++) {
    if (elements_[i] == element) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void SelectElement::go_to_reversed_(int index,
                                    std::optional<TransitionType> transition) {
  next_transition_reversed_ = !transition.has_value();
  go_to(index, transition);
}

void SelectElement::update_new_active_child_(int prev_index,
                                             const FrameContext& ctx) {
  if (index_ != prev_index && index_ >= 0 &&
      index_ < static_cast<int>(elements_.size())) {
    elements_[index_]->update_state(ctx);
  }
}

void SelectElement::go_to(int index, std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  bool reversed = next_transition_reversed_;
  next_transition_reversed_ = false;
  if (index < -1 || index >= static_cast<int>(elements_.size())) {
    return;
  }
  if (index != index_) {
    int from = index_;
    const uint32_t epoch = ++selection_epoch_;
    const bool suppressed =
        transition.has_value() && *transition == TransitionType::NONE;
    if (!suppressed && this->visible_ && from >= 0 && index >= 0) {
      if (transition_ == nullptr && transition.has_value()) {
        transition_ = std::unique_ptr<SelectTransition>(
            new (std::nothrow)
                DefaultSelectTransition(TransitionType::NONE, 300,
                                        TransitionEasing::EASE_IN_OUT, true));
      }
      if (transition_ != nullptr) {
        transition_->start(from, reversed, transition);
      }
    } else if (transition_ != nullptr) {
      transition_->cancel();
    }
    index_ = index;
    if (this->visible_) {
      update_visibility(true);
    }
    if (selection_epoch_ == epoch) {
      on_change(from, index);
    }
  } else if (index_ >= 0 && index_ < static_cast<int>(elements_.size())) {
    Element* target = elements_[index_];
    const int target_index = index_;
    const uint32_t epoch = ++selection_epoch_;
    if (transition_ != nullptr) {
      int old_from = transition_->get_from_index();
      transition_->cancel();
      if (old_from >= 0 && old_from < static_cast<int>(elements_.size()) &&
          old_from != target_index) {
        elements_[old_from]->update_visibility(false);
      }
    }
    if (selection_epoch_ == epoch && index_ == target_index) {
      target->update_visibility(false);
    }
    if (selection_epoch_ == epoch && index_ == target_index) {
      target->update_visibility(this->visible_);
      on_change(target_index, target_index);
    }
  }
}

void SelectElement::go_to(const Element* element,
                          std::optional<TransitionType> transition) {
  int index = index_of(element);
  if (index >= 0) {
    go_to(index, transition);
  }
}

void SelectElement::on_change(int from_index, int to_index) {
  ESP_LOGD(SELECT_ELEMENT_TAG, "Triggering `on_change` for %s (%p): %i -> %i",
           get_type_name(), this, from_index, to_index);
  on_change_callbacks_.call(this, from_index, to_index);
}

// ---------------------------------------------------------------------------
// PriorityElement
// ---------------------------------------------------------------------------

int PriorityElement::find_active_index_() const {
  for (int i = 0; i < (int)elements_.size(); i++) {
    if (elements_[i]->is_active()) {
      return i;
    }
  }
  return -1;
}

bool PriorityElement::can_complete() const {
  int target = index_;
  if (target < 0 || target >= static_cast<int>(elements_.size())) {
    target = find_active_index_();
  }
  return target >= 0 && target < static_cast<int>(elements_.size()) &&
         elements_[target]->can_complete();
}

void PriorityElement::update_state(const FrameContext& ctx) {
  SelectElement::update_state(ctx);
  int next = find_active_index_();
  if (next != index_) {
    int prev_index = index_;
    go_to(next);
    update_new_active_child_(prev_index, ctx);
  }
}

void PriorityElement::on_child_complete(Element* child) {
  if (!this->visible_) return;
  if (index_ >= 0 && index_ < static_cast<int>(elements_.size()) &&
      elements_[index_] == child) {
    on_complete();
  }
}

// ---------------------------------------------------------------------------
// SelectElement helpers
// ---------------------------------------------------------------------------

void SelectElement::advance_if_inactive_(const FrameContext& ctx) {
  if (index_ == -1 || !elements_[index_]->is_active()) {
    int prev_index = index_;
    next();
    update_new_active_child_(prev_index, ctx);
  }
}

// ---------------------------------------------------------------------------
// RandomElement
// ---------------------------------------------------------------------------

void RandomElement::update_state(const FrameContext& ctx) {
  SelectElement::update_state(ctx);
  advance_if_inactive_(ctx);
}

void RandomElement::update_history_() {
  if (index_ != -1) {
    history_.push_back(index_);
    while (history_.size() > 2 * elements_.size()) {
      history_.pop_front();
    }
  }
}

void RandomElement::prev(std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  while (!history_.empty()) {
    int index = history_.back();
    history_.pop_back();
    if (elements_[index]->is_active()) {
      go_to_reversed_(index, transition);
      return;
    }
  }
}

void RandomElement::push(int index) {
  auto guard = lock_component_();
  if (index >= 0 && index < (int)elements_.size()) {
    queue_.push_back(index);
  }
}

void RandomElement::push(Element* element) {
  int index = index_of(element);
  if (index >= 0) {
    push(index);
  }
}

void RandomElement::clear_queue() {
  auto guard = lock_component_();
  queue_.clear();
}

void RandomElement::next(std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  while (!queue_.empty()) {
    int index = queue_.front();
    queue_.pop_front();
    if (index >= 0 && index < (int)elements_.size() &&
        elements_[index]->is_active()) {
      update_history_();
      go_to(index, transition);
      return;
    }
  }

  std::vector<int> candidates;
  int min = std::numeric_limits<int>::max();
  for (int index = 0; index < (int)elements_.size(); index++) {
    if (!elements_[index]->is_active() || index == index_) continue;
    int count = 0;
    for (int hist_index : history_) {
      if (hist_index == index) {
        count++;
      }
    }
    if (count < min) {
      min = count;
      candidates.clear();
      candidates.push_back(index);
    } else if (count == min) {
      candidates.push_back(index);
    }
  }
  if (!candidates.empty()) {
    int index = candidates[random_uint32() % candidates.size()];
    update_history_();
    go_to(index, transition);
  } else if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1, transition);
  }
}

// ---------------------------------------------------------------------------
// SequenceElement
// ---------------------------------------------------------------------------

void SequenceElement::update_state(const FrameContext& ctx) {
  SelectElement::update_state(ctx);
  advance_if_inactive_(ctx);
}

void SequenceElement::step_(int delta, bool reversed,
                            std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  int count = elements_.size();
  if (count == 0) return;
  int start = index_ == -1 ? (delta < 0 ? count - 1 : 0) : (index_ + delta);
  for (int offset = 0; offset < count; offset++) {
    int new_index = ((start + offset * delta) % count + count) % count;
    if (new_index != index_ && elements_[new_index]->is_active()) {
      if (reversed) {
        go_to_reversed_(new_index, transition);
      } else {
        go_to(new_index, transition);
      }
      return;
    }
  }
  if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1, transition);
  }
}

void SequenceElement::prev(std::optional<TransitionType> transition) {
  step_(-1, true, transition);
}

void SequenceElement::next(std::optional<TransitionType> transition) {
  step_(1, false, transition);
}

}  // namespace esphome::elements
