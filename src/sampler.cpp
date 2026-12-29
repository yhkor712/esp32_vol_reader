#include "sampler.h"

#include <Arduino.h>
#include <Wire.h>

#include <algorithm>

#include "config.h"
#include "ina226.h"

namespace sampler {
namespace {

Ina226 sensor(Wire, config::kIna226Address);
Ina226::Status sensorStatus = Ina226::Status::kI2cError;
bool sensorReady = false;
uint32_t lastConnectMs = 0;

float window[kAverageCount];
int windowCount = 0;
int windowNext = 0;

// 以下由兩個工作共用，存取時要鎖定。
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Snapshot shared = {0, "STARTING", false, 0, 0, 0, 0, 0};
settings::Calibration sharedCalibration;

// 重新啟動 I2C。若有訊號線被拉低就回傳 false，此時通訊一定會失敗。
bool startI2c() {
  Wire.end();
  pinMode(config::kPinScl, INPUT_PULLUP);
  pinMode(config::kPinSda, INPUT_PULLUP);
  delay(1);
  const bool sclHigh = digitalRead(config::kPinScl);
  const bool sdaHigh = digitalRead(config::kPinSda);

  const bool started = Wire.begin(config::kPinSda, config::kPinScl, config::kI2cHz);
  Wire.setTimeOut(config::kI2cTimeoutMs);

  if (!started) Serial.println("# I2C driver failed to start");
  if (!sclHigh) Serial.printf("# SCL (GPIO%d) is stuck low: check wiring and sensor power\n", config::kPinScl);
  if (!sdaHigh) Serial.printf("# SDA (GPIO%d) is stuck low: check wiring and sensor power\n", config::kPinSda);
  return started && sclHigh && sdaHigh;
}

void scanI2c() {
  int found = 0;
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("# I2C device found at 0x%02X\n", address);
      ++found;
    }
  }
  if (found == 0) Serial.println("# No I2C device found: check SCL/SDA order, 3.3V and GND");
}

void connectSensor() {
  const bool busIdle = startI2c();
  sensorStatus = sensor.begin();
  sensorReady = sensorStatus == Ina226::Status::kOk;

  if (sensorReady) {
    Serial.printf("# INA226 ready at 0x%02X\n", config::kIna226Address);
  } else {
    Serial.printf("# INA226 init failed at 0x%02X: %s\n", config::kIna226Address,
                  Ina226::statusName(sensorStatus));
    if (busIdle) scanI2c();
  }
  lastConnectMs = millis();
}

Snapshot takeSample() {
  float rawV = 0.0f;
  if (sensorReady) {
    sensorStatus = sensor.readBusVoltage(rawV);
    // NOT_READY 只是這一筆沒有新資料，其他錯誤才需要重新初始化。
    sensorReady = sensorStatus == Ina226::Status::kOk || sensorStatus == Ina226::Status::kNotReady;
  }

  Snapshot s = {};
  s.timeMs = millis();
  s.status = Ina226::statusName(sensorStatus);
  s.valid = sensorStatus == Ina226::Status::kOk;
  if (!s.valid) {
    windowCount = windowNext = 0;
    return s;
  }

  if (rawV > config::kMaxBusV) s.status = "OVER_RANGE";
  window[windowNext] = rawV;
  windowNext = (windowNext + 1) % kAverageCount;
  windowCount = std::min(windowCount + 1, kAverageCount);

  float sum = 0.0f;
  for (int i = 0; i < windowCount; ++i) sum += window[i];
  const auto range = std::minmax_element(window, window + windowCount);

  const settings::Calibration cal = calibration();
  s.rawV = rawV;
  s.volts = rawV * cal.gain + cal.offsetV;
  s.avgCount = windowCount;
  s.rawAvgV = sum / windowCount;
  s.rawSpreadV = *range.second - *range.first;
  return s;
}

void run(void*) {
  connectSensor();
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    // 落後時（例如重新掃描 I2C）從現在重新計時，不要連續補跑。
    if (xTaskDelayUntil(&wake, pdMS_TO_TICKS(config::kSampleIntervalMs)) == pdFALSE) {
      wake = xTaskGetTickCount();
    }
    const Snapshot s = takeSample();
    portENTER_CRITICAL(&lock);
    shared = s;
    portEXIT_CRITICAL(&lock);

    // 讀取失敗時電壓欄留空，避免把錯誤誤認成 0 V。
    if (s.valid) {
      Serial.printf("%lu,%.4f,%s\n", static_cast<unsigned long>(s.timeMs), s.volts, s.status);
    } else {
      Serial.printf("%lu,,%s\n", static_cast<unsigned long>(s.timeMs), s.status);
    }

    if (!sensorReady && millis() - lastConnectMs >= config::kRetryIntervalMs) connectSensor();
  }
}

}  // namespace

void begin(const settings::Calibration& calibration) {
  setCalibration(calibration);
  // 優先權高於 loop()，網頁傳輸時仍能準時取樣。
  xTaskCreate(run, "sampler", 6144, nullptr, 3, nullptr);
}

Snapshot latest() {
  portENTER_CRITICAL(&lock);
  const Snapshot s = shared;
  portEXIT_CRITICAL(&lock);
  return s;
}

settings::Calibration calibration() {
  portENTER_CRITICAL(&lock);
  const settings::Calibration c = sharedCalibration;
  portEXIT_CRITICAL(&lock);
  return c;
}

void setCalibration(const settings::Calibration& calibration) {
  portENTER_CRITICAL(&lock);
  sharedCalibration = calibration;
  portEXIT_CRITICAL(&lock);
}

}  // namespace sampler
