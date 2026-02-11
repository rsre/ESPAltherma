#pragma once

#include "esphome/components/uart/uart.h"
#include <cstdint>
#include <vector>

namespace esphome {
namespace espaltherma {

class DaikinProtocol {
 public:
  void set_uart(uart::UARTDevice *uart) { this->uart_ = uart; }

  bool query_registry(uint8_t reg_id, char protocol, std::vector<uint8_t> &buffer);

  static uint8_t calc_crc(const uint8_t *src, int len);

 private:
  static const uint32_t SERIAL_TIMEOUT = 300;  // ms

  int get_reply_len(uint8_t reg_id, char protocol);

  uart::UARTDevice *uart_{nullptr};
};

}  // namespace espaltherma
}  // namespace esphome
