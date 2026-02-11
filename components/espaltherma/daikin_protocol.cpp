#include "daikin_protocol.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"

namespace esphome {
namespace espaltherma {

static const char *const TAG = "espaltherma.protocol";

uint8_t DaikinProtocol::calc_crc(const uint8_t *src, int len) {
  uint8_t b = 0;
  for (int i = 0; i < len; i++) {
    b += src[i];
  }
  return ~b;
}

int DaikinProtocol::get_reply_len(uint8_t reg_id, char protocol) {
  if (protocol == 'I') {
    return 12;  // initial estimate; actual length is dynamic
  }
  switch (reg_id) {
    case 0x50: return 6;
    case 0x56: return 4;
    default: return 18;
  }
}

bool DaikinProtocol::query_registry(uint8_t reg_id, char protocol, std::vector<uint8_t> &buffer) {
  buffer.clear();

  uint8_t cmd[4];
  int query_length;

  if (protocol == 'S') {
    cmd[0] = 0x02;
    cmd[1] = reg_id;
    cmd[2] = calc_crc(cmd, 2);
    query_length = 3;
  } else {
    cmd[0] = 0x03;
    cmd[1] = 0x40;
    cmd[2] = reg_id;
    cmd[3] = calc_crc(cmd, 3);
    query_length = 4;
  }

  ESP_LOGD(TAG, "Querying register 0x%02x...", reg_id);

  // Flush any pending data
  while (this->uart_->available()) {
    uint8_t dummy;
    this->uart_->read_byte(&dummy);
  }

  this->uart_->write_array(cmd, query_length);
  this->uart_->flush();

  uint32_t start = millis();
  int reply_len = this->get_reply_len(reg_id, protocol);

  while ((int) buffer.size() < reply_len && (millis() - start) < SERIAL_TIMEOUT) {
    uint8_t byte;
    if (this->uart_->read_byte(&byte)) {
      buffer.push_back(byte);

      if (protocol == 'I' && buffer.size() == 3) {
        reply_len = buffer[2] + 2;
      }

      // Error reply common to both protocols
      if (buffer.size() == 2 && buffer[0] == 0x15 && buffer[1] == 0xEA) {
        ESP_LOGW(TAG, "Error 0x15 0xEA returned from HP for register 0x%02x", reg_id);
        return false;
      }
    }
  }

  if ((millis() - start) >= SERIAL_TIMEOUT) {
    if (buffer.empty()) {
      ESP_LOGW(TAG, "Timeout on register 0x%02x! No response. Check connection.", reg_id);
    } else {
      ESP_LOGW(TAG, "Timeout on register 0x%02x! Got %d/%d bytes", reg_id, (int) buffer.size(), reply_len);
    }
    return false;
  }

  // Validate CRC
  if (buffer.size() >= 2) {
    uint8_t expected_crc = calc_crc(buffer.data(), buffer.size() - 1);
    uint8_t received_crc = buffer.back();
    if (expected_crc != received_crc) {
      ESP_LOGW(TAG, "Wrong CRC on register 0x%02x. Expected 0x%02x, got 0x%02x", reg_id, expected_crc, received_crc);
      return false;
    }
  }

  ESP_LOGD(TAG, "Register 0x%02x: %d bytes, CRC OK", reg_id, (int) buffer.size());
  return true;
}

}  // namespace espaltherma
}  // namespace esphome
