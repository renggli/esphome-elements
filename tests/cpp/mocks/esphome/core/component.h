#pragma once

#include "esphome/core/log.h"

namespace esphome {

class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
};

}  // namespace esphome
