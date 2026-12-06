#pragma once

#include <memory>
#include <vector>

#include "color.h"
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

  void set_active_mode(ActiveMode active_mode) { active_mode_ = active_mode; }
  ActiveMode get_active_mode() { return active_mode_; }

  void set_complete_mode(CompleteMode complete_mode) {
    complete_mode_ = complete_mode;
  }
  CompleteMode get_complete_mode() const { return complete_mode_; }

  void add_element(Element* element);

  void dump_config(int level) override;

  bool is_active() override;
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

/// Per-child compositing options for overlay containers.
struct OverlayItem {
  BlendMode blend_mode = BlendMode::NORMAL;
  uint8_t opacity = 255;
};

/// Abstract helper allocated lazily by OverlayElement only when layer blending
/// or partial opacity is configured.
class OverlayBlender {
 public:
  virtual ~OverlayBlender() = default;
  virtual void set_item(size_t index, OverlayItem item) = 0;
  virtual OverlayItem get_item(size_t index) const = 0;
  virtual void draw(const std::vector<Element*>& elements,
                    display::Display& display, const display::Rect& bounds,
                    const FrameContext& ctx) = 0;
  virtual void on_hide() = 0;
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
  /// Update the blend mode for a child layer, preserving its opacity.
  void set_blend_mode(size_t index, BlendMode mode);
  /// Update the opacity [0.0, 1.0] for a child layer, preserving its blend
  /// mode.
  void set_opacity(size_t index, float opacity);
  /// Return the normalized opacity [0.0, 1.0] of a child layer.
  float get_opacity(size_t index) const;

  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;

 protected:
  std::unique_ptr<OverlayBlender> blender_;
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

  void set_direction(FlexDirection direction) { direction_ = direction; }
  void set_justify_content(JustifyContent justify_content) {
    justify_content_ = justify_content;
  }
  void set_gap(int gap) { gap_ = gap; }
  void set_collapse_inactive(bool collapse_inactive) {
    collapse_inactive_ = collapse_inactive;
  }

  void add_element(Element* element, FlexItem item = {});

  void update_visibility(bool now_visible) override;
  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;

 protected:
  std::vector<FlexItem> items_;
  std::vector<bool> active_;
  FlexDirection direction_ = FlexDirection::ROW;
  JustifyContent justify_content_ = JustifyContent::START;
  int gap_ = 0;
  bool collapse_inactive_ = true;
};

}  // namespace esphome::elements
