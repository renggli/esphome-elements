#include "select_element.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>

#include "color.h"
#include "display.h"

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
    if (mode != TransitionType::FADE && mode != TransitionType::DISSOLVE) {
      from_buf_.reset();
      to_buf_.reset();
    }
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

  void draw(Element* from, Element* to, display::Display& display,
            const display::Rect& bounds, const FrameContext& ctx) override {
    if (from == nullptr || to == nullptr || bounds.w <= 0 || bounds.h <= 0) {
      if (to != nullptr) to->draw(display, bounds, ctx);
      return;
    }

    float raw_t =
        duration_ms_ == 0
            ? 1.0f
            : std::clamp(
                  static_cast<float>(elapsed_ms(ctx.frame_time, start_time_)) /
                      static_cast<float>(duration_ms_),
                  0.0f, 1.0f);
    float p = apply_easing_(raw_t);
    TransitionType mode = effective_type_();

    if (mode == TransitionType::FADE || mode == TransitionType::DISSOLVE) {
      draw_buffered_(from, to, display, bounds, ctx, mode, p);
    } else if (mode == TransitionType::WIPE_LEFT ||
               mode == TransitionType::WIPE_RIGHT ||
               mode == TransitionType::WIPE_UP ||
               mode == TransitionType::WIPE_DOWN) {
      draw_wipe_(from, to, display, bounds, ctx, mode, p);
    } else {
      draw_slide_(from, to, display, bounds, ctx, mode, p);
    }
  }

 protected:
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
      case TransitionType::WIPE_LEFT:
        return TransitionType::WIPE_RIGHT;
      case TransitionType::WIPE_RIGHT:
        return TransitionType::WIPE_LEFT;
      case TransitionType::WIPE_UP:
        return TransitionType::WIPE_DOWN;
      case TransitionType::WIPE_DOWN:
        return TransitionType::WIPE_UP;
      default:
        return active_type_;
    }
  }

  static void draw_slide_(Element* from, Element* to, display::Display& display,
                          const display::Rect& bounds, const FrameContext& ctx,
                          TransitionType mode, float p) {
    ScopedDisplayClip clip(display, bounds);
    int dx = static_cast<int>(std::lround(p * bounds.w));
    int dy = static_cast<int>(std::lround(p * bounds.h));
    display::Rect from_bounds = bounds;
    display::Rect to_bounds = bounds;

    switch (mode) {
      case TransitionType::SLIDE_LEFT:
        from_bounds.x = static_cast<int16_t>(bounds.x - dx);
        to_bounds.x = static_cast<int16_t>(bounds.x + bounds.w - dx);
        break;
      case TransitionType::SLIDE_RIGHT:
        from_bounds.x = static_cast<int16_t>(bounds.x + dx);
        to_bounds.x = static_cast<int16_t>(bounds.x - bounds.w + dx);
        break;
      case TransitionType::SLIDE_UP:
        from_bounds.y = static_cast<int16_t>(bounds.y - dy);
        to_bounds.y = static_cast<int16_t>(bounds.y + bounds.h - dy);
        break;
      case TransitionType::SLIDE_DOWN:
        from_bounds.y = static_cast<int16_t>(bounds.y + dy);
        to_bounds.y = static_cast<int16_t>(bounds.y - bounds.h + dy);
        break;
      default:
        break;
    }
    from->draw(display, from_bounds, ctx);
    to->draw(display, to_bounds, ctx);
  }

  static void draw_wipe_(Element* from, Element* to, display::Display& display,
                         const display::Rect& bounds, const FrameContext& ctx,
                         TransitionType mode, float p) {
    int split_x = static_cast<int>(std::lround(p * bounds.w));
    int split_y = static_cast<int>(std::lround(p * bounds.h));
    display::Rect from_clip(bounds.x, bounds.y, 0, 0);
    display::Rect to_clip(bounds.x, bounds.y, 0, 0);

    switch (mode) {
      case TransitionType::WIPE_LEFT:
        from_clip =
            display::Rect(bounds.x, bounds.y,
                          static_cast<int16_t>(bounds.w - split_x), bounds.h);
        to_clip =
            display::Rect(static_cast<int16_t>(bounds.x + bounds.w - split_x),
                          bounds.y, static_cast<int16_t>(split_x), bounds.h);
        break;
      case TransitionType::WIPE_RIGHT:
        to_clip = display::Rect(bounds.x, bounds.y,
                                static_cast<int16_t>(split_x), bounds.h);
        from_clip =
            display::Rect(static_cast<int16_t>(bounds.x + split_x), bounds.y,
                          static_cast<int16_t>(bounds.w - split_x), bounds.h);
        break;
      case TransitionType::WIPE_UP:
        from_clip = display::Rect(bounds.x, bounds.y, bounds.w,
                                  static_cast<int16_t>(bounds.h - split_y));
        to_clip = display::Rect(
            bounds.x, static_cast<int16_t>(bounds.y + bounds.h - split_y),
            bounds.w, static_cast<int16_t>(split_y));
        break;
      case TransitionType::WIPE_DOWN:
        to_clip = display::Rect(bounds.x, bounds.y, bounds.w,
                                static_cast<int16_t>(split_y));
        from_clip =
            display::Rect(bounds.x, static_cast<int16_t>(bounds.y + split_y),
                          bounds.w, static_cast<int16_t>(bounds.h - split_y));
        break;
      default:
        break;
    }

    if (from_clip.w > 0 && from_clip.h > 0) {
      ScopedDisplayClip clip(display, from_clip);
      from->draw(display, bounds, ctx);
    }
    if (to_clip.w > 0 && to_clip.h > 0) {
      ScopedDisplayClip clip(display, to_clip);
      to->draw(display, bounds, ctx);
    }
  }

  void draw_buffered_(Element* from, Element* to, display::Display& display,
                      const display::Rect& bounds, const FrameContext& ctx,
                      TransitionType mode, float p) {
    std::unique_ptr<ImageDisplay> local_from;
    std::unique_ptr<ImageDisplay> local_to;
    ImageDisplay* from_buf = nullptr;
    ImageDisplay* to_buf = nullptr;
    if (ctx.read_only) {
      local_from = std::unique_ptr<ImageDisplay>(
          new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      local_to = std::unique_ptr<ImageDisplay>(
          new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      from_buf = local_from.get();
      to_buf = local_to.get();
      if (from_buf == nullptr || to_buf == nullptr || !from_buf->is_valid() ||
          !to_buf->is_valid()) {
        to->draw(display, bounds, ctx);
        return;
      }
    } else {
      if (!from_buf_ || from_buf_->get_width() != bounds.w ||
          from_buf_->get_height() != bounds.h) {
        from_buf_ = std::unique_ptr<ImageDisplay>(
            new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      }
      if (!to_buf_ || to_buf_->get_width() != bounds.w ||
          to_buf_->get_height() != bounds.h) {
        to_buf_ = std::unique_ptr<ImageDisplay>(
            new (std::nothrow) ImageDisplay(bounds.w, bounds.h));
      }
      from_buf = from_buf_.get();
      to_buf = to_buf_.get();
      if (from_buf == nullptr || to_buf == nullptr || !from_buf->is_valid() ||
          !to_buf->is_valid()) {
        cancel();
        to->draw(display, bounds, ctx);
        return;
      }
    }

    const display::Rect local(0, 0, bounds.w, bounds.h);
    from_buf->clear();
    from->draw(*from_buf, local, ctx);
    to_buf->clear();
    to->draw(*to_buf, local, ctx);

    ScopedDisplayClip clip(display, bounds);
    if (mode == TransitionType::FADE) {
      uint8_t alpha = static_cast<uint8_t>(std::lround(p * 255.0f));
      for (int y = 0; y < bounds.h; y++) {
        for (int x = 0; x < bounds.w; x++) {
          Color out =
              blend_color(from_buf->get_pixel(x, y), to_buf->get_pixel(x, y),
                          BlendMode::NORMAL, alpha);
          display.draw_pixel_at(bounds.x + x, bounds.y + y, out);
        }
      }
      return;
    }

    static constexpr uint8_t kBayer4x4[4][4] = {
        {0, 8, 2, 10},
        {12, 4, 14, 6},
        {3, 11, 1, 9},
        {15, 7, 13, 5},
    };
    float threshold = p * 16.0f;
    for (int y = 0; y < bounds.h; y++) {
      for (int x = 0; x < bounds.w; x++) {
        bool use_to = static_cast<float>(kBayer4x4[y & 3][x & 3]) < threshold;
        display.draw_pixel_at(
            bounds.x + x, bounds.y + y,
            use_to ? to_buf->get_pixel(x, y) : from_buf->get_pixel(x, y));
      }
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
  std::unique_ptr<ImageDisplay> from_buf_;
  std::unique_ptr<ImageDisplay> to_buf_;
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

bool SelectElement::is_active() {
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

void SelectElement::draw(display::Display& display, const display::Rect& bounds,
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
        transition_->draw(elements_[from_index], elements_[index_], display,
                          bounds, ctx);
        return;
      }
    }
  }
  elements_[index_]->draw(display, bounds, ctx);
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
// RandomElement
// ---------------------------------------------------------------------------

void RandomElement::update_state(const FrameContext& ctx) {
  SelectElement::update_state(ctx);
  if (index_ == -1 || !elements_[index_]->is_active()) {
    int prev_index = index_;
    next();
    update_new_active_child_(prev_index, ctx);
  }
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
  if (index_ == -1 || !elements_[index_]->is_active()) {
    int prev_index = index_;
    next();
    update_new_active_child_(prev_index, ctx);
  }
}

void SequenceElement::prev(std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  int count = elements_.size();
  if (count == 0) return;
  int start = index_ == -1 ? count - 1 : index_ - 1;
  for (int offset = 0; offset < count; offset++) {
    int new_index = (start - offset + count) % count;
    if (new_index != index_ && elements_[new_index]->is_active()) {
      go_to_reversed_(new_index, transition);
      return;
    }
  }
  if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1, transition);
  }
}

void SequenceElement::next(std::optional<TransitionType> transition) {
  auto guard = lock_component_();
  int count = elements_.size();
  if (count == 0) return;
  int start = index_ == -1 ? 0 : index_ + 1;
  for (int offset = 0; offset < count; offset++) {
    int new_index = (start + offset) % count;
    if (new_index != index_ && elements_[new_index]->is_active()) {
      go_to(new_index, transition);
      return;
    }
  }
  if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1, transition);
  }
}

}  // namespace esphome::elements
