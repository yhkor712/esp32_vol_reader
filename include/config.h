#pragma once

#include <stdint.h>

namespace config {

// I2C 接線
constexpr int kPinScl = 3;
constexpr int kPinSda = 4;
constexpr uint32_t kI2cHz = 400000;    // 線長或讀取不穩時可降到 100000
constexpr uint16_t kI2cTimeoutMs = 20;

// 由 A1、A0 的接法決定：A1=GND、A0=GND 為 0x40；A1=VCC、A0=GND 為 0x44（目前的模組）
constexpr uint8_t kIna226Address = 0x44;

// 輸出間隔。必須大於 INA226 的更新週期（約 17.6 ms，最慢約 19.4 ms）
constexpr uint32_t kSampleIntervalMs = 100;

// 感測器異常時，每隔多久重新初始化一次
constexpr uint32_t kRetryIntervalMs = 2000;

// 校正：輸出電壓 = 原始讀值 * gain + offset
// 這裡是預設值。在網頁校正後會改用存在 Flash 裡的值，按「恢復預設值」才會回到這裡。
// 2026-12-29 以三用電表校正：電表 12.57 V，感測器 13.2025 V，未接電壓時約 0 V。
// 這個係數只適用目前這片模組，換模組時請重新校正。
constexpr float kDefaultGain = 0.9521f;
constexpr float kDefaultOffsetV = 0.0f;

// INA226 的 VBUS 腳量測上限，超過時標示 OVER_RANGE
constexpr float kMaxBusV = 36.0f;

// WiFi：先連儲存的網路，超過時間連不上就開 AP
constexpr uint32_t kWifiConnectTimeoutMs = 20000;
// 已開 AP 且沒有人連著時，每隔多久再試一次儲存的網路（例如路由器剛重開機）
constexpr uint32_t kWifiRetryIntervalMs = 60000;
// 連上 WiFi 後 AP 再保留多久，讓設定頁面來得及顯示新的位址
constexpr uint32_t kApGraceMs = 60000;

constexpr char kHostname[] = "voltage-reader";      // http://voltage-reader.local
constexpr char kApSsidPrefix[] = "VoltageReader-";  // 後面會加上 MAC 末四碼
constexpr char kApPassword[] = "voltage123";        // 至少 8 個字元

}  // namespace config
