#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "esphome/components/display/rect.h"
#include "esphome/core/color.h"

namespace esphome::display {

inline constexpr Color COLOR_OFF = Color::BLACK;
inline constexpr Color COLOR_ON = Color::WHITE;

enum class DisplayType : uint8_t {
  DISPLAY_TYPE_BINARY = 1,
  DISPLAY_TYPE_GRAYSCALE = 2,
  DISPLAY_TYPE_COLOR = 3,
};

enum class TextAlign : uint8_t {
  NONE = 0x00,
  TOP = 0x00,
  CENTER_VERTICAL = 0x01,
  BASELINE = 0x02,
  BOTTOM = 0x04,
  LEFT = 0x00,
  CENTER_HORIZONTAL = 0x08,
  RIGHT = 0x10,
  TOP_LEFT = TOP | LEFT,
  TOP_CENTER = TOP | CENTER_HORIZONTAL,
  TOP_RIGHT = TOP | RIGHT,
  CENTER_LEFT = CENTER_VERTICAL | LEFT,
  CENTER = CENTER_VERTICAL | CENTER_HORIZONTAL,
  CENTER_RIGHT = CENTER_VERTICAL | RIGHT,
  BASELINE_LEFT = BASELINE | LEFT,
  BASELINE_CENTER = BASELINE | CENTER_HORIZONTAL,
  BASELINE_RIGHT = BASELINE | RIGHT,
  BOTTOM_LEFT = BOTTOM | LEFT,
  BOTTOM_CENTER = BOTTOM | CENTER_HORIZONTAL,
  BOTTOM_RIGHT = BOTTOM | RIGHT,
};

enum class ImageAlign : uint8_t {
  TOP = 0x00,
  CENTER_VERTICAL = 0x01,
  BOTTOM = 0x02,
  VERTICAL_ALIGNMENT = TOP | CENTER_VERTICAL | BOTTOM,
  LEFT = 0x00,
  CENTER_HORIZONTAL = 0x04,
  RIGHT = 0x08,
  HORIZONTAL_ALIGNMENT = LEFT | CENTER_HORIZONTAL | RIGHT,
  TOP_LEFT = TOP | LEFT,
  TOP_CENTER = TOP | CENTER_HORIZONTAL,
  TOP_RIGHT = TOP | RIGHT,
  CENTER_LEFT = CENTER_VERTICAL | LEFT,
  CENTER = CENTER_VERTICAL | CENTER_HORIZONTAL,
  CENTER_RIGHT = CENTER_VERTICAL | RIGHT,
  BOTTOM_LEFT = BOTTOM | LEFT,
  BOTTOM_CENTER = BOTTOM | CENTER_HORIZONTAL,
  BOTTOM_RIGHT = BOTTOM | RIGHT,
};

class Display;

using display_writer_t = std::function<void(Display&)>;

class DisplayPage {
 public:
  explicit DisplayPage(display_writer_t writer) : writer_(std::move(writer)) {}
  void show(Display& display) const {
    if (writer_) writer_(display);
  }

 private:
  display_writer_t writer_;
};

class BaseFont {
 public:
  virtual ~BaseFont() = default;
  virtual int char_width() const { return 6; }
  virtual int char_height() const { return 8; }
};

class BaseImage {
 public:
  virtual ~BaseImage() = default;
  virtual void draw(int x, int y, Display* display, Color color_on,
                    Color color_off) = 0;
  virtual int get_width_internal() const = 0;
  virtual int get_height_internal() const = 0;
  virtual int get_width() const { return get_width_internal(); }
  virtual int get_height() const { return get_height_internal(); }
};

class Display {
 public:
  virtual ~Display() = default;

  virtual DisplayType get_display_type() = 0;
  virtual void update() {}
  virtual int get_width() const { return get_width_internal_const(); }
  virtual int get_height() const { return get_height_internal_const(); }
  virtual int get_width() { return get_width_internal(); }
  virtual int get_height() { return get_height_internal(); }

  virtual void draw_pixel_at(int x, int y, Color color) = 0;

  virtual void fill(Color color) {
    for (int y = 0; y < get_height(); y++) {
      for (int x = 0; x < get_width(); x++) {
        draw_pixel_at(x, y, color);
      }
    }
  }

  virtual void clear() { fill(COLOR_OFF); }

  virtual void start_clipping(const Rect& rect) {
    Rect clipped = rect;
    if (!clipping_.empty()) {
      const Rect& prev = clipping_.back();
      if (!clipped.inside(prev)) {
        // Mirror ESPHome's Rect::shrink(): non-overlapping shrink resets to an
        // unset Rect, which disables clipping!
        clipped = Rect();
      } else {
        int16_t nx = std::max(prev.x, clipped.x);
        int16_t ny = std::max(prev.y, clipped.y);
        int16_t nx2 = std::min(prev.x2(), clipped.x2());
        int16_t ny2 = std::min(prev.y2(), clipped.y2());
        clipped = Rect(nx, ny, static_cast<int16_t>(nx2 - nx),
                       static_cast<int16_t>(ny2 - ny));
      }
    }
    clipping_.push_back(clipped);
  }

  virtual void end_clipping() {
    if (!clipping_.empty()) {
      clipping_.pop_back();
    }
  }

  bool is_clipping() const { return !clipping_.empty(); }
  Rect get_clipping() const {
    return clipping_.empty() ? Rect() : clipping_.back();
  }

