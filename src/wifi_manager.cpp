#include "wifi_manager.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "settings.h"

namespace wifi_manager {
namespace {

enum class State { kConnecting, kStation, kAccessPoint };

State state = State::kAccessPoint;
settings::WifiCredentials saved;
settings::WifiCredentials target;  // 正在連線的網路，連上且和 saved 不同才儲存
settings::WifiCredentials requested;
bool requestPending = false;
uint32_t requestMs = 0;

uint32_t stateMs = 0;          // 進入目前狀態的時間
uint32_t lastConnectedMs = 0;
bool apRunning = false;
String apName;
String failed;
DNSServer dns;

void startMdns() {
  MDNS.end();
  if (MDNS.begin(config::kHostname)) MDNS.addService("http", "tcp", 80);
}

void startAp() {
  // 停止背景重連，否則會干擾 AP 的頻道和 WiFi 掃描。
  WiFi.disconnect();
  if (!apRunning) {
    // 保留 STA 介面，AP 模式下才能掃描附近的網路。
    WiFi.mode(WIFI_AP_STA);
    apRunning = WiFi.softAP(apName.c_str(), config::kApPassword);
    if (apRunning) {
      dns.start(53, "*", WiFi.softAPIP());  // 手機連上後自動跳出設定頁面
    } else {
      Serial.println("# WiFi AP failed to start");
    }
    startMdns();
  }
  state = State::kAccessPoint;
  stateMs = millis();
  printStatus();
}

void stopAp() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  apRunning = false;
  Serial.println("# WiFi AP stopped");
}

void startConnect(const settings::WifiCredentials& credentials) {
  target = credentials;
  Serial.printf("# WiFi connecting to \"%s\"\n", target.ssid.c_str());
  WiFi.mode(apRunning ? WIFI_AP_STA : WIFI_STA);
  WiFi.disconnect(false, false, 1000);  // 等舊連線真的斷開，避免誤判成已連上新網路
  WiFi.begin(target.ssid.c_str(), target.password.length() ? target.password.c_str() : nullptr);
  state = State::kConnecting;
  stateMs = millis();
}

void onConnected() {
  failed = "";
  if (target.ssid != saved.ssid || target.password != saved.password) {
    saved = target;
    if (!settings::saveWifi(saved)) Serial.println("# WiFi settings could not be saved");
  }
  state = State::kStation;
  stateMs = lastConnectedMs = millis();
  startMdns();
  printStatus();
}

}  // namespace

void begin() {
  WiFi.persistent(false);  // 帳號密碼由 settings 儲存，不讓 WiFi 函式庫另存一份
  WiFi.setHostname(config::kHostname);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // USB 供電，關閉省電可讓網頁反應更快

  uint8_t mac[6];
  WiFi.macAddress(mac);
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%02X%02X", mac[4], mac[5]);
  apName = String(config::kApSsidPrefix) + suffix;

  saved = settings::loadWifi();
  if (saved.ssid.length()) {
    startConnect(saved);
  } else {
    Serial.println("# WiFi not configured");
    startAp();
  }
}

void loop() {
  const uint32_t now = millis();
  if (apRunning) dns.processNextRequest();

  if (requestPending && now - requestMs >= 500) {
    requestPending = false;
    startConnect(requested);
    return;
  }

  switch (state) {
    case State::kConnecting:
      if (WiFi.status() == WL_CONNECTED) {
        onConnected();
      } else if (now - stateMs >= config::kWifiConnectTimeoutMs) {
        failed = target.ssid;
        Serial.printf("# WiFi could not connect to \"%s\"\n", failed.c_str());
        startAp();
      }
      break;

    case State::kStation:
      if (WiFi.status() == WL_CONNECTED) {
        lastConnectedMs = now;
        if (apRunning && now - stateMs >= config::kApGraceMs) stopAp();
      } else if (now - lastConnectedMs >= config::kWifiConnectTimeoutMs) {
        // 短暫斷線由 WiFi 函式庫自動重連，太久連不回來才開 AP。
        failed = target.ssid;
        Serial.println("# WiFi connection lost");
        startAp();
      }
      break;

    case State::kAccessPoint:
      // 有人連著 AP 時不重試，以免打斷對方。
      if (saved.ssid.length() && now - stateMs >= config::kWifiRetryIntervalMs) {
        if (WiFi.softAPgetStationNum() == 0) {
          startConnect(saved);
        } else {
          stateMs = now;
        }
      }
      break;
  }
}

void requestConnect(const String& ssid, const String& password) {
  requested = {ssid, password};
  requestPending = true;
  requestMs = millis();
  failed = "";
}

const char* modeName() {
  if (requestPending) return "connecting";
  switch (state) {
    case State::kConnecting: return "connecting";
    case State::kStation: return "station";
    case State::kAccessPoint: return "ap";
  }
  return "ap";
}

bool apActive() { return apRunning; }
const String& apSsid() { return apName; }
const String& failedSsid() { return failed; }

void printStatus() {
  if (state == State::kStation) {
    Serial.printf("# WiFi connected to \"%s\": http://%s or http://%s.local\n", WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str(), config::kHostname);
  } else if (state == State::kConnecting) {
    Serial.printf("# WiFi connecting to \"%s\"\n", target.ssid.c_str());
  }
  if (apRunning) {
    Serial.printf("# WiFi AP \"%s\" password \"%s\": http://%s\n", apName.c_str(), config::kApPassword,
                  WiFi.softAPIP().toString().c_str());
  }
}

}  // namespace wifi_manager
