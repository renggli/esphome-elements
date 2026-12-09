#pragma once

#include <vector>

#include "esphome/components/display/display.h"
#include "esphome/core/color.h"

namespace esphome::image {

class Image : public display::BaseImage {
 public:
  Image(int width, int height)
      : width_(width), height_(height), pixels_(width * height, Color::BLACK) {}

  void set_pixel(int x, int y, Color color) {
    if (color.w == 0 && (color.r != 0 || color.g != 0 || color.b != 0)) {
      color.w = 0xFF;
    }
    set_pixel_raw(x, y, color);
  }

  void set_pixel_raw(int x, int y, Color color) {
    if (0 <= x && x < width_ && 0 <= y && y < height_) {
      pixels_[x + y * width_] = color;
    }
  }

  void set_has_transparency(bool value) { has_transparency_ = value; }
  bool has_transparency() const { return has_transparency_; }

  Color get_pixel(int x, int y) const {
    pixel_reads++;
    if (0 <= x && x < width_ && 0 <= y && y < height_) {
      return pixels_[x + y * width_];
    }
    return Color::BLACK;
  }

  void draw(int x, int y, display::Display* display, Color /*color_on*/,
            Color /*color_off*/) override {
    for (int iy = 0; iy < height_; iy++) {
      for (int ix = 0; ix < width_; ix++) {
        Color c = get_pixel(ix, iy);
        if (!has_transparency_ || c.w >= 0x80) {
          display->draw_pixel_at(x + ix, y + iy, Color(c.r, c.g, c.b, 0));
        }
      }
    }
  }

  mutable int pixel_reads = 0;

 protected:
  int get_width_internal() const override { return width_; }
  int get_height_internal() const override { return height_; }

  int width_;
  int height_;
  bool has_transparency_ = true;
  std::vector<Color> pixels_;
};

}  // namespace esphome::image
