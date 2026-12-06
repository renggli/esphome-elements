#include "delegate_element.h"

#include <cstdint>

#include "display.h"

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

void DelegateElement::update_state() {
  Element::update_state();
  if (element_ == nullptr) return;
  element_->update_state();
}

void DelegateElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  if (element_ == nullptr) return;
  element_->update_visibility(this->visible_);
}

void DelegateElement::draw(display::Display& display) {
  if (element_ == nullptr) return;
  element_->draw(display);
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

void TimeoutElement::update_state() {
  DelegateElement::update_state();
  if (!this->visible_) return;
  uint32_t now = millis();
  uint32_t limit = max_duration_ms_ > 0
                       ? max_duration_ms_
                       : (element_ != nullptr && element_->can_complete()
                              ? 0
                              : min_duration_ms_);
  if (limit > 0 && now - start_time_ >= limit) {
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
  if (now - start_time_ >= min_duration_ms_) {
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

void PaddingElement::draw(display::Display& display) {
  int w = display.get_width() - insets_.left - insets_.right;
  int h = display.get_height() - insets_.top - insets_.bottom;
  if (element_ == nullptr || w <= 0 || h <= 0) return;
  auto sub_display = SubDisplay(display, insets_.left, insets_.top, w, h);
  element_->draw(sub_display);
}

}  // namespace esphome::elements
