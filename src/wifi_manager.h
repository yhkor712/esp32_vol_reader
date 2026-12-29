#pragma once

#include <WString.h>

// 先連儲存的 WiFi，逾時就開 AP。loop() 不會阻塞。
namespace wifi_manager {

void begin();
void loop();

// 稍後改連新的網路，連上才會儲存。先返回，讓網頁來得及收到回應。
void requestConnect(const String& ssid, const String& password);

const char* modeName();   // "connecting"、"station" 或 "ap"
bool apActive();
const String& apSsid();
const String& failedSsid();  // 最近一次連線失敗的網路，沒有失敗時是空字串
void printStatus();       // 從 USB 印出目前的網址

}  // namespace wifi_manager
