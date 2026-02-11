#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace esphome {
namespace espaltherma {

struct ConvertedValue {
  enum Type { NUMERIC, STRING, BOOL, INVALID } type;
  double dbl_value{NAN};
  std::string str_value;
  bool bool_value{false};

  static ConvertedValue make_numeric(double v) {
    ConvertedValue cv;
    cv.type = NUMERIC;
    cv.dbl_value = v;
    return cv;
  }
  static ConvertedValue make_string(const std::string &v) {
    ConvertedValue cv;
    cv.type = STRING;
    cv.str_value = v;
    return cv;
  }
  static ConvertedValue make_bool(bool v) {
    ConvertedValue cv;
    cv.type = BOOL;
    cv.bool_value = v;
    return cv;
  }
  static ConvertedValue make_invalid() {
    ConvertedValue cv;
    cv.type = INVALID;
    return cv;
  }
};

class Converter {
 public:
  ConvertedValue convert(int conv_id, const uint8_t *data, int data_size, int data_type);

 private:
  static uint16_t get_unsigned_value(const uint8_t *data, int data_size, int cnvflg);
  static int16_t get_signed_value(const uint8_t *data, int data_size, int cnvflg);
  static double convert_press2temp(double data);
  static ConvertedValue convert_table_200(const uint8_t *data);
  static ConvertedValue convert_table_203(const uint8_t *data);
  static ConvertedValue convert_table_204(const uint8_t *data);
  static ConvertedValue convert_table_217(const uint8_t *data);
  static ConvertedValue convert_table_300(const uint8_t *data, int table_id);
  static double convert_table_312(const uint8_t *data);
  static ConvertedValue convert_table_315(const uint8_t *data);
  static ConvertedValue convert_table_316(const uint8_t *data);
};

}  // namespace espaltherma
}  // namespace esphome
