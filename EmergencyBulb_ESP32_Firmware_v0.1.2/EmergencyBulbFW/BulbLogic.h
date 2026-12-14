// =====================================================================
//  BulbLogic - the bulb's decision-making, with no hardware code in it.
//  The same file is compiled on the ESP32 and in the PC unit tests.
// =====================================================================
#pragma once
#include <stdint.h>
#include <functional>

enum class BulbMode : uint8_t {
  Starting = 0,   // first few ms after power-up
  LightOn,        // 1. normal light
  AppOff,         // 2. turned off from the app, mains still on
  Emergency,      // 3. power cut: emergency LEDs on battery
  Asleep,         // 4. wall switch turned off: everything off
  BatteryEmpty    // 5. battery flat: wait for mains
};

// What to do when mains disappears
enum class EmergencyBehaviour : uint8_t {
  Auto = 0,   // use the probe: power cut -> emergency light, switch off -> sleep
  Always,     // always light up (for wall switches with an indicator light)
  Never       // never light up
};

struct BulbSettings {
  uint8_t brightness = 100;              // main light, 1..100 %
  uint8_t emergencyLevel = 100;          // emergency light, 10..100 %
  EmergencyBehaviour behaviour = EmergencyBehaviour::Auto;
  uint8_t outageWifiMinutes = 10;        // Wi-Fi during a power cut: 0 = off, 255 = always
  bool autoDimLowBattery = true;
};

enum class SleepRequest : uint8_t { None = 0, ProbePeriodically, UntilMains };

struct BulbOutputs {
  uint16_t mainDuty = 0;       // 0..1000 (per-mille), before any inversion
  uint16_t emergencyDuty = 0;  // 0..1000
  bool wifiAllowed = true;
  SleepRequest sleep = SleepRequest::None;
};

// probe() returns true if the live terminal reads HIGH (= wall switch open)
using ProbeFn = std::function<bool()>;

class BulbLogic {
 public:
  BulbSettings settings;

  // Call once at power-up. resumeAsleep=true when woken from a timed
  // sleep while asleep (only the probe check runs, then sleep again).
  void begin(uint32_t nowMs, bool resumeAsleep = false);

  // Call often (every loop). mainsHigh = raw level of the mains sensor.
  void update(uint32_t nowMs, bool mainsHigh, uint16_t batteryMv, ProbeFn probe);

  // App commands
  void setLight(bool on);
  void setBrightness(uint8_t pct);
  void startEmergencyTest(uint32_t nowMs);
  void noteActivity(uint32_t nowMs);   // a phone talked to us: keep Wi-Fi up

  // Read-outs
  BulbMode mode() const { return mode_; }
  bool mainsPresent() const { return mainsPresent_; }
  bool testRunning() const { return testUntil_ != 0; }
  uint16_t batteryMv() const { return (uint16_t)(batteryFiltered_ + 0.5f); }
  uint8_t batteryPercent() const { return percentFromMv(batteryMv()); }
  const BulbOutputs& outputs() const { return out_; }
  uint32_t probeCount() const { return probeCount_; }
  const char* lastEvent() const { return lastEvent_; }

  static uint8_t percentFromMv(uint16_t mv);
  static const char* modeName(BulbMode m);

 private:
  void onMainsLost(uint32_t now, ProbeFn& probe);
  void enter(BulbMode m, uint32_t now, const char* why);
  void computeOutputs(uint32_t now);

  BulbMode mode_ = BulbMode::Starting;
  bool lightOn_ = true;
  bool mainsPresent_ = false;
  uint32_t bootMs_ = 0;
  uint32_t lastMainsHighMs_ = 0;
  bool everSawMains_ = false;
  bool steadyRun_ = false;            // in an unbroken run of mains
  uint32_t mainsSteadySinceMs_ = 0;   // ...which started here
  uint32_t modeSinceMs_ = 0;
  uint32_t lastProbeMs_ = 0;
  uint32_t lowBatterySinceMs_ = 0;
  uint32_t lastActivityMs_ = 0;
  uint32_t testUntil_ = 0;
  uint32_t probeCount_ = 0;
  float batteryFiltered_ = 0;
  bool batteryInit_ = false;
  bool resumeAsleep_ = false;
  const char* lastEvent_ = "power-up";
  BulbOutputs out_;
};
