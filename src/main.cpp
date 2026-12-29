// ESP32-C3 + INA226 電壓讀取器
// USB 輸出 CSV：time_ms,voltage_V,status（以 # 開頭的是診斷訊息，不是資料）
// 網頁提供即時顯示、校正和 WiFi 設定。

#include <Arduino.h>

#include "sampler.h"
#include "settings.h"
#include "web_server.h"
#include "wifi_manager.h"

void setup() {
  Serial.setTxBufferSize(1024);
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);  // 電腦沒有在讀取時直接丟棄，不要卡住量測
#endif
  delay(1000);  // 等電腦端重新連上 USB 序列埠

  Serial.println("# ESP32-C3 INA226 voltage reader");
  Serial.println("time_ms,voltage_V,status");
  Serial.println("# Send Enter to show the web address");

  sampler::begin(settings::loadCalibration());
  wifi_manager::begin();
  web_server::begin();
}

void loop() {
  wifi_manager::loop();
  web_server::loop();

  bool showStatus = false;
  while (Serial.available()) {
    Serial.read();
    showStatus = true;
  }
  if (showStatus) wifi_manager::printStatus();
  delay(1);
}
