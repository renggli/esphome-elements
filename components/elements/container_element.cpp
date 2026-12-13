#include "container_element.h"

#include <algorithm>
#include <cmath>

namespace esphome::elements {

// ---------------------------------------------------------------------------
// ContainerElement
// ---------------------------------------------------------------------------

void ContainerElement::add_element(Element* element) {
  if (element == nullptr) return;
  auto guard = lock_component_();
  elements_.push_back(element);
  completed_.push_back(false);
}

void ContainerElement::dump_config(int level) {
  Element::dump_config(level);
  for (Element* element : elements_) {
    element->dump_config(level + 1);
  }
}

bool ContainerElement::is_active_self() {
  switch (active_mode_) {
    case ActiveMode::ALWAYS:
      return true;
    case ActiveMode::ANY:
      for (Element* element : elements_) {
        if (element->is_active()) return true;
      }
      return false;
    case ActiveMode::ALL:
      for (Element* element : elements_) {
        if (!element->is_active()) return false;
      }
      return true;
    case ActiveMode::NEVER:
      return false;
  }
  return false;
}

void ContainerElement::update_state(const FrameContext& ctx) {
  Element::update_state(ctx);
  for (Element* element : elements_) {
    element->update_state(ctx);
  }
}

void ContainerElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  for (Element* element : elements_) {
    element->update_visibility(this->visible_);
  }
}

bool ContainerElement::can_complete() const {
  if (complete_mode_ == CompleteMode::NEVER) return false;
  for (Element* element : elements_) {
    if (element->can_complete()) return true;
  }
  return false;
}

void ContainerElement::on_show() {
  std::fill(completed_.begin(), completed_.end(), false);
  Element::on_show();
}

void ContainerElement::on_child_complete(Element* child) {
  if (!this->visible_) return;
  switch (complete_mode_) {
    case CompleteMode::NEVER:
      return;
    case CompleteMode::ANY:
      on_complete();
      return;
    case CompleteMode::ALL:
      for (size_t i = 0; i < elements_.size(); i++) {
        if (elements_[i] == child) {
          completed_[i] = true;
        }
      }
      for (size_t i = 0; i < elements_.size(); i++) {
        if (elements_[i]->is_active() && elements_[i]->can_complete() &&
            !completed_[i]) {
          return;
        }
      }
      std::fill(completed_.begin(), completed_.end(), false);
      on_complete();
      return;
  }
}

// ---------------------------------------------------------------------------
// OverlayElement
// ---------------------------------------------------------------------------

void OverlayElement::add_element(Element* element, OverlayItem item) {
  if (element == nullptr) return;
  auto guard = lock_component_();
  ContainerElement::add_element(element);
  set_item(elements_.size() - 1, item);
}

void OverlayElement::set_item(size_t index, OverlayItem item) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  item.alpha = clamp_finite(item.alpha, 0.0f, 1.0f, 0.0f);
  if (index >= items_.size()) {
    if (item.blend_mode == BlendMode::NORMAL && item.alpha >= 1.0f &&
        !item.has_placement) {
      return;
    }
    items_.resize(index + 1);
  }
  items_[index] = item;
}

void OverlayElement::set_blend_mode(size_t index, BlendMode mode) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  OverlayItem item = index < items_.size() ? items_[index] : OverlayItem{};
  item.blend_mode = mode;
  set_item(index, item);
}

void OverlayElement::set_alpha(size_t index, float alpha) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  OverlayItem item = index < items_.size() ? items_[index] : OverlayItem{};
  item.alpha = clamp_finite(alpha, 0.0f, 1.0f, 0.0f);
  set_item(index, item);
}

float OverlayElement::get_alpha(size_t index) const {
  auto guard = lock_component_();
  if (index >= elements_.size() || index >= items_.size()) return 1.0f;
  return items_[index].alpha;
}

void OverlayElement::draw(Canvas& canvas, const Rect<float>& bounds,
                          const FrameContext& ctx) {
  if (elements_.empty() || !canvas.is_visible(bounds)) return;
  for (size_t i = 0; i < elements_.size(); ++i) {
    const OverlayItem item = i < items_.size() ? items_[i] : OverlayItem{};
    if (!(item.alpha > 0.0f)) continue;
    Rect<float> child_bounds = bounds;
    if (item.has_placement) {
      const float cw =
          item.width > 0 ? static_cast<float>(item.width) : bounds.w;
      const float ch =
          item.height > 0 ? static_cast<float>(item.height) : bounds.h;
      const Vec2 pt = item.anchor.get_float(bounds);
      float cx = pt.x;
      float cy = pt.y;
      const Align ha = item.align & Align::HORIZONTAL_MASK;
      if (ha == Align::RIGHT) {
        cx -= cw;
      } else if (ha == Align::CENTER_HORIZONTAL) {
        cx -= 0.5f * cw;
      }
      const Align va = item.align & Align::VERTICAL_MASK;
      if (va == Align::BOTTOM) {
        cy -= ch;
      } else if (va == Align::CENTER_VERTICAL) {
        cy -= 0.5f * ch;
      }
      child_bounds = Rect<float>{cx, cy, cw, ch};
      if (child_bounds.empty() || !canvas.is_visible(child_bounds)) continue;
    }
    auto layer = canvas.push_layer(child_bounds, item.alpha, item.blend_mode);
    if (!layer.is_empty()) {
      elements_[i]->draw(canvas, child_bounds, ctx);
    }
  }
}

// ---------------------------------------------------------------------------
// FlexElement
// ---------------------------------------------------------------------------

