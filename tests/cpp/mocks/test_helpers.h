#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "canvas.h"
#include "element.h"
#include "esphome/components/display/display.h"
#include "font.h"

namespace esphome::elements::test {

class MockFont : public TextFont {
 public:
  struct DrawCall {
    float x = 0.0f;
    float y = 0.0f;
    std::string text;
    Color color = Color::WHITE;
    std::optional<Color> background{};
  };

  MockFont(int cw = 6, int ch = 8) : cw_(cw), ch_(ch) {}

  TextMetrics measure(std::string_view text,
                      const TextStyle& /*style*/ = {}) const override {
    return TextMetrics{
        .width = static_cast<float>(utf8_count_(text) * cw_),
        .height = static_cast<float>(ch_),
        .ascent = static_cast<float>(ch_),
        .descent = 0.0f,
        .x_offset = 0.0f,
    };
  }

  void draw(Canvas& canvas, float x, float y, std::string_view text,
            const TextStyle& style) const override {
    draw_calls.push_back(
        {x, y, std::string(text), style.fill.color, style.background});
    float w = static_cast<float>(utf8_count_(text) * cw_);
    float h = static_cast<float>(ch_);
    if (style.background.has_value()) {
      canvas.fill_rect({x, y, w, h}, *style.background);
    }
    if (w > 0.0f && h > 0.0f) {
      canvas.fill_rect({x, y, w, h}, style.fill);
    }
  }

  int char_width() const { return cw_; }
  int char_height() const { return ch_; }

  mutable std::vector<DrawCall> draw_calls;

 private:
  static size_t utf8_count_(std::string_view text) {
    size_t count = 0;
    for (unsigned char c : text) {
      if ((c & 0xC0u) != 0x80u) ++count;
    }
    return count;
  }

  int cw_;
  int ch_;
};

class TestCanvas {
 public:
  TestCanvas(int width, int height,
             Surface::Format format = Surface::Format::RGB888)
      : canvas(init_surface_(surface, width, height, format), &pool) {}

  operator Canvas&() { return canvas; }
  Canvas* operator->() { return &canvas; }

  int width() const { return surface.width(); }
  int height() const { return surface.height(); }

  Color get_pixel(int x, int y) const { return surface.get_pixel(x, y); }

  void clear() { canvas.clear(Color::BLACK); }
  void fill(Color color) { canvas.clear(color); }

  int pixel_count_in(const Rect<int>& rect) const {
    int count = 0;
    for (int y = std::max<int>(0, rect.y);
         y < std::min<int>(height(), rect.y2()); y++) {
      for (int x = std::max<int>(0, rect.x);
           x < std::min<int>(width(), rect.x2()); x++) {
        if (get_pixel(x, y) != Color::BLACK) count++;
      }
    }
    return count;
  }

  int pixel_count_in(const Rect<float>& rect) const {
    return pixel_count_in(round_out_rect_(rect));
  }

  bool has_pixels_outside(const Rect<int>& rect) const {
    for (int y = 0; y < height(); y++) {
      for (int x = 0; x < width(); x++) {
        if (!rect.contains(x, y) && get_pixel(x, y) != Color::BLACK) {
          return true;
        }
      }
    }
    return false;
  }

  bool has_pixels_outside(const Rect<float>& rect) const {
    return has_pixels_outside(round_out_rect_(rect));
  }

  Surface surface;
  SurfacePool pool;
  Canvas canvas;

 private:
  static Rect<int> round_out_rect_(const Rect<float>& rect) {
    if (rect.empty()) return {};
    const int ix0 = static_cast<int>(std::floor(rect.x));
    const int iy0 = static_cast<int>(std::floor(rect.y));
    const int ix1 = static_cast<int>(std::ceil(rect.x2()));
    const int iy1 = static_cast<int>(std::ceil(rect.y2()));
    if (ix1 <= ix0 || iy1 <= iy0) return {};
    return {.x = ix0, .y = iy0, .w = ix1 - ix0, .h = iy1 - iy0};
  }
  static Surface& init_surface_(Surface& s, int w, int h, Surface::Format f) {
    s.resize(w, h, f);
    s.clear();
    return s;
  }
};

class MockDisplay : public display::Display {
 public:
  struct PrintCall {
    int x, y;
    Color color;
    display::TextAlign align;
    std::string text;
    Color background;
  };

  struct ImageCall {
    int x, y;
    display::BaseImage* image;
    display::ImageAlign align;
  };

  struct LineCall {
    int x1, y1, x2, y2;
    Color color;
  };

  struct LineAtAngleCall {
    int x, y;
    float angle, start_radius, end_radius;
    Color color;
  };

  MockDisplay(int width, int height)
      : width_(width), height_(height), pixels_(width * height, Color::BLACK) {}

  display::DisplayType get_display_type() override {
    return display::DisplayType::DISPLAY_TYPE_COLOR;
  }

