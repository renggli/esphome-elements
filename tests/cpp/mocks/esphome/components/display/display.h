#pragma once

#include <functional>
#include <memory>
#include <utility>

#include "esphome/core/color.h"

namespace esphome::display {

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

class Display {
 public:
  virtual ~Display() = default;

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

  virtual void clear() { fill(Color::BLACK); }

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

  std::unique_ptr<DisplayPage> page_;
  int show_page_calls_ = 0;
};

}  // namespace esphome::display
