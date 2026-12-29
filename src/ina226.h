#pragma once

#include <Wire.h>

// 只量 VBUS 電壓的 INA226 驅動。
class Ina226 {
 public:
  enum class Status {
    kOk,
    kI2cError,     // 沒有回應或傳輸失敗
    kWrongId,      // 有回應，但不是 INA226
    kNotReady,     // 距離上次讀取還沒有新的轉換結果
    kDeviceReset,  // 設定值跑掉（例如感測器曾斷電），需要重新 begin()
  };

  Ina226(TwoWire& wire, uint8_t address) : wire_(wire), address_(address) {}

  // 確認晶片 ID、重置並開始連續量測。可重複呼叫。
  Status begin();

  // 讀取最新一筆電壓。只有回傳 kOk 時才會寫入 volts。
  Status readBusVoltage(float& volts);

  static const char* statusName(Status status);

 private:
  bool readRegister(uint8_t reg, uint16_t& value);
  bool writeRegister(uint8_t reg, uint16_t value);

  TwoWire& wire_;
  uint8_t address_;
};
