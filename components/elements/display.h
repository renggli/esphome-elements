#pragma once

#include <cstdint>

#include "color.h"
#include "esphome/components/display/display.h"
#include "esphome/core/helpers.h"

namespace esphome::elements {

/// An image that is backed by a display buffer.
class ImageDisplay : public display::BaseImage, public display::Display {
 public:
  ImageDisplay(int width, int height);
  ~ImageDisplay();

  display::DisplayType get_display_type() override {
    return display::DisplayType::DISPLAY_TYPE_COLOR;
  }
  int get_width() const override { return width_; };
  int get_height() const override { return height_; }
  bool is_valid() const { return buffer_ != nullptr; }

  Color HOT get_pixel(int x, int y) const;
  void HOT draw_pixel_at(int x, int y, Color color) override;

  void draw(int x, int y, Display* display, Color color_on,
            Color color_off) override;

 protected:
  int width_, height_;
  RAMAllocator<Color> allocator_;
  Color* buffer_ = nullptr;

  void update() override {}

  int get_width_internal() override { return width_; }
  int get_height_internal() override { return height_; }
};

/// Stack-allocated display proxy that blends drawn pixels onto `target`.
class BlendDisplay : public display::Display {
 public:
  BlendDisplay(ImageDisplay& target, BlendMode mode, uint8_t opacity)
      : target_(target), mode_(mode), opacity_(opacity) {}

  display::DisplayType get_display_type() override {
    return display::DisplayType::DISPLAY_TYPE_COLOR;
  }
  void HOT draw_pixel_at(int x, int y, Color color) override;

 protected:
  ImageDisplay& target_;
  BlendMode mode_;
  uint8_t opacity_;

  void update() override {}
  int get_width_internal() override { return target_.get_width(); }
  int get_height_internal() override { return target_.get_height(); }
};

/// Clips drawing on `display` to `bounds` for the lifetime of this object,
/// skipping clipping when `bounds` already covers the full display.
class ScopedDisplayClip {
 public:
  ScopedDisplayClip(display::Display& display, const display::Rect& bounds)
      : display_(display),
        active_(bounds.x != 0 || bounds.y != 0 ||
                bounds.w < display.get_width() ||
                bounds.h < display.get_height()) {
    if (active_) {
      display_.start_clipping(bounds);
    }
  }
  ~ScopedDisplayClip() {
    if (active_) {
      display_.end_clipping();
    }
  }

 protected:
  display::Display& display_;
  bool active_;
};

}  // namespace esphome::elements
