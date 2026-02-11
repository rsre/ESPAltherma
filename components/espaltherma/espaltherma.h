#pragma once

#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "converters.h"
#include "daikin_protocol.h"

#include <map>
#include <set>
#include <vector>

namespace esphome {
namespace espaltherma {

struct SensorConfig {
  uint8_t registry_id;
  int offset;
  int conv_id;
  int data_size;
  int data_type;
};

struct RegisteredSensor {
  SensorConfig config;
  sensor::Sensor *sensor{nullptr};
};

struct RegisteredBinarySensor {
  SensorConfig config;
  binary_sensor::BinarySensor *sensor{nullptr};
};

struct RegisteredTextSensor {
  SensorConfig config;
  text_sensor::TextSensor *sensor{nullptr};
};

class ESPAltherma : public PollingComponent, public uart::UARTDevice {
 public:
  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_protocol(char protocol) { this->protocol_ = protocol; }

  void register_sensor(sensor::Sensor *sensor, const SensorConfig &config);
  void register_binary_sensor(binary_sensor::BinarySensor *sensor, const SensorConfig &config);
  void register_text_sensor(text_sensor::TextSensor *sensor, const SensorConfig &config);

 protected:
  char protocol_{'I'};
  DaikinProtocol daikin_;
  Converter converter_;

  std::vector<RegisteredSensor> sensors_;
  std::vector<RegisteredBinarySensor> binary_sensors_;
  std::vector<RegisteredTextSensor> text_sensors_;

  std::set<uint8_t> get_unique_registries_();
  void process_registry_(uint8_t reg_id, const std::vector<uint8_t> &data);
  int get_data_offset_() const;
};

}  // namespace espaltherma
}  // namespace esphome
