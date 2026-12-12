#pragma once

#include <cstdint>
#include <optional>

#include "canvas.h"

namespace esphome::elements {

class Element;
struct FrameContext;

/// Visual transition used by `SelectElement` and `ElementComponent`.
enum class TransitionType : std::uint8_t {
  NONE,
  FADE,
  FADE_BLACK,
  DISSOLVE,
  SLIDE_LEFT,
  SLIDE_RIGHT,
  SLIDE_UP,
  SLIDE_DOWN,
  COVER_LEFT,
  COVER_RIGHT,
  COVER_UP,
  COVER_DOWN,
  REVEAL_LEFT,
  REVEAL_RIGHT,
  REVEAL_UP,
  REVEAL_DOWN,
  WIPE_LEFT,
  WIPE_RIGHT,
  WIPE_UP,
  WIPE_DOWN,
  WIPE_UP_LEFT,
  WIPE_UP_RIGHT,
  WIPE_DOWN_LEFT,
  WIPE_DOWN_RIGHT,
  SPLIT_HORIZONTAL_OUT,
  SPLIT_HORIZONTAL_IN,
  SPLIT_VERTICAL_OUT,
  SPLIT_VERTICAL_IN,
  BLINDS_HORIZONTAL,
  BLINDS_VERTICAL,
  IRIS_OUT,
  IRIS_IN,
  DIAMOND_OUT,
  DIAMOND_IN,
  BOX_OUT,
  BOX_IN,
  CLOCK_CW,
  CLOCK_CCW,
  CHECKERBOARD,
  ZOOM_IN,
  ZOOM_OUT,
  FLIP_HORIZONTAL,
  FLIP_VERTICAL,
  PIXELATE,
};

/// Easing curve applied to transition progress.
enum class TransitionEasing : std::uint8_t {
  LINEAR,
  EASE_IN,
  EASE_OUT,
  EASE_IN_OUT,
  EASE_IN_OUT_CUBIC,
  EASE_OUT_BACK,
};

/// Returns the spatial/directional inverse of `type` (or `type` if symmetric).
TransitionType reverse_transition(TransitionType type);

/// Evaluates `easing` curve for normalized progress `t` in `[0, 1]`.
float apply_easing(TransitionEasing easing, float t);

/// Stateful transition runner supporting arbitrary `(from, to)` `Element*`
/// endpoints (where `nullptr` represents an all-black empty frame).
class TransitionRunner {
 public:
  TransitionRunner(TransitionType type = TransitionType::NONE,
                   uint32_t duration_ms = 300,
                   TransitionEasing easing = TransitionEasing::EASE_IN_OUT,
                   bool reverse_on_prev = true)
      : type_(type),
        active_type_(type),
        duration_ms_(duration_ms),
        easing_(easing),
        reverse_on_prev_(reverse_on_prev) {}

  void configure(TransitionType type, uint32_t duration_ms,
                 TransitionEasing easing, bool reverse_on_prev = true);

  void set_duration(uint32_t duration_ms) { duration_ms_ = duration_ms; }
  void set_easing(TransitionEasing easing) { easing_ = easing; }

  void start(int from_index, bool reversed,
             std::optional<TransitionType> type_override = std::nullopt);
  void start(TransitionType type) { start(-1, false, type); }
  void cancel();
  void update(uint32_t now);

  TransitionType default_type() const { return type_; }
  int get_from_index() const { return from_index_; }
  bool is_active() const { return active_; }

  void draw(Element* from, Element* to, Canvas& canvas,
            const Rect<float>& bounds, const FrameContext& ctx);

 protected:
  static int required_buffers_(TransitionType mode);
  float apply_easing_(float t) const;
  TransitionType effective_type_() const;

  void draw_single_buffered_(Element* from, Element* to, Canvas& canvas,
                             const Rect<float>& bounds, const FrameContext& ctx,
                             TransitionType mode, float pc);
  void draw_dual_buffered_(Element* from, Element* to, Canvas& canvas,
                           const Rect<float>& bounds, const FrameContext& ctx,
                           TransitionType mode, float p, float pc);

  TransitionType type_;
  TransitionType active_type_;
  uint32_t duration_ms_;
  TransitionEasing easing_;
  bool reverse_on_prev_;
  bool active_ = false;
  int from_index_ = -1;
  uint32_t start_time_ = 0;
  bool reversed_ = false;
  Surface from_buf_;
  Surface to_buf_;
};

}  // namespace esphome::elements
