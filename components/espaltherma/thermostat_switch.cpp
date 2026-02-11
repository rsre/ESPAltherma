#include "thermostat_switch.h"

#ifdef USE_SWITCH

#include "esphome/core/log.h"

namespace esphome {
namespace espaltherma {

static const char *const TAG = "espaltherma.thermostat";

void ThermostatSwitch::setup() {
  this->pin_->setup();
  this->pin_->digital_write(this->active_high_ ? false : true);  // default off

  bool initial_state = false;
  this->pref_ = global_preferences->make_preference<bool>(this->get_object_id_hash());
  if (this->pref_.load(&initial_state)) {
    ESP_LOGI(TAG, "Restoring thermostat state: %s", initial_state ? "ON" : "OFF");
    this->write_state(initial_state);
  } else {
    ESP_LOGI(TAG, "No saved thermostat state, defaulting to OFF");
    this->write_state(false);
  }
}

void ThermostatSwitch::dump_config() {
  ESP_LOGCONFIG(TAG, "Thermostat Switch:");
  LOG_PIN("  Pin: ", this->pin_);
  ESP_LOGCONFIG(TAG, "  Active High: %s", this->active_high_ ? "YES" : "NO");
}

void ThermostatSwitch::write_state(bool state) {
  bool pin_state = this->active_high_ ? state : !state;
  this->pin_->digital_write(pin_state);
  this->publish_state(state);
  this->pref_.save(&state);
  ESP_LOGD(TAG, "Thermostat turned %s", state ? "ON" : "OFF");
}

}  // namespace espaltherma
}  // namespace esphome

#endif  // USE_SWITCH
