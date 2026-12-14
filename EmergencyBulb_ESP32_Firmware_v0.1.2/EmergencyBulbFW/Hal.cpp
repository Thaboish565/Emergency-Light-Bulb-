// Hardware layer: the only file that touches the light and sensor pins
#include "App.h"
#include <esp_sleep.h>
#include <driver/gpio.h>

namespace {
volatile bool mainsEdge = false;
void IRAM_ATTR onMainsEdge() { mainsEdge = true; }

uint32_t toDuty(uint16_t perMille) {
  const uint32_t maxDuty = (1u << PWM_BITS) - 1;
  return (uint32_t)perMille * maxDuty / 1000u;
}

// LEDC API changed in Arduino-ESP32 core 3.x
void pwmAttach(int pin, int channel) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcAttach(pin, PWM_FREQ_HZ, PWM_BITS);
#else
  ledcSetup(channel, PWM_FREQ_HZ, PWM_BITS);
  ledcAttachPin(pin, channel);
#endif
}
void pwmWrite(int pin, int channel, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(channel, duty);
#endif
}

bool lastButton = true;
uint32_t lastButtonMs = 0;
}  // namespace

void halBegin() {
  // Release any pin holds left from deep sleep
  if (PIN_MAIN_LIGHT >= 0) gpio_hold_dis((gpio_num_t)PIN_MAIN_LIGHT);
  if (PIN_EMERGENCY_LIGHT >= 0) gpio_hold_dis((gpio_num_t)PIN_EMERGENCY_LIGHT);
  gpio_deep_sleep_hold_dis();

  if (PIN_MAIN_LIGHT >= 0) pwmAttach(PIN_MAIN_LIGHT, 0);
  if (PIN_EMERGENCY_LIGHT >= 0) pwmAttach(PIN_EMERGENCY_LIGHT, 1);
  if (PIN_MAINS_SENSE >= 0) {
    pinMode(PIN_MAINS_SENSE, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_MAINS_SENSE), onMainsEdge, RISING);
  }
  if (PIN_PROBE_DRIVE >= 0) { pinMode(PIN_PROBE_DRIVE, OUTPUT); digitalWrite(PIN_PROBE_DRIVE, LOW); }
  if (PIN_PROBE_READ >= 0) pinMode(PIN_PROBE_READ, INPUT);
  if (PIN_CHARGING >= 0) pinMode(PIN_CHARGING, INPUT_PULLUP);
  if (PIN_POWER_HOLD >= 0) { pinMode(PIN_POWER_HOLD, OUTPUT); digitalWrite(PIN_POWER_HOLD, HIGH); }
  if (PIN_BOOT_BUTTON >= 0 && SIMULATION) pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
}

bool halMainsHigh() {
#if SIMULATION
  return sim.eskom && sim.wallSwitch;
#else
  bool high = digitalRead(PIN_MAINS_SENSE) == HIGH;
  if (mainsEdge) { mainsEdge = false; high = true; }
  return high;
#endif
}

// true = live terminal reads HIGH = wall switch open
bool halProbe() {
#if SIMULATION
  return !sim.wallSwitch;
#else
  digitalWrite(PIN_PROBE_DRIVE, HIGH);
  delay(PROBE_SETTLE_MS);
  int highs = 0;
  for (int i = 0; i < 5; i++) {
    if (digitalRead(PIN_PROBE_READ) == HIGH) highs++;
    delayMicroseconds(200);
  }
  digitalWrite(PIN_PROBE_DRIVE, LOW);
  return highs >= 3;
#endif
}

uint16_t halBatteryMv() {
#if SIMULATION
  return sim.batteryMv;
#else
  if (PIN_BATTERY_SENSE < 0) return 3900;   // not fitted: pretend it's fine
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_BATTERY_SENSE);
  return (uint16_t)((sum / 8) * BATTERY_DIVIDER);
#endif
}

bool halCharging() {
#if SIMULATION
  return logic.mainsPresent() && sim.batteryMv < 4180;
#else
  if (PIN_CHARGING < 0) return false;
  return digitalRead(PIN_CHARGING) == LOW;
#endif
}

void halWriteLights(uint16_t mainDuty, uint16_t emergencyDuty) {
  if (PIN_MAIN_LIGHT >= 0) {
    uint16_t d = MAIN_LIGHT_INVERTED ? (uint16_t)(1000 - mainDuty) : mainDuty;
    pwmWrite(PIN_MAIN_LIGHT, 0, toDuty(d));
  }
  if (PIN_EMERGENCY_LIGHT >= 0) pwmWrite(PIN_EMERGENCY_LIGHT, 1, toDuty(emergencyDuty));
}

void halPowerHold(bool on) {
  if (PIN_POWER_HOLD >= 0) digitalWrite(PIN_POWER_HOLD, on ? HIGH : LOW);
}

// Dev board: BOOT button toggles the simulated Eskom supply
void halPollButton() {
#if SIMULATION
  if (PIN_BOOT_BUTTON < 0) return;
  bool now = digitalRead(PIN_BOOT_BUTTON) == HIGH;
  if (!now && lastButton && millis() - lastButtonMs > 250) {
    sim.eskom = !sim.eskom;
    lastButtonMs = millis();
    Serial.printf("[sim] BOOT button: Eskom supply %s\n", sim.eskom ? "ON" : "OFF");
  }
  lastButton = now;
#endif
}

void halDeepSleep(SleepRequest req) {
#if SIMULATION
  (void)req;   // the dev board stays awake so you can watch it
#else
  halWriteLights(0, 0);
  // Keep both light pins in their OFF state while asleep
  if (PIN_MAIN_LIGHT >= 0) {
    pinMode(PIN_MAIN_LIGHT, OUTPUT);
    digitalWrite(PIN_MAIN_LIGHT, MAIN_LIGHT_INVERTED ? HIGH : LOW);
    gpio_hold_en((gpio_num_t)PIN_MAIN_LIGHT);
  }
  if (PIN_EMERGENCY_LIGHT >= 0) {
    pinMode(PIN_EMERGENCY_LIGHT, OUTPUT);
    digitalWrite(PIN_EMERGENCY_LIGHT, LOW);
    gpio_hold_en((gpio_num_t)PIN_EMERGENCY_LIGHT);
  }
  gpio_deep_sleep_hold_en();
  // Wake when mains comes back (ESP32-C3: only GPIO0-5 can wake from deep sleep)
  esp_deep_sleep_enable_gpio_wakeup(1ULL << PIN_MAINS_SENSE, ESP_GPIO_WAKEUP_GPIO_HIGH);
  if (req == SleepRequest::ProbePeriodically)
    esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_PROBE_INTERVAL_S * 1000000ULL);
  Serial.flush();
  halPowerHold(false);   // v4 board: this switches the controller off entirely
  esp_deep_sleep_start();
#endif
}
