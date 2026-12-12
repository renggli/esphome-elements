#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <vector>

#include "element.h"

namespace esphome::elements {

/// Visual transition used when SelectElement switches between screens.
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

/// Easing curve applied to SelectElement transition progress.
enum class TransitionEasing : std::uint8_t {
  LINEAR,
  EASE_IN,
  EASE_OUT,
  EASE_IN_OUT,
  EASE_IN_OUT_CUBIC,
  EASE_OUT_BACK,
};

/// Abstract helper allocated lazily by SelectElement only when a transition
/// other than NONE is configured.
class SelectTransition {
 public:
  virtual ~SelectTransition() = default;
  virtual void start(
      int from_index, bool reversed,
      std::optional<TransitionType> type_override = std::nullopt) = 0;
  virtual void cancel() = 0;
  virtual void update(uint32_t now) = 0;
  virtual int get_from_index() const = 0;
  virtual bool is_active() const = 0;
  virtual void draw(Element* from, Element* to, Canvas& canvas,
                    const Rect<float>& bounds, const FrameContext& ctx) = 0;
};

/// Base class for containers that display one active child at a time.
class SelectElement : public Element {
 public:
  SelectElement(ElementComponent* component, Element* parent)
      : Element(component, parent) {}

  void dump_config(int level) override;

  void add_element(Element* element);

  bool is_active_self() override;
  void update_state(const FrameContext& ctx) override;
  void update_visibility(bool now_visible) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  void on_child_complete(Element* child) override;

  void set_auto_advance(bool auto_advance) { auto_advance_ = auto_advance; }
  void set_transition(TransitionType type, uint32_t duration_ms = 300,
                      TransitionEasing easing = TransitionEasing::EASE_IN_OUT,
                      bool reverse_on_prev = true);

  /// Return the index of an element, or -1 if not found.
  int index_of(const Element* element) const;

  /// Go to an element with a specific index.
  void go_to(int index,
             std::optional<TransitionType> transition = std::nullopt);

  /// Go to a specific element.
  void go_to(const Element* element,
             std::optional<TransitionType> transition = std::nullopt);

  /// Advance to the previous active child.
  virtual void prev(
      std::optional<TransitionType> transition = std::nullopt) = 0;

  /// Advance to the next active child.
  virtual void next(
      std::optional<TransitionType> transition = std::nullopt) = 0;

  /// Register a callback for when the selection changes.
  /// Receives (from_index, from_element, to_index, to_element).
  /// Not fired during initial setup (when there is no previous selection).
  void add_on_change_callback(
      std::function<void(SelectElement*, int, int)>&& callback) {
    on_change_callbacks_.add(std::move(callback));
  }

  /// Called when the selection transitions from one child to another.
  void on_change(int from_index, int to_index);

 protected:
  void go_to_reversed_(int index,
                       std::optional<TransitionType> transition = std::nullopt);
  void update_new_active_child_(int prev_index, const FrameContext& ctx);
  void advance_if_inactive_(const FrameContext& ctx);

  std::vector<Element*> elements_;
  int index_ = -1;
  uint32_t selection_epoch_ = 0;
  bool auto_advance_ = true;
  bool next_transition_reversed_ = false;
  std::unique_ptr<SelectTransition> transition_;
  LazyCallbackManager<void(SelectElement*, int, int)> on_change_callbacks_;
};

class SelectElementChangeTrigger : public Trigger<SelectElement&, int, int> {
 public:
  explicit SelectElementChangeTrigger(SelectElement* parent) {
    parent->add_on_change_callback(
        [this](SelectElement* element, int from_index, int to_index) {
          trigger(*element, from_index, to_index);
        });
  }
};

template <typename... Ts>
class SelectNextAction : public Action<Ts...> {
 public:
  SelectNextAction(SelectElement* element) : element_(element) {}
  void set_transition(TransitionType transition) { transition_ = transition; }
  void play(const Ts&... x) override { element_->next(transition_); }

 protected:
  SelectElement* element_;
  std::optional<TransitionType> transition_;
};

template <typename... Ts>
class SelectPrevAction : public Action<Ts...> {
 public:
  SelectPrevAction(SelectElement* element) : element_(element) {}
  void set_transition(TransitionType transition) { transition_ = transition; }
  void play(const Ts&... x) override { element_->prev(transition_); }

