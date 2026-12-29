#include "web_server.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

#include <cmath>

#include "config.h"
#include "sampler.h"
#include "settings.h"
#include "wifi_manager.h"

extern const char kIndexStart[] asm("_binary_web_index_html_start");
extern const char kIndexEnd[] asm("_binary_web_index_html_end");

namespace web_server {
namespace {

WebServer server(80);

String jsonString(const String& text) {
  String out = "\"";
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<uint8_t>(c) < 0x20) {
      char escaped[7];
      snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      out += escaped;
    } else {
      out += c;
    }
  }
  return out + "\"";
}

String jsonNumber(bool valid, float value, int decimals) {
  return valid ? String(value, static_cast<unsigned int>(decimals)) : String("null");
}

void sendJson(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void sendError(int code, const char* error) {
  sendJson(code, String("{\"error\":\"") + error + "\"}");
}

// 瀏覽器不允許其他網站自行加上這個標頭，可避免別的網頁偷偷更改設定。
bool requireOwnPage() {
  if (server.header("X-Requested-With") == "voltage-reader") return true;
  sendError(403, "forbidden");
  return false;
}

bool parseFloatArg(const char* name, float min, float max, float& value) {
  const String text = server.arg(name);
  char* end = nullptr;
  value = strtof(text.c_str(), &end);
  return text.length() > 0 && *end == '\0' && std::isfinite(value) && value >= min && value <= max;
}

void handleIndex() {
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", kIndexStart, kIndexEnd - kIndexStart);
}

void handleState() {
  const sampler::Snapshot s = sampler::latest();
  const settings::Calibration cal = sampler::calibration();
  const bool station = strcmp(wifi_manager::modeName(), "station") == 0;

  String body;
  body.reserve(512);
  body += "{\"ms\":" + String(s.timeMs);
  body += ",\"status\":\"" + String(s.status) + "\"";
  body += ",\"volts\":" + jsonNumber(s.valid, s.volts, 5);
  body += ",\"raw\":" + jsonNumber(s.valid, s.rawV, 5);
  body += ",\"rawAvg\":" + jsonNumber(s.valid && s.avgCount == sampler::kAverageCount, s.rawAvgV, 5);
  body += ",\"rawSpread\":" + jsonNumber(s.valid, s.rawSpreadV, 5);
  body += ",\"gain\":" + String(cal.gain, 6u);
  body += ",\"offset\":" + String(cal.offsetV, 6u);
  body += ",\"wifi\":{\"mode\":\"" + String(wifi_manager::modeName()) + "\"";
  body += ",\"ssid\":" + jsonString(station ? WiFi.SSID() : String());
  body += ",\"ip\":\"" + (station ? WiFi.localIP().toString() : String()) + "\"";
  body += ",\"rssi\":" + (station ? String(WiFi.RSSI()) : String("null"));
  body += ",\"failed\":" + jsonString(wifi_manager::failedSsid());
  body += ",\"apActive\":" + String(wifi_manager::apActive() ? "true" : "false");
  body += ",\"apSsid\":" + jsonString(wifi_manager::apSsid());
  body += ",\"host\":\"" + String(config::kHostname) + ".local\"}}";
  sendJson(200, body);
}

void handleSetCalibration() {
  if (!requireOwnPage()) return;
  settings::Calibration cal;
  if (!parseFloatArg("gain", 0.5f, 2.0f, cal.gain) || !parseFloatArg("offset", -5.0f, 5.0f, cal.offsetV)) {
    return sendError(400, "out_of_range");
  }
  if (!settings::saveCalibration(cal)) return sendError(500, "save_failed");
  sampler::setCalibration(cal);
  Serial.printf("# Calibration saved: gain=%.6f offset=%.6f\n", cal.gain, cal.offsetV);
  sendJson(200, "{\"ok\":true}");
}

void handleResetCalibration() {
  if (!requireOwnPage()) return;
  const settings::Calibration cal = settings::resetCalibration();
  sampler::setCalibration(cal);
  Serial.printf("# Calibration reset: gain=%.6f offset=%.6f\n", cal.gain, cal.offsetV);
  sendJson(200, "{\"ok\":true}");
}

void handleSetWifi() {
  if (!requireOwnPage()) return;
  const String ssid = server.arg("ssid");
  const String password = server.arg("password");
  if (ssid.length() < 1 || ssid.length() > 32) return sendError(400, "bad_ssid");
  if (password.length() != 0 && (password.length() < 8 || password.length() > 63)) {
    return sendError(400, "bad_password");
  }
  wifi_manager::requestConnect(ssid, password);
  sendJson(202, "{\"ok\":true}");
}

// 第一次呼叫開始掃描，之後重複呼叫直到 running 變成 false。
void handleScan() {
  if (strcmp(wifi_manager::modeName(), "connecting") == 0) return sendError(409, "busy");

  const int count = WiFi.scanComplete();
  if (count == WIFI_SCAN_RUNNING) return sendJson(200, "{\"running\":true}");
  if (count < 0) {
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) return sendError(500, "scan_failed");
    return sendJson(200, "{\"running\":true}");
  }

  String body = "{\"running\":false,\"networks\":[";
  for (int i = 0; i < count; ++i) {
    if (i) body += ',';
    body += "{\"ssid\":" + jsonString(WiFi.SSID(i)) + ",\"rssi\":" + String(WiFi.RSSI(i)) +
            ",\"open\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  WiFi.scanDelete();
  sendJson(200, body + "]}");
}

void handleNotFound() {
  // AP 模式下把所有網址導到首頁，手機才會自動跳出設定頁面。
  if (wifi_manager::apActive() && server.method() == HTTP_GET) {
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
    server.send(302, "text/plain", "");
    return;
  }
  sendError(404, "not_found");
}

}  // namespace

void begin() {
  static const char* headers[] = {"X-Requested-With"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, handleIndex);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/calibration", HTTP_POST, handleSetCalibration);
  server.on("/api/calibration/reset", HTTP_POST, handleResetCalibration);
  server.on("/api/wifi", HTTP_POST, handleSetWifi);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() { server.handleClient(); }

}  // namespace web_server