void FlexElement::add_element(Element* element, FlexItem item) {
  if (element == nullptr) return;
  auto guard = lock_component_();
  item.grow = min_finite(item.grow, 0.0f, 0.0f);
  item.shrink = min_finite(item.shrink, 0.0f, 0.0f);
  item.basis = std::max(0, item.basis);
  ContainerElement::add_element(element);
  items_.push_back(item);
}

void FlexElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  for (Element* element : elements_) {
    element->update_visibility(this->visible_ &&
                               (!collapse_inactive_ || element->is_active()));
  }
}

void FlexElement::draw(Canvas& canvas, const Rect<float>& bounds,
                       const FrameContext& ctx) {
  if (elements_.empty() || !canvas.is_visible(bounds) ||
      !std::isfinite(bounds.w) || !std::isfinite(bounds.h) ||
      bounds.w > 16384.0f || bounds.h > 16384.0f) {
    return;
  }

  const int main_size = static_cast<int>(
      std::lround(direction_ == FlexDirection::ROW ? bounds.w : bounds.h));
  const int cross_size = static_cast<int>(
      std::lround(direction_ == FlexDirection::ROW ? bounds.h : bounds.w));
  if (main_size <= 0 || cross_size <= 0) return;

  constexpr size_t kStackCap = 16;
  uint8_t stack_active[kStackCap];
  RAMBuffer<uint8_t> heap_active;
  uint8_t* active = stack_active;
  if (elements_.size() > kStackCap) {
    if (!heap_active.resize(elements_.size())) return;
    active = heap_active.data();
  }

  int participating = 0;
  int total_basis = 0;
  float total_grow = 0.0f;
  float total_shrink_weight = 0.0f;
  for (size_t i = 0; i < elements_.size(); i++) {
    bool is_act = elements_[i]->is_active();
    active[i] = is_act ? 1 : 0;
    if (!collapse_inactive_ || is_act) {
      const FlexItem item = i < items_.size() ? items_[i] : FlexItem{};
      participating++;
      total_basis += item.basis;
      total_grow += item.grow;
      total_shrink_weight += static_cast<float>(item.basis) * item.shrink;
    }
  }
  if (participating == 0) return;

  int total_gap = gap_ * (participating - 1);
  int available = std::max(0, main_size - total_gap);
  int remaining = available - total_basis;
  int slack = (remaining > 0 && total_grow == 0.0f) ? remaining : 0;

  int lead_space = 0;
  if (justify_content_ == JustifyContent::END) {
    lead_space = slack;
  } else if (justify_content_ == JustifyContent::CENTER) {
    lead_space = slack / 2;
  }

  int cursor = lead_space;
  int slot_index = 0;
  float acc_grow = 0.0f;
  int used_grow = 0;
  float acc_shrink = 0.0f;
  int used_shrink = 0;
  int used_main = 0;
  int prev_justify = 0;

  for (size_t i = 0; i < elements_.size(); i++) {
    if (collapse_inactive_ && active[i] == 0) continue;

    const FlexItem item = i < items_.size() ? items_[i] : FlexItem{};
    int item_size = item.basis;
    if (remaining > 0 && total_grow > 0.0f && item.grow > 0.0f) {
      acc_grow += item.grow;
      int target_grow =
          static_cast<int>(std::lround(remaining * (acc_grow / total_grow)));
      item_size += target_grow - used_grow;
      used_grow = target_grow;
    } else if (remaining < 0) {
      if (total_shrink_weight > 0.0f) {
        float weight = static_cast<float>(item.basis) * item.shrink;
        if (weight > 0.0f) {
          acc_shrink += weight;
          int target_shrink = static_cast<int>(
              std::lround((-remaining) * (acc_shrink / total_shrink_weight)));
          item_size = std::max(0, item_size - (target_shrink - used_shrink));
          used_shrink = target_shrink;
        }
      } else {
        item_size = std::min(item_size, std::max(0, available - used_main));
      }
    }
    used_main += item_size;

    int justify_offset = 0;
    if (slack > 0) {
      int target_justify = 0;
      if (justify_content_ == JustifyContent::SPACE_BETWEEN &&
          participating > 1) {
        target_justify = static_cast<int>(std::lround(
            slack * (static_cast<float>(slot_index) / (participating - 1))));
      } else if (justify_content_ == JustifyContent::SPACE_AROUND) {
        target_justify = static_cast<int>(
            std::lround(slack * (static_cast<float>(2 * slot_index + 1) /
                                 (2 * participating))));
      } else if (justify_content_ == JustifyContent::SPACE_EVENLY) {
        target_justify = static_cast<int>(
            std::lround(slack * (static_cast<float>(slot_index + 1) /
                                 (participating + 1))));
      }
      justify_offset = target_justify - prev_justify;
      prev_justify = target_justify;
    }

    int item_pos = cursor + justify_offset;
    if (active[i] != 0 && item_size > 0 && item_pos < main_size) {
      const float clamped_size =
          static_cast<float>(std::min(item_size, main_size - item_pos));
      const float cross_f = static_cast<float>(cross_size);
      const Rect<float> child_bounds =
          direction_ == FlexDirection::ROW
              ? Rect<float>{bounds.x + static_cast<float>(item_pos), bounds.y,
                            clamped_size, cross_f}
              : Rect<float>{bounds.x, bounds.y + static_cast<float>(item_pos),
                            cross_f, clamped_size};
      if (canvas.is_visible(child_bounds)) {
        elements_[i]->draw(canvas, child_bounds, ctx);
      }
    }

    cursor = item_pos + item_size + gap_;
    slot_index++;
  }
}

}  // namespace esphome::elements
