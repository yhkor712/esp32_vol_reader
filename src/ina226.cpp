#include "ina226.h"

#include <Arduino.h>

namespace {

constexpr uint8_t kRegConfig = 0x00;
constexpr uint8_t kRegBusVoltage = 0x02;
constexpr uint8_t kRegMaskEnable = 0x06;
constexpr uint8_t kRegManufacturerId = 0xFE;
constexpr uint8_t kRegDieId = 0xFF;

constexpr uint16_t kManufacturerId = 0x5449;  // "TI"
constexpr uint16_t kDieId = 0x2260;
constexpr uint16_t kDieIdMask = 0xFFF0;  // 最低 4 位元是晶片版本

constexpr uint16_t kConfigReset = 0x8000;
constexpr uint16_t kConfigRun = 0x4000             // 保留位元，固定為 1
                                | (0b010 << 9)     // 平均 16 次
                                | (0b100 << 6)     // VBUS 轉換時間 1.1 ms
                                | (0b100 << 3)     // 分流電壓轉換時間（未使用，維持預設）
                                | 0b110;           // 連續量測，只量 VBUS

constexpr uint16_t kConversionReady = 1 << 3;
constexpr float kBusVoltageLsb = 0.00125f;  // 1.25 mV

}  // namespace

Ina226::Status Ina226::begin() {
  uint16_t manufacturer, die;
  if (!readRegister(kRegManufacturerId, manufacturer) || !readRegister(kRegDieId, die)) {
    return Status::kI2cError;
  }
  if (manufacturer != kManufacturerId || (die & kDieIdMask) != kDieId) {
    return Status::kWrongId;
  }

  if (!writeRegister(kRegConfig, kConfigReset)) return Status::kI2cError;
  delay(1);
  if (!writeRegister(kRegConfig, kConfigRun)) return Status::kI2cError;

  uint16_t config;
  if (!readRegister(kRegConfig, config) || config != kConfigRun) return Status::kI2cError;
  return Status::kOk;
}

Ina226::Status Ina226::readBusVoltage(float& volts) {
  uint16_t config, mask, raw;

  // 感測器若曾斷電，設定會回到出廠值，平均次數就不對了。
  if (!readRegister(kRegConfig, config)) return Status::kI2cError;
  if (config != kConfigRun) return Status::kDeviceReset;

  // 讀取這個暫存器會同時清除「轉換完成」旗標，所以不會重複取到同一筆。
  if (!readRegister(kRegMaskEnable, mask)) return Status::kI2cError;
  if (!(mask & kConversionReady)) return Status::kNotReady;

  if (!readRegister(kRegBusVoltage, raw)) return Status::kI2cError;
  volts = raw * kBusVoltageLsb;
  return Status::kOk;
}

const char* Ina226::statusName(Status status) {
  switch (status) {
    case Status::kOk: return "OK";
    case Status::kI2cError: return "I2C_ERROR";
    case Status::kWrongId: return "WRONG_ID";
    case Status::kNotReady: return "NOT_READY";
    case Status::kDeviceReset: return "DEVICE_RESET";
  }
  return "UNKNOWN";
}

bool Ina226::readRegister(uint8_t reg, uint16_t& value) {
  wire_.beginTransmission(address_);
  wire_.write(reg);
  if (wire_.endTransmission(false) != 0) return false;
  if (wire_.requestFrom(address_, static_cast<size_t>(2)) != 2) return false;
  const uint8_t high = wire_.read();
  const uint8_t low = wire_.read();
  value = (static_cast<uint16_t>(high) << 8) | low;
  return true;
}

bool Ina226::writeRegister(uint8_t reg, uint16_t value) {
  wire_.beginTransmission(address_);
  wire_.write(reg);
  wire_.write(static_cast<uint8_t>(value >> 8));
  wire_.write(static_cast<uint8_t>(value & 0xFF));
  return wire_.endTransmission() == 0;
}
