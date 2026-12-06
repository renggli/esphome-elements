#include "select_element.h"

#include <limits>

namespace esphome::elements {

static const char* const SELECT_ELEMENT_TAG = "elements.select";

// ---------------------------------------------------------------------------
// SelectElement
// ---------------------------------------------------------------------------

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

void SelectElement::update_state() {
  Element::update_state();
  for (Element* element : elements_) {
    element->update_state();
  }
}

void SelectElement::update_visibility(bool now_visible) {
  Element::update_visibility(now_visible);
  for (int i = 0; i < (int)elements_.size(); i++) {
    elements_[i]->update_visibility(this->visible_ && (i == index_));
  }
}

void SelectElement::draw(display::Display& display,
                         const display::Rect& bounds) {
  if (index_ != -1) {
    elements_[index_]->draw(display, bounds);
  }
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

void SelectElement::go_to(int index) {
  if (index < -1 || index >= static_cast<int>(elements_.size())) {
    return;
  }
  if (index != index_) {
    int from = index_;
    index_ = index;
    on_change(from, index);
  } else if (index_ >= 0 && index_ < static_cast<int>(elements_.size())) {
    elements_[index_]->update_visibility(false);
    elements_[index_]->update_visibility(this->visible_);
    on_change(index_, index_);
  }
}

void SelectElement::go_to(const Element* element) {
  int index = index_of(element);
  if (index >= 0) {
    go_to(index);
  }
}

void SelectElement::on_change(int from_index, int to_index) {
  ESP_LOGI(SELECT_ELEMENT_TAG, "Triggering `on_change` for %s (%p): %i → %i",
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
  return index_ >= 0 && index_ < static_cast<int>(elements_.size()) &&
         elements_[index_]->can_complete();
}

void PriorityElement::update_state() {
  SelectElement::update_state();
  go_to(find_active_index_());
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

void RandomElement::update_state() {
  SelectElement::update_state();
  if (index_ == -1 || !elements_[index_]->is_active()) {
    next();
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

void RandomElement::prev() {
  while (!history_.empty()) {
    int index = history_.back();
    history_.pop_back();
    if (elements_[index]->is_active()) {
      go_to(index);
      return;
    }
  }
}

void RandomElement::push(int index) {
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

void RandomElement::clear_queue() { queue_.clear(); }

void RandomElement::next() {
  while (!queue_.empty()) {
    int index = queue_.front();
    queue_.pop_front();
    if (index >= 0 && index < (int)elements_.size() &&
        elements_[index]->is_active()) {
      update_history_();
      go_to(index);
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
    go_to(index);
  } else if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1);
  }
}

// ---------------------------------------------------------------------------
// SequenceElement
// ---------------------------------------------------------------------------

void SequenceElement::update_state() {
  SelectElement::update_state();
  if (index_ == -1 || !elements_[index_]->is_active()) {
    next();
  }
}

void SequenceElement::prev() {
  int count = elements_.size();
  if (count == 0) return;
  int start = index_ == -1 ? count - 1 : index_ - 1;
  for (int offset = 0; offset < count; offset++) {
    int new_index = (start - offset + count) % count;
    if (new_index != index_ && elements_[new_index]->is_active()) {
      go_to(new_index);
      return;
    }
  }
  if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1);
  }
}

void SequenceElement::next() {
  int count = elements_.size();
  if (count == 0) return;
  int start = index_ == -1 ? 0 : index_ + 1;
  for (int offset = 0; offset < count; offset++) {
    int new_index = (start + offset) % count;
    if (new_index != index_ && elements_[new_index]->is_active()) {
      go_to(new_index);
      return;
    }
  }
  if (index_ != -1 && !elements_[index_]->is_active()) {
    go_to(-1);
  }
}

}  // namespace esphome::elements
