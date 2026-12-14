// Shared objects and the small modules that use them
#pragma once
#include <Arduino.h>
#include "config.h"
#include "BulbLogic.h"

// ---- simulated world (BOARD_DEVKIT) ----
struct SimWorld {
  bool eskom = true;        // supply from the grid
  bool wallSwitch = true;   // the bulb's wall switch
  uint16_t batteryMv = 3900;
};

extern BulbLogic logic;
extern SimWorld sim;
extern String deviceName;

// ---- Hal.cpp: pins, lights, sensing, sleep ----
void halBegin();
bool halMainsHigh();
bool halProbe();
uint16_t halBatteryMv();
bool halCharging();
void halWriteLights(uint16_t mainDuty, uint16_t emergencyDuty);
void halPowerHold(bool on);
void halPollButton();
void halDeepSleep(SleepRequest req);   // does not return on real hardware

// ---- Settings.cpp: saved in flash (NVS) ----
void settingsLoad();
void settingsSave();
String savedSsid();
String savedPassword();
void saveWifi(const String& ssid, const String& pass);
void forgetWifi();
void saveName(const String& name);

// ---- Net.cpp: home Wi-Fi + the bulb's own hotspot ----
void netBegin();
void netUpdate(uint32_t now, bool allowed);
bool netRunning();
bool netStaConnected();
bool netApOn();
String netApSsid();
void netReconnect();           // after new credentials are saved
void netStartScan();
int netScanState();            // -1 running, -2 none, >=0 results
void netLoop();                // DNS for the captive portal

// ---- WebApi.cpp ----
void webBegin();
void webLoop();
