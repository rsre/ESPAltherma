#pragma once

#include "esphome/core/defines.h"
#ifdef USE_SELECT

#include "esphome/core/component.h"
#include "esphome/components/select/select.h"
#include "esphome/core/hal.h"

namespace esphome {
namespace espaltherma {

class SmartGridSelect : public select::Select, public Component {
 public:
  void setup() override;
  void dump_config() override;

  void set_sg1_pin(InternalGPIOPin *pin) { this->sg1_pin_ = pin; }
  void set_sg2_pin(InternalGPIOPin *pin) { this->sg2_pin_ = pin; }
  void set_active_high(bool active_high) { this->active_high_ = active_high; }

 protected:
  void control(const std::string &value) override;

  InternalGPIOPin *sg1_pin_{nullptr};
  InternalGPIOPin *sg2_pin_{nullptr};
  bool active_high_{true};

  void set_relay_state_(bool sg1_active, bool sg2_active);
};

}  // namespace espaltherma
}  // namespace esphome

#endif  // USE_SELECT
