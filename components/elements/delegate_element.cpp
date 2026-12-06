#include "delegate_element.h"

#include <cstdint>

namespace esphome::elements {

void DelegateElement::dump_config(int level) {
  Element::dump_config(level);
  if (element_ == nullptr) return;
  element_->dump_config(level + 1);
}

bool DelegateElement::is_active() {
  return element_ != nullptr && element_->is_active();
}

bool DelegateElement::can_complete() const {
  return element_ != nullptr && element_->can_complete();
}

void DelegateElement::update_state(const FrameContext& ctx) {
  Element::update_state(ctx);
  if (element_ == nullptr) return;
  element_->update_state(ctx);
}

void DelegateElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  if (element_ == nullptr) return;
  element_->update_visibility(this->visible_);
}

void DelegateElement::draw(display::Display& display,
                           const display::Rect& bounds,
                           const FrameContext& ctx) {
  if (element_ == nullptr) return;
  element_->draw(display, bounds, ctx);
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
  DelegateElement::update_state(ctx);
  if (!this->visible_) return;
  uint32_t now = ctx.frame_time;
  uint32_t limit = max_duration_ms_ > 0
                       ? max_duration_ms_
                       : (element_ != nullptr && element_->can_complete()
                              ? 0
                              : min_duration_ms_);
  if (limit > 0 && elapsed_ms(now, start_time_) >= limit) {
    start_time_ = now;
    on_complete();
  }
}

void TimeoutElement::on_show() {
  start_time_ = millis();
  DelegateElement::on_show();
}

void TimeoutElement::on_child_complete(Element* /*child*/) {
  if (!this->visible_) return;
  uint32_t now = millis();
  if (elapsed_ms(now, start_time_) >= min_duration_ms_) {
    start_time_ = now;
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

void PaddingElement::draw(display::Display& display,
                          const display::Rect& bounds,
                          const FrameContext& ctx) {
  int w = bounds.w - insets_.left - insets_.right;
  int h = bounds.h - insets_.top - insets_.bottom;
  if (element_ == nullptr || w <= 0 || h <= 0) return;
  display::Rect inner(static_cast<int16_t>(bounds.x + insets_.left),
                      static_cast<int16_t>(bounds.y + insets_.top),
                      static_cast<int16_t>(w), static_cast<int16_t>(h));
  element_->draw(display, inner, ctx);
}

}  // namespace esphome::elements