  void draw_pixel_at(int x, int y, Color color) override {
    if (is_point_clipped(x, y)) return;
    if (0 <= x && x < width_ && 0 <= y && y < height_) {
      pixels_[x + y * width_] = color;
    }
  }

  void clear() override {
    clear_calls++;
    std::fill(pixels_.begin(), pixels_.end(), Color::BLACK);
  }

  void start_clipping(const display::Rect& rect) override {
    Display::start_clipping(rect);
    clip_start_count++;
    clip_history.push_back(rect);
    max_clip_depth =
        std::max<int>(max_clip_depth, static_cast<int>(clipping_.size()));
  }

  void end_clipping() override {
    Display::end_clipping();
    clip_end_count++;
  }

  void line(int x1, int y1, int x2, int y2,
            Color color = display::COLOR_ON) override {
    line_calls.push_back({x1, y1, x2, y2, color});
    Display::line(x1, y1, x2, y2, color);
  }

  void line_at_angle(int x, int y, float angle_deg, float start_radius,
                     float end_radius,
                     Color color = display::COLOR_ON) override {
    angle_calls.push_back({x, y, angle_deg, start_radius, end_radius, color});
    Display::line_at_angle(x, y, angle_deg, start_radius, end_radius, color);
  }

  void image(int x, int y, display::BaseImage* image,
             display::ImageAlign align = display::ImageAlign::TOP_LEFT,
             Color color_on = display::COLOR_ON,
             Color color_off = display::COLOR_OFF) override {
    image_calls.push_back({x, y, image, align});
    Display::image(x, y, image, align, color_on, color_off);
  }

  void print(int x, int y, display::BaseFont* font, Color color,
             display::TextAlign align, const char* text,
             Color background = display::COLOR_OFF) override {
    print_calls.push_back({x, y, color, align, text ? text : "", background});
    Display::print(x, y, font, color, align, text, background);
  }

  Color get_pixel(int x, int y) const {
    if (0 <= x && x < width_ && 0 <= y && y < height_) {
      return pixels_[x + y * width_];
    }
    return Color::BLACK;
  }

  int pixel_count_in(const display::Rect& rect) const {
    int count = 0;
    for (int y = std::max<int>(0, rect.y);
         y < std::min<int>(height_, rect.y2()); y++) {
      for (int x = std::max<int>(0, rect.x);
           x < std::min<int>(width_, rect.x2()); x++) {
        if (get_pixel(x, y) != Color::BLACK) count++;
      }
    }
    return count;
  }

  bool has_pixels_outside(const display::Rect& rect) const {
    for (int y = 0; y < height_; y++) {
      for (int x = 0; x < width_; x++) {
        if (!rect.inside(x, y) && get_pixel(x, y) != Color::BLACK) {
          return true;
        }
      }
    }
    return false;
  }

  void clear_records() {
    std::fill(pixels_.begin(), pixels_.end(), Color::BLACK);
    print_calls.clear();
    image_calls.clear();
    line_calls.clear();
    angle_calls.clear();
    clip_history.clear();
    clip_start_count = 0;
    clip_end_count = 0;
    max_clip_depth = 0;
    clear_calls = 0;
  }

  std::vector<PrintCall> print_calls;
  std::vector<ImageCall> image_calls;
  std::vector<LineCall> line_calls;
  std::vector<LineAtAngleCall> angle_calls;
  std::vector<display::Rect> clip_history;
  int clip_start_count = 0;
  int clip_end_count = 0;
  int max_clip_depth = 0;
  int clear_calls = 0;

 protected:
  int get_width_internal() override { return width_; }
  int get_height_internal() override { return height_; }

  int width_;
  int height_;
  std::vector<Color> pixels_;
};

inline FrameContext make_ctx(uint32_t ms = 0, float dt = 0.05f,
                             bool read_only = false) {
  return FrameContext{.frame_time = ms, .dt = dt, .read_only = read_only};
}

class MockElement : public Element {
 public:
  MockElement(ElementComponent* component = nullptr, Element* parent = nullptr,
              bool active = true, bool completable = false)
      : Element(component, parent),
        active_(active),
        completable_(completable) {}

  const char* get_type_name() const override { return "mock"; }
  bool is_active_self() override { return active_; }
  bool can_complete() const override { return completable_; }

  void update_state(const FrameContext& ctx) override {
    update_state_count++;
    last_update_ctx = ctx;
  }

  void on_show() override {
    show_count++;
    Element::on_show();
  }

  void on_hide() override {
    hide_count++;
    Element::on_hide();
  }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override {
    last_draw_ctx = ctx;
    draw_bounds.push_back(bounds);
    if (draw_callback) {
      draw_callback(canvas, bounds);
    }
  }

  bool active_ = true;
  bool completable_ = false;
  int show_count = 0;
  int hide_count = 0;
  int update_state_count = 0;
  FrameContext last_update_ctx;
  FrameContext last_draw_ctx;
  std::vector<Rect<float>> draw_bounds;
  std::function<void(Canvas&, const Rect<float>&)> draw_callback;
};

}  // namespace esphome::elements::test
