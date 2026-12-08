#pragma once

#include <algorithm>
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
  void fill(Color color) override;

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
  BlendDisplay(ImageDisplay& target, BlendMode mode, uint8_t opacity,
               uint8_t* written_mask = nullptr)
      : target_(target),
        mode_(mode),
        opacity_(opacity),
        written_mask_(written_mask) {}

  display::DisplayType get_display_type() override {
    return display::DisplayType::DISPLAY_TYPE_COLOR;
  }
  void HOT draw_pixel_at(int x, int y, Color color) override;

 protected:
  ImageDisplay& target_;
  BlendMode mode_;
  uint8_t opacity_;
  uint8_t* written_mask_;

  void update() override {}
  int get_width_internal() override { return target_.get_width(); }
  int get_height_internal() override { return target_.get_height(); }
};

/// Converts an 8-bit Color to little-endian RGB565.
inline uint16_t color_to_rgb565(Color color) {
  return static_cast<uint16_t>(((color.r & 0xF8) << 8) |
                               ((color.g & 0xFC) << 3) | (color.b >> 3));
}

/// Stack-allocated display proxy that forwards pixel writes to `target` while
/// capturing an RGB565 frame buffer in a single pass.
class CaptureDisplay : public display::Display {
 public:
  CaptureDisplay(display::Display& target, uint16_t* rgb565, int width,
                 int height)
      : target_(target), rgb565_(rgb565), width_(width), height_(height) {}

  display::DisplayType get_display_type() override {
    return target_.get_display_type();
  }
  void HOT draw_pixel_at(int x, int y, Color color) override;

 protected:
  display::Display& target_;
  uint16_t* rgb565_;
  int width_;
  int height_;

  void update() override {}
  int get_width_internal() override { return width_; }
  int get_height_internal() override { return height_; }
};

/// Clips drawing on `display` to `bounds` for the lifetime of this object,
/// intersecting with any active parent clip rectangle safely and skipping
/// redundant clip calls when `bounds` already covers the active viewport.
class ScopedDisplayClip {
 public:
  ScopedDisplayClip(display::Display& display, const display::Rect& bounds)
      : display_(display), active_(false), empty_(false) {
    if (display.is_clipping()) {
      const display::Rect parent = display.get_clipping();
      const int nx = std::max<int>(parent.x, bounds.x);
      const int ny = std::max<int>(parent.y, bounds.y);
      const int nx2 = std::min<int>(parent.x2(), bounds.x2());
      const int ny2 = std::min<int>(parent.y2(), bounds.y2());
      if (nx2 <= nx || ny2 <= ny) {
        empty_ = true;
        active_ = true;
        // Anchor the zero-sized clip inside `parent` so ESPHome's
        // `Rect::shrink` keeps `is_set() == true` and drops every pixel.
        display_.start_clipping(display::Rect(parent.x, parent.y, 0, 0));
      } else if (nx != parent.x || ny != parent.y || nx2 != parent.x2() ||
                 ny2 != parent.y2()) {
        active_ = true;
        display_.start_clipping(display::Rect(
            static_cast<int16_t>(nx), static_cast<int16_t>(ny),
            static_cast<int16_t>(nx2 - nx), static_cast<int16_t>(ny2 - ny)));
      }
    } else if (bounds.w <= 0 || bounds.h <= 0) {
      empty_ = true;
      active_ = true;
      display_.start_clipping(display::Rect(0, 0, 0, 0));
    } else if (bounds.x != 0 || bounds.y != 0 ||
               bounds.w < display.get_width() ||
               bounds.h < display.get_height()) {
      active_ = true;
      display_.start_clipping(bounds);
    }
  }
  ~ScopedDisplayClip() {
    if (active_) {
      display_.end_clipping();
    }
  }

  bool is_empty() const { return empty_; }

 protected:
  display::Display& display_;
  bool active_;
  bool empty_;
};

}  // namespace esphome::elements
