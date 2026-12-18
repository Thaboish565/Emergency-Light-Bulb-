EMERGENCY SMART BULB - CASE DESIGN v1
=====================================
Overall size: 97 mm wide x 175 mm tall (plus the E27 cap's contact).
Designed around the v3.0 boards: driver board 90 mm round, LED board 60 mm round.
See preview.png for assembled, exploded and cut-away views.

THE PARTS
  Printed (4):
    1_base            neck for the E27 cap + bay holding the driver board
                      (5 support tabs under the board edge, 2 screw posts under H1/H2)
    2_middle_ring     heat-shield floor over the driver board, 18650 battery bay,
                      2 wire slots, 8 small vents (away from the mains parts)
    3_led_carrier     deck that holds the aluminium disc and LED board,
                      M3 nut traps, wire notch, rim that locates the dome
    4_diffuser_dome   1.5 mm hemisphere, print in clear/natural PETG
  Bought:
    - E27 lamp cap (Ø26.5 mm), glued/crimped onto the neck
    - Single 18650 battery holder (about 77 x 21 mm)
    - Aluminium disc Ø80 x 2 mm (heat spreader under the LED board), M3 holes at ±24 mm
    - 2 x M3 x 8 self-tapping screws (driver board), 2 x M3 x 10 + nuts (LED board)
  Joints between printed parts are push-fit (0.2 mm clearance, 4 mm deep);
  add a drop of glue, or small screws through the side, once everything fits.

OPEN IT IN ONSHAPE
  1. Sign in at cad.onshape.com and create a new document.
  2. Click the "+" at the bottom-left -> Import -> choose
     "STEP for Onshape/Emergency_Bulb_assembly.step"
     (it contains everything: case, boards, battery, cap, in position).
  3. When it finishes, open the new Assembly tab to see the whole bulb, or the
     Part Studio tab to see the parts. You can also import the single part
     files (1_base.step etc.) one by one.
  Note: imported STEP parts have no feature history. In Onshape you change them
  with tools such as Move face, Extrude (add/remove) and Fillet, or you change
  the numbers at the top of source/bulb_case.py and re-export.

FIT CHECKS (done with the model)
  - No part overlaps any other part, board or component stand-in.
  - Tallest driver-board part reaches ~84 mm; the middle ring starts at 88 mm.
  - Battery sits on the opposite side to the ESP32-C3, 14 mm from the module,
    so the metal cell doesn't block Wi-Fi. No metal around the antenna.
  - No openings next to the mains parts (base is closed; vents are in the
    battery section only).
  Tall-component heights are estimates (stand-in blocks). Check them against
  the real parts, or re-export the boards from KiCad with 3D models.

3D PRINTING (prototype)
  PETG or ABS, 0.2 mm layers, 3 walls, 20-25% infill.
  - Base: wide end down on the bed; supports on for the screw posts.
  - Middle ring: floor down.   LED carrier: flat side down.
  - Dome: open side down, no supports needed.
  For a real product, use flame-retardant plastic (UL94 V-0) - this is a mains device.

CHANGE THE DESIGN
  source/bulb_case.py has every size as a named number at the top
  (wall thickness, body radius, heights, battery position, clearances).
  With Python + CadQuery installed:  python bulb_case.py  -> new STEP/STL in out/
