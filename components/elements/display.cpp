#include "display.h"

#include <algorithm>
#include <cstring>

#include "esphome/core/log.h"

namespace esphome::elements {

static const char* const IMAGE_DISPLAY_TAG = "elements.display";

ImageDisplay::ImageDisplay(int width, int height)
    : width_(width), height_(height) {
  if (width_ <= 0 || height_ <= 0) {
    width_ = height_ = 0;
    return;
  }
  const size_t count =
      static_cast<size_t>(width_) * static_cast<size_t>(height_);
  buffer_ = allocator_.allocate(count);
  if (buffer_ == nullptr) {
    ESP_LOGE(IMAGE_DISPLAY_TAG, "Could not allocate buffer of ImageDisplay.");
    width_ = height_ = 0;
    return;
  }
  fill(display::COLOR_OFF);
}

ImageDisplay::~ImageDisplay() {
  if (buffer_ != nullptr) {
    allocator_.deallocate(
        buffer_, static_cast<size_t>(width_) * static_cast<size_t>(height_));
  }
}

void ImageDisplay::fill(Color color) {
  if (buffer_ == nullptr) return;
  const size_t count =
      static_cast<size_t>(width_) * static_cast<size_t>(height_);
  if (color.raw_32 == 0) {
    std::memset(buffer_, 0, count * sizeof(Color));
  } else {
    std::fill_n(buffer_, count, color);
  }
}

Color ImageDisplay::get_pixel(int x, int y) const {
  return 0 <= x && x < width_ && 0 <= y && y < height_
             ? buffer_[x + (y * width_)]
             : display::COLOR_OFF;
}

void ImageDisplay::draw_pixel_at(int x, int y, Color color) {
  if (this->is_point_clipped(x, y)) return;
  if (0 <= x && x < width_ && 0 <= y && y < height_) {
    buffer_[x + (y * width_)] = color;
  }
}

void ImageDisplay::draw(int x, int y, display::Display* display, Color color_on,
                        Color color_off) {
  for (int img_y = 0; img_y < height_; img_y++) {
    for (int img_x = 0; img_x < width_; img_x++) {
      display->draw_pixel_at(x + img_x, y + img_y,
                             buffer_[img_x + (img_y * width_)]);
    }
  }
}

void BlendDisplay::draw_pixel_at(int x, int y, Color color) {
  if (this->is_point_clipped(x, y)) return;
  if (0 <= x && x < target_.get_width() && 0 <= y && y < target_.get_height()) {
    Color dst = target_.get_pixel(x, y);
    target_.draw_pixel_at(x, y, blend_color(dst, color, mode_, opacity_));
    if (written_mask_ != nullptr) {
      written_mask_[x + y * target_.get_width()] = 1;
    }
  }
}

void CaptureDisplay::draw_pixel_at(int x, int y, Color color) {
  if (this->is_point_clipped(x, y) || target_.is_point_clipped(x, y)) return;
  target_.draw_pixel_at(x, y, color);
  if (rgb565_ != nullptr && 0 <= x && x < width_ && 0 <= y && y < height_) {
    rgb565_[x + y * width_] = color_to_rgb565(color);
  }
}

}  // namespace esphome::elements