  bool is_point_clipped(int x, int y) const {
    if (clipping_.empty()) return false;
    return !clipping_.back().inside(x, y);
  }

  const std::vector<Rect>& get_clipping_stack() const { return clipping_; }

  virtual void horizontal_line(int x, int y, int width,
                               Color color = COLOR_ON) {
    for (int i = 0; i < width; i++) {
      draw_pixel_at(x + i, y, color);
    }
  }

  virtual void vertical_line(int x, int y, int height, Color color = COLOR_ON) {
    for (int i = 0; i < height; i++) {
      draw_pixel_at(x, y + i, color);
    }
  }

  virtual void line(int x1, int y1, int x2, int y2, Color color = COLOR_ON) {
    int dx = std::abs(x2 - x1);
    int dy = std::abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx - dy;
    int x = x1, y = y1;
    while (true) {
      draw_pixel_at(x, y, color);
      if (x == x2 && y == y2) break;
      int e2 = 2 * err;
      if (e2 > -dy) {
        err -= dy;
        x += sx;
      }
      if (e2 < dx) {
        err += dx;
        y += sy;
      }
    }
  }

  virtual void line_at_angle(int x, int y, float angle_deg, float start_radius,
                             float end_radius, Color color = COLOR_ON) {
    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    float rad = angle_deg * kDegToRad;
    int x1 = static_cast<int>(std::lround(x + std::cos(rad) * start_radius));
    int y1 = static_cast<int>(std::lround(y + std::sin(rad) * start_radius));
    int x2 = static_cast<int>(std::lround(x + std::cos(rad) * end_radius));
    int y2 = static_cast<int>(std::lround(y + std::sin(rad) * end_radius));
    line(x1, y1, x2, y2, color);
  }

  virtual void filled_rectangle(int x1, int y1, int width, int height,
                                Color color = COLOR_ON) {
    for (int y = y1; y < y1 + height; y++) {
      for (int x = x1; x < x1 + width; x++) {
        draw_pixel_at(x, y, color);
      }
    }
  }

  virtual void image(int x, int y, BaseImage* image,
                     ImageAlign align = ImageAlign::TOP_LEFT,
                     Color color_on = COLOR_ON, Color color_off = COLOR_OFF) {
    if (image == nullptr) return;
    int w = image->get_width();
    int h = image->get_height();
    int x_align = int(align) & int(ImageAlign::HORIZONTAL_ALIGNMENT);
    if (x_align == int(ImageAlign::RIGHT)) {
      x -= w;
    } else if (x_align == int(ImageAlign::CENTER_HORIZONTAL)) {
      x -= w / 2;
    }
    int y_align = int(align) & int(ImageAlign::VERTICAL_ALIGNMENT);
    if (y_align == int(ImageAlign::BOTTOM)) {
      y -= h;
    } else if (y_align == int(ImageAlign::CENTER_VERTICAL)) {
      y -= h / 2;
    }
    image->draw(x, y, this, color_on, color_off);
  }

  virtual void get_text_bounds(int x, int y, const char* text, BaseFont* font,
                               TextAlign align, int* x1, int* y1, int* width,
                               int* height) {
    int cw = font ? font->char_width() : 6;
    int ch = font ? font->char_height() : 8;
    int len = text ? static_cast<int>(std::string_view(text).size()) : 0;
    int w = len * cw;
    int h = ch;
    int ax =
        int(align) & (int(TextAlign::LEFT) | int(TextAlign::CENTER_HORIZONTAL) |
                      int(TextAlign::RIGHT));
    int ay =
        int(align) & (int(TextAlign::TOP) | int(TextAlign::CENTER_VERTICAL) |
                      int(TextAlign::BASELINE) | int(TextAlign::BOTTOM));
    if (ax == int(TextAlign::RIGHT)) {
      x -= w;
    } else if (ax == int(TextAlign::CENTER_HORIZONTAL)) {
      x -= w / 2;
    }
    if (ay == int(TextAlign::BOTTOM) || ay == int(TextAlign::BASELINE)) {
      y -= h;
    } else if (ay == int(TextAlign::CENTER_VERTICAL)) {
      y -= h / 2;
    }
    if (x1) *x1 = x;
    if (y1) *y1 = y;
    if (width) *width = w;
    if (height) *height = h;
  }

  virtual void print(int x, int y, BaseFont* font, Color color, TextAlign align,
                     const char* text, Color background = COLOR_OFF) {
    int x1, y1, w, h;
    get_text_bounds(x, y, text, font, align, &x1, &y1, &w, &h);
    filled_rectangle(x1, y1, w, h, color);
  }

  virtual void show_page(DisplayPage* page) {
    page_.reset(page);
    show_page_calls_++;
  }

  DisplayPage* get_page() const { return page_.get(); }
  int get_show_page_calls() const { return show_page_calls_; }

 protected:
  virtual int get_width_internal() = 0;
  virtual int get_height_internal() = 0;
  virtual int get_width_internal_const() const {
    return const_cast<Display*>(this)->get_width_internal();
  }
  virtual int get_height_internal_const() const {
    return const_cast<Display*>(this)->get_height_internal();
  }

  std::vector<Rect> clipping_;
  std::unique_ptr<DisplayPage> page_;
  int show_page_calls_ = 0;
};

}  // namespace esphome::display
