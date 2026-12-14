// Network: joins the home Wi-Fi; if that isn't possible (no router,
// load-shedding, first setup) the bulb starts its own hotspot.
#include "App.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>

namespace {
DNSServer dns;
bool running = false;
bool apOn = false;
bool mdnsOn = false;
bool hadCreds = false;
uint32_t staStartMs = 0;        // when we last asked to join home Wi-Fi
uint32_t staConnectedSince = 0;
String apSsid;

void startAp() {
  if (apOn) return;
  WiFi.mode(WIFI_AP_STA);   // STA side stays available for scanning
  WiFi.softAP(apSsid.c_str(), AP_PASSWORD);
  dns.start(53, "*", WiFi.softAPIP());   // every name -> the bulb (captive portal)
  apOn = true;
  Serial.printf("[net] hotspot ON: %s  (password: %s)  http://%s\n", apSsid.c_str(), AP_PASSWORD,
                WiFi.softAPIP().toString().c_str());
}

void stopAp() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(hadCreds ? WIFI_STA : WIFI_OFF);
  apOn = false;
  Serial.println("[net] hotspot OFF");
}

void startSta() {
  String ssid = savedSsid();
  hadCreds = ssid.length() > 0;
  if (!hadCreds) return;
  WiFi.begin(ssid.c_str(), savedPassword().c_str());
  staStartMs = millis();
  Serial.printf("[net] joining home Wi-Fi \"%s\"\n", ssid.c_str());
}
}  // namespace

void netBegin() {
  uint64_t mac = ESP.getEfuseMac();   // factory MAC, readable before Wi-Fi starts
  char buf[8];
  snprintf(buf, sizeof(buf), "%02X%02X", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
  apSsid = String(AP_SSID_PREFIX) + buf;
  WiFi.persistent(false);       // we keep credentials ourselves
  WiFi.setAutoReconnect(false); // we retry ourselves, so the hotspot isn't disturbed
  WiFi.setHostname(HOSTNAME);
}

void netUpdate(uint32_t now, bool allowed) {
  if (!allowed) {
    if (running) {
      stopAp();
      if (mdnsOn) { MDNS.end(); mdnsOn = false; }
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      running = false;
      Serial.println("[net] Wi-Fi OFF (saving battery)");
    }
    return;
  }
  if (!running) {
    running = true;
    hadCreds = savedSsid().length() > 0;
    WiFi.mode(WIFI_STA);
    if (hadCreds) startSta(); else startAp();
    return;
  }

  bool connected = hadCreds && WiFi.status() == WL_CONNECTED;
  if (connected) {
    if (staConnectedSince == 0) {
      staConnectedSince = now ? now : 1;
      Serial.printf("[net] home Wi-Fi connected: http://%s  http://%s.local\n",
                    WiFi.localIP().toString().c_str(), HOSTNAME);
      if (!mdnsOn && MDNS.begin(HOSTNAME)) { MDNS.addService("http", "tcp", 80); mdnsOn = true; }
    }
    // Home Wi-Fi works: close the hotspot once nobody is using it
    if (apOn && now - staConnectedSince > AP_OFF_AFTER_STA_MS && WiFi.softAPgetStationNum() == 0) stopAp();
  } else {
    staConnectedSince = 0;
    if (!hadCreds) { startAp(); return; }
    if (!apOn && now - staStartMs > STA_TIMEOUT_MS) startAp();
    // Retry home Wi-Fi now and then, but not while a phone is on the hotspot
    // (a retry briefly changes channel and would drop the phone).
    uint32_t retryMs = apOn ? 60000 : 30000;
    if (now - staStartMs > retryMs && (!apOn || WiFi.softAPgetStationNum() == 0)) {
      WiFi.disconnect(false);
      startSta();
    }
  }
}

void netReconnect() {
  WiFi.disconnect(false);
  staConnectedSince = 0;
  hadCreds = savedSsid().length() > 0;
  if (hadCreds) {
    if (apOn) WiFi.mode(WIFI_AP_STA);
    startSta();
  } else {
    startAp();
  }
}

void netLoop() {
  if (apOn) dns.processNextRequest();
}

bool netRunning() { return running; }
bool netStaConnected() { return running && hadCreds && WiFi.status() == WL_CONNECTED; }
bool netApOn() { return apOn; }
String netApSsid() { return apSsid; }

void netStartScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true);   // async: the web page polls for results
}

int netScanState() { return WiFi.scanComplete(); }
