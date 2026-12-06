#include "container_element.h"

#include <algorithm>
#include <cmath>
#include <new>

#include "display.h"

namespace esphome::elements {

// ---------------------------------------------------------------------------
// ContainerElement
// ---------------------------------------------------------------------------

void ContainerElement::add_element(Element* element) {
  elements_.push_back(element);
  completed_.push_back(false);
}

void ContainerElement::dump_config(int level) {
  Element::dump_config(level);
  for (Element* element : elements_) {
    element->dump_config(level + 1);
  }
}

bool ContainerElement::is_active() {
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

namespace {

class MaskedDisplay : public display::Display {
 public:
  MaskedDisplay(ImageDisplay& target, uint8_t* written_mask)
      : target_(target), written_mask_(written_mask) {}

  display::DisplayType get_display_type() override {
    return display::DisplayType::DISPLAY_TYPE_COLOR;
  }
  void HOT draw_pixel_at(int x, int y, Color color) override {
    if (this->is_point_clipped(x, y)) return;
    if (0 <= x && x < target_.get_width() && 0 <= y &&
        y < target_.get_height()) {
      target_.draw_pixel_at(x, y, color);
      if (written_mask_ != nullptr) {
        written_mask_[x + y * target_.get_width()] = 1;
      }
    }
  }

 protected:
  ImageDisplay& target_;
  uint8_t* written_mask_;

  void update() override {}
  int get_width_internal() override { return target_.get_width(); }
  int get_height_internal() override { return target_.get_height(); }
};

class DefaultOverlayBlender : public OverlayBlender {
 public:
  void set_item(size_t index, OverlayItem item) override {
    if (index >= items_.size()) {
      items_.resize(index + 1);
    }
    items_[index] = item;
  }

  OverlayItem get_item(size_t index) const override {
    return index < items_.size() ? items_[index] : OverlayItem{};
  }

  void on_hide() override {
    canvas_.reset();
    written_mask_.reset();
  }

  void draw(const std::vector<Element*>& elements, display::Display& display,
            const display::Rect& bounds, const FrameContext& ctx) override {
    if (elements.empty() || bounds.w <= 0 || bounds.h <= 0) return;

    bool needs_blend = false;
    for (size_t i = 0; i < elements.size(); i++) {
      OverlayItem item = i < items_.size() ? items_[i] : OverlayItem{};
      if (item.blend_mode != BlendMode::NORMAL || item.opacity != 255) {
        needs_blend = true;
        break;
      }
    }
    if (!needs_blend) {
      if (!ctx.read_only) {
        canvas_.reset();
        written_mask_.reset();
      }
      for (Element* element : elements) {
        element->draw(display, bounds, ctx);
      }
      return;
    }

    const size_t pixel_count =
        static_cast<size_t>(bounds.w) * static_cast<size_t>(bounds.h);
    std::unique_ptr<ImageDisplay> local_canvas;
    RAMBuffer<uint8_t> local_mask;
    ImageDisplay* target_canvas = nullptr;
    uint8_t* mask_data = nullptr;
    if (ctx.read_only) {
      local_canvas = std::unique_ptr<ImageDisplay>(
          new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      target_canvas = local_canvas.get();
      if (local_mask.assign(pixel_count, 0)) {
        mask_data = local_mask.data();
      }
    } else {
      if (!canvas_ || canvas_->get_width() != bounds.w ||
          canvas_->get_height() != bounds.h) {
        canvas_ = std::unique_ptr<ImageDisplay>(
            new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      }
      target_canvas = canvas_.get();
      if (written_mask_.assign(pixel_count, 0)) {
        mask_data = written_mask_.data();
      }
    }
    if (target_canvas == nullptr || !target_canvas->is_valid() ||
        mask_data == nullptr) {
      for (Element* element : elements) {
        element->draw(display, bounds, ctx);
      }
      return;
    }

    target_canvas->clear();
    const display::Rect local(0, 0, bounds.w, bounds.h);
    for (size_t i = 0; i < elements.size(); i++) {
      OverlayItem item = i < items_.size() ? items_[i] : OverlayItem{};
      if (item.opacity == 0) continue;
      if (item.blend_mode == BlendMode::NORMAL && item.opacity == 255) {
        MaskedDisplay proxy(*target_canvas, mask_data);
        elements[i]->draw(proxy, local, ctx);
      } else {
        BlendDisplay proxy(*target_canvas, item.blend_mode, item.opacity,
                           mask_data);
        elements[i]->draw(proxy, local, ctx);
      }
    }

    ScopedDisplayClip clip(display, bounds);
    for (int y = 0; y < bounds.h; y++) {
      const size_t row = static_cast<size_t>(y) * bounds.w;
      for (int x = 0; x < bounds.w; x++) {
        if (mask_data[row + x] != 0) {
          display.draw_pixel_at(bounds.x + x, bounds.y + y,
                                target_canvas->get_pixel(x, y));
        }
      }
    }
  }

 protected:
  std::vector<OverlayItem> items_;
  std::unique_ptr<ImageDisplay> canvas_;
  RAMBuffer<uint8_t> written_mask_;
};

}  // namespace

void OverlayElement::add_element(Element* element, OverlayItem item) {
  ContainerElement::add_element(element);
  set_item(elements_.size() - 1, item);
}

void OverlayElement::set_item(size_t index, OverlayItem item) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  if (blender_ == nullptr && item.blend_mode == BlendMode::NORMAL &&
      item.opacity == 255) {
    return;
  }
  if (blender_ == nullptr) {
    blender_ = std::unique_ptr<OverlayBlender>(new (std::nothrow)
                                                   DefaultOverlayBlender());
    if (blender_ == nullptr) return;
  }
  blender_->set_item(index, item);
}

void OverlayElement::set_blend_mode(size_t index, BlendMode mode) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  OverlayItem item =
      blender_ != nullptr ? blender_->get_item(index) : OverlayItem{};
  item.blend_mode = mode;
  set_item(index, item);
}

void OverlayElement::set_opacity(size_t index, float opacity) {
  auto guard = lock_component_();
  if (index >= elements_.size()) return;
  OverlayItem item =
      blender_ != nullptr ? blender_->get_item(index) : OverlayItem{};
  float clamped = std::clamp(opacity, 0.0f, 1.0f);
  item.opacity = static_cast<uint8_t>(std::lround(clamped * 255.0f));
  set_item(index, item);
}

float OverlayElement::get_opacity(size_t index) const {
  auto guard = lock_component_();
  if (blender_ == nullptr || index >= elements_.size()) return 1.0f;
  return static_cast<float>(blender_->get_item(index).opacity) / 255.0f;
}

void OverlayElement::on_hide() {
  if (blender_ != nullptr) {
    blender_->on_hide();
  }
  ContainerElement::on_hide();
}

void OverlayElement::draw(display::Display& display,
                          const display::Rect& bounds,
                          const FrameContext& ctx) {
  if (blender_ != nullptr) {
    blender_->draw(elements_, display, bounds, ctx);
    return;
  }
  for (Element* element : elements_) {
    element->draw(display, bounds, ctx);
  }
}

// ---------------------------------------------------------------------------
// FlexElement
// ---------------------------------------------------------------------------

void FlexElement::add_element(Element* element, FlexItem item) {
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

void FlexElement::draw(display::Display& display, const display::Rect& bounds,
                       const FrameContext& ctx) {
  if (elements_.empty()) return;

  int main_size = direction_ == FlexDirection::ROW ? bounds.w : bounds.h;
  int cross_size = direction_ == FlexDirection::ROW ? bounds.h : bounds.w;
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
      participating++;
      total_basis += items_[i].basis;
      total_grow += items_[i].grow;
      total_shrink_weight += items_[i].basis * items_[i].shrink;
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

    int item_size = items_[i].basis;
    if (remaining > 0 && total_grow > 0.0f && items_[i].grow > 0.0f) {
      acc_grow += items_[i].grow;
      int target_grow =
          static_cast<int>(std::lround(remaining * (acc_grow / total_grow)));
      item_size += target_grow - used_grow;
      used_grow = target_grow;
    } else if (remaining < 0) {
      if (total_shrink_weight > 0.0f) {
        float weight = items_[i].basis * items_[i].shrink;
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
      int clamped_size = std::min(item_size, main_size - item_pos);
      display::Rect child_bounds =
          direction_ == FlexDirection::ROW
              ? display::Rect(static_cast<int16_t>(bounds.x + item_pos),
                              bounds.y, static_cast<int16_t>(clamped_size),
                              static_cast<int16_t>(cross_size))
              : display::Rect(bounds.x,
                              static_cast<int16_t>(bounds.y + item_pos),
                              static_cast<int16_t>(cross_size),
                              static_cast<int16_t>(clamped_size));
      elements_[i]->draw(display, child_bounds, ctx);
    }

    cursor = item_pos + item_size + gap_;
    slot_index++;
  }
}

}  // namespace esphome::elements
