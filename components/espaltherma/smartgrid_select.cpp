#include "smartgrid_select.h"

#ifdef USE_SELECT

#include "esphome/core/log.h"

namespace esphome {
namespace espaltherma {

static const char *const TAG = "espaltherma.smartgrid";

void SmartGridSelect::setup() {
  this->sg1_pin_->setup();
  this->sg2_pin_->setup();

  // Default to Free Running (both inactive)
  this->set_relay_state_(false, false);
  this->publish_state("Free Running");
}

void SmartGridSelect::dump_config() {
  ESP_LOGCONFIG(TAG, "SmartGrid Select:");
  LOG_PIN("  SG1 Pin: ", this->sg1_pin_);
  LOG_PIN("  SG2 Pin: ", this->sg2_pin_);
  ESP_LOGCONFIG(TAG, "  Active High: %s", this->active_high_ ? "YES" : "NO");
}

void SmartGridSelect::control(const std::string &value) {
  if (value == "Free Running") {
    // SG1=inactive, SG2=inactive
    this->set_relay_state_(false, false);
  } else if (value == "Forced Off") {
    // SG1=inactive, SG2=active
    this->set_relay_state_(false, true);
  } else if (value == "Recommended On") {
    // SG1=active, SG2=inactive
    this->set_relay_state_(true, false);
  } else if (value == "Forced On") {
    // SG1=active, SG2=active
    this->set_relay_state_(true, true);
  } else {
    ESP_LOGW(TAG, "Unknown SmartGrid mode: %s", value.c_str());
    return;
  }
  this->publish_state(value);
  ESP_LOGD(TAG, "SmartGrid mode set to: %s", value.c_str());
}

void SmartGridSelect::set_relay_state_(bool sg1_active, bool sg2_active) {
  bool sg1_pin = this->active_high_ ? sg1_active : !sg1_active;
  bool sg2_pin = this->active_high_ ? sg2_active : !sg2_active;
  this->sg1_pin_->digital_write(sg1_pin);
  this->sg2_pin_->digital_write(sg2_pin);
}

}  // namespace espaltherma
}  // namespace esphome

#endif  // USE_SELECT
