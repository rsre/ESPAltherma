#include "safety_relay_switch.h"

#ifdef USE_SWITCH

#include "esphome/core/log.h"

namespace esphome {
namespace espaltherma {

static const char *const TAG = "espaltherma.safety_relay";

void SafetyRelaySwitch::setup() {
  this->pin_->setup();
  // Default to inactive (safety off)
  bool pin_state = this->active_high_ ? false : true;
  this->pin_->digital_write(pin_state);
  this->publish_state(false);
}

void SafetyRelaySwitch::dump_config() {
  ESP_LOGCONFIG(TAG, "Safety Relay Switch:");
  LOG_PIN("  Pin: ", this->pin_);
  ESP_LOGCONFIG(TAG, "  Active High: %s", this->active_high_ ? "YES" : "NO");
}

void SafetyRelaySwitch::write_state(bool state) {
  bool pin_state = this->active_high_ ? state : !state;
  this->pin_->digital_write(pin_state);
  this->publish_state(state);
  ESP_LOGD(TAG, "Safety relay turned %s", state ? "ON" : "OFF");
}

}  // namespace espaltherma
}  // namespace esphome

#endif  // USE_SWITCH
