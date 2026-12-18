EMERGENCY SMART BULB v4.0 - KiCad PCB PACKAGE
=============================================
Two round boards that fit the 3D-printed case (EmergencyBulb_Case_v1):
  driver_board/  Ø90 mm, 2-layer FR-4. Mains input, BP2525 5 V buck, charger,
                 battery protection, ESP32-C3, main-light and emergency-light drivers.
  led_board/     Ø60 mm aluminium. 8 x 36 V mains LEDs + 4 x 3 V emergency LEDs.
                 Same as v3.0 (only the board label changed).

Open in KiCad 7 or newer: double-click driver_board/bulb_v4_driver.kicad_pro.

WHAT CHANGED FROM SMART LITE v3.0 (driver board only)
  1. The capacitor dropper (C2, R8-R10, BR2, D1) is gone. A BP2525D
     non-isolated buck (U6, with L1 1 mH, D4, D5, R31, C14) makes 5 V
     straight from the rectified mains. Far less heat, ~300 mA available.
  2. C15 2.2 uF 400 V: a small local capacitor that feeds the buck.
  3. Power selector D6 (BAT54C): the electronics run from the 5 V rail
     with mains, and from the battery in a power cut.
  4. Power hold D7 + R32 + GPIO3: mains switches the 3.3 V regulator on;
     in a power cut the ESP32 holds it on through GPIO3. When the battery
     is flat it lets go, and the board draws nothing until mains returns.
  5. Mains detect now taken from the mains through 2 x 1M (R11, R33) with
     a BAT54S clamp (D8), instead of from the dropper.
  6. Board outline still Ø90 mm with the same mounting holes, so it fits the case.

FILES
  driver_board/, led_board/   KiCad projects (schematic, PCB, design rules, symbols)
  gerbers/                    Ready to upload to JLCPCB/PCBWay (zip each board folder)
  docs/                       Schematic PDFs and layout pictures
  BOM_bulb_v4.0.csv           Parts list per board
  VERIFICATION_REPORT.txt     All checks and their results

CHECK BEFORE ORDERING - IMPORTANT
  * BP2525 values. The datasheet text I had did not give exact figures.
    R31 0R39 (sets the current), L1 1 mH and C14 1 uF are estimates.
    Check them against the BPS BP2525 datasheet / reference design.
  * BP2525 footprint. The chip comes in SOT33-5A. The board uses KiCad's
    SOT-23-5 land pattern with pins 1 GND, 2 SEL, 3 VCC, 4 DRAIN, 5 CS.
    Compare the pad sizes and the pinout with the datasheet drawing.
  * U6 pad 4 (DRAIN) has been made 0.2 mm narrower so there is a 1.0 mm
    gap to the other pins (mains safety). KiCad will warn that U6 differs
    from the library: that is expected. If you "update footprints from
    library" this change is lost - redo it or check the gap.

SAFETY
  The whole driver board is at mains voltage (non-isolated). This includes
  the battery, the ESP32 and the USB pins. Never connect a USB cable or a
  serial adapter while it is on mains. Program it from the battery or a
  bench supply only, and test it behind an isolation transformer.
  Mains nets have 1.0 mm clearance (rule "HV" in the .kicad_dru file).

FIRMWARE
  Use EmergencyBulb ESP32 firmware v0.1.2 with  #define BOARD_V4  in config.h.
  Pins: GPIO7 main light off, GPIO6 emergency light, GPIO4 mains detect,
  GPIO5 probe drive, GPIO0 probe read, GPIO1 battery voltage, GPIO10
  charging, GPIO3 power hold.

Project: https://github.com/Thaboish565/Emergency-Light-Bulb-.git
