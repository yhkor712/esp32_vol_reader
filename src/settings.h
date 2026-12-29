#pragma once

#include <WString.h>

// 存在 Flash（NVS）裡的設定，重新燒錄韌體後仍會保留。
namespace settings {

struct Calibration {
  float gain;
  float offsetV;
};

struct WifiCredentials {
  String ssid;
  String password;
};

Calibration loadCalibration();
bool saveCalibration(const Calibration& calibration);
Calibration resetCalibration();  // 清除儲存值，回傳 config.h 的預設值

WifiCredentials loadWifi();  // 沒有設定過時 ssid 是空字串
bool saveWifi(const WifiCredentials& credentials);

}  // namespace settings
