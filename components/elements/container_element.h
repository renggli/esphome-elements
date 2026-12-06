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
  void update_state() override;

  void on_show() override;
  void on_child_complete(Element* child) override;

 protected:
  std::vector<Element*> elements_;
  std::vector<bool> completed_;
  ActiveMode active_mode_;
  CompleteMode complete_mode_ = CompleteMode::ALL;
};

/// Draws multiple elements on top of each other (all visible simultaneously).
class OverlayElement : public ContainerElement {
 public:
  OverlayElement(ElementComponent* component, Element* parent)
      : ContainerElement(component, parent, ActiveMode::ANY) {}

  const char* get_type_name() const override { return "overlay"; }

  void draw(display::Display& display) override;
};

/// Draws multiple elements evenly horizontally spaced next to each other.
class HorizontalElement : public ContainerElement {
 public:
  HorizontalElement(ElementComponent* component, Element* parent)
      : ContainerElement(component, parent, ActiveMode::ALL) {}

  const char* get_type_name() const override { return "horizontal"; }

  void draw(display::Display& display) override;
};

/// Draws multiple elements evenly vertically spaced from top to bottom.
class VerticalElement : public ContainerElement {
 public:
  VerticalElement(ElementComponent* component, Element* parent)
      : ContainerElement(component, parent, ActiveMode::ALL) {}

  const char* get_type_name() const override { return "vertical"; }

  void draw(display::Display& display) override;
};

}  // namespace esphome::elements
