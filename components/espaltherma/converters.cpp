#include "converters.h"
#include <cstring>
#include <cstdio>

namespace esphome {
namespace espaltherma {

uint16_t Converter::get_unsigned_value(const uint8_t *data, int data_size, int cnvflg) {
  if (data_size == 1) {
    return static_cast<uint16_t>(data[0]);
  } else if (cnvflg == 0) {
    return static_cast<uint16_t>((data[1] << 8) | data[0]);
  } else {
    return static_cast<uint16_t>((data[0] << 8) | data[1]);
  }
}

int16_t Converter::get_signed_value(const uint8_t *data, int data_size, int cnvflg) {
  uint16_t num = get_unsigned_value(data, data_size, cnvflg);
  return static_cast<int16_t>(num);
}

double Converter::convert_press2temp(double data) {
  // R32 refrigerant polynomial
  double num = -2.6989493795556E-07 * data * data * data * data * data * data;
  double num2 = 4.26383417104661E-05 * data * data * data * data * data;
  double num3 = -0.00262978346547749 * data * data * data * data;
  double num4 = 0.0805858127503585 * data * data * data;
  double num5 = -1.31924457284073 * data * data;
  double num6 = 13.4157368435437 * data;
  double num7 = -51.1813342993155;
  return num + num2 + num3 + num4 + num5 + num6 + num7;
}

ConvertedValue Converter::convert_table_200(const uint8_t *data) {
  return ConvertedValue::make_bool(data[0] != 0);
}

ConvertedValue Converter::convert_table_203(const uint8_t *data) {
  switch (data[0]) {
    case 0: return ConvertedValue::make_string("Normal");
    case 1: return ConvertedValue::make_string("Error");
    case 2: return ConvertedValue::make_string("Warning");
    case 3: return ConvertedValue::make_string("Caution");
    default: return ConvertedValue::make_string("-");
  }
}

ConvertedValue Converter::convert_table_204(const uint8_t *data) {
  const char array[] = " ACEHFJLPU987654";
  const char array2[] = "0123456789AHCJEF";
  int num = (data[0] >> 4) & 15;
  int num2 = data[0] & 15;
  char result[3];
  result[0] = array[num];
  result[1] = array2[num2];
  result[2] = 0;
  return ConvertedValue::make_string(result);
}

ConvertedValue Converter::convert_table_217(const uint8_t *data) {
  static const char *r217[] = {
    "Fan Only", "Heating", "Cooling", "Auto",
    "Ventilation", "Auto Cool", "Auto Heat", "Dry",
    "Aux.", "Cooling Storage", "Heating Storage",
    "UseStrdThrm(cl)1", "UseStrdThrm(cl)2", "UseStrdThrm(cl)3", "UseStrdThrm(cl)4",
    "UseStrdThrm(ht)1", "UseStrdThrm(ht)2", "UseStrdThrm(ht)3", "UseStrdThrm(ht)4"
  };
  int idx = data[0];
  if (idx >= 0 && idx < 19) {
    return ConvertedValue::make_string(r217[idx]);
  }
  return ConvertedValue::make_string("Unknown");
}

ConvertedValue Converter::convert_table_300(const uint8_t *data, int table_id) {
  uint8_t b = 1;
  b = static_cast<uint8_t>(b << (table_id % 10));
  return ConvertedValue::make_bool((data[0] & b) != 0);
}

double Converter::convert_table_312(const uint8_t *data) {
  double dbl_data = (static_cast<uint8_t>((7 & (data[0] >> 4))) + static_cast<uint8_t>(15U & data[0])) / 16.0;
  if ((128 & data[0]) > 0) {
    dbl_data *= -1.0;
  }
  return dbl_data;
}

ConvertedValue Converter::convert_table_315(const uint8_t *data) {
  uint8_t b = (data[0] & 0xF0) >> 4;
  switch (b) {
    case 0: return ConvertedValue::make_string("Stop");
    case 1: return ConvertedValue::make_string("Heating");
    case 2: return ConvertedValue::make_string("Cooling");
    case 3: return ConvertedValue::make_string("??");
    case 4: return ConvertedValue::make_string("DHW");
    case 5: return ConvertedValue::make_string("Heating + DHW");
    case 6: return ConvertedValue::make_string("Cooling + DHW");
    default: return ConvertedValue::make_string("-");
  }
}

ConvertedValue Converter::convert_table_316(const uint8_t *data) {
  uint8_t b = (data[0] & 0xF0) >> 4;
  switch (b) {
    case 0: return ConvertedValue::make_string("H/P only");
    case 1: return ConvertedValue::make_string("Hybrid");
    case 2: return ConvertedValue::make_string("Boiler only");
    default: return ConvertedValue::make_string("Unknown");
  }
}

ConvertedValue Converter::convert(int conv_id, const uint8_t *data, int data_size, int data_type) {
  double dbl_data = NAN;

  switch (conv_id) {
    case 100: {
      std::string s(reinterpret_cast<const char *>(data), data_size);
      return ConvertedValue::make_string(s);
    }
    case 101:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0));
      break;
    case 102:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1));
      break;
    case 103:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) / 256.0;
      break;
    case 104:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) / 256.0;
      break;
    case 105:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) * 0.1;
      break;
    case 106:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.1;
      break;
    case 107:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) * 0.1;
      if (dbl_data == -3276.8)
        return ConvertedValue::make_invalid();
      break;
    case 108:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.1;
      if (dbl_data == -3276.8)
        return ConvertedValue::make_invalid();
      break;
    case 109:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) / 256.0 * 2.0;
      break;
    case 110:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) / 256.0 * 2.0;
      break;
    case 111:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.5;
      break;
    case 112:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1) - 64) * 0.5;
      break;
    case 113:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.25;
      break;
    case 114: {
      if (data[0] == 0 && data[1] == 128)
        return ConvertedValue::make_invalid();
      uint16_t num2 = static_cast<uint16_t>(static_cast<int>(data[1]) * 256);
      num2 |= static_cast<uint16_t>(data[0]);
      bool negative = (data[1] & 128) != 0;
      if (negative) {
        num2 = ~(num2 - 1);
      }
      dbl_data = static_cast<double>((num2 & 0xFF00) / 256);
      dbl_data += static_cast<double>(num2 & 0xFF) / 256.0;
      dbl_data *= 10.0;
      if (negative) {
        dbl_data *= -1.0;
      }
      break;
    }
    case 115:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) / 2560.0;
      break;
    case 116:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) / 2560.0;
      break;
    case 117:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) * 0.01;
      break;
    case 118:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.01;
      break;
    case 119: {
      if (data[0] == 0 && data[1] == 128)
        return ConvertedValue::make_invalid();
      uint16_t num3 = static_cast<uint16_t>(static_cast<int>(data[1]) * 256);
      num3 |= static_cast<uint16_t>(data[0] & 127);
      dbl_data = static_cast<double>((num3 & 0xFF00) / 256);
      dbl_data += static_cast<double>(num3 & 0xFF) / 256.0;
      break;
    }
    case 151:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 0));
      break;
    case 152:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1));
      break;
    case 153:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 0)) / 256.0;
      break;
    case 154:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) / 256.0;
      break;
    case 155:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 0)) * 0.1;
      break;
    case 156:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) * 0.1;
      break;
    case 157:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 0)) / 256.0 * 2.0;
      break;
    case 158:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) / 256.0 * 2.0;
      break;
    case 161:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) * 0.5;
      break;
    case 162:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1) - 64) * 0.5;
      break;
    case 163:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) * 0.25;
      break;
    case 164:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 1)) * 5;
      break;
    case 165:
      dbl_data = static_cast<double>(get_unsigned_value(data, data_size, 0) & 16383);
      break;
    case 200:
      return convert_table_200(data);
    case 201:
    case 217:
      return convert_table_217(data);
    case 203:
      return convert_table_203(data);
    case 204:
      return convert_table_204(data);
    case 211:
      if (data[0] == 0) {
        return ConvertedValue::make_string("OFF");
      }
      dbl_data = static_cast<double>(data[0]);
      break;
    case 215:
    case 216: {
      int hi = data[0] >> 4;
      int lo = data[0] & 15;
      char buf[16];
      snprintf(buf, sizeof(buf), "%d:%d", hi, lo);
      return ConvertedValue::make_string(buf);
    }
    case 300:
    case 301:
    case 302:
    case 303:
    case 304:
    case 305:
    case 306:
    case 307:
      return convert_table_300(data, conv_id);
    case 312:
      dbl_data = convert_table_312(data);
      break;
    case 315:
      return convert_table_315(data);
    case 316:
      return convert_table_316(data);
    case 401:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0));
      dbl_data = convert_press2temp(dbl_data);
      break;
    case 402:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1));
      dbl_data = convert_press2temp(dbl_data);
      break;
    case 403:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) / 256.0;
      dbl_data = convert_press2temp(dbl_data);
      break;
    case 404:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) / 256.0;
      dbl_data = convert_press2temp(dbl_data);
      break;
    case 405:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 0)) * 0.1;
      dbl_data = convert_press2temp(dbl_data);
      break;
    case 406:
      dbl_data = static_cast<double>(get_signed_value(data, data_size, 1)) * 0.1;
      dbl_data = convert_press2temp(dbl_data);
      break;
    default:
      return ConvertedValue::make_invalid();
  }

  if (!std::isnan(dbl_data)) {
    return ConvertedValue::make_numeric(dbl_data);
  }
  return ConvertedValue::make_invalid();
}

}  // namespace espaltherma
}  // namespace esphome
