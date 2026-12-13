#include "select_element.h"

#include <limits>
#include <new>

#include "transition.h"

namespace esphome::elements {

static const char* const SELECT_ELEMENT_TAG = "elements.select";

// ---------------------------------------------------------------------------
// SelectElement
// ---------------------------------------------------------------------------

void SelectElement::set_transition(TransitionType type, uint32_t duration_ms,
                                   TransitionEasing easing,
                                   bool reverse_on_prev) {
  auto guard = lock_component_();
  if (transition_ != nullptr && !in_transition_draw_) {
    const int old_from = transition_->get_from_index();
    transition_->cancel();
    if (old_from >= 0 && old_from < static_cast<int>(elements_.size()) &&
        old_from != index_) {
      elements_[old_from]->update_visibility(false);
    }
  }
  if (type == TransitionType::NONE && duration_ms == 300 &&
      easing == TransitionEasing::EASE_IN_OUT && reverse_on_prev) {
    transition_.reset();
    return;
  }
  transition_ =
      std::shared_ptr<TransitionRunner>(new (std::nothrow) TransitionRunner(
          type, duration_ms, easing, reverse_on_prev));
}

void SelectElement::add_element(Element* element) {
  if (element == nullptr) return;
  auto guard = lock_component_();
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
  if (ctx.read_only) return;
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

void SelectElement::on_hide() {
  if (reset_on_hide_ && index_ != -1) {
    index_ = -1;
    ++selection_epoch_;
  }
  Element::on_hide();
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
    if (this->visible_ && selection_epoch_ != epoch) {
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
        auto active_tr = transition_;
        struct TransitionDrawGuard {
          bool& flag;
          explicit TransitionDrawGuard(bool& f) : flag(f) { flag = true; }
          ~TransitionDrawGuard() { flag = false; }
        };
        pending_child_complete_ = false;
        {
          TransitionDrawGuard draw_guard(in_transition_draw_);
          active_tr->draw(elements_[from_index], elements_[index_], canvas,
                          bounds, ctx);
        }
        if (transition_ != active_tr && from_index != index_ &&
            (transition_ == nullptr || !transition_->is_active() ||
             transition_->get_from_index() != from_index)) {
          elements_[from_index]->update_visibility(false);
        }
        if (!ctx.read_only && pending_child_complete_ && this->visible_ &&
            auto_advance_) {
          pending_child_complete_ = false;
          next();
        }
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
    if (in_transition_draw_) {
      pending_child_complete_ = true;
      return;
    }
    next();
  }
}

int SelectElement::index_of(const Element* element) const {
  if (element == nullptr) return -1;
  auto guard = lock_component_();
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
        transition_ = std::shared_ptr<TransitionRunner>(
            new (std::nothrow)
                TransitionRunner(TransitionType::NONE, 300,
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
      if (selection_epoch_ == epoch && index_ == target_index) {
        on_change(target_index, target_index);
      }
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
  if (ctx.read_only) return;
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

void RandomElement::on_hide() {
  if (reset_on_hide_ && index_ != -1) {
    update_history_();
  }
  SelectElement::on_hide();
}

void RandomElement::update_state(const FrameContext& ctx) {
  if (ctx.read_only) return;
  SelectElement::update_state(ctx);
  advance_if_inactive_(ctx);
}

void RandomElement::update_history_() {
  if (index_ != -1 && (history_.empty() || history_.back() != index_)) {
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
      if (index != index_) update_history_();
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
  if (ctx.read_only) return;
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
