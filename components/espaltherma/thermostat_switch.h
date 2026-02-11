#pragma once

#include "esphome/core/defines.h"
#ifdef USE_SWITCH

#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/switch/switch.h"
#include "esphome/core/hal.h"

namespace esphome {
namespace espaltherma {

class ThermostatSwitch : public switch_::Switch, public Component {
 public:
  void setup() override;
  void dump_config() override;

  void set_pin(InternalGPIOPin *pin) { this->pin_ = pin; }
  void set_active_high(bool active_high) { this->active_high_ = active_high; }

 protected:
  void write_state(bool state) override;

  InternalGPIOPin *pin_{nullptr};
  bool active_high_{true};
  ESPPreferenceObject pref_;
};

}  // namespace espaltherma
}  // namespace esphome

#endif  // USE_SWITCH
