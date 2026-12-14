// Web server: serves the control page and a small JSON API
#include "App.h"
#include <WiFi.h>
#include <WebServer.h>
#include "web_page.h"

namespace {
WebServer server(80);

String jsonEscape(const String& in) {
  String out;
  out.reserve(in.length() + 4);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
    else out += c;
  }
  return out;
}
String q(const String& s) { return "\"" + jsonEscape(s) + "\""; }
const char* tf(bool b) { return b ? "true" : "false"; }

const char* behaviourName(EmergencyBehaviour b) {
  switch (b) {
    case EmergencyBehaviour::Always: return "always";
    case EmergencyBehaviour::Never: return "never";
    default: return "auto";
  }
}

bool viaHotspot() {
  return netApOn() && server.client().localIP() == WiFi.softAPIP();
}

void sendJson(const String& body, int code = 200) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}
void sendError(const String& msg, int code = 400) { sendJson("{\"error\":" + q(msg) + "}", code); }

void touch() { logic.noteActivity(millis()); }

String statusJson() {
  const BulbSettings& s = logic.settings;
  BulbMode m = logic.mode();
  String j;
  j.reserve(900);
  j += "{\"name\":" + q(deviceName);
  j += ",\"fw\":\"" FW_VERSION "\"";
  j += ",\"sim\":"; j += tf(SIMULATION);
  j += ",\"mode\":\""; j += BulbLogic::modeName(m); j += "\"";
  j += ",\"event\":" + q(logic.lastEvent());
  j += ",\"mains\":"; j += tf(logic.mainsPresent());
  j += ",\"light\":{\"on\":"; j += tf(m == BulbMode::LightOn);
  j += ",\"brightness\":" + String(s.brightness) + "}";
  j += ",\"emergency\":{\"on\":"; j += tf(logic.outputs().emergencyDuty > 0);
  j += ",\"test\":"; j += tf(logic.testRunning());
  j += ",\"level\":" + String(s.emergencyLevel);
  j += ",\"behaviour\":\""; j += behaviourName(s.behaviour); j += "\"";
  j += ",\"outageWifi\":" + String(s.outageWifiMinutes);
  j += ",\"autoDim\":"; j += tf(s.autoDimLowBattery); j += "}";
  j += ",\"battery\":{\"mv\":" + String(logic.batteryMv());
  j += ",\"pct\":" + String(logic.batteryPercent());
  j += ",\"charging\":"; j += tf(halCharging()); j += "}";
  bool sta = netStaConnected();
  j += ",\"wifi\":{\"connected\":"; j += tf(sta);
  j += ",\"saved\":" + q(savedSsid());
  j += ",\"ip\":" + q(sta ? WiFi.localIP().toString() : String(""));
  j += ",\"rssi\":" + String(sta ? WiFi.RSSI() : 0);
  j += ",\"ap\":"; j += tf(netApOn());
  j += ",\"apSsid\":" + q(netApSsid());
  j += ",\"via\":\""; j += viaHotspot() ? "hotspot" : "home"; j += "\"}";
#if SIMULATION
  j += ",\"simState\":{\"eskom\":"; j += tf(sim.eskom);
  j += ",\"switch\":"; j += tf(sim.wallSwitch); j += "}";
#endif
  j += ",\"uptime\":" + String(millis() / 1000);
  j += "}";
  return j;
}

// Reads an integer argument; returns false if missing or out of range
bool argInt(const char* name, int lo, int hi, int& out) {
  if (!server.hasArg(name)) return false;
  String v = server.arg(name);
  if (v.length() == 0) return false;
  for (size_t i = 0; i < v.length(); i++) if (!isDigit(v[i])) return false;
  long n = v.toInt();
  if (n < lo || n > hi) return false;
  out = (int)n;
  return true;
}

void handleRoot() {
  touch();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", INDEX_HTML);
}

// Status polling does NOT count as use: otherwise an open page would keep
// the radio on for the whole power cut and drain the battery.
void handleStatus() { sendJson(statusJson()); }

// POST /api/light  on=0|1  brightness=1..100
void handleLight() {
  touch();
  int v;
  if (server.hasArg("brightness")) {
    if (!argInt("brightness", 1, 100, v)) return sendError("brightness must be 1-100");
    logic.setBrightness((uint8_t)v);
  }
  if (server.hasArg("on")) {
    if (!argInt("on", 0, 1, v)) return sendError("on must be 0 or 1");
    logic.setLight(v == 1);
  }
  settingsSave();
  sendJson(statusJson());
}

