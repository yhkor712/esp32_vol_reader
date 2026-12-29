#include "settings.h"

#include <Preferences.h>

#include "config.h"

namespace settings {
namespace {
constexpr char kCalNamespace[] = "calibration";
constexpr char kWifiNamespace[] = "wifi";
}  // namespace

Calibration loadCalibration() {
  Preferences prefs;
  prefs.begin(kCalNamespace, false);
  const Calibration calibration = {
      prefs.getFloat("gain", config::kDefaultGain),
      prefs.getFloat("offset", config::kDefaultOffsetV),
  };
  prefs.end();
  return calibration;
}

bool saveCalibration(const Calibration& calibration) {
  Preferences prefs;
  if (!prefs.begin(kCalNamespace, false)) return false;
  const bool ok = prefs.putFloat("gain", calibration.gain) == sizeof(float) &&
                  prefs.putFloat("offset", calibration.offsetV) == sizeof(float);
  prefs.end();
  return ok;
}

Calibration resetCalibration() {
  Preferences prefs;
  if (prefs.begin(kCalNamespace, false)) {
    prefs.clear();
    prefs.end();
  }
  return {config::kDefaultGain, config::kDefaultOffsetV};
}

WifiCredentials loadWifi() {
  Preferences prefs;
  prefs.begin(kWifiNamespace, false);
  const WifiCredentials credentials = {prefs.getString("ssid", ""), prefs.getString("password", "")};
  prefs.end();
  return credentials;
}

bool saveWifi(const WifiCredentials& credentials) {
  Preferences prefs;
  if (!prefs.begin(kWifiNamespace, false)) return false;
  const bool ok = prefs.putString("ssid", credentials.ssid) == credentials.ssid.length() &&
                  prefs.putString("password", credentials.password) == credentials.password.length();
  prefs.end();
  return ok;
}

}  // namespace settings
