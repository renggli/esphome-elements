#include "element.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "esphome/core/log.h"

namespace esphome::elements {

static const char* const ELEMENT_TAG = "elements.element";

void Element::dump_config(int level) {
  dump_config(level, "- type: %s (%p)", get_type_name(), this);
}

void Element::dump_config(int level, const char* format, ...) {
  va_list arg;
  va_start(arg, format);
  char buffer[256];
  int ret = vsnprintf(buffer, sizeof(buffer), format, arg);
  if (ret > 0) {
    const int safe_level = std::clamp(level, 0, 64);
    ESP_LOGCONFIG(ELEMENT_TAG, "%*s%s", 2 * safe_level, "", buffer);
  }
  va_end(arg);
}

void Element::on_show() {
  ESP_LOGD(ELEMENT_TAG, "Triggering `on_show` for %s (%p)", get_type_name(),
           this);
  on_show_callbacks_.call(this);
}

void Element::on_hide() {
  ESP_LOGD(ELEMENT_TAG, "Triggering `on_hide` for %s (%p)", get_type_name(),
           this);
  on_hide_callbacks_.call(this);
}

void Element::on_complete() {
  ESP_LOGD(ELEMENT_TAG, "Triggering `on_complete` for %s (%p)", get_type_name(),
           this);
  on_complete_callbacks_.call(this);
  if (parent_ != nullptr) {
    parent_->on_child_complete(this);
  }
}

void Element::update_visibility(bool now_visible) {
  if (!visible_ && now_visible) {
    visible_ = true;
    on_show();
  } else if (visible_ && !now_visible) {
    visible_ = false;
    on_hide();
  }
}

}  // namespace esphome::elements
