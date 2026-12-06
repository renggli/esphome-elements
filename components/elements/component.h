#pragma once

#include "esphome/components/display/display.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

#ifdef USE_WEBSERVER
#include "esphome/components/web_server_base/web_server_base.h"
#endif

namespace esphome::elements {

class Element;
struct FrameContext;

/// The ESPHome component that displays elements.
class ElementComponent : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;

  /// The target display component.
  void set_display(display::Display* display) { display_ = display; }
  display::Display* get_display() const { return display_; }

  /// The root element to be displayed.
  void set_root(Element* root) { root_ = root; }
  Element* get_root() const { return root_; }

  /// Draws the element onto the provided display.
  void draw(display::Display& display, bool read_only = false);
  /// Draws the element onto the provided display using an explicit frame
  /// context.
  void draw(display::Display& display, const FrameContext& ctx);

 protected:
  Element* root_ = nullptr;
  display::Display* display_ = nullptr;
  uint32_t last_loop_time_ = 0;
  bool has_loop_time_ = false;
  uint32_t last_draw_time_ = 0;
  bool has_draw_time_ = false;

#ifdef USE_WEBSERVER
  friend class ElementComponentHandler;
#endif
};

#ifdef USE_WEBSERVER
class ElementComponentHandler : public AsyncWebHandler {
 public:
#ifdef USE_PSRAM
  static constexpr int MAX_BMP_DIMENSION = 512;
#else
  static constexpr int MAX_BMP_DIMENSION = 128;
#endif
  static constexpr int MAX_BMP_PIXELS = MAX_BMP_DIMENSION * MAX_BMP_DIMENSION;

  ElementComponentHandler(ElementComponent* component)
      : component_(component) {}

  bool canHandle(AsyncWebServerRequest* request) const override;
  void handleRequest(AsyncWebServerRequest* request) override;

 protected:
  ElementComponent* component_;
};
#endif

}  // namespace esphome::elements
