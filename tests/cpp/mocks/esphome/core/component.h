#pragma once

#include "esphome/core/log.h"

namespace esphome {

class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}

  void disable_loop() { loop_enabled_ = false; }
  void enable_loop() { loop_enabled_ = true; }
  bool is_loop_enabled() const { return loop_enabled_; }

 protected:
  bool loop_enabled_{true};
};

}  // namespace esphome
