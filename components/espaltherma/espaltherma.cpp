#include "espaltherma.h"
#include "esphome/core/log.h"

namespace esphome {
namespace espaltherma {

static const char *const TAG = "espaltherma";
static const int MAX_RETRIES = 3;

void ESPAltherma::setup() {
  this->daikin_.set_uart(this);
  auto registries = this->get_unique_registries_();
  ESP_LOGI(TAG, "ESPAltherma initialized. Protocol: %c, %d registries, %d sensors, %d binary sensors, %d text sensors",
           this->protocol_,
           (int) registries.size(),
           (int) this->sensors_.size(),
           (int) this->binary_sensors_.size(),
           (int) this->text_sensors_.size());
}

void ESPAltherma::dump_config() {
  ESP_LOGCONFIG(TAG, "ESPAltherma:");
  ESP_LOGCONFIG(TAG, "  Protocol: %c", this->protocol_);
  ESP_LOGCONFIG(TAG, "  Sensors: %d", (int) this->sensors_.size());
  ESP_LOGCONFIG(TAG, "  Binary Sensors: %d", (int) this->binary_sensors_.size());
  ESP_LOGCONFIG(TAG, "  Text Sensors: %d", (int) this->text_sensors_.size());
  auto registries = this->get_unique_registries_();
  for (auto reg_id : registries) {
    ESP_LOGCONFIG(TAG, "  Registry: 0x%02x", reg_id);
  }
}

void ESPAltherma::update() {
  auto registries = this->get_unique_registries_();

  for (auto reg_id : registries) {
    std::vector<uint8_t> buffer;
    int tries = 0;
    bool success = false;

    while (!success && tries < MAX_RETRIES) {
      success = this->daikin_.query_registry(reg_id, this->protocol_, buffer);
      if (!success) {
        tries++;
        if (tries < MAX_RETRIES) {
          ESP_LOGW(TAG, "Retrying register 0x%02x (attempt %d/%d)...", reg_id, tries + 1, MAX_RETRIES);
          delay(500);
        }
      }
    }

    if (!success) {
      ESP_LOGW(TAG, "Failed to query register 0x%02x after %d attempts", reg_id, MAX_RETRIES);
      continue;
    }

    // Verify registry ID in response
    uint8_t received_reg_id = (this->protocol_ == 'S') ? buffer[0] : buffer[1];
    if (received_reg_id != reg_id) {
      ESP_LOGW(TAG, "Registry ID mismatch: expected 0x%02x, got 0x%02x", reg_id, received_reg_id);
      continue;
    }

    this->process_registry_(reg_id, buffer);
  }
}

void ESPAltherma::register_sensor(sensor::Sensor *sensor, const SensorConfig &config) {
  RegisteredSensor rs;
  rs.config = config;
  rs.sensor = sensor;
  this->sensors_.push_back(rs);
}

void ESPAltherma::register_binary_sensor(binary_sensor::BinarySensor *sensor, const SensorConfig &config) {
  RegisteredBinarySensor rbs;
  rbs.config = config;
  rbs.sensor = sensor;
  this->binary_sensors_.push_back(rbs);
}

void ESPAltherma::register_text_sensor(text_sensor::TextSensor *sensor, const SensorConfig &config) {
  RegisteredTextSensor rts;
  rts.config = config;
  rts.sensor = sensor;
  this->text_sensors_.push_back(rts);
}

std::set<uint8_t> ESPAltherma::get_unique_registries_() {
  std::set<uint8_t> registries;
  for (auto &s : this->sensors_)
    registries.insert(s.config.registry_id);
  for (auto &s : this->binary_sensors_)
    registries.insert(s.config.registry_id);
  for (auto &s : this->text_sensors_)
    registries.insert(s.config.registry_id);
  return registries;
}

int ESPAltherma::get_data_offset_() const {
  return (this->protocol_ == 'S') ? 1 : 3;
}

void ESPAltherma::process_registry_(uint8_t reg_id, const std::vector<uint8_t> &data) {
  int base_offset = this->get_data_offset_();

  for (auto &rs : this->sensors_) {
    if (rs.config.registry_id != reg_id)
      continue;
    int pos = base_offset + rs.config.offset;
    if (pos + rs.config.data_size > (int) data.size()) {
      ESP_LOGW(TAG, "Sensor offset out of range for registry 0x%02x", reg_id);
      continue;
    }
    ConvertedValue val = this->converter_.convert(rs.config.conv_id, data.data() + pos, rs.config.data_size, rs.config.data_type);
    if (val.type == ConvertedValue::NUMERIC) {
      rs.sensor->publish_state(val.dbl_value);
    } else if (val.type == ConvertedValue::INVALID) {
      rs.sensor->publish_state(NAN);
    }
  }

  for (auto &rbs : this->binary_sensors_) {
    if (rbs.config.registry_id != reg_id)
      continue;
    int pos = base_offset + rbs.config.offset;
    if (pos + rbs.config.data_size > (int) data.size()) {
      ESP_LOGW(TAG, "Binary sensor offset out of range for registry 0x%02x", reg_id);
      continue;
    }
    ConvertedValue val = this->converter_.convert(rbs.config.conv_id, data.data() + pos, rbs.config.data_size, rbs.config.data_type);
    if (val.type == ConvertedValue::BOOL) {
      rbs.sensor->publish_state(val.bool_value);
    }
  }

  for (auto &rts : this->text_sensors_) {
    if (rts.config.registry_id != reg_id)
      continue;
    int pos = base_offset + rts.config.offset;
    if (pos + rts.config.data_size > (int) data.size()) {
      ESP_LOGW(TAG, "Text sensor offset out of range for registry 0x%02x", reg_id);
      continue;
    }
    ConvertedValue val = this->converter_.convert(rts.config.conv_id, data.data() + pos, rts.config.data_size, rts.config.data_type);
    if (val.type == ConvertedValue::STRING) {
      rts.sensor->publish_state(val.str_value);
    }
  }
}

}  // namespace espaltherma
}  // namespace esphome
