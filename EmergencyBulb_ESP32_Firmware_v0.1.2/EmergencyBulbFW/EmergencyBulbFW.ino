// =====================================================================
//  Emergency Smart Bulb - ESP32-C3 firmware
//  Phone control through a web page served by the bulb itself:
//    - on home Wi-Fi:   http://emergencybulb.local  (or the bulb's IP)
//    - no router:       join the "EmergencyBulb-XXXX" hotspot; the page opens
//  Board, pins and timings: config.h.   Decisions: BulbLogic.cpp.
// =====================================================================
#include "App.h"
#include <esp_sleep.h>

BulbLogic logic;
SimWorld sim;
String deviceName = "Emergency bulb";

// Survives deep sleep: how many times we woke to check the wall switch
RTC_DATA_ATTR uint32_t rtcSleepProbeWakes = 0;

static bool webStarted = false;
static BulbMode lastMode = BulbMode::Starting;
static uint32_t lastStatusPrint = 0;

static void printStatus() {
  Serial.printf("[bulb] mode=%s mains=%d battery=%umV (%u%%) main=%u emergency=%u wifi=%s%s\n",
                BulbLogic::modeName(logic.mode()), logic.mainsPresent(), logic.batteryMv(),
                logic.batteryPercent(), logic.outputs().mainDuty, logic.outputs().emergencyDuty,
                netStaConnected() ? "home " : "", netApOn() ? "hotspot" : (netRunning() ? "" : "off"));
}

static void printHelp() {
  Serial.println("Commands: status | help | wifi <name> [password] | forget | reboot");
#if SIMULATION
  Serial.println("Simulation: eskom 0|1 | switch 0|1 | bat <mV>   (BOOT button toggles Eskom)");
#endif
}

static void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  if (cmd == "status") printStatus();
  else if (cmd == "help") printHelp();
  else if (cmd == "forget") { forgetWifi(); netReconnect(); Serial.println("Wi-Fi forgotten"); }
  else if (cmd == "wifi") {   // wifi <name> [password]   (network names with spaces: use the web page)
    int sp2 = arg.indexOf(' ');
    String ssid = sp2 < 0 ? arg : arg.substring(0, sp2);
    String pass = sp2 < 0 ? "" : arg.substring(sp2 + 1);
    if (ssid.length() == 0) Serial.println("Usage: wifi <name> [password]");
    else { saveWifi(ssid, pass); netReconnect(); Serial.printf("Saved, joining \"%s\"\n", ssid.c_str()); }
  }
  else if (cmd == "reboot") ESP.restart();
#if SIMULATION
  else if (cmd == "eskom") { sim.eskom = arg.toInt() != 0; printStatus(); }
  else if (cmd == "switch") { sim.wallSwitch = arg.toInt() != 0; printStatus(); }
  else if (cmd == "bat") { long mv = arg.toInt(); if (mv < 2800) mv = 2800; if (mv > 4200) mv = 4200; sim.batteryMv = (uint16_t)mv; printStatus(); }
#endif
  else { Serial.println("Unknown command"); printHelp(); }
}

void setup() {
  Serial.begin(115200);
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  bool timerWake = cause == ESP_SLEEP_WAKEUP_TIMER;
  if (!timerWake) rtcSleepProbeWakes = 0;

  halBegin();
  settingsLoad();
  logic.begin(millis(), timerWake);
  netBegin();
  if (!timerWake) {
    Serial.printf("\nEmergency Smart Bulb firmware %s (%s)\n", FW_VERSION, SIMULATION ? "dev board, simulated sensors" : "bulb board");
    printHelp();
  }
}

void loop() {
  uint32_t now = millis();
  halPollButton();
  handleSerial();

  logic.update(now, halMainsHigh(), halBatteryMv(), [] { return halProbe(); });
  const BulbOutputs& out = logic.outputs();
  halWriteLights(out.mainDuty, out.emergencyDuty);

  BulbMode m = logic.mode();
  if (m != lastMode) {
    Serial.printf("[bulb] %s -> %s: %s\n", BulbLogic::modeName(lastMode), BulbLogic::modeName(m), logic.lastEvent());
    lastMode = m;
  }

  // Sleep as soon as the bulb is asleep / flat (real board only)
  if (out.sleep != SleepRequest::None && !SIMULATION) {
    SleepRequest req = out.sleep;
    if (req == SleepRequest::ProbePeriodically) {
      rtcSleepProbeWakes++;
      uint32_t maxWakes = (uint32_t)SLEEP_PROBE_MAX_HOURS * 3600u / SLEEP_PROBE_INTERVAL_S;
      if (rtcSleepProbeWakes > maxWakes) req = SleepRequest::UntilMains;   // stop checking after 48 h
    }
    netUpdate(now, false);
    halDeepSleep(req);   // does not return
  }

  // Network only after the start-up decision, so a quick wake to check
  // the switch doesn't power up the radio.
  if (m != BulbMode::Starting) {
    netUpdate(now, out.wifiAllowed);
    if (netRunning() && !webStarted) { webBegin(); webStarted = true; }
    if (netRunning()) { netLoop(); webLoop(); }
  }

  if (now - lastStatusPrint > 30000) { lastStatusPrint = now; printStatus(); }
  delay(1);
}