// POST /api/settings  level, behaviour, outageWifi, autoDim, name
void handleSettings() {
  touch();
  BulbSettings& s = logic.settings;
  int v;
  if (server.hasArg("level")) {
    if (!argInt("level", 10, 100, v)) return sendError("level must be 10-100");
    s.emergencyLevel = (uint8_t)v;
  }
  if (server.hasArg("behaviour")) {
    String b = server.arg("behaviour");
    if (b == "auto") s.behaviour = EmergencyBehaviour::Auto;
    else if (b == "always") s.behaviour = EmergencyBehaviour::Always;
    else if (b == "never") s.behaviour = EmergencyBehaviour::Never;
    else return sendError("behaviour must be auto, always or never");
  }
  if (server.hasArg("outageWifi")) {
    if (!argInt("outageWifi", 0, 255, v)) return sendError("outageWifi must be 0-255");
    s.outageWifiMinutes = (uint8_t)v;
  }
  if (server.hasArg("autoDim")) {
    if (!argInt("autoDim", 0, 1, v)) return sendError("autoDim must be 0 or 1");
    s.autoDimLowBattery = v == 1;
  }
  if (server.hasArg("name")) {
    String n = server.arg("name");
    n.trim();
    if (n.length() < 1 || n.length() > 32) return sendError("name must be 1-32 characters");
    saveName(n);
  }
  settingsSave();
  sendJson(statusJson());
}

void handleTest() {
  touch();
  if (!logic.mainsPresent()) return sendError("the test only runs while mains power is on");
  logic.startEmergencyTest(millis());
  sendJson(statusJson());
}

// GET /api/wifi/scan  -> {"scanning":true} or {"networks":[...]}
void handleScan() {
  touch();
  int n = netScanState();
  if (n == -2 || server.hasArg("new")) {
    netStartScan();
    return sendJson("{\"scanning\":true}");
  }
  if (n == -1) return sendJson("{\"scanning\":true}");
  String j = "{\"networks\":[";
  int shown = 0;
  for (int i = 0; i < n && shown < 20; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    if (shown++) j += ",";
    j += "{\"ssid\":" + q(ssid) + ",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"open\":" + tf(WiFi.encryptionType(i) == WIFI_AUTH_OPEN) + "}";
  }
  j += "]}";
  sendJson(j);
}

// POST /api/wifi  ssid, pass
void handleWifiSave() {
  touch();
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.length() < 1 || ssid.length() > 32) return sendError("network name must be 1-32 characters");
  if (pass.length() > 63 || (pass.length() > 0 && pass.length() < 8))
    return sendError("password must be 8-63 characters (or empty for an open network)");
  saveWifi(ssid, pass);
  sendJson("{\"ok\":true}");
  delay(100);          // let the reply go out before the radio changes
  netReconnect();
}

void handleWifiForget() {
  touch();
  forgetWifi();
  sendJson("{\"ok\":true}");
  delay(100);
  netReconnect();      // no credentials -> hotspot
}

#if SIMULATION
// POST /api/sim  eskom=0|1  switch=0|1  battery=2800..4200
void handleSim() {
  int v;
  if (server.hasArg("eskom")) { if (!argInt("eskom", 0, 1, v)) return sendError("eskom 0/1"); sim.eskom = v; }
  if (server.hasArg("switch")) { if (!argInt("switch", 0, 1, v)) return sendError("switch 0/1"); sim.wallSwitch = v; }
  if (server.hasArg("battery")) { if (!argInt("battery", 2800, 4200, v)) return sendError("battery 2800-4200"); sim.batteryMv = v; }
  sendJson(statusJson());
}
#endif

// Phones probe these addresses to find captive portals
void handleCaptive() {
  if (netApOn()) {
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "Not found");
  }
}
}  // namespace

void webBegin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/index.html", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/light", HTTP_POST, handleLight);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/test", HTTP_POST, handleTest);
  server.on("/api/wifi/scan", HTTP_GET, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifiSave);
  server.on("/api/wifi/forget", HTTP_POST, handleWifiForget);
#if SIMULATION
  server.on("/api/sim", HTTP_POST, handleSim);
#endif
  server.onNotFound(handleCaptive);
  server.begin();
}

void webLoop() { server.handleClient(); }
