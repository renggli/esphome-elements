#pragma once

#include <vector>

#include "esphome/core/color.h"

namespace esphome::image {

class Image {
 public:
  Image(int width, int height)
      : width_(width), height_(height), pixels_(width * height, Color::BLACK) {}

  int get_width() const { return width_; }
  int get_height() const { return height_; }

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

  mutable int pixel_reads = 0;

 protected:
  int width_;
  int height_;
  bool has_transparency_ = true;
  std::vector<Color> pixels_;
};

}  // namespace esphome::image
