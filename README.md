# Emergency Smart Bulb

**EEE4022S Final Year Project (YM-04), University of Cape Town**
*Designing a Low-cost and Loadshedding-ready Smart Light Bulb*
Supervisor: Dr Yaaseen Martin

A single E27 LED bulb that works as a normal Wi-Fi smart bulb and as an emergency light during load-shedding. When mains power disappears, the bulb checks the house wiring to tell a **power cut** apart from the **wall switch being turned off**. It turns on its battery-powered emergency LEDs only in a real power cut. A phone controls the bulb through a web page served by the bulb itself, so no app and no internet are needed. This works over the home Wi-Fi, or over the bulb's own hotspot when the router is off.

---

## Repository contents

| Folder | What it contains |
|---|---|
| `Emergency_Bulb_KiCad_v4.0` | KiCad 7 projects for the driver board (Ø90 mm) and LED board (Ø60 mm aluminium): schematics, PCBs, design rules, Gerber and drill files, schematic PDFs, BOM, README and verification report |
| `EmergencyBulb_ESP32_Firmware_v0.1.2` | Arduino firmware for the ESP32-C3, including the built-in phone control page. See `HOW TO LOAD.txt` |
| `EmergencyBulb_Case_v1` | 3D-printed enclosure: STEP files (for Onshape) and STL files (for printing) |

---

## How it works

| Block | Parts | Function |
|---|---|---|
| Mains input | Fusible resistor, varistor, MB10S bridge, 10 µF 400 V | Protection and rectification (~325 V DC) |
| Main light | SM2082EGS + 8 × 36 V LEDs | ~4.4 W, ~400 lm; works even if the controller fails |
| 5 V supply | BP2525 non-isolated buck | Powers the charger and controller |
| Battery | TP4056 charger (190 mA), DW01A + FS8205A protection, 18650 cell (~1200 mAh) | Charging, protection, NTC temperature cut-off |
| Power path | BAT54C selector + ME6211 3.3 V LDO + power hold | No gap at a power cut; switches fully off when the wall switch is off (~3 µA drain) |
| Detection | Mains-sense divider + microamp switch probe (ADC read) | Power cut vs switch-off decision in ~75 ms |
| Controller | ESP32-C3-WROOM-02 | Firmware, Wi-Fi, web page |
| Emergency light | 4 × 3 V LEDs + MOSFET | ~100 lm, ~3.8 h at full brightness |

---

## Getting started

### Firmware
1. Install the Arduino IDE 2.x and the **esp32 by Espressif Systems** board package (3.x).
2. Open `EmergencyBulbFW/EmergencyBulbFW.ino`.
3. In `config.h`, select the board:
   - `BOARD_DEVKIT`: a plain ESP32-C3 dev board (sensors simulated, for testing)
   - `BOARD_V4`: the v4.0 driver board in this repository
4. Board: **ESP32C3 Dev Module**, USB CDC On Boot: **Enabled**, then upload.

### Connecting a phone
- **Home Wi-Fi:** open `http://emergencybulb.local`
- **Router off / first setup:** join the Wi-Fi network `EmergencyBulb-XXXX` (password `emergency`). The control page opens automatically, or go to `http://192.168.4.1`.

### PCBs
Zip each board's Gerber folder and upload it to a PCB manufacturer such as JLCPCB or PCBWay. The driver board is 2-layer FR-4, and the LED board is single-sided aluminium.

---

## ⚠️ Safety

The driver board is **non-isolated**: every part on it is at mains voltage, including the battery and the ESP32 programming pins.

- Never connect a USB cable or serial adapter while the board is on mains.
- Flash the firmware from a bench supply on the battery terminals only, with mains disconnected.
- Do all mains testing behind an isolation transformer.
- Only use the bulb fully closed in its enclosure.

---

## Status and next steps

The design is complete and verified:
- KiCad DRC passes with 0 errors.
- The schematic and PCB netlists match.
- Mains clearance is 1.0 mm.
- All firmware tests pass.

Next steps for continuing the project:

1. Confirm the BP2525 component values (R31, L1, C14) and the SOT-33-5A footprint against the manufacturer's reference design.
2. Order the boards and assemble the prototype in the printed enclosure.
3. Build a low-voltage AC test bench (24 V transformer with relays) to test the firmware state transitions safely.
4. Measure light output, emergency run time, temperatures, standby power, and Wi-Fi reliability with the router off.
5. Tune the probe threshold (`PROBE_THRESHOLD_MV` in `config.h`) on real installations, including illuminated and two-way switches.
6. Possible extensions: ESP-NOW links between bulbs, and over-the-air firmware updates.

Prototype parts cost: about **R634**.
