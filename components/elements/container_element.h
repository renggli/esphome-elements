#pragma once

#include <vector>

#include "element.h"

namespace esphome::elements {

/// Strategy to infer the activeness of a container from its children.
enum class ActiveMode : std::uint8_t {
  /// The container is always active.
  ALWAYS,
  /// The container is active if any of its children are.
  ANY,
  /// The container is active if all of its children are.
  ALL,
  /// The container is never active.
  NEVER,
};

/// Strategy to infer the completion of a container from its children.
enum class CompleteMode : std::uint8_t {
  /// The container completes once all active completable children complete.
  ALL,
  /// The container completes when any active child completes.
  ANY,
  /// The container never completes from its children.
  NEVER,
};

/// Element that holds a list of child elements. Subclasses decide how many
/// are drawn and which ones are considered visible.
class ContainerElement : public Element {
 public:
  ContainerElement(ElementComponent* component, Element* parent,
                   ActiveMode active_mode)
      : Element(component, parent), active_mode_(active_mode) {}

  void set_active_mode(ActiveMode active_mode) {
    set_locked_(active_mode_, active_mode);
  }
  ActiveMode get_active_mode() const { return get_locked_(active_mode_); }

  void set_complete_mode(CompleteMode complete_mode) {
    set_locked_(complete_mode_, complete_mode);
  }
  CompleteMode get_complete_mode() const { return get_locked_(complete_mode_); }

  virtual void add_element(Element* element);

  void dump_config(int level) override;

  bool is_active_self() override;
  bool can_complete() const override;

  void update_visibility(bool now_visible) override;
  void update_state(const FrameContext& ctx) override;

  void on_show() override;
  void on_child_complete(Element* child) override;

 protected:
  std::vector<Element*> elements_;
  std::vector<bool> completed_;
  ActiveMode active_mode_;
  CompleteMode complete_mode_ = CompleteMode::ALL;
};

/// Per-child compositing and placement options for overlay containers.
struct OverlayItem {
  BlendMode blend_mode = BlendMode::NORMAL;
  float alpha = 1.0f;
  int width = 0;
  int height = 0;
  Anchor anchor{};
  Align align = Align::TOP_LEFT;
  bool has_placement = false;
};

/// Draws multiple elements on top of each other (all visible simultaneously).
class OverlayElement : public ContainerElement {
 public:
  OverlayElement(ElementComponent* component, Element* parent)
      : ContainerElement(component, parent, ActiveMode::ANY) {}

  const char* get_type_name() const override { return "overlay"; }

  using ContainerElement::add_element;
  void add_element(Element* element, OverlayItem item);

  /// Update compositing options for a child layer at runtime.
  void set_item(size_t index, OverlayItem item);
  /// Update the blend mode for a child layer, preserving its alpha.
  void set_blend_mode(size_t index, BlendMode mode);
  /// Update the alpha [0.0, 1.0] for a child layer, preserving its blend mode.
  void set_alpha(size_t index, float alpha);
  /// Return the normalized alpha [0.0, 1.0] of a child layer.
  float get_alpha(size_t index) const;
  /// Dynamic alpha binding for a child layer (clamped to [0.0, 1.0]).
  LockedRef<FloatBinding> alpha_binding(size_t index);

  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void set_item_locked_(size_t index, OverlayItem item);
  void update_alpha_bindings_(float dt, uint32_t frame_time);

  std::vector<OverlayItem> items_;
  std::vector<std::unique_ptr<FloatBinding>> alpha_bindings_;
  uint32_t alpha_updated_frame_ = 0;
  bool has_alpha_updated_frame_ = false;
};

/// Main axis direction for flex containers.
enum class FlexDirection : std::uint8_t {
  ROW,
  COLUMN,
};

/// Main-axis alignment for leftover space in flex containers.
enum class JustifyContent : std::uint8_t {
  START,
  CENTER,
  END,
  SPACE_BETWEEN,
  SPACE_AROUND,
  SPACE_EVENLY,
};

/// Per-child layout parameters for flex containers.
struct FlexItem {
  float grow = 1.0f;
  float shrink = 1.0f;
  int basis = 0;
};

/// Draws multiple elements along a row or column using CSS-like flex layout.
class FlexElement : public ContainerElement {
 public:
  FlexElement(ElementComponent* component, Element* parent)
      : ContainerElement(component, parent, ActiveMode::ALL) {}

  const char* get_type_name() const override { return "flex"; }

  void set_direction(FlexDirection direction) {
    set_locked_(direction_, direction);
  }
  void set_justify_content(JustifyContent justify_content) {
    set_locked_(justify_content_, justify_content);
  }
  void set_gap(int gap) { set_locked_(gap_, std::max(0, gap)); }
  void set_collapse_inactive(bool collapse_inactive) {
    set_locked_(collapse_inactive_, collapse_inactive);
  }

  void add_element(Element* element) override {
    add_element(element, FlexItem{});
  }
  void add_element(Element* element, FlexItem item);

  void update_visibility(bool now_visible) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  std::vector<FlexItem> items_;
  FlexDirection direction_ = FlexDirection::ROW;
  JustifyContent justify_content_ = JustifyContent::START;
  int gap_ = 0;
  bool collapse_inactive_ = true;
};

}  // namespace esphome::elements