 protected:
  SelectElement* element_;
  std::optional<TransitionType> transition_;
};

template <typename... Ts>
class SelectGoToAction : public Action<Ts...> {
 public:
  SelectGoToAction(SelectElement* element) : element_(element) {}
  TEMPLATABLE_VALUE(int, index)
  void set_element(Element* element) { target_element_ = element; }
  void set_transition(TransitionType transition) { transition_ = transition; }

  void play(const Ts&... x) override {
    if (target_element_ != nullptr) {
      element_->go_to(target_element_, transition_);
    } else if (this->index_.has_value()) {
      element_->go_to(this->index_.value(x...), transition_);
    }
  }

 protected:
  SelectElement* element_;
  Element* target_element_{nullptr};
  std::optional<TransitionType> transition_;
};

// ---------------------------------------------------------------------------
// PriorityElement
// ---------------------------------------------------------------------------

/// Draws the first active child element. Automatically updates on each frame.
class PriorityElement : public SelectElement {
 public:
  PriorityElement(ElementComponent* component, Element* parent)
      : SelectElement(component, parent) {}

  const char* get_type_name() const override { return "priority"; }

  bool can_complete() const override;
  void update_state(const FrameContext& ctx) override;
  void on_child_complete(Element* child) override;

  void prev(std::optional<TransitionType> transition = std::nullopt) override {}
  void next(std::optional<TransitionType> transition = std::nullopt) override {}

 protected:
  int find_active_index_() const;
};

// ---------------------------------------------------------------------------
// RandomElement
// ---------------------------------------------------------------------------

/// Displays one child at a time, chosen randomly. Advances via next() / prev().
class RandomElement : public SelectElement {
 public:
  RandomElement(ElementComponent* component, Element* parent)
      : SelectElement(component, parent) {}

  const char* get_type_name() const override { return "random"; }

  void update_state(const FrameContext& ctx) override;

  void prev(std::optional<TransitionType> transition = std::nullopt) override;
  void next(std::optional<TransitionType> transition = std::nullopt) override;

  void push(int index);
  void push(Element* element);
  void clear_queue();
  bool has_queue() const { return !queue_.empty(); }
  size_t queue_size() const { return queue_.size(); }

 protected:
  std::deque<int> history_;
  std::deque<int> queue_;

  void update_history_();
};

template <typename... Ts>
class RandomPushAction : public Action<Ts...> {
 public:
  RandomPushAction(RandomElement* element) : element_(element) {}
  void set_clear(bool clear) { clear_ = clear; }
  void set_advance(bool advance) { advance_ = advance; }
  void set_transition(TransitionType transition) { transition_ = transition; }
  void set_elements(const std::vector<Element*>& elements) {
    elements_ = elements;
  }
  void add_element(Element* element) { elements_.push_back(element); }

  void play(const Ts&... x) override {
    if (clear_) {
      element_->clear_queue();
    }
    for (Element* elem : elements_) {
      element_->push(elem);
    }
    if (advance_) {
      element_->next(transition_);
    }
  }

 protected:
  RandomElement* element_;
  bool clear_{false};
  bool advance_{false};
  std::optional<TransitionType> transition_;
  std::vector<Element*> elements_;
};

template <typename... Ts>
class RandomClearQueueAction : public Action<Ts...> {
 public:
  RandomClearQueueAction(RandomElement* element) : element_(element) {}

  void play(const Ts&... x) override { element_->clear_queue(); }

 protected:
  RandomElement* element_;
};

// ---------------------------------------------------------------------------
// SequenceElement
// ---------------------------------------------------------------------------

/// Displays one child at a time in sequence. Advances via next() / prev().
class SequenceElement : public SelectElement {
 public:
  SequenceElement(ElementComponent* component, Element* parent)
      : SelectElement(component, parent) {}

  const char* get_type_name() const override { return "sequence"; }

  void update_state(const FrameContext& ctx) override;

  void prev(std::optional<TransitionType> transition = std::nullopt) override;
  void next(std::optional<TransitionType> transition = std::nullopt) override;

 protected:
  void step_(int delta, bool reversed,
             std::optional<TransitionType> transition);
};

}  // namespace esphome::elements
