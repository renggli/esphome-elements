#include "delegate_element.h"

#include <cstdint>

namespace esphome::elements {

void DelegateElement::dump_config(int level) {
  Element::dump_config(level);
  if (element_ == nullptr) return;
  element_->dump_config(level + 1);
}

bool DelegateElement::is_active_self() {
  return element_ != nullptr && element_->is_active();
}

bool DelegateElement::can_complete() const {
  return element_ != nullptr && element_->can_complete();
}

void DelegateElement::update_state(const FrameContext& ctx) {
  if (ctx.read_only) return;
  Element::update_state(ctx);
  if (element_ == nullptr) return;
  element_->update_state(ctx);
}

void DelegateElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  if (element_ == nullptr) return;
  element_->update_visibility(this->visible_);
}

void DelegateElement::draw(Canvas& canvas, const Rect<float>& bounds,
                           const FrameContext& ctx) {
  if (element_ == nullptr) return;
  element_->draw(canvas, bounds, ctx);
}

void DelegateElement::on_child_complete(Element* /*child*/) {
  if (this->visible_) on_complete();
}

// ---------------------------------------------------------------------------
// TimeoutElement
// ---------------------------------------------------------------------------

bool TimeoutElement::can_complete() const {
  return min_duration_ms_ > 0 || max_duration_ms_ > 0 ||
         DelegateElement::can_complete();
}

void TimeoutElement::update_state(const FrameContext& ctx) {
  if (!this->visible_ || ctx.read_only) return;
  DelegateElement::update_state(ctx);
  const uint32_t now = ctx.frame_time;
  const uint32_t step = elapsed_ms(now, last_time_);
  if (step > 0) {
    elapsed_ms_accum_ += step;
    last_time_ = now;
  }
  uint32_t limit = max_duration_ms_ > 0
                       ? max_duration_ms_
                       : (element_ != nullptr && element_->can_complete()
                              ? 0
                              : min_duration_ms_);
  if (limit > 0 && elapsed_ms_accum_ >= limit) {
    start_time_ = now;
    last_time_ = now;
    elapsed_ms_accum_ = 0;
    on_complete();
  }
}

void TimeoutElement::on_show() {
  start_time_ = millis();
  last_time_ = start_time_;
  elapsed_ms_accum_ = 0;
  DelegateElement::on_show();
}

void TimeoutElement::on_child_complete(Element* /*child*/) {
  if (!this->visible_) return;
  const uint32_t now = millis();
  const uint32_t step = elapsed_ms(now, last_time_);
  if (step > 0) {
    elapsed_ms_accum_ += step;
    last_time_ = now;
  }
  if (elapsed_ms_accum_ >= min_duration_ms_) {
    start_time_ = now;
    last_time_ = now;
    elapsed_ms_accum_ = 0;
    on_complete();
  }
}

// ---------------------------------------------------------------------------
// RepeatElement
// ---------------------------------------------------------------------------

void RepeatElement::on_show() {
  completed_count_ = 0;
  DelegateElement::on_show();
}

void RepeatElement::on_child_complete(Element* /*child*/) {
  if (!this->visible_) return;
  if (++completed_count_ >= count_) {
    completed_count_ = 0;
    on_complete();
  }
}

// ---------------------------------------------------------------------------
// PaddingElement
// ---------------------------------------------------------------------------

void PaddingElement::draw(Canvas& canvas, const Rect<float>& bounds,
                          const FrameContext& ctx) {
  const float w = bounds.w - static_cast<float>(insets_.left + insets_.right);
  const float h = bounds.h - static_cast<float>(insets_.top + insets_.bottom);
  if (element_ == nullptr || w <= 0.0f || h <= 0.0f) return;
  const Rect<float> inner{bounds.x + static_cast<float>(insets_.left),
                          bounds.y + static_cast<float>(insets_.top), w, h};
  element_->draw(canvas, inner, ctx);
}

}  // namespace esphome::elements
