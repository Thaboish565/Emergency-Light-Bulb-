#include "BulbLogic.h"
#include "config.h"

namespace {
// Perceived brightness is roughly the square of the duty cycle, so a
// squared curve makes the slider feel even.
uint16_t dutyFromPercent(uint8_t pct) {
  if (pct == 0) return 0;
  if (pct > 100) pct = 100;
  uint32_t d = (uint32_t)pct * pct / 10;   // 100% -> 1000
  return d < 5 ? 5 : (uint16_t)d;
}
bool elapsed(uint32_t now, uint32_t since, uint32_t ms) { return (uint32_t)(now - since) >= ms; }
}  // namespace

const char* BulbLogic::modeName(BulbMode m) {
  switch (m) {
    case BulbMode::Starting: return "starting";
    case BulbMode::LightOn: return "light_on";
    case BulbMode::AppOff: return "app_off";
    case BulbMode::Emergency: return "emergency";
    case BulbMode::Asleep: return "asleep";
    case BulbMode::BatteryEmpty: return "battery_empty";
  }
  return "unknown";
}

// Resting Li-ion voltage -> charge, interpolated
uint8_t BulbLogic::percentFromMv(uint16_t mv) {
  static const uint16_t V[] = {3000, 3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
  static const uint8_t P[] = {0, 2, 5, 10, 20, 35, 50, 65, 80, 90, 100};
  const int n = sizeof(V) / sizeof(V[0]);
  if (mv <= V[0]) return 0;
  if (mv >= V[n - 1]) return 100;
  for (int i = 1; i < n; i++) {
    if (mv <= V[i]) {
      return (uint8_t)(P[i - 1] + (uint32_t)(P[i] - P[i - 1]) * (mv - V[i - 1]) / (V[i] - V[i - 1]));
    }
  }
  return 100;
}

void BulbLogic::begin(uint32_t nowMs, bool resumeAsleep) {
  bootMs_ = nowMs;
  modeSinceMs_ = nowMs;
  lastActivityMs_ = nowMs;
  mode_ = BulbMode::Starting;
  lightOn_ = true;
  resumeAsleep_ = resumeAsleep;
  lastEvent_ = resumeAsleep ? "woke to check the wall switch" : "power-up";
  computeOutputs(nowMs);
}

void BulbLogic::enter(BulbMode m, uint32_t now, const char* why) {
  mode_ = m;
  modeSinceMs_ = now;
  lastEvent_ = why;
  if (m == BulbMode::Emergency) {
    lowBatterySinceMs_ = 0;
    lastProbeMs_ = now;
    lastActivityMs_ = now;   // Wi-Fi window starts at the outage
  } else if (m == BulbMode::Asleep) {
    lastProbeMs_ = now;
  }
  if (m == BulbMode::LightOn || m == BulbMode::Emergency || m == BulbMode::Asleep ||
      m == BulbMode::BatteryEmpty) {
    testUntil_ = 0;
  }
}

void BulbLogic::onMainsLost(uint32_t now, ProbeFn& probe) {
  switch (settings.behaviour) {
    case EmergencyBehaviour::Always:
      enter(BulbMode::Emergency, now, "power lost (always-on setting)");
      return;
    case EmergencyBehaviour::Never:
      enter(BulbMode::Asleep, now, "power lost (emergency light disabled)");
      return;
    case EmergencyBehaviour::Auto:
      break;
  }
  probeCount_++;
  bool switchOpen = probe ? probe() : false;
  if (switchOpen) {
    enter(BulbMode::Asleep, now, "wall switch turned off");
  } else {
    enter(BulbMode::Emergency, now, "power cut detected");
  }
}

void BulbLogic::update(uint32_t now, bool mainsHigh, uint16_t rawMv, ProbeFn probe) {
  // --- battery: light smoothing ---
  if (!batteryInit_) {
    batteryFiltered_ = rawMv;
    batteryInit_ = true;
  } else {
    batteryFiltered_ += ((float)rawMv - batteryFiltered_) * 0.1f;
  }

  // --- mains: present if a high was seen in the last MAINS_LOSS_MS ---
  if (mainsHigh) {
    lastMainsHighMs_ = now;
    everSawMains_ = true;
  }
  bool rawPresent = everSawMains_ && !elapsed(now, lastMainsHighMs_, MAINS_LOSS_MS + 1);
  if (!rawPresent) {
    steadyRun_ = false;
  } else if (!steadyRun_) {
    steadyRun_ = true;
    mainsSteadySinceMs_ = now;
  }
  if (mainsPresent_ && !rawPresent) {
    mainsPresent_ = false;
  } else if (!mainsPresent_ && steadyRun_ && elapsed(now, mainsSteadySinceMs_, MAINS_RETURN_MS)) {
    mainsPresent_ = true;
  }

  // --- emergency test timer ---
  if (testUntil_ && (int32_t)(now - testUntil_) >= 0) testUntil_ = 0;

  switch (mode_) {
    case BulbMode::Starting:
      if (elapsed(now, bootMs_, BOOT_SETTLE_MS)) {
        if (rawPresent) {
          mainsPresent_ = true;   // no 200 ms wait at power-up
          lightOn_ = true;
          enter(BulbMode::LightOn, now, resumeAsleep_ ? "mains back" : "power-up with mains");
        } else {
          mainsPresent_ = false;
          onMainsLost(now, probe);
        }
      }
      break;

    case BulbMode::LightOn:
    case BulbMode::AppOff:
      if (!mainsPresent_) onMainsLost(now, probe);
      break;

    case BulbMode::Emergency:
      if (mainsPresent_) {
        lightOn_ = true;
        enter(BulbMode::LightOn, now, "mains back");
        break;
      }
      if (batteryMv() < BATTERY_EMPTY_MV) {
        if (lowBatterySinceMs_ == 0) lowBatterySinceMs_ = now ? now : 1;
        else if (elapsed(now, lowBatterySinceMs_, BATTERY_EMPTY_HOLD_MS)) {
          enter(BulbMode::BatteryEmpty, now, "battery empty");
          break;
        }
      } else {
        lowBatterySinceMs_ = 0;
      }
      // Someone may turn the wall switch off during the power cut to
      // turn the emergency light off.
      if (settings.behaviour == EmergencyBehaviour::Auto &&
          elapsed(now, lastProbeMs_, REPROBE_INTERVAL_MS)) {
        lastProbeMs_ = now;
        probeCount_++;
        if (probe && probe()) enter(BulbMode::Asleep, now, "wall switch turned off during power cut");
      }
      break;

    case BulbMode::Asleep:
      if (mainsPresent_) {
        lightOn_ = true;
        enter(BulbMode::LightOn, now, "wall switch on (mains back)");
        break;
      }
      // Someone may turn the wall switch on during a power cut.
      if (settings.behaviour == EmergencyBehaviour::Auto &&
          elapsed(now, lastProbeMs_, (uint32_t)SLEEP_PROBE_INTERVAL_S * 1000u)) {
        lastProbeMs_ = now;
        probeCount_++;
        if (probe && !probe()) enter(BulbMode::Emergency, now, "wall switch turned on during power cut");
      }
      break;

    case BulbMode::BatteryEmpty:
      if (mainsPresent_) {
        lightOn_ = true;
        enter(BulbMode::LightOn, now, "mains back");
      }
      break;
  }
  computeOutputs(now);
}

void BulbLogic::computeOutputs(uint32_t now) {
  BulbOutputs o;
  bool mainOn = (mode_ == BulbMode::Starting) || (mode_ == BulbMode::LightOn && lightOn_);
  o.mainDuty = mainOn ? dutyFromPercent(settings.brightness) : 0;

  uint8_t level = settings.emergencyLevel;
  if (settings.autoDimLowBattery && percentFromMv(batteryMv()) < LOW_BATTERY_PCT && level > 30) level = 30;
  if (mode_ == BulbMode::Emergency) o.emergencyDuty = dutyFromPercent(level);
  else if (testUntil_) o.emergencyDuty = dutyFromPercent(settings.emergencyLevel);

  switch (mode_) {
    case BulbMode::Emergency: {
      uint8_t m = settings.outageWifiMinutes;
      if (m == 255) o.wifiAllowed = true;
      else if (m == 0) o.wifiAllowed = false;
      else {
        uint32_t since = lastActivityMs_;
        if ((int32_t)(modeSinceMs_ - since) > 0) since = modeSinceMs_;
        o.wifiAllowed = !elapsed(now, since, (uint32_t)m * 60000u);
      }
      break;
    }
    case BulbMode::Asleep:
    case BulbMode::BatteryEmpty:
      o.wifiAllowed = false;
      break;
    default:
      o.wifiAllowed = true;
  }

  if (mode_ == BulbMode::Asleep)
    o.sleep = settings.behaviour == EmergencyBehaviour::Auto ? SleepRequest::ProbePeriodically : SleepRequest::UntilMains;
  else if (mode_ == BulbMode::BatteryEmpty)
    o.sleep = SleepRequest::UntilMains;
  out_ = o;
}

void BulbLogic::setLight(bool on) {
  lightOn_ = on;
  if (mode_ == BulbMode::LightOn && !on) { mode_ = BulbMode::AppOff; lastEvent_ = "turned off in the app"; }
  else if (mode_ == BulbMode::AppOff && on) { mode_ = BulbMode::LightOn; lastEvent_ = "turned on in the app"; }
}

void BulbLogic::setBrightness(uint8_t pct) {
  if (pct < 1) pct = 1;
  if (pct > 100) pct = 100;
  settings.brightness = pct;
}

void BulbLogic::startEmergencyTest(uint32_t nowMs) {
  if (mode_ == BulbMode::LightOn || mode_ == BulbMode::AppOff) {
    uint32_t t = nowMs + TEST_DURATION_MS;
    testUntil_ = t ? t : 1;
    lastEvent_ = "emergency light test";
  }
}

void BulbLogic::noteActivity(uint32_t nowMs) { lastActivityMs_ = nowMs; }
