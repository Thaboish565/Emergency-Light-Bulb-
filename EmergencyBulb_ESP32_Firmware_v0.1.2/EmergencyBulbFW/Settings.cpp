// Settings kept in flash (survive power cuts and reboots)
#include "App.h"
#include <Preferences.h>

namespace {
Preferences prefs;
const char* NS = "bulb";
}

void settingsLoad() {
  prefs.begin(NS, true);
  BulbSettings& s = logic.settings;
  s.brightness = prefs.getUChar("bright", 100);
  s.emergencyLevel = prefs.getUChar("emLevel", 100);
  s.behaviour = (EmergencyBehaviour)prefs.getUChar("behav", (uint8_t)EmergencyBehaviour::Auto);
  s.outageWifiMinutes = prefs.getUChar("outWifi", 10);
  s.autoDimLowBattery = prefs.getBool("autoDim", true);
  deviceName = prefs.getString("name", "Emergency bulb");
  prefs.end();
  if (s.brightness < 1 || s.brightness > 100) s.brightness = 100;
  if (s.emergencyLevel < 10 || s.emergencyLevel > 100) s.emergencyLevel = 100;
  if ((uint8_t)s.behaviour > 2) s.behaviour = EmergencyBehaviour::Auto;
}

void settingsSave() {
  prefs.begin(NS, false);
  const BulbSettings& s = logic.settings;
  prefs.putUChar("bright", s.brightness);
  prefs.putUChar("emLevel", s.emergencyLevel);
  prefs.putUChar("behav", (uint8_t)s.behaviour);
  prefs.putUChar("outWifi", s.outageWifiMinutes);
  prefs.putBool("autoDim", s.autoDimLowBattery);
  prefs.end();
}

String savedSsid() {
  prefs.begin(NS, true);
  String v = prefs.getString("ssid", "");
  prefs.end();
  return v;
}

String savedPassword() {
  prefs.begin(NS, true);
  String v = prefs.getString("pass", "");
  prefs.end();
  return v;
}

void saveWifi(const String& ssid, const String& pass) {
  prefs.begin(NS, false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}

void forgetWifi() {
  prefs.begin(NS, false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}

void saveName(const String& name) {
  deviceName = name;
  prefs.begin(NS, false);
  prefs.putString("name", name);
  prefs.end();
}
