// =====================================================================
//  Emergency Smart Bulb firmware - configuration
//  Pick ONE board profile below, then check the pins and settings.
// =====================================================================
#pragma once

// ---------------------------------------------------------------------
// 1. Board profile
//    BOARD_DEVKIT : a plain ESP32-C3 dev board on your desk. Mains,
//                   probe and battery are SIMULATED from the web page's
//                   test panel, the BOOT button and the serial monitor.
//                   The two light outputs drive normal LEDs.
//    BOARD_V3     : the Smart lite v3.0 driver board (real sensing).
// ---------------------------------------------------------------------
#define BOARD_DEVKIT
// #define BOARD_V3

// ---------------------------------------------------------------------
// 2. Pin map (GPIO numbers). -1 = not fitted.
// ---------------------------------------------------------------------
#if defined(BOARD_V3)
  // Matches the v3.0 schematic (ESP32-C3-WROOM-02)
  #define PIN_MAIN_LIGHT        7   // LEDOFF net: HIGH turns the main light OFF
  #define MAIN_LIGHT_INVERTED   1
  #define PIN_EMERGENCY_LIGHT   6   // EMG_PWM net: HIGH turns emergency LEDs ON
  #define PIN_MAINS_SENSE       4   // MDET net: pulses / high while mains is on
  #define PIN_PROBE_DRIVE       5   // PRB_DRV net
  #define PIN_PROBE_READ        0   // PRB_SNS net
  #define PIN_BATTERY_SENSE     1   // VSNS net (ADC)
  #define BATTERY_DIVIDER       2.0f // 470k / 470k divider
  #define PIN_CHARGING          10  // CHRG_N net: LOW while charging
  #define PIN_POWER_HOLD        -1  // not on v3 (v4 adds it)
  #define PIN_BOOT_BUTTON       9
  #define SIMULATION            0
#elif defined(BOARD_DEVKIT)
  #define PIN_MAIN_LIGHT        7   // LED + 330 ohm to GND = "main light"
  #define MAIN_LIGHT_INVERTED   0
  #define PIN_EMERGENCY_LIGHT   6   // LED + 330 ohm to GND = "emergency light"
  #define PIN_MAINS_SENSE       -1  // simulated
  #define PIN_PROBE_DRIVE       -1  // simulated
  #define PIN_PROBE_READ        -1  // simulated
  #define PIN_BATTERY_SENSE     -1  // simulated
  #define BATTERY_DIVIDER       2.0f
  #define PIN_CHARGING          -1  // simulated
  #define PIN_POWER_HOLD        -1
  #define PIN_BOOT_BUTTON       9   // press = toggle simulated mains
  #define SIMULATION            1
#else
  #error "Pick a board profile in config.h"
#endif

// ---------------------------------------------------------------------
// 3. Timing
// ---------------------------------------------------------------------
#define MAINS_LOSS_MS           30    // no mains pulse for this long = mains lost
#define MAINS_RETURN_MS         200   // mains must be steady this long to count as back
#define BOOT_SETTLE_MS          60    // wait after boot before deciding
#define PROBE_SETTLE_MS         40    // probe RC settling (1M x 10nF ~ 10 ms, x4)
#define REPROBE_INTERVAL_MS     2000  // in emergency: check if the wall switch was turned off
#define BATTERY_EMPTY_MV        3000  // stop the emergency light below this
#define BATTERY_EMPTY_HOLD_MS   5000  // ...for this long (ignores brief dips)
#define LOW_BATTERY_PCT         15    // auto-dim below this, if enabled
#define TEST_DURATION_MS        10000 // "Test emergency light" button
#define SLEEP_PROBE_INTERVAL_S  3     // asleep: wake this often to check the switch
#define SLEEP_PROBE_MAX_HOURS   48    // ...for at most this long, then wait for mains only

// ---------------------------------------------------------------------
// 4. Network
// ---------------------------------------------------------------------
#define HOSTNAME                "emergencybulb"   // http://emergencybulb.local
#define AP_SSID_PREFIX          "EmergencyBulb-"  // + last 4 hex digits of MAC
#define AP_PASSWORD             "emergency"       // at least 8 characters. Change it!
#define STA_TIMEOUT_MS          15000 // start the bulb's own hotspot after this
#define AP_OFF_AFTER_STA_MS     60000 // close hotspot once home Wi-Fi has worked this long

// ---------------------------------------------------------------------
// 5. Light output
// ---------------------------------------------------------------------
#define PWM_FREQ_HZ             1000
#define PWM_BITS                10

#define FW_VERSION              "0.1.2"
